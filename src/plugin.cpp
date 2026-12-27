#include "SKSE/Impl/PCH.h"
#include "SKSE/API.h"
#include "SKSE/Events.h"
#include "RE/B/BSTEvent.h"
#include "SKSE/Interfaces.h"
#include "SKSE/Logger.h"
#include "RE/A/Actor.h"
#include "RE/P/PlayerCamera.h"
#include "RE/T/TESDataHandler.h"
#include "RE/T/TESFaction.h"
#include "RE/T/TESClass.h"
#include "assignments.hpp"
#include "RE/T/TESFile.h"
#include <bitset>
#include <bit>
#include "addon.hpp"
#include "RE/P/PlayerCharacter.h"
#include "RE/P/ProcessLists.h"
#include "RE/N/NiNode.h"
#include "RE/B/BSFlattenedBoneTree.h"
#include "RE/T/TESNPC.h"
#include "RE/T/TESRace.h"
#include "RE/T/TESObjectARMO.h"
#include "RE/T/TESObjectARMA.h"
#include "RE/C/ConcreteFormFactory.h"
#include "RE/S/ScriptEventSourceHolder.h"
#include "RE/T/TESEquipEvent.h"
#include "RE/T/TESFurnitureEvent.h"
#include "RE/M/MenuOpenCloseEvent.h"
#include "snapshots.hpp"
#include "RE/B/BGSKeyword.h"
#include "RE/U/UI.h"
#include "RE/I/IVirtualMachine.h"
#include "RE/N/NativeFunction.h"
#include "RE/P/PackUnpackImpl.h"
#include "RE/F/FormTraits.h"
#include "RE/B/BSGeometry.h"
#include "RE/N/NiSkinInstance.h"
#include "RE/N/NiSkinData.h"
#include "fit.hpp"
#include "capture.hpp"
#include "compat.hpp"
#include "grip.hpp"
#include "options_ui.hpp"
#include "bone_editor.hpp"
#include "vr_panel.hpp"
#include "ini_writes.hpp"
#include "scheduler.hpp"
#include "motion_check.hpp"
#include "live_files.hpp"
#include "region_editor.hpp"
#include "smp_maps.hpp"
#include "smp_lab.hpp"
#include "smp_controls.hpp"
#include "RE/B/BSTimer.h"
#include "sbp.hpp"
#include "startup_log.hpp"
#include "integration_ui.hpp"
#include "SKSE/InputMap.h"
#include "RE/B/BGSListForm.h"
#include "RE/A/ActorEquipManager.h"
#include "RE/B/BSInputDeviceManager.h"
#include "RE/B/ButtonEvent.h"
#include "RE/C/Console.h"
#include "RE/C/CrosshairPickData.h"
#include "RE/T/TESQuest.h"
#include "RE/S/SpellItem.h"
#include "RE/I/IStackCallbackFunctor.h"
#include "RE/I/IObjectHandlePolicy.h"
#include "RE/F/FunctionArguments.h"
#include "RE/I/ItemRemoveReason.h"
#include "RE/M/Misc.h"
#include <Windows.h>
#include <atomic>
#include <chrono>
#include <fstream>
#include <mutex>
#include <ranges>
#include <utility>
#include <functional>
#include <unordered_map>

