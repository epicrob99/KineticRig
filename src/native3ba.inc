// All game objects below are accessed during the SKSE game-thread task.
// Papyrus and menu callbacks only publish scalar values and form IDs.
namespace native3 {
using namespace kr::bridge;
using Quest=RE::TESQuest;
using Armor=RE::TESObjectARMO;
using List=RE::BGSListForm;
using Spell=RE::SpellItem;
struct Shared {
    std::mutex mutex;
    bool installed=false,forceFix=false,ready=false,changed=false,waiting=false;
    int token=0;
    bool retryRequested=false;
    std::string problem;
    ID quest=0,list=0;
    std::array<ID,24> expected{};
    bool confirmClear=false;
    Settings config;
    std::vector<Request> work;
    std::vector<std::pair<ID,std::string>> actors;
    std::string status="Waiting for a game.";
} shared;
VM* vm=nullptr;
Quest* controller=nullptr;
List* list=nullptr;
std::array<Armor*,20> items{};
std::array<Spell*,3> spells{};
constexpr ID armors[]={0x801,0x81b,0x82a,0x82f,0x803,0x81c,0x82b,0x830,
    0x805,0x81d,0x82c,0x831,0x80b,0x81e,0x82d,0x832,0x80c,0x81f,0x82e,0x833};
constexpr ID magic[]={0x807,0x80d,0x84c};
int session=0,revision=0;
Handshake handshake;
bool running=false,failed=false,fixInstalled=false,smp=false;
Clock::time_point retry{},resetAt{};
Settings cfg;
void message(std::string text){
    log("3BA: "+text);
    std::lock_guard lock(shared.mutex);shared.status=std::move(text);
}
template<class... Args> bool call(const char* method,Args... args){
    if(!controller||!vm)return false;
    auto policy=vm->GetObjectHandlePolicy();if(!policy)return false;
    auto h=policy->GetHandleForObject(controller->GetFormType(),controller);
    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
    return vm->DispatchMethodCall(h,"Mus3BAddonMCM",method,RE::MakeFunctionArguments(int(session),std::move(args)...),result);
}
bool current(Static*,int token){
    std::lock_guard lock(shared.mutex);
    return token>0&&token==shared.token;
}
void problem(Static*,int token,int reason){
    std::lock_guard lock(shared.mutex);
    if(!token||token!=shared.token||shared.ready||shared.waiting)return;
    shared.problem=reason==1?"Mus3BAddonMCM not bound to 3BBB.esp quest 815.":
        reason==2?"Mus3BPhysicsManager missing on quest 84A.":"ActorPhysicsList 849 unavailable.";
    shared.status=shared.problem;
}
bool attach(Static*,int token,Quest* quest,List* actors,std::vector<int> v,std::vector<RE::TESForm*> forms){
    std::lock_guard lock(shared.mutex);
    if(token!=shared.token||!token||shared.ready||shared.waiting)return false;
    auto reject=[](std::string why){shared.status=shared.problem=std::move(why);return false;};
    if(!quest||quest->GetFormID()!=shared.quest)return reject("Unexpected 3BA controller quest.");
    if(!actors||actors->GetFormID()!=shared.list)return reject("Unexpected 3BA actor list.");
    if(v.size()!=bridge::count||forms.size()!=shared.expected.size())return reject("3BA script version mismatch. Reinstall the native scripts.");
    Settings value;std::copy(v.begin(),v.end(),value.v.begin());
    if(!value.valid())return reject("Invalid saved 3BA keys, cup, slot or switch values.");
    for(size_t i=0;i<forms.size();++i)if(!forms[i]||forms[i]->GetFormID()!=shared.expected[i])
        return reject(std::format("3BA record {} differs from 3BBB.esp. Expected {:08X}, got {:08X}.",
            i,shared.expected[i],forms[i]?forms[i]->GetFormID():0));
    shared.config=value;shared.waiting=true;return true;
}
void request(Static*,Actor* actor,int op,int bits){
    std::lock_guard lock(shared.mutex);
    if(!shared.token||op<0||op>npcMagic||bits<0||bits>127||shared.work.size()>=4096)return;
    if(!shared.ready&&op==restoreAll)return; // Initial snapshot is automatic.
    shared.work.push_back({actor?actor->GetFormID():0,op,bits});
}
void begin(){
    if(!shared.installed)return;
    controller=nullptr;list=nullptr;running=failed=false;handshake.restart();revision=0;
    retry=resetAt={};cfg={};nativeOwners={};
    static unsigned generation=unsigned(GetTickCount64())&0x3fffffff;
    session=int(generation=generation%0x7ffffffe+1);
    std::lock_guard lock(shared.mutex);
    shared.ready=shared.changed=shared.waiting=false;shared.work.clear();shared.actors.clear();
    shared.retryRequested=false;shared.problem.clear();shared.confirmClear=false;shared.token=session;shared.quest=shared.list=0;shared.status="Waiting for 3BA quest data.";
}
template<class T> T* lookup(ID local){
    auto data=RE::TESDataHandler::GetSingleton();
    return data?data->LookupForm<T>(local,"3BBB.esp"):nullptr;
}
std::optional<int> readFile(){
    std::ifstream file(plugins/"StorageUtilData/CBBE 3BA/PhysicsManager.json",std::ios::binary);
    if(!file)return {};
    std::string buf(65537,'\0');file.read(buf.data(),buf.size());buf.resize(file.gcount());
    return readGroups(buf);
}
bool detect(){
    controller=lookup<Quest>(0x815);list=lookup<List>(0x849);
    if(!controller||!list||!lookup<Quest>(0x84a))return false;
    for(int i=0;i<20;i++)if(!(items[i]=lookup<Armor>(armors[i])))return false;
    for(int i=0;i<3;i++)if(!(spells[i]=lookup<Spell>(magic[i])))return false;
    smp=GetModuleHandleW(L"hdtSMP64.dll")!=nullptr;
    fixInstalled=GetModuleHandleW(L"OBody.dll")||RE::TESDataHandler::GetSingleton()->LookupModByName("OBody.esp");
    std::lock_guard lock(shared.mutex);
    for(int i=0;i<20;i++)shared.expected[i]=items[i]->GetFormID();
    for(int i=0;i<3;i++)shared.expected[i+20]=spells[i]->GetFormID();
    shared.expected[23]=lookup<Quest>(0x84a)->GetFormID();
    shared.quest=controller->GetFormID();shared.list=list->GetFormID();return true;
}
void queueReset(){
    if(smp&&cfg.fix(fixInstalled,shared.forceFix))resetAt=Clock::now()+std::chrono::milliseconds(250);
}
void refreshList(){
    std::vector<std::pair<ID,std::string>> rows;
    for(ID id:nativeOwners.listed){
        auto a=RE::TESForm::LookupByID<Actor>(id);
        auto name=a?a->GetName():nullptr;
        rows.emplace_back(id,std::format("{} [{:08X}]",name&&*name?name:"Unloaded actor",id));
    }
    std::lock_guard lock(shared.mutex);shared.actors.swap(rows);
}
void dirty(ID id,bool refit=false){
    auto& s=state();
    if(auto it=s.crowd.find(id);it!=s.crowd.end()){
        auto& rig=it->second;
        rig.resync=true;
        if(refit){rig.nextMesh={};rig.inspect={};}
    }
}
void restore(){
    std::set<ID> snapshot;
    list->ForEachForm([&](RE::TESForm* f){
        if(f&&f->As<Actor>())snapshot.insert(f->GetFormID());
        return RE::BSContainer::ForEachResult::kContinue;
    });
    auto prior=nativeOwners.listed;
    for(auto id:prior)if(!snapshot.contains(id)&&nativeOwners.assign(id,false,0))dirty(id,true);
    for(auto id:snapshot)if(nativeOwners.assign(id,true,smp?cfg.groups():0))dirty(id,true);
    // Restoring the saved mask changes no equipment. A global SMP reset here
    // also restarts unrelated wigs and cloth every time a save is loaded.
    refreshList();
    if(cfg[checks])log(std::format("3BA restored {} assignments, group mask {}, SMP {}, OBody {}",
        snapshot.size(),cfg.groups(),smp,fixInstalled));
}
void store(){
    if(!call("KRSave",++revision,std::vector<int>(cfg.v.begin(),cfg.v.end())))
        message("Could not write settings to the 3BA quest. Check script priority.");
}
bool syncList(Actor* actor,bool on){
    if(!call("KRList",actor,on)){message("Cannot update 3BA FormList. Check script priority.");return false;}
    return true;
}
void setMagic(bool playerSpells,bool on){
    auto player=RE::PlayerCharacter::GetSingleton();
    for(int k=playerSpells?0:1;k<(playerSpells?1:3);k++){
        if(on&&!player->HasSpell(spells[k]))player->AddSpell(spells[k]);
        if(!on&&player->HasSpell(spells[k]))player->RemoveSpell(spells[k]);
    }
}
void settings(Settings value,bool initial=false){
    if(!value.valid())return;
    if(!initial){
        if(cfg[playerSpell]!=value[playerSpell])setMagic(true,value[playerSpell]);
        if(cfg[npcSpell]!=value[npcSpell])setMagic(false,value[npcSpell]);
    }
    bool regroup=cfg.groups()!=value.groups();
    cfg=value;
    if(regroup&&!initial){
        for(ID id:nativeOwners.listed)if(nativeOwners.assign(id,true,smp?cfg.groups():0))dirty(id,true);
    }
    if(!cfg.fix(fixInstalled,shared.forceFix))resetAt={};
    store();
}
bool bootstrap(){
    auto now=Clock::now();
    auto ui=RE::UI::GetSingleton();
    if(!ui||ui->GameIsPaused()||ui->IsMenuOpen("Loading Menu")){retry=now;return false;}
    {
        std::lock_guard lock(shared.mutex);
        if(shared.retryRequested){
            shared.retryRequested=false;handshake.restart();shared.problem.clear();
            if(failed){controller=nullptr;failed=false;}
        }
    }
    if(failed)return false;
    if(!controller){
        if(!detect()){
            failed=true;message("Unsupported or missing 3BBB.esp. Disable the optional overlay.");return false;
        }
        // Reserve the saved list immediately, before the first solve.
        if(auto group=readFile())cfg.groups(*group);
        restore();resetAt={};
    }
    std::optional<Settings> incoming;
    {
        std::lock_guard lock(shared.mutex);
        if(shared.waiting){incoming=shared.config;shared.waiting=false;}
    }
    if(incoming){
        bool missing=false;
        if(!(*incoming)[overrideGroups]){
            if(auto group=readFile())incoming->groups(*group);else missing=true;
        }
        settings(*incoming,true);restore();running=true;
        {
            std::lock_guard lock(shared.mutex);
            shared.config=cfg;shared.ready=true;
        }
        message(std::format("3BA ready. SMP {}. OBody {}.{}",
            smp?"loaded":"unavailable",fixInstalled?"detected":"not detected",
            missing?" JSON missing or invalid. Using saved groups.":""));
        return true;
    }
    const float elapsed=std::chrono::duration<float>(now-retry).count();retry=now;
    if(handshake.due(elapsed)){
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
        bool dispatched=handshake.fallback()?vm&&vm->DispatchStaticCall("KineticRig3BA","Bootstrap",
            RE::MakeFunctionArguments(int(session)),result):call("KRLoad");
        std::string status;
        {
            std::lock_guard lock(shared.mutex);
            status=!shared.problem.empty()?shared.problem:!dispatched?"Papyrus dispatch failed. Check the 3BA controller and script versions.":
                handshake.attempts>=12?"Waiting for Papyrus. Check Mus3BAddonMCM.pex and Papyrus.0.log. Retrying every 15 seconds.":
                "Waiting for the 3BA quest to finish loading.";
            shared.status=status;
        }
        if(handshake.attempts<=12||handshake.attempts%20==0)
            log(std::format("3BA attempt {} via {} (dispatched={}) / {}",handshake.attempts,
                handshake.fallback()?"Bootstrap":"KRLoad",dispatched,status));
    }
    return false;
}
// Only the twenty dedicated records from 3BBB.esp may be changed.
bool equip(Actor* actor,Armor* wanted){
    auto mgr=RE::ActorEquipManager::GetSingleton();if(!mgr)return false;
    auto inv=actor->GetInventoryCounts([](auto& item){
        return std::find(items.begin(),items.end(),&item)!=items.end();
    });
    for(auto* item:items){
        auto it=inv.find(item);
        if(item==wanted||it==inv.end()||it->second<=0)continue;
        if(actor->GetWornArmor(item->GetFormID()))
            mgr->UnequipObject(actor,item,nullptr,1,nullptr,false,true,false,true);
        if(actor->GetWornArmor(item->GetFormID()))return false;
        actor->RemoveItem(item,it->second,RE::ITEM_REMOVE_REASON::kRemove,nullptr,nullptr);
    }
    if(!wanted||actor->GetWornArmor(wanted->GetFormID()))return true;
    bool created=inv[wanted]<=0;
    if(created)actor->AddObjectToContainer(wanted,nullptr,1,nullptr);
    mgr->EquipObject(actor,wanted,nullptr,1,nullptr,false,true,false,true);
    if(actor->GetWornArmor(wanted->GetFormID()))return true;
    if(created)actor->RemoveItem(wanted,1,RE::ITEM_REMOVE_REASON::kRemove,nullptr,nullptr);
    return false;
}
void resetBones(ID id,int bits){
    // Never force arbitrary skeleton coordinates onto an OBody mesh.
    auto& s=state();auto it=s.crowd.find(id);if(it==s.crowd.end())return;
    MotionMask selected;merge(selected,bits);
    for(auto& bone:it->second.bones)if(!selected.allows(bone.key)){
        bone.release();
        if(bone.slot>=0)bone.token=s.serial=s.serial%16000000+1;
    }
    dirty(id,true);
}
void actorRequest(Actor* actor,int op,int bits){
    auto id=actor->GetFormID();
    bool player=actor==RE::PlayerCharacter::GetSingleton();
    if(op==claimGroup||op==releaseGroup||op==resetGroup){
        bits&=cfg.groups()|scene;
        if(!bits)return;
        if(op!=resetGroup&&nativeOwners.change(id,bits,op==claimGroup))dirty(id);
        if(op!=releaseGroup&&(cfg[reset]||bits==scene))resetBones(id,bits);
        return;
    }
    bool listed=nativeOwners.listed.contains(id);
    if(op==take||op==leave||op==adopt||op==forget){
        bool on=op==take||op==adopt;
        if(!bits&&listed!=on&&!syncList(actor,on))return;
        if(on&&cfg[reset])resetBones(id,cfg.groups());
        if(bits){
            if(nativeOwners.change(id,cfg.groups(),on))dirty(id,true);
        }else if(nativeOwners.assign(id,on,cfg.groups()))dirty(id,true);
        return;
    }
    if(op==multi&&player)return;
    Armor* worn=nullptr;
    for(auto item:items)if(actor->GetWornArmor(item->GetFormID())){worn=item;break;}
    op=resolve(op,listed,worn!=nullptr,cfg[addMultiple]!=0);
    if(op!=add&&op!=drop)return;
    bool on=op==add;
    auto base=actor->GetActorBase();
    if(on&&!canAdd(cfg,player,base&&base->GetSex()==RE::SEX::kFemale,smp)){
        message(smp?"Actor filtered by the 3BA gender setting.":"Cannot enable SMP. hdtSMP64.dll is not loaded.");return;
    }
    auto wanted=on?items[cfg.armor(player)]:nullptr;
    // Preflight before resetting bones, unequipping items or changing the list.
    if(wanted){
        auto slot=blockedSlot(wanted->GetSlotMask().underlying(),items,[&](unsigned part){
            return actor->GetWornArmor(static_cast<RE::BGSBipedObjectForm::BipedObjectSlot>(part));
        });
        if(slot){
            message(std::format("3BA slot {} is occupied. Choose another collision armor slot. Assignment retained.",slot));
            return;
        }
    }
    if(on&&cfg[reset])resetBones(id,cfg.groups());
    if(!equip(actor,wanted)){
        if(worn!=wanted)equip(actor,worn);
        message("3BA switch failed. Check slot conflicts or choose another slot. Assignment retained.");return;
    }
    if(listed!=on&&!syncList(actor,on)){equip(actor,worn);return;}
    nativeOwners.assign(id,on,on?cfg.groups():0);dirty(id,true);
    if(worn!=wanted)queueReset();
    if(cfg[notifications]){
        auto name=actor->GetName();
        auto info=std::format("{}: {}",name?name:"Actor",on?"3BA SMP":"Kinetic Rig");
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
        vm->DispatchStaticCall("Debug","Notification",RE::MakeFunctionArguments(Text(info)),result);
    }
}
void handle(Request r){
    int op=r.op;
    if(op==restoreAll){restore();return;}
    if(op==releaseAll||op==clearList){
        auto copy=nativeOwners.listed;
        for(auto id:copy){
            if(op==releaseAll){nativeOwners.change(id,all,false);dirty(id);}
            else if(auto a=RE::TESForm::LookupByID<Actor>(id))actorRequest(a,drop,0);
        }
        return;
    }
    if(op==castArea){call("KRCast");return;}
    if(op==saveGroups||op==reloadGroups||op==resetFlag||op==playerMagic||op==npcMagic){
        Settings next=cfg;
        if(op==reloadGroups){
            auto mask=readFile();
            if(!mask){message("Cannot read all six 3BA groups. Current settings retained.");return;}
            next.groups(*mask);next[overrideGroups]=0;
        }else if(op==saveGroups){next.groups(r.bits);next[overrideGroups]=1;}
        else next[op==resetFlag?reset:op==playerMagic?playerSpell:npcSpell]=r.bits!=0;
        settings(next);
        std::lock_guard lock(shared.mutex);if(!shared.changed)shared.config=cfg;
        return;
    }
    if(auto actor=RE::TESForm::LookupByID<Actor>(r.id))actorRequest(actor,op,r.bits);
}
void tick(){
    if(!shared.installed||!session||!state().active||!RE::PlayerCharacter::GetSingleton())return;
    if((running&&failed)||(!running&&!bootstrap()))return;
    std::vector<Request> work;
    std::optional<Settings> updated;
    auto ui=RE::UI::GetSingleton();
    {
        std::lock_guard lock(shared.mutex);
        if(shared.changed){updated=shared.config;shared.changed=false;}
        if(ui&&!ui->GameIsPaused())work.swap(shared.work);
    }
    if(updated)settings(*updated);
    for(auto r:work)handle(r);
    if(!work.empty())refreshList();
    if(resetAt!=Clock::time_point{}&&Clock::now()>=resetAt&&ui&&!ui->GameIsPaused()){
        resetAt={};
        if(smp&&cfg.fix(fixInstalled,shared.forceFix)){
            RE::Console::ExecuteCommand("smp reset");
            if(cfg[checks])log("3BA: issued coalesced OBody SMP reset");
        }
    }
}
struct Input final:RE::BSTEventSink<RE::InputEvent*>{
    RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* events,RE::BSTEventSource<RE::InputEvent*>*)override{
        constexpr auto resume=RE::BSEventNotifyControl::kContinue;
        auto ui=RE::UI::GetSingleton();
        if(!events||!ui||ui->GameIsPaused()||ui->IsMenuOpen(RE::Console::MENU_NAME)||!state().active)return resume;
        std::lock_guard lock(shared.mutex);
        if(!shared.ready)return resume;
        for(auto e=*events;e;e=e->next){
            if(e->GetEventType()!=RE::INPUT_EVENT_TYPE::kButton)continue;
            auto key=e->AsButtonEvent();if(!key||!key->IsDown())continue;
            int code=int(key->GetIDCode());
            if(e->GetDevice()==RE::INPUT_DEVICE::kMouse)code+=256;
            else if(e->GetDevice()==RE::INPUT_DEVICE::kGamepad)code=int(SKSE::InputMap::GamepadMaskToKeycode(code));
            else if(e->GetDevice()!=RE::INPUT_DEVICE::kKeyboard)continue;
            if(code<0||code>=282||shared.work.size()>=4096)continue;
            auto& v=shared.config;
            if(code==v[playerKey])shared.work.push_back({0x14,toggle});
            else if(code==v[npcKey]){
                if(v[multiple])shared.work.push_back({0,castArea});
                else if(auto pick=RE::CrosshairPickData::GetSingleton()){
                    auto target=pick->GetActiveTarget().get();
                    if(target&&target->As<Actor>()&&target->GetFormID()!=0x14)
                        shared.work.push_back({target->GetFormID(),toggle});
                }
            }
        }
        return resume;
    }
};
bool validOverlay(){
    for(auto name:{"Mus3BAddonMCM","Mus3BPhysicsManager","MusSOSManagerGlobal","KineticRig3BA"}){
        std::ifstream file(std::filesystem::path("Data/Scripts")/(std::string(name)+".pex"),std::ios::binary);
        std::string data(65536,'\0');file.read(data.data(),data.size());data.resize(file.gcount());
        auto text=lower(data);
        if(!text.contains("kineticrig3ba")||(std::string_view(name)=="KineticRig3BA"&&!text.contains("bootstrap"))||
            (std::string_view(name)=="Mus3BAddonMCM"&&!text.contains("krload"))){
            log(std::format("3BA bridge file missing or overwritten: {}.pex",name));return false;
        }
    }
    return true;
}
void init(VM* machine){
    vm=machine;
    auto marker=plugins/"KineticRig/Native3BA.ini";
    shared.installed=std::filesystem::exists(marker);
    if(!shared.installed)return;
    if(!validOverlay()){
        shared.installed=false;message("Missing or overridden 3BA scripts. Check MO2 conflicts.");return;
    }
    shared.forceFix=GetPrivateProfileIntW(L"Native3BA",L"ForceOBodyFix",0,std::filesystem::absolute(marker).c_str())!=0;
    vm->RegisterFunction("Problem","KineticRig3BA",problem);
    vm->RegisterFunction("Attach","KineticRig3BA",attach);
    vm->RegisterFunction("Current","KineticRig3BA",current);
    vm->RegisterFunction("Request","KineticRig3BA",request);
    log("Optional native 3BA bridge enabled");
}
void draw(MenuPage& page){
    std::lock_guard lock(shared.mutex);
    drawControls(page,shared);
    if(shared.installed&&!shared.ready&&page.small("Retry 3BA connection")){
        shared.retryRequested=true;shared.status="Resume gameplay to retry.";
    }
}
} // namespace native3
