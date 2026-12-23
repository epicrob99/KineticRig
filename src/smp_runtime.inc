// Game-thread tracker. The VM callback publishes only a completion flag.
// Never release a mapped dynamic bone to the KR solver before confirmation.
struct SmpRuntime {
    using Key=SmpMaps::Key;
    using Names=std::set<std::string>;
    struct Route {std::string path;Names bones;};
    struct Status final:RE::BSScript::IStackCallbackFunctor {
        std::shared_ptr<std::atomic_int> reply;
        explicit Status(std::shared_ptr<std::atomic_int> r):reply(std::move(r)){}
        void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&)override{}
        void operator()(RE::BSScript::Variable v)override{*reply=v.IsBool()&&v.GetBool()?1:-1;}
    };
    struct Flight {
        Route target;
        std::shared_ptr<std::atomic_int> reply;
        Clock::time_point deadline;
        bool restore;
    };
    SmpMaps installed;
    RegionalFSMP selection;
    std::map<Key,Route> desired,current,original;
    std::map<Key,Flight> flights;
    std::map<Key,lab::Settings> saved,editing;
    std::map<Id,Drivers> policies;
    std::map<Id,Clock::time_point> pending;
    std::set<Id> resync;
    Clock::time_point next{};
    bool owns(Id id,const std::string& name)const{
        if(original.empty()&&flights.empty())return false;
        auto contains=[&](auto& entries){
            for(auto i=entries.lower_bound({id,{}});i!=entries.end()&&i->first.first==id;++i)
                if(i->second.bones.contains(name))return true;
            return false;
        };
        if(contains(current)||contains(desired))return true;
        // When opting out, a restored original XML may still own these bones.
        if(!selection.active())for(auto i=original.lower_bound({id,{}});i!=original.end()&&i->first.first==id;++i)
            if(installed.routes.contains(i->first)&&i->second.bones.contains(name))return true;
        for(auto i=flights.lower_bound({id,{}});i!=flights.end()&&i->first.first==id;++i)
            if(i->second.target.bones.contains(name))return true;
        return false;
    }
    static std::filesystem::path settingsFile(const std::string& path){
        auto file=std::filesystem::path("Data")/path;file.replace_extension(".krlab");return file;
    }
    Route prepare(const Key& key,lab::Settings options){
        if(!selection.active())throw std::runtime_error("Regional FSMP is disabled.");
        auto& path=installed.routes.at(key);
        if(auto it=policies.find(key.first);it!=policies.end())
            for(int i=0;i<7;++i){
                if(it->second[i]==Driver::kinetic||it->second[i]==Driver::disabled)options[i].freeze=true;
                if(it->second[i]==Driver::smp)options[i].freeze=false;
            }
        for(size_t i=0;i<options.size();++i)if(!selection.allows(i)){
            options[i]={};options[i].freeze=true;
        }
        auto xml=lab::read(std::filesystem::path("Data")/path,options);
        auto dest=xml.changes?lab::publish(plugins/"KineticRig",xml):path;
        return {dest,std::move(xml.dynamic)};
    }
    std::string apply(const LabControls::Request& request){
        auto& k=request.route;
        if(!saved.contains(k))throw std::runtime_error("Mapping changed. Reload the FSMP editor.");
        auto route=prepare(k,request.options);
        if(request.save){
            lab::save(settingsFile(installed.routes.at(k)),request.options);
            saved[k]=request.options;
        }
        editing[k]=request.options;
        desired[k]=std::move(route);
        resync.insert(k.first);pending[k.first]={};
        return std::string(request.save?"Settings saved. ":request.revert?"Saved settings selected. ":"Preview selected. ")+
            "Swap queued for the loaded actor. Check KineticRig.log for confirmation.";
    }
    void reset(){*this={};}
    void reload(const ResolveForm& resolve,bool loaded,RegionalFSMP allowed){
        installed={};desired.clear();saved.clear();editing.clear();policies.clear();pending.clear();
        if(!loaded||!std::filesystem::exists("Data/Scripts/DynamicHDT.pex")){reset();return;}
        selection=allowed;
        std::vector<std::string> issues;
        try{installed.read(plugins/"KineticRig"/"SMP",resolve,issues);}
        catch(const std::exception& e){installed={};log(e.what());}
        for(auto& text:issues)log(text);
        for(auto& [key,path]:installed.routes)try{
            auto src=installed.sources.at(key);
            Names bones;
            auto loose=std::filesystem::path("Data")/src;
            if(std::filesystem::is_regular_file(loose))bones=lab::read(loose).dynamic;
            else bones=lab::read(std::filesystem::path("Data")/path).dynamic;
            original[key]={src,std::move(bones)};
            if(!selection.active())continue;
            current.try_emplace(key,original.at(key));
            auto options=lab::load(settingsFile(path));
            desired[key]=prepare(key,options);
            saved[key]=editing[key]=options;
        }catch(const std::exception& e){log(std::format("Skipped map {}: {}",path,e.what()));}
        for(auto& [key,path]:current)pending[key.first]={};
        log(std::format("Indexed {} optional FSMP swaps",desired.size()));
    }
    void policy(Id id,const Drivers& choices,Clock::time_point now){
        if(saved.empty()||(!policies.contains(id)&&choices==Drivers{}))return;
        auto it=editing.lower_bound({id,{}});
        if(it==editing.end()||it->first.first!=id||policies[id]==choices)return;
        policies[id]=choices;
        for(;it!=editing.end()&&it->first.first==id;++it)try{
            desired[it->first]=prepare(it->first,it->second);
            pending[id]=now;resync.insert(id);
        }catch(const std::exception& e){log(e.what());}
    }
    void queue(Id id,Clock::time_point now,bool replaced=true){
        auto it=desired.lower_bound({id,{}});
        if(it==desired.end()||it->first.first!=id){
            auto tracked=current.lower_bound({id,{}});
            if(tracked!=current.end()&&tracked->first.first==id)pending[id]=now;
            return;
        }
        pending[id]=now+std::chrono::seconds(1);
        // A new equipment instance starts from the original XML again.
        for(;it!=desired.end()&&it->first.first==id;++it){
            auto& k=it->first;
            if(replaced&&!flights.contains(k))current[k]=original.at(k);
        }
        resync.insert(id);
    }
    bool busy(Id id)const{
        auto it=flights.lower_bound({id,{}});
        return pending.contains(id)||(it!=flights.end()&&it->first.first==id);
    }
    void update(Clock::time_point now){
        for(auto it=flights.begin();it!=flights.end();){
            auto& [key,f]=*it;int reply=f.reply->load();
            if(!reply&&now<f.deadline){++it;continue;}
            if(reply>0){
                if(f.restore)current.erase(key);else current[key]=f.target;
                log(std::format("FSMP {:08X} applied {}",key.first,f.target.path));
                pending[key.first]=now;
            }else{
                log(std::format("FSMP {:08X} {}. Check the active source XML and DynamicHDT version.",
                    key.first,reply?"rejected the swap":"did not confirm the swap"));
                if(!reply)current[key].bones.insert(f.target.bones.begin(),f.target.bones.end());
            }
            resync.insert(key.first);
            it=flights.erase(it);
        }
        if(!scenes::vm||pending.empty()||now<next)return;
        auto it=std::ranges::find_if(pending,[&](auto& e){return e.second<=now;});
        if(it==pending.end())return;
        Id id=it->first;pending.erase(it);
        auto actor=RE::TESForm::LookupByID<Actor>(id);
        if(!actor||!actor->Get3D(false)||actor->IsChild())return;
        for(auto i=original.lower_bound({id,{}});i!=original.end()&&i->first.first==id;++i){
            auto& [key,src]=*i;
            if(flights.contains(key))continue;
            bool restore=!desired.contains(key);
            if(restore&&!current.contains(key))continue;
            auto& from=current.contains(key)?current.at(key):src;
            auto& to=restore?src:desired.at(key);
            if(from.path==to.path){if(restore)current.erase(key);continue;}
            auto reply=std::make_shared<std::atomic_int>(0);
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new Status(reply));
            auto label=std::format("FSMP {:08X} {} -> {}",id,from.path,to.path);
            if(scenes::vm->DispatchStaticCall("DynamicHDT","SwapPhysicsFile",
                RE::MakeFunctionArguments(static_cast<Actor*>(actor),Text(from.path),Text(to.path),false,false),cb)){
                flights.emplace(key,Flight{to,reply,now+std::chrono::seconds(8),restore});
                log("Requested "+label);
            }else log("Unable to queue "+label);
            next=now+std::chrono::milliseconds(350);
        }
    }
};
