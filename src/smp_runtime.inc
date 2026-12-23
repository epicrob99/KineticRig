// Only explicit actor mappings made by the offline XML editor trigger swaps.
// A swap names the exact old path and never requests FSMP persistence.
struct SmpRuntime {
    SmpMaps desired;
    std::map<SmpMaps::Key,std::pair<std::string,std::string>> sent;
    std::map<Id,Clock::time_point> pending;
    Clock::time_point next{};
    struct Status final : RE::BSScript::IStackCallbackFunctor {
        std::string label;
        explicit Status(std::string s):label(std::move(s)){}
        void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&)override{}
        void operator()(RE::BSScript::Variable v)override{
            log(label+(v.IsBool()&&v.GetBool()?" applied":" not applied. Check the active FSMP XML and DynamicHDT version."));
        }
    };
    void swap(Actor* actor,const std::string& from,const std::string& to){
        auto label=std::format("FSMP {:08X} {} -> {}",actor->GetFormID(),from,to);
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new Status(label));
        if(!scenes::vm->DispatchStaticCall("DynamicHDT","SwapPhysicsFile",
            RE::MakeFunctionArguments(std::move(actor),Text(from),Text(to),false,false),cb))log("Unable to queue "+label);
    }
    void reset(){
        sent.clear();pending.clear();next={};
    }
    void reload(const ResolveForm& resolve,bool loaded){
        desired.routes.clear();pending.clear();
        if(!loaded||!std::filesystem::exists("Data/Scripts/DynamicHDT.pex"))return;
        std::vector<std::string> issues;
        try{desired.read(plugins/"KineticRig"/"SMP",resolve,issues);}
        catch(const std::exception& e){desired.routes.clear();log(e.what());}
        for(auto& text:issues)log(text);
        for(auto& [key,path]:sent)pending[key.first]={};
        if(!desired.routes.empty())log(std::format("Indexed {} optional FSMP swaps",desired.routes.size()));
    }
    void queue(Id id,Clock::time_point now){
        auto it=desired.routes.lower_bound({id,{}});
        if(it!=desired.routes.end()&&it->first.first==id)pending[id]=now+std::chrono::seconds(1);
    }
    void update(Clock::time_point now){
        if(!scenes::vm||pending.empty()||now<next)return;
        auto it=std::ranges::find_if(pending,[&](auto& e){return e.second<=now;});
        if(it==pending.end())return;
        Id id=it->first;pending.erase(it);
        auto actor=RE::TESForm::LookupByID<Actor>(id);
        if(!actor||!actor->Get3D(false)||actor->IsChild())return;
        {
            std::lock_guard lock(scenes::mutex);
            if(auto m=scenes::members.find(id);m!=scenes::members.end()&&m->second.thread>=0&&
               now-m->second.answered<std::chrono::seconds(4)){
                pending[id]=now+std::chrono::seconds(2);return;
            }
        }
        next=now+std::chrono::milliseconds(350);
        bool restore=false;
        for(auto i=sent.lower_bound({id,{}});i!=sent.end()&&i->first.first==id;){
            auto changed=desired.routes.find(i->first);
            if(changed==desired.routes.end()||changed->second!=i->second.second){
                swap(actor,i->second.second,i->second.first);i=sent.erase(i);restore=true;
            }else ++i;
        }
        if(restore){queue(id,now);return;}
        for(auto i=desired.routes.lower_bound({id,{}});i!=desired.routes.end()&&i->first.first==id;++i){
            auto& original=desired.sources.at(i->first);
            swap(actor,original,i->second);
            sent[i->first]={original,i->second};
        }
    }
};
