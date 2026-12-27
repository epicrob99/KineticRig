#include "addon.hpp"
#include "regional.hpp"
#include "ini_writes.hpp"
#include <fstream>
#include <charconv>
#include <sstream>
#include <cctype>
namespace kr {
namespace fs=std::filesystem;
std::string lower(std::string s){
    for(char& c:s)c=char(std::tolower((unsigned char)c));
    return s;
}
static std::string trim(std::string s){
    auto i=s.find_first_not_of(" \t\r\n");
    return i==s.npos?"":s.substr(i,s.find_last_not_of(" \t\r\n")-i+1);
}
static std::pair<std::string,std::string> split(const std::string& s,char sep){
    auto i=s.find(sep);
    return {trim(s.substr(0,i)),i==s.npos?"":trim(s.substr(i+1))};
}
static float number(std::string s,float d=0){
    char* end{};auto f=std::strtof(s.c_str(),&end);
    return end==s.c_str()||!std::isfinite(f)?d:std::clamp(f,-10000.f,10000.f);
}
std::string detectBody(std::string race,std::string plugin,bool triple){
    auto id=lower(race),file=lower(plugin);
    if(id.starts_with("00ube_")||id.starts_with("ube_")||file.starts_with("ube_"))return "ube";
    return triple?"3ba":"generic";
}
void exclude(Body& body,unsigned label,bool self){
    if(label>=192)throw std::runtime_error("More than 192 distinct collision filters");
    auto& q=(self?body.ignoreSelf:body.ignoreAny)[label/96];
    auto lane=label/24%4;
    auto& f=lane==0?q.x:lane==1?q.y:lane==2?q.z:q.w;
    f=float(unsigned(f)|(1u<<(label%24)));
}
static std::vector<std::string> list(std::string text){
    std::vector<std::string> result;
    while(!text.empty()){
        auto [item,tail]=split(text,',');
        if(!item.empty())result.push_back(item);
        text=std::move(tail);
    }
    return result;
}
namespace {
bool oldTuning(std::string_view version){
    return version.empty()||version=="0.9.5"||version=="0.9.6";
}
// Level 1-3 hip profiles increased inertia by 10%, the others by 35%.
bool softHips(const fs::path& root){
    std::ifstream rig(root/"Rigs"/"18-Motion-Butt-Jiggle.ini");
    for(std::string line;std::getline(rig,line);){
        auto [key,value]=split(line,'=');
        if(lower(key)=="inertia")return number(value)==1.1f;
    }
    return false;
}
int translated(size_t region,int value,bool soft){
    // Leg and combined helper RMS at 2 Hz. Keep a nonzero input enabled
    // even when it rounds below one step of the integer slider.
    constexpr float ratios[]{1.f,1.f/1.35f,1.f,.0906f,.0878f,.58f};
    float ratio=region==1&&soft?1.f/1.1f:ratios[region];
    return value==0?0:std::max(1,int(std::lround(value*ratio)));
}

// Keep the effective key from each source, including non-slider settings.
// Version is local to that source. Defaults must never date personal values.
struct PersonalSettings {
    struct Field {std::string section,key,value;};
    std::map<std::pair<std::string,std::string>,Field> fields;
    bool writable=true,current=false;
    void overlay(const fs::path& path,bool soft,bool personal){
        std::error_code ec;
        if(!fs::exists(path,ec)){if(ec)writable=false;return;}
        if(!fs::is_regular_file(path,ec)||fs::file_size(path,ec)>1024*1024||ec){
            writable=false;return;
        }
        std::ifstream ini(path);
        if(!ini){writable=false;return;}
        std::string section,version;
        std::vector<Field> entries;
        for(std::string line;std::getline(ini,line);){
            if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
            line=trim(line.substr(0,line.find_first_of(";#")));
            if(line.empty())continue;
            if(line.front()=='['&&line.back()==']'){section=line;continue;}
            if(section.empty()||!line.contains('=')||line.contains('\0')){writable=false;continue;}
            auto [key,value]=split(line,'=');
            if(lower(section)=="[tuning]"&&lower(key)=="tuningversion"){
                if(!version.empty()&&version!=value)writable=false;
                version=value;
            }
            else entries.push_back({section,key,value});
        }
        if(ini.bad())writable=false;
        if(personal)current=version==tuningVersion;
        if(!oldTuning(version)&&version!=tuningVersion)writable=false;
        for(auto& field:entries){
            auto id=std::pair(lower(field.section),lower(field.key));
            if(oldTuning(version)&&id.first=="[regions]"){
                for(size_t i:{1,3,4,5}){
                    if(id.second!=lower(RegionalDefaults::names[i])+"jiggle")continue;
                    int n=std::clamp(int(number(field.value,100)),0,200);
                    field.value=std::to_string(translated(i,n,soft));
                }
            }
            fields[id]=std::move(field);
        }
    }
    explicit PersonalSettings(const fs::path& plugins){
        bool soft=softHips(plugins/"KineticRig");
        overlay(plugins/"KineticRig.ini",soft,false);
        overlay(userIni(plugins),soft,true);
        fields[{"[tuning]","tuningversion"}]={"[Tuning]","TuningVersion",std::string(tuningVersion)};
    }
    std::string text()const{
        std::ostringstream out;
        std::string section;
        for(auto& [id,field]:fields){
            if(section!=id.first){section=id.first;out<<field.section<<"\r\n";}
            out<<field.key<<"="<<field.value<<"\r\n";
        }
        return out.str();
    }
};
}
bool migrateSettings(const fs::path& plugins){
    PersonalSettings data(plugins);
    if(!data.writable)throw std::runtime_error("Unreadable settings or unsupported TuningVersion. Original retained.");
    if(data.current)return false;
    auto target=userIni(plugins),temp=target;
    fs::create_directories(target.parent_path());
    temp+=".migrating-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::ofstream out(temp,std::ios::binary|std::ios::noreplace);
    if(!out)throw std::runtime_error("Cannot create temporary settings file");
    try{
        out<<data.text();out.close();
        if(!out)throw std::runtime_error("Incomplete settings write");
        if(fs::exists(target)){
            auto backup=target;backup+=".pre-0.9.7";
            if(fs::exists(backup))backup+="."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
            fs::copy_file(target,backup);
        }
        fs::rename(temp,target);
    }catch(...){
        std::error_code ec;fs::remove(temp,ec);throw;
    }
    return true;
}
void Library::loadSettings(const fs::path& plugins){
    std::ifstream defaults(plugins/"KineticRig"/"Defaults.ini");
    readSettings(defaults);
    auto data=PersonalSettings(plugins).text();
    std::istringstream personal(data);
    bool badRecovery=false;
    std::string area;
    for(std::string line;std::getline(personal,line);){
        if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
        line=trim(line.substr(0,line.find_first_of(";#")));
        if(line.starts_with("["))area=lower(line);
        if(area=="[import]"&&line.contains('=')){
            auto [key,value]=split(line,'=');
            if(lower(key)=="recoveryrules")upkeep.recoveryFile=value;
        }
    }
    if(auto& f=upkeep.recoveryFile;!f.empty()){
        auto dir=plugins/"KineticRig"/"Assignments"/"Imported";
        auto path=dir/f;
        bool valid=false;
        try{
            if(f.size()==13&&f.starts_with("Reset-")&&f.ends_with(".ini")&&f.substr(6,3).find_first_not_of("0123456789")==f.npos&&
                !fs::is_symlink(dir.parent_path())&&!fs::is_symlink(dir)&&!fs::is_symlink(path)&&
                fs::is_regular_file(path)&&fs::file_size(path)<=16384){
                std::ifstream file(path);
                std::string text(std::istreambuf_iterator<char>(file),{});
                valid=!file.bad()&&upkeep.readRecovery(text);
            }
        }catch(const fs::filesystem_error&){}
        if(!valid){
            badRecovery=true;
            warnings.push_back("Missing or invalid imported recovery file. Automatic resets suspended: "+f);
        }
    }
    personal.clear();personal.seekg(0);
    readSettings(personal);
    if(badRecovery)upkeep.automatic=false;
    upkeep.compile(warnings);
    for(size_t i=0;i<calibration.size();++i){
        auto& c=calibration[i];
        if(!(c.small<c.medium&&c.medium<c.large)){
            warnings.push_back("Invalid shape thresholds on "+std::string(regionNames[i])+". Using 0/50/100.");
            c.small=0;c.medium=50;c.large=100;
        }
    }
    farRange=std::max(nearRange,farRange);
}
std::optional<BoneEdit> BoneEdit::parse(std::string_view text){
    BoneEdit edit;
    for(auto field:{&edit.motion,&edit.stiffness,&edit.damping,&edit.contact,&edit.radius}){
        auto [end,err]=std::from_chars(text.data(),text.data()+text.size(),*field);
        if(err!=std::errc{}||*field<0||*field>200)return {};
        text.remove_prefix(end-text.data());
        if(field!=&edit.radius){
            if(text.empty()||text.front()!=',')return {};
            text.remove_prefix(1);
        }
    }
    if(!text.empty()||edit.stiffness<25||edit.damping<25||edit.radius<25)return {};
    return edit;
}
std::string BoneEdit::encode()const{
    return std::format("{},{},{},{},{}",motion,stiffness,damping,contact,radius);
}
void BoneEdit::apply(Rule& rule)const{
    auto& b=rule.body;
    if(motion!=100)b.response.w=std::min(2.f,b.response.w*(motion*.01f));
    if(contact!=100)b.tune.x=std::min(4.f,b.tune.x*(contact*.01f));
    for(auto axis:{"x","y","z"}){
        if(stiffness!=100)for(auto name:{"mul.spring","mul.angular"})
            regional::adjust(rule,std::string(name)+axis,stiffness*.01f,0);
        if(damping!=100)for(auto name:{"mul.drag","mul.angulardrag"})
            regional::adjust(rule,std::string(name)+axis,damping*.01f,0);
    }
    if(radius!=100)regional::adjust(rule,"mul.radius",radius*.01f,0);
}
void Library::readSettings(std::istream& ini){
    std::string section;
    for(std::string raw;std::getline(ini,raw);){
        if(raw.starts_with("\xef\xbb\xbf"))raw.erase(0,3);
        auto line=lower(trim(raw.substr(0,raw.find_first_of(";#"))));
        if(line.empty())continue;
        if(line[0]=='['){section=line;continue;}
        if(!line.contains('='))continue;
        auto [key,value]=split(line,'=');
        auto original=[&]{return trim(split(raw.substr(0,raw.find_first_of(";#")),'=').second);};
        if(section=="[physics]"&&key=="enabled")physicsEnabled=number(value,physicsEnabled)!=0;
        if(section=="[boneoverrides]"){
            if(auto edit=BoneEdit::parse(value);edit&&key.contains('|')){
                if(*edit==BoneEdit{})boneEdits.erase(key);else boneEdits[key]=*edit;
            }else warnings.push_back("Invalid bone override "+key);
            continue;
        }
        upkeep.read(section,key,value);
        if(section=="[regionalfsmp]"){
            bool on=value=="1"||value=="true"||value=="on";
            if(!on&&value!="0"&&value!="false"&&value!="off")
                warnings.push_back("Invalid RegionalFSMP setting disabled: "+key);
            if(key=="enabled")regionalFSMP.enabled=on;
            else if(auto zone=std::ranges::find(regionNames,key);zone!=regionNames.end())
                regionalFSMP.regions[zone-regionNames.begin()]=on;
            else warnings.push_back("Unknown RegionalFSMP region: "+key);
        }
        if(section=="[shape]"){
            if(key=="alwaysmeasure")alwaysMeasure=number(value,0)!=0;
            for(size_t i=0;i<calibration.size();++i)for(auto& e:ShapeScale::entries)
                if(key==std::string(regionNames[i])+lower(e.key)){
                    auto& field=calibration[i].*e.field;
                    field=int(std::clamp(number(value,float(field)),float(e.low),float(e.high)));
                }
        }
        if(section=="[tuning]"){
            if(key=="breastmotion")breastMotion=std::clamp(int(number(value,breastMotion)),0,150);
            if(key=="breastdamping")breastDamping=std::clamp(int(number(value,breastDamping)),50,250);
            if(key=="contactstrength")contactStrength=std::clamp(int(number(value,contactStrength)),0,150);
        }
        if(section=="[grip]"){
            if(key=="enabled")gripEnabled=number(value,gripEnabled)!=0;
            if(key=="matchpalm")matchPalm=number(value,matchPalm)!=0;
        }
        if(section=="[import]"&&key=="regionalrules")regionalFile=original();
        if(section=="[import]"&&key=="attachments")attachmentFile=original();
        if(section=="[rules]"&&key=="file"){
            rulesFile=original();
            std::replace(rulesFile.begin(),rulesFile.end(),'\\','/');
        }
        if(section=="[regions]"){
            for(size_t i=0;i<RegionalDefaults::names.size();++i){
                auto stem=lower(RegionalDefaults::names[i]);
                if(key==stem+"jiggle")regions.jiggle[i]=std::clamp(int(number(value,regions.jiggle[i])),0,200);
                if(key==stem+"gravity")regions.gravity[i]=std::clamp(int(number(value,regions.gravity[i])),-1,200);
            }
        }
        if(section=="[bodies]"&&(!value.empty()||key=="playerpreset")){
            if(key=="playerpreset"){
                std::replace(value.begin(),value.end(),'\\','/');
                playerPreset=value;
            }
            if(key=="player")playerBody=value;
            if(key=="npc")defaultBody=value;
            if(key=="logprofiles")trace=number(value)>0;
        }
        if(section=="[safeguards]"){
            for(auto& item:SafetySettings::entries)if(key==lower(item.key)){
                auto& field=safety.*item.field;
                field=std::clamp(int(number(value,float(field))),0,item.maximum);
            }
        }
        if(section!="[population]")continue;
        if(key=="armorslots"){
            std::set<int> found;
            for(auto& n:list(value)){
                int slot=int(number(n,-1));
                if(slot>=30&&slot<=61)found.insert(slot);
            }
            if(!found.empty())slots.assign(found.begin(),found.end());
            continue;
        }
        int v=int(number(value,-1));if(v<0)continue;
        if(key=="asynchronous"){async=v!=0;adaptive=v==2;}
        else if(key=="batchbranches")performance.batch=v!=0;
        else if(key=="sleepidle")performance.sleep=v!=0;
        else if(key=="farcontacts")performance.farContacts=v!=0;
        else if(key=="mediumhz")performance.mediumHz=std::clamp(v,0,120);
        else if(key=="farhz")performance.farHz=std::clamp(v,0,120);
        else if(key=="behindhz")performance.behindHz=std::clamp(v,0,120);
        else if(key=="clothmediumhz")performance.clothMediumHz=std::clamp(v,0,120);
        else if(key=="clothfarhz")performance.clothFarHz=std::clamp(v,0,120);
        else if(key=="clothbehindhz")performance.clothBehindHz=std::clamp(v,0,120);
        else if(key=="attachmentbudget")performance.attachmentBudget=std::clamp(v,0,attachmentLimit);
        else if(key=="inspectionus")performance.inspectionUs=std::clamp(v,0,10000);
        else if(key=="meshmultiplier")performance.meshMultiplier=std::clamp(v,1,10);
        else if(key=="crowdclothes")clothes.enabled=v!=0;
        else if(key=="crowdnpcs")clothes.threshold=std::clamp(v,1,256);
        else if(key=="crowdrange")clothes.radius=std::clamp(v,1,8192);
        else if(key=="interactionguard")interactionGuard=v!=0;
        else if(key=="dynamicbudget")dynamicBudget=v!=0;
        else if(key=="targetfps")targetFPS=std::clamp(v,30,240);
        else if(key=="mainbudgetus")mainBudgetUs=std::clamp(v,100,10000);
        else if(key=="sbpauto")sbpAuto=v!=0;
        else if(key=="adaptchest")adaptChest=v!=0;
        else if(key=="smpauto")smpAuto=v!=0;
        else if(key=="sbpnpcs")sbpNPCs=std::clamp(v,0,5);
        else if(key=="sbprange")sbpRange=std::min(v,8192);
        else if(key=="contactsperbone")contacts=std::clamp(v,1,4);
        else if(key=="meshfit")mesh=v!=0;
        else if(key=="fitpercent")fitStrength=std::min(v,100)*.01f;
        else if(key=="meshintervalms")meshInterval=std::clamp(v,300,10000);
        else if(key=="fullrange")nearRange=std::min(v,8192);
        else if(key=="mediumrange")farRange=std::min(v,8192);
        else if(key=="chainslack")slack=std::clamp(number(value),0.f,4.f);
        else if(key=="chaincompliance")compliance=std::clamp(number(value),0.f,.1f);
        else if(key=="actors")normalCount=std::clamp(v,1,actorLimit);
        else if(key=="combatactors")combatCount=std::clamp(v,1,actorLimit);
        else if(key=="motionrange")bounceDistance=std::min(v,8192);
        else if(key=="contactrange")collisionDistance=std::min(v,8192);
        else if(key=="viewdegrees")angle=std::min(v,360);
        else if(key=="usecamera")camera=v!=0;
        else if(key=="requirevisibility")lineOfSight=v!=0;
        else if(key=="skipupdates")skip=std::min(v,8);
    }
}
void Library::load(const fs::path& plugins){
    *this=Library{};
    loadSettings(plugins);
    loadRigs(plugins/"KineticRig"/"Rigs");
    if(!profiles.empty())loadRigs(plugins/"KineticRig"/"Presets",true);
    if(playerPreset.starts_with("3ba/")){
        auto exists=[&](const std::string& path){
            return std::ranges::any_of(profiles,[&](auto& f){return f.selectable&&lower(f.name)==path;});
        };
        auto shared="motion/"+playerPreset.substr(4);
        if(!exists(playerPreset)&&exists(shared))playerPreset=shared;
    }
    if(profiles.empty())warnings.push_back("No active Kinetic Rig files. Check KineticRig/Rigs.");
}
static Q mix(Q a,Q b,float t){
    return {std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t),std::lerp(a.z,b.z,t),std::lerp(a.w,b.w,t)};
}
static SpherePair interpolate(SpherePair a,SpherePair b,float t){
    return {mix(a.a,b.a,t),mix(a.b,b.b,t),std::lerp(a.scale,b.scale,t)};
}
static bool point(std::string s,Q& q){
    std::replace(s.begin(),s.end(),',',' ');std::istringstream fields(s);
    if(!(fields>>q.x>>q.y>>q.z>>q.w)||!(fields>>std::ws).eof())return false;
    return std::abs(q.x)<1000&&std::abs(q.y)<1000&&std::abs(q.z)<1000&&q.w>=0&&q.w<500;
}
static bool shape(std::string text,SpherePair& p){
    auto [x,y]=split(text,'&');
    if(!point(x,p.a))return false;
    if(y.empty()){p.b=p.a;return true;}
    return point(y,p.b);
}

