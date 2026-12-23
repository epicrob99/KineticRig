#pragma once
#include "armor.hpp"
#include <functional>
#include <string_view>

namespace kr {
enum class Target { automatic,reference,base,npcClass,faction,armor,keyword,race };
struct FormToken {
    uint32_t id=0;
    std::string plugin,editor;
    Target expected=Target::automatic;
    uint32_t local(bool light) const {return id&(light?0xfffu:0xffffffu);}
};
struct ResolvedForm {Target type{};uint32_t id=0;std::string keyword;};
using ResolveForm=std::function<ResolvedForm(const FormToken&)>;

// Compile assignments at load/reload. Only numeric lookups and selected
// faction memberships are needed during periodic actor inspection.
struct Assignments {
    struct Entry {size_t order;std::string name;};
    using Index=std::map<uint32_t,Entry>;
    ArmorRules armor;
    std::vector<std::string> sources{""},conflicts;
    std::array<size_t,armorNames.size()> tableSource{};
    std::set<std::string> reported;
    Index references,bases,classes,factions;
    struct Condition {
        Library::Native filter;
        std::string output;
        size_t order=0;
        uint32_t ref=0,base=0,job=0,item=0,race=0,keyword=0;
        int region=-1;
        std::optional<Driver> engine;
        std::vector<uint32_t> membership;
    };
    std::vector<Condition> conditions;
    std::set<uint32_t> keywordIDs;
    std::set<std::string> morphNames;
    bool scenes=false;
    size_t size() const {return references.size()+bases.size()+classes.size()+factions.size();}
    void load(const std::filesystem::path&,Library&,const ResolveForm&,const std::string& only={},const std::string& skip={});
    // The last matching row wins. Test the original effective preset once,
    // so two rows can never repeatedly redirect one another.
    template<class Member>
    void applyConditions(ActorInfo& info,uint32_t ref,uint32_t base,uint32_t job,Member member,std::vector<size_t>* matches=nullptr)const{
        const Condition* winner=nullptr;
        std::array<bool,regionNames.size()> chosen{},routed{};
        info.regional={};info.engines={};
        for(auto it=conditions.rbegin();it!=conditions.rend();++it){
            auto& c=*it;
            if((c.region<0&&winner&&!matches)||(c.region>=0&&(!info.allowRegions||(c.engine?routed:chosen)[c.region])))continue;
            if((c.keyword&&!info.keywords.contains(c.keyword))||(c.race&&c.race!=info.raceID)||(c.ref&&c.ref!=ref)||(c.base&&c.base!=base)||(c.job&&c.job!=job)||
               (c.item&&c.item!=info.armorID)||!c.filter.matches(info)||
               !std::ranges::all_of(c.membership,member))continue;
            if(c.region>=0){
                if(c.engine){
                    routed[c.region]=true;
                    info.engines[c.region]=*c.engine;
                    continue;
                }
                chosen[c.region]=true;
                if(c.output!="default")info.regional[c.region]=c.output;
                continue;
            }
            if(!winner)winner=&c;
            if(matches)matches->push_back(c.order);
        }
        if(!winner)return;
        if(winner->output!="individual"){info.regional={};info.engines={};}
        info.motionOff=winner->output=="off";
        if(winner->output=="individual")info.preset=info.individual;
        else if(winner->output=="default"||info.motionOff)info.preset.clear();
        else info.preset=winner->output;
    }
    template<class Member>
    std::string select(uint32_t ref,uint32_t base,uint32_t npcClass,Member member,std::vector<size_t>* matches=nullptr) const {
        const Entry* best=nullptr;
        auto consider=[&](const Index& index,uint32_t id){
            if(best&&!matches)return;
            if(auto i=index.find(id);i!=index.end()){
                if(!best)best=&i->second;
                if(matches)matches->push_back(i->second.order);
            }
        };
        consider(references,ref);consider(bases,base);consider(classes,npcClass);
        if(best&&!matches)return best->name;
        const Entry* faction=nullptr;
        for(auto& [id,e]:factions)if((matches||!faction||e.order>faction->order)&&member(id)){
            if(!faction||e.order>faction->order)faction=&e;
            if(matches)matches->push_back(e.order);
        }
        if(!best)best=faction;
        if(matches&&best)std::iter_swap(matches->begin(),std::ranges::find(*matches,best->order));
        return best?best->name:std::string{};
    }
    // Called only at binding, never during the solver or per-frame menu draw.
    std::string explain(const ActorInfo&,const WornArmor&,uint32_t ref,uint32_t base,uint32_t job,
                        const std::function<bool(uint32_t)>& member,const std::string& preview);
};
}