using namespace kr;
namespace {
using Clock=std::chrono::steady_clock;
using Object=RE::NiAVObject;
using Actor=RE::Actor;
using Id=RE::FormID;
using Static=RE::StaticFunctionTag;
using Text=RE::BSFixedString;
using Array=std::vector<float>;
using VM=RE::BSScript::IVirtualMachine;
constexpr auto script="KineticRigNative";
const std::filesystem::path plugins="Data/SKSE/Plugins";
StartupLog journal;
std::atomic_bool startupComplete=false;
void log(std::string line){journal.record(line);}
bridge::Owners nativeOwners;
#include "mesh.inc"
#include "runtime_filters.inc"
#include "smp_runtime.inc"
#include "gt_preview.inc"
// An XPMSSE skeleton can have dozens of empty MOV placement nodes.
// Reserve motion jobs only for branches currently carrying a mesh.
bool equippedGeometry(Object* object,unsigned depth=0){
    if(!object||depth>10)return false;
    if(object->AsGeometry())return true;
    if(auto node=object->AsNode())for(auto& child:node->GetChildren())
        if(child&&equippedGeometry(child.get(),depth+1))return true;
    return false;
}
struct Bone {
    grip::Arm arm=grip::Arm::none;
    SpherePair authored{};
    Rule rule;
    int region=-1;
    std::string key;
    RE::NiPointer<Object> object;
    RE::NiTransform base,last,world,parentWorld,rest;
    bool displaced()const{
        if(!breast||!rule.moving||!object->parent||object->parent!=boundParent)return false;
        const auto& local=object->local;
        float d=applied&&local.translate==last.translate?0.f:local.translate.GetSquaredDistance(rest.translate);
        float r=0;
        if(!applied||local.rotate!=last.rotate)for(int i=0;i<3;++i)for(int j=0;j<3;++j){
            float diff=local.rotate.entry[i][j]-rest.rotate.entry[i][j];
            r+=diff*diff;
        }
        return interactionMoved(d,r);
    }
    unsigned token=0;
    bool applied=false,changed=false,wanted=false,valid=false;
    int chain=-1;
    bool inherits=false;
    ParentPath<Object> path;
    RE::NiTransform priorParent,priorWorld;
    HeldPose held;
    int label=0,slot=-1;
    bool breast=false;
    static inline std::bitset<BONES> occupied;
    static inline unsigned nextFree=0;
    static inline unsigned activeAttachments=0;
    bool attachment=false,equipment=false;
    Object* boundParent=nullptr;
    float originalDrive=1;
    void freeSlot(){
        if(slot<0)return;
        if(attachment)--activeAttachments;
        occupied.reset(slot);slot=-1;
    }
    void reserve(){
        for(unsigned step=0;step<BONES;++step){
            auto i=(nextFree+step)%BONES;
            if(!occupied[i]){occupied.set(i);slot=int(i);nextFree=(i+1)%BONES;return;}
        }
        throw std::runtime_error("Motion capacity exceeded");
    }
    void capture(){
        auto& current=object->local;
        if(!applied||current.translate!=last.translate)base.translate=current.translate;
        if(!applied||current.rotate!=last.rotate)base.rotate=current.rotate;
        base.scale=current.scale;

    }
    void update(){
        RE::NiUpdateData data{};
        data.flags.set(RE::NiUpdateData::Flag::kDirty);
        object->UpdateDownwardPass(data,0);
    }
    void release(){
        if(!applied)return;
        if(!object||!object->parent||object->parent!=boundParent){applied=false;return;}
        if(object->local.translate==last.translate)object->local.translate=base.translate;
        if(object->local.rotate==last.rotate)object->local.rotate=base.rotate;
        applied=false;update();
    }
    void apply(const Pose& out,const Body& job,bool fresh,bool batch){
        changed=false;
        if(!object->parent||object->parent!=boundParent||!compat::safePose(out)){release();return;}
        if(fresh)held={job.basis,job.target,out};
        auto& current=object->local;
        RE::NiMatrix3 rotation;
        int row=0;
        for(auto q:{out.rx,out.ry,out.rz}){
            rotation.entry[row][0]=q.x;rotation.entry[row][1]=q.y;rotation.entry[row++][2]=q.z;
        }
        auto next=base;
        next.translate+=RE::NiPoint3{out.offset.x,out.offset.y,out.offset.z};
        next.rotate=base.rotate*rotation;
        if(batch&&applied&&current==next&&last==next&&object->parent->world==priorParent&&object->world==priorWorld)return;
        current=last=next;applied=changed=true;
        if(!batch)update();
    }
};
struct Skeleton {
    RE::NiPointer<Object> root;
    std::vector<Bone> bones;
    std::vector<size_t> sources,attachments;
    int requested=0;
    bool granted=false,behind=false,wake=true;
    float squared=0;
    uint64_t morphKey=0;
    void topology(){
        std::unordered_map<Object*,int> indexes;
        for(int i=0;i<int(bones.size());++i){
            auto& b=bones[i];indexes.emplace(b.object.get(),i);
            if(b.rule.source)sources.push_back(i);
            if(b.attachment)attachments.push_back(i);
            auto& key=b.key;
            if(key.size()==10&&(key.starts_with("l breast0")||key.starts_with("r breast0"))&&
               key.back()>='1'&&key.back()<='3')b.chain=(key[0]=='r'?3:0)+key.back()-'1';
        }
        auto index=[&](Object* p){
            auto it=indexes.find(p);return it==indexes.end()?-1:it->second;
        };
        for(auto& b:bones){
            b.path.bind(b.boundParent,root.get(),index);
            int parent=index(b.boundParent);
            b.inherits=b.chain>0&&b.chain%3&&parent>=0&&bones[parent].chain==b.chain-1;
        }
    }
    std::vector<Text> absentAttachments;
    std::vector<Text> emptyEquipment;
    compat::Owner smpOwner=compat::Owner::local;
    int chestPercent=-1;
    bool interacting=false;
    Clock::time_point yieldUntil{};
    ActorInfo info{};
    Drivers routed{};
    std::map<int,maintenance::Monitor> monitors;
    std::optional<RE::NiPoint3> guardPosition;
    addon::Links addonLinks;
    std::optional<SliderSettings> sliders;
    Clock::time_point inspect{};
    bool dirty=true,seen=false,resync=false;
    bool collisions=true,external=false,crowdPaused=false;
    int detail=0;
    Clock::time_point nextMesh{};
    unsigned fitted=0;
    void sizeResponse(int percent,unsigned& serial){
        if(percent==chestPercent)return;
        chestPercent=percent;
        // Start from the immutable authored coefficient. Rotate the token
        // so queued packets and the capture cache cannot reuse the old fit.
        for(auto& b:bones)if(b.breast){
            b.rule.body.response.z=b.originalDrive*(percent<0?1.f:percent*.01f);
            b.release();
            if(b.slot>=0)b.token=serial=serial%16000000+1;
        }
        resync=true;
    }
    std::string detected;
    void refit(const LiveMesh& mesh,const RigOptions& options){
        fitted=0;
        for(auto& b:bones)if(b.rule.fit&&!b.rule.geometry.empty()){
            auto& shape=b.rule.geometry.front();
            shape=b.authored;
            Cloud cloud;
            int zone=regional::region(b.rule.profile);
            auto scale=zone>=0&&zone<int(options.calibration.size())?options.calibration[zone]:ShapeScale{};
            float strength=options.mesh?options.fitStrength*scale.fit*.01f:0.f;
            if(strength>0&&mesh.cloud(b.object.get(),cloud)&&cloud.fit(shape,strength))++fitted;
            shape.a.w*=scale.radius*.01f;shape.b.w*=scale.radius*.01f;
        }
    }
    int moving=0;
    void start(Bone& b,unsigned& serial){
        b.reserve();
        if(b.attachment)++Bone::activeAttachments;
        b.token=serial=serial%16000000+1;
        ++moving;
    }
    void stop(Bone& b){
        b.release();--moving;b.freeSlot();
    }
    void sync(const MotionMask& mask,unsigned& serial){
        // Determine eligibility before allocating scarce attachment slots.
        requested=0;
        for(auto i:attachments){
            auto& b=bones[i];b.wanted=b.rule.moving&&mask.allows(b.key);
            requested+=b.wanted;
        }
        mask.sync(bones,[&](Bone& b){if(!b.attachment)start(b,serial);},
                        [&](Bone& b){stop(b);});
        resync=false;wake=true;
    }
    void allocate(bool grant,unsigned& serial){
        for(auto i:attachments){
            auto& b=bones[i];
            if(!grant||!b.wanted){if(b.slot>=0)stop(b);}
            else if(b.slot<0)start(b,serial);
        }
    }
    void clear(bool restore=true){
        for(auto& b:bones){if(restore)b.release();b.freeSlot();}
        requested=0;granted=false;sources.clear();attachments.clear();
        moving=0;bones.clear();absentAttachments.clear();emptyEquipment.clear();
        monitors.clear();guardPosition.reset();
        root.reset();interacting=false;yieldUntil={};dirty=true;external=false;smpOwner=compat::Owner::local;chestPercent=-1;
    }
    void capture(){
        for(auto& b:bones){
            b.changed=b.valid=false;
            if(b.slot<0&&(!collisions||!b.rule.source))continue;
            if(b.object->parent!=b.boundParent){dirty=true;continue;}
            b.capture();b.valid=true;
        }
        for(auto& b:bones)if(b.valid){
            if(!b.path.neutral(b.boundParent,root.get(),bones,b.parentWorld)){
                dirty=true;b.valid=false;continue;
            }
            b.world=b.parentWorld*b.base;
        }
    }
};
struct State {
    PendingSettings writes;
    std::atomic_bool automaticBackup=false;
    std::atomic_int64_t backupDue=0;
    std::mutex backupLock;
    void changedFiles(){
        if(automaticBackup)backupDue=PendingSettings::now()+30000;
    }
    void backupIfDue(){
        auto due=backupDue.load();
        if(!due||!automaticBackup||writes.busy()||PendingSettings::now()<due||!backupDue.compare_exchange_strong(due,0))return;
        try{
            std::lock_guard lock(backupLock);
            auto result=snapshots::save(plugins/"KineticRig",true);
            if(!result.empty())log("Automatic backup: "+result);
        }catch(const std::exception& e){log(std::string("Automatic backup failed: ")+e.what());}
    }
    std::wstring settingsFile;
    // Never mix new slider units into legacy or unknown-version files if
    // publication failed. Ordinary write errors still use the retry queue.
    bool saveSetting(const wchar_t* section,const wchar_t* key,const wchar_t* value){
        bool ok=!settingsFile.empty()&&WritePrivateProfileStringW(section,key,value,settingsFile.c_str())!=0;
        if(ok)changedFiles();
        return ok;
    }
    void flushSettings(bool force=false){
        writes.flush([&](auto section,auto key,auto value){
            return saveSetting(section,key,value);
        },force);
    }
    std::atomic_bool active=false,reload=false,enabled=true;
    std::atomic_bool waitingForWorld=false;
    maintenance::DirectStart directStart;
    Clock::time_point traceDue{};
    TaskGate scheduled;
    DeliveryHealth delivery;
    MotionCheck sample;
    std::atomic_bool testRequested=false;
    std::string lastSample;
    std::atomic<const char*> playerNotice{""};
    PresetPicker picker;
    RegionEditor editor;
    std::atomic_bool editorPending=false;
    Clock::time_point nextTargets{};
    FileBrowser browser;
    std::atomic_bool filePending=false;
    RegionalDefaults menuRegions,liveRegions;
    std::optional<SliderSettings> livePreview;
    std::string ruleFallback;
    std::string playerChoice;
    bool sampling=false;
    std::atomic<Schedule> mode=Schedule::asynchronous;
    std::atomic_bool usingQueue=true,autoSbp=true,dynamic=true;
    std::atomic_bool adaptChest=false,autoSmp=true,sceneChanged=false,inspectBodies=false;
    std::atomic_int playerChest=-1,smpCount=0;
    bool smpLoaded=false,gtInstalled=false,shapeInstalled=false;
    SmpRuntime smp;
    LabControls labMenu;
    RegionalFSMP menuFSMP;
    std::atomic_bool labPending=false;
    GTPreview gtPreview;
    std::map<Id,GTPreview> gtManaged;
    Clock::time_point gtScan{};
    int gtMode=0;
    void stopUltra(bool update){
        for(auto& [id,session]:gtManaged)session.restore(update);
        if(!update)gtManaged.clear();
        gtScan={};
    }
    bool syncUltra(Clock::time_point now){
        if(now<gtScan||(personal.ultra.empty()&&gtManaged.empty()))return false;
        gtScan=now+std::chrono::milliseconds(500);
        bool update=false;
        auto detach=[&](Id id){
            if(auto rig=crowd.find(id);rig!=crowd.end()){
                auto who=RE::TESForm::LookupByID<Actor>(id);
                rig->second.clear(who&&who->Get3D(false)==rig->second.root.get());
            }
        };
        for(auto& [id,session]:gtManaged)if(session.actor&&!personal.ultra.contains(id)){
            detach(id);session.restore(true);update=true;
        }
        for(auto& [id,choice]:personal.ultra){
            auto actor=RE::TESForm::LookupByID<Actor>(id);
            auto base=actor?actor->GetActorBase():nullptr;
            bool live=base&&base->GetFormID()==choice.base&&actor->Get3D(false)&&eligible(actor)&&
                gtInstalled&&smpLoaded&&!actor->IsDisabled()&&!actor->IsDeleted()&&
                (id==0x14||crowd.contains(id))&&id!=gtPreview.actor;
            ActorInfo info{};
            if(live&&choice.mode!=1){
                if(choice.mode==3&&id!=0x14)if(auto p=RE::PlayerCharacter::GetSingleton())scenes::inspect(p,info,now);
                info={};scenes::inspect(actor,info,now);
            }
            auto& session=gtManaged[id];
            bool wanted=live&&choice.wants(info.inScene,info.playerScene);
            if(session.actor&&(!wanted||!session.owns(actor))){
                // An actor can leave the simulated population while their 3D is still visible.
                detach(id);session.restore(actor&&!actor->IsDeleted());update=true;
            }else if(!session.actor&&wanted){
                detach(id);
                auto status=session.preview(actor,gtInstalled,smpLoaded);
                log(std::format("GT Ultra {:08X} / {}",id,status));
                if(session.actor)update=true;
                else gtScan=now+std::chrono::seconds(5);
            }
        }
        if(update){
            ++epoch;then=lastAppliedPost={};resumeAfter=now+std::chrono::milliseconds(350);
        }
        return update;
    }
    std::atomic_int gtRequest=0;
    std::string gtResult;
    std::atomic_bool resetPlayer=false;
    Personal personal;
    bool canSerialize=false;
    Clock::time_point resumeAfter{};
    std::atomic_int normal=actorLimit,combat=actorLimit,fps=60,budgetUs=1500,npcSlots=0,npcRange=480;
    std::atomic_int workerUs=0,directUs=0,poseUs=0,frameUs=0,pressure=0,cap=0,delegated=0;
    std::atomic_uint dropped=0,missed=0;
    std::atomic<SbpStatus> sbp=SbpStatus::waiting;
    std::unique_ptr<SbpMonitor> monitor;
    std::atomic_flag probing{};
    HANDLE probeTimer{};
    SbpStatus previous=SbpStatus::off;
    Handoff owners;
    std::set<Id> sbpIds,activeIds;
    bool reported=false;
    std::atomic_bool exactList=false;
    Governor governor;
    unsigned lastFrame=0;
    SafetySettings safety;
    Guards compiled;
    RigOptions menuOptions;
    std::atomic_bool optionsChanged=false;
    void settings(){
        std::lock_guard lock(guard);
        autoEnabled=configs.upkeep.automatic;
        menuFSMP=configs.regionalFSMP;
        automaticBackup=configs.upkeep.autoBackup;
        if(!automaticBackup)backupDue=0;
        keyboard={};recovery.jobs.clear();sceneChecks.clear();sceneSignals.clear();
        if(!autoEnabled){companions.clear();previousCell=nullptr;}
        breastScale=configs.breastMotion;dragScale=configs.breastDamping;contactScale=configs.contactStrength;
        if(!optionsChanged)menuOptions=configs;
        menuRegions=configs.regions;
        safety=configs.safety;compiled=Guards(safety);
        mode=configs.adaptive?Schedule::adaptive:configs.async?Schedule::asynchronous:Schedule::direct;
        normal=configs.normalCount;combat=configs.combatCount;fps=configs.targetFPS;budgetUs=configs.mainBudgetUs;
        dynamic=configs.dynamicBudget;autoSbp=configs.sbpAuto;npcRange=configs.sbpRange;npcSlots=configs.sbpNPCs;
        adaptChest=configs.adaptChest;autoSmp=configs.smpAuto;
    }
    std::atomic_int nodes=0,actors=0,contacts=0,elapsed=0;
    std::atomic_int playerReceivers=0,npcReceivers=0;
    std::atomic_uint playerHitFrames=0,npcHitFrames=0;
    std::atomic_uint handoffUpdates=0,bindings=0;
    std::mutex guard;
    std::string status="Waiting for a game";
    std::map<Id,Options> controls;
    std::set<Id> changed,switches,meshUpdates;
    std::set<std::pair<Id,Id>> outfitUpdates;
    std::map<Id,Skeleton> crowd;
    std::vector<AttachmentRequest> requests;
    RegionalDefaults lastRegions;
    Q lastTuning{};
    std::atomic_int collectUs=0,captureUs=0,stageUs=0,publishUs=0,inspectionUs=0;
    std::atomic_int scans=0,deferredScans=0,activeGear=0,deniedGear=0;
    std::atomic_int updated=0,interpolated=0,sleeping=0,boneWrites=0,branches=0;
    int routineUs=0,meshScans=0,deferred=0;
    Id oldestDue=0;
    static int micros(Clock::time_point start){
        return int(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count());
    }
    std::map<std::string,int> labels;
    std::map<std::string,RE::TESFaction*> factions;
    Assignments assignments;
    bool measureZones=false;
    ShapePopulation population;
    bool touchingYou=false;
    int observed=0;
    std::atomic_int nearbyCount=0,pausedCount=0;
    std::string crowdStatus()const{
        auto& c=menuOptions.clothes;
        int total=nearbyCount.load();
        return std::format("Nearby NPCs {} / {} within {} units | {} | {} clothed NPCs paused",
            total,c.threshold,c.radius,total>=c.threshold?"active":"below threshold",pausedCount.load());
    }
    std::map<Id,RE::TESFaction*> assignmentFactions;
    std::atomic_int breastScale=100,contactScale=100,dragScale=100;
    unsigned ticks=0;
    std::string profileStatus,playerStatus,addonReport;
    std::atomic_int inspectRequest=0;
    unsigned addonAllowed=0,addonSmp=0;
    static bool eligible(Actor* actor){
        auto race=actor->GetRace();
        return race&&!race->IsChildRace()&&!actor->IsChild()&&race->HasKeywordString("ActorTypeNPC");
    }
    void readAddon(){
        addonAllowed=addonSmp=0;
        if(!std::ranges::any_of(configs.profiles,[](auto& f){return f.when.contains("addon");}))return;
        addonAllowed=addon::all;
        if(GetModuleHandleW(L"hdtSMP64.dll")){
            std::ifstream xml(plugins/"hdtSkinnedMeshConfigs"/"MaleGenitals.xml");
            if(xml)addonSmp=addon::smpMask(std::string(std::istreambuf_iterator<char>(xml),{}));
            addonAllowed&=~addonSmp;
        }
        log(std::format("SOS/TNG helpers enabled mask {:02X}, SMP declarations {:02X}",addonAllowed,addonSmp));
    }
    BoneEditor boneEditor;
    void reportAddon(Actor* actor){
        BoneEditor snapshot;
        std::string report;
        if(!actor)report="Aim at a loaded NPC and try again.";
        else if(!eligible(actor))report="Outside the adult NPC rig filter.";
        else{
            auto id=actor->GetFormID();
            auto slot=actor->GetWornArmor(RE::BGSBipedObjectForm::BipedObjectSlot::kModPelvisSecondary);
            std::string item="no worn armor reported";
            if(slot){
                auto mod=slot->GetFile(0);
                item=std::format("{:08X} {}",slot->GetFormID(),mod?mod->GetFilename():std::string_view{});
            }
            report=std::format("Actor {:08X} / slot 52 / {}\n",id,item);
            if(auto at=crowd.find(id);at!=crowd.end()){
                auto& rig=at->second;
                auto& info=rig.info;
                snapshot.body=info.body;
                snapshot.notice=std::format("Snapshot {:08X} / {}",id,armorNames.at(info.armor));
                rig.capture();
                auto inv=rig.root->world.rotate.Transpose();
                for(auto& b:rig.bones){
                    if(b.attachment||b.object->parent!=b.boundParent)continue;
                    auto it=configs.boneEdits.find(BoneEdit::key(info.body,b.rule.name));
                    BoneEditor::Entry row{b.rule.name,it==configs.boneEdits.end()?BoneEdit{}:it->second,
                        b.slot>=0,b.rule.source,b.rule.affected};
                    auto basis=frame(b.slot>=0||(b.rule.source&&rig.collisions)?b.world:b.object->world);
                    for(auto& shape:b.rule.geometry){
                        auto point=[&](Q q){
                            auto v=BoneEditor::endpoint(basis,q,shape.scale);
                            auto d=inv*(RE::NiPoint3{v.x,v.y,v.z}-rig.root->world.translate);
                            return Q{d.x,d.y,d.z,v.w};
                        };
                        row.volumes.push_back({point(shape.a),point(shape.b)});
                    }
                    if(b.key=="l breast02")snapshot.selected=int(snapshot.rows.size());
                    snapshot.rows.push_back(std::move(row));
                }
                if(!snapshot.rows.empty())snapshot.edit=snapshot.rows[snapshot.selected].saved;
                auto owner=info.motionOff?"rules disabled":rig.external?"SBP":rig.smpOwner==compat::Owner::gt?
                    "GT":rig.smpOwner==compat::Owner::shape?"Shape SMP":"Kinetic Rig / per-node masks";
                report+=std::format("{} / {} / {} / {} fitted / {}\n",info.body,armorNames.at(info.armor),
                    owner,rig.fitted,info.preset.empty()?"installed settings":info.preset);
                if(info.body=="himbo")report+=std::format("HIMBO helpers with weights {}/11\n",std::popcount(info.himboMask));
                for(size_t i=0;i<regionNames.size();++i){
                    int active=0,receivers=0,sources=0,total=0;
                    for(auto& b:rig.bones)if(regional::region(b.rule.profile)==int(i)){
                        ++total;active+=b.slot>=0;
                        sources+=b.rule.source&&!b.rule.geometry.empty();
                        receivers+=b.slot>=0&&b.rule.affected&&!b.rule.geometry.empty();
                    }
                    if(!total&&info.regional[i].empty()&&rig.routed[i]==Driver::automatic)continue;
                    report+=std::format("{} [{} requested] {}/{} active, {} receivers, {} sources / {}{}\n",regionNames[i],driverNames.at(size_t(rig.routed[i])),active,total,
                        receivers,sources,info.regional[i].empty()?"inherited":info.regional[i],
                        info.physical[i]==-2.f?std::format(" / model fallback -> {:.0f}%",100*info.sizes[i]):
                        info.physical[i]>=0?std::format(" / {:.2f} units -> {:.0f}%",info.physical[i],100*info.sizes[i]):
                        info.sizes[i]<0||i>=info.measured.size()?"":std::format(" / {} -> {:.0f}%",info.measured[i]<0?"fallback":std::format("mesh {:.0f}%",100*info.measured[i]),100*info.sizes[i]));
                }
                if(rig.crowdPaused)report+=std::format("Crowd rule paused Clothes ({} nearby, threshold {}, radius {}).\n",
                    observed,configs.clothes.threshold,configs.clothes.radius);
                if(info.motionOff)report+="Outfit or assignment rules disabled body motion. Check automatic rules.\n";
                if(!rig.collisions)report+="Contacts outside range or reduced by the performance budget.\n";
                if(rig.interacting)report+="Interaction guard yielded the chest to an external pose.\n";
                if(rig.chestPercent==0)report+="Size adaptation detected a flat chest.\n";
                if(auto bits=nativeOwners.mask(id))report+=std::format("Native 3BA ownership mask {:02X}. Check SMP groups and scene stops.\n",bits);
                {
                    std::lock_guard lock(guard);
                    if(auto it=controls.find(id);it!=controls.end()&&!it->second.stopped.empty())
                        report+=it->second.stopped.contains("")?"Actor stopped by script.\n":"Individual nodes stopped by script.\n";
                }
                if(info.female){
                    if(info.body=="3ba"){
                        LiveMesh check;check.inspectChest=true;check.find(rig.root.get());
                        report+=std::format("Visible mesh / {} of 6 weighted 3BA breast bones detected.\n",std::popcount(check.chestWeights));
                        if(!check.chestWeights)report+="Check NPC BodySlide output and outfit weights. Some meshes cannot be read.\n";
                    }
                    if(!std::ranges::any_of(rig.bones,[](auto& b){return b.breast&&b.slot>=0;}))
                        report+="No active chest bones. Check skeleton, body selection, ownership and rules.\n";
                    if(configs.skip)report+=std::format("Skipping {} updates. Try 0 for diagnosis.\n",configs.skip);
                }
                auto moving=std::ranges::count_if(rig.bones,[](auto& b){return b.slot>=0&&addon::bit(b.rule.name);});
                report+=std::format("Skin nodes {} / linked helpers {} / active {} / SMP mask {:02X}\n",
                    std::popcount(rig.addonLinks.skin),std::popcount(rig.addonLinks.linked),moving,addonSmp);
                if(!(addonAllowed|addonSmp))report+="Add-on rig disabled or missing.";
                else if(!rig.addonLinks.skin)report+="No matching skin found. Check provider, outfit and mesh conflicts.";
                else if(!rig.addonLinks.linked)report+="No linked helper parents. Check the winning skeleton.";
                else if(rig.info.motionOff)report+="Motion disabled by rules.";
                else if(!rig.info.addonMask)report+="Matching helpers reserved for SMP.";
                else if(nativeOwners.mask(id)&bridge::scene)report+="Paused by the 3BA scene bridge.";
                else if(!moving)report+="No active helper motion. Check ownership and script stops.";
                else report+="Kinetic Rig helper motion active.";
            }else{
                auto player=RE::PlayerCharacter::GetSingleton();
                float d=std::sqrt(actor->GetPosition().GetSquaredDistance(player->GetPosition()));
                report+=std::format("Outside physics population / {:.0f} units / range {} / current limit {} including player.\n",
                    d,configs.bounceDistance,cap.load());
                bool secondary=false;
                if(!actor->Get3D(false))report+="No loaded third-person model.";
                else if(cap.load()<=1)report+="Actor or combat limit is player only.";
                else if(d>=configs.bounceDistance)report+="Outside motion range.";
                else if(configs.lineOfSight&&!player->HasLineOfSight(actor,secondary))report+="Line of sight required.";
                else if(configs.angle<360)report+="Check field of view, actor limit and high-process status.";
                else report+="Check the actor limit, dynamic budget and high-process status.";
            }
        }
        log("Regional physics inspection / "+report);
        std::lock_guard lock(guard);
        snapshot.open=boneEditor.open;snapshot.view=boneEditor.view;
        if(snapshot.rows.empty())snapshot.notice="No editable bones. "+report;
        boneEditor=std::move(snapshot);addonReport=std::move(report);
    }
    grip::Policy gripPolicy;
    std::atomic_uint gripActions=0;
    std::atomic_int gripSources=-1;
    void readGrip(){
        touchingYou=GetModuleHandleW(L"hcInteraction.dll")!=nullptr;
        gripPolicy={};
        gripSources=-1;
        if(!GetModuleHandleW(L"GRIP.dll")||!configs.gripEnabled)return;
        std::ifstream file(plugins/"GRIP.ini");
        if(!file){log("GRIP.dll loaded without GRIP.ini. Keeping body contacts.");return;}
        bool fullBody=GetModuleHandleW(L"ImprovedCameraSE.dll")||GetModuleHandleW(L"EnhancedCamera.dll")||GetModuleHandleW(L"IFPV.dll");
        gripPolicy=grip::read(file,fullBody,configs.matchPalm);
        log(std::format("GRIP Touch {}. First person uses {}. Active palm offset {:.1f}.",
            gripPolicy.active?"enabled":"disabled",gripPolicy.firstPerson?"first-person arms":"body arms",gripPolicy.palm));
    }
    Library configs;
    cbpc::Attachments attachments;
    bool dynamicHair=false;
    void readAttachments(){
        dynamicHair=GetModuleHandleW(L"DynamicHairPhysics.dll")!=nullptr;
        smpLoaded=GetModuleHandleW(L"hdtSMP64.dll")!=nullptr;
        smp.reload(resolveRecord,smpLoaded,configs.regionalFSMP);
        {
            std::lock_guard lock(guard);
            labMenu={};labPending=false;
            for(auto& [key,settings]:smp.saved){labMenu.routes.push_back(key);labMenu.saved[key]=settings;}
            if(!labMenu.routes.empty())labMenu.edit=labMenu.saved.begin()->second;
        }
        auto handler=RE::TESDataHandler::GetSingleton();
        gtInstalled=handler&&handler->LookupModByName("HDT SMP Object - Simple.esp");
        shapeInstalled=handler&&handler->LookupModByName("ShapePhysicsUnified.esp");
        log(std::format("SMP detection {} | Shape Physics {} | GT Softbody {} | size adaptation {}",
            smpLoaded,shapeInstalled,gtInstalled,adaptChest.load()));
        try{
            attachments.load(plugins/"KineticRig",configs.attachmentFile);
        }catch(const std::exception& ex){
            attachments={};log(std::string("[WARN] Attachments disabled. ")+ex.what());
        }
        log(std::format("Attachments {} | Dynamic Hair Physics {} | hdtSMP64 {}",
            attachments.file.empty()?"off":attachments.file,dynamicHair,GetModuleHandleW(L"hdtSMP64.dll")!=nullptr));
    }
    compat::Owner bodyOwner(Actor* actor,Object* root) const {
        if(gtPreview.owns(actor))return compat::Owner::gt;
        if(auto it=gtManaged.find(actor->GetFormID());it!=gtManaged.end()&&it->second.owns(actor))return compat::Owner::gt;
        if(!autoSmp||!smpLoaded||(!gtInstalled&&!shapeInstalled))return compat::Owner::local;
        auto worn=[&](int slot){
            return actor->GetWornArmor(static_cast<RE::BGSBipedObjectForm::BipedObjectSlot>(1u<<(slot-30)),true);
        };
        auto record=[](RE::TESObjectARMO* item,auto match){
            if(!item)return false;
            auto file=item->GetFile(0);
            return file&&match(lower(std::string(file->GetFilename())),item->GetLocalFormID());
        };
        bool gt=gtInstalled&&(record(worn(32),compat::gtBody)||root->GetObjectByName(Text("Softbody"))||
                              root->GetObjectByName(Text("GTC")));
        bool controller=false,native=false;
        if(shapeInstalled&&!gt)for(int slot:{48,50,51,60}){
            auto item=worn(slot);if(!item)continue;
            if(record(item,compat::controller)){
                controller=true;
                native=nativeOwners.listed.contains(actor->GetFormID())||bool(nativeOwners.mask(actor->GetFormID())&bridge::all);
                break;
            }
            for(auto addon:item->armorAddons)if(addon){
                auto path=addon->bipedModels[1].GetModel();
                if(path&&compat::model(path)){controller=true;break;}
            }
            if(controller)break;
        }
        return compat::owner(smpLoaded,gtInstalled,gt,shapeInstalled,controller,native);
    }
    std::unique_ptr<Solver> solver;
    std::unique_ptr<Solver> retiredSolver;
    std::unique_ptr<Pipeline> pipeline;
    Packet input,output;
    unsigned epoch=0;
    Bone* jobs[BONES]{};

