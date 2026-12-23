#pragma once
#include "engine.hpp"
#include <istream>
#include <charconv>
#include <string_view>

namespace kr::grip {
enum Action : unsigned { touch=1,grab=2 };
inline unsigned update(unsigned state,std::string_view event){
    if(event=="GRIP_Touch")return state|touch;
    if(event=="GRIP_TouchEnd")return state&~touch;
    if(event=="GRIP_Grab")return state|grab;
    if(event=="GRIP_Release")return state&~grab;
    return state;
}
// GRIP 0.9.3 poses a normal skeleton. Only the player contact sources need
// redirection. Keep one shape per authored shape even in Both mode.
enum class Arm { none, hand, forearm };
inline Arm classify(const std::string& key){
    if(key=="npc l hand [lhnd]"||key=="npc r hand [rhnd]")return Arm::hand;
    if(key=="npc l forearm [llar]"||key=="npc r forearm [rlar]")return Arm::forearm;
    return Arm::none;
}
struct Policy {
    bool active=false, firstPerson=false;
    float palm=0;
};
inline Policy read(std::istream& input,bool fullBodyCamera,bool matchPalm){
    if(!input)return {};
    bool enabled=true,touch=true;
    std::string section,line,mode="auto";
    float offset=7;
    while(std::getline(input,line)){
        if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
        line=lower(line.substr(0,line.find_first_of(";#")));
        std::erase_if(line,[](char c){return c==' '||c=='\t'||c=='\r';});
        if(line.empty())continue;
        if(line.front()=='['){section=line;continue;}
        auto sep=line.find('=');
        if(sep==line.npos)continue;
        auto key=line.substr(0,sep),v=line.substr(sep+1);
        if(key=="enabled"){
            bool on=v=="true"||v=="1"||v=="yes"||v=="on";
            if(section=="[general]")enabled=on;
            if(section=="[touch]")touch=on;
        }
        if(section!="[touch]")continue;
        if(key=="firstpersonarm")mode=v;
        if(key=="handoffset"){
            float value{};
            auto end=v.data()+v.size();
            auto parsed=std::from_chars(v.data(),end,value);
            offset=parsed.ec==std::errc{}&&parsed.ptr==end&&std::isfinite(value)?std::clamp(value,0.f,10.f):0.f;
        }
    }
    if(!enabled||!touch)return {};
    return {true,mode=="firstperson"||(mode=="auto"&&!fullBodyCamera),matchPalm?offset:0.f};
}
// Reject hidden, broken or detached arms instead of sending a stale transform
// to the solver. All values are copied on the game thread.
inline bool usable(const Frame& f,const Frame& body){
    if(!(f.origin.w>=0.05f&&f.origin.w<=10.f))return false;
    auto norm=[](Q v){return v.x*v.x+v.y*v.y+v.z*v.z;};
    for(auto v:{f.x,f.y,f.z})if(!(std::abs(norm(v)-1.f)<.1f))return false;
    auto a=f.origin,b=body.origin;
    return norm({a.x-b.x,a.y-b.y,a.z-b.z,0})<256.f*256.f;
}
inline bool redirect(Arm arm,Frame& body,const Frame* first){
    if(arm==Arm::none||!first||!usable(*first,body))return false;
    body=*first;
    return true;
}
inline Q endpoint(Arm arm,const SpherePair& shape,float palm){
    auto a=shape.a,b=shape.b;
    // Only extend the built-in wrist capsule. Custom volumes stay verbatim.
    if(arm==Arm::hand&&a.x==0&&a.y==0&&a.z==0&&a.w==2.15f&&b.x==0&&shape.scale==1){
        if(palm>7&&b.y==-.7f&&b.z==7&&b.w==2.4f)b.z=palm;
        // An older winning 00-Contact.ini may still use the original axis.
        if(palm>4&&b.y==4&&b.z==0&&b.w==1.75f)b.y=palm;
    }
    return b;
}
}
