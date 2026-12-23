#pragma once
#include "smp_maps.hpp"
#include "smp_lab.hpp"
#include "options_ui.hpp"

namespace kr {
struct LabControls {
    struct Request { SmpMaps::Key route;lab::Settings options;bool save=false,revert=false; };
    std::optional<Request> pending;
    std::vector<SmpMaps::Key> routes;
    std::map<SmpMaps::Key,lab::Settings> saved;
    std::string status;
    int selected=0,region=0;
    lab::Settings edit{};
    void show(MenuPage& p,const RegionalFSMP& selection){
        if(!selection.active())return;
        if(!status.empty())p.print(status.c_str(),nullptr);
        if(routes.empty()){
            p.print("Install an actor XML map from smp_lab.py and reload presets. Requires FSMP and DynamicHDT.",nullptr);
            return;
        }
        if(pending){p.print("Resume play to apply.",nullptr);return;}
        std::vector<std::string> labels;
        std::vector<const char*> raw;
        for(auto& [id,path]:routes)labels.push_back(std::format("{:08X} / {}",id,path));
        for(auto& s:labels)raw.push_back(s.c_str());
        if(p.combo("Actor and original XML",&selected,raw.data(),int(raw.size()),7))
            edit=saved[routes.at(selected)];
        constexpr const char* zones[]={"Chest","Butt","Belly","Legs","Add-on","Hands","Pelvic"};
        std::vector<int> ids;
        std::vector<const char*> enabled;
        int index=0;
        for(int i=0;i<7;++i)if(selection.allows(i)){
            if(i==region)index=int(ids.size());
            ids.push_back(i);enabled.push_back(zones[i]);
        }
        p.combo("FSMP region",&index,enabled.data(),int(ids.size()),7);
        region=ids.at(index);
        auto& t=edit.at(region);
        p.check("Freeze dynamic bones",&t.freeze);
        auto slider=[&](const char* label,int& n,int min=0){p.slider(label,&n,min,300,"%d%%",0);};
        slider("Mass",t.mass,1);slider("Gravity factor",t.gravity);slider("Damping",t.damping,5);
        slider("Constraint stiffness",t.stiffness);slider("Motion limits",t.range);
        if(p.small("Reset region sliders"))t={};
        auto& route=routes.at(selected);
        if(p.small("Preview live XML"))pending=Request{route,edit};
        if(p.small("Save XML settings"))pending=Request{route,edit,true};
        if(p.small("End XML preview")){edit=saved[route];pending=Request{route,edit,false,true};}
        p.print("Applies after resuming. Saves an overlay for this mapping. Original XML stays unchanged.",nullptr);
    }
};
}
