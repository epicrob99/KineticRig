#pragma once
#include "engine.hpp"
inline kr::Q replayPosition(const std::string& s,bool hands){
    using kr::Q;
    float sign=s.starts_with("R ")||s.starts_with("NPC R ")?1.f:-1.f;
    if(s.find("Breast")!=s.npos)return Q{sign*5,2.f*(s.back()-'2'),55,1};
    if(s.find("Hand")!=s.npos)return hands?Q{sign*9,0,55,1}:Q{sign*17,1,32,1};
    if(s.find("Forearm")!=s.npos)return Q{sign*15,-2,43,1};
    if(s.find("Butt")!=s.npos)return Q{sign*5,-5,32,1};
    if(s.find("Belly")!=s.npos)return Q{0,1,43,1};
    if(s.find("Thigh")!=s.npos)return Q{sign*5,s.find("Front")!=s.npos?2.f:-2.f,24,1};
    if(s.find("Calf")!=s.npos)return Q{sign*5,-2,11,1};
    return Q{sign,1,32,1};
}
