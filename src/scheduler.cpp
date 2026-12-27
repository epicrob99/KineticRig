#include "scheduler.hpp"
#include <ppl.h>
#include <intrin.h>
#include <bit>
#include <cstring>
namespace kr {
namespace {
struct Scene {
    Arena& arena;
    History* history;
    Bounds* bounds;
    int groups;
    Filter filter;
    Bounds* clusters;
};
unsigned scalarMask(const Bounds& b,float x,float y,float z,float ex,float ey,float ez){
    unsigned hits=0;
    for(unsigned bits=b.mask;bits;bits&=bits-1){
        const int i=std::countr_zero(bits);
        if(b.lx[i]<=x+ex&&b.hx[i]>=x-ex&&b.ly[i]<=y+ey&&b.hy[i]>=y-ey&&
           b.lz[i]<=z+ez&&b.hz[i]>=z-ez)hits|=1u<<i;
    }
    return hits;
}
using R=float;
struct V {R x,y,z;};
inline V vec(R x,R y,R z){return {x,y,z};}
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,R b){return {a.x*b,a.y*b,a.z*b};}
inline Q pack(V v,R w){return {v.x,v.y,v.z,w};}
using std::abs;
using std::floor;
using std::ceil;
using std::sqrt;
#include "vector.inc"
#include "solve.inc"

void transform(Arena& a,int i){
    const auto& s=a.shapes[i];
    float k=maximum(.001f,1+(s.frame.origin.w-1)*s.tag.z);
    auto& volume=a.volumes[i];
    const auto first=endpoint(s.frame,s.a,k);
    // The built-in receivers are spheres with two identical endpoints.
    volume={first,std::memcmp(&s.a,&s.b,sizeof(Q))==0?first:endpoint(s.frame,s.b,k),s.tag};
    if(!finite3(xyz(volume.a))||!finite3(xyz(volume.b))||
       !std::isfinite(volume.a.w)||!std::isfinite(volume.b.w))volume={};
}
void group(Scene& s,int index){
    auto& b=s.bounds[index];
    int count=std::min(16,int(s.arena.control.w)-index*16);
    b.mask=(1u<<count)-1;
    V lo{INFINITY,INFINITY,INFINITY},hi{-INFINITY,-INFINITY,-INFINITY};
    for(int k=0;k<count;++k){
        int i=index*16+k;
        transform(s.arena,i);
        const auto& v=s.arena.volumes[i];
        // Allow several ULPs at large world coordinates. The shared narrow
        // phase makes the final decision for every possible intersection.
        float r=maximum(v.a.w,v.b.w)+.001f+1e-6f*std::max({abs(v.a.x),abs(v.a.y),abs(v.a.z),abs(v.b.x),abs(v.b.y),abs(v.b.z)});
        lo.x=std::min(lo.x,b.lx[k]=std::min(v.a.x,v.b.x)-r);
        lo.y=std::min(lo.y,b.ly[k]=std::min(v.a.y,v.b.y)-r);
        lo.z=std::min(lo.z,b.lz[k]=std::min(v.a.z,v.b.z)-r);
        hi.x=std::max(hi.x,b.hx[k]=std::max(v.a.x,v.b.x)+r);
        hi.y=std::max(hi.y,b.hy[k]=std::max(v.a.y,v.b.y)+r);
        hi.z=std::max(hi.z,b.hz[k]=std::max(v.a.z,v.b.z)+r);
    }
    auto& cell=s.clusters[index/16];
    int k=index%16;
    cell.lx[k]=lo.x;cell.hx[k]=hi.x;
    cell.ly[k]=lo.y;cell.hy[k]=hi.y;
    cell.lz[k]=lo.z;cell.hz[k]=hi.z;
    if(k==0)cell.mask=(1u<<std::min(16,s.groups-index))-1;
}
template<typename F> void chunks(int first,int end,int stride,F fn){
    auto work=[&](int k){
        int start=first+k*stride;
        for(int i=start,limit=std::min(start+stride,end);i<limit;++i)fn(i);
    };
    int count=(end-first+stride-1)/stride;
    if(count<=3)for(int k=0;k<count;++k)work(k);
    else concurrency::parallel_for(0,count,work);
}
}
bool currentPose(const Frame& basis,Q target,const Body& now,const Guards& g){
    V travel=xyz(now.target)-xyz(target);
    float ratio=basis.origin.w/now.basis.origin.w;
    return now.target.w==0&&usable(now.basis,now.target)&&ratio>=.67f&&ratio<=1.5f&&
        dot3(travel,travel)<=g.travel2&&turn(basis,now.basis)>std::max(g.asyncCos,g.resetCos);
}
static Pose transport(const Frame& basis,Q target,const Pose& pose,const Body& now,const Guards& g){
    if(pose.offset.w<0||!currentPose(basis,target,now,g))return rejected();
    if(sameBasis(basis,now.basis)&&pose.rx.x+pose.ry.y+pose.rz.z>=g.traceLimit)
        return pose;
    // Invert the Cayley transform, transport both components to the new basis.
    R trace=1+pose.rx.x+pose.ry.y+pose.rz.z;
    if(!(trace>.0001f))return rejected();
    V angle=vec(pose.rz.y-pose.ry.z,pose.rx.z-pose.rz.x,pose.ry.x-pose.rx.y)*(2/trace);
    V delta=xyz(pose.offset);
    if(g.rotate){
        angle=carry(basis,now.basis,angle);
        delta=carry(basis,now.basis,delta)*(basis.origin.w/now.basis.origin.w);
    }
    if(!finite3(angle)||!(dot3(delta,delta)<9801))return rejected();
    return makePose(delta,pose.offset.w,limitRotation(angle,g));
}
Pose delayedPose(const Body& old,const Pose& pose,const Body& now,const Guards& g){
    return transport(old.basis,old.target,pose,now,g);
}
Pose HeldPose::project(const Body& now,const Guards& g) const{
    return transport(basis,target,pose,now,g);
}
// Final pass uses the current animated distance. Run again on delivery because
// animation can change between solving and displaying an asynchronous packet.
static void protectChain(Arena& a,int i){
    float tolerance=a.guards.tolerance;
    auto spec=a.jobs[i].chain;
    int ids[]={i,int(spec.x),int(spec.y)};
    if(ids[1]<=i||ids[2]<=ids[1]||ids[2]>=int(a.control.y))return;
    bool valid=true;
    for(int k:ids)if(a.results[k].offset.w<0)valid=false;
    for(int t=1;valid&&tolerance>0&&t<3;++t){
        int p=ids[t-1],k=ids[t];
        auto& prev=a.jobs[p];auto& j=a.jobs[k];
        auto& out=a.results[k].offset;
        V rest=xyz(j.target)-xyz(prev.target);
        float length2=dot3(rest,rest);
        if(length2<.000001f)continue;
        // A child already inherits its parent's translation and rotation.
        V inherited=j.quality.w>0?zero():rotate3(prev.basis,xyz(a.results[p].offset))*prev.basis.origin.w;
        V actual=rest+rotate3(j.basis,xyz(out))*j.basis.origin.w-inherited;
        R along=dot3(actual,rest)/length2;
        R lengthRatio2=dot3(actual,actual)/length2;
        if(along>0&&2*along*along>=lengthRatio2&&lengthRatio2>=(1-tolerance)*(1-tolerance)&&
           lengthRatio2<=(1+tolerance)*(1+tolerance))continue;
        V side=actual-rest*along;
        // Restrict bends to 45 degrees, including collapsed or inverted links.
        float forward=maximum(.001f,along);
        float lateral2=dot3(side,side);
        if(lateral2>length2*forward*forward)side=side*(forward*sqrt(length2/lateral2));
        V direction=rest*forward+side;
        float stretch=sqrt(lengthRatio2);
        V projected=direction*(cap(stretch,1-tolerance,1+tolerance)*sqrt(length2/dot3(direction,direction)));
        V local=inverse3(j.basis,projected-rest+inherited)*(1/j.basis.origin.w);
        if(!(dot3(local,local)<9801))valid=false;
        else out=pack(local,out.w);
    }
    if(!valid)for(int k:ids)a.results[k]=rejected();
}
void protectChains(Arena& a){
    if(a.chains)chunks(0,int(a.control.y),128,[&](int i){protectChain(a,i);});
}
// Finish chains on the same worker as their poses. Only chains crossing a
// block boundary need to wait for the join. Chains are disjoint by design.
template<int stride,class Compute,class Finish>
static void poseBlocks(Arena& current,Compute compute,Finish finish){
    static_assert(stride>0&&stride<=64);
    uint64_t deferred[(BONES+stride-1)/stride];
    const int n=int(current.control.y),blocks=(n+stride-1)/stride;
    auto work=[&](int block){
        int first=block*stride,end=std::min(first+stride,n);
        for(int i=first;i<end;++i)compute(i);
        if(!current.chains)return;
        uint64_t mask=0;
        for(int i=first;i<end;++i){
            const auto spec=current.jobs[i].chain;
            if(!(spec.x>i))continue;
            if(spec.y<end)finish(i);
            else mask|=uint64_t(1)<<(i-first);
        }
        deferred[block]=mask;
    };
    if(blocks<=3)for(int k=0;k<blocks;++k)work(k);
    else concurrency::parallel_for(0,blocks,work);
    if(current.chains)for(int k=0;k<blocks;++k)
        for(auto bits=deferred[k];bits;bits&=bits-1)finish(k*stride+std::countr_zero(bits));
}
void deliverPoses(const Arena& solved,Arena& current){
    poseBlocks<64>(current,[&](int i){
        const auto& job=current.jobs[i];
        float slot=job.links.z;
        int prev=slot>=0&&slot<BONES?int(solved.bySlot[int(slot)])-1:-1;
        if(prev<0||job.links.w==0||solved.jobs[prev].links.w!=job.links.w||solved.jobs[prev].links.z!=slot){
            current.results[i]=rejected();return;
        }
        const auto& prior=solved.jobs[prev];
        const auto& pose=solved.results[prev];
        const auto& g=current.guards;
        // A successful solve already checked these exact axes and scale.
        // Translation, generation, current limits and reset flags can change.
        if(pose.offset.w>=0&&sameBasis(prior.basis,job.basis)&&
            pose.rx.x+pose.ry.y+pose.rz.z>=g.traceLimit){
            V delta=xyz(job.target)-xyz(prior.target);
            bool ok=job.target.w==0&&finite3(xyz(job.basis.origin))&&dot3(delta,delta)<=g.travel2&&
                turn(prior.basis,job.basis)>std::max(g.asyncCos,g.resetCos);
            current.results[i]=ok?pose:rejected();
        }else current.results[i]=delayedPose(prior,pose,job,g);
    },[&](int i){protectChain(current,i);});
}
Solver::Solver(bool scalar):filter(scalarMask),simd("Scalar"){
    if(scalar)return;
    int regs[4];__cpuid(regs,0);if(regs[0]<7)return;
    __cpuid(regs,1);
    if((regs[2]&0x18000000)!=0x18000000)return;
    auto xstate=_xgetbv(0);
    __cpuidex(regs,7,0);
    if((xstate&6)!=6||!(regs[1]&(1<<5)))return;
    filter=avx2;simd="AVX2";
    constexpr unsigned needed=(1u<<16)|(1u<<17)|(1u<<28)|(1u<<30)|(1u<<31);
    if((xstate&0xe6)==0xe6&&(unsigned(regs[1])&needed)==needed){
        filter=avx512;simd="AVX-512";
    }
}
bool Solver::solve(Arena& a){
    if(!(a.control.x>0&&a.control.x<=1&&a.control.y>=1&&a.control.y<=BONES&&a.control.z>=0&&a.control.z<=SHAPES&&
         a.control.w>=0&&a.control.w<=a.control.z))return false;
    int n=int(a.control.y),m=int(a.control.z),c=int(a.control.w);
    if(n!=a.control.y||m!=a.control.z||c!=a.control.w)return false;
    a.bySlot.fill(0);
    bool hasReceivers=false;
    for(int i=0;i<n;++i){
        const Q& link=a.jobs[i].links;
        if(!(link.z>=0&&link.z<BONES&&int(link.z)==link.z&&link.w>=0&&link.w<=16777216&&
            (link.y==0||(link.y>0&&link.x>=0&&link.x+link.y<=m&&
                         int(link.x)==link.x&&int(link.y)==link.y))))return false;
        auto& index=a.bySlot[int(link.z)];
        if(index)return false; // Simultaneous writes to one history are invalid.
        index=uint16_t(i+1);
        hasReceivers|=link.y>0;
    }
    // A source-only or receiver-only frame still integrates all springs
    // and lets existing contacts decay, without building unused geometry.
    if(!c||!hasReceivers)c=m=0;
    // The additional SIMD pass skips up to 256 sources per mask, in
    // original order. Use exactly the padded lower-level extents.
    Scene scene{a,memory.get(),bounds.get(),(c+15)/16,filter,clusters.get()};
    // Source groups and receiver transforms write disjoint volume ranges.
    const int sourceJobs=(scene.groups+3)/4;
    chunks(0,sourceJobs+(m-c+127)/128,1,[&](int job){
        if(job<sourceJobs){
            for(int i=job*4;i<std::min(scene.groups,job*4+4);++i)group(scene,i);
        }else{
            int begin=c+128*(job-sourceJobs);
            for(int i=begin;i<std::min(m,begin+128);++i)transform(a,i);
        }
    });
    poseBlocks<32>(a,[&](int i){simulate(scene,i);},
        [&](int i){constrain(scene,i);protectChain(a,i);});
    return true;
}
Pipeline::~Pipeline(){
    {std::lock_guard guard(lock);stopping=true;}
    wake.notify_all();thread.join();
}
void Pipeline::run(){
    std::unique_lock guard(lock);
    for(;;){
        wake.wait(guard,[&]{return stopping||completed<posted;});
        if(stopping)return;
        auto& f=slots[completed%2];
        guard.unlock();
        bool ok=false;
        auto begin=std::chrono::steady_clock::now();
        try{ok=solver.solve(*f.data);}catch(...){ok=false;}
        f.solveUs=int(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin).count());
        guard.lock();
        if(!ok){failed=true;wake.notify_all();return;}
        ++completed;wake.notify_all();
    }
}
bool Pipeline::full(){std::lock_guard guard(lock);return posted-taken==2;}
bool Pipeline::post(Packet& input){
    std::lock_guard guard(lock);
    if(failed||posted-taken==2)return false;
    input.posted=std::chrono::steady_clock::now();
    std::swap(slots[posted++%2],input);wake.notify_all();
    return true;
}
bool Pipeline::waitReady(){
    std::unique_lock guard(lock);
    return posted>taken&&wake.wait_for(guard,std::chrono::seconds(2),[&]{return failed||completed>taken;})&&!failed;
}
int Pipeline::receive(Packet& out,bool wait){
    std::unique_lock guard(lock);
    if(wait&&posted>taken&&!wake.wait_for(guard,std::chrono::seconds(2),[&]{return failed||completed>taken;}))return -1;
    if(failed)return -1;
    if(taken==completed){
        if(posted>taken&&std::chrono::steady_clock::now()-slots[taken%2].posted>std::chrono::seconds(2))return -1;
        return 0;
    }
    std::swap(out,slots[taken++%2]);
    return 1;
}
}
