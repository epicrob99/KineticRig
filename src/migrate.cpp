#include "migrate.hpp"
#include "regional.hpp"
#include "json.hpp"
#include <charconv>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace kr::migration {
namespace fs=std::filesystem;
namespace {
using Json=nlohmann::json;
using Dict=std::map<std::string,std::string>;
using Ini=std::map<std::string,Dict>;
using Names=std::vector<std::string>;
using Error=std::runtime_error;

std::string trim(std::string s){
    auto p=s.find_first_not_of(" \r\n\t");
    return p==s.npos?"":s.substr(p,s.find_last_not_of(" \r\n\t")-p+1);
}
Names split(const std::string& s,char sep){
    Names result;
    std::istringstream in(s);
    for(std::string item;std::getline(in,item,sep);)result.push_back(trim(item));
    return result;
}
float number(std::string text){
    float value{};
    auto end=text.data()+text.size();
    auto p=std::from_chars(text.data(),end,value);
    if(p.ec!=std::errc{}||p.ptr!=end||!std::isfinite(value)||std::abs(value)>10000)
        throw Error("invalid numeric value");
    return value;
}
std::string get(const Dict& d,const std::string& key,std::string fallback={}){
    auto it=d.find(key);return it==d.end()?fallback:it->second;
}
bool flag(const Dict& d,const std::string& key,bool def){
    auto v=lower(get(d,key,def?"true":"false"));
    if(v=="true"||v=="1"||v=="yes"||v=="on")return true;
    if(v=="false"||v=="0"||v=="no"||v=="off")return false;
    throw Error("invalid "+key);
}
Ini parse(const std::string& data){
    Ini ini;
    std::istringstream in(data);
    std::string section;
    for(std::string line;std::getline(in,line);){
        line=trim(line);
        if(line.empty()||line[0]=='#'||line[0]==';')continue;
        if(line.size()>4096)throw Error("line too long");
        if(line.front()=='['&&line.back()==']'){
            section=lower(trim(line.substr(1,line.size()-2)));continue;
        }
        auto eq=line.find('=');
        if(eq==line.npos)throw Error("expected key=value");
        ini[section][lower(trim(line.substr(0,eq)))]=trim(line.substr(eq+1));
    }
    return ini;
}
std::string safeLabel(const std::string& name){
    std::string label;
    for(unsigned char c:name){
        if(label.size()>=38)break;
        label+=((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')?char(c):'_';
    }
    return label;
}
int slot(std::string name){
    name=lower(name);
    if(name=="vagina")return 6;
    auto it=std::ranges::find(regionNames,name);
    if(it==regionNames.end())throw Error("unsupported region "+safeLabel(name));
    return int(it-regionNames.begin());
}
struct Group { std::string name; int chain; bool paired; };
const std::array<std::vector<Group>,7> groups{{
    {{"chest.single",0,true},{"chest.base",1,true},{"chest.center",2,true},{"chest.tip",3,true}},
    {{"hips",0,true}},{{"abdomen",0,false}},{{"legs.thigh",0,true},{"legs.calf",0,true}},
    {{"addon.proximal",1,false},{"addon.middle",2,false},{"addon.distal",3,false},{"addon.secondary",0,false}},
    {{"hands",0,true},{"forearms",0,true}},{{"pelviccontact",0,false}}
}};

// Native adjustments are affine transforms of the installed rig at weights 0 and 100.
// They never require an external master config, simulation library or skeleton alias table.
struct Edit {float factor=1,offset=0;};
using Pair=std::array<Edit,2>;
using Changes=std::map<std::string,std::map<std::string,Pair>>;
struct Preset {int region; std::string name; Changes changes;int steps=0;ShapeMapping mapping;};
Edit term(std::string value,float units){
    if(value.starts_with('x')||value.starts_with('X'))return {number(value.substr(1)),0};
    if(value.starts_with("+=")||value.starts_with("-="))return {1,(value[0]=='-'?-units:units)*number(value.substr(2))};
    return {0,units*number(value)};
}
Pair operands(const std::string& text,float units){
    std::istringstream in(text);
    std::string high,low,extra;
    if(!(in>>high))throw Error("empty adjustment");
    if(!(in>>low))low=high;
    if(in>>extra)throw Error("expected at most two values");
    return {term(low,units),term(high,units)};
}
// Scale absolute spring and damping edits using the nominal native CBPC import tick.
// Multipliers operate directly in the user's installed units.
struct Property {std::string key;float units=1;};
std::vector<Property> properties(std::string param,int region){
    if(param=="amplitude")return {{region==6?"contact":"motion"}};
    if(param=="gravitybias")return {{"gravity",5}};
    if(param=="gravitycorrection")return {{"trim",-1}};
    if(param=="breastclothedamplitude")return {{"clothes"}};
    if(param=="breastlightarmoredamplitude")return {{"light"}};
    if(param=="breastheavyarmoredamplitude")return {{"heavy"}};
    std::vector<Property> result;
    for(std::string axis:{"x","y","z"}){
        if(param=="linear"+axis||param=="linear")result.push_back({"gain"+axis});
        if(param=="rotational"+axis||param=="rotational")result.push_back({"twist"+axis});
        for(std::string src:{"x","y","z"})if(src!=axis&&param=="linear"+src+"spreadforce"+axis)
            result.push_back({"spread"+src+axis});
        for(bool angular:{false,true}){
            std::string suffix=angular?"rot":"";
            auto is=[&](std::string stem){return param==stem+axis+suffix||param==stem+suffix;};
            if(is("stiffness"))result.push_back({(angular?"angular":"spring")+axis,10314.f});
            if(is("stiffness2"))result.push_back({(angular?"angularcurve":"curve")+axis,1819.f});
            if(is("damping"))result.push_back({(angular?"angulardrag":"drag")+axis,160.f});
            for(bool upper:{false,true}){
                std::string field=upper?"maxoffset":"minoffset";
                if(param==axis+field+suffix||param==field+suffix)
                    result.push_back({std::string(angular?"rotation":"")+(upper?"high":"low")+axis});
            }
        }
    }
    return result;
}
std::string selector(std::string s,int region){
    if(s.starts_with("*"))return s;
    if(region==0&&s.starts_with("extrabreast"))return "*"+s.substr(11);
    if(region==0&&(s=="lbreast"||s=="rbreast"||s=="breast"))return s=="breast"?"*0":"*0"+s.substr(0,1);
    if(region==1&&(s=="lbutt"||s=="rbutt"||s=="butt"))return s=="butt"?"*":"*"+s.substr(0,1);
    if(region==2&&s=="belly")return "*";
    return {};
}
bool matches(std::string sel,const Group& group,const std::string& side){
    if(sel.empty()||sel[0]!='*')return false;
    if(sel.ends_with('l')||sel.ends_with('r')){
        if(side.empty()||side[0]!=sel.back())return false;
        sel.pop_back();
    }
    return sel=="*"||sel=="*"+std::to_string(group.chain);
}
void simple(Preset& p,const Dict& values,Names& notes){
    bool normal=lower(get(values,"mode"))=="normal";
    for(auto& [key,raw]:values){
        if(key=="mode")continue;
        if(key.starts_with("smp")){notes.push_back(p.name+" / SMP tweak excluded");continue;}
        float v=number(raw);
        if((key=="sag"||key=="lift")?v==0:v==1)continue;
        for(auto& group:groups[p.region]){
            auto add=[&](const std::string& field,bool delta=false){
                for(auto side:group.paired?Names{"l.","r."}:Names{""}){
                    auto& pair=p.changes[group.name][side+field];
                    for(auto& e:pair){
                        if(normal)e={};
                        if(delta)e.offset+=key=="sag"?v*5:-v;
                        else {e.factor*=v;e.offset*=v;}
                    }
                }
            };
            if(key=="bounce")add(p.region==6?"contact":"motion");
            else if(key=="updown")add("gainz");
            else if(key=="sidetoside")add("gainx");
            else if(key=="frontback")add("gainy");
            else if(key=="sag"||key=="lift")add(key=="sag"?"gravity":"trim",true);
            else if(key=="clothed"||key=="lightarmor"||key=="heavyarmor")
                add(key=="clothed"?"clothes":key=="lightarmor"?"light":"heavy");
            else for(std::string axis:{"x","y","z"}){
                if(key=="rotation")add("twist"+axis);
                else if(key=="stiffness")for(auto stem:{"spring","angular","curve","angularcurve"})add(stem+axis);
                else if(key=="damping")for(auto stem:{"drag","angulardrag"})add(stem+axis);
                else if(key=="range")for(auto stem:{"low","high","rotationlow","rotationhigh"})add(stem+axis);
                else if(key=="spread"){for(std::string j:{"x","y","z"})if(j!=axis)add("spread"+axis+j);}
                else if(key=="tipmovement"){if(group.chain>=2){add("gain"+axis);add("twist"+axis);}}
                else throw Error("unrecognized slider "+safeLabel(key));
            }
        }
    }
}
Preset decode(Ini ini,Names& notes){
    if(get(ini[""],"format")!="2")throw Error("expected Format 2");
    Preset p{slot(get(ini[""],"region")),get(ini[""],"name")};
    if(p.name.empty()||p.name.size()>120)throw Error("invalid preset name");
    for(auto section:{"cbpc","collision"}){
        std::map<std::pair<std::string,std::string>,int> ranks;
        for(auto& [key,value]:ini[section]){
            auto dot=key.find('.');
            auto sel=selector(key.substr(0,dot),p.region);
            auto param=key.substr(dot+1);
            std::vector<Property> props;
            if(dot!=key.npos&&std::string_view(section)=="cbpc")props=properties(param,p.region);
            else if(param=="radius")props.push_back({"radius"});
            bool matched=false;
            int rank=int(sel.size())+(key.starts_with("*")?0:8);
            for(auto& g:groups[p.region])for(auto side:g.paired?Names{"l.","r."}:Names{""}){
                if(!matches(sel,g,side))continue;
                for(auto& prop:props){
                    matched=true;
                    auto& best=ranks[{g.name,side+prop.key}];
                    if(rank>=best){
                        p.changes[g.name][side+prop.key]=operands(value,prop.units);
                        best=rank;
                    }
                }
            }
            if(!matched)notes.push_back(p.name+" / skipped field "+safeLabel(key));
        }
    }
    simple(p,ini["simple"],notes);
    return p;
}
std::string render(const Preset& p){
    std::string out="[Profile]\nFormat=1\nPriority=80\n";
    if(p.steps)out+=std::format("ShapeSteps={}\n",p.steps)+p.mapping.text();
    if(p.changes.empty())return out+"\n[Tune "+groups[p.region].front().name+"]\nMul.Motion=1\n";
    for(auto& [group,values]:p.changes){
        out+="\n[Tune "+group+"]\n";
        for(auto& [field,pair]:values){
            for(bool offset:{false,true}){
                auto key=(offset?"add.":"mul.")+field;
                if(!regional::valid(key))throw Error("invalid adjustment "+key);
                float a=offset?pair[0].offset:pair[0].factor,b=offset?pair[1].offset:pair[1].factor;
                if(!std::isfinite(a)||!std::isfinite(b)||std::abs(a)>10000||std::abs(b)>10000)throw Error("adjustment out of range");
                if(offset&&!a&&!b)continue;
                out+=std::format("{}={:.7g} | {:.7g}\n",key,a,b);
            }
        }
    }
    return out;
}

std::string token(std::string text){
    if(text.empty()||text.size()>150||text.find_first_of("\r\n\t;#,:*?=~/\\")!=text.npos||
       text.find('\0')!=text.npos||trim(text)!=text)throw Error("unsafe or empty condition");
    return text;
}
std::string record(std::string value){
    auto pipe=value.find('|');
    if(pipe==value.npos||value.find('|',pipe+1)!=value.npos)throw Error("expected a plugin-local record, skipped "+safeLabel(value));
    auto mod=token(value.substr(0,pipe)),digits=value.substr(pipe+1);
    auto ext=lower(mod);
    if(!(ext.ends_with(".esp")||ext.ends_with(".esm")||ext.ends_with(".esl")))throw Error("invalid plugin name");
    if(lower(digits).starts_with("0x"))digits.erase(0,2);
    if(digits.empty()||digits.size()>8||digits.find_first_not_of("0123456789abcdefABCDEF")!=digits.npos||
       digits.find_first_not_of('0')==digits.npos||(digits.size()>6&&digits.substr(0,digits.size()-6).find_first_not_of('0')!=digits.npos))
        throw Error("invalid local ID");
    return "0x"+digits+"~"+mod;
}
Names filters(const Json& rule){
    static const std::set<std::string> keys{"name","enabled","priority","sex","races","factions","keywords","npcs",
        "actorBases","player","follower","unique","futa","weightMin","weightMax","bodyMorph","presets"};
    if(!rule.is_object())throw Error("expected a rule");
    Names result{""};
    auto extend=[&](Names values){
        if(values.empty())return;
        if(result.size()*values.size()>256)throw Error("too many filter combinations");
        Names rows;
        for(auto& row:result)for(auto& v:values)rows.push_back(row+(row.empty()?"":", ")+v);
        result=std::move(rows);
    };
    for(auto& [k,v]:rule.items()){
        if(!keys.contains(k))throw Error("unknown filter "+safeLabel(k));
        if(v.is_null()||k=="name"||k=="enabled"||k=="priority"||k=="presets")continue;
        if(k=="sex"){
            auto s=lower(v.get<std::string>());
            if(s=="female"||s=="male")extend({"Sex:"+s});
            else if(s!="any"&&!s.empty())throw Error("invalid sex");
        }else if(k=="unique"||k=="follower")extend({k+":"+(v.get<bool>()?"true":"false")});
        else if(k=="player")extend({v.get<bool>()?"Actor:Player":"Actor:NPC"});
        else if(k=="weightMin"||k=="weightMax"){
            auto w=v.get<float>();if(!(w>=0&&w<=100))throw Error("invalid weight");
            extend({std::format("{}:{}",k=="weightMin"?"MinWeight":"MaxWeight",w)});
        }else if(k=="futa"){
            if(lower(v.get<std::string>())!="any")throw Error("unsupported body filter");
        }else if(k=="bodyMorph"){
            if(!v.is_object())throw Error("invalid bodyMorph");
            for(auto& [field,_]:v.items())if(field!="name"&&field!="min"&&field!="max")throw Error("unknown morph filter");
            auto name=token(v.at("name").get<std::string>());
            float lo=v.value("min",-1000.f),hi=v.value("max",1000.f);
            if(!(lo>=-10000&&hi<=10000&&lo<=hi))throw Error("invalid morph bounds");
            extend({std::format("Morph:{}, MorphMin:{}, MorphMax:{}",name,lo,hi)});
        }
        else {
            if(!v.is_array())throw Error("invalid list "+k);
            Names options;
            for(auto& item:v){
                auto s=item.get<std::string>();
                if(k=="keywords")options.push_back("Keyword:"+(s.contains('|')?record(s):token(s)));
                else if(k=="races")options.push_back(s.contains('|')?"RaceID:"+record(s):"RaceName:"+token(s));
                else options.push_back(std::string(k=="npcs"?"Ref:":k=="actorBases"?"Base:":"Faction:")+record(s));
            }
            extend(std::move(options));
        }
    }
    if(result.front().empty())result.front()="Actor:*";
    return result;
}
struct Catalog {
    Plan plan;
    using Key=std::pair<int,std::string>;
    std::map<Key,Preset> source;
    std::map<Key,std::string> names;
    std::multimap<int,std::string> rows;
    size_t bytes=0,output=0;
    std::string read(const fs::path& f){
        if(fs::is_symlink(f)||!fs::is_regular_file(f)||fs::file_size(f)>2*1024*1024)
            throw Error("Linked, non-file or oversized input: "+f.filename().string());
        bytes+=fs::file_size(f);
        if(bytes>16*1024*1024)throw Error("Import exceeds 16 MB.");
        std::ifstream in(f,std::ios::binary);
        if(!in)throw Error("Cannot read "+f.filename().string());
        std::string text(std::istreambuf_iterator<char>(in),{});
        if(text.starts_with("\xef\xbb\xbf"))text.erase(0,3);
        if(in.bad()||text.contains('\0'))throw Error("Unreadable data in "+f.filename().string());
        return text;
    }
    Json json(const fs::path& f){
        if(!fs::exists(f))return Json::object();
        auto doc=Json::parse(read(f),[](int depth,Json::parse_event_t,const Json&){
            if(depth>24)throw Error("JSON nesting too deep.");
            return true;
        });
        if(!doc.is_object()||doc.value("formatVersion",1)!=1)throw Error("Expected version 1 JSON in "+f.filename().string());
        return doc;
    }
    void stock(const fs::path& f){
        if(!fs::exists(f))return;
        std::istringstream in(read(f));
        std::string data;
        auto finish=[&]{
            if(!data.empty()){
                auto p=decode(parse(data),plan.notes);
                auto id=Key{p.region,lower(p.name)};
                source[id]=std::move(p);
                data.clear();
            }
        };
        bool started=false;
        for(std::string line;std::getline(in,line);){
            if(line.starts_with("===== ")){finish();started=true;}
            else if(started)data+=line+"\n";
        }
        finish();
    }
    void presets(const fs::path& dir){
        if(!fs::exists(dir))return;
        if(fs::is_symlink(dir))throw Error("Linked input folders are unsupported.");
        std::vector<fs::path> paths;
        for(auto& e:fs::recursive_directory_iterator(dir)){
            if(e.is_symlink())throw Error("Linked input files are unsupported.");
            if(e.is_regular_file()&&lower(e.path().extension().string())==".txt")paths.push_back(e.path());
            if(paths.size()>1024)throw Error("Too many presets.");
        }
        std::ranges::sort(paths);
        for(auto& f:paths){
            auto ini=parse(read(f));
            auto& meta=ini[""];
            if(get(meta,"name").empty())meta["name"]=f.stem().string();
            if(get(meta,"region").empty())meta["region"]=f.parent_path().filename().string();
            try{
                auto p=decode(ini,plan.notes);
                auto id=Key{p.region,lower(p.name)};
                source[id]=std::move(p);
            }catch(const Error& e){
                // A rejected personal override must not silently select stock data.
                try{source.erase({slot(meta["region"]),lower(meta["name"])});}catch(const Error&){}
                plan.notes.push_back("Skipped "+f.filename().string()+": "+e.what());
            }
        }
    }
    std::string emit(const Preset& p){
        if(plan.files.size()>=2048)throw Error("Too many generated presets.");
        auto name=std::format("{}-{:04}-{}.ini",regionNames[p.region],plan.files.size()+1,safeLabel(p.name));
        auto data=render(p);
        output+=data.size();
        if(output>24*1024*1024)throw Error("Generated presets exceed 24 MB.");
        plan.files.emplace(name,std::move(data));return name;
    }
    void add(int rank,int region,const std::string& file,const Names& conditions){
        if(rows.size()+conditions.size()>8192)throw Error("Too many assignment rows.");
        for(auto& cond:conditions)rows.emplace(rank,std::format("Region.{} = Imported/@SET@/{} | {}\n",regionNames[region],file,cond));
    }
    void assign(int rank,const Names& conditions,const Json& choices,const Json& tweaks=Json::object()){
        if(!choices.is_object()||!tweaks.is_object())throw Error("invalid regional selection");
        for(auto& [zone,item]:choices.items()){
            int region=slot(zone);
            auto name=item.get<std::string>();
            Key id{region,lower(name)};
            if(!names.contains(id)){plan.notes.push_back("Missing "+safeLabel(zone)+"/"+safeLabel(name));continue;}
            auto file=names.at(id);
            if(tweaks.contains(zone)&&!tweaks.at(zone).empty()){
                auto custom=source.at(id);
                Dict d;
                for(auto& [k,v]:tweaks.at(zone).items()){
                    if(k.starts_with("smp")){plan.notes.push_back("SMP tweak excluded for "+safeLabel(name));continue;}
                    d[lower(k)]=v.is_string()?v.get<std::string>():v.dump();
                }
                simple(custom,d,plan.notes);
                custom.name+="-personal";file=emit(custom);
            }
            add(rank,region,file,conditions);
        }
    }
    void recovery(const Ini& ini){
        using namespace maintenance;
        if(!ini.contains("reset"))throw Error("missing [Reset]");
        auto what=[](const Dict& d){
            auto value=lower(get(d,"what"));
            if(value=="cbpc")return std::string("kr");
            if(value=="smp"||value=="both")return value;
            throw Error("invalid reset engine");
        };
        auto scope=[](const Dict& d,int i){
            auto value=lower(get(d,"who"));
            if(value=="playerfollowers")return std::string("followers");
            if(value=="involved"){
                if(i==sceneStart||i==sceneChange||i==sceneEnd||i==outfit||i==furniture||i==follower)return value;
                return std::string("followers");
            }
            if(value=="player"||value=="nearby")return value;
            throw Error("invalid reset scope");
        };
        static constexpr std::array<const char*,triggerCount-1> keys{
            "saveload","cellload","bodychange","teleport","scenestart","scenechange","sceneend",
            "equipbody","menuclose","furnitureexit","followerloaded","sleepwait"};
        std::string output="[AutoReset]\n";
        int count=0;
        for(int i=0;i<int(keys.size());++i){
            auto key=std::string("event.")+keys[i];
            std::string value="off";
            if(auto it=ini.find(key);it!=ini.end()){
                auto& d=it->second;
                if(flag(d,"on",false)){
                    auto delay=decimal(get(d,"delay"),0,120);
                    if(delay<0)throw Error("invalid delay in "+key);
                    value=std::format("{}, {}, {}",delay,scope(d,i),what(d));++count;
                }
            }
            output+=std::format("{}={}\n",events[i],value);
        }
        std::string protect="off",parameters;
        if(auto it=ini.find("guard");it!=ini.end()){
            auto& d=it->second;
            bool active=false;
            for(auto [toggle,field,def]:{std::tuple{"blowout","blowoutdistance","50"},
                    std::tuple{"jitter","jitteramount","2"},std::tuple{"stuck","stuckdistance","10"}}){
                auto enabled=flag(d,toggle,false);
                active|=enabled;
                parameters+=std::format("{}={}\n",field,enabled?get(d,field,def):"off");
            }
            for(auto key:{"jittercount","stuckseconds"})if(d.contains(key))parameters+=std::format("{}={}\n",key,d.at(key));
            if(active)protect=std::format("0, {}, {}",flag(d,"followers",true)?"followers":"player",what(d));
        }
        output+="guard="+protect+"\n[ResetGuard]\n"+parameters+"[ResetLimits]\n";
        if(auto s=ini.find("safety");s!=ini.end())for(auto key:{"minsecondspercharacter","maxrounds","windowseconds","pauseminutes"})
            if(s->second.contains(key))output+=std::format("{}={}\n",key,s->second.at(key));
        Config check;
        if(!check.readRecovery(output))throw Error("invalid guard settings or reset limits");
        if(!count&&protect=="off"&&ini.size()==1)throw Error("no event or guard settings");
        plan.recovery=output;
        plan.notes.insert(plan.notes.begin(),std::format("Reset.ini / {} events enabled / guard {}. Separate opt-in. Keeps KR shortcuts and master switch.",
            count,protect=="off"?"off":"on"));
        plan.notes.push_back("Reset.ini manual actions, notification choices and external plugin options are not imported.");
    }
    void engines(const Ini& ini){
        if(!ini.contains("engines")){plan.notes.push_back("EngineOverrides.ini missing [Engines].");return;}
        auto before=rows.size();
        for(auto& [key,values]:ini.at("engines")){
            std::string who;
            try{who=key=="player"?"Actor:Player":"Ref:"+record(key);}
            catch(const Error& e){plan.notes.push_back("Engine target "+safeLabel(key)+": "+e.what());continue;}
            for(auto& item:split(values,',')){
                if(rows.size()>=8192)throw Error("Too many assignment rows.");
                try{
                    auto sep=item.find(':');
                    if(sep==item.npos)throw Error("missing region separator");
                    auto region=slot(trim(item.substr(0,sep)));
                    auto name=lower(trim(item.substr(sep+1)));
                    if(name=="cbpc")name="kr";
                    else if(name!="smp"&&name!="off"&&name!="auto")throw Error("unknown mode");
                    rows.emplace(100,std::format("Engine.{} = {} | {}\n",regionNames[region],name,who));
                }catch(const Error& e){plan.notes.push_back("Engine "+safeLabel(key)+" / "+safeLabel(item)+": "+e.what());}
            }
        }
        if(rows.size()>before)plan.notes.push_back("Engine choices imported. CBPC maps to KR. FSMP requires an active XML. Freezing SMP bones requires a personal XML map.");
    }
    void managed(const Json& doc){
        if(doc.empty())return;
        auto& npcs=doc.at("npcs");
        if(!npcs.is_object())throw Error("Expected an NPC list.");
        for(auto& [key,npc]:npcs.items()){
            try{
                auto who=key=="Player"?"Actor:Player":"Ref:"+record(key);
                if(npc.contains("smpPresets")&&!npc.at("smpPresets").empty())
                    plan.notes.push_back("SMP selections excluded for "+safeLabel(key));
                assign(100,{who},npc.at("presets"),npc.value("tweaks",Json::object()));
            }catch(const std::exception& e){plan.notes.push_back("NPC "+safeLabel(key)+": "+e.what());}
        }
    }
    void rules(const fs::path& dir,const Json& user){
        std::set<std::string> seen;
        auto on=user.value("enabledPackRules",std::set<std::string>{});
        auto off=user.value("disabledPackRules",std::set<std::string>{});
        auto apply=[&](const Json& doc,const std::string& pack){
            if(!doc.contains("rules"))return;
            if(!doc["rules"].is_array())throw Error("Expected a rule array.");
            for(auto& rule:doc["rules"]){
                auto label=pack;
                try{
                    label+=":"+rule.value("name","Rule");
                    if(!pack.empty())seen.insert(label);
                    if(!pack.empty()&&off.contains(label))continue;
                    if(!rule.value("enabled",true)&&(pack.empty()||!on.contains(label)))continue;
                    auto cond=filters(rule);
                    assign(std::clamp(rule.value("priority",0),0,39),cond,rule.at("presets"));
                }catch(const std::exception& e){plan.notes.push_back("Rule "+safeLabel(label)+": "+e.what());}
            }
        };
        if(fs::exists(dir)){
            if(fs::is_symlink(dir))throw Error("Linked rule folders are unsupported.");
            std::vector<fs::path> paths;
            for(auto& f:fs::directory_iterator(dir))if(lower(f.path().extension().string())==".json")paths.push_back(f.path());
            std::ranges::sort(paths);
            for(auto& f:paths)apply(json(f),f.filename().string());
        }
        for(auto& id:on)if(!seen.contains(id))plan.notes.push_back("Missing enabled pack rule: "+safeLabel(id));
        apply(user,"");
    }
    void blend(int rank,int region,std::string lo,std::string hi,const Names& cond,const std::string& name,int steps,ShapeMapping mapping={}){
        if(lo.empty()&&hi.empty())return;
        if((!lo.empty()&&!names.contains({region,lo}))||(!hi.empty()&&!names.contains({region,hi}))){
            plan.notes.push_back(name+" / missing "+std::string(regionNames[region])+" endpoint");return;
        }
        if(lo==hi&&!steps){add(rank,region,names.at({region,lo}),cond);return;}
        Preset p{region,name};p.steps=steps;p.mapping=std::move(mapping);
        for(int w=0;w<2;++w){
            auto& src=w?hi:lo;
            if(!src.empty())for(auto& [group,edits]:source.at({region,src}).changes)
                for(auto& [field,pair]:edits)p.changes[group][field][w]=pair[w];
        }
        add(rank,region,emit(p),cond);
    }
    void shape(Ini ini){
        auto& opts=ini["shape"];
        if(!flag(opts,"enabled",false))return;
        bool player=flag(opts,"player",true),npc=flag(opts,"npcs",true);
        if(!player&&!npc)return;
        plan.notes.push_back("Shape uses visible skin geometry for manual ranges and the active population for automatic ranges. Scan and collision settings follow Kinetic Rig.");
        for(auto& [key,d]:ini)if(key.starts_with("zone."))try{
            if(!flag(d,"enabled",false)||!flag(d,"cbpc",true))continue;
            auto zone=key.substr(5);
            auto sourceZone=zone=="thighs"?"legs":zone=="schlong"?"genitals":zone;
            auto region=slot(get(d,"region",sourceZone));
            ShapeMapping mapping;
            mapping.source=slot(sourceZone);
            mapping.worn=flag(opts,"measureworn",false);
            mapping.force=flag(opts,"forcefallback",false);
            mapping.threshold=number(get(opts,"zonethreshold","0.3"));
            if(!flag(d,"autothresholds",true)){
                mapping.minimum=number(get(d,"smallat"));mapping.maximum=number(get(d,"largeat"));
                if(!mapping.manual())throw Error("SmallAt must be below LargeAt");
            }
            if(!mapping.valid())throw Error("invalid shape source or threshold");
            for(auto& [model,row]:ini["fallback"]){
                auto v=split(row,',');
                if(v.size()!=5)throw Error("expected five fallback sizes for "+safeLabel(model));
                auto size=number(v[mapping.source]);
                if(size!=-1&&!mapping.add(model,size))throw Error("invalid or duplicate fallback for "+safeLabel(model));
            }
            auto steps=int(number(get(d,"steps","0")));
            if(!steps)steps=int(number(get(opts,"steps","10")));
            blend(-60,region,lower(get(d,"small")),lower(get(d,"large")),
                {player&&npc?"Actor:*":player?"Actor:Player":"Actor:NPC"},key,std::clamp(steps,1,50),std::move(mapping));
        }catch(const std::exception& e){plan.notes.push_back(key+": "+e.what());}
    }
    void scene(Ini ini){
        auto& d=ini["scenes"];
        if(flag(d,"enabled",false)){
            auto mode=lower(get(d,"mode","cbpc"));
            if(mode=="cbpc"||mode=="keepcbpc"){
                for(auto& [key,value]:ini["scenes.presets"])if(!value.empty())try{
                    auto i=slot(key);
                    blend(120,i,lower(value),lower(value),{flag(d,"playerscenesonly",false)?"Scene:Player":"Scene:OStim"},"Scene",0);
                }catch(const std::exception& e){plan.notes.push_back("Scene / "+std::string(e.what()));}
            }else if(mode!="nothing")plan.notes.push_back("Scene engine switching excluded.");
        }
        plan.notes.push_back("GT, Ultra and external engine controls excluded. Scene presets require OStim actor membership.");
    }
    void distribute(Ini ini){
        if(!flag(ini["distribute"],"enabled",true))return;
        int offset=flag(ini["distribute"],"overrules",true)?40:-40;
        for(auto& [section,d]:ini){
            if(!section.starts_with("group")||!flag(d,"enabled",true))continue;
            try{
                Json filter=Json::object();
                auto who=lower(get(d,"who"));
                if(who=="player")filter["player"]=true;
                else if(!flag(d,"includeplayer",false))filter["player"]=false;
                auto sex=lower(get(d,"sex"));
                if(who=="females"||who=="males"){
                    auto required=who.substr(0,who.size()-1);
                    if(!sex.empty()&&sex!="any"&&sex!=required)throw Error("conflicting sex filters");
                    sex=required;
                }else if(who=="named")filter["unique"]=true;
                else if(who=="followers")filter["follower"]=true;
                else if(who=="race"){
                    if(get(d,"races").empty())throw Error("missing race");
                }else if(who!="everyone"&&who!="player"&&who!="custom")throw Error("unknown group");
                filter["sex"]=sex;
                filter["futa"]=get(d,"futa","any");
                for(auto key:{"races","factions","keywords"})filter[key]=split(get(d,key),',');
                auto cond=filters(filter);
                int rank=offset+std::clamp(int(number(get(d,"priority","0"))),0,39);
                for(auto& [key,v]:d)if(key.starts_with("region.")){
                    auto i=slot(key.substr(7));
                    auto bar=v.find('|');
                    if(bar==v.npos)throw Error("missing weight endpoints");
                    auto lo=lower(trim(v.substr(0,bar))),hi=lower(trim(v.substr(bar+1)));
                    auto mode=lower(get(d,"blend","weight"));
                    if(mode!="weight"&&mode!="body")throw Error("unknown blend type");
                    blend(rank,i,lo,hi,cond,section+"-"+mode,mode=="body"?10:0);
                }
            }catch(const std::exception& e){plan.notes.push_back(section+": "+e.what());}
        }
    }
};
void write(const fs::path& file,const std::string& text){
    std::ofstream out(file,std::ios::binary|std::ios::noreplace);
    if(!out)throw Error("Cannot create "+file.filename().string());
    out<<text;out.close();
    if(!out)throw Error("Cannot finish "+file.filename().string());
}
void directory(const fs::path& path){
    if(fs::is_symlink(path))throw Error("Linked output folders are unsupported.");
    fs::create_directories(path);
}
} // namespace

Plan scan(const fs::path& input){
    if(fs::is_symlink(input)||fs::is_symlink(input.parent_path()))throw Error("Linked import folders are unsupported.");
    Catalog data;
    auto defaults=input.parent_path().parent_path()/"Migration"/"Stock.txt";
    if(fs::is_symlink(defaults.parent_path()))throw Error("Linked stock folder.");
    data.stock(defaults);
    data.presets(input/"Presets");
    data.presets(input/"UserPresets");
    if(data.source.empty())throw Error("No presets found. Check Migration/Stock.txt or Import/NBCPP/Presets.");
    for(auto& [id,p]:data.source)data.names[id]=data.emit(p);
    auto& plan=data.plan;
    if(!fs::exists(input/"ManagedNPCs.json")&&!fs::exists(input/"UserRules.json")&&
       !fs::exists(input/"DistributeActive.ini")&&!fs::exists(input/"Rules")&&
       !fs::exists(input/"Shape.ini")&&!fs::exists(input/"Integrations.ini")&&!fs::exists(input/"EngineOverrides.ini"))
        plan.notes.push_back("No saved assignments found. Check the import folder if expected.");
    Ini settings;
    if(fs::exists(input/"Settings.ini"))settings=parse(data.read(input/"Settings.ini"));
    if(flag(settings["rules"],"enabled",true))data.rules(input/"Rules",data.json(input/"UserRules.json"));
    else plan.notes.push_back("Source rules disabled in Settings.ini.");
    if(fs::exists(input/"DistributeActive.ini"))data.distribute(parse(data.read(input/"DistributeActive.ini")));
    data.managed(data.json(input/"ManagedNPCs.json"));
    if(fs::exists(input/"Shape.ini"))data.shape(parse(data.read(input/"Shape.ini")));
    if(fs::exists(input/"Integrations.ini"))data.scene(parse(data.read(input/"Integrations.ini")));
    if(fs::exists(input/"EngineOverrides.ini"))data.engines(parse(data.read(input/"EngineOverrides.ini")));
    if(fs::exists(input/"Reset.ini"))try{data.recovery(parse(data.read(input/"Reset.ini")));}
        catch(const Error& e){plan.notes.push_back("Reset.ini skipped: "+std::string(e.what()));}
    if(fs::exists(input/"DistributeBody.ini"))plan.notes.push_back("Excluded runtime settings: DistributeBody.ini");
    for(auto& [rank,line]:data.rows)plan.rules+=line;
    plan.rows=int(data.rows.size());
    plan.summary=std::format("{} presets / {} regional rows / {} notes",plan.files.size(),plan.rows,plan.notes.size());
    return std::move(data.plan);
}

std::string publishRecovery(const fs::path& root,const Plan& plan){
    maintenance::Config check;
    if(!check.readRecovery(plan.recovery))throw Error("No valid recovery rules to import.");
    auto dir=root/"Assignments"/"Imported";
    for(auto& path:{root,dir.parent_path(),dir})directory(path);
    for(int id=1;id<=999;++id){
        auto name=std::format("Reset-{:03}.ini",id);
        if(fs::exists(dir/name))continue;
        write(dir/name,plan.recovery);return name;
    }
    throw Error("No unused recovery file.");
}
std::string publish(const fs::path& root,const Plan& plan,bool assignments){
    if(plan.files.empty()||(assignments&&!plan.rows))throw Error("Nothing selected for migration.");
    auto presets=root/"Presets"/"Imported",rules=root/"Assignments"/"Imported";
    for(auto& dir:{root,presets.parent_path(),presets,rules.parent_path(),rules})directory(dir);
    for(int id=1;id<=999;++id){
        auto name=std::format("Regions-{:03}",id);
        auto target=presets/name,rulePath=rules/(name+".ini");
        if(fs::exists(rulePath)||!fs::create_directory(target))continue;
        for(auto& [file,data]:plan.files){
            if(file.empty()||file.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")!=file.npos||
               !file.ends_with(".ini"))throw Error("Invalid preset output name.");
            write(target/file,data);
        }
        std::string report=plan.summary+"\nSMP parameters excluded. Resolved against native rig settings.\n";
        for(auto& line:plan.notes)report+=line+"\n";
        write(target/"Import-report.txt",report);
        if(assignments){
            auto text=plan.rules;
            for(size_t i=0;(i=text.find("Imported/@SET@/",i))!=text.npos;i+=name.size()+10)
                text.replace(i+9,5,name);
            write(rulePath,text);
        }
        return name;
    }
    throw Error("No unused import folder.");
}
} // namespace kr::migration

