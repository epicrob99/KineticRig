#pragma once
#include <cstdint>
#include "maintenance.hpp"
#include "shape_mapping.hpp"
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <optional>
#include <filesystem>
#include <array>
#include <map>
#include <set>
#include <algorithm>
#include <cmath>
namespace kr {
inline constexpr std::string_view tuningVersion="0.9.7";
struct alignas(16) Q {float x=0,y=0,z=0,w=0;};
#include "layout.inc"
static_assert(sizeof(Body)==35*16 && sizeof(Shape)==112 && sizeof(History)==224);
struct SpherePair {Q a,b;float scale=1;};
enum class Driver { automatic,kinetic,smp,disabled };
using Drivers=std::array<Driver,7>;
inline constexpr std::array<std::string_view,4> driverNames{"auto","kr","smp","off"};
struct Rule {
    std::string name,profile;
    Body body{};
    bool moving=false,source=false,affected=false,fit=false;
    std::vector<SpherePair> geometry;
    std::set<std::string> ignoreSelf,ignore;
    Driver driver=Driver::automatic;
};
enum class ArmorTier { none,clothes,light,medium,heavy };
inline constexpr std::array<const char*,5> armorNames{"none","clothes","light","medium","heavy"};
inline constexpr std::array<std::string_view,7> regionNames{"breasts","butt","belly","legs","genitals","hands","pelvic"};
struct RegionalFSMP {
    bool enabled=false;
    std::array<bool,7> regions{true,true,true,true,true,true,true};
    bool active()const{return enabled&&std::ranges::any_of(regions,[](bool on){return on;});}
    bool allows(size_t zone)const{return enabled&&regions.at(zone);}
    Driver apply(size_t zone,Driver requested)const{
        return requested==Driver::smp&&!allows(zone)?Driver::kinetic:requested;
    }
};
inline unsigned himboBit(std::string_view name){
    constexpr std::string_view nodes[]={"NPC L Breast","NPC R Breast","NPC Belly","NPC L Butt","NPC R Butt",
        "NPC L FrontThigh","NPC R FrontThigh","NPC L RearThigh","NPC R RearThigh",
        "NPC L RearCalf [LrClf]","NPC R RearCalf [RrClf]"};
    for(unsigned i=0;i<std::size(nodes);++i)if(nodes[i]==name)return 1u<<i;
    return 0;
}
struct ActorInfo {
    bool female,player;float weight;int armor;
    std::string race;
    std::set<std::string> factions;
    std::string body="generic",racePlugin,preset;
    uint32_t armorID=0;
    bool revealing=false,motionOff=false;
    std::string individual;
    unsigned addonMask=0;
    bool teammate=false,unique=false,allowRegions=true;
    std::array<std::string,regionNames.size()> regional{};
    uint32_t raceID=0;
    std::string raceName;
    unsigned himboMask=0;
    std::set<uint32_t> keywords;
    std::map<std::string,float> morphs;
    std::array<float,regionNames.size()> sizes{-1,-1,-1,-1,-1,-1,-1};
    bool inScene=false,playerScene=false;
    std::array<float,5> measured{-1,-1,-1,-1,-1};
    std::array<float,7> physical{-1,-1,-1,-1,-1,-1,-1};
    Drivers engines{};

