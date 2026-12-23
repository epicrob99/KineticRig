#pragma once
#include "options_ui.hpp"
#include "armor.hpp"

namespace kr {
// Resolve only files indexed by the rig parser. Menu strings never become
// filesystem paths, even when the selection came from a hand-edited INI.
inline const Library::Native* findPreset(const Library& lib,const std::string& key){
    if(key.empty())return nullptr;
    for(auto& f:lib.profiles)if(f.selectable&&f.when.at("preset")==key)return &f;
    return nullptr;
}
inline std::string applyPlayerPreset(const Library& lib,const ArmorRules& rules,ActorInfo& info,
                                    const WornArmor& armor,const std::string& choice){
    if(!info.player||choice.empty())return {};
    auto file=findPreset(lib,choice);
    if(!file)return "Selected file unavailable. Using assignments.";
    ActorInfo candidate=info;
    rules.apply(candidate,armor,choice);
    if(candidate.motionOff)return "Armor disables motion. Try an outfit that permits physics.";
    if(candidate.preset!=choice)return "Armor overrides this file. Try clothes or no armor.";
    if(!file->matches(candidate))return "File selectors do not match this player. Using assignments.";
    candidate.allowRegions=false;
    info=std::move(candidate);
    return "Using "+file->name;
}

struct PresetPicker {
    std::vector<std::string> paths;
    std::vector<const char*> items;
    std::string saved,chosen,feedback,armorTarget;
    std::map<std::string,SliderSettings> snapshots;
    std::optional<SliderSettings> edit;
    void restoreSliders(){
        edit.reset();
        if(auto i=snapshots.find(chosen);i!=snapshots.end())edit=i->second;
    }
    int index=0;
    bool pending=false;
    void select(const std::string& key){
        index=0;
        for(size_t i=1;i<paths.size();++i)if(lower(paths[i])==key){index=int(i);break;}
        chosen=index?lower(paths[index]):"";
        restoreSliders();
    }
    void refresh(const Library& lib,bool keepPreview){
        paths={"Automatic assignments"};
        snapshots.clear();
        for(auto& f:lib.profiles)if(f.selectable){
            paths.push_back(f.name);
            if(f.sliders)snapshots.emplace(lower(f.name),*f.sliders);
        }
        std::sort(paths.begin()+1,paths.end());
        bool preview=keepPreview&&chosen!=saved&&(chosen.empty()||findPreset(lib,chosen));
        saved=lib.playerPreset;
        select(preview?chosen:saved);
        pending=true;
        feedback=!saved.empty()&&!findPreset(lib,saved)?"Saved file missing or invalid. Check KineticRig.log.":"";
    }
    enum class Action { none,preview,test,reload };
    template<class Persist> Action draw(MenuPage& page,Persist persist){
        if(paths.empty()){page.print("Load a game with physics enabled to index files.",nullptr);return Action::none;}
        page.print("Preset INIs: Data/SKSE/Plugins/KineticRig/Presets/ (subfolders OK)",nullptr);
        page.print("Automatic rules: Data/SKSE/Plugins/KineticRig/Assignments/ (top level)",nullptr);
        page.print("Rescan after changes. See KineticRig.log for conflicts and winners.",nullptr);
        items.clear();
        for(auto& path:paths)items.push_back(path.c_str());
        if(page.combo("File",&index,items.data(),int(items.size()),10)){
            if(index<0||index>=int(paths.size()))index=0;
        }
        if(!armorTarget.empty()){
            page.print(("Worn item  /  "+armorTarget).c_str(),nullptr);
            if(index>0&&page.clipboard&&page.small("Copy armor rule")){
                auto rule="ArmorPreset = "+paths[index]+" | "+armorTarget;
                page.clipboard(rule.c_str());
                feedback="Copied. Paste in the active rules INI and rescan.";
            }
        }
        page.print(("Selected for gameplay  /  "+(chosen.empty()?"Automatic assignments":chosen)).c_str(),nullptr);
        page.print(("Saved  /  "+(saved.empty()?"Automatic assignments":saved)).c_str(),nullptr);
        if(!feedback.empty())page.print(feedback.c_str(),nullptr);
        page.print("Preview lasts until you revert or load a save. Armor and SMP rules still apply.",nullptr);
        auto queue=[&]{
            auto next=index?lower(paths[index]):"";
            if(next!=chosen){chosen=next;restoreSliders();}
            pending=true;
            feedback="Queued for the next unpaused physics update.";
        };
        if(page.small("Preview file")){queue();return Action::preview;}
        page.sameLine(0,-1);
        if(page.small("Preview + 3 second motion test")){queue();return Action::test;}
        if(page.small("Revert preview")){select(saved);queue();return Action::preview;}
        page.sameLine(0,-1);
        if(page.small("Rescan files"))return Action::reload;
        if(page.small("Save preview for player")){
            if((index?lower(paths[index]):"")!=chosen){
                feedback="Preview the selected file before saving it.";
            }else if(edit&&snapshots.contains(chosen)&&*edit!=snapshots.at(chosen)){
                feedback="Use Save Preset first to keep slider edits in a new file.";
            }else if(persist(chosen)){
                saved=chosen;
                feedback="Player default saved. Armor rules still apply.";
            }else feedback="Could not write KineticRig/User.ini. Preview remains temporary.";
        }
        page.sameLine(0,-1);
        if(page.small("Clear player default")){
            if(persist(std::string{})){saved.clear();index=0;queue();return Action::preview;}
            feedback="Could not clear the saved default.";
        }
        page.print("Rescan after editing an INI. Resume gameplay to see changes.",nullptr);
        return Action::none;
    }
};
}
