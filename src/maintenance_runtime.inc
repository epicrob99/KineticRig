// State members. Event sinks post IDs only. The game thread resolves them here.
maintenance::Keyboard keyboard;
maintenance::Schedule recovery;
std::atomic_uint resetEvents{0};
std::set<Id> furnitureEnds;
std::atomic_int manual{-1},backupRequest{0};
std::atomic_bool checkRequested=false;
std::vector<std::string> archives;
std::optional<snapshots::Plan> restorePlan;
int archiveIndex=0;
bool manage=false,autoEnabled=false;
std::string maintenanceReport;
Clock::time_point lastCheck{};
RE::NiPoint3 previousPosition{};
RE::TESObjectCELL* previousCell=nullptr;
std::set<Id> companions;
std::vector<maintenance::SceneReset> sceneSignals,sceneChecks;
bool watchParticipants()const{
    auto& cfg=configs.upkeep;
    if(cfg.automatic)for(auto why:{maintenance::sceneStart,maintenance::sceneChange,maintenance::sceneEnd})
        if(cfg.rules[why].scope==maintenance::target&&cfg.rules[why].delay>=0)return true;
    return false;
}
void captureParticipants(){
    std::vector<maintenance::SceneReset> signals;
    {std::lock_guard lock(guard);signals.swap(sceneSignals);}
    if(!watchParticipants())return;
    std::lock_guard lock(scenes::mutex);
    for(auto& e:signals){
        if(e.event==maintenance::sceneEnd){
            e.collect(recovery,configs.upkeep,scenes::members,Clock::now());
            std::erase_if(sceneChecks,[&](auto& p){return p.thread==e.thread;});
        }else if(sceneChecks.size()<128)sceneChecks.push_back(std::move(e));
    }
}
void announce(const std::string& text){
    log(text);
    {std::lock_guard lock(guard);maintenanceReport=text;}
    if(configs.upkeep.shortcuts.notify&&scenes::vm){
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
        scenes::vm->DispatchStaticCall("Debug","Notification",RE::MakeFunctionArguments(Text(text)),result);
    }
}
void signal(maintenance::Trigger why){resetEvents.fetch_or(1u<<int(why));}
void shortcut(RE::UI* ui){
    if(!configs.upkeep.shortcuts.enabled){keyboard.armed=false;return;}
    DWORD pid=0;auto hwnd=GetForegroundWindow();
    if(hwnd)GetWindowThreadProcessId(hwnd,&pid);
    bool allowed=pid==GetCurrentProcessId()&&!ui->IsMenuOpen(RE::Console::MENU_NAME)&&
        !ui->IsMenuOpen("RaceSex Menu")&&!ui->IsMenuOpen("InventoryMenu")&&!ui->IsMenuOpen("Dialogue Menu")&&
        !ui->IsMenuOpen("Loading Menu")&&!ui->IsMenuOpen("Main Menu")&&!ui->IsMenuOpen("BarterMenu")&&
        !ui->IsMenuOpen("ContainerMenu")&&!ui->IsMenuOpen("MagicMenu")&&!ui->IsMenuOpen("FavoritesMenu");
    auto key=keyboard.poll(configs.upkeep.shortcuts,allowed,[](int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;});
    if(!key)return;
    switch(*key){
    case maintenance::reload:reload=true;announce("Kinetic Rig reload requested.");break;
    case maintenance::inspect:inspectRequest=2;announce("Inspecting target. See Physics or KineticRig.log.");break;
    case maintenance::diagnose:checkRequested=true;break;
    case maintenance::backup:backupRequest=1;break;
    default:manual=int(*key);break;
    }
}
void filesTask(){
    int command=backupRequest.exchange(0);
    if(!command)return;
    auto root=plugins/"KineticRig";
    std::string report;
    try{
        flushSettings(true);
        std::lock_guard archiveLock(backupLock);
        if(writes.failed||writes.busy())throw std::runtime_error("Personal settings are still pending. Retry after saving.");
        std::optional<snapshots::Plan> plan;
        std::string selected;
        {
            std::lock_guard lock(guard);
            if(archiveIndex>=0&&size_t(archiveIndex)<archives.size())selected=archives[archiveIndex];
            if(command==4)plan=std::move(restorePlan);
            restorePlan.reset();
        }
        if(command==1)report="Backup saved: "+snapshots::save(root);
        if(command==2)report="Backups in KineticRig/Backups/Profiles";
        if(command==3){
            plan=snapshots::preview(root,selected);
            report=plan->summary();
            for(auto& [name,data]:plan->after){
                if(!plan->before.contains(name))log("Restore would add "+name);
                else if(plan->before.at(name)!=data)log("Restore would replace "+name);
            }
        }
        if(command==4){
            if(!plan||plan->name!=selected)throw std::runtime_error("Select a backup and preview again.");
            report="Restored. Recovery copy: "+snapshots::restore(root,*plan);
            reload=true;plan.reset();
        }
        auto found=snapshots::list(root);
        auto i=std::ranges::find(found,selected);
        std::lock_guard lock(guard);
        archiveIndex=i==found.end()?0:int(i-found.begin());
        archives=std::move(found);restorePlan=std::move(plan);
    }catch(const std::exception& e){report=e.what();}
    announce(report);
}
bool resetActor(Id id,unsigned engines){
    auto actor=RE::TESForm::LookupByID<Actor>(id);
    if(!actor||!actor->Get3D(false)||!eligible(actor))return false;
    bool changed=false;
    if(engines&maintenance::native)if(auto it=crowd.find(id);it!=crowd.end()){
        it->second.dirty=true;changed=true;ticks=0;
    }
    if((engines&maintenance::smp)&&smpLoaded&&scenes::vm&&std::filesystem::exists("Data/Scripts/DynamicHDT.pex")){
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
        if(scenes::vm->DispatchStaticCall("DynamicHDT","ResetPhysics",
            RE::MakeFunctionArguments(static_cast<Actor*>(actor),false),result)){
            smp.queue(id,Clock::now());changed=true;
        }
    }
    if(changed)log(std::format("Reset request {:08X} engine mask {}",id,engines));
    return changed;
}
void checkRigs(bool notify){
        unsigned invalid=0,unweighted=0,missing=0,external=0;
        for(auto& [id,rig]:crowd){
            if(rig.info.body=="himbo"&&!rig.info.himboMask)++unweighted;
            if(rig.external)++external;
            for(auto& b:rig.bones){
                if(!b.object||b.object->parent!=b.boundParent){++missing;continue;}
                auto p=b.object->local.translate;
                if(!std::isfinite(p.x+p.y+p.z))++invalid;
            }
        }
        auto summary=std::format("Checked {} rigs, {} external. {} invalid transforms, {} detached bones, {} unweighted HIMBO rigs, {} warnings, {} conflicts.",
            crowd.size(),external,invalid,missing,unweighted,configs.warnings.size(),configs.conflicts.size());
        if(notify)announce(summary);else log(summary);
        for(auto& s:configs.warnings)log(s);
        for(auto& s:configs.conflicts)log(s);
}
void service(Actor* player,Clock::time_point now){
    if(checkRequested.exchange(false))checkRigs(true);
    int scope=manual.exchange(-1);
    if(resetPlayer.exchange(false))scope=maintenance::player;
    if(scope>=0){
        unsigned n=0;
        if(scope==maintenance::target){
            auto ref=RE::Console::GetSelectedRef();
            if(!ref||!ref->As<Actor>())if(auto pick=RE::CrosshairPickData::GetSingleton())ref=pick->GetActiveTarget().get();
            if(ref&&ref->As<Actor>())n=resetActor(ref->GetFormID(),maintenance::both);
        }else{
            n=resetActor(player->GetFormID(),maintenance::both);
            if(scope!=maintenance::player)for(auto& [id,rig]:crowd)
                if(id!=player->GetFormID()&&(scope==maintenance::nearby||rig.info.teammate))n+=resetActor(id,maintenance::both);
        }
        announce(std::format("Physics reset requested for {} actors.",n));
    }
    auto& cfg=configs.upkeep;
    if(!cfg.automatic){resetEvents=0;return;}
    if(now-lastCheck>=std::chrono::milliseconds(250)){
        auto cell=player->GetParentCell();auto pos=player->GetPosition();
        if(previousCell&&cell==previousCell&&previousPosition.GetSquaredDistance(pos)>2048.f*2048.f)signal(maintenance::teleport);
        previousPosition=pos;previousCell=cell;lastCheck=now;
        std::set<Id> present;
        for(auto& [id,rig]:crowd){
            if(!rig.info.player&&!rig.info.teammate&&cfg.rules[maintenance::guard].scope!=maintenance::nearby)continue;
            if(rig.info.teammate){
                present.insert(id);
                if(!companions.contains(id))recovery.queue(cfg,maintenance::follower,id,false,true,now);
            }
            if(cfg.rules[maintenance::guard].delay<0||(!rig.info.player&&cfg.rules[maintenance::guard].scope==maintenance::player))continue;
            auto actor=RE::TESForm::LookupByID<Actor>(id);
            if(!actor||!rig.root||actor->Get3D(false)!=rig.root.get())continue;
            auto position=actor->GetPosition();
            bool still=rig.guardPosition&&position.GetSquaredDistance(*rig.guardPosition)<1.f&&!actor->IsInCombat()&&!rig.info.inScene;
            rig.guardPosition=position;
            for(auto& b:rig.bones)if(b.applied&&b.slot>=0&&b.object&&b.object->parent==b.boundParent){
                auto d=b.object->local.translate-b.base.translate;
                auto fault=rig.monitors[b.slot].sample(cfg.monitor,now,{d.x,d.y,d.z},still);
                if(fault!=maintenance::Fault::none){
                    constexpr const char* why[]={"none","nonfinite","blowout","jitter","stuck"};
                    log(std::format("Guard {:08X} {} / {}",id,b.key,why[int(fault)]));
                    recovery.queue(cfg,maintenance::guard,id,rig.info.player,rig.info.teammate,now);break;
                }
            }
        }
        companions=std::move(present);
        if(!sceneChecks.empty()){
            std::lock_guard lock(scenes::mutex);
            std::erase_if(sceneChecks,[&](auto& check){
                if(now-check.at>std::chrono::seconds(4))return true;
                check.collect(recovery,cfg,scenes::members,now);return false;
            });
        }
    }
    if(crowd.empty())return;
    auto bits=resetEvents.exchange(0);
    if(bits)for(int i=0;i<maintenance::triggerCount;++i)if(bits&(1u<<i)){
        if(cfg.rules[i].scope==maintenance::target)continue;
        recovery.queue(cfg,maintenance::Trigger(i),player->GetFormID(),true,false,now);
        for(auto& [id,rig]:crowd)if(!rig.info.player)recovery.queue(cfg,maintenance::Trigger(i),id,false,rig.info.teammate,now);
    }
    recovery.run(now,[&](Id id){return crowd.contains(id)&&!smp.busy(id);},
        [&](Id id,unsigned e){return resetActor(id,e);},
        [&](Id id){announce(std::format("Frequent resets on {:08X}. Automatic resets paused for {} minutes for this actor.",id,cfg.limits.pause));},cfg.limits);
}