// Glob matching is limited to selectors and existing group names.
bool glob(std::string_view pattern,std::string_view name){
    size_t p=0,n=0,star=pattern.npos,start=0;
    while(n<name.size()){
        if(p<pattern.size()&&(pattern[p]=='?'||pattern[p]==name[n])){++p;++n;}
        else if(p<pattern.size()&&pattern[p]=='*'){star=p++;start=n;}
        else if(star!=pattern.npos){p=star+1;n=++start;}
        else return false;
    }
    while(p<pattern.size()&&pattern[p]=='*')++p;
    return p==pattern.size();
}
bool Library::Native::matches(const ActorInfo& a) const {
    for(auto& [key,value]:when){
        if(key=="scene"){
            if(value=="none"?a.inScene:(!a.inScene||(value=="player"&&!a.playerScene)))return false;
            continue;
        }
        if(key=="morph"||key=="morphmin"||key=="morphmax"){
            auto it=a.morphs.find(when.at("morph"));
            if(it==a.morphs.end()||!std::isfinite(it->second)||
                (key=="morphmin"&&it->second<number(value,10001))||
                (key=="morphmax"&&it->second>number(value,-10001)))return false;
            continue;
        }
        if(key=="addon"){if(value!="sos"||!a.addonMask)return false;continue;}
        if(key=="preset"){if((a.motionOff?"off":a.preset)!=value)return false;continue;}
        if(key=="faction"){if(!a.factions.contains(value))return false;continue;}
        if(key=="follower"){if(a.teammate!=(value=="true"))return false;continue;}
        if(key=="unique"){if(a.unique!=(value=="true"))return false;continue;}
        if(key=="racename"){if(lower(a.raceName)!=value&&lower(a.race)!=value)return false;continue;}
        if(key=="minweight"){if(a.weight*100<number(value,101))return false;continue;}
        if(key=="maxweight"){if(a.weight*100>number(value,-1))return false;continue;}
        std::string field;
        if(key=="body")field=a.body;
        else if(key=="race")field=a.race;
        else if(key=="raceplugin")field=a.racePlugin;
        else if(key=="sex")field=a.female?"female":"male";
        else if(key=="actor")field=a.player?"player":"npc";
        else if(key=="armor")field=armorNames.at(a.armor);
        else if(key=="coverage")field=a.revealing?"revealing":"covered";
        else return false;
        if(!glob(value,lower(field)))return false;
    }
    return true;
}
void Library::readRig(std::istream& input,Native f,const fs::path& folder){
    const bool selectable=f.selectable;
    std::string raw,section;int line=0;
    bool valid=true,enabled=true,version=false;
    std::set<std::string> sliderKeys;
    std::string sliderVersion;
    auto warn=[&](std::string what){valid=false;warnings.push_back(f.name+" line "+std::to_string(line)+" "+what);};
    if(!input){warn("cannot open profile");return;}
    while(std::getline(input,raw)){
        ++line;
        if(raw.starts_with("\xef\xbb\xbf"))raw.erase(0,3);
        raw=trim(raw.substr(0,raw.find_first_of("#;")));if(raw.empty())continue;
        if(raw.front()=='['&&raw.back()==']'){
            section=lower(trim(raw.substr(1,raw.size()-2)));
            auto [kind,name]=split(section,' ');
            if(section=="profile")continue;
            if(section=="sliders"&&selectable){
                if(f.sliders)warn("duplicate Sliders section");
                f.sliders.emplace();
                continue;
            }
            if((kind=="group"||kind=="tune")&&!name.empty())
                f.sections.push_back({name,kind=="tune"});
            else {valid=false;warn("unknown section "+section);}
            continue;
        }
        auto [key,value]=split(raw,'=');key=lower(key);
        if(value.empty()||section.empty()){valid=false;warn("expected section and key=value");continue;}
        if(section=="sliders"&&f.sliders){
            if(key=="tuningversion"){
                if(!sliderVersion.empty()||(!oldTuning(value)&&value!=tuningVersion))warn("unsupported or duplicate TuningVersion");
                sliderVersion=value;
                continue;
            }
            bool found=false;
            f.sliders->fields([&](const std::string& name,int& setting,int lo,int hi){
                if(lower(name)!=key)return;
                found=true;
                int n=0;
                auto end=value.data()+value.size();
                auto [last,ec]=std::from_chars(value.data(),end,n);
                if(ec!=std::errc{}||last!=end||n<lo||n>hi||!sliderKeys.insert(key).second)
                    warn("invalid or duplicate "+name);
                else setting=n;
            });
            if(!found)warn("unknown slider "+key);
        }else if(section=="profile"){
            if(key=="format"){version=value=="1";if(!version)warn("requires [Profile] Format=1");}
            else if(selectable&&key=="preset")continue; // The file path is authoritative.
            else if(selectable&&key=="engine"){
                auto found=std::ranges::find(driverNames,lower(value));
                if(found==driverNames.end())warn("Engine must be Auto, KR, SMP or Off");
                else f.driver=Driver(found-driverNames.begin());
            }
            else if(selectable&&key=="shapemeasure"){
                if(f.mapping.source>=0||!f.mapping.parse(value))warn("invalid or duplicate ShapeMeasure");
            }
            else if(selectable&&key=="shapemodel"){
                auto [fraction,path]=split(value,'|');
                if(!f.mapping.add(path,maintenance::decimal(fraction,0,1)))warn("invalid or duplicate ShapeModel");
            }
            else if(selectable&&key=="shapesteps"){
                float v=number(value,0);
                if(v<1||v>50||std::trunc(v)!=v)warn("ShapeSteps must be 1 to 50");
                else f.shapeSteps=int(v);
            }
            else if(key=="priority"||key=="enabled"||key=="minweight"||key=="maxweight"){
                char* end{};float n=std::strtof(value.c_str(),&end);
                if(*end||!std::isfinite(n)||std::abs(n)>10000||
                   (key=="priority"&&std::trunc(n)!=n)||(key=="enabled"&&n!=0&&n!=1)||
                   (key.ends_with("weight")&&(n<0||n>100)))warn("invalid "+key);
                else if(key=="priority")f.priority=int(n);
                else if(key=="enabled")enabled=n!=0;
                else f.when[key]=value;
            }
            else {
                static const std::set<std::string> accepted{"addon","body","race","raceplugin","actor","sex","armor","coverage","minweight","maxweight","faction","preset"};
                if(!accepted.contains(key)){warn("unknown selector "+key);valid=false;}
                if(key=="preset"&&(value.find_first_of("*?#|,:")!=value.npos||lower(value)=="default"||lower(value)=="individual"||lower(value)=="off")){
                    warn("invalid or reserved preset name");valid=false;
                }
                auto selector=lower(value);
                if(key=="addon"&&selector!="sos")warn("expected Addon=SOS");
                if(!selector.contains('*')&&!selector.contains('?')){
                    if((key=="armor"&&std::ranges::find(armorNames,selector)==armorNames.end())||
                       (key=="sex"&&selector!="female"&&selector!="male")||
                       (key=="actor"&&selector!="player"&&selector!="npc")||
                       (key=="coverage"&&selector!="covered"&&selector!="revealing"))warn("invalid "+key);
                }
                if(key=="faction"){
                    auto [plugin,id]=split(selector,'|');
                    char* last{};
                    if(plugin.empty()||!std::strtoul(id.c_str(),&last,16)||*last)warn("expected Faction=Plugin.esp|HexID");
                }
                f.when[key]=selector;
            }
        }else if(!f.sections.empty()){
            auto& group=f.sections.back();
            if(key=="nodes"){
                group.nodes=list(value);
                if(group.tune||group.nodes.empty()||value.find_first_of("*?")!=value.npos){
                    valid=false;warn("Nodes needs literal names inside a Group");
                }
                continue;
            }
            static const std::set<std::string> accepted{"meshfit","simulate","source","affected","clearshapes","sphere","capsule","ignoreself","ignore",
                "motion","inertia","gravity","sag","sagscale","sagtrim","sagtrimrange","velocitydrag","drivesmoothingms","bias","frequencyhz","dampingratio","angularhz","angulardampingratio",
                "angularvelocitydrag","angularquadratic","angularsagscale","angulartrimrange","mirroryaw",
                "lineargain","rotationgain","minoffset","maxoffset","minrotation","maxrotation","contactgain",
                "contactmin","contactmax","penetration","friction","contactspeed","angularcontact","quadratic","invertedbias","contactlimit","spreadx","spready","spreadz","rotatex","rotatey","rotatez","motionchannel","contactchannel","motionatfull","radiusatfull"};
            if(!accepted.contains(key)&&!regional::valid(key)){warn("unknown bone setting "+key);continue;}
            if(key!="ignore"&&key!="ignoreself"&&key!="motionchannel"&&key!="contactchannel"){
                auto [left,right]=split(value,'|');
                auto validate=[&](std::string v){
                    if(v.empty()||v.front()==','||v.back()==','||v.back()=='&'||v.contains(",,"))return false;
                    if(key=="sphere"||key=="capsule"){
                        SpherePair pair;return (key=="capsule")==v.contains('&')&&shape(v,pair);
                    }
                    std::replace(v.begin(),v.end(),',',' ');std::istringstream in(v);
                    int n=0;
                    while(!(in>>std::ws).eof()){
                        float x;
                        if(!(in>>x)||!std::isfinite(x)||std::abs(x)>10000)return false;
                        ++n;
                    }
                    static const std::set<std::string> axes{"frequencyhz","dampingratio","angularhz","angulardampingratio",
                        "angularquadratic","lineargain","rotationgain","minoffset","maxoffset","minrotation","maxrotation",
                        "contactmin","contactmax","quadratic","spreadx","spready","spreadz","rotatex","rotatey","rotatez"};
                    return n==1||(n==3&&axes.contains(key));
                };
                if(!validate(left)||(value.contains('|')&&!validate(right))){warn("invalid value for "+key);continue;}
            }
            f.sections.back().values.emplace_back(key,value);
        }
    }
    if(input.bad())warn("cannot read profile");
    if(!enabled)return;
    if(valid&&!version)warn("requires [Profile] Format=1");
    if(valid&&(f.mapping.source>=0||!f.mapping.fallback.empty())&&(!f.shapeSteps||!f.mapping.valid()))
        warn("ShapeModel requires ShapeSteps and ShapeMeasure");
    if(valid&&f.sliders){
        // Legacy 0.9.4 snapshots omitted the complete SOS/TNG pair.
        bool legacy=sliderKeys.size()==13&&!sliderKeys.contains("sostngjiggle")&&!sliderKeys.contains("sostnggravity");
        if(!legacy&&sliderKeys.size()!=15)warn("expected all 15 motion sliders or the original 13");
        if(valid&&oldTuning(sliderVersion)){
            bool soft=softHips(folder.parent_path());
            auto& values=f.sliders->regions.jiggle;
            for(size_t i=0;i<values.size();++i)
                if(!legacy||i!=5)values[i]=translated(i,values[i],soft);
        }
    }
    if(valid&&f.sections.empty()&&!f.sliders)warn("missing Group or Tune section");
    for(auto& group:f.sections)if(group.tune&&group.values.empty())warn("empty Tune section "+group.pattern);
    for(auto& group:f.sections)if(!group.tune&&group.nodes.empty()){
        warn("missing Nodes in group "+group.pattern);valid=false;
    }
    if(valid&&(!f.sections.empty()||f.sliders)){
        if(selectable)f.when["preset"]=lower(f.name);
        if(f.when.contains("faction"))factions.insert(f.when.at("faction"));
        profiles.push_back(std::move(f));
    }
}
void Library::loadRigs(const fs::path& folder,bool selectable,const std::string& only){
    if(!fs::is_directory(folder))return;
    for(fs::recursive_directory_iterator it(folder,fs::directory_options::skip_permission_denied),end;it!=end;++it){
        auto& entry=*it;
        if(!selectable||entry.is_symlink())it.disable_recursion_pending();
        if(entry.is_symlink()||!entry.is_regular_file()||lower(entry.path().extension().string())!=".ini")continue;
        Native f;f.name=entry.path().filename().string();
        if(selectable){
            f.selectable=true;
            f.name=entry.path().lexically_relative(folder).generic_string();
            if(!only.empty()&&f.name!=only)continue;
            f.priority=30;
        }else if((!only.empty()&&f.name!=only)||f.name.size()<8||f.name[2]!='-'||f.name.find_first_not_of("0123456789")!=2)continue;
        std::ifstream input(entry.path());
        readRig(input,std::move(f),folder);
    }
    std::stable_sort(profiles.begin(),profiles.end(),[](auto& a,auto& b){return std::tie(a.priority,a.name)<std::tie(b.priority,b.name);});
    if(selectable){
        // A relative path identifies one preset. Folder names are meaningful.
        // Resolve case variants in the same order as profile application.
        std::map<std::string,size_t> winners;
        std::vector<bool> discard(profiles.size());
        for(size_t i=profiles.size();i-->0;){
            const auto& f=profiles[i];
            if(!f.selectable)continue;
            auto [it,first]=winners.emplace(f.when.at("preset"),i);
            if(first)continue;
            const auto& winner=profiles[it->second];
            conflicts.push_back("preset path "+f.name+" (priority "+std::to_string(f.priority)+
                ") | winner "+winner.name+" (priority "+std::to_string(winner.priority)+", then filename)");
            discard[i]=true;
        }
        size_t index=0;
        std::erase_if(profiles,[&](const auto&){return discard[index++];});
    }
}
struct Channel {
    std::string motion,contact;
    float motionAtFull=1,radiusAtFull=1,sag=0,sagScale=1,trim=0,trimRange=1;
    float angularSag=0,angularTrim=0;
    bool mirrorYaw=false;
};
static void applySection(Rule& r,Channel& channels,const Library::Native::Section& section,float weight,int armor){
    auto& b=r.body;
    auto vector=[](std::string v){
        std::replace(v.begin(),v.end(),',',' ');std::istringstream stream(v);
        Q q;stream>>q.x;if(!(stream>>q.y>>q.z))q.y=q.z=q.x;
        return q;
    };
    auto axes=[](Q& q,Q value,float lo,float hi){
        q.x=std::clamp(value.x,lo,hi);q.y=std::clamp(value.y,lo,hi);q.z=std::clamp(value.z,lo,hi);
    };
    for(auto& [k,text]:section.values){
        auto [l,h]=split(text,'|');
        if(k=="motionchannel"){channels.motion=lower(text);continue;}
        if(k=="contactchannel"){channels.contact=lower(text);continue;}
        if(k=="ignore"||k=="ignoreself"){
            auto& set=k=="ignore"?r.ignore:r.ignoreSelf;std::string rest=text;
            while(!rest.empty()){auto [name,after]=split(rest,',');if(!name.empty())set.insert(lower(name));rest=after;}
            continue;
        }
        if(k=="sphere"||k=="capsule"){
            SpherePair p,q;if(shape(l,p))r.geometry.push_back(!h.empty()&&shape(h,q)?interpolate(p,q,weight):p);
            continue;
        }
        Q v=h.empty()?vector(l):mix(vector(l),vector(h),weight);
        auto val=[&](float lo,float hi){return std::clamp(v.x,lo,hi);};
        if(k.starts_with("mul.")||k.starts_with("add."))regional::adjust(r,k,v.x,armor);
        if(k=="motionatfull")channels.motionAtFull=val(0,2);
        if(k=="radiusatfull")channels.radiusAtFull=val(.1f,3);
        if(k=="invertedbias")b.gravity.x=val(-8,8);
        if(k=="contactlimit")b.response.y=val(0,1);
        if(k=="spreadx")axes(b.spreadX,v,-2,2);
        if(k=="spready")axes(b.spreadY,v,-2,2);
        if(k=="spreadz")axes(b.spreadZ,v,-2,2);
        if(k=="rotatex")axes(b.rotX,v,-2,2);
        if(k=="rotatey")axes(b.rotY,v,-2,2);
        if(k=="rotatez")axes(b.rotZ,v,-2,2);
        if(k=="meshfit")r.fit=v.x>0;
        if(k=="simulate")r.moving=v.x>0;
        if(k=="source")r.source=v.x>0;
        if(k=="affected")r.affected=v.x>0;
        if(k=="clearshapes"&&v.x>0)r.geometry.clear();
        if(k=="motion")b.response.w=val(0,2);
        if(k=="inertia")b.response.z=val(0,1.5f);
        if(k=="gravity")b.spring.w=val(-200,200);
        if(k=="sag")channels.sag=val(0,4);
        if(k=="sagscale")channels.sagScale=val(0,4);
        if(k=="sagtrim")channels.trim=val(-2,2);
        if(k=="sagtrimrange")channels.trimRange=val(0,2);
        if(k=="angularvelocitydrag")b.angularCurve.w=val(0,2);
        if(k=="angularquadratic")axes(b.angularCurve,v,0,400);
        if(k=="angularsagscale")channels.angularSag=val(0,4);
        if(k=="angulartrimrange")channels.angularTrim=val(0,2);
        if(k=="mirroryaw")channels.mirrorYaw=v.x>0;
        if(k=="velocitydrag")b.drag.w=val(0,2);
        if(k=="drivesmoothingms")b.curve.w=.025f-val(0,100)*.001f;
        if(k=="bias")b.gain.w=val(-8,8);
        if(k=="lineargain")axes(b.gain,v,-3,3);
        if(k=="rotationgain")axes(b.twist,v,-.6f,.6f);
        if(k=="minoffset")axes(b.low,v,-16,0);
        if(k=="maxoffset")axes(b.high,v,0,16);
        if(k=="minrotation")axes(b.rotationLow,v,-12,0);
        if(k=="maxrotation")axes(b.rotationHigh,v,0,12);
        if(k=="contactmin")axes(b.pushLow,v,-16,0);
        if(k=="contactmax")axes(b.pushHigh,v,0,16);
        if(k=="contactgain")b.tune.x=val(0,4);
        if(k=="contactspeed")b.tune.y=val(1,50);
        if(k=="friction")b.tune.z=val(0,1);
        if(k=="angularcontact")b.twist.w=val(-2,2);
        if(k=="penetration")b.response.x=val(0,1);
        if(k=="quadratic")axes(b.curve,v,0,400);
    }
    // Frequency and damping are independent of the order of keys in the section.
    for(bool angular:{false,true}){
        auto& stiffness=angular?b.angular:b.spring;auto& drag=angular?b.angularDrag:b.drag;
        for(bool ratio:{false,true})for(auto& [key,text]:section.values){
            if(key!=(ratio?(angular?"angulardampingratio":"dampingratio"):(angular?"angularhz":"frequencyhz")))continue;
            auto [l,h]=split(text,'|');auto v=h.empty()?vector(l):mix(vector(l),vector(h),weight);
            auto adjust=[&](float& k,float& d,float value){
                if(ratio)d=2*std::clamp(value,.05f,3.f)*std::sqrt(k);
                else {float w=6.2831853f*std::clamp(value,.5f,10.f);d*=w/std::sqrt(k);k=w*w;}
            };
            adjust(stiffness.x,drag.x,v.x);adjust(stiffness.y,drag.y,v.y);adjust(stiffness.z,drag.z,v.z);
        }
    }
}
// A critically damped starting point. Profiles specify rates in Hz, offsets
// in skeleton units and angular gains in radians per unit.
static Body neutral(){
    Body b{};
    b.spring=b.angular={400,400,400};
    b.drag=b.angularDrag={40,40,40};
    b.gain={.5f,.5f,.5f};
    b.twist={.025f,.025f,.025f,.5f};
    b.low=b.rotationLow=b.pushLow={-2,-2,-2};
    b.high=b.rotationHigh=b.pushHigh={2,2,2};
    b.tune={.6f,24,.1f,0};
    b.response={.1f,1,.45f,1};
    b.gravity={0,.4f,.95f,0};
    b.rotZ=b.spreadX={1,0,0};b.rotX=b.spreadY={0,1,0};b.rotY=b.spreadZ={0,0,1};
    return b;
}
std::vector<Rule> Library::bind(const ActorInfo& a,const Options& opt,Layers layers,Drivers* resolved) const {
    struct Node {Rule rule;Channel channels;};
    std::map<std::string,Node> nodes;
    auto create=[&](const std::string& name)->Node&{
        auto [at,added]=nodes.try_emplace(lower(name));
        if(added){at->second.rule.name=name;at->second.rule.body=neutral();}
        return at->second;
    };
    bool regions=!a.motionOff&&a.allowRegions&&(std::ranges::any_of(a.regional,[](auto& s){return !s.empty();})||
        std::ranges::any_of(layers,[](auto p){return p!=nullptr;}));
    for(auto& file:profiles){
        if(file.selectable){
            auto& name=file.when.at("preset");
            if(name!=a.preset){
                if(regions)for(size_t i=0;i<layers.size();++i)if(!layers[i]&&name==a.regional[i])layers[i]=&file;
                continue;
            }
        }
        if(!file.matches(a))continue;
        for(auto& section:file.sections){
            if(section.tune){
                for(auto& [_,n]:nodes)if(glob(section.pattern,n.rule.profile))
                    applySection(n.rule,n.channels,section,a.weight,a.armor);
            }else for(auto& name:section.nodes){
                if(file.when.contains("addon")&&!(a.addonMask&addon::bit(name)))continue;
                if(a.body=="himbo"&&!a.female&&himboBit(name)&&!(a.himboMask&himboBit(name)))continue;
                auto& n=create(name);
                n.rule.profile=section.pattern;
                applySection(n.rule,n.channels,section,a.weight,a.armor);
            }
        }
    }
    auto engines=a.allowRegions&&!a.motionOff?a.engines:Drivers{};
    // A regional assignment can only tune nodes the installed rig already owns.
    if(regions)for(size_t slot=0;slot<layers.size();++slot)if(auto* file=layers[slot]){
        auto selected=a;selected.preset=file->when.at("preset");
        if(!file->matches(selected))continue;
        if(file->driver)engines[slot]=*file->driver;
        for(auto& s:file->sections)if(s.tune)for(auto& [_,n]:nodes)
            if(regional::region(n.rule.profile)==int(slot)&&glob(s.pattern,n.rule.profile)){
                applySection(n.rule,n.channels,s,file->blend(a.weight,a.sizes[slot]),a.armor);
            }
    }
    for(size_t i=0;i<engines.size();++i)engines[i]=regionalFSMP.apply(i,engines[i]);
    if(resolved)*resolved=engines;
    for(auto& [_,n]:nodes){
        auto& c=n.channels;auto& r=n.rule;
        if(auto zone=regional::region(r.profile);zone>=0)r.driver=engines[zone];
        // Convert unloaded sag to acceleration once, after applying all presets.
        r.body.gravity.w+=c.trim*c.trimRange;
        r.body.angularDrag.w=c.trim*c.angularTrim;
        if(c.mirrorYaw&&(r.name.starts_with("R ")||r.name.starts_with("NPC R ")))
            r.body.twist.z=-r.body.twist.z;
        if(c.sag>0){
            auto& b=r.body;
            float drop=std::min(c.sag*c.sagScale,-b.low.z);
            b.spring.w+=drop*(b.spring.z+b.curve.z*drop);
            float tilt=std::min(c.sag*c.angularSag,-b.rotationLow.z);
            b.angular.w=tilt*(b.angular.z+b.angularCurve.z*tilt);
        }
        if(!c.motion.empty()&&c.motion==lower(opt.motion.key))
            r.body.response.w=std::clamp(r.body.response.w*std::lerp(1.f,c.motionAtFull,opt.motion.value),0.f,2.f);
        if(!c.contact.empty()&&c.contact==lower(opt.collision.key)){
            auto ratio=std::lerp(1.f,c.radiusAtFull,opt.collision.value);
            for(auto& shape:r.geometry){shape.a.w*=ratio;shape.b.w*=ratio;}
        }
    }
    for(auto& [k,p]:opt.extras){
        auto& [name,index,affected]=k;
        auto& r=create(p.bone).rule;
        if(affected)r.affected=r.moving=true;else r.source=true;
        r.geometry.push_back(p.pair);
    }
    std::vector<Rule> out;
    for(auto& [key,n]:nodes){
        auto& r=n.rule;
        if(!boneEdits.empty())if(auto it=boneEdits.find(BoneEdit::key(a.body,r.name));it!=boneEdits.end())
            it->second.apply(r);
        if(a.motionOff||!opt.allows(key))r.moving=false;
        if(a.motionOff)r.affected=false;
        if(r.moving||r.source)out.push_back(std::move(r));
    }
    return out;
}
}
