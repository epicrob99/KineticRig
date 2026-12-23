#include "assignments.hpp"
#include <charconv>
#include <format>
#include <fstream>
#include <sstream>

namespace kr {
namespace {
std::string strip(std::string s){
    auto start=s.find_first_not_of(" \r\n\t");
    return start==s.npos?"":s.substr(start,s.find_last_not_of(" \r\n\t")-start+1);
}
bool parseForm(std::string text,FormToken& key){
    if(auto colon=text.find(':');colon!=text.npos){
        auto kind=lower(strip(text.substr(0,colon)));
        if(kind=="ref")key.expected=Target::reference;
        else if(kind=="base"||kind=="npc")key.expected=Target::base;
        else if(kind=="class")key.expected=Target::npcClass;
        else if(kind=="faction")key.expected=Target::faction;
        else if(kind=="armor")key.expected=Target::armor;
        else if(kind=="raceid")key.expected=Target::race;
        else if(kind=="keyword")key.expected=Target::keyword;
        else return false;
        text=strip(text.substr(colon+1));
    }
    if(auto tilde=text.find('~');tilde!=text.npos){
        key.plugin=strip(text.substr(tilde+1));
        auto ext=lower(key.plugin);
        if(key.plugin.find_first_of("~:/\\|")!=text.npos||
           !(ext.ends_with(".esp")||ext.ends_with(".esm")||ext.ends_with(".esl")))return false;
        text=strip(text.substr(0,tilde));
    }
    if(text.starts_with("0x")||text.starts_with("0X"))text.erase(0,2);
    else if(key.plugin.empty()&&!(text.size()==8&&text.find_first_not_of("0123456789abcdefABCDEF")==text.npos)){
        if(text.empty()||text.find_first_of("#~: \t*?")!=text.npos)return false;
        key.editor=text;return true;
    }
    if(text.empty()||text.size()>8)return false;
    auto end=text.data()+text.size();
    auto [last,ec]=std::from_chars(text.data(),end,key.id,16);
    return ec==std::errc{}&&last==end&&key.id!=0;
}
}

void Assignments::load(const std::filesystem::path& dir,Library& lib,const ResolveForm& resolve,const std::string& only,const std::string& skip){
    *this={};
    if(!std::filesystem::is_directory(dir)){
        if(!only.empty())lib.warnings.push_back(only+" could not be found");
        return;
    }
    std::vector<std::filesystem::path> paths;
    for(std::filesystem::recursive_directory_iterator it(dir,std::filesystem::directory_options::skip_permission_denied),end;it!=end;++it){
        if(only.empty()||it->is_symlink())it.disable_recursion_pending();
        if(it->is_symlink()||!it->is_regular_file()||lower(it->path().extension().string())!=".ini")continue;
        auto name=lower(it->path().lexically_relative(dir).generic_string());
        if((only.empty()||name==lower(only))&&name!=lower(skip))paths.push_back(it->path());
    }
    if(!only.empty()&&paths.empty()){lib.warnings.push_back(only+" could not be found");return;}
    std::ranges::sort(paths,{},[&](auto& p){
        auto path=p.lexically_relative(dir).generic_string();
        return std::pair{lower(path),path};
    });
    if(only.empty()&&!lib.regionalFile.empty()){
        const auto& f=lib.regionalFile;
        auto path=dir/"Imported"/f;
        if(f.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")!=f.npos||
           !f.ends_with(".ini")||std::filesystem::is_symlink(dir/"Imported")||
           std::filesystem::is_symlink(path)||!std::filesystem::is_regular_file(path))
            lib.warnings.push_back("Imported regional assignments unavailable: "+f);
        else paths.insert(paths.begin(),path);
    }
    std::set<std::string> names{"default"};
    std::map<std::string,std::string> aliases;
    auto alias=[&](const std::string& key,const std::string& path){
        auto [it,added]=aliases.emplace(key,path);
        if(!added&&it->second!=path)it->second.clear();
    };
    for(auto& rig:lib.profiles){
        auto i=rig.when.find("preset");
        if(i==rig.when.end())continue;
        auto& key=i->second;
        names.insert(key);
        if(key==lower(rig.name)){
            auto leaf=key.substr(key.find_last_of('/')+1);
            alias(leaf,key);
            alias(leaf.substr(0,leaf.size()-4),key); // Legacy short names.
        }else alias("rigs/"+lower(rig.name),key);
    }
    // Resolve only indexed entries. Assignment strings are never opened as files.
    auto resolvePreset=[&](std::string& name){
        if(name=="default"||name=="individual"||name=="off"||name=="auto")return;
        std::replace(name.begin(),name.end(),'\\','/');
        for(std::string prefix:{"data/skse/plugins/kineticrig/presets/","kineticrig/presets/","presets/"}){
            if(name.starts_with(prefix)){name.erase(0,prefix.size());break;}
        }
        if(names.contains(name)){
            // A root-level preset has precedence over a same-named nested alias.
            if(auto i=aliases.find(name);i!=aliases.end()&&i->second.empty()){
                auto note="ambiguous short name "+name+" | winner "+name+" (exact relative path)";
                if(std::ranges::find(conflicts,note)==conflicts.end())conflicts.push_back(note);
            }
            return;
        }
        if(name.starts_with("3ba/")&&names.contains("motion/"+name.substr(4))){
            name="motion/"+name.substr(4);return;
        }
        if(auto it=aliases.find(name);it!=aliases.end()){
            if(!it->second.empty())name=it->second;
            else {
                auto note="ambiguous preset "+name+" | no winner, use a relative path:";
                for(auto& path:names){
                    auto leaf=path.substr(path.find_last_of('/')+1);
                    if(leaf==name||leaf==name+".ini")note+=" "+path;
                }
                name=std::move(note);
            }
        }
    };

    auto action=[&](const std::string& name){
        return name=="off"||name=="individual"||names.contains(name);
    };
    auto tier=[](const std::string& name){
        auto it=std::ranges::find(armorNames,name);
        return int(it-armorNames.begin());
    };
    std::map<std::string,std::vector<ResolvedForm>> groups;
    // Keep all contenders until parsing finishes so even a three-way
    // override reports the final winner, not an intermediate value.
    std::map<std::string,std::vector<size_t>> targetsByKey;
    bool hasRule=false;
    for(auto& path:paths){
        auto relative=path.lexically_relative(dir).generic_string();
        std::ifstream input(path);
        size_t line=0;
        auto warn=[&](std::string reason){
            lib.warnings.push_back(relative+" line "+std::to_string(line)+" "+reason);
        };
        if(!input){warn("cannot open assignments");continue;}
        for(std::string raw;std::getline(input,raw);){
            ++line;
            if(raw.starts_with("\xef\xbb\xbf"))raw.erase(0,3);
            raw=strip(raw.substr(0,raw.find(';')));
            if(raw.empty()||raw.front()=='#')continue;
            auto eq=raw.find('='),bar=raw.find('|');
            if(eq==raw.npos||bar==raw.npos||eq>=bar||raw.find('|',bar+1)!=raw.npos){
                warn("expected operation = name | values");continue;
            }
            auto op=lower(strip(raw.substr(0,eq)));
            auto name=lower(strip(raw.substr(eq+1,bar-eq-1)));
            if(raw.back()==','){warn("missing value after comma");continue;}
            auto source=[&](){
                sources.push_back(relative+" line "+std::to_string(line)+" ["+raw+"]");
                return sources.size()-1;
            };
            if(op=="when"||op.starts_with("region.")||op.starts_with("engine.")){
                bool engine=op.starts_with("engine.");
                if(!engine)resolvePreset(name);
                if(!engine&&!action(name)){warn("unknown output preset "+name);continue;}
                Condition c;c.output=name;
                if(engine){
                    auto driver=std::ranges::find(driverNames,name);
                    if(driver==driverNames.end()){warn("invalid regional engine "+name);continue;}
                    c.engine=Driver(driver-driverNames.begin());
                }
                if(op!="when"){
                    auto it=std::ranges::find(regionNames,op.substr(7));
                    if(it==regionNames.end()||(!engine&&(name=="off"||name=="individual"))){warn("invalid regional assignment");continue;}
                    c.region=int(it-regionNames.begin());
                }
                std::istringstream fields(raw.substr(bar+1));
                bool valid=true;
                for(std::string field;std::getline(fields,field,',');){
                    auto pos=field.find(':');
                    if(pos==field.npos){valid=false;break;}
                    auto key=lower(strip(field.substr(0,pos))),value=lower(strip(field.substr(pos+1)));
                    if(key=="presettype")key="preset";
                    if(key=="armortype")key="armor";
                    if(key=="npc")key="base";
                    if(value.empty()||c.filter.when.contains(key)){valid=false;break;}
                    if(key=="ref"||key=="base"||key=="class"||key=="faction"||key=="raceid"||key=="item"||key=="keyword"){
                        FormToken token;
                        if(!parseForm((key=="item"?"armor":key)+field.substr(pos),token)){valid=false;break;}
                        auto result=resolve(token);
                        if(!result.id||result.type!=token.expected){warn("missing or wrong record type "+field);valid=false;break;}
                        if(key=="faction"){c.membership.push_back(result.id);continue;}
                        auto& id=key=="ref"?c.ref:key=="base"?c.base:key=="class"?c.job:key=="raceid"?c.race:key=="keyword"?c.keyword:c.item;
                        if(id){valid=false;break;}
                        id=result.id;
                        continue;
                    }
                    if(key=="preset"){
                        resolvePreset(value);
                        if(value=="default")value.clear();
                        else if(value!="off"&&!names.contains(value)){warn("unknown input preset "+value);valid=false;break;}
                    }else if(key=="minweight"||key=="maxweight"){
                        float w{};auto end=value.data()+value.size();
                        auto parsed=std::from_chars(value.data(),end,w);
                        valid=parsed.ec==std::errc{}&&parsed.ptr==end&&w>=0&&w<=100;
                    }else if(key=="morph")valid=value.size()<=150&&value.find_first_of("*?|;#")==value.npos;
                    else if(key=="morphmin"||key=="morphmax"){
                        float v{};auto end=value.data()+value.size();
                        auto parsed=std::from_chars(value.data(),end,v);
                        valid=parsed.ec==std::errc{}&&parsed.ptr==end&&std::isfinite(v)&&std::abs(v)<=10000;
                    }else if(key=="scene")valid=value=="ostim"||value=="player"||value=="none";
                    else if(key=="unique"||key=="follower")valid=value=="true"||value=="false";
                    else if(key=="racename")valid=value.find_first_of("*?")==value.npos;
                    else if(key=="armor")valid=tier(value)<int(armorNames.size());
                    else if(key=="coverage")valid=value=="revealing"||value=="covered";
                    else if(key=="sex")valid=value=="female"||value=="male";
                    else if(key=="actor")valid=value=="player"||value=="npc"||(c.region>=0&&value=="*");
                    else if(key!="body"&&key!="race"&&key!="raceplugin")valid=false;
                    if(!valid)break;
                    c.filter.when[key]=value;
                }
                auto& filter=c.filter.when;
                if((filter.contains("morphmin")||filter.contains("morphmax"))&&!filter.contains("morph"))valid=false;
                if(!valid||strip(raw.substr(bar+1)).empty()){warn("invalid When condition. Use Body:UBE, Armor:Clothes");continue;}
                if(c.keyword)keywordIDs.insert(c.keyword);
                if(filter.contains("morph"))morphNames.insert(filter.at("morph"));
                if(filter.contains("scene"))scenes=true;
                hasRule=true;
                c.order=source();
                auto members=c.membership;
                std::ranges::sort(members);
                auto selector=std::format("When {:08X}/{:08X}/{:08X}/{:08X}",c.ref,c.base,c.job,c.item);
                if(c.region>=0)selector+=std::format(" region:{} race:{}",regionNames[c.region],c.race);
                if(engine)selector+=" engine";
                if(c.keyword)selector+=std::format(" keyword:{}",c.keyword);
                for(auto id:members)selector+=std::format(" faction:{:08X}",id);
                for(auto& [k,v]:c.filter.when)selector+=" "+k+"="+v;
                targetsByKey[selector].push_back(c.order);
                conditions.push_back(std::move(c));
                continue;
            }
            if(op=="armorrule"){
                auto values=lower(raw.substr(bar+1));
                auto comma=values.find(',');
                auto category=tier(name);
                if(category==armorNames.size()||comma==values.npos){warn("expected armor type and covered, revealing actions");continue;}
                auto covered=strip(values.substr(0,comma)),revealing=strip(values.substr(comma+1));
                resolvePreset(covered);resolvePreset(revealing);
                if(!action(covered)||!action(revealing)){warn("unknown armor action for "+name);continue;}
                hasRule=true;
                tableSource[category]=source();
                targetsByKey["ArmorRule "+name].push_back(tableSource[category]);
                armor.table[category]={covered,revealing};
                continue;
            }
            bool equipment=op=="armortype"||op=="coverage"||op=="armorpreset";
            if(name.empty()||name.find_first_of("#?,:*=")!=name.npos||(!equipment&&op!="preset"&&op!="group")){
                warn("invalid operation or name");continue;
            }
            if(op=="armortype"&&(tier(name)==armorNames.size()||name=="none")){warn("invalid worn type "+name);continue;}
            if(op=="coverage"&&name!="revealing"&&name!="covered"){warn("invalid coverage "+name);continue;}
            if(op=="preset"||op=="armorpreset")resolvePreset(name);
            if(op=="armorpreset"&&!action(name)&&name!="auto"){warn("unknown armor preset "+name);continue;}
            if(op=="preset"&&!names.contains(name)){warn("unknown or ambiguous preset "+name);continue;}
            if(op=="group"&&groups.contains(name)){warn("duplicate group "+name+" | winner "+sources[targetsByKey["group "+name].front()]);continue;}
            std::vector<ResolvedForm> targets;
            std::istringstream tokens(raw.substr(bar+1));
            for(std::string text;std::getline(tokens,text,',');){
                text=strip(text);
                if(text.starts_with('#')){
                    auto group=groups.find(lower(strip(text.substr(1))));
                    if(group==groups.end()||op=="group"){warn("unknown or nested group "+text);continue;}
                    targets.insert(targets.end(),group->second.begin(),group->second.end());
                    continue;
                }
                FormToken key;
                if(!parseForm(text,key)){warn("invalid target "+text);continue;}
                if(key.expected==Target::keyword&&!key.editor.empty()){
                    // Late-distributed keywords may not exist at plugin load.
                    targets.push_back({Target::keyword,0,lower(key.editor)});continue;
                }
                auto resolved=resolve(key);
                if(!resolved.id||resolved.type==Target::automatic||
                   (key.expected!=Target::automatic&&key.expected!=resolved.type)){
                    warn("missing or wrong record type "+text);continue;
                }
                targets.push_back(resolved);
            }
            if(targets.empty()){warn("no usable targets for "+name);continue;}
            auto order=source();
            if(op=="group"){
                targetsByKey["group "+name].push_back(order);
                groups.emplace(name,std::move(targets));continue;
            }
            Entry value{order,name=="default"?"":name};
            for(auto& target:targets){
                auto record=[&]{
                    hasRule=true;
                    auto key=op+" "+(target.id?std::format("{:08X}",target.id):target.keyword);
                    auto& history=targetsByKey[key];
                    if(history.empty()||history.back()!=order)history.push_back(order);
                };
                if(equipment){
                    ArmorRules::Patch* patch=nullptr;
                    if(target.type==Target::armor)patch=&armor.items[target.id];
                    else if(target.type==Target::keyword)patch=target.id?
                        &armor.keywordIDs[target.id]:&armor.keywords[target.keyword];
                    else {warn("expected an armor record or keyword");continue;}
                    record();
                    if(op=="armortype")patch->type={order,ArmorTier(tier(name))};
                    else if(op=="coverage")patch->revealing={order,name=="revealing"};
                    else patch->preset={order,name};
                    continue;
                }
                switch(target.type){
                case Target::reference:record();references[target.id]=value;break;
                case Target::base:record();bases[target.id]=value;break;
                case Target::npcClass:record();classes[target.id]=value;break;
                case Target::faction:record();factions[target.id]=value;break;
                default:warn("expected an actor, class or faction");break;
                }
            }
        }
        if(input.bad())warn("cannot read assignments");
    }
    for(auto& [key,history]:targetsByKey)if(history.size()>1){
        std::string report=key;
        for(size_t i=0;i+1<history.size();++i)report+=" | "+sources[history[i]];
        conflicts.push_back(report+" | winner "+sources[history.back()]);
    }
    if(!only.empty()&&!hasRule)
        lib.warnings.push_back(only+" contains no active rules");
}

std::string Assignments::explain(const ActorInfo& final,const WornArmor& worn,uint32_t ref,uint32_t base,uint32_t job,
                                 const std::function<bool(uint32_t)>& member,const std::string& preview){
    if(!size()&&conditions.empty()&&preview.empty()&&!worn.presetOrder)return {};
    std::vector<size_t> actors,rows;
    select(ref,base,job,member,&actors);
    // Reproduce the input to When before applying any conditional redirect.
    // A successful preview replaces individual. A blocked preview does not.
    auto input=final;
    armor.apply(input,worn,final.individual);
    applyConditions(input,ref,base,job,member,&rows);
    auto table=tableSource.at(final.armor);
    auto& action=armor.table.at(final.armor)[size_t(final.revealing)];
    auto gear=worn.presetOrder&&worn.preset!="auto"?worn.presetOrder:table;
    if(gear==table&&(action.empty()||action=="individual"))gear=0;
    if(gear&&gear!=table&&worn.preset=="individual")gear=0;
    if(rows.size()+actors.size()+bool(gear)+!preview.empty()<2)return {};
    std::vector<std::string> candidates;
    for(auto i:rows)candidates.push_back(sources.at(i));
    if(gear)candidates.push_back(sources.at(gear));
    if(!preview.empty())candidates.push_back("player preview "+preview);
    for(auto i:actors)candidates.push_back(sources.at(i));
    auto result=final.motionOff?"Off":final.preset.empty()?"Default":final.preset;
    std::string text="winner "+candidates.front()+" => "+result;
    for(size_t i=1;i<candidates.size();++i)
        if(candidates[i]!=candidates.front())text+=" | over "+candidates[i];
    if(!text.contains(" | over ")||!reported.insert(text).second)return {};
    return std::format("actor {:08X} | {}",ref,text);
}
}