    std::atomic_int fittedNodes=0,playerFits=0,pendingFrames=0,full=0,medium=0,low=0;
    Clock::time_point then{},lastAppliedPost{};
    unsigned serial=0;
    HANDLE timer{};
    void clear(){
        ++epoch;for(auto& [id,s]:crowd)s.clear();crowd.clear();population={};
        nodes=actors=contacts=delegated=full=medium=low=fittedNodes=playerFits=smpCount=0;
        nearbyCount=pausedCount=0;
        playerReceivers=npcReceivers=0;
        playerHitFrames=npcHitFrames=0;
        playerChest=-1;
        workerUs=directUs=elapsed=poseUs=frameUs=pressure=cap=0;
        collectUs=captureUs=stageUs=publishUs=inspectionUs=0;
        scans=deferredScans=activeGear=deniedGear=updated=interpolated=sleeping=boneWrites=branches=0;
        then=lastAppliedPost={};governor={};lastFrame=0;
        delivery={};sampling=false;
        playerNotice="";
    }
    void message(std::string s){
        std::lock_guard lock(guard);status=std::move(s);log(status);
    }
    int label(const std::string& name){
        if(labels.size()>=192&&!labels.contains(name))throw std::runtime_error("More than 192 collision names");
        return labels.try_emplace(name,int(labels.size())).first->second;
    }
    static ResolvedForm resolveRecord(const FormToken& token){
            auto handler=RE::TESDataHandler::GetSingleton();
            if(!handler)return {};
            Id id=token.id;
            if(!token.plugin.empty()){
                const auto* mod=handler->LookupLoadedModByName(token.plugin);
                if(!mod)mod=handler->LookupLoadedLightModByName(token.plugin);
                if(!mod)return {};
                auto local=token.local(mod->IsLight());
                if(!local)return {};
                id=handler->LookupFormID(local,token.plugin);
                if(!id)return {};
            }
            auto* record=token.editor.empty()?RE::TESForm::LookupByID(id):RE::TESForm::LookupByEditorID(token.editor);
            // A placed reference may be absent until its cell loads. Keep explicit
            // numeric Ref entries and match them against the real actor at inspection.
            if(!record){
                if(id&&token.expected==Target::reference)return {Target::reference,id};
                return {};
            }
            id=record->GetFormID();
            switch(record->GetFormType()){
            case RE::FormType::ActorCharacter:return {Target::reference,id};
            case RE::FormType::NPC:return {Target::base,id};
            case RE::FormType::Class:return {Target::npcClass,id};
            case RE::FormType::Faction:return {Target::faction,id};
            case RE::FormType::Armor:return {Target::armor,id};
            case RE::FormType::Race:return {Target::race,id};
            case RE::FormType::Keyword:return {Target::keyword,id};
            default:return {};
            }
    }
    void reportRules(bool includeAssignments){
        std::string lines;
        for(auto& issue:configs.warnings)lines+="[WARN] "+issue+"\n";
        for(auto& issue:configs.conflicts)lines+="[WARN] Preset conflict | "+issue+"\n";
        if(includeAssignments)for(auto& issue:assignments.conflicts)
            lines+="[WARN] Assignment conflict | "+issue+"\n";
        if(!lines.empty()){lines.pop_back();log(std::move(lines));}
    }
    void resolveForms(){
        ruleFallback=restoreAssignments(plugins/"KineticRig",configs,assignments,resolveRecord);
        if(!ruleFallback.empty())log(ruleFallback);
        else if(!configs.rulesFile.empty())log("Restored rules "+configs.rulesFile);
        indexForms();
    }
    void indexForms(){
        measureZones=false;
        for(auto& c:assignments.conditions)if(c.region>=0&&!c.engine)
            if(auto file=findPreset(configs,c.output);file&&file->shapeSteps){measureZones=true;break;}
        if(!assignments.morphNames.empty()&&!morphs::api)log("RaceMenu morph service unavailable. Skipping morph rules.");
        if(assignments.scenes&&!scenes::available)log("OStim unavailable. Scene assignments inactive.");
        factions.clear();assignmentFactions.clear();
        auto handler=RE::TESDataHandler::GetSingleton();
        if(!handler)return;
        for(auto& condition:assignments.conditions)for(auto id:condition.membership)
            if(auto f=RE::TESForm::LookupByID<RE::TESFaction>(id))assignmentFactions.emplace(id,f);
        for(auto& [id,_]:assignments.factions)
            if(auto f=RE::TESForm::LookupByID<RE::TESFaction>(id))assignmentFactions.emplace(id,f);
        for(auto& key:configs.factions){
            auto sep=key.find('|');if(sep==key.npos)continue;
            auto digits=key.substr(sep+1);char* end=nullptr;
            auto local=std::strtoul(digits.c_str(),&end,16);
            if(!local||*end)continue;
            if(auto f=handler->LookupForm<RE::TESFaction>(local,key.substr(0,sep)))factions.emplace(key,f);
        }
    }
    WornArmor outfit(Actor* actor) const {
        WornArmor winner;
        for(int slot:configs.slots){
            auto part=static_cast<RE::BGSBipedObjectForm::BipedObjectSlot>(1u<<(slot-30));
            auto item=actor->GetWornArmor(part,true);
            if(!item||item->GetFormID()==winner.id)continue;
            ArmorTier native=item->IsHeavyArmor()?ArmorTier::heavy:item->IsLightArmor()?ArmorTier::light:ArmorTier::clothes;
            ArmorRules::Patch tags;
            for(auto* keyword:item->GetKeywords())if(keyword){
                auto name=keyword->GetFormEditorID();
                assignments.armor.match(tags,keyword->GetFormID(),name?name:"");
            }
            winner.consider(assignments.armor.classify(item->GetFormID(),native,tags));
        }
        return winner;
    }
    void bind(Actor* actor,Object* root,Skeleton& rig){
        rig.clear(rig.root.get()==root);rig.root.reset(root);
        const auto& info=rig.info;
        rig.sliders.reset();
        if(auto file=findPreset(configs,info.preset);file&&file->matches(info))rig.sliders=file->sliders;
        Options options;
        {std::lock_guard lock(guard);
         if(auto k=controls.find(actor->GetFormID());k!=controls.end())options=k->second;}
        // Keep eligible bones cached even when the first bind is in SMP mode.
        MotionMask mask;
        mask.stopped.swap(options.stopped);
        auto privateLayers=personal.layers(actor->GetFormID(),actor->GetActorBase()->GetFormID());
        auto rules=configs.bind(info,options,privateLayers,&rig.routed);
        smp.policy(actor->GetFormID(),rig.routed,Clock::now());
        const auto bodyCount=rules.size();
        if(!attachments.file.empty()){
            auto extra=attachments.bind(info,dynamicHair);
            rules.append_range(extra | std::views::as_rvalue);
        }
        rig.bones.reserve(rules.size());
        std::set<Object*> bound;
        bool left3=root->GetObjectByName(Text("L Breast01"))!=nullptr;
        bool right3=root->GetObjectByName(Text("R Breast01"))!=nullptr;
        for(size_t index=0;index<rules.size();++index){
            auto& r=rules[index];
            bool extra=index>=bodyCount;
            Text name(r.name);
            auto obj=root->GetObjectByName(name);
            bool equipment=extra&&r.profile.starts_with("attachment.equipment.");
            if(equipment&&obj&&!equippedGeometry(obj)){rig.emptyEquipment.push_back(name);continue;}
            if(!obj&&extra)rig.absentAttachments.push_back(name);
            if(!obj||!obj->parent||obj==root||(extra&&!obj->AsNode())||!bound.insert(obj).second)continue;
            Bone bone;bone.rule=r;bone.region=RegionalDefaults::index(r.profile);bone.object.reset(obj);
            bone.attachment=extra;bone.equipment=equipment;bone.boundParent=obj->parent;bone.rest=obj->local;
            bone.originalDrive=r.body.response.z;
            bone.key=lower(r.name);
            if(info.player&&r.source)bone.arm=grip::classify(bone.key);
            if(r.fit&&!r.geometry.empty())bone.authored=r.geometry.front();
            const auto& key=bone.key;
            // Don't add legacy BBP motion on top of a mapped 3-bone chain.
            if((left3&&key=="npc l breast")||(right3&&key=="npc r breast")){
                bool mappedChain=std::ranges::any_of(rules,[&](auto& other){
                    return other.moving&&other.name.starts_with(key=="npc l breast"?"L Breast0":"R Breast0");});
                if(mappedChain||info.body=="3ba"||info.body=="ube"||info.body=="bhunp")bone.rule.moving=false;
            }
            bone.breast=!extra&&key.find("breast")!=std::string::npos;
            if(r.source||r.affected)bone.label=label(key);
            for(auto& name:r.ignoreSelf)exclude(bone.rule.body,label(name),true);
            for(auto& name:r.ignore)exclude(bone.rule.body,label(name),false);
            rig.bones.push_back(std::move(bone));
        }
        rig.topology();
        bridge::merge(mask,nativeOwners.mask(actor->GetFormID()));
        rig.sync(mask,serial);
        rig.resync=true; // Resolve external and regional ownership before the first capture.
        ++bindings;
        if(info.player){
            std::lock_guard lock(guard);
            picker.armorTarget.clear();
            if(info.armorID)if(auto item=RE::TESForm::LookupByID<RE::TESObjectARMO>(info.armorID)){
                if(auto mod=item->GetFile(0)){
                    FormToken token;token.id=info.armorID;
                    picker.armorTarget=std::format("Armor:0x{:X}~{}",token.local(mod->IsLight()),mod->GetFilename());
                }
            }
            playerStatus=std::format("Player {} / {} {} / {}",info.body,armorNames.at(info.armor),
                info.armor?(info.revealing?"revealing":"covered"):"",
                info.motionOff?"off":info.preset.empty()?"default":info.preset);
            for(size_t i=0;i<info.regional.size();++i)if(!info.regional[i].empty())
                playerStatus+=std::format("\n{} / {}",regionNames[i],info.regional[i]);
            for(auto& f:configs.profiles)if(f.matches(info))playerStatus+=" / "+f.name;
            if(!attachments.file.empty()){
                auto activeCount=std::ranges::count_if(rig.bones,[](auto& b){return b.attachment&&b.wanted;});
                playerStatus+=std::format("\nImported attachments / {} matched, {} absent, {} empty mounts",activeCount,rig.absentAttachments.size(),rig.emptyEquipment.size());
            }
        }
        if(configs.trace||info.player){
            log(std::format("Actor {:08X} weight {:.1f} armor {} moving {}",actor->GetFormID(),
                info.weight*100,info.armor,rig.moving));
            auto base=actor->GetActorBase();
            log(std::format("  Base {:08X} class {:08X} individual {}",base?base->GetFormID():0,
                base&&base->npcClass?base->npcClass->GetFormID():0,info.individual.empty()?"default":info.individual));
            log(std::format("  Armor {:08X} {} {} effective {}",info.armorID,armorNames.at(info.armor),
                info.armor?(info.revealing?"revealing":"covered"):"",
                info.motionOff?"off":info.preset.empty()?"default":info.preset));
            for(size_t i=0;i<info.regional.size();++i)if(!info.regional[i].empty())
                log(std::format("  Region {} / {}",regionNames[i],info.regional[i]));
            log("Body "+info.body+" race "+info.race+" plugin "+info.racePlugin);
            for(auto& profile:configs.profiles)if(profile.matches(info))log("  Applied "+profile.name);
            if(!attachments.file.empty()){
                auto activeCount=std::ranges::count_if(rig.bones,[](auto& b){return b.attachment&&b.wanted;});
                log(std::format("  Imported attachments {} matched, {} absent, {} empty mounts",activeCount,rig.absentAttachments.size(),rig.emptyEquipment.size()));
                for(auto& b:rig.bones)if(b.attachment&&b.wanted)log("  Attachment "+b.rule.name);
            }
            for(auto& b:rig.bones)if(b.breast&&b.slot>=0){
                auto& body=b.rule.body;
                log(std::format("  {} [{}] gain {:.3f}/{:.3f}/{:.3f} dragZ {:.2f} exclusions {}",
                    b.rule.name,b.rule.profile,body.gain.x,body.gain.y,body.gain.z,body.drag.z,b.rule.ignoreSelf.size()+b.rule.ignore.size()));
            }
        }
        rig.dirty=false;
    }
    void include(Actor* actor,bool player,Clock::time_point now,bool contacts=true,float squared=0,bool behind=false){
        if(!actor||actor->IsDeleted()||actor->IsDisabled())return;
        auto* root=actor->Get3D(false);
        if(!root)return;
        auto& rig=crowd[actor->GetFormID()];
        const auto& perf=configs.performance;
        rig.squared=squared;rig.behind=behind;
        const int tier=detailLevel(squared,player,configs.nearRange,configs.farRange);
        rig.detail=tier?governor.detail(tier,player):0;
        const bool urgent=player||rig.dirty||rig.root.get()!=root||rig.inspect==Clock::time_point{}||rig.nextMesh==Clock::time_point{};
        const bool due=rig.dirty||rig.root.get()!=root||now>=rig.inspect||now>=rig.nextMesh;
        if(due&&!urgent&&perf.inspectionUs&&routineUs>=perf.inspectionUs&&actor->GetFormID()!=oldestDue)++deferred;
        else if(due){
            auto begin=Clock::now();
            if(urgent)rig.wake=true;
            auto base=actor->GetActorBase();if(!base)return;
            auto worn=outfit(actor);
            int gear=int(worn.tier);
            bool equipmentChanged=rig.info.armor!=gear||rig.info.armorID!=worn.id||rig.info.revealing!=worn.revealing;
            if(rig.root.get()!=root||equipmentChanged)smp.queue(actor->GetFormID(),now,rig.root&&(rig.root.get()!=root||equipmentChanged));
            auto* race=actor->GetRace();
            auto editor=race?race->GetFormEditorID():nullptr;
            ActorInfo info{base->GetSex()==RE::SEX::kFemale,player,std::clamp(base->weight/100.f,0.f,1.f),gear,editor?editor:""};
            info.unique=base->IsUnique();info.teammate=actor->IsPlayerTeammate();
            if(race){info.raceID=race->GetFormID();if(auto name=race->GetName())info.raceName=name;}
            if(race&&race->GetFile(0))info.racePlugin=race->GetFile(0)->GetFilename();
            bool triple=root->GetObjectByName(Text("L Breast01"))&&root->GetObjectByName(Text("R Breast01"));
            LiveMesh mesh;
            auto key=morphs::query(actor,info,assignments);
            bool physicalChange=key!=rig.morphKey||info.weight!=rig.info.weight||info.raceID!=rig.info.raceID;
            rig.morphKey=key;
            if(physicalChange||equipmentChanged)rig.wake=true;
            bool inspectMesh=rig.dirty||rig.root.get()!=root||now>=rig.nextMesh||equipmentChanged||physicalChange||rig.resync;
            if(rig.root.get()!=root||rig.info.race!=info.race)rig.detected.clear();
            if(inspectMesh){
                mesh.inspectAddon=(addonAllowed||addonSmp)&&eligible(actor);
                mesh.inspectMale=!info.female&&eligible(actor);
                mesh.find(root);
                rig.addonLinks=mesh.links;
            }
            info.addonMask=rig.addonLinks.usable(addonAllowed);
            info.himboMask=inspectMesh?mesh.maleWeights:rig.info.himboMask;
            if(inspectMesh){
                if(!info.female)rig.detected=mesh.family=="himbo"||
                    (info.himboMask&3u)==3u||(info.himboMask&24u)==24u?"himbo":"";
                else if(!mesh.family.empty()&&mesh.family!="himbo")rig.detected=mesh.family;
                else if(!gear)rig.detected.clear();
            }
            info.body=player?configs.playerBody:configs.defaultBody;
            if(!info.female){
                if(info.body=="himbo"||rig.detected=="himbo")info.body="himbo";
                else if(info.body.empty()||info.body=="auto")info.body="generic";
            }else if(info.body.empty()||info.body=="auto"||info.body=="himbo")
                info.body=rig.detected.empty()?detectBody(info.race,info.racePlugin,triple):rig.detected;
            for(auto id:assignments.keywordIDs)if(auto k=RE::TESForm::LookupByID<RE::BGSKeyword>(id))
                if(base->HasKeyword(k)||(race&&race->HasKeyword(k)))info.keywords.insert(id);
            if((assignments.scenes||watchParticipants())&&(player||squared<=float(configs.collisionDistance*configs.collisionDistance)))
                scenes::inspect(actor,info,now);
            for(auto& [key,f]:factions)if(actor->IsInFaction(f))info.factions.insert(key);
            auto member=[&](Id id){
                auto it=assignmentFactions.find(id);
                return it!=assignmentFactions.end()&&actor->IsInFaction(it->second);
            };
            auto job=base->npcClass?base->npcClass->GetFormID():0;
            auto individual=assignments.select(actor->GetFormID(),base->GetFormID(),job,member);
            assignments.armor.apply(info,worn,std::move(individual));
            bool preview=false;
            if(player&&!playerChoice.empty()){
                auto feedback=applyPlayerPreset(configs,assignments.armor,info,worn,playerChoice);
                preview=feedback.starts_with("Using ")||feedback.starts_with("Armor ");
                auto before=info.preset;
                assignments.applyConditions(info,actor->GetFormID(),base->GetFormID(),job,member);
                if(info.motionOff||info.preset!=before)feedback="Conditional rules override this preview.";
                std::lock_guard lock(guard);
                if(!picker.pending)picker.feedback=std::move(feedback);
            }else assignments.applyConditions(info,actor->GetFormID(),base->GetFormID(),job,member);
            if(measureZones||configs.alwaysMeasure||personal.shapes){
                if(!inspectMesh&&info.regional!=rig.info.regional){
                    mesh.inspectMale=!info.female&&eligible(actor);
                    mesh.inspectAddon=(addonAllowed||addonSmp)&&eligible(actor);
                    mesh.find(root);inspectMesh=true;
                }
                if(!inspectMesh){
                    info.sizes=rig.info.sizes;info.measured=rig.info.measured;info.physical=rig.info.physical;
                }else{
                    mesh.measureZones(root,info,configs);
                    mesh.importSizes(actor,root,info,configs,personal.layers(actor->GetFormID(),base->GetFormID()),population,rig.info);
                }
            }
            const bool changedBinding=rig.info.refresh(std::move(info));
            if(rig.dirty||rig.root.get()!=root||changedBinding||
               std::ranges::any_of(rig.absentAttachments,[&](auto& name){return root->GetObjectByName(name)!=nullptr;})||
               std::ranges::any_of(rig.emptyEquipment,[&](auto& name){return equippedGeometry(root->GetObjectByName(name));})||
               std::ranges::any_of(rig.bones,[&](auto& b){return b.object->parent!=b.boundParent||
                    root->GetObjectByName(Text(b.rule.name))!=b.object.get()||(b.equipment&&!equippedGeometry(b.object.get()));}))
            {
                auto conflict=assignments.explain(rig.info,worn,actor->GetFormID(),base->GetFormID(),job,member,
                                                  preview?playerChoice:std::string{});
                if(!conflict.empty())log("[WARN] Preset conflict | "+conflict);
                bind(actor,root,rig);
                if(!inspectMesh&&(rig.info.female||rig.info.body=="himbo"))mesh.find(root);
                inspectMesh=true;
            }
            auto owner=(rig.info.female||rig.info.body=="himbo")?bodyOwner(actor,root):compat::Owner::local;
            if(owner!=rig.smpOwner){
                if(!inspectMesh){mesh.find(root);inspectMesh=true;}
                rig.smpOwner=owner;rig.resync=true;
                if(configs.trace||player)log(std::format("Body owner {:08X} / {}",actor->GetFormID(),
                    owner==compat::Owner::gt?"GT Softbody":owner==compat::Owner::shape?"Shape Physics SMP":"standard rules"));
            }
            if(inspectMesh){
                int percent=adaptChest&&rig.info.female&&mesh.skin&&owner==compat::Owner::local?LiveMesh::measure(mesh.skin.get()):-1;
                rig.sizeResponse(percent,serial);
                if(player)playerChest=percent;
                rig.refit(mesh,configs);
                // Stagger repeated geometry scans for groups loaded in the same frame.
                ++meshScans;
                int phase=player?0:int((actor->GetFormID()*2654435761u)>>24);
                int factor=player?1:perf.meshMultiplier;
                rig.nextMesh=now+std::chrono::milliseconds(configs.meshInterval*(1+rig.detail)*factor+phase);
                if(configs.trace)log(std::format("Mesh {:08X} model {} | shapes {} culled {} skinned {} largest {} | body {} vertices {} | HIMBO helpers {:03X} fitted {}",
                    actor->GetFormID(),LiveMesh::modelKey(actor,rig.info.female,true),mesh.geometries,mesh.culled,mesh.skinned,mesh.largest,
                    mesh.family.empty()?"unrecognized":mesh.family,mesh.count,mesh.maleWeights,rig.fitted));
                if(player)playerFits=rig.fitted;
            }
            rig.inspect=now+std::chrono::milliseconds(600+((actor->GetFormID()*2654435761u)>>24));
            if(!urgent)routineUs+=micros(begin);
        }
        bool external=owners.take(actor->GetFormID(),player,rig.info.female,rig.info.body,squared);
        // Release the complete chain, preserving third-party transforms. A fresh slot token
        // invalidates queued poses and old velocity when the external edit returns to rest.
        if(touchingYou&&configs.interactionGuard&&rig.info.female&&
           std::ranges::any_of(rig.bones,[](const Bone& b){return b.displaced();}))
            rig.yieldUntil=now+std::chrono::milliseconds(120);
        const bool interacting=configs.interactionGuard&&now<rig.yieldUntil;
        if(interacting!=rig.interacting){rig.interacting=interacting;rig.resync=true;}
        if(interacting||rig.info.inScene)rig.detail=0;
        const bool enable=contacts&&(!rig.detail||governor.pressure<2)&&(tier<2||perf.farContacts||!rig.detail);
        if(enable!=rig.collisions)rig.wake=true;
        rig.collisions=enable;
        const bool paused=configs.clothes.pause(observed,squared,player,rig.info.armor);
        if(rig.resync||rig.external!=external||rig.crowdPaused!=paused){
            rig.crowdPaused=paused;
            MotionMask mask;
            {
                std::lock_guard lock(guard);
                if(auto it=controls.find(actor->GetFormID());it!=controls.end())mask=it->second;
            }
            for(auto& b:rig.bones)if(smp.owns(actor->GetFormID(),b.key)||(!b.attachment&&
                (paused||(interacting&&b.breast)||external||rig.smpOwner!=compat::Owner::local||(b.breast&&rig.chestPercent==0)||
                b.rule.driver==Driver::disabled||(b.rule.driver==Driver::smp&&smpLoaded))))mask.set(b.key,false);
            bridge::merge(mask,nativeOwners.mask(actor->GetFormID()));
            rig.external=external;
            auto before=rig.moving;
            rig.sync(mask,serial);
            ++handoffUpdates;
            if(configs.trace)log(std::format("Cached handoff {:08X} moving {} -> {}",actor->GetFormID(),before,rig.moving));
        }
        if(player){
            const char* notice="";
            if(rig.smpOwner==compat::Owner::gt)notice="GT Softbody owns body motion.";
            else if(rig.smpOwner==compat::Owner::shape)notice="Shape Physics SMP controller owns body motion.";
            else if(rig.chestPercent==0)notice="Flat chest detected. Breast physics paused.";
            else if(rig.info.motionOff)notice="Active rules disable body motion.";
            else if(rig.external)notice="Soft Body Physics owns body motion.";
            else if(!rig.info.female&&rig.info.body=="himbo"&&!rig.info.himboMask)notice="HIMBO detected without helper weights. Check the active body mesh.";
            else if(!rig.info.female&&rig.info.body!="himbo")notice=rig.info.addonMask?"SOS/TNG helpers detected.":"No compatible add-on motion detected.";
            else if(!rig.moving)notice="No active player bones. Check the body rig and SMP ownership.";
            else if(!std::ranges::any_of(rig.bones,[](const Bone& b){return b.breast&&b.slot>=0;}))
                notice="No active chest bones. Check the skeleton and SMP ownership.";
            else if(!(rig.sliders?(livePreview&&playerChoice==rig.info.preset?livePreview->motion:rig.sliders->motion):breastScale.load()))
                notice="Breast motion is set to 0%.";
            playerNotice=notice;
        }
        rig.seen=true;
    }
    static Frame frame(const RE::NiTransform& t){
        auto row=[&](int n){auto& x=t.rotate.entry[n];return Q{x[0],x[1],x[2],0};};
        return {{t.translate.x,t.translate.y,t.translate.z,t.scale},row(0),row(1),row(2)};
    }
    void collect(Actor* player,Clock::time_point now){
        auto statusNow=autoSbp.load()?sbp.load():SbpStatus::off;
        if(previous!=statusNow){previous=statusNow;log(std::string("SBP ")+sbpText(statusNow));}
        owners={statusNow==SbpStatus::sampled,npcSlots.load(),npcRange.load()};
        bool inspect=inspectBodies.exchange(false);
        routineUs=meshScans=deferred=0;oldestDue=0;
        auto oldest=now;
        for(auto& [id,s]:crowd){
            s.seen=false;
            if(inspect){s.inspect={};s.nextMesh={};}
            auto due=std::min(s.inspect,s.nextMesh);
            if(!s.info.player&&due!=Clock::time_point{}&&due<=oldest){oldest=due;oldestDue=id;}
        }
        {
            std::lock_guard lock(guard);
            input.data->guards=compiled;liveRegions=menuRegions;
            livePreview=picker.chosen==playerChoice?picker.edit:std::nullopt;
            exactList=reported;
            if(reported){activeIds=sbpIds;owners.exact=&activeIds;}
            for(auto id:changed)if(auto it=crowd.find(id);it!=crowd.end())it->second.dirty=true;
            for(auto id:switches)if(auto it=crowd.find(id);it!=crowd.end())it->second.resync=true;
            for(auto id:meshUpdates)if(auto it=crowd.find(id);it!=crowd.end()){
                it->second.nextMesh={};it->second.inspect={};
            }
            for(auto [id,item]:outfitUpdates)if(auto it=crowd.find(id);it!=crowd.end()){
                it->second.inspect={};it->second.nextMesh={};
                using Slot=RE::BGSBipedObjectForm::BipedObjectSlot;
                auto armor=RE::TESForm::LookupByID<RE::TESObjectARMO>(item);
                if(!armor||(!armor->HasPartOf(Slot::kBody)&&!armor->HasPartOf(Slot::kModPelvisSecondary)))continue;
                auto& a=it->second.info;
                recovery.queue(configs.upkeep,maintenance::outfit,id,a.player,a.teammate,now);
                smp.queue(id,now);
            }
            for(auto id:furnitureEnds)if(auto it=crowd.find(id);it!=crowd.end()){
                auto& a=it->second.info;
                recovery.queue(configs.upkeep,maintenance::furniture,id,a.player,a.teammate,now);
            }
            furnitureEnds.clear();changed.clear();switches.clear();meshUpdates.clear();outfitUpdates.clear();
        }
        int range=configs.bounceDistance;
        int budget=governor.limit(player->IsInCombat()?combat.load():normal.load());
        cap=budget;
        const bool admitNPCs=budget>1&&range>0&&configs.angle>0;
        const auto position=player->GetPosition();
        auto origin=position,cameraOrigin=position;
        RE::NiPoint3 direction{},cameraDirection{};
        float threshold=0;
        if(admitNPCs){
            const auto angle=player->GetAngleZ();
            direction={std::sin(angle),std::cos(angle),0};
            threshold=std::cos(configs.angle*.00872664626f);
            cameraDirection=direction;
            auto camera=RE::PlayerCamera::GetSingleton();
            if(camera&&camera->cameraRoot){
                auto& transform=camera->cameraRoot->world;cameraOrigin=transform.translate;
                cameraDirection=transform.rotate*RE::NiPoint3{0,1,0};
                if(configs.camera){origin=cameraOrigin;direction=cameraDirection;}
            }
        }
        std::vector<std::pair<float,RE::NiPointer<Actor>>> nearby;
        // Count before budget, camera and range culling. An overload must never turn the switch off.
        observed=0;
        auto lists=admitNPCs||configs.clothes.enabled?RE::ProcessLists::GetSingleton():nullptr;
        if(lists&&admitNPCs)nearby.reserve(lists->highActorHandles.size());
        if(lists)for(auto h:lists->highActorHandles){
            auto a=h.get();if(!a||a.get()==player)continue;
            const auto location=a->GetPosition();
            float d=location.GetSquaredDistance(position);
            if(configs.clothes.inside(d)&&!a->IsDeleted()&&!a->IsDisabled()&&a->Get3D(false)&&
               !a->IsDead()&&eligible(a.get()))++observed;
            if(!admitNPCs||!(d<float(range*range)))continue;
            if(configs.angle<360&&d>96*96){
                auto delta=location-origin;delta.z+=70;
                if(direction.Dot(delta)<threshold*delta.Length())continue;
            }
            nearby.emplace_back(d,std::move(a));
        }
        std::ranges::sort(nearby,{},[](auto& entry){return std::pair{entry.first,entry.second->GetFormID()};});
        // Mark admission in the existing map instead of allocating a second
        // tree every frame. Empty new rigs reserve no slots until include().
        crowd[player->GetFormID()].seen=true;
        size_t admitted=0;
        for(size_t i=0;i<nearby.size()&&admitted+1<size_t(budget);++i){
            auto& ref=nearby[i].second;
            bool secondary=false;
            if(ref->IsDeleted()||ref->IsDisabled()||!ref->Get3D(false)||
               (configs.lineOfSight&&!player->HasLineOfSight(ref.get(),secondary)))continue;
            if(std::exchange(crowd[ref->GetFormID()].seen,true))continue;
            if(admitted!=i)nearby[admitted]=std::move(nearby[i]);
            ++admitted;
        }
        // Release departing actors before reserving slots for a different crowd.
        // Clear the mark so include() can confirm the actor still has usable 3D.
        std::erase_if(crowd,[&](auto& item){
            if(std::exchange(item.second.seen,false))return false;
            population.forget(item.first);item.second.clear();return true;
        });
        int request=inspectRequest.exchange(0);
        RE::NiPointer<Actor> inspected;
        if(request==1)inspected.reset(player);
        if(request==2)if(auto pick=RE::CrosshairPickData::GetSingleton()){
            auto target=pick->GetActiveTarget().get();
            if(target&&target.get()!=player)inspected.reset(target->As<Actor>());
        }
        if(inspected)if(auto it=crowd.find(inspected->GetFormID());it!=crowd.end()){
            it->second.nextMesh={};it->second.inspect={};
        }
        include(player,true,now,configs.collisionDistance>0);
        for(size_t i=0;i<admitted;++i){
            auto& [distance,ref]=nearby[i];
            auto delta=ref->GetPosition()-cameraOrigin;delta.z+=70;
            include(ref.get(),false,now,distance<float(configs.collisionDistance*configs.collisionDistance),distance,cameraDirection.Dot(delta)<0);
        }
        int paused=0,external=0,smpOwned=0;
        std::erase_if(crowd,[&](auto& item){
            auto& rig=item.second;
            if(!rig.seen){population.forget(item.first);rig.clear();return true;}
            paused+=rig.crowdPaused;
            external+=rig.external;
            smpOwned+=rig.smpOwner!=compat::Owner::local;
            return false;
        });
        requests.clear();
        for(auto& [id,rig]:crowd)if(!rig.attachments.empty())
            requests.push_back({id,rig.info.player,rig.info.teammate,rig.behind,rig.squared,rig.requested,&rig.granted});
        deniedGear=prioritize(requests,configs.performance.attachmentBudget);
        // Release every displaced reservation before granting any new one.
        if(!requests.empty()){
            for(auto& request:requests)if(!*request.grant)crowd.at(request.id).allocate(false,serial);
            for(auto& request:requests)if(*request.grant)crowd.at(request.id).allocate(true,serial);
        }
        activeGear=Bone::activeAttachments;
        inspectionUs=routineUs;scans=meshScans;deferredScans=deferred;
        if(request)reportAddon(inspected.get());
        nearbyCount=observed;
        pausedCount=paused;
        smp.update(now);
        for(auto id:smp.resync)if(auto it=crowd.find(id);it!=crowd.end())it->second.resync=true;
        smp.resync.clear();
        if(now>=nextTargets){
            nextTargets=now+std::chrono::seconds(1);
            std::map<std::string,std::string> targets;
            std::map<std::string,Personal::Key> ids;
            for(auto& [id,rig]:crowd){
                auto actor=RE::TESForm::LookupByID<Actor>(id);
                if(!actor||!eligible(actor)||!actor->GetActorBase())continue;
                std::string key;
                if(rig.info.player)key="Actor:Player";
                else if((id>>24)==0xff)key=std::format("Spawn:{:08X}",id);
                else{
                    auto file=actor->GetFile(0);
                    if(!file)continue;
                    FormToken token;token.id=id;
                    key=std::format("Ref:0x{:X}~{}",token.local(file->IsLight()),file->GetFilename());
                }
                ids.emplace(key,Personal::Key{id,actor->GetActorBase()->GetFormID(),0});
                if(rig.info.player)continue;
                auto name=actor->GetName();
                targets.emplace(key,std::format("{} / {:08X} / {}",name?name:"NPC",id,rig.info.body));
            }
            std::lock_guard lock(guard);
            editor.actors=std::move(targets);
            editor.ids=std::move(ids);editor.serialization=canSerialize;
        }
        actors=int(crowd.size());
        delegated=external;
        smpCount=smpOwned;
    }
    void validate(const Packet& done){
        auto& batch=*done.data;
        int n=int(batch.control.y);
        int hits=0,blends=0,asleep=0;
        for(int i=0;i<n;++i){
            blends+=batch.schedule[i].state==MotionPlan::interpolated;
            asleep+=batch.schedule[i].state==MotionPlan::asleep;
            auto& out=batch.results[i];
            for(auto q:{out.offset,out.rx,out.ry,out.rz})
                if(!(std::abs(q.x)<100&&std::abs(q.y)<100&&std::abs(q.z)<100&&std::isfinite(q.w)))
                    {out={};out.offset.w=-1;break;}
            hits+=out.offset.w>0;
        }
        contacts=hits;updated=n-blends-asleep;interpolated=blends;sleeping=asleep;
    }
    void startSample(Clock::time_point now,bool test){
        sample.begin(now,test);sampling=true;
        std::lock_guard lock(guard);
        lastSample=test?"Motion test running. Resume gameplay for four seconds.":"Sampling player motion...";
    }
    void loadSelected(){
        FileRequest file;
        {
            std::lock_guard lock(guard);
            if(!browser.waiting)return;
            file=browser.request;
            configs.playerPreset=picker.saved;
        }
        std::string error;
        try{
            using A=cbpc::Action;
            auto root=plugins/"KineticRig";
            if(file.transfer!=Transfer::none){
                if(file.transfer==Transfer::inspect){
                    auto plan=std::make_shared<migration::Plan>(migration::scan(root/"Import"/"NBCPP"));
                    log("Migration: "+plan->summary);
                    for(auto& note:plan->notes)log("  "+note);
                    std::lock_guard lock(guard);
                    browser.plan=std::move(plan);browser.waiting=false;return;
                }
                if(file.transfer==Transfer::recovery||file.transfer==Transfer::disableRecovery){
                    std::string name;
                    if(file.transfer==Transfer::recovery){
                        if(!file.plan)throw std::runtime_error("Scan the saved data again.");
                        name=migration::publishRecovery(root,*file.plan);
                    }
                    auto value=std::filesystem::path(name).wstring();
                    if(!saveSetting(L"Import",L"RecoveryRules",value.c_str()))
                        throw std::runtime_error("Unable to save the recovery selection. Check User.ini.");
                    changedFiles();
                    std::lock_guard lock(guard);
                    browser.waiting=false;browser.request={};
                    browser.migrationResult=name.empty()?"Native reset rules selected.":"Selected "+name+". See Physics > Recovery and backups.";
                    reload=true;return;
                }
                const bool activate=file.transfer==Transfer::activate;
                if(activate&&!configs.rulesFile.empty())throw std::runtime_error("Select automatic rules first.");
                std::string result="Imported rules disabled.",selection;
                if(file.transfer!=Transfer::disable){
                    if(!file.plan)throw std::runtime_error("Scan the saved data again.");
                    auto name=migration::publish(root,*file.plan,activate);
                    changedFiles();
                    result="Saved Presets/Imported/"+name;
                    if(activate){selection=name+".ini";result+=" and activated regional rules.";}
                }
                if(file.transfer!=Transfer::presets){
                    auto value=std::filesystem::path(selection).wstring();
                    if(!saveSetting(L"Import",L"RegionalRules",value.c_str()))
                        throw std::runtime_error("Unable to save imported rule selection. Check User.ini.");
                }
                log(result);
                std::lock_guard lock(guard);
                browser.waiting=browser.transferring=false;browser.plan.reset();browser.request={};
                browser.migrationResult=result;reload=true;return;
            }
            if(file.action==A::scan||file.action==A::folder){
                auto result=cbpc::scan(file.action==A::folder?root/"Import":plugins,file.action==A::folder);
                log("CBPC scan "+result.summary);
                for(auto& line:result.notes)log("  "+line);
                std::lock_guard lock(guard);
                browser.review=std::move(result);browser.waiting=false;return;
            }
            if(file.action==A::attachments||file.action==A::disable){
                cbpc::Attachments next;
                if(file.action==A::attachments)next.load(root,cbpc::save(root,file.parts,true));
                auto name=std::filesystem::path(next.file).wstring();
                if(!saveSetting(L"Import",L"Attachments",name.c_str()))
                    throw std::runtime_error("Cannot save the attachment selection to KineticRig/User.ini.");
                attachments=std::move(next);
                for(auto& [id,rig]:crowd)rig.dirty=true;
                auto status=attachments.file.empty()?"Imported attachments disabled.":"Enabled Attachments/"+attachments.file;
                log(status);
                std::lock_guard lock(guard);
                browser.activeAttachments=attachments.file;
                browser.waiting=browser.importing=false;
                picker.feedback=status;return;
            }
            if(file.action==A::body)file.path=cbpc::save(root,file.parts,false);
            if(file.snapshot){error=file.saveNew(plugins/"KineticRig",configs);if(error.empty())changedFiles();}
            if(error.empty())error=file.apply(plugins/"KineticRig",configs,assignments,resolveRecord,[this](const std::string& path){
                auto value=std::filesystem::path(path).wstring();
                // An explicit empty value also clears a legacy selection.
                return saveSetting(L"Rules",L"File",value.c_str());
            });
        }catch(const std::exception& e){error=e.what();}
        if(error.empty()){
            reportRules(file.rules);
            indexForms();
            for(auto& [id,rig]:crowd)rig.dirty=true;
            ticks=0;
        }
        std::lock_guard lock(guard);
        browser.waiting=false;
        if(!error.empty()){
            log(error);browser.error=error;return;
        }
        browser.browsing=browser.saving=browser.importing=false;
        picker.refresh(configs,false);
        if(file.rules){
            browser.selectedRules=file.path;
            ruleFallback.clear();browser.fallback.clear();
            if(!file.path.empty())picker.select("");
        }else picker.select(lower(file.path));
        picker.feedback=file.snapshot?"Saved "+file.path+". Resume to preview.":"Loaded. Resume gameplay to see the effect.";
        profileStatus=std::format("{} loaded profiles, {} available presets, {} actor targets, {} conditional rules",
            configs.profiles.size(),picker.paths.size()-1,assignments.size(),assignments.conditions.size());
        log(std::string(file.rules?"Loaded rules ":"Previewing preset ")+(file.path.empty()?"Automatic":file.path));
    }
#include "maintenance_runtime.inc"
    void tick(){
        if(!active)return;
        if(!enabled){
            keyboard.armed=false;
            if(!crowd.empty()||sampling)clear();
            if(gtPreview.actor)gtPreview.restore(true);
            if(!gtManaged.empty())stopUltra(true);
            gtRequest=0;
            return;
        }
        if(!reload&&filePending.exchange(false))loadSelected();
        if(!reload&&editorPending.exchange(false)){
            std::optional<RegionEdit> request;
            {std::lock_guard lock(guard);request=editor.pending;}
            if(request){
                std::string status;
                try{
                    if(request->local||request->preview||request->revert){
                        if(request->revert){
                            personal.preview.reset();status="Regional preview ended.";
                        }else{
                            auto key=request->person;
                            auto who=RE::TESForm::LookupByID<Actor>(key.ref);
                            if(!request->remove&&(!who||!eligible(who)||!who->GetActorBase()||who->GetActorBase()->GetFormID()!=key.base))
                                throw std::runtime_error("Actor changed. Select again.");
                            personal.assign(key,request->remove?"":request->generate(configs),request->preview);
                            status=request->preview?"Preview active.":request->remove?"Removed save-specific assignment.":"Assigned. Save your game to keep this choice.";
                        }
                        for(auto& [id,rig]:crowd)rig.dirty=true;
                    }else{
                        status=request->save(plugins/"KineticRig",configs);changedFiles();reload=true;
                    }
                }
                catch(const std::exception& e){status=e.what();}
                auto list=RegionEdit::existing(plugins/"KineticRig");
                std::lock_guard lock(guard);
                editor.refreshRules(std::move(list),personal);
                editor.message=status;editor.pending.reset();
            }
        }
        auto ui=RE::UI::GetSingleton();auto player=RE::PlayerCharacter::GetSingleton();
        if(!ui||ui->GameIsPaused()||!player||!player->Get3D(false)){keyboard.armed=false;if(then!=Clock::time_point{})++epoch;then={};return;}
        if(sceneChanged.exchange(false)){
            captureParticipants();
            scenes::reset();
            // OStim sends the thread ID, not a reliable actor list. Discard
            // old transforms during the short window when meshes are swapped.
            ++epoch;then=lastAppliedPost={};
            for(auto& [id,rig]:crowd){
                auto a=RE::TESForm::LookupByID<Actor>(id);
                auto root=a?a->Get3D(false):nullptr;
                if(root&&root==rig.root.get())for(auto& b:rig.bones)
                    if(b.applied&&root->GetObjectByName(Text(b.rule.name))==b.object.get())b.release();
                rig.clear(false);
            }
            crowd.clear();population={};
            resumeAfter=Clock::now()+std::chrono::milliseconds(350);
            log("OStim transition / dropped stale poses, waiting 350 ms for replacement meshes");
        }
        if(Clock::now()<resumeAfter){keyboard.armed=false;return;}
        shortcut(ui);
        filesTask();
        if(labPending.exchange(false)){
            std::optional<LabControls::Request> request;
            {std::lock_guard lock(guard);request=labMenu.pending;}
            if(request){
                std::string result;
                try{result=smp.apply(*request);if(request->save)changedFiles();}
                catch(const std::exception& e){result=e.what();}
                log(result);
                std::lock_guard lock(guard);labMenu.pending.reset();labMenu.status=result;
                labMenu.saved=smp.saved;
            }
        }
        if(auto action=gtRequest.exchange(0)){
            clear();
            std::string result;
            if(action==3){
                gtPreview.restore(true);result="GT preview ended.";
            }else{
                RE::NiPointer<Actor> who;
                if(action==1||(action>=10&&action<20))who.reset(player);
                else if(auto pick=RE::CrosshairPickData::GetSingleton()){
                    auto ref=pick->GetActiveTarget().get();
                    if(ref&&ref.get()!=player)who.reset(ref->As<Actor>());
                }
                if(action>=10){
                    auto base=who?who->GetActorBase():nullptr;
                    unsigned mode=action%10;
                    if(!base||!eligible(who.get())||!canSerialize||(who->GetFormID()>>24)==0xff)
                        result="Choose a stable adult actor with a loaded save.";
                    else if(!mode){
                        personal.ultra.erase(who->GetFormID());gtScan={};
                        result="GT Ultra preference removed.";
                    }else if(!compat::canPreviewGT(who->IsPlayerRef(),base->IsUnique(),base->GetSex()==RE::SEX::kFemale,
                               who->IsChild(),base->GetFormID())||!gtInstalled||!smpLoaded)
                        result="Requires GT, FSMP and a unique adult female actor.";
                    else if(mode>1&&!scenes::available)result="OStim is unavailable.";
                    else{
                        gtPreview.restore(true);
                        personal.ultra[who->GetFormID()]={who->GetFormID(),base->GetFormID(),mode};
                        gtScan={};result="GT Ultra policy selected. Save the game to keep this choice.";
                    }
                }else if(who&&personal.ultra.contains(who->GetFormID()))result="Remove the saved Ultra policy before previewing.";
                else result=who&&!eligible(who.get())?"Outside the adult NPC rig filter.":gtPreview.preview(who.get(),gtInstalled,smpLoaded);
            }
            log(result);
            std::lock_guard lock(guard);gtResult=result;
            resumeAfter=Clock::now()+std::chrono::milliseconds(350);
            return;
        }
        ++ticks;
        if(reload.exchange(false)){
            personal.preview.reset();
            flushSettings(true);
            Library replacement;replacement.load(plugins);
            if(replacement.profiles.empty()&&!configs.profiles.empty()){
                log("Reload skipped because no valid rig profiles were found.");
                for(auto& issue:replacement.warnings)log(issue);
            }else{
                clear();configs=std::move(replacement);settings();labels.clear();resolveForms();readGrip();readAddon();readAttachments();
                reportRules(true);
                traceDue=configs.trace?Clock::now()+std::chrono::seconds(4):Clock::time_point{};
            }
            ticks=0;
            auto list=RegionEdit::existing(plugins/"KineticRig");
            std::lock_guard lock(guard);
            editor.refreshRules(std::move(list),personal);
            picker.refresh(configs,!picker.paths.empty()&&browser.selectedRules.empty());
            browser.selectedRules=configs.rulesFile;
            browser.activeAttachments=attachments.file;
            browser.regionalFile=configs.regionalFile;
            browser.recoveryFile=configs.upkeep.recoveryFile;
            browser.dynamicHair=dynamicHair;
            browser.fallback=ruleFallback;
            if(!configs.rulesFile.empty()&&ruleFallback.empty())picker.select("");
            profileStatus=std::format("{} loaded profiles, {} available presets, {} actor assignment targets, {} of {} profile factions",configs.profiles.size(),picker.paths.size()-1,assignments.size(),factions.size(),configs.factions.size());
            log(profileStatus);
        }
        if(syncUltra(Clock::now()))return;
        if(traceDue!=Clock::time_point{}&&Clock::now()>=traceDue&&!crowd.empty()){
            traceDue={};
            checkRigs(false);
        }
        service(player,Clock::now());
        bool picked=false;
        {
            std::lock_guard lock(guard);
            if(picker.pending){
                playerChoice=picker.chosen;
                picker.pending=false;
                if(playerChoice.empty()&&picker.saved.empty())picker.feedback="Using active rules.";
                if(auto it=crowd.find(player->GetFormID());it!=crowd.end())it->second.inspect={};
                ticks=0;picked=true;
            }
        }
        if(picked)startSample(Clock::now(),false);
        // Menu callbacks publish plain values. Only the game thread touches
        // live bindings. Already queued worker packets keep their own settings.
        if(optionsChanged.load()){
            RigOptions::Refresh refresh{};
            {
                std::lock_guard lock(guard);
                refresh=configs.apply(menuOptions);
                optionsChanged=false;
            }
            for(auto& [id,rig]:crowd){
                rig.wake=true;
                if(refresh.mesh)rig.nextMesh={};
                if(rig.info.player?refresh.player:refresh.npcs)rig.inspect={};
            }
            ticks=0; // Allow a changed SkipUpdates value to take effect now.
        }
        if(!solver){
            solver=std::make_unique<Solver>();
            pipeline=std::make_unique<Pipeline>(*solver);
            message(std::string("CPU / ")+solver->simd+" / FP32");
        }
        auto timer=RE::BSTimer::GetSingleton();
        if(timer&&timer->runTimeMS!=lastFrame){
            lastFrame=timer->runTimeMS;
            governor.sampleFrame(timer->realTimeDelta*1000.f);
            frameUs=int(governor.frameMs*1000);
        }
        if(!dynamic)governor.pressure=0;
        auto now=Clock::now();
        float dt=std::chrono::duration<float>(now-then).count();
        if(dt<.002f||skipCapture(ticks,configs.skip,dt))return;
        ticks=0;
        if(testRequested.exchange(false))startSample(now,true);
        const float sampleAge=sampling?std::chrono::duration<float>(now-sample.start).count():0;
        const float stimulus=sampling&&sample.preview?MotionCheck::stimulus(sampleAge):0;
        bool reset=then==Clock::time_point{}||dt>.12f;
        if(reset){++epoch;lastAppliedPost={};poseUs=0;}
        bool asynchronous=!retiredSolver&&delivery.requestQueue(governor.choose(mode.load(),nodes.load(),budgetUs.load(),fps.load()));
        usingQueue=asynchronous;
        auto finish=[&](bool deferred=false){
            auto us=int(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-now).count());
            elapsed=us;
            if(lastAppliedPost!=Clock::time_point{})
                poseUs=int(std::min<int64_t>(2147483647,std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-lastAppliedPost).count()));
            governor.finish(us,deferred,dynamic.load(),fps.load(),budgetUs.load());
            pressure=governor.pressure;
            if(sampling&&sampleAge>=4){
                sampling=false;
                auto result=sample.report();
                auto travel=sample.travel();
                auto notice=playerNotice.load();
                if(*notice)log(std::string("Player motion: ")+notice);
                log(std::format("{} | actors {} nodes {} SBP handoffs {} | {} | motion {}% damping {}% | dropped {} deferred {}",
                    result,actors.load(),nodes.load(),delegated.load(),asynchronous?"async":"direct",
                    breastScale.load(),dragScale.load(),dropped.load(),pendingFrames.load()));
                log(travel);
                std::lock_guard lock(guard);
                lastSample=std::format("Chest writes {}/{}   peak {:.3f}   world {:.3f}   changed {}/{}\n{}",
                    sample.writes,sample.candidates,std::sqrt(sample.peak),std::sqrt(sample.worldPeak),sample.replaced,sample.checked,travel);
            }
        };
        bool ready=false,received=false,expiredPacket=false;
        // Drain in order. Only the latest matching frame can be applied.
        while(!retiredSolver){
            int rc=pipeline->receive(output,!asynchronous);
            if(rc<0){
                // A timed-out worker may still own its history and packet.
                // Leave them intact and start independent direct history.
                auto replacement=std::make_unique<Solver>();
                retiredSolver=std::move(solver);solver=std::move(replacement);
                usingQueue=false;asynchronous=false;ready=false;reset=true;
                ++epoch;lastAppliedPost={};
                message("Physics worker unavailable. Using Direct until restart.");
                break;
            }
            if(!rc)break;
            received=true;
            expiredPacket=now-output.posted>=std::chrono::milliseconds(90);
            if(ready)++dropped;
            workerUs=output.solveUs;governor.sampleSolve(output.solveUs);
            ready=asynchronous&&!reset&&output.epoch==epoch&&!expiredPacket;
            if(!ready)++dropped;
        }
        if(asynchronous&&received&&delivery.received(expiredPacket))
            log("Three expired physics results. Using Direct for 60 updates before retrying asynchronous delivery.");
        const bool saturated=!retiredSolver&&pipeline->full();
        if(saturated)++pendingFrames;
        if(ready)validate(output);
        auto& batch=*input.data;
        if(!saturated)then=now;
        auto phaseStart=Clock::now();
        collect(player,now);
        collectUs=micros(phaseStart);phaseStart=Clock::now();
        const auto& perf=configs.performance;
        int n=0,m=0,who=0,playerStart=0,playerEnd=0;
        Object* arms=nullptr;
        int redirects=0;
        if(gripPolicy.firstPerson&&configs.collisionDistance>0){
            auto camera=RE::PlayerCamera::GetSingleton();
            if(camera&&camera->IsInFirstPerson())arms=player->Get3D(true);
        }
        const float palm=gripPolicy.active&&gripActions.load()?gripPolicy.palm:0.f;
        auto write=[&](Bone& b,Frame frameData,grip::Arm arm=grip::Arm::none){
            for(auto& geometry:b.rule.geometry){
                if(m>=SHAPES)throw std::runtime_error("Shape capacity exceeded");
                auto end=arm==grip::Arm::hand&&palm>4?grip::endpoint(arm,geometry,palm):geometry.b;
                batch.shapes[m++]={frameData,geometry.a,end,{float(who),float(b.label),geometry.scale,float(b.label)}};
            }
        };
        int counts[3]{},fits=0;
        for(auto& [id,rig]:crowd){
            if(sampling&&rig.info.player)for(auto& b:rig.bones){
                if(!b.breast||!b.applied||!b.object->parent)continue;
                if(b.held.pose.offset.x==0&&b.held.pose.offset.y==0&&b.held.pose.offset.z==0)continue;
                ++sample.checked;
                if(b.object->local.translate.GetSquaredDistance(b.last.translate)>.000001f)++sample.replaced;
            }
            ++who;rig.capture();++counts[rig.detail];fits+=rig.fitted;
            if(rig.collisions)for(auto index:rig.sources){
                auto& b=rig.bones[index];
                if(!b.valid||(b.breast&&rig.chestPercent==0))continue;
                auto source=frame(b.world);
                if(arms&&b.arm!=grip::Arm::none&&arms!=rig.root.get()){
                    // Resolve on the game thread each frame. First-person arms
                    // may be replaced independently of the body skeleton.
                    auto obj=arms->GetObjectByName(Text(b.rule.name));
                    if(obj&&obj->parent&&obj!=b.object.get()){
                        auto first=frame(obj->world);
                        if(grip::redirect(b.arm,source,&first))++redirects;
                    }
                }
                write(b,source,b.arm);
            }
        }
        if(gripPolicy.active)gripSources=redirects;
        full=counts[0];medium=counts[1];low=counts[2];fittedNodes=fits;
        captureUs=micros(phaseStart);phaseStart=Clock::now();
        int colliders=m;who=0;bool chainPass=false;
        int receivers[2]{};
        const float motion=breastScale.load()*.01f,contact=contactScale.load()*.01f,damping=dragScale.load()*.01f;
        bool retuned=lastRegions!=liveRegions||motion!=lastTuning.x||contact!=lastTuning.y||damping!=lastTuning.z;
        if(!saturated){lastRegions=liveRegions;lastTuning={motion,contact,damping,0};}
        batch.beginCapture(motion,contact,damping,liveRegions,livePreview);
        for(auto& [id,rig]:crowd){
            ++who;
            if(rig.info.player)playerStart=n;
            const auto* settings=rig.sliders?&*rig.sliders:nullptr;
            if(settings&&rig.info.player&&livePreview&&rig.info.preset==playerChoice)settings=&*livePreview;
            bool contactEnabled=settings?settings->contact>0:contact>0;
            int chains[2][3]={{-1,-1,-1},{-1,-1,-1}};
            const bool wake=rig.wake||reset||retuned;
            if(!saturated)rig.wake=false;
            const uint8_t phase=uint8_t((id*2654435761u)>>24);
            auto plan=[&](bool cloth){
                return MotionPlan{uint8_t(wake?0:perf.rate(rig.detail,rig.behind,cloth)),phase,perf.sleep};
            };
            const MotionPlan body=plan(false),gear=plan(true);
            for(auto& b:rig.bones)if(b.slot>=0&&b.valid){
                if(n>=BONES)throw std::runtime_error("Motion capacity exceeded");
                bool affected=rig.collisions&&b.rule.affected&&contactEnabled;
                Q links{float(m),affected?float(b.rule.geometry.size()):0.f,float(b.slot),float(b.token)};
                Q quality=qualityFor(rig.detail,configs.contacts);
                if(b.breast){
                    quality.z=1;
                    if(links.y>0&&b.rule.body.tune.x>0)++receivers[rig.info.player];
                }
                auto& j=batch.stage(n,b.rule.body,links,quality,{},b.region,settings);
                j.basis=frame(b.parentWorld);
                batch.schedule[n]=b.attachment?gear:body;
                if(b.chain>=0)chains[b.chain/3][b.chain%3]=n;
                j.target=frame(b.world).origin;j.target.w=reset?1.f:0.f;
                if(rig.info.player&&stimulus!=0)j.target.z+=MotionCheck::drive(b.breast?0:b.region,stimulus);
                if(affected)write(b,frame(b.world));
                jobs[n++]=&b;
            }
            if(rig.info.player)playerEnd=n;
            for(auto& seq:chains){
                if(seq[0]<0||seq[1]<0||seq[2]<0)continue;
                auto& first=batch.jobs[seq[0]];
                float slack=rig.detail<2?configs.slack*first.basis.origin.w:0.f;
                first.chain={float(seq[1]),float(seq[2]),slack,configs.compliance};
                for(int k=1;k<3;++k)if(jobs[seq[k]]->inherits)
                    batch.jobs[seq[k]].quality.w=1;
                chainPass=true;
            }
        }
        playerReceivers=receivers[1];npcReceivers=receivers[0];
        stageUs=micros(phaseStart);publishUs=boneWrites=branches=0;
        nodes=n;
        if(sampling){++sample.frames;sample.resets+=reset;}
        if(!n){lastAppliedPost={};updated=interpolated=sleeping=contacts=poseUs=workerUs=directUs=0;finish();return;}
        batch.control={reset?1.f/60:std::min(dt,.066f),float(n),float(m),float(colliders)};
        batch.chains=chainPass;
        input.epoch=epoch;
        auto publish=[&](bool fresh){
            auto begin=Clock::now();
            int applied=0,changed=0,passes=0;
            bool batchWrites=perf.batch&&!sampling;
            bool chestHit[2]{};
            for(int i=0;i<n;++i){
                auto& b=*jobs[i];auto& out=batch.results[i];
                b.apply(out,batch.jobs[i],fresh,batchWrites);
                changed+=b.changed;
                applied+=b.applied;
                if(fresh&&b.applied&&b.breast&&out.offset.w>0&&batch.jobs[i].links.y>0&&batch.jobs[i].tune.x>0)
                    chestHit[i>=playerStart&&i<playerEnd]=true;
                if(sampling&&i>=playerStart&&i<playerEnd){
                    if(b.applied)sample.measure(b.region,b.token,out.offset);
                    if(!b.breast)continue;
                    ++sample.candidates;
                    if(b.applied){
                        auto neutral=b.object->parent->world*b.base;
                        auto v=out.offset;
                        sample.applied(v.x*v.x+v.y*v.y+v.z*v.z,
                            b.object->world.translate.GetSquaredDistance(neutral.translate));
                    }
                }
            }
            if(batchWrites&&changed){
                // All locals are final before the first downward pass.
                for(auto& [id,rig]:crowd)passes+=updateBranches(rig.bones);
                for(int i=0;i<n;++i)if(auto& b=*jobs[i];b.changed&&b.object->parent==b.boundParent){
                    b.priorParent=b.object->parent->world;b.priorWorld=b.object->world;
                }
            }
            boneWrites=changed;branches=batchWrites?passes:changed;publishUs=micros(begin);
            if(chestHit[1])++playerHitFrames;
            if(chestHit[0])++npcHitFrames;
            if(sampling){
                if(!applied)++sample.missing;
                else if(fresh)++sample.fresh;
                else ++sample.held;
            }
            return applied;
        };
        if(asynchronous&&!ready&&!reset)++missed;
        if(asynchronous&&ready){
            deliverPoses(*output.data,batch);
            if(publish(true))lastAppliedPost=output.posted;
            else {++dropped;++missed;}
        }
        if(asynchronous&&!ready){
            bool expired=reset||now-lastAppliedPost>=std::chrono::milliseconds(90);
            for(int i=0;i<n;++i){
                auto& b=*jobs[i];
                if(b.applied&&!expired)batch.results[i]=b.held.project(batch.jobs[i],batch.guards);
                else batch.results[i].offset.w=-1;
            }
            // Animation can overwrite last frame's local transform before a
            // worker result arrives. Reproject and apply to this frame's base.
            if(!expired)protectChains(batch);
            publish(false);
        }
        if(saturated){finish(true);return;}
        if(asynchronous){
            // A worker may fail between receive and post. The next receive
            // switches to independent Direct mode instead of disabling physics.
            if(!pipeline->post(input))++dropped;
        }else{
            // receive(wait=true) above drained any earlier asynchronous work.
            // The game thread owns the solver until the next post.
            auto begin=Clock::now();
            if(!solver->solve(batch))
                throw std::runtime_error("Direct physics solve failed");
            directUs=int(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-begin).count());
            governor.sampleSolve(directUs.load());
            validate(input);
            publish(true);
            lastAppliedPost=begin;
        }
        finish();
    }
};
State& state(){static State* s=new State;return *s;}
constexpr uint32_t personalType=0x4B525247; // KRRG
constexpr uint32_t ultraType=0x4B524754;
void storePersonal(SKSE::SerializationInterface* io){
    for(auto& [_,record]:state().personal.ultra)
        if(!io->WriteRecord(ultraType,1,&record,sizeof(record)))log("Cannot save GT Ultra choice.");
    for(auto& [key,entry]:state().personal.saved){
        auto data=Personal::encode(key,entry);
        if(!io->WriteRecord(personalType,1,data.data(),uint32_t(data.size())))log("Cannot save regional choice.");
    }
}
void readPersonal(SKSE::SerializationInterface* io){
    auto& data=state().personal;data={};
    uint32_t type=0,version=0,length=0;
    while(io->GetNextRecordInfo(type,version,length)){
        if(type==ultraType&&version==1&&length==sizeof(Personal::Ultra)){
            Personal::Ultra old{},now{};
            if(io->ReadRecordData(&old,length)!=length||!old.valid())continue;
            now.mode=old.mode;
            if(data.ultra.size()<1024&&io->ResolveFormID(old.ref,now.ref)&&io->ResolveFormID(old.base,now.base)&&now.valid())
                data.ultra[now.ref]=now;
            continue;
        }
        if(type!=personalType||version!=1||length>Personal::maxRecord+12)continue;
        std::string record(length,'\0');
        auto resolve=[&](Id old){Id now=0;return io->ResolveFormID(old,now)?now:0u;};
        if(io->ReadRecordData(record.data(),length)!=length||!data.decode(record,resolve))
            log("Skipped invalid or unresolved save-specific regional choice.");
    }
}
MenuPage frameworkPage;
#include "native3ba.inc"
void CALLBACK probe(void*,BOOLEAN){
    auto& s=state();
    if(!s.monitor||s.probing.test_and_set())return;
    try{
        if(s.autoSbp)s.sbp=s.monitor->poll();
        else s.sbp=SbpStatus::off;
    }catch(...){s.sbp=SbpStatus::unreadable;}
    s.probing.clear();
}
void CALLBACK schedule(void*,BOOLEAN){
    auto& s=state();
    if(s.writes.busy())s.flushSettings();
    if(s.backupDue)s.backupIfDue();
    if(!s.active){
        if(!s.waitingForWorld)return;
        // Timer callbacks may overlap. Sample at most four times per second.
        static std::atomic<ULONGLONG> next{};
        auto now=GetTickCount64(),due=next.load();
        if(now<due||!next.compare_exchange_strong(due,now+250))return;
    }
    auto ticket=s.scheduled.claim();if(!ticket)return;
    // SKSE may dispose of a queued task without running it while loading.
    auto lease=std::shared_ptr<TaskGate>(&s.scheduled,[ticket](TaskGate* gate){gate->finish(ticket);});
    SKSE::GetTaskInterface()->AddTask([ticket,lease]{
        auto& s=state();
        if(!lease->current(ticket))return;
        if(!s.active){
            if(!s.waitingForWorld)return;
            auto ui=RE::UI::GetSingleton();
            if(!ui)return;
            if(ui->IsMenuOpen("Main Menu")){s.waitingForWorld=false;return;}
            auto player=RE::PlayerCharacter::GetSingleton();
            if(!s.directStart.ready(ui->IsMenuOpen("HUD Menu"),ui->GameIsPaused(),ui->IsMenuOpen("Loading Menu"),
                player&&player->GetParentCell()&&player->Get3D(false)))return;
            if(!s.waitingForWorld.exchange(false))return;
            if(!native3::session)native3::begin();
            s.reload=true;s.active=true;
            log("Direct cell startup detected. Initializing Kinetic Rig.");
        }
        try{native3::tick();}
        catch(const std::exception& ex){
            native3::failed=true;
            native3::message(std::string("Integration stopped: ")+ex.what());
            std::lock_guard lock(native3::shared.mutex);native3::shared.ready=false;
        }
        try{s.tick();}
        catch(const std::exception& ex){s.enabled=false;s.clear();s.message(std::string("Physics paused after error: ")+ex.what());}
        lease->finish(ticket);
    });
}
template<class Edit> bool updateRig(Actor* a,Edit edit){
    if(!a)return false;
    auto& s=state();auto id=a->GetFormID();
    std::lock_guard lock(s.guard);
    if(!edit(s.controls[id]))return false;
    s.changed.insert(id);return true;
}
// Tasklet callbacks only read the actor ID and enqueue ordinary values.
// Skeletal access, pose restoration and slot changes stay on the game thread.
template<class Edit> void handoff(Actor* a,Edit edit){
    if(!a)return;
    auto& s=state();auto id=a->GetFormID();
    std::lock_guard lock(s.guard);
    if(edit(s.controls[id]))s.switches.insert(id);
}
bool setActor(Static*,Actor* a,bool running){
    if(!a)return false;
    handoff(a,[&](MotionMask& x){return x.set("",running);});
    return true;
}
bool setNodes(Static*,Actor* a,std::vector<Text> nodes,bool running){
    if(!a)return false;
    std::vector<std::string> names;
    for(auto& node:nodes){
        if(node.empty())return false;
        names.emplace_back(node.c_str());
    }
    if(!MotionMask::valid(names))return false;
    handoff(a,[&](MotionMask& x){return x.batch(names,running);});
    return true;
}
void refresh(Static*,Actor* a){
    if(!a)return;
    auto& s=state();auto id=a->GetFormID();
    std::lock_guard lock(s.guard);s.changed.insert(id);
}
void reload(Static*){state().reload=true;}
bool mix(Static*,Actor* a,Text key,float weight,Text contact,float strength){
    return updateRig(a,[&](Options& x){return x.mix(key.c_str(),weight,contact.c_str(),strength);});
}
bool putVolume(Static*,Actor* a,Text n,int slot,Array points,float scale,bool receiver){
    return updateRig(a,[&](Options& x){return x.volume(n.c_str(),slot,points,scale,receiver);});
}
bool removeVolume(Static*,Actor* a,Text n,int slot,bool receiver){
    return updateRig(a,[&](Options& x){return x.volume(n.c_str(),slot,{},1,receiver,true);});
}
bool reportOwners(Static*,std::vector<Actor*> actors,bool useList){
    if(actors.size()>5)return false;
    std::set<Id> ids;
    for(auto* a:actors){
        if(!a||!a->GetFormID())return false;
        ids.insert(a->GetFormID());
    }
    auto& s=state();std::lock_guard lock(s.guard);
    s.reported=useList;s.sbpIds=std::move(ids);return true;
}
bool natives(VM* vm){
    if(!startupComplete||!vm)return false;
    journal.stage("Papyrus VM ready. Binding native functions.");
    native3::init(vm);
    scenes::vm=vm;
    vm->RegisterFunction("SetSBPNPCs",script,reportOwners,true);
    vm->RegisterFunction("SetActorPhysics",script,setActor,true);
    vm->RegisterFunction("SetNodePhysics",script,setNodes,true);
    vm->RegisterFunction("RebindActor",script,refresh,true);
    vm->RegisterFunction("ReloadRigs",script,reload);
    vm->RegisterFunction("SetRigMix",script,mix,true);
    vm->RegisterFunction("PutVolume",script,putVolume,true);
    vm->RegisterFunction("RemoveVolume",script,removeVolume,true);
    vm->RegisterFunction("ReleaseVersion",script,+[](Static*){return Text("0.9.15");});
    journal.stage("Registered Kinetic Rig native API");
    return true;
}
void save(const wchar_t* key,const wchar_t* value,const wchar_t* section=L"Physics"){
    state().writes.queue(section,key,value);
}
void saveStatus(MenuPage& page){
    auto& writes=state().writes;
    if(writes.failed)page.print("Cannot save KineticRig/User.ini. Retrying automatically.",nullptr);
    else if(writes.busy())page.print("Saving settings...",nullptr);
}
// Wall time spent inside our own UI callbacks, including any wait on the
// shared state. No per-frame log traffic or framework rendering included.
struct MenuTiming {
    static inline std::atomic_int64_t peakUs{0};
    static inline std::atomic_uint slow{0};
    Clock::time_point start=Clock::now();
    ~MenuTiming(){
        auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
        auto old=peakUs.load();
        while(us>old&&!peakUs.compare_exchange_weak(old,us)){}
        if(us>=4000)++slow;
    }
    static void show(MenuPage& page){
        char line[128];
        std::snprintf(line,sizeof(line),"KR menu peak %.2f ms | 4 ms or more: %u",peakUs.load()/1000.,slow.load());
        page.print(line,nullptr);
        if(page.small("Reset menu timing")){peakUs=0;slow=0;}
    }
};
void regionalControls(MenuPage& page,State& s){
    if(s.picker.edit)drawRegions(page,s.picker.edit->regions,[](const auto&,int){},true);
    else drawRegions(page,s.menuRegions,[](const std::string& key,int value){
        save(std::wstring(key.begin(),key.end()).c_str(),std::to_wstring(value).c_str(),L"Regions");
    });
    saveStatus(page);
}
void renderMotion(MenuPage& page){
    MenuTiming timing;
    auto& s=state();
    {
        std::lock_guard lock(s.guard);
        regionalControls(page,s);
    }
    if(!s.enabled)page.print("Physics paused. Resume on the Physics page to see changes.",nullptr);
    MenuTiming::show(page);
}
void renderNative(MenuPage& page){
    MenuTiming timing;
    native3::draw(page);
}
void render(MenuPage& page){
    MenuTiming timing;
    auto& s=state();std::unique_lock lock(s.guard);
    auto line=[&](std::string text){page.print(text.c_str(),nullptr);};
    line("Kinetic Rig 0.9.15");line(s.status);
    if(s.menuOptions.clothes.enabled)line(s.crowdStatus());
    page.print("Open Motion sliders for jiggliness and gravity (VR: Motion).",nullptr);
    MenuTiming::show(page);
    line(std::format("{} actors   {} bones   {} contacts",s.actors.load(),s.nodes.load(),s.contacts.load()));
    line(std::format("Breast receivers   player {}   NPCs {}",s.playerReceivers.load(),s.npcReceivers.load()));
    line(std::format("Breast contact frames   player {}   NPCs {}",s.playerHitFrames.load(),s.npcHitFrames.load()));
    if(int redirected=s.gripSources.load();redirected>=0)
        line(std::format("GRIP   {} first-person sources   {}",redirected,s.gripActions.load()?"touch/grab":"idle"));
    line(std::format("Since game load: {} cached handoffs, {} full rig bindings",s.handoffUpdates.load(),s.bindings.load()));
    if(s.active&&s.enabled){
        auto inspect=[&](const char* label,int request){
            if(page.small(label)){
                s.addonReport="Resume gameplay to inspect the current model.";
                s.inspectRequest=request;
            }
        };
        inspect("Inspect player physics",1);
        if(page.sameLine)page.sameLine(0,-1);
        inspect("Inspect target physics",2);
        if(page.small("Preview GT Ultra on player"))s.gtRequest=1;
        if(page.small("Preview GT Ultra on target"))s.gtRequest=2;
        if(page.small("End GT Ultra preview"))s.gtRequest=3;
        if(s.canSerialize&&page.combo){
            constexpr const char* modes[]={"Remove preference","Always","OStim scenes","OStim with player"};
            page.combo("GT Ultra for this save",&s.gtMode,modes,4,4);
            if(page.small("Apply Ultra policy to player"))s.gtRequest=10+s.gtMode;
            if(page.small("Apply Ultra policy to target"))s.gtRequest=20+s.gtMode;
        }
        if(!s.gtResult.empty())line(s.gtResult);
        if(!s.addonReport.empty())line(s.addonReport);
    }
    if(page.radio("Paused",!s.enabled)){s.enabled=false;save(L"Enabled",L"0");log("Physics paused in menu.");}
    auto scheduleMode=[&](const char* label,Schedule mode){
        if(page.radio(label,s.enabled&&s.mode==mode)){
            if(!s.enabled)s.reload=true;
            s.mode=mode;s.enabled=true;
            log(std::string("Physics enabled in menu / ")+label);
            save(L"Asynchronous",std::to_wstring(int(mode)).c_str(),L"Population");
            save(L"Enabled",L"1");
        }
    };
    scheduleMode("Asynchronous",Schedule::asynchronous);
    scheduleMode("Direct",Schedule::direct);
    scheduleMode("Adaptive",Schedule::adaptive);
    if(auto notice=s.playerNotice.load();*notice)line(notice);
    if(!s.lastSample.empty())line(s.lastSample);
    if(s.enabled&&s.active&&page.small("Test player motion for 3 seconds")){
        s.testRequested=true;
        if(page.closeMenu){lock.unlock();page.closeMenu();return;}
    }
    line(std::format("{}   frame {:.2f} ms   main {} us   {} solve {} us   pose age {:.2f} ms",
        !s.enabled?"Paused":s.usingQueue?"Async":"Direct",s.frameUs.load()*.001,s.elapsed.load(),
        s.usingQueue?"worker":"direct",s.usingQueue?s.workerUs.load():s.directUs.load(),s.poseUs.load()*.001));
    line(std::format("Collect {}   capture {}   stage {}   publish {} us",
        s.collectUs.load(),s.captureUs.load(),s.stageUs.load(),s.publishUs.load()));
    line(std::format("Routine inspections {} us   mesh scans {}   deferred {}   writes {}   branch updates {}",
        s.inspectionUs.load(),s.scans.load(),s.deferredScans.load(),s.boneWrites.load(),s.branches.load()));
    line(std::format("Integrated {}   interpolated {}   asleep {}   attachments {} active / {} over budget",
        s.updated.load(),s.interpolated.load(),s.sleeping.load(),s.activeGear.load(),s.deniedGear.load()));
    line(std::format("No ready pose {}   dropped packets {}   budget level {}/3   actor limit {}",
        s.missed.load(),s.dropped.load(),s.pressure.load(),s.cap.load()));
    auto toggle=[&](const char* label,const wchar_t* key,std::atomic_bool& flag){
        bool value=flag.load();
        if(page.small(std::format("{} {}##{}",label,value?"ON":"OFF",label).c_str())){
            flag=!value;
            if(&flag==&s.adaptChest||&flag==&s.autoSmp)s.inspectBodies=true;
            save(key,value?L"0":L"1",L"Population");
        }
    };
    toggle("Dynamic budget",L"DynamicBudget",s.dynamic);
    toggle("SBP detection",L"SBPAuto",s.autoSbp);
    toggle("Shape Physics / GT SMP detection",L"SMPAuto",s.autoSmp);
    line(std::format("Shape / GT body handoffs   {}",s.smpCount.load()));
    toggle("Adapt breast motion to mesh",L"AdaptChest",s.adaptChest);
    if(s.adaptChest){
        int percent=s.playerChest.load();
        line(percent<0?"Chest size unavailable. Using installed response.":std::format("Player chest drive   {}%",percent));
    }
    line(std::format("SBP {}   {} handed off   NPC selection {}",
        sbpText(s.autoSbp?s.sbp.load():SbpStatus::off),s.delegated.load(),
        s.exactList?"reported IDs":s.npcSlots?"nearest estimate":"player only"));
    line(std::format("Mesh-fitted nodes {} (player {})   Full / medium / far {} / {} / {}   Queue deferrals {}",s.fittedNodes.load(),s.playerFits.load(),s.full.load(),s.medium.load(),s.low.load(),s.pendingFrames.load()));
    line(s.profileStatus);line(s.playerStatus);
    if(page.slider){
        auto setting=[&](const char* label,const wchar_t* key,std::atomic_int& value,int min,int max){
            int v=value.load();
            if(page.slider(label,&v,min,max,"%d",0)){
                v=std::clamp(v,min,max);
                value=v;save(key,std::to_wstring(v).c_str(),L"Population");
            }
        };
        setting("Actor limit",L"Actors",s.normal,1,actorLimit);
        setting("Combat limit",L"CombatActors",s.combat,1,actorLimit);
        if(s.dynamic){
            setting("Target FPS",L"TargetFPS",s.fps,30,240);
            setting("Main budget (us)",L"MainBudgetUs",s.budgetUs,100,10000);
        }
        if(s.autoSbp&&!s.exactList){
            setting("SBP nearest NPCs (estimate)",L"SBPNPCs",s.npcSlots,0,5);
            setting("SBP NPC range",L"SBPRange",s.npcRange,0,8192);
        }
        auto& edit=s.picker.edit;
        if(edit)line("Editing player preview. Use Save Preset to keep edits.");
        auto slider=[&](const char* label,const wchar_t* key,std::atomic_int& value,int min,int max,int SliderSettings::*field){
            int v=edit?(*edit).*field:value.load();
            if(page.slider(label,&v,min,max,"%d%%",0)){
                v=std::clamp(v,min,max);
                if(edit){(*edit).*field=v;return;}
                value=v;
                save(key,std::to_wstring(v).c_str(),L"Tuning");
            }
        };
        slider("Breast motion",L"BreastMotion",s.breastScale,0,150,&SliderSettings::motion);
        slider("Breast damping",L"BreastDamping",s.dragScale,50,250,&SliderSettings::damping);
        slider("Contact strength",L"ContactStrength",s.contactScale,0,150,&SliderSettings::contact);
    }
    if(page.small("Reload presets"))s.reload=true;
    if(page.small("Reset player physics (includes FSMP)"))s.resetPlayer=true;
    if(s.enabled&&page.small(s.manage?"Hide recovery and backups":"Recovery and backups"))s.manage=!s.manage;
    if(s.enabled&&s.manage){
        if(page.small("Reset selected or crosshair actor"))s.manual=maintenance::target;
        if(page.small("Reset player and followers"))s.manual=maintenance::followers;
        if(page.small("Reset nearby rigs"))s.manual=maintenance::nearby;
        if(page.small(s.autoEnabled?"Disable automatic resets":"Enable automatic resets")){
            s.autoEnabled=!s.autoEnabled;save(L"Enabled",s.autoEnabled?L"1":L"0",L"AutoReset");s.reload=true;
        }
        if(page.small("Run rig self-test"))s.checkRequested=true;
        if(page.small("Back up personal settings and presets"))s.backupRequest=1;
        if(page.small("List backups"))s.backupRequest=2;
        if(!s.archives.empty()&&page.combo){
            std::vector<const char*> entries;for(auto& name:s.archives)entries.push_back(name.c_str());
            if(page.combo("Backup",&s.archiveIndex,entries.data(),int(entries.size()),6))s.restorePlan.reset();
            if(page.small("Preview restore"))s.backupRequest=3;
            if(s.restorePlan){
                line(s.restorePlan->summary());
                if(page.small("Confirm restore and reload"))s.backupRequest=4;
            }
        }
        line("Resume play to run requests. Configure shortcuts under [Hotkeys] in User.ini.");
        if(!s.maintenanceReport.empty())line(s.maintenanceReport);
    }
    saveStatus(page);
}
void renderPresets(MenuPage& page){
    MenuTiming timing;
    auto& s=state();
    bool close=false;
    {
        std::lock_guard lock(s.guard);
        if(!s.enabled){page.print("Physics is paused. Select a mode in Physics first.",nullptr);return;}
        if(!s.active){page.print("Load a game to preview presets.",nullptr);return;}
        page.print(s.playerStatus.c_str(),nullptr);
        if(auto notice=s.playerNotice.load();*notice)page.print(notice,nullptr);
        if(!s.lastSample.empty())page.print(s.lastSample.c_str(),nullptr);
        if(s.picker.paths.empty()){
            page.print("Resume gameplay to finish loading rig files.",nullptr);return;
        }
        if(s.editor.draw(page,s.picker,s.menuFSMP)){
            if(s.editor.pending)s.editorPending=true;
            return;
        }
        auto values=s.picker.edit.value_or(SliderSettings{s.menuRegions,s.breastScale.load(),s.dragScale.load(),s.contactScale.load()});
        if(s.browser.draw(page,plugins/"KineticRig",values,s.picker.chosen)){
            if(s.browser.waiting)s.filePending=true;
            return;
        }
        auto action=s.picker.draw(page,[&s](const std::string& name){
            auto value=std::filesystem::path(name).wstring();
            return s.saveSetting(L"Bodies",L"PlayerPreset",value.c_str());
        });
        regionalControls(page,s);
        if(action==PresetPicker::Action::reload)s.reload=true;
        if(action==PresetPicker::Action::test)s.testRequested=true;
        close=action==PresetPicker::Action::preview||action==PresetPicker::Action::test;
    }
    if(close&&page.closeMenu)page.closeMenu();
}
void renderSafety(MenuPage& page){
    MenuTiming timing;
    auto& s=state();std::lock_guard lock(s.guard);
    page.print("Zero disables an option. Teleports and invalid poses are always checked.",nullptr);
    if(!page.slider){page.print("Edit [Safeguards] in KineticRig/User.ini and reload presets.",nullptr);return;}
    for(auto& item:SafetySettings::entries){
        int v=s.safety.*item.field;
        if(page.slider(item.label,&v,0,item.maximum,"%d",0)){
            v=std::clamp(v,0,item.maximum);
            std::string key=item.key;
            s.safety.*item.field=v;s.compiled=Guards(s.safety);
            save(std::wstring(key.begin(),key.end()).c_str(),std::to_wstring(v).c_str(),L"Safeguards");
        }
    }
    saveStatus(page);
}
void renderOptions(MenuPage& page){
    MenuTiming timing;
    auto& s=state();std::lock_guard lock(s.guard);
    s.boneEditor.show(page,[&](int who){
        s.boneEditor.notice="Waiting for inspection. Resume with physics enabled.";
        s.inspectRequest=who;
    },[&](const std::string& key,const std::string& value){
        save(std::wstring(key.begin(),key.end()).c_str(),std::wstring(value.begin(),value.end()).c_str(),L"BoneOverrides");
        s.reload=true;
    });
    if(s.menuOptions.clothes.enabled)page.print(s.crowdStatus().c_str(),nullptr);
    if(page.options(s.menuOptions,save))s.optionsChanged=true;
    if(page.check&&page.check("Enable regional FSMP",&s.menuFSMP.enabled)){
        save(L"Enabled",s.menuFSMP.enabled?L"1":L"0",L"RegionalFSMP");s.reload=true;
    }
    if(!s.menuFSMP.enabled)page.print("Regional FSMP off. Kinetic Rig handles local motion. External owners retain priority.",nullptr);
    if(s.menuFSMP.enabled&&page.advanced()){
        page.print("Allow FSMP selections for these regions. Uses only installed physics and personal XML maps.",nullptr);
        constexpr const char* labels[]={"FSMP chest","FSMP butt","FSMP belly","FSMP legs","FSMP genitals","FSMP hands","FSMP pelvic"};
        for(size_t i=0;i<regionNames.size();++i)if(page.check(labels[i],&s.menuFSMP.regions[i])){
            auto key=regionNames[i];
            save(std::wstring(key.begin(),key.end()).c_str(),s.menuFSMP.regions[i]?L"1":L"0",L"RegionalFSMP");s.reload=true;
        }
        static bool labOpen=false;
        if(s.menuFSMP.active()){
            if(page.small(labOpen?"Hide FSMP editor":"FSMP editor"))labOpen=!labOpen;
            if(labOpen){s.labMenu.show(page,s.menuFSMP);if(s.labMenu.pending)s.labPending=true;}
        }else page.print("No FSMP regions enabled.",nullptr);
    }
    saveStatus(page);
}
void menu(bool finalAttempt){
    static bool registered=false, panel=false;
    const bool vrRuntime=REL::Module::IsVR();
    if(registered&&(!vrRuntime||panel))return;
    auto mod=GetModuleHandleW(L"SKSEMenuFramework.dll");
    if(!mod){
        if(finalAttempt)log(vrRuntime?"VR menu unavailable. Install SKSE Menu Framework 3 and ImGui VR Helper together.":"SKSE Menu Framework absent. Using INI settings.");
        return;
    }
    auto find=[&](const char* name){return GetProcAddress(mod,name);};
    const bool native=std::filesystem::exists(plugins/"KineticRig/Native3BA.ini");
    if(!registered){
        auto add=reinterpret_cast<void(*)(const char*,void(__stdcall*)())>(find("AddSectionItem"));
        if(add&&frameworkPage.connect(find)){
            add("Kinetic Rig/Physics",[]{render(frameworkPage);});
            add("Kinetic Rig/Motion sliders",[]{renderMotion(frameworkPage);});
            add("Kinetic Rig/Safeguards",[]{renderSafety(frameworkPage);});
            if(frameworkPage.advanced()){
                add("Kinetic Rig/Preset preview",[]{renderPresets(frameworkPage);});
                add("Kinetic Rig/Rig options",[]{renderOptions(frameworkPage);});
                if(native)add("Kinetic Rig/Native 3BA",[]{renderNative(frameworkPage);});
            }
            registered=true;
            log(std::format("SKSE Menu Framework registered Kinetic Rig (Motion sliders={}, advanced={}, Native 3BA={}).",
                frameworkPage.slider!=nullptr,frameworkPage.advanced(),native&&frameworkPage.advanced()));
        }else if(finalAttempt)log("SKSE Menu Framework missing section or widget exports.");
    }
    if(vrRuntime&&!panel){
        auto subscribe=reinterpret_cast<kr::vr::Subscribe>(find("RegisterEvent"));
        panel=kr::vr::connect(subscribe,{render,renderPresets,renderMotion,renderSafety,renderOptions,native?renderNative:nullptr},log);
        if(finalAttempt&&!panel)log(subscribe?
            "VR Quick Select unavailable. Check ImGui VR Helper and SKSE Menu Framework logs for registration failures.":
            "VR Quick Select requires SKSE Menu Framework 3 with RegisterEvent.");
    }
}
struct ModEvents final:RE::BSTEventSink<SKSE::ModCallbackEvent>{
    RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* e,RE::BSTEventSource<SKSE::ModCallbackEvent>*)override{
        if(e&&state().active){
            std::string_view name=e->eventName.c_str();
            if(compat::sceneTransition(name)){
                auto event=name=="OStim_End"||name=="ostim_thread_end"?maintenance::sceneEnd:
                    name=="OStim_Start"||name=="ostim_thread_start"?maintenance::sceneStart:maintenance::sceneChange;
                auto arg=name.starts_with("ostim_thread_")?e->numArg:0.f;
                int thread=arg>=0&&arg<1000000&&std::trunc(arg)==arg?int(arg):-1;
                auto& s=state();
                std::lock_guard lock(s.guard);
                if(s.sceneSignals.size()<128)s.sceneSignals.push_back({event,thread,Clock::now()});
                s.signal(event);s.sceneChanged=true;
            }
            if(name.starts_with("GRIP_")){
                auto& actions=state().gripActions;
                unsigned old=actions.load();
                while(!actions.compare_exchange_weak(old,grip::update(old,name))){}
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
struct MeshUpdates final:RE::BSTEventSink<SKSE::NiNodeUpdateEvent>{
    RE::BSEventNotifyControl ProcessEvent(const SKSE::NiNodeUpdateEvent* e,RE::BSTEventSource<SKSE::NiNodeUpdateEvent>*) override{
        if(e&&e->reference){
            auto& s=state();auto id=e->reference->GetFormID();
            if(s.active){std::lock_guard lock(s.guard);s.meshUpdates.insert(id);}
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
struct OutfitUpdates final:RE::BSTEventSink<RE::TESEquipEvent>{
    RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* e,RE::BSTEventSource<RE::TESEquipEvent>*) override {
        // Leave inventory and skeleton access for the next game-thread inspection.
        if(e&&e->actor&&state().active){
            auto& s=state();
            auto id=e->actor->GetFormID();
            std::lock_guard lock(s.guard);
            s.outfitUpdates.emplace(id,e->baseObject);
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
struct RecoveryEvents final:RE::BSTEventSink<RE::MenuOpenCloseEvent>,RE::BSTEventSink<RE::TESFurnitureEvent>{
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* e,RE::BSTEventSource<RE::MenuOpenCloseEvent>*)override{
        if(e&&!e->opening&&state().active){
            std::string_view name=e->menuName.c_str();
            if(name=="Loading Menu")state().signal(maintenance::cell);
            if(name=="RaceSex Menu")state().signal(maintenance::raceMenu);
            if(name=="Sleep/Wait Menu")state().signal(maintenance::rest);
            if(name=="InventoryMenu"||name=="ContainerMenu"||name=="BarterMenu"||name=="GiftMenu"||
               name=="MagicMenu"||name=="FavoritesMenu")state().signal(maintenance::inventory);
        }
        return RE::BSEventNotifyControl::kContinue;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESFurnitureEvent* e,RE::BSTEventSource<RE::TESFurnitureEvent>*)override{
        if(e&&e->actor&&state().active&&e->type.any(RE::TESFurnitureEvent::FurnitureEventType::kExit)){
            auto& s=state();std::lock_guard lock(s.guard);s.furnitureEnds.insert(e->actor->GetFormID());
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
void event(SKSE::MessagingInterface::Message* msg){
    if(!startupComplete||!msg)return;
    using M=SKSE::MessagingInterface;auto& s=state();
    if(msg->type==M::kPostLoad){morphs::connect();return;}
    if(msg->type==M::kPostPostLoad||msg->type==M::kInputLoaded){menu(false);return;}
    if(msg->type==M::kDataLoaded){
        if(auto handler=RE::TESDataHandler::GetSingleton())
            scenes::available=handler->LookupModByName("OStim.esp")||GetModuleHandleW(L"OStim.dll");
        journal.stage("SKSE DataLoaded. Initializing menu and event sinks.");
        menu(true);
        static auto modEvents=new ModEvents;
        if(auto source=SKSE::GetModCallbackEventSource())source->AddEventSink(modEvents);
        if(native3::shared.installed)if(auto input=RE::BSInputDeviceManager::GetSingleton()){
            static auto keys=new native3::Input;
            input->AddEventSink(keys);
        }
        static auto outfit=new OutfitUpdates;
        static auto recovery=new RecoveryEvents;
        if(auto ui=RE::UI::GetSingleton())ui->AddEventSink<RE::MenuOpenCloseEvent>(recovery);
        if(auto holder=RE::ScriptEventSourceHolder::GetSingleton())holder->AddEventSink<RE::TESFurnitureEvent>(recovery);
        if(auto holder=RE::ScriptEventSourceHolder::GetSingleton())holder->AddEventSink<RE::TESEquipEvent>(outfit);
        static auto sink=new MeshUpdates;
        if(auto source=SKSE::GetNiNodeUpdateEventSource())source->AddEventSink(sink);
        s.waitingForWorld=!s.active;
        journal.stage("SKSE DataLoaded completed.");
        return;
    }
    if(msg->type==M::kPreLoadGame||msg->type==M::kNewGame||msg->type==M::kPostLoadGame)s.waitingForWorld=false;
    if(msg->type==M::kSaveGame||msg->type==M::kPreLoadGame||msg->type==M::kNewGame)s.flushSettings(true);
    if(msg->type==M::kPreLoadGame||msg->type==M::kNewGame){
        scenes::reset();
        s.smp.reset();s.resetPlayer=false;
        s.recovery={};s.companions.clear();s.previousCell=nullptr;
        s.personal={};
        s.manual=-1;s.checkRequested=false;s.resetEvents=0;s.backupRequest=0;
        s.gtPreview.restore(false);s.gtPreview.cache.clear();s.gtRequest=0;
        s.stopUltra(false);
        s.gripActions=0;s.gripSources=-1;
        s.sceneChanged=false;s.resumeAfter={};
        native3::begin();
        s.handoffUpdates=0;s.bindings=0;s.pendingFrames=0;s.playerFits=0;
        s.dropped=0;s.missed=0;
        s.active=false;s.scheduled.reset();s.testRequested=false;s.clear();std::lock_guard lock(s.guard);
        s.inspectRequest=0;s.addonReport.clear();s.boneEditor={};s.nearbyCount=s.pausedCount=0;
        s.furnitureEnds.clear();s.restorePlan.reset();s.archives.clear();s.maintenanceReport.clear();
        s.sceneSignals.clear();s.sceneChecks.clear();
        s.gtResult.clear();
        s.lastSample.clear();s.picker={};s.browser={};s.filePending=false;s.playerChoice.clear();
        s.editor={};s.editorPending=false;s.nextTargets={};
        s.reported=false;s.sbpIds.clear();s.activeIds.clear();s.controls.clear();s.changed.clear();s.switches.clear();s.meshUpdates.clear();s.outfitUpdates.clear();
    }
    if(msg->type==M::kNewGame||(msg->type==M::kPostLoadGame&&msg->data)){
        if(!native3::session)native3::begin();
        s.scheduled.reset();
        log(std::format("Physics {} | motion {}% damping {}% contacts {}%",s.enabled?"enabled":"paused",s.breastScale.load(),s.dragScale.load(),s.contactScale.load()));
        s.reload=true;s.active=true;
        if(msg->type==M::kPostLoadGame)s.signal(maintenance::load);
    }
}
}
SKSE_PLUGIN_VERSION=[]{
    SKSE::PluginVersionData data;
    data.PluginName("KineticRig");data.AuthorName("Kinetic Rig contributors");data.PluginVersion({0,9,15,0});
    data.UsesAddressLibrary();data.UsesUpdatedStructs();data.CompatibleVersions({{1,7,104,0},{1,6,1170,0},{1,4,15,0},{1,4,15,1}});
    return data;
}();
extern "C" __declspec(dllexport) bool SKSEPlugin_Query(const SKSE::QueryInterface* q,SKSE::PluginInfo* info){
    if(!q||q->IsEditor()||!info)return false;
    *info={SKSE::PluginInfo::kVersion,"KineticRig",0x90F};
    const auto v=q->RuntimeVersion();
    return v==REL::Version{1,7,104,0}||v==REL::Version{1,6,1170,0}||
           v==REL::Version{1,5,97,0}||v==REL::Version{1,4,15,0}||v==REL::Version{1,4,15,1};
}
namespace {
bool disabled(std::string_view reason){
    journal.stage(reason);
    return false;
}
// Reject a missing or truncated 1.6.1170 v2 library before any game relocation.
// The offset records themselves remain CommonLib's responsibility.
bool has1170Library(){
    std::ifstream file(plugins/"versionlib-1-6-1170-0.bin",std::ios::binary|std::ios::ate);
    const auto size=file.tellg();
    std::uint32_t header[6]{},table[2]{};
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(header),sizeof(header))||
       header[0]!=2||header[1]!=1||header[2]!=6||header[3]!=1170||header[4]!=0)return false;
    file.seekg(header[5],std::ios::cur);
    if(!file.read(reinterpret_cast<char*>(table),sizeof(table))||table[0]!=8||!table[1])return false;
    // Every address consumes at least its one-byte encoding tag.
    return size-file.tellg()>=std::streamoff(table[1]);
}
bool loadPlugin(const SKSE::LoadInterface* skse,bool& retained){
    const auto runtime=skse->RuntimeVersion();
    journal.stage(std::format("Skyrim {} | SKSE {} | entering SKSE::Init",
        runtime.string("."),REL::Version::unpack(skse->SKSEVersion()).string(".")));
    // CommonLib's default file sink throws inside noexcept Init if the log
    // cannot be opened. Keep all file logging on the best-effort path.
    SKSE::Init(skse,SKSE::InitInfo{.log=false});
    journal.stage("SKSE::Init returned. Locating SKSE log directory.");
    std::optional<std::filesystem::path> dir;
    try{dir=SKSE::log::log_directory();}catch(...){}
    journal.open(dir);
    journal.stage("Checking files and interfaces for Skyrim "+runtime.string("."));
    if(GetModuleHandleW(L"cbp.dll")||std::filesystem::exists(plugins/"cbp.dll")){
        return disabled("Disabled because cbp.dll is present. Only one physics provider can own the same bones.");
    }
    if(!std::filesystem::is_regular_file("Data/Scripts/KineticRigNative.pex"))
        return disabled("Disabled. Missing Scripts/KineticRigNative.pex. Reinstall the complete package.");
    if(runtime==REL::Version{1,6,1170,0}&&!has1170Library())
        return disabled("Disabled. Missing, unreadable or mismatched SKSE/Plugins/versionlib-1-6-1170-0.bin. Check Address Library for AE.");
    auto papyrus=reinterpret_cast<const SKSE::Impl::SKSEPapyrusInterface*>(SKSE::GetPapyrusInterface());
    auto messages=SKSE::GetMessagingInterface();
    if(!papyrus||!papyrus->Register)return disabled("Disabled. SKSE Papyrus interface unavailable.");
    if(!messages)return disabled("Disabled. SKSE messaging interface unavailable.");
    if(!SKSE::GetTaskInterface())return disabled("Disabled. SKSE task interface unavailable.");
    journal.stage("Reading Kinetic Rig defaults and user settings");
    auto& s=state();
    // Initialize the menu even before a save loads or while physics is paused.
    s.configs.loadSettings(plugins);s.enabled=s.configs.physicsEnabled;s.settings();
    if(dir)
        s.monitor=std::make_unique<SbpMonitor>(*dir/"softbody.log",plugins/"skyrim-runtime-extender"/"softbody.dll");
    auto loaded="Loaded Kinetic Rig 0.9.15 on "+runtime.string(".")+" / CBPC import + standalone regional preset migration";
    journal.stage("Registering SKSE callbacks");
    // At plugin load, use SKSE's deferred callback directly. CommonLib's
    // Register wrapper first resolves the game's VM singleton through REL.
    SKSE::PapyrusInterface::RegFunction2* bind=natives;
    if(!papyrus->Register(reinterpret_cast<void*>(bind)))
        return disabled("Disabled. SKSE rejected Papyrus registration.");
    // SKSE retains the callback above. Keep the DLL mapped on later failure.
    retained=true;
    if(!messages->RegisterListener(event)){
        journal.stage("Disabled. SKSE rejected the message listener.");
        return true;
    }
    if(auto io=SKSE::GetSerializationInterface()){
        io->SetUniqueID(personalType);
        io->SetSaveCallback(storePersonal);
        io->SetLoadCallback(readPersonal);
        io->SetRevertCallback([](SKSE::SerializationInterface*){state().personal={};});
        s.canSerialize=true;
    }
    if(!CreateTimerQueueTimer(&s.timer,nullptr,schedule,nullptr,10,4,WT_EXECUTEDEFAULT)){
        journal.stage("Disabled. Failed to start the scheduling timer.");
        return true;
    }
    if(!s.monitor||!CreateTimerQueueTimer(&s.probeTimer,nullptr,probe,nullptr,500,1500,WT_EXECUTEDEFAULT))
        s.sbp=SbpStatus::unreadable;
    startupComplete=true;
    try{
        if(migrateSettings(plugins))log("Saved 0.9.7 tuning to KineticRig/User.ini. Converted any 0.9.5 or 0.9.6 sliders.");
        s.settingsFile=std::filesystem::absolute(userIni(plugins)).wstring();
        log("Menu settings: Data/SKSE/Plugins/KineticRig/User.ini");
    }catch(const std::exception& e){
        log(std::string("[WARN] Could not persist tuning migration. Using settings in memory. ")+e.what());
    }
    journal.stage(loaded);
    journal.record("Preset INIs: Data/SKSE/Plugins/KineticRig/Presets/ (including subfolders). Automatic rules: Data/SKSE/Plugins/KineticRig/Assignments/ (top level).");
    return true;
}
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface* skse){
    if(!skse||skse->IsEditor())return false;
    journal.begin();
    bool retained=false;
    try{return loadPlugin(skse,retained);}
    catch(const std::exception& ex){
        journal.stage(ex.what());
    }catch(...){}
    journal.stage("Disabled. Exception during plugin startup.");
    return retained;
}
