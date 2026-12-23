#pragma once
#include "engine.hpp"
#include <unordered_map>
#include <algorithm>
#include <cstdint>
#include <atomic>
#include <chrono>
#include <cmath>
#include <format>

namespace kr {
// A discarded task must not suppress future requests. A late task from an old
// load must never release the new session's reservation.
class TaskGate {
    std::atomic_uint64_t next{1},pending{0};
public:
    uint64_t claim(){
        if(pending.load())return 0;
        auto ticket=next.fetch_add(1);
        uint64_t idle=0;
        return pending.compare_exchange_strong(idle,ticket)?ticket:0;
    }
    bool current(uint64_t ticket)const{return ticket&&pending.load()==ticket;}
    void finish(uint64_t ticket){pending.compare_exchange_strong(ticket,0);}
    void reset(){pending=0;}
};

// A skipped-update setting can otherwise put *every* result beyond the age
// limit. Leave the safety checks intact and shorten the scheduling interval.
inline bool skipCapture(unsigned ticks,int skip,float elapsed){
    return ticks%(1+skip)!=0&&elapsed<.050f;
}
struct DeliveryHealth {
    int stale=0,liveFrames=0;
    bool requestQueue(bool requested){
        if(!requested){stale=liveFrames=0;return false;}
        if(liveFrames>0){--liveFrames;return false;}
        return true;
    }
    bool received(bool expired){
        stale=expired?stale+1:0;
        if(stale<3)return false;
        stale=0;liveFrames=60;
        return true;
    }
};
struct MotionCheck {
    using Clock=std::chrono::steady_clock;
    Clock::time_point start{};
    bool preview=false;
    int frames=0,fresh=0,held=0,missing=0,resets=0;
    int candidates=0,writes=0,nonzero=0,checked=0,replaced=0,worldMoved=0;
    float peak=0,worldPeak=0;
    struct Region {
        int writes=0;
        float travel2=0;
    };
    std::array<Region,RegionalDefaults::names.size()> regions{};
    std::unordered_map<unsigned,Q> firstOffset;
    void begin(Clock::time_point now,bool test){
        *this={};start=now;preview=test;
    }
    // Smooth, time-limited world-space drive. No edits to game objects or
    // settings here. Normal solver limits, ownership and delivery all apply.
    static float stimulus(float seconds){
        if(!(seconds>0&&seconds<3))return 0;
        float envelope=std::min({1.f,seconds*4,(3-seconds)*4});
        return 3.5f*envelope*std::sin(seconds*12.56637061f);
    }
    static float drive(int region,float pulse){
        // Preserve the chest test. Limit the input on softer single joints.
        constexpr std::array scale{1.f,.4f,.4f,1.f,1.f,.2f};
        static_assert(scale.size()==RegionalDefaults::names.size());
        return unsigned(region)<scale.size()?pulse*scale[region]:0.f;
    }
    void measure(int region,unsigned token,Q offset){
        if(unsigned(region)>=regions.size())return;
        // Measure each binding from its own first write so a fixed sag or
        // left/right rest difference cannot masquerade as movement.
        const auto& first=firstOffset.try_emplace(token,offset).first->second;
        float x=offset.x-first.x,y=offset.y-first.y,z=offset.z-first.z;
        auto& r=regions[region];
        ++r.writes;
        r.travel2=std::max(r.travel2,x*x+y*y+z*z);
    }
    std::string travel()const{
        std::string text="Player travel";
        for(size_t i=0;i<regions.size();++i){
            if(i%3==0)text+='\n';
            const auto& r=regions[i];
            text+=std::format("{} {}  ",RegionalDefaults::names[i],
                r.writes?std::format("{:.3f}",std::sqrt(r.travel2)):"--");
        }
        return text;
    }
    void applied(float distance2,float world2){
        ++writes;
        if(distance2>.000001f)++nonzero;
        if(world2>.000001f)++worldMoved;
        if(std::isfinite(distance2))peak=std::max(peak,distance2);
        if(std::isfinite(world2))worldPeak=std::max(worldPeak,world2);
    }
    std::string report()const{
        return std::format("Motion {} | frames {} fresh {} held {} missing {} resets {} | player chest writes {}/{} nonzero {} peak {:.4f} | world moved {} peak {:.4f} | changed before next capture {}/{}",
            preview?"test":"sample",frames,fresh,held,missing,resets,writes,candidates,nonzero,std::sqrt(peak),
            worldMoved,std::sqrt(worldPeak),replaced,checked);
    }
};
}
