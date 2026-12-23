#pragma once
#include <cstdio>
#include "preset_menu.hpp"
#include "assignments.hpp"
#include "cbpc.hpp"
#include "migrate.hpp"
#include <fstream>
#include <sstream>

namespace kr {
// Resolve an explicit rules file in isolation. A malformed top-level selection
// must not sneak back in through the normal stack on fallback.
inline std::string restoreAssignments(const std::filesystem::path& root,Library& lib,Assignments& active,
                                      const ResolveForm& resolve){
    auto dir=root/"Assignments";
    if(lib.rulesFile.empty()){
        active.load(dir,lib,resolve);
        return {};
    }
    Assignments selected;
    auto count=lib.warnings.size();
    selected.load(dir,lib,resolve,lib.rulesFile);
    if(lib.warnings.size()==count){
        active=std::move(selected);
        return {};
    }
    auto why=lib.warnings[count];
    active.load(dir,lib,resolve,{},lib.rulesFile);
    return "Saved rules unavailable. Using automatic rules. "+why;
}

inline std::string presetText(const Library::Native* source,SliderSettings values){
    std::ostringstream out;
    out<<"; Kinetic Rig motion preset\n[Profile]\nFormat=1\nPriority="<<(source?source->priority:30)<<"\n";
    if(source){
        if(source->shapeSteps)out<<"ShapeSteps="<<source->shapeSteps<<"\n"<<source->mapping.text();
        if(source->driver)out<<"Engine="<<driverNames.at(size_t(*source->driver))<<"\n";
        for(auto& [key,value]:source->when)if(key!="preset")out<<key<<"="<<value<<"\n";
        for(auto& group:source->sections){
            out<<"\n["<<(group.tune?"Tune ":"Group ")<<group.pattern<<"]\n";
            if(!group.tune){
                out<<"Nodes=";
                for(size_t i=0;i<group.nodes.size();++i)out<<(i?", ":"")<<group.nodes[i];
                out<<"\n";
            }
            for(auto& [key,value]:group.values)out<<key<<"="<<value<<"\n";
        }
    }
    out<<"\n[Sliders]\nTuningVersion="<<tuningVersion<<"\n";
    values.fields([&](const std::string& key,int n,int,int){out<<key<<"="<<n<<"\n";});
    return out.str();
}

enum class Transfer { none,inspect,presets,activate,disable,recovery,disableRecovery };
struct FileRequest {
    bool rules=false;
    std::string path;
    std::optional<SliderSettings> snapshot;
    std::string source;
    cbpc::Action action=cbpc::Action::none;
    std::vector<cbpc::Part> parts;
    Transfer transfer=Transfer::none;
    std::shared_ptr<const migration::Plan> plan;
    std::string saveNew(const std::filesystem::path& root,const Library& lib){
        namespace fs=std::filesystem;
        auto base=findPreset(lib,source);
        if(!source.empty()&&!base)return "Preview source is no longer available.";
        auto name=path;
        if(lower(name).ends_with(".ini"))name.resize(name.size()-4);
        static const std::set<std::string> reserved{"con","prn","aux","nul"};
        auto key=lower(name);
        bool device=reserved.contains(key)||(key.size()==4&&(key.starts_with("com")||key.starts_with("lpt"))&&
                    key[3]>='0'&&key[3]<='9');
        if(!snapshot||device||(!path.empty()&&name.empty())||name.starts_with(' ')||name.ends_with(' ')||
           name.size()>64||name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-")!=name.npos)
            return "Choose a valid name using letters, numbers, spaces, - or _.";
        auto dir=root/"Presets"/"Custom";
        if(fs::is_symlink(dir.parent_path())||fs::is_symlink(dir))return "Cannot save into a linked folder.";
        fs::create_directories(dir);
        auto contents=presetText(base,*snapshot);
        for(unsigned i=1;i<=9999;++i){
            auto leaf=(name.empty()?std::format("Preset-{:03}",i):name)+".ini";
            auto target=dir/leaf;
            if(fs::exists(target)){
                if(name.empty())continue;
                return leaf+" already exists. Choose another name.";
            }
            std::ofstream output(target,std::ios::out|std::ios::noreplace);
            if(!output)return "Cannot create Custom/"+leaf+". Check folder permissions.";
            output<<contents;
            output.close();
            if(!output){
                std::error_code ignored;fs::remove(target,ignored);
                return "Could not finish writing Custom/"+leaf;
            }
            path="Custom/"+leaf;
            return {};
        }
        return "Choose a name. All automatic preset names are in use.";
    }
    // Only the game thread calls this. Do not commit partial parser output.
    std::string apply(const std::filesystem::path& root,Library& lib,Assignments& active,const ResolveForm& resolve,
                      const std::function<bool(const std::string&)>& persist={}) const {
        Library staged=lib;
        staged.warnings.clear();
        staged.conflicts.clear();
        if(rules){
            // Newly installed presets can be referenced immediately. An invalid,
            // unrelated preset must not break every other file in the directory.
            std::erase_if(staged.profiles,[](auto& f){return f.selectable;});
            staged.loadRigs(root/"Presets",true);
            auto errors=std::move(staged.warnings);
            staged.warnings.clear();
            Assignments replacement;
            replacement.load(root/"Assignments",staged,resolve,path);
            if(!path.empty()&&!staged.warnings.empty()){
                auto reason=staged.warnings.front();
                for(auto& error:errors){
                    auto name=error.substr(0,error.find(" line "));
                    if(lower(reason).contains(lower(name)))return reason+" / "+error;
                }
                return reason;
            }
            staged.warnings.insert(staged.warnings.end(),errors.begin(),errors.end());
            if(path.find_first_of(";#")!=path.npos||path.starts_with(' '))return "Rename the rules file to remove INI delimiters or leading spaces.";
            if(persist&&!persist(path))return "Cannot save the rules selection to KineticRig/User.ini.";
            staged.rulesFile=path;
            active=std::move(replacement);
        }else{
            if(path.empty())return "Select a preset file.";
            std::erase_if(staged.profiles,[&](auto& f){return f.selectable&&f.name==path;});
            staged.loadRigs(root/"Presets",true,path);
            if(!staged.warnings.empty())return staged.warnings.front();
            auto winner=findPreset(staged,lower(path));
            if(!winner)return path+" is missing, disabled or unreadable.";
            if(winner->name!=path)return path+" conflicts with "+winner->name+". Winner: "+winner->name;
        }
        staged.factions.clear();
        for(auto& f:staged.profiles)if(f.when.contains("faction"))staged.factions.insert(f.when.at("faction"));
        lib=std::move(staged);
        return {};
    }
};

struct FileBrowser {
    struct Entry {std::string name;bool directory;};
    std::vector<Entry> entries;
    std::string folder,error,selectedRules;
    bool browsing=false,rules=false,waiting=false,saving=false;
    std::array<char,65> name{};
    std::string fallback;
    bool importing=false,transferring=false;
    std::shared_ptr<const migration::Plan> plan;
    std::string regionalFile,migrationResult,recoveryFile;
    cbpc::Review review;
    std::string activeAttachments;
    bool dynamicHair=false;
    FileRequest request;
    void navigate(const std::filesystem::path& root,std::string next){
        namespace fs=std::filesystem;
        try{
            auto base=root/(rules?"Assignments":"Presets");
            auto target=base;
            for(auto& part:fs::path(next)){
                if(part==".."||part=="."||part.has_root_path())throw std::runtime_error("Invalid folder");
                target/=part;
                if(fs::is_symlink(target))throw std::runtime_error("Linked folders are unavailable");
            }
            std::vector<Entry> list;
            for(auto& e:fs::directory_iterator(target)){
                if(e.is_symlink())continue;
                if(e.is_directory()||(e.is_regular_file()&&lower(e.path().extension().string())==".ini"))
                    list.push_back({e.path().filename().string(),e.is_directory()});
            }
            std::ranges::sort(list,[](auto& a,auto& b){
                return a.directory!=b.directory?a.directory:lower(a.name)<lower(b.name);
            });
            folder=std::move(next);entries=std::move(list);browsing=true;
        }catch(const std::exception& e){error=e.what();}
    }
    bool draw(MenuPage& ui,const std::filesystem::path& root,const SliderSettings& values={},
              const std::string& source={}){
        auto text=[&](const std::string& message){ui.print(message.c_str(),nullptr);};
        if(!error.empty()){
            constexpr auto title="Kinetic Rig - file error";
            bool modal=ui.openPopup&&ui.beginModal&&ui.closePopup&&ui.endPopup;
            if(modal){
                ui.openPopup(title,0);
                if(!ui.beginModal(title,nullptr,1<<6))return true; // AlwaysAutoResize
            }else text(title);
            for(size_t i=0;i<error.size();i+=62)text(error.substr(i,62));
            text("Previous settings kept.");
            if(ui.small("OK")){
                if(modal)ui.closePopup();
                error.clear();
            }
            if(modal)ui.endPopup();
            return true;
        }
        if(waiting){text("Checking file on game thread. Resume if paused.");return true;}
        if(transferring){
            auto run=[&](Transfer action){
                request={};request.transfer=action;request.plan=plan;waiting=true;
            };
            text("One-time import / NBCPP data only");
            text("Copy preset folders, JSON files, EngineOverrides.ini and Reset.ini into");
            text("SKSE/Plugins/KineticRig/Import/NBCPP. No DLLs needed.");
            text("Includes 60 stock choices. Uses installed motion as the baseline.");
            if(!migrationResult.empty())text(migrationResult);
            if(!regionalFile.empty()){
                text("Active with automatic rules: "+regionalFile);
                if(ui.small("Disable imported rules")){run(Transfer::disable);return true;}
            }
            if(!recoveryFile.empty()){
                text("Recovery rules: "+recoveryFile);
                if(ui.small("Use native reset rules")){run(Transfer::disableRecovery);return true;}
            }
            if(ui.small("Scan saved data")){plan.reset();run(Transfer::inspect);return true;}
            if(plan){
                text(plan->summary);
                text("Use smp_lab.py separately for FSMP files. See the import guide.");
                for(size_t i=0;i<std::min<size_t>(plan->notes.size(),4);++i)
                    text(plan->notes[i].substr(0,78));
                if(ui.small("Save presets only")){run(Transfer::presets);return true;}
                if(!plan->recovery.empty()){
                    text("Keeps your hotkeys and automatic reset switch. User.ini overrides win.");
                    if(ui.small("Import reset rules only")){run(Transfer::recovery);return true;}
                }
                if(plan->rows){
                    if(selectedRules.empty()){
                        text("Replaces the active imported rules. Keeps earlier files.");
                        if(ui.small("Save presets and activate assignments")){run(Transfer::activate);return true;}
                    }else text("Choose Use automatic rules before activating assignments.");
                }
            }
            if(ui.small("Cancel")){transferring=false;plan.reset();request={};}
            return true;
        }
        if(importing){
            using A=cbpc::Action;
            auto run=[&](A action){
                request={};request.action=action;waiting=true;
                if(action==A::scan||action==A::folder)review={};
                if(action==A::body)request.parts=review.body;
                if(action==A::attachments)request.parts=review.attachments;
            };
            text("Import CBPC motion  /  text files only");
            text("Keep cbp.dll disabled. Original files stay unchanged.");
            if(ui.small("Scan SKSE/Plugins")){run(A::scan);return true;}
            ui.sameLine(0,-1);
            if(ui.small("Scan KineticRig/Import")){run(A::folder);return true;}
            if(ui.small("Cancel")){importing=false;review={};return true;}
            if(!activeAttachments.empty()){
                text("Active attachments / "+activeAttachments);
                if(ui.small("Disable imported attachments")){run(A::disable);return true;}
            }
            if(review.summary.empty()){
                text("Scan installed CBPConfig and CBPCMasterConfig files");
                text("or put one set in SKSE/Plugins/KineticRig/Import.");
                text("For Shape Physics, put one profile per region in Import.");
                return true;
            }
            text(review.summary);
            text("Spring approximation. Skips collision shapes and conditional files.");
            text("Later filenames win duplicates. See KineticRig.log.");
            if(review.attachments.empty()){
                text("No hair or gear mappings found. Check CBPCMasterConfig");
                text("and matching CBPConfig files. SMP XML needs its own engine.");
            }
            if(!review.body.empty()){
                text("Body  /  choose groups for a new player preset");
                for(auto& part:review.body)ui.check(part.label.c_str(),&part.selected);
                if(ui.small("Import and preview body")){run(A::body);return true;}
            }
            if(!review.attachments.empty()){
                text("Hair, clothing, accessories and equipment");
                text("Choose up to 64 nodes. Leave SMP-controlled items unchecked.");
                text("Enabling replaces the previous attachment selection.");
                if(dynamicHair)text("Dynamic Hair Physics detected. Hair stays with it.");
                if(std::ranges::any_of(review.attachments,[](auto& p){return p.label.starts_with("Equipment / ");})){
                    if(ui.small("Select all equipment"))
                        for(auto& p:review.attachments)if(p.label.starts_with("Equipment / "))p.selected=true;
                }
                for(auto& part:review.attachments){
                    if(dynamicHair&&part.label.starts_with("Hair / "))continue;
                    ui.check(part.label.c_str(),&part.selected);
                }
                if(ui.small("Enable selected attachments")){run(A::attachments);return true;}
            }
            return true;
        }
        if(saving){
            text("Save motion preset under Presets/Custom/");
            text("Includes all twelve regional sliders and the three Physics motion sliders.");
            text("Base  /  "+(source.empty()?"Installed rig":source));
            if(ui.inputText)ui.inputText("Preset name",name.data(),name.size(),0,nullptr,nullptr);
            text("Use letters, numbers, spaces, - or _. Leave blank for automatic numbering.");
            if(ui.small("Save as new file")){
                request={false,name.data(),values,source};waiting=true;
            }
            ui.sameLine(0,-1);
            if(ui.small("Cancel"))saving=false;
            return true;
        }
        auto queue=[&](std::string path){request={rules,std::move(path)};waiting=true;};
        if(!browsing){
            if(ui.small("Load Preset")){rules=false;navigate(root,"");return true;}
            ui.sameLine(0,-1);
            if(ui.small("Save Preset")){name.fill(0);saving=true;return true;}
            ui.sameLine(0,-1);
            if(ui.small("Load rules")){rules=true;navigate(root,"");return true;}
            if(ui.small("Import NBCPP")){transferring=true;plan.reset();return true;}
            ui.sameLine(0,-1);
            if(ui.check&&ui.small("Import CBPC")){importing=true;review={};return true;}
            if(!selectedRules.empty()){
                ui.sameLine(0,-1);
                if(ui.small("Use automatic rules")){rules=true;queue("");return true;}
            }
            if(!migrationResult.empty())text(migrationResult);
            if(!regionalFile.empty())text("Regional rules / "+regionalFile+(selectedRules.empty()?"":" (suspended)"));
            text("Rules  /  "+(selectedRules.empty()?"Automatic":selectedRules));
            if(!fallback.empty())text(fallback);
            else if(!selectedRules.empty())text("Saved across sessions. Rules take priority over the saved player default.");
            return false;
        }
        text(std::string(rules?"Assignments/":"Presets/")+folder);
        text(rules?"Choose one rules file across sessions. Replaces other rules and player preview.":
                   "Choose a player preset to preview. Resume gameplay to see the effect.");
        if(!folder.empty()){
            if(ui.small("Up one folder")){navigate(root,std::filesystem::path(folder).parent_path().generic_string());return true;}
            ui.sameLine(0,-1);
        }
        if(ui.small("Refresh")){navigate(root,folder);return true;}
        ui.sameLine(0,-1);
        if(ui.small("Cancel")){browsing=false;return true;}
        if(entries.empty())text("No INI files or subfolders.");
        for(auto& entry:entries){
            if(!ui.small(((entry.directory?"[Folder] ":"")+entry.name).c_str()))continue;
            auto next=folder.empty()?entry.name:folder+"/"+entry.name;
            if(entry.directory)navigate(root,next);
            else queue(next);
            return true;
        }
        return true;
    }
};

template<class Save>
void drawRegions(MenuPage& page,RegionalDefaults& defaults,Save save,bool preview=false){
    if(!page.slider){
        page.print("Missing igSliderInt. Update SKSE Menu Framework or edit [Regions] in KineticRig/User.ini.",nullptr);
        return;
    }
    page.print(preview?"Player preview - keep edits with Save Preset":"Regional defaults - saved automatically",nullptr);
    const bool table=page.beginTable&&page.nextColumn&&page.endTable&&page.width;
    if(table){
        if(!page.beginTable("RegionalMotion",3,0,{},0))return;
        for(auto label:{"Region","Jiggliness (%)","Gravity (%)"}){
            page.nextColumn();
            page.print(label,nullptr);
        }
    }
    static constexpr const char* regions[]={"Breasts","Butt","Abdomen","Thighs","Calves","SOS/TNG"};
    static_assert(std::size(regions)==RegionalDefaults::names.size());
    for(size_t i=0;i<RegionalDefaults::names.size();++i){
        if(table){page.nextColumn();page.print(regions[i],nullptr);}
        auto control=[&](const char* suffix,const char* label,int& value,int lo){
            char id[64];
            if(table){
                page.nextColumn();
                page.width(-1.f);
                std::snprintf(id,sizeof(id),"##%s%s",RegionalDefaults::names[i],suffix);
            }else std::snprintf(id,sizeof(id),"%s %s",regions[i],label);
            int v=value;
            if(page.slider(id,&v,lo,200,"%d",0)){
                value=std::clamp(v,lo,200);
                save(std::string(RegionalDefaults::names[i])+suffix,value);
            }
        };
        control("Jiggle","jiggliness",defaults.jiggle[i],0);
        control("Gravity","gravity",defaults.gravity[i],-1);
    }
    if(table)page.endTable();
    page.print("Jiggliness = bounciness. 100% follows the preset.",nullptr);
    page.print("Gravity -1 follows the preset. 0 turns gravity off.",nullptr);
    if(page.small("Reset regional defaults")){
        defaults={};
        for(size_t i=0;i<RegionalDefaults::names.size();++i){
            std::string key=RegionalDefaults::names[i];
            save(key+"Jiggle",defaults.jiggle[i]);
            save(key+"Gravity",defaults.gravity[i]);
        }
    }
}
}
