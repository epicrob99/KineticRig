#pragma once
#include "preset_menu.hpp"
#include "regional.hpp"
#include <fstream>
#include <chrono>
#include <sstream>
#include <Windows.h>

namespace kr {
struct RegionEdit {
    std::string target,source;
    int zone=0;
    bool remove=false;
    int motion=100,spring=100,damping=100,radius=100,contact=100,side=0;
    int axis[3]={100,100,100};
    std::string generate(const Library& lib)const{
        std::ostringstream out;
        out<<"[Profile]\nFormat=1\nPriority=85\n";
        if(!source.empty()){
            auto file=findPreset(lib,source);
            if(!file||file->sections.empty())throw std::runtime_error("Choose a preset with regional tuning.");
            if(file->shapeSteps)out<<"ShapeSteps="<<file->shapeSteps<<"\n";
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
            mul("motion",motion);
            if(contact!=100)mul("contact",contact);
            if(radius!=100)mul("radius",radius);
            for(int i=0;i<3;++i){
                char a="xyz"[i];
                if(axis[i]!=100)mul(std::string("gain")+a,axis[i]);
                if(spring!=100)mul(std::string("spring")+a,spring);
                if(damping!=100)mul(std::string("drag")+a,damping);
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
                if(line.starts_with(prefix)&&line.ends_with(suffix))found=true;
                else rows.push_back(line);
            }
            if(in.bad())throw std::runtime_error("Failed to read the editor file.");
        }
        std::string name;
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
    std::optional<RegionEdit> pending;
    std::string message;
    std::map<std::string,std::string> actors;
    int choice=0;
    bool open=false;
    bool draw(MenuPage& page,const PresetPicker& picker){
        if(!open){
            if(page.small("Regional editor"))open=true;
            else return false;
        }
        if(page.small("Back to presets")){open=false;return true;}
        if(!message.empty())page.print(message.c_str(),nullptr);
        if(pending){page.print("Resume to finish saving.",nullptr);return true;}
        std::vector<std::pair<std::string,std::string>> targets={
            {"Actor:Player","Player"},{"Actor:NPC","All NPCs"},{"Actor:NPC, Sex:Female","Female NPCs"},
            {"Actor:NPC, Sex:Male","Male NPCs"},{"Actor:NPC, Follower:true","Current followers"},
            {"Actor:NPC, Body:HIMBO","HIMBO NPCs"},{"Scene:OStim","OStim participants"}};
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
        constexpr const char* zones[]={"Chest","Butt","Belly","Legs","Genitals","Hands and arms","Pelvic"};
        page.combo("Region",&edit.zone,zones,int(std::size(zones)),7);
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
            if(edit.zone!=5){
                slider("Movement",edit.motion);slider("Stiffness",edit.spring,10);slider("Damping",edit.damping,10);
                slider("Gain X",edit.axis[0]);slider("Gain Y",edit.axis[1]);slider("Gain Z",edit.axis[2]);
            }
            slider("Collision radius",edit.radius);
            if(edit.zone!=5)slider("Contact response",edit.contact);
        }
        if(page.small("Reset adjustments")){
            RegionEdit fresh;fresh.zone=edit.zone;fresh.target=edit.target;fresh.source=edit.source;edit=fresh;
        }
        if(target>=0&&target<int(targets.size())){
            if(page.small("Save and assign region"))pending=edit;
            if(page.small("Remove this regional override")){pending=edit;pending->remove=true;}
        }
        page.print("Resume to apply. Armor, manual previews and external physics can take priority.",nullptr);
        return true;
    }
};
}
