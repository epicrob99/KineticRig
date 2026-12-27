// Optional integrations are read-only. Game objects never cross into physics jobs.
namespace morphs {
    // Prefix of the RaceMenu interface exchange ABI used by NBCPP (see licenses/NBCPP.txt).
    struct Interface {
        virtual ~Interface()=default;
        virtual uint32_t GetVersion()=0;
        virtual void Revert()=0;
    };
    struct Map { virtual Interface* QueryInterface(const char*)=0; };
    struct Visitor { virtual void Visit(RE::TESObjectREFR*,const char*,const char*,float)=0; };
    struct Reader : Interface {
        virtual void SetMorph(RE::TESObjectREFR*,const char*,const char*,float)=0;
        virtual float GetMorph(RE::TESObjectREFR*,const char*,const char*)=0;
        virtual void ClearMorph(RE::TESObjectREFR*,const char*,const char*)=0;
        virtual float GetBodyMorphs(RE::TESObjectREFR*,const char*)=0;
        virtual void ClearBodyMorphNames(RE::TESObjectREFR*,const char*)=0;
        virtual void VisitMorphs(RE::TESObjectREFR*,Visitor&)=0;
        virtual void VisitKeys(RE::TESObjectREFR*,const char*,Visitor&)=0;
        virtual void VisitMorphValues(RE::TESObjectREFR*,Visitor&)=0;
    };
    Reader* api=nullptr;
    void connect(){
        Map* map=nullptr;
        auto msg=SKSE::GetMessagingInterface();
        if(!msg||!msg->Dispatch(0x9E3779B9,&map,sizeof(map),"SKEE")||!map)return;
        auto found=static_cast<Reader*>(map->QueryInterface("BodyMorph"));
        if(found&&found->GetVersion()>=1&&found->GetVersion()<100)api=found;
    }
    struct Read : Visitor {
        ActorInfo* info;
        const std::set<std::string>* wanted;
        uint64_t signature=0;
        void Visit(RE::TESObjectREFR*,const char* name,const char* source,float v)override{
            if(!name)return;
            // OBody may change a preset without replacing the actor's root.
            // Combine morphs independent of RaceMenu's enumeration order.
            if(source&&_stricmp(source,"OBody")==0)
                signature+=std::hash<std::string_view>{}(name)^(uint64_t(std::bit_cast<uint32_t>(v))*2654435761u);
            if(wanted->empty())return;
            auto key=lower(name);
            if(wanted->contains(key))info->morphs[key]+=v;
        }
    };
    uint64_t query(Actor* actor,ActorInfo& info,const Assignments& assignments){
        static const bool obody=GetModuleHandleW(L"OBody.dll")!=nullptr;
        if(!api||(!obody&&assignments.morphNames.empty()))return 0;
        Read visitor;visitor.info=&info;visitor.wanted=&assignments.morphNames;
        api->VisitMorphValues(actor,visitor);return visitor.signature;
    }
}

namespace scenes {
    // Discard callbacks from earlier scenes, loads or a recycled actor ID.
    struct Membership {
        int thread=-1;
        Clock::time_point queried{},answered{};
        uint64_t ticket=0;
    };
    std::mutex mutex;
    std::map<Id,Membership> members;
    uint64_t serial=0;
    bool available=false;
    VM* vm=nullptr;
    void reset(){
        std::lock_guard lock(mutex);
        members.clear();
    }
    struct Result final : RE::BSScript::IStackCallbackFunctor {
        Id id;uint64_t ticket;
        Result(Id actor,uint64_t key):id(actor),ticket(key){}
        void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&)override{}
        void operator()(RE::BSScript::Variable data)override{
            std::lock_guard lock(mutex);
            auto it=members.find(id);
            if(it==members.end()||it->second.ticket!=ticket)return;
            it->second.thread=data.IsInt()?data.GetSInt():-1;
            it->second.answered=Clock::now();
        }
    };
    void inspect(Actor* actor,ActorInfo& info,Clock::time_point now){
        if(!available)return;
        auto id=actor->GetFormID();
        uint64_t request=0;
        {
            std::lock_guard lock(mutex);
            auto& item=members[id];
            auto active=[&](const Membership& m){return m.thread>=0&&now-m.answered<std::chrono::seconds(4);};
            info.inScene=active(item);
            if(auto it=members.find(0x14);info.inScene&&it!=members.end())
                info.playerScene=active(it->second)&&it->second.thread==item.thread;
            if(now-item.queried<std::chrono::seconds(1))return;
            item.queried=now;request=item.ticket=++serial;
            if(members.size()>512)std::erase_if(members,[&](auto& e){return now-e.second.queried>std::chrono::seconds(10);});
        }
        if(vm){
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new Result(id,request));
            vm->DispatchStaticCall("OActor","GetThreadID",RE::MakeFunctionArguments(std::move(actor)),cb);
        }
    }
}
