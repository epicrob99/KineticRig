#pragma once
#include "engine.hpp"
#include <string_view>

namespace kr {
struct WornArmor {
    uint32_t id=0;
    ArmorTier tier=ArmorTier::none;
    bool revealing=false;
    std::string preset;
    size_t presetOrder=0;
    void consider(WornArmor other){
        // Never transfer a revealing flag from a different piece to the winner.
        if(other.tier>tier||(other.tier==tier&&revealing&&!other.revealing))
            *this=std::move(other);
    }
};

struct ArmorRules {
    // Resolve conflicting keyword matches by configuration order, independently
    // for each property. The order on the armor record has no significance.
    template<class T> struct Value {
        size_t order=0;
        T value{};
        void merge(const Value& other){
            if(other.order>order)*this=other;
        }
    };
    struct Patch {
        Value<ArmorTier> type;
        Value<bool> revealing;
        Value<std::string> preset;
        void merge(const Patch& p){
            type.merge(p.type);revealing.merge(p.revealing);preset.merge(p.preset);
        }
    };
    std::map<uint32_t,Patch> items,keywordIDs;
    std::map<std::string,Patch> keywords;
    std::array<std::array<std::string,2>,armorNames.size()> table{};
    void match(Patch& result,uint32_t keyword,std::string_view editor) const {
        if(auto i=keywordIDs.find(keyword);i!=keywordIDs.end())result.merge(i->second);
        if(!editor.empty()&&!keywords.empty()){
            if(auto i=keywords.find(lower(std::string(editor)));i!=keywords.end())result.merge(i->second);
        }
    }
    WornArmor classify(uint32_t id,ArmorTier native,const Patch& tags) const {
        static const Patch empty;
        auto i=items.find(id);
        auto& item=i==items.end()?empty:i->second;
        auto& type=item.type.order?item.type:tags.type;
        auto& cover=item.revealing.order?item.revealing:tags.revealing;
        auto& preset=item.preset.order?item.preset:tags.preset;
        return {id,type.order?type.value:native,cover.value,preset.value,preset.order};
    }
    void apply(ActorInfo& info,const WornArmor& gear,std::string individual) const {
        info.armor=int(gear.tier);info.armorID=gear.id;info.revealing=gear.revealing;
        info.individual=std::move(individual);
        auto& action=gear.preset.empty()||gear.preset=="auto"?
            table.at(info.armor)[size_t(gear.revealing)]:gear.preset;
        info.allowRegions=action.empty()||action=="individual";
        info.motionOff=action=="off";
        if(action.empty()||action=="individual")info.preset=info.individual;
        else if(action=="default"||info.motionOff)info.preset.clear();
        else info.preset=action;
    }
};
}
