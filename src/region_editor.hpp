#pragma once
#include "preset_menu.hpp"
#include "regional.hpp"
#include "personal.hpp"
#include <fstream>
#include <chrono>
#include <sstream>
#include <Windows.h>

namespace kr {
struct Distribution {
    int sex=0,body=0,armor=0,scene=0,unique=0,follower=0,coverage=0,low=0,high=100;
    char race[96]{},keyword[96]{},faction[96]{},morph[96]{},item[96]{},job[96]{};
    int morphLow=0,morphHigh=100;
    static inline constexpr const char* sexes[]={"Any","Female","Male"};
    static inline constexpr const char* bodies[]={"Any","3BA","UBE","BHUNP","HIMBO","Generic"};
    static inline constexpr const char* armorTypes[]={"Any","None","Clothes","Light","Medium","Heavy"};
    static inline constexpr const char* scenes[]={"Any","OStim","Player","None"};
    static inline constexpr const char* booleans[]={"Any","True","False"};
    static inline constexpr const char* covers[]={"Any","Revealing","Covered"};
    std::string selector()const{
        std::string s="Actor:NPC";
        auto add=[&](std::string key,std::string value){
            if(value.empty())return;
            if(value.find_first_of("=,;#|:*?\r\n")!=value.npos||value.starts_with(' ')||value.ends_with(' '))
                throw std::runtime_error("Invalid "+key+" value.");
            s+=", "+key+":"+value;
        };
        if(sex)add("Sex",sexes[sex]);
        if(body)add("Body",bodies[body]);
        if(armor)add("Armor",armorTypes[armor]);
        if(scene)add("Scene",scenes[scene]);
        if(unique)add("Unique",booleans[unique]);
        if(follower)add("Follower",booleans[follower]);
        if(coverage)add("Coverage",covers[coverage]);
        if(low>high||morphLow>morphHigh)throw std::runtime_error("Check range endpoints.");
        if(low)add("MinWeight",std::to_string(low));
        if(high!=100)add("MaxWeight",std::to_string(high));
        add("RaceName",race);add("Keyword",keyword);add("Faction",faction);add("Item",item);add("Class",job);
        if(*morph){
            add("Morph",morph);add("MorphMin",std::to_string(morphLow*.01));
            add("MorphMax",std::to_string(morphHigh*.01));
        }
        if(s=="Actor:NPC")throw std::runtime_error("Set a filter or choose All NPCs.");
        return s;
    }
    void draw(MenuPage& p){
        auto combo=[&](const char* label,int& n,auto& list){p.combo(label,&n,list,int(std::size(list)),7);};
        combo("Sex",sex,sexes);combo("Body",body,bodies);combo("Outfit type",armor,armorTypes);
        combo("Coverage",coverage,covers);combo("Unique",unique,booleans);
        combo("Follower",follower,booleans);combo("Scene",scene,scenes);
        if(p.slider){
            p.slider("Minimum weight",&low,0,high,"%d",0);
            p.slider("Maximum weight",&high,low,100,"%d",0);
        }
        if(p.inputText){
            p.print("Use editor IDs or 0x123~Example.esp for records. All filters must match.",nullptr);
            auto field=[&](const char* label,auto& value){p.inputText(label,value,sizeof(value),0,nullptr,nullptr);};
            field("Race name",race);field("Keyword",keyword);field("Faction",faction);
            field("Worn armor",item);field("Class",job);field("RaceMenu morph",morph);
            if(*morph&&p.slider){
                p.slider("Morph minimum",&morphLow,-300,morphHigh,"%d%%",0);
                p.slider("Morph maximum",&morphHigh,morphLow,300,"%d%%",0);
            }
        }
        if(p.small("Clear filters"))*this={};
    }
};
struct RegionEdit {
    std::string target,source;
    Personal::Key person{};
    bool local=false,preview=false,revert=false;
    int zone=0;
    int driver=0;
    bool remove=false;
    int motion=100,spring=100,damping=100,radius=100,contact=100,side=0;
    int axis[3]={100,100,100};
    int gravity=100,angular=100,angularDrag=100,rotation=100,clothes=100,light=100,heavy=100;
    int bySize=0,largeMotion=100,largeRadius=100,steps=10;
    std::string previous;
    static std::vector<RegionEdit> existing(const std::filesystem::path& root){
        auto file=root/"Assignments"/"zz-KineticRig-Editor.ini";
        std::vector<RegionEdit> edits;
        if(std::filesystem::is_symlink(file.parent_path())||std::filesystem::is_symlink(file))return edits;
        std::ifstream in(file);std::string line;
        if(!std::getline(in,line)||line!="; Kinetic Rig regional editor v1")return edits;
        while(std::getline(in,line)){
            auto sep=line.find(" = "),bar=line.find(" | ");
            if(!line.starts_with("Region.")||sep==line.npos||bar==line.npos||sep<7||bar<=sep+3)continue;
            auto i=std::ranges::find(regionNames,line.substr(7,sep-7));
            if(i==regionNames.end())continue;
            RegionEdit e;e.zone=int(i-regionNames.begin());e.target=line.substr(bar+3);
            e.source=lower(line.substr(sep+3,bar-sep-3));
            if(!e.source.starts_with("regional/")||e.target.empty())continue;
            e.previous=line;
            edits.push_back(std::move(e));
        }
        return edits;
    }
    std::string generate(const Library& lib)const{
        std::ostringstream out;
        out<<"[Profile]\nFormat=1\nPriority=85\n";
        if(driver)out<<"Engine="<<driverNames.at(driver==4?0:driver)<<"\n";
        if(bySize==2)out<<"ShapeSteps="<<std::clamp(steps,1,50)<<"\n";
        if(!source.empty()){
            auto file=findPreset(lib,source);
            if(!file||file->sections.empty())throw std::runtime_error("Choose a preset with regional tuning.");
            if(!bySize&&file->shapeSteps)out<<"ShapeSteps="<<file->shapeSteps<<"\n"<<file->mapping.text();
            for(auto& [k,v]:file->when)if(k!="preset")out<<k<<"="<<v<<"\n";
            bool tuned=false;
            std::set<std::string> groups;
            for(auto& rig:lib.profiles)if(!rig.selectable)
                for(auto& group:rig.sections)if(!group.tune&&regional::region(group.pattern)==zone)
                    groups.insert(group.pattern);
            for(auto& s:file->sections)if(s.tune){
                for(auto& group:groups)if(glob(s.pattern,group)){
                    out<<"\n[Tune "<<group<<"]\n";
                    for(auto& [key,value]:s.values)out<<key<<"="<<value<<"\n";
                    tuned=true;
                }
            }
            if(!tuned)throw std::runtime_error("This preset does not tune that region.");
        }
        // Restricted to the winning region by Library::bind, including copied
        // sections. New edits also stay scoped when previewed as a whole file.
        constexpr const char* groups[]={"Chest.*","Hips","Abdomen","Legs.*","Addon.*","Hands","PelvicContact"};
        auto tune=[&](const char* group){
            out<<"\n[Tune "<<group<<"]\n";
            auto mul=[&](std::string key,int value){
                out<<"Mul."<<(side==1?"L.":side==2?"R.":"")<<key<<"="<<std::clamp(value,0,250)*.01f<<"\n";
            };
            auto blend=[&](std::string key,int a,int b){
                out<<"Mul."<<(side==1?"L.":side==2?"R.":"")<<key<<"="<<std::clamp(a,0,250)*.01f
                   <<" | "<<std::clamp(b,0,250)*.01f<<"\n";
            };
            if(bySize)blend("motion",motion,largeMotion);
            else mul("motion",motion);
            if(gravity!=100)mul("gravity",gravity);
            if(clothes!=100)mul("clothes",clothes);
            if(light!=100)mul("light",light);
            if(heavy!=100)mul("heavy",heavy);
            if(contact!=100)mul("contact",contact);
            if(bySize)blend("radius",radius,largeRadius);
            else if(radius!=100)mul("radius",radius);
            for(int i=0;i<3;++i){
                char a="xyz"[i];
                if(axis[i]!=100)mul(std::string("gain")+a,axis[i]);
                if(spring!=100)mul(std::string("spring")+a,spring);
                if(damping!=100)mul(std::string("drag")+a,damping);
                if(angular!=100)mul(std::string("angular")+a,angular);
                if(angularDrag!=100)mul(std::string("angulardrag")+a,angularDrag);
                if(rotation!=100)mul(std::string("twist")+a,rotation);
            }
        };
        tune(groups[zone]);
        if(zone==5)tune("Forearms");
        return out.str();
    }
    std::string save(const std::filesystem::path& root,const Library& lib)const{
        namespace fs=std::filesystem;
        if(!lib.rulesFile.empty())throw std::runtime_error("Select automatic rules before editing.");
        if(zone<0||zone>=int(regionNames.size())||target.empty()||target.find_first_of(";\r\n|#=")!=target.npos)
            throw std::runtime_error("Select an eligible target.");
        auto dir=root/"Assignments",presets=root/"Presets"/"Regional";
        auto file=dir/"zz-KineticRig-Editor.ini",temp=dir/"zz-KineticRig-Editor.tmp";
        for(auto& p:{dir,presets.parent_path(),presets,file,temp})
            if(fs::is_symlink(p))throw std::runtime_error("Linked editor paths are unsupported.");
        fs::create_directories(dir);
        const std::string mark="; Kinetic Rig regional editor v1";
        std::vector<std::string> rows;
        auto prefix="Region."+std::string(regionNames[zone])+" = ";
        auto suffix=" | "+target;
        bool found=false;
        if(fs::exists(file)){
            std::ifstream in(file);std::string line;
            if(!std::getline(in,line)||line!=mark)throw std::runtime_error("Existing editor file not recognized.");
            while(std::getline(in,line)){
                if(line.empty())continue;
                if(line.starts_with(prefix)&&line.ends_with(suffix)){
                    if(!previous.empty()&&line!=previous)throw std::runtime_error("Rule changed. Reload presets first.");
                    found=true;
                }
                else rows.push_back(line);
            }
            if(in.bad())throw std::runtime_error("Failed to read the editor file.");
        }
        std::string name;
        if(!found&&!previous.empty())throw std::runtime_error("Rule no longer exists. Reload presets.");
        if(remove&&!found)return "No editor override for this region.";
        if(!remove){
            auto content=generate(lib);
            fs::create_directories(presets);
            for(int i=1;i<=9999;++i){
                auto leaf=std::format("{}-{:04}.ini",regionNames[zone],i);
                if(fs::exists(presets/leaf))continue;
                std::ofstream out(presets/leaf,std::ios::out|std::ios::noreplace);
                out<<content;out.close();
                if(!out)throw std::runtime_error("Could not write the regional preset.");
                name="Regional/"+leaf;
                break;
            }
            if(name.empty())throw std::runtime_error("Regional preset folder is full.");
            rows.push_back(prefix+name+suffix);
        }
        // Explicit actors win regardless of the order group edits were saved.
        auto rank=[](const std::string& line){
            if(line.contains(" | Ref:")||line.ends_with(" | Actor:Player"))return 2;
            if(line.ends_with(" | Actor:NPC"))return 0;
            return 1;
        };
        std::stable_sort(rows.begin(),rows.end(),[&](auto& a,auto& b){return rank(a)<rank(b);});
        if(fs::exists(file)){
            auto backup=root/"Backups";
            if(fs::is_symlink(backup))throw std::runtime_error("Linked backup directory.");
            fs::create_directories(backup);
            fs::copy_file(file,backup/std::format("Editor-{}.bak",std::chrono::system_clock::now().time_since_epoch().count()));
        }
        std::ofstream out(temp,std::ios::out|std::ios::noreplace);
        if(!out)throw std::runtime_error("Could not create editor staging file.");
        out<<mark<<"\n";
        for(auto& row:rows)out<<row<<"\n";
        out.close();
        if(!out||!MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            std::error_code ec;fs::remove(temp,ec);
            throw std::runtime_error("Could not publish editor assignments.");
        }
        return remove?"Removed regional override.":"Saved "+name+" for "+target;
    }
};
struct RegionEditor {
    RegionEdit edit;
    std::vector<RegionEdit> existing;
    std::vector<std::string> savedLabels;
    int savedIndex=0;
    void refreshRules(std::vector<RegionEdit> rules,const Personal& privateRules){
        existing=std::move(rules);
        savedIndex=0;
        for(auto& [k,value]:privateRules.saved){
            RegionEdit item;item.person=k;item.zone=k.zone;item.local=true;
            item.target=std::format("Save {:08X} / base {:08X}",k.ref,k.base);
            existing.push_back(item);
        }
        savedLabels.clear();
        for(auto& e:existing)savedLabels.push_back(std::string(regionNames.at(e.zone))+" / "+e.target);
    }
    Distribution filters;
    bool advanced=false;
    bool serialization=false;
    std::map<std::string,Personal::Key> ids;
    std::optional<RegionEdit> pending;
    std::string message;
    std::map<std::string,std::string> actors;
    int choice=0;
    bool open=false;
    bool draw(MenuPage& page,const PresetPicker& picker,const RegionalFSMP& selection={}){
        if(!open){
            if(page.small("Regional editor"))open=true;
            else return false;
        }
        if(page.small("Back to presets")){open=false;return true;}
        if(!message.empty())page.print(message.c_str(),nullptr);
        if(pending){page.print("Resume to finish saving.",nullptr);return true;}
        if(page.small("End regional preview")){pending=RegionEdit{};pending->revert=true;return true;}
        if(!savedLabels.empty()){
            std::vector<const char*> names;for(auto& label:savedLabels)names.push_back(label.c_str());
            page.combo("Saved editor assignments",&savedIndex,names.data(),int(names.size()),8);
            auto& rule=existing.at(savedIndex);
            if(!rule.local){
                page.print(rule.source.c_str(),nullptr);
                if(page.small("Copy saved tuning as starting preset")){
                    auto found=std::ranges::find_if(picker.paths,[&](auto& path){return lower(path)==rule.source;});
                    if(found!=picker.paths.end()){
                        choice=int(found-picker.paths.begin());
                        edit.zone=rule.zone;edit.source=rule.source;
                        message="Starting preset copied. Check target and adjustments below.";
                    }else message="Preset missing. Reload or restore its files.";
                }
            }
            if(page.small("Remove selected assignment")){pending=rule;pending->remove=true;return true;}
        }
        std::vector<std::pair<std::string,std::string>> targets={
            {"Actor:Player","Player"},{"Actor:NPC","All NPCs"},{"Actor:NPC, Sex:Female","Female NPCs"},
            {"Actor:NPC, Sex:Male","Male NPCs"},{"Actor:NPC, Follower:true","Current followers"},
            {"Actor:NPC, Body:HIMBO","HIMBO NPCs"},{"Scene:OStim","OStim participants"},{"custom","Custom NPC distribution"}};
        targets.insert(targets.end(),actors.begin(),actors.end());
        if(edit.target.empty())edit.target=targets.front().first;
        int target=-1;
        std::vector<const char*> labels;
        for(auto& [key,label]:targets){
            if(key==edit.target)target=int(labels.size());
            labels.push_back(label.c_str());
        }
        if(target<0){labels.push_back("Target unloaded - select again");target=int(targets.size());}
        if(page.combo("Apply to",&target,labels.data(),int(labels.size()),9)&&target>=0&&target<int(targets.size()))
            edit.target=targets[target].first;
        std::string appliedTarget=edit.target;
        bool individual=ids.contains(edit.target);
        bool generated=edit.target.starts_with("Spawn:");
        if(individual&&serialization&&!generated&&page.check)page.check("Only in this save",&edit.local);
        if(generated)page.print("Spawned actor. Stored only in this save.",nullptr);
        if(edit.target=="custom"){
            filters.draw(page);
            try{appliedTarget=filters.selector();page.print(appliedTarget.c_str(),nullptr);}
            catch(const std::exception& e){appliedTarget.clear();page.print(e.what(),nullptr);}
        }
        constexpr const char* zones[]={"Chest","Butt","Belly","Legs","Genitals","Hands and arms","Pelvic"};
        page.combo("Region",&edit.zone,zones,int(std::size(zones)),7);
        constexpr const char* engines[]={"Inherit engine rule","Kinetic Rig","FSMP","Off","Automatic"};
        if(selection.allows(edit.zone)){
            page.combo("Region engine",&edit.driver,engines,5,5);
            if(edit.driver)page.print("FSMP needs an active XML. KR and Off can freeze mapped FSMP bones. External controllers retain priority.",nullptr);
        }else{
            constexpr const char* local[]={"Inherit engine rule","Kinetic Rig","Off","Automatic"};
            int value=edit.driver==2?0:edit.driver>2?edit.driver-1:edit.driver;
            if(page.combo("Region engine",&value,local,4,4)||edit.driver==2)edit.driver=value>1?value+1:value;
            page.print("FSMP selection disabled for this region. Change it in Rig options.",nullptr);
        }
        labels={"Installed rig"};
        for(size_t i=1;i<picker.paths.size();++i)labels.push_back(picker.paths[i].c_str());
        if(choice<0||choice>=int(labels.size())||(choice&&lower(picker.paths[choice])!=edit.source))choice=0;
        page.combo("Starting preset",&choice,labels.data(),int(labels.size()),10);
        edit.source=choice>0&&choice<int(labels.size())?lower(picker.paths[choice]):"";
        page.print("Uses Tune sections for this region. Whole-player sliders stay separate.",nullptr);
        const char* sides[]={"Both","Left","Right"};
        if(edit.zone==0||edit.zone==1||edit.zone==3||edit.zone==5)page.combo("Adjust side",&edit.side,sides,3,3);
        else edit.side=0;
        if(page.slider){
            auto slider=[&](const char* name,int& value,int min=0){page.slider(name,&value,min,200,"%d%%",0);};
            constexpr const char* scales[]={"Keep preset scale","Actor weight","Measured body size"};
            if(edit.zone>=5&&edit.bySize==2)edit.bySize=1;
            page.combo("Blend adjustments by",&edit.bySize,scales,edit.zone<5?3:2,3);
            if(edit.bySize==2)page.slider("Size steps",&edit.steps,1,50,"%d",0);
            if(edit.zone!=5){
                slider(edit.bySize?"Small movement":"Movement",edit.motion);
                if(edit.bySize)slider("Large movement",edit.largeMotion);
                slider("Stiffness",edit.spring,10);slider("Damping",edit.damping,10);
                slider("Gain X",edit.axis[0]);slider("Gain Y",edit.axis[1]);slider("Gain Z",edit.axis[2]);
                if(page.small(advanced?"Hide advanced settings":"Advanced settings"))advanced=!advanced;
                if(advanced){
                    slider("Gravity",edit.gravity);slider("Angular stiffness",edit.angular,10);
                    slider("Angular damping",edit.angularDrag,10);slider("Rotation gain",edit.rotation);
                    slider("Clothed motion",edit.clothes);slider("Light armor motion",edit.light);
                    slider("Medium and heavy motion",edit.heavy);
                }
            }
            slider(edit.bySize?"Small radius":"Collision radius",edit.radius);
            if(edit.bySize)slider("Large radius",edit.largeRadius);
            if(edit.zone!=5)slider("Contact response",edit.contact);
        }
        if(page.small("Reset adjustments")){
            RegionEdit fresh;fresh.zone=edit.zone;fresh.target=edit.target;fresh.source=edit.source;edit=fresh;
        }
        if(!appliedTarget.empty()&&target>=0&&target<int(targets.size())&&(!generated||individual)){
            auto request=[&](){
                pending=edit;pending->target=appliedTarget;
                pending->local=individual&&serialization&&(edit.local||generated);
                if(individual){pending->person=ids.at(edit.target);pending->person.zone=edit.zone;}
            };
            if(individual&&page.small("Preview region until reverted or reloaded")){request();pending->preview=true;}
            if(!generated||serialization){
                if(page.small("Save and assign region"))request();
                if(page.small("Remove this regional override")){request();pending->remove=true;}
            }
        }
        page.print("Resume to apply. Armor, manual previews and external physics can take priority.",nullptr);
        return true;
    }
};
}
