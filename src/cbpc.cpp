#include "cbpc.hpp"
#include <charconv>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace kr::cbpc {
namespace fs=std::filesystem;
namespace {
using Pair=std::array<float,2>; // Kinetic Rig order: weight 0, then 100
using Fields=std::map<std::string,Pair>;
struct Mapping {std::string node,alias,scope;};

std::string trim(std::string s){
    auto i=s.find_first_not_of(" \t\r\n");
    return i==s.npos?"":s.substr(i,s.find_last_not_of(" \t\r\n")-i+1);
}
bool number(const std::string& token,float& out){
    auto end=token.data()+token.size();
    auto [p,ec]=std::from_chars(token.data()+token.starts_with('+'),end,out);
    return ec==std::errc()&&p==end&&std::isfinite(out)&&std::abs(out)<=10000;
}
bool supported(const std::string& field){
    static const auto keys=[]{
        std::set<std::string> result{"gravitybias","gravitycorrection","amplitude"};
        for(std::string a:{"","x","y","z"}){
            result.insert("linear"+a);
            result.insert("rotational"+a);
            for(std::string suffix:{"","rot"}){
                result.insert("timetick"+suffix);
                result.insert("timestep"+suffix);
                result.insert(a+"maxoffset"+suffix);
                result.insert(a+"minoffset"+suffix);
                for(std::string key:{"stiffness","stiffness2","damping"})
                    if(!a.empty()||suffix.empty())result.insert(key+a+suffix);
            }
            if(!a.empty())for(std::string b:{"x","y","z"})
                if(a!=b)result.insert("linear"+a+"spreadforce"+b);
        }
        return result;
    }();
    return keys.contains(field);
}
// Input never provides a group name or an INI directive. Only explicit
// ConfigMap entries for recognizable secondary nodes may introduce a node.
std::string category(const std::string& node){
    if(node.empty()||node.size()>100||node.find_first_of(",;#=|?*\r\n")!=node.npos||
       std::ranges::any_of(node,[](unsigned char c){return c<32||c>=127;}))return {};
    auto key=lower(node);
    // Equipment Physics uses XPMSSE placement helpers, never the actual
    // weapon, hand, or animation bones. Only accept compact MOV names.
    if(key.starts_with("mov ")){
        if(key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789",4)!=key.npos)return {};
        for(auto stem:{"mov weaponaxe","mov weaponback","mov weaponbow","mov weaponcrossbow",
                       "mov weapondagger","mov weaponmace","mov weaponstaff","mov weaponsword",
                       "mov quiver","mov bolt","mov shieldback"})
            if(key.starts_with(stem)&&key.size()>std::string_view(stem).size())return "Equipment";
        return {};
    }
    for(auto word:{"[head]","[root]","[pelv]","spine","clavicle","skeleton","breast","genital","camera","weapon","[neck]"})
        if(key.contains(word))return {};
    for(auto word:{"hair","braid","ponytail","pigtail","twintail","bangs","fringe","tress","wig","locks"})
        if(key.contains(word))return "Hair";
    for(auto word:{"skirt","cloth","cape","cloak","dress","sleeve","ribbon","scarf","coat","tassel",
                   "earring","piercing","necklace","pendant","chain","charm","jewel","amulet","accessory",
                   "belt","pouch","satchel","strap","sash","veil","bowtie","apron","ruffle","pauldron",
                   "ear ring","bracelet","ornament","brooch","bangle","pendulum","choker","lantern",
                   "jacket","hood","cuff","gown","loincloth","robe","mantle","tabard","drape","backpack"})
        if(key.contains(word))return "Gear";
    return {};
}

// A damped oscillator approximation, calibrated around the existing 3BA
// response table. CBPC tick units do not directly specify hertz or damping.
std::string convert(const Fields& fields,bool extra,bool mirror,bool equipment=false){
    auto has=[&](std::string stem){
        return fields.contains(stem)||fields.contains(stem+"x")||fields.contains(stem+"y")||fields.contains(stem+"z");
    };
    bool spring=has("stiffness"),angular=fields.contains("stiffnessxrot")||
        fields.contains("stiffnessyrot")||fields.contains("stiffnesszrot");
    if(!spring&&!angular&&!has("linear")&&!has("rotational")&&!has("damping")&&!fields.contains("amplitude"))return {};
    if(extra&&!spring&&!angular&&!has("linear")&&!has("rotational"))return {};
    std::string result;
    auto write=[&](std::string key,auto value,int width=1){
        result+=key+"=";
        for(int w=0;w<2;++w){
            if(w)result+=" | ";
            for(int i=0;i<width;++i){
                if(i)result+=",";
                result+=std::format("{:.6g}",value(w,std::string(1,"xyz"[i])));
            }
        }
        result+="\n";
    };
    auto read=[&](int w,std::string k,float fallback){
        auto it=fields.find(k);
        return it==fields.end()?fallback:it->second[w];
    };
    auto bounded=[](float x,float lo,float hi){return std::clamp(x,lo,hi);};
    for(bool rot:{false,true}){
        std::string suffix=rot?"rot":"";
        auto axis=[&](int w,std::string name,const std::string& a,float d){
            return read(w,name+a+suffix,read(w,name+a,read(w,name,d)));
        };
        auto rate=[&](int w){
            auto step=bounded(read(w,"timestep"+suffix,read(w,"timestep",.8f)),.1f,2.f);
            auto tick=bounded(read(w,"timetick"+suffix,read(w,"timetick",2.5f)),.5f,32.f);
            return 190.f*step/std::pow(tick,.44f);
        };
        auto stiffness=[&](int w,const std::string& a){return bounded(axis(w,"stiffness",a,.02f),.001f,1.f);};
        if(spring||(rot&&angular)){
            write(rot?"AngularHz":"FrequencyHz",[&](int w,auto a){
                auto hz=rate(w)*std::sqrt(stiffness(w,a))/6.2831853f;
                return equipment?bounded(hz*4.f,1.25f,7.f):bounded(hz,extra?1.25f:.7f,9.f);
            },3);
            write(rot?"AngularQuadratic":"Quadratic",[&](int w,auto a){
                auto k=rate(w)*.42f;
                return bounded(axis(w,"stiffness2",a,0)*k*k,0,400);
            },3);
            if(!extra)result+=rot?"AngularVelocityDrag=0.8\n":"Inertia=1\nDriveSmoothingMs=0\nVelocityDrag=0.75\n";
        }
        if(spring||has("damping")||(rot&&angular)){
            write(rot?"AngularDampingRatio":"DampingRatio",[&](int w,auto a){
                auto tick=bounded(read(w,"timetick"+suffix,read(w,"timetick",2.5f)),.5f,16.f);
                float d=axis(w,"damping",a,.04f);
                float ratio=d*std::sqrt(tick)/(2.f*std::sqrt(stiffness(w,a)));
                return equipment?bounded(ratio*.3f,.4f,1.25f):bounded(ratio,extra?.38f:.12f,1.6f);
            },3);
        }
        auto scale=rot?"rotational":"linear";
        if(has(scale)){
            const float cap=rot?(extra?.12f:.5f):(extra?1.f:2.5f);
            write(rot?"RotationGain":"LinearGain",[&](int w,auto a){
                return bounded(read(w,std::string(scale)+a,read(w,scale,0)), -cap,cap);
            },3);
            if(rot)result+=mirror?"MirrorYaw=1\n":"MirrorYaw=0\n";
        }
        if(extra&&rot)continue;
        for(bool high:{false,true}){
            std::string key=(high?"maxoffset":"minoffset")+suffix;
            if(!extra&&!fields.contains(key)&&!fields.contains("x"+key)&&!fields.contains("y"+key)&&!fields.contains("z"+key))continue;
            write(rot?(high?"MaxRotation":"MinRotation"):(high?"MaxOffset":"MinOffset"),[&](int w,auto a){
                float limit=extra?1.25f:rot?3.f:4.f;
                float d=read(w,key,read(w,"maxoffset"+suffix,limit));
                return (high?1.f:-1.f)*std::min(limit,std::abs(read(w,a+key,d)));
            },3);
        }
    }
    for(std::string a:{"x","y","z"}){
        auto key="linear"+a+"spreadforce";
        if(!fields.contains(key+"x")&&!fields.contains(key+"y")&&!fields.contains(key+"z"))continue;
        write("Spread"+a,[&](int w,auto b){
            return a==b?1.f:bounded(read(w,key+b,0),-1.f,1.f);
        },3);
    }
    if(fields.contains("amplitude"))
        write("Motion",[&](int w,auto){return bounded(read(w,"amplitude",1),0,extra?1.f:2.f);});
    // Preserve the user's weapon placement at rest. CBPC Equipment's large
    // gravity terms compensate one another in its own solver.
    if(!equipment&&fields.contains("gravitybias")){
        write("Sag",[&](int w,auto){
            auto k=read(w,"stiffnessz",read(w,"stiffness",.02f));
            return bounded(5*read(w,"gravitybias",0)/std::max(.001f,k),0,extra?.45f:2.f);
        });
        result+="SagScale=1\nAngularSagScale=1\n";
    }
    if(!equipment&&fields.contains("gravitycorrection")){
        write("SagTrim",[&](int w,auto){return bounded(-read(w,"gravitycorrection",0),-1.f,1.f);});
        result+="SagTrimRange=1\nAngularTrimRange=1\n";
    }
    if(extra){
        result+="Simulate=1\nInertia=0.55\n";
        if(!has("linear")&&has("rotational"))result+="LinearGain=0\n";
        if(!has("rotational"))result+="RotationGain=0\n";
    }
    return result;
}
}

Review scan(const fs::path& folder,bool isolated){
    Review review;
    std::map<std::string,fs::path> files;
    bool shape=false;
    if(!fs::is_directory(folder)||fs::is_symlink(folder))throw std::runtime_error("Missing or linked import folder. Copy the CBPC text files into SKSE/Plugins/KineticRig/Import.");
    for(auto& entry:fs::directory_iterator(folder)){
        auto utf=entry.path().filename().u8string();
        auto name=lower(std::string(utf.begin(),utf.end()));
        bool profile=name.starts_with("cbpcbounceinterpolationconfig_shape");
        if(!(name.starts_with("cbpconfig")||name.starts_with("cbpcmasterconfig")||(isolated&&profile))||
           !(name.ends_with(".txt")||name.ends_with(".ini"))||entry.is_symlink()||!entry.is_regular_file())continue;
        shape|=profile;
        files.emplace(name,entry.path());
        if(files.size()>256)throw std::runtime_error("Too many CBPC files. Use a smaller isolated set.");
    }
    if(files.empty())throw std::runtime_error("No CBPConfig or CBPCMasterConfig text files found. Keep the text files visible with cbp.dll disabled.");
    if(shape&&(files.size()>4||std::ranges::any_of(files,[](auto& f){return !f.first.starts_with("cbpcbounceinterpolationconfig_shape");})))
        throw std::runtime_error("Use only one Shape Physics file per region (up to four files) or one Unified profile in KineticRig/Import.");
    std::map<std::string,Fields> data;
    std::map<std::string,Mapping> mappings;
    size_t bytes=0,skipped=0,duplicates=0;
    for(auto& [name,path]:files){
        bool master=name.starts_with("cbpcmasterconfig"),active=false,conditioned=false;
        std::ifstream input(path);
        if(!input||fs::file_size(path)>1024*1024)throw std::runtime_error("Unreadable or oversized file: "+name);
        std::vector<std::string> lines;
        for(std::string s;std::getline(input,s);){
            bytes+=s.size()+1;
            if(bytes>4*1024*1024||s.size()>4096)throw std::runtime_error("CBPC input exceeds import limits.");
            if(s.starts_with("\xef\xbb\xbf"))s.erase(0,3);
            s=trim(s.substr(0,std::min(s.find_first_of("#;"),s.find("//"))));
            if(s.empty()||s=="<"||s==">")continue;
            if(lower(trim(s.substr(0,s.find('='))))=="conditions")conditioned=true;
            lines.push_back(s);
        }
        if(input.bad())throw std::runtime_error("Could not read "+name);
        if(conditioned){review.notes.push_back("Skipped conditional file "+name);++skipped;continue;}
        for(auto& line:lines){
            auto equal=line.find('=');
            if(master){
                if(line.front()=='['){active=lower(line)=="[configmap]";continue;}
                if(!active||equal==line.npos)continue;
                auto next=line.find('=',equal+1);
                auto node=trim(line.substr(0,equal));
                auto alias=lower(trim(line.substr(equal+1,next-equal-1)));
                auto cond=next==line.npos?"":lower(trim(line.substr(next+1)));
                if(node.empty()||alias.empty()||(!cond.empty()&&cond!="isfemale()"&&cond!="ismale()"&&cond!="not isfemale()"&&cond!="isplayer()")){
                    ++skipped;continue;
                }
                mappings[lower(node)]={node,alias,cond.empty()?"Any":cond=="isplayer()"?"Player":cond=="isfemale()"?"Female":"Male"};
                if(mappings.size()>2048)throw std::runtime_error("Too many ConfigMap nodes. Use a smaller set.");
                continue;
            }
            auto dot=line.find('.');
            if(dot==line.npos||dot==0)continue;
            auto alias=lower(trim(line.substr(0,dot)));
            auto tail=line.substr(dot+1);
            std::replace(tail.begin(),tail.end(),'=',' ');
            std::istringstream in(tail);
            std::string field,high,low,other;
            Pair value{};
            if(!(in>>field)||!supported(lower(field)))continue;
            if(!(in>>high)||!number(high,value[1])||
               ((in>>low)&&(!number(low,value[0])||(in>>other))))
                throw std::runtime_error("Invalid CBPC value in "+name+" for "+alias+"."+field);
            if(low.empty())value[0]=value[1];
            auto& fields=data[alias];
            if(data.size()>2048)throw std::runtime_error("Too many CBPC groups. Use a smaller set.");
            if(!fields.insert_or_assign(lower(field),value).second){
                if(shape)throw std::runtime_error("Overlapping Shape Physics values. Choose one profile per region.");
                ++duplicates;
            }
        }
    }
    // Paired groups share one response. Prefer left when both sides exist.
    auto add=[&](std::string group,std::initializer_list<const char*> nodes,
                 std::initializer_list<const char*> defaults,bool mirror=true){
        std::vector<std::string> options;
        for(auto node:nodes)if(auto it=mappings.find(node);it!=mappings.end())options.push_back(it->second.alias);
        for(auto alias:defaults)options.emplace_back(alias);
        for(auto& alias:options){
            auto it=data.find(alias);if(it==data.end())continue;
            auto text=convert(it->second,false,mirror);
            if(text.empty())continue;
            review.body.push_back({group+" / "+alias,"[Tune "+group+"]\n"+text,true});
            return;
        }
    };
    add("Chest.Single",{"npc l breast","npc r breast"},{"lbreast","rbreast","breast"});
    add("Chest.Base",{"l breast01","r breast01"},{"extrabreast1l","extrabreast1r","extrabreast1","breast"});
    add("Chest.Center",{"l breast02","r breast02"},{"extrabreast2l","extrabreast2r","extrabreast2","breast"});
    add("Chest.Tip",{"l breast03","r breast03"},{"extrabreast3l","extrabreast3r","extrabreast3","breast"});
    add("Hips",{"npc l butt","npc r butt"},{"lbutt","rbutt","butt"});
    add("Abdomen",{"npc belly","hdt belly"},{"belly","hdtbelly"},false);
    add("Legs.Thigh",{"npc l frontthigh","npc r frontthigh","npc l rearthigh","npc r rearthigh"},
        {"lfrontthigh","rfrontthigh","lrearthigh","rrearthigh","thigh"});
    add("Legs.Calf",{"npc l rearcalf [lrclf]","npc r rearcalf [rrclf]"},{"lrearcalf","rrearcalf","calf"});
    for(auto& [key,m]:mappings){
        auto type=category(m.node);
        if(type.empty())continue;
        auto it=data.find(m.alias);
        auto text=it==data.end()?"":convert(it->second,true,false,type=="Equipment");
        if(text.empty()){review.notes.push_back("No usable motion for "+m.node);++skipped;continue;}
        review.attachments.push_back({type+" / "+m.node+(m.scope=="Player"?" (player)":""),
            "[Group Attachment."+type+"."+m.scope+"]\nNodes="+m.node+"\n"+text});
    }
    if(review.attachments.empty()&&review.body.empty())
        throw std::runtime_error("No supported motion. Attachments need named [ConfigMap] nodes and matching CBPConfig values. Conditional files, SOS and collision-only settings are skipped.");
    review.summary=std::format("{} files, {} body groups, {} attachments\n{} conditional/unusable entries skipped, {} duplicate values",files.size(),review.body.size(),review.attachments.size(),skipped,duplicates);
    if(shape)review.summary+="\nShape Physics snapshot. No live CBPC switching.";
    for(auto& [key,path]:files)review.notes.push_back("Input "+key);
    return review;
}

std::string save(const fs::path& root,const std::vector<Part>& parts,bool attachments){
    auto dir=attachments?root/"Attachments":root/"Presets"/"Imported";
    if(fs::is_symlink(root)||fs::is_symlink(dir.parent_path())||fs::is_symlink(dir))
        throw std::runtime_error("Cannot save into a linked folder.");
    std::string text="; CBPC approximation. Original settings are unchanged.\n[Profile]\nFormat=1\nPriority=38\n";
    int count=0;
    for(auto& part:parts)if(part.selected){text+="\n"+part.section;++count;}
    if(!count||count>64)throw std::runtime_error("Choose between 1 and 64 entries.");
    fs::create_directories(dir);
    for(int n=1;n<=9999;++n){
        auto file=std::format("{}CBPC-{:03}.ini",attachments?"80-":"",n);
        auto path=dir/file;
        if(fs::exists(path))continue;
        std::ofstream out(path,std::ios::out|std::ios::noreplace);
        if(!out)throw std::runtime_error("Cannot create imported INI. Check permissions.");
        out<<text;out.close();
        if(!out){
            std::error_code ec;fs::remove(path,ec);
            throw std::runtime_error("Cannot finish imported INI.");
        }
        return attachments?file:"Imported/"+file;
    }
    throw std::runtime_error("All CBPC import names are in use.");
}

void Attachments::load(const fs::path& root,const std::string& name){
    if(name.empty()){*this={};return;}
    if(name.size()<15||name.size()>16||!name.starts_with("80-CBPC-")||!name.ends_with(".ini")||
       name.find_first_not_of("0123456789",8)!=name.size()-4||fs::is_symlink(root/"Attachments"))
        throw std::runtime_error("Invalid attachment filename.");
    Library next;
    next.loadRigs(root/"Attachments",false,name);
    if(!next.warnings.empty()||next.profiles.size()!=1)throw std::runtime_error("Cannot read Attachments/"+name);
    auto& sections=next.profiles.front().sections;
    if(sections.size()>64)throw std::runtime_error("Too many attachment nodes.");
    for(auto& s:sections){
        auto type=s.nodes.size()==1?lower(category(s.nodes.front())):"";
        if(type.empty()||s.tune||!(s.pattern=="attachment."+type+".any"||s.pattern=="attachment."+type+".female"||
           s.pattern=="attachment."+type+".male"||s.pattern=="attachment."+type+".player"))throw std::runtime_error("Invalid attachment group.");
    }
    library=std::move(next);file=name;
}
std::vector<Rule> Attachments::bind(ActorInfo actor,bool dynamicHair)const{
    if(file.empty())return {};
    actor.motionOff=false;
    auto result=library.bind(actor,{});
    std::erase_if(result,[&](const Rule& r){
        return !r.moving||r.source||r.affected||(dynamicHair&&r.profile.starts_with("attachment.hair."))||
            (!actor.player&&r.profile.ends_with(".player"))||r.profile.ends_with(actor.female?".male":".female");
    });
    return result;
}
}
