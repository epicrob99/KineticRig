#pragma once
#include "engine.hpp"
#include <cctype>

namespace kr::addon {
inline constexpr std::array<std::string_view,7> helpers{
    "GenitalsLag01","GenitalsLag02","GenitalsLag03","GenitalsLag04",
    "GenitalsLag05","GenitalsLag06","GenitalsScrotumLag"};
inline constexpr std::array<std::string_view,7> weights{
    "NPC Genitals01 [Gen01]","NPC Genitals02 [Gen02]","NPC Genitals03 [Gen03]",
    "NPC Genitals04 [Gen04]","NPC Genitals05 [Gen05]","NPC Genitals06 [Gen06]",
    "NPC GenitalsScrotum [GenScrot]"};
inline constexpr unsigned chain=63,secondary=64,all=chain|secondary;
inline unsigned bit(std::string_view name){
    for(unsigned i=0;i<helpers.size();++i)if(name==helpers[i])return 1u<<i;
    return 0;
}
struct Links {
    unsigned skin=0,linked=0;
    void observe(std::string_view bone,std::string_view parent){
        for(unsigned i=0;i<weights.size();++i)if(bone==weights[i]){
            skin|=1u<<i;
            if(parent==helpers[i])linked|=1u<<i;
            break;
        }
    }
    unsigned usable(unsigned allowed)const{
        // A plain body can reference Gen01 even with no attachment.
        return skin&(all^1u)?linked&allowed:0;
    }
};
// Avoid concurrent writers. A collision-only per-vertex shape does not
// declare simulated bones. A competing chain is handed off as one unit.
inline unsigned smpMask(std::string xml){
    xml=lower(std::move(xml));
    unsigned owned=0;
    for(size_t i=0;(i=xml.find('<',i))!=xml.npos;){
        if(xml.compare(i,4,"<!--")==0){
            auto end=xml.find("-->",i+4);
            if(end==xml.npos)break;
            i=end+3;continue;
        }
        auto end=xml.find('>',i+1);
        if(end==xml.npos)break;
        std::string_view tag(xml.data()+i,end-i);
        i=end+1;
        if(!tag.starts_with("<bone")||tag.size()<6||!std::isspace(static_cast<unsigned char>(tag[5])))continue;
        if(tag.contains("genitalslag")||tag.contains("npc genitals0"))owned|=chain;
        if(tag.contains("genitalsscrotum"))owned|=secondary;
    }
    return owned;
}
}
