#pragma once
#include "engine.hpp"
#include "filter.hpp"
#include <chrono>
#include <mutex>
#include <thread>
#include <condition_variable>
namespace kr {
bool currentPose(const Frame&,Q,const Body&,const Guards&);
Pose delayedPose(const Body&,const Pose&,const Body&,const Guards&);
// A held pose keeps its original reference frame. Reapplying it does not
// renew its timestamp or allow gradual drift past a safety limit.
struct HeldPose {
    Frame basis{};
    Q target{};
    Pose pose{};
    Pose project(const Body&,const Guards&) const;
};
void protectChains(Arena&);
// Only snapshots are accessed here. The game thread owns scene writes.
void deliverPoses(const Arena& solved,Arena& current);
struct Cadence {
    Q start{},angle{};
    float elapsed=0,phase=0,quiet=0,depth=0;
    uint8_t hz=0;
    bool receiver=false;
};
struct Solver {
    explicit Solver(bool scalar=false);
    Filter filter;
    const char* simd;
    bool solve(Arena&);
private:
    std::unique_ptr<Cadence[]> cadence=std::make_unique<Cadence[]>(BONES);
    std::unique_ptr<History[]> memory=std::make_unique<History[]>(BONES);
    std::unique_ptr<Bounds[]> clusters=std::make_unique<Bounds[]>((SHAPES+255)/256);
    std::unique_ptr<Bounds[]> bounds=std::make_unique<Bounds[]>((SHAPES+15)/16);
};
struct Packet {
    std::unique_ptr<Arena> data=std::make_unique<Arena>();
    unsigned epoch=0;
    int solveUs=0;
    std::chrono::steady_clock::time_point posted{};
};
// One producer on the game thread. Only the worker touches solver state.
// Swap ownership instead of copying arenas or retaining any Skyrim pointers.
class Pipeline {
    Solver& solver;
    Packet slots[2];
    uint64_t posted=0,completed=0,taken=0;
    std::mutex lock;
    std::condition_variable wake;
    bool stopping=false,failed=false;
    std::thread thread;
    void run();
public:
    explicit Pipeline(Solver& s):solver(s),thread([this]{run();}){}
    ~Pipeline();
    bool post(Packet&);
    int receive(Packet&,bool wait=false);
    bool full();
    bool waitReady();
};
}
