#pragma once
#include "engine.hpp"
namespace kr::compat {
enum class Owner { local, gt, shape };
inline bool canPreviewGT(bool player,bool unique,bool female,bool child,uint32_t base){
    return (player||unique)&&female&&!child&&base&&(base>>24)!=0xff;
}
inline bool gtBody(std::string_view plugin,unsigned id){
    return plugin=="hdt smp object - simple.esp"&&(id==0x81A||id==0x837);
}
inline bool controller(std::string_view plugin,unsigned id){
    return plugin=="3bbb.esp"&&(id==0x801||id==0x803||id==0x805||id==0x80b||id==0x80c||
        (id>=0x81b&&id<=0x81f)||(id>=0x82a&&id<=0x847));
}
inline bool model(std::string path){
    std::replace(path.begin(),path.end(),'/','\\');
    path=lower(path);
    if(path=="!ube\\armor\\mu3b\\3bbbcollisionarmorp_1.nif"||path=="bhunp\\bhunpsmpmesh3bbbp_1.nif")return true;
    if(!path.starts_with("bhunp\\"))return false;
    for(char c='a';c<='d';++c)
        if(path==std::string("bhunp\\bhunpsmpmesh3bbb")+c+"_1.nif"||
           path==std::string("bhunp\\")+c+"\\baseshapefull_1.nif")return true;
    return false;
}
inline Owner owner(bool smp,bool gtInstalled,bool gtVisible,bool shapeInstalled,bool controllerWorn,bool native){
    if(!smp)return Owner::local;
    if(gtInstalled&&gtVisible)return Owner::gt;
    // Native 3BA already has a per-group mask. Preserve partial handoffs.
    if(shapeInstalled&&controllerWorn&&!native)return Owner::shape;
    return Owner::local;
}
inline bool sceneTransition(std::string_view name){
    return name=="OStim_Start"||name=="OStim_SceneChanged"||name=="OStim_End"||
        name=="ostim_thread_start"||name=="ostim_thread_scenechanged"||name=="ostim_thread_end";
}
inline bool safePose(const Pose& p){
    auto bounded=[](Q v,float limit){return std::abs(v.x)<=limit&&std::abs(v.y)<=limit&&std::abs(v.z)<=limit;};
    auto unit=[](Q v){return std::abs(v.x*v.x+v.y*v.y+v.z*v.z-1.f)<.02f;};
    return p.offset.w>=0&&std::isfinite(p.offset.w)&&bounded(p.offset,64)&&unit(p.rx)&&unit(p.ry)&&unit(p.rz);
}
}
