#pragma once
#include "engine.hpp"
#include <array>
#include <optional>
#include <string_view>

namespace kr::bridge {
using ID=std::uint32_t;
enum Field : int {
    playerKey,npcKey,cup,playerSlot,npcSlot,playerFemale,npcFemale,playerSpell,npcSpell,
    reset,checks,notifications,multiple,addMultiple,breast,belly,butt,thigh,pelvic,collision,
    overrideGroups,resetMode,count
};
enum Action : int {
    toggle,add,drop,multi,releaseAll,restoreAll,releaseGroup,claimGroup,resetGroup,
    take,leave,adopt,forget,saveGroups,reloadGroups,castArea,clearList,resetFlag,playerMagic,npcMagic
};
inline constexpr int all=63,scene=64;
inline constexpr const char* labels[]={"Breast","Belly","Butt","Thigh","Vagina","VaginaCollision"};
struct Settings {
    std::array<int,count> v{78,73,3,1,1,1,1,0,0,1,1,1,0,1,1,1,1,1,1,1,0,0};
    int& operator[](int i){return v.at(i);}
    int operator[](int i)const{return v.at(i);}
    bool valid()const;
    int groups()const;
    void groups(int mask);
    int armor(bool player)const{return player?v[playerSlot]:4+4*v[cup]+v[npcSlot];}
    bool fix(bool obody,bool force)const{return v[resetMode]==2||(v[resetMode]==0&&(obody||force));}
};
std::optional<int> readGroups(std::string_view json);
const std::vector<std::string>& nodes(int bit);
void merge(MotionMask& target,int groups);
struct Owners {
    std::map<ID,int> masks;
    std::set<ID> listed;
    int mask(ID actor)const{
        auto it=masks.find(actor);return it==masks.end()?0:it->second;
    }
    bool change(ID actor,int bits,bool owned){
        int prior=mask(actor),next=owned?(prior|bits):(prior&~bits);
        if(prior==next)return false;
        if(next)masks[actor]=next;else masks.erase(actor);
        return true;
    }
    bool assign(ID actor,bool owned,int bits){
        if(owned)listed.insert(actor);else listed.erase(actor);
        int prior=mask(actor);
        change(actor,all,false);
        if(owned)change(actor,bits&all,true);
        return prior!=mask(actor);
    }
};
struct Request {ID id;int op;int bits=0;};
inline bool canAdd(const Settings& s,bool player,bool female,bool smp){
    return smp&&(female||!s[player?playerFemale:npcFemale]);
}
inline int resolve(int op,bool listed,bool wearing,bool multiAdd){
    if(op==multi)return multiAdd?add:drop;
    if(op==toggle)return listed||wearing?drop:add;
    return op;
}
}
