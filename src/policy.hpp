#pragma once
#include "engine.hpp"
#include <string_view>

namespace kr {
enum class Schedule { direct, asynchronous, adaptive };
struct Governor {
    float frameMs=0,mainUs=0,solveUs=0;
    int pressure=0,over=0,under=0,light=0;
    bool queued=true;
    static void smooth(float& mean,float sample){
        mean=mean>0 ? mean+(sample-mean)*.08f : sample;
    }
    void sampleFrame(float ms){
        if(ms>=1&&ms<=250)smooth(frameMs,ms);
    }
    void sampleSolve(int us){smooth(solveUs,float(std::max(1,us)));}
    void finish(int us,bool deferred,bool dynamic,int fps,int budget){
        smooth(mainUs,float(std::max(1,us)));
        if(!dynamic){pressure=over=under=0;return;}
        const float target=1000.f/fps;
        bool loaded=deferred||mainUs>budget||frameMs>target*1.08f;
        bool spare=!deferred&&mainUs<budget*.78f&&frameMs<=target*1.025f;
        over=loaded?over+1:0;
        under=spare?under+1:0;
        if(over>=12){pressure=std::min(3,pressure+1);over=0;}
        if(under>=90){pressure=std::max(0,pressure-1);under=0;}
    }
    bool choose(Schedule mode,int nodes,int budget,int fps){
        if(mode!=Schedule::adaptive){light=0;return queued=mode==Schedule::asynchronous;}
        // Switch promptly on load. Require a stable, measured light scene to go direct.
        float target=1000.f/fps;
        if(pressure||nodes>192||mainUs>budget*.8f||solveUs>budget*.3f||frameMs>target*1.05f){
            light=0;return queued=true;
        }
        if(nodes>0&&nodes<=128&&solveUs>0&&solveUs<budget*.2f&&
           mainUs<budget*.6f&&frameMs>0&&frameMs<=target*1.02f){
            if(++light>=45){light=0;queued=false;}
        }else light=0;
        return queued;
    }
    int detail(int tier,bool player) const {
        if(player)return 0;
        return std::min(2,tier+(pressure>=2?2:pressure));
    }
    int limit(int cap) const {
        // Protect the player and closest seven occupants even at maximum pressure.
        return pressure==3?std::min(cap,std::max(8,(cap+1)/2)):cap;
    }
};

enum class SbpStatus { off, missing, installed, rendererMissing, waiting, registered, sampled, stopped, unreadable };
inline const char* sbpText(SbpStatus s){
    switch(s){
    case SbpStatus::off:return "off";
    case SbpStatus::missing:return "absent";
    case SbpStatus::installed:return "installed, waiting for loaded module";
    case SbpStatus::rendererMissing:return "no compatible renderer";
    case SbpStatus::registered:return "registered, waiting for sampled frame";
    case SbpStatus::sampled:return "renderer sampled an SBP frame";
    case SbpStatus::stopped:return "stopped or renderer error";
    case SbpStatus::unreadable:return "no current session log";
    default:return "waiting for renderer evidence";
    }
}
// Consume complete lines in order. Startup and shutdown cancel earlier successes.
struct SbpEvidence {
    SbpStatus status=SbpStatus::waiting;
    void line(std::string_view s){
        auto has=[&](std::string_view t){return s.find(t)!=s.npos;};
        if(has("Soft body v"))status=SbpStatus::waiting;
        else if(has("vertex deformation unavailable")||has("provider unregistered")||
                has("unregister_provider returned")||has("publish_frame returned")||
                has("get_status returned")||has("sampled the zero-offset transition")||
                has("accepted a zero-offset sample")||has("Renderer: stopped drawing"))
            status=SbpStatus::stopped;
        else if(has("Community Shaders vertex deformation API v1 provider registered"))
            status=SbpStatus::registered;
        else if(has("Community Shaders v1 sampled its first Soft Body frame"))
            status=SbpStatus::sampled;
    }
};
struct Handoff {
    bool live=false;
    int left=0,range=0;
    const std::set<uint32_t>* exact=nullptr;
    // Candidates arrive in ascending distance order. Only supported rigs consume a place.
    bool take(uint32_t id,bool player,bool female,std::string_view body,float squared){
        if(!live)return false;
        if(!player&&exact)return exact->contains(id);
        if(!female||(body!="3ba"&&body!="ube"))return false;
        if(player)return true;
        if(left<=0||squared>float(range*range))return false;
        --left;return true;
    }
};
}