    // Conditions have already resolved follower, scene and morph selectors.
    // Keep their observations current for maintenance even when the resulting
    // preset and all other binding inputs are unchanged.
    bool refresh(ActorInfo&& next){
        const bool rebind=armor!=next.armor||armorID!=next.armorID||revealing!=next.revealing||
            sizes!=next.sizes||himboMask!=next.himboMask||addonMask!=next.addonMask||
            motionOff!=next.motionOff||allowRegions!=next.allowRegions||regional!=next.regional||
            engines!=next.engines||individual!=next.individual||preset!=next.preset||
            factions!=next.factions||weight!=next.weight||race!=next.race||body!=next.body||
            racePlugin!=next.racePlugin||female!=next.female||player!=next.player;
        *this=std::move(next);
        return rebind;
    }
};
struct Blend {std::string key;float value=0;};
std::string lower(std::string);
bool glob(std::string_view pattern,std::string_view name);
struct MotionMask {
    std::set<std::string> stopped;
    bool set(std::string name,bool running){
        auto key=lower(std::move(name));
        if(key=="npc r rearcalf [lrclf]")key="npc r rearcalf [rrclf]";
        return running?stopped.erase(key)!=0:stopped.insert(std::move(key)).second;
    }
    bool allows(const std::string& key) const {
        return stopped.empty()||(!stopped.contains("")&&!stopped.contains(key));
    }
    // Validate the entire list before changing any node. The empty name has
    // actor-wide meaning only via the dedicated actor switch.
    static bool valid(const std::vector<std::string>& names){
        return !names.empty()&&names.size()<=128&&std::ranges::all_of(names,[](auto& n){
            return n.find_first_not_of(" \t\r\n")!=n.npos;
        });
    }
    bool batch(const std::vector<std::string>& names,bool running){
        bool changed=false;
        for(auto& name:names)changed|=set(name,running);
        return changed;
    }
    template<class Bones,class Start,class Stop>
    void sync(Bones& bones,Start start,Stop stop) const {
        for(auto& b:bones){
            if(!b.rule.moving)continue;
            if(allows(b.key)){
                if(b.slot<0)start(b);
            }else if(b.slot>=0)stop(b);
        }
    }
};
struct Options : MotionMask {
    struct VolumeOverride {std::string bone; SpherePair pair;};
    std::map<std::tuple<std::string,int,bool>,VolumeOverride> extras;
    Blend motion,collision;
    bool mix(std::string key,float weight,std::string contact,float strength){
        if(!(weight>=0&&weight<=1&&strength>=0&&strength<=1))return false;
        motion={key,weight};collision={contact,strength};return true;
    }
    bool volume(std::string bone,int slot,const std::vector<float>& v,float scale,bool receiver,bool remove=false){
        if(slot<0||bone.find_first_not_of(" \t\r\n")==bone.npos)return false;
        auto key=std::tuple{lower(bone),slot,receiver};
        if(remove)return extras.erase(key)!=0;
        if((v.size()!=4&&v.size()!=8)||!(scale>=0&&scale<=1))return false;
        for(size_t i=0;i<v.size();++i)
            if(i%4==3?!(v[i]>0&&v[i]<500):!(std::abs(v[i])<1000))return false;
        Q a{v[0],v[1],v[2],v[3]};
        extras[key]={bone,{a,v.size()==4?a:Q{v[4],v[5],v[6],v[7]},scale}};return true;
    }
};
inline constexpr int actorLimit=256;
struct ShapeScale {
    int small=0,medium=50,large=100,fallback=-1,fit=100,radius=100;
    bool operator==(const ShapeScale&)const=default;
    float map(float raw)const{
        if(!(raw>=0)||!std::isfinite(raw))return fallback<0?-1.f:fallback*.01f;
        float x=std::clamp(raw*100,0.f,100.f);
        if(!(small<medium&&medium<large))return x*.01f;
        return std::clamp(x<=medium?.5f*(x-small)/(medium-small):.5f+.5f*(x-medium)/(large-medium),0.f,1.f);
    }
    struct Setting {const char* key;const char* label;int ShapeScale::*field;int low,high;};
    static constexpr Setting entries[]={
        {"Small","Small threshold (%)",&ShapeScale::small,0,98},
        {"Medium","Medium threshold (%)",&ShapeScale::medium,1,99},
        {"Large","Large threshold (%)",&ShapeScale::large,2,100},
        {"Fallback","Fallback size (-1 uses actor weight)",&ShapeScale::fallback,-1,100},
        {"Fit","Position and radius fit (%)",&ShapeScale::fit,0,100},
        {"Radius","Final sphere radius (%)",&ShapeScale::radius,50,150}
    };
};
// Value snapshot shared by the settings UI and the game thread. Never copy
// the loaded profiles or pass Skyrim objects through the menu callback.
inline unsigned chestBit(std::string_view name){
    if(name.size()!=10||(!name.starts_with("L Breast0")&&!name.starts_with("R Breast0"))||
        name.back()<'1'||name.back()>'3')return 0;
    return 1u<<((name[0]=='R'?3:0)+name.back()-'1');
}
// Compare only externally changed components. A normal animation reset to rest is harmless.
inline bool interactionMoved(float distance2,float rotationDelta2){
    return distance2>.09f||rotationDelta2>.0055f; // 0.3 game units or approx. 3 degrees
}
struct BoneEdit {
    int motion=100,stiffness=100,damping=100,contact=100,radius=100;
    bool operator==(const BoneEdit&)const=default;
    static std::optional<BoneEdit> parse(std::string_view text);
    std::string encode()const;
    void apply(Rule& rule)const;
    static std::string key(const std::string& body,const std::string& name){
        return lower(body+"|"+name);
    }
};
struct CrowdOptions {
    bool enabled=false;
    int threshold=12,radius=2048;
    bool inside(float squared)const{return enabled&&squared>=0&&squared<=float(radius*radius);}
    bool pause(int count,float squared,bool player,int armor)const{
        return !player&&armor==int(ArmorTier::clothes)&&inside(squared)&&count>=threshold;
    }
};
inline constexpr int attachmentLimit=BONES-26*actorLimit;
struct AttachmentRequest {
    uint32_t id;
    bool player,follower,behind;
    float squared;
    int count;
    bool* grant;
};
inline int prioritize(std::vector<AttachmentRequest>& requests,int budget){
    int wanted=0;
    for(auto& r:requests)wanted+=r.count;
    if(wanted<=budget){
        for(auto& r:requests)*r.grant=true;
        return 0;
    }
    std::ranges::sort(requests,[](auto& a,auto& b){
        if(a.player!=b.player)return a.player;
        if(a.follower!=b.follower)return a.follower;
        if(a.behind!=b.behind)return !a.behind;
        return a.squared!=b.squared?a.squared<b.squared:a.id<b.id;
    });
    int denied=0;
    for(auto& r:requests){
        *r.grant=r.count<=budget;
        if(*r.grant)budget-=r.count;else denied+=r.count;
    }
    return denied;
}
struct Performance {
    bool batch=true,sleep=true,farContacts=false;
    int mediumHz=30,farHz=15,behindHz=10;
    int clothMediumHz=30,clothFarHz=15,clothBehindHz=10;
    int attachmentBudget=attachmentLimit,inspectionUs=200,meshMultiplier=3;
    bool operator==(const Performance&)const=default;
    int rate(int tier,bool behind,bool attachment)const{
        if(!tier)return 0;
        if(tier==1)return attachment?clothMediumHz:mediumHz;
        if(behind)return attachment?clothBehindHz:behindHz;
        return attachment?clothFarHz:farHz;
    }
};
struct RigOptions {
    Performance performance;
    CrowdOptions clothes;
    bool interactionGuard=true;
    std::array<ShapeScale,5> calibration{};
    bool alwaysMeasure=false;
    std::string playerBody="auto",defaultBody="auto";
    std::vector<int> slots{32};
    int bounceDistance=2048,collisionDistance=900,angle=360,skip=0;
    int nearRange=480,farRange=1200,meshInterval=1500,contacts=4;
    float fitStrength=.72f,slack=.32f,compliance=.00012f;
    bool mesh=true,lineOfSight=false,camera=false,trace=false;
    struct Refresh {bool player,npcs,mesh;};
    Refresh apply(const RigOptions& next){
        bool equipment=slots!=next.slots;
        Refresh result{equipment||playerBody!=next.playerBody,equipment||defaultBody!=next.defaultBody,
            mesh!=next.mesh||fitStrength!=next.fitStrength||meshInterval!=next.meshInterval||
            performance.meshMultiplier!=next.performance.meshMultiplier||calibration!=next.calibration||alwaysMeasure!=next.alwaysMeasure};
        *this=next;
        return result;
    }
};
struct Library : RigOptions {
    std::map<std::string,BoneEdit> boneEdits;
    maintenance::Config upkeep;
    RegionalFSMP regionalFSMP;
    struct Native {
        struct Section {
            std::string pattern;
            bool tune=false;
            std::vector<std::string> nodes;
            std::vector<std::pair<std::string,std::string>> values;
        };
        std::string name;
        int priority=0;
        std::map<std::string,std::string> when;
        std::vector<Section> sections;
        std::optional<SliderSettings> sliders;
        bool selectable=false;
        int shapeSteps=0;
        ShapeMapping mapping;
        std::optional<Driver> driver;
        float blend(float weight,float size)const{
            if(!shapeSteps||!(size>=0))return weight;
            return std::round(std::clamp(size,0.f,1.f)*shapeSteps)/shapeSteps;
        }
        bool matches(const ActorInfo&) const;
    };
    std::vector<Native> profiles;
    std::string playerPreset,rulesFile,attachmentFile,regionalFile;
    bool physicsEnabled=true,gripEnabled=true,matchPalm=true;
    int breastMotion=100,breastDamping=100,contactStrength=100;
    std::vector<std::string> warnings;
    // Nonfatal overrides must not invalidate a selected rules file.
    std::vector<std::string> conflicts;
    void loadRigs(const std::filesystem::path&,bool selectable=false,const std::string& only={});
    void readRig(std::istream&,Native,const std::filesystem::path&);
    RegionalDefaults regions;
    std::set<std::string> factions;
    int combatCount=actorLimit,normalCount=actorLimit;
    SafetySettings safety;
    bool async=true,adaptive=false;
    bool dynamicBudget=true,sbpAuto=true,adaptChest=false,smpAuto=true;
    int targetFPS=60,mainBudgetUs=1500,sbpNPCs=0,sbpRange=480;
    void loadSettings(const std::filesystem::path& plugins);
    void readSettings(std::istream& ini);
    void load(const std::filesystem::path& plugins);
    using Layers=std::array<const Native*,regionNames.size()>;
    std::vector<Rule> bind(const ActorInfo&,const Options&,Layers layers={},Drivers* resolved=nullptr) const;
};
std::string detectBody(std::string race,std::string plugin,bool triple);
void exclude(Body& body,unsigned label,bool self);

}
