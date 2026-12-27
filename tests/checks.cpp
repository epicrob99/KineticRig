#include "fit.hpp"
#include "capture.hpp"
#include "compat.hpp"
#include "addon.hpp"
#include "grip.hpp"
#include "motion_check.hpp"
#include "live_files.hpp"
#include "region_editor.hpp"
#include "smp_maps.hpp"
#include "ini_writes.hpp"
#include "options_ui.hpp"
#include "bone_editor.hpp"
#include <Windows.h>
#include "assignments.hpp"
#include "scheduler.hpp"
#include "sbp.hpp"
#include <sstream>
#include <cstring>
#include <thread>
#include <cstdio>
#include <iostream>
#include <chrono>
#include <stdexcept>
#include <fstream>
#include <random>
using namespace kr;
void check(bool ok,std::string why){if(!ok)throw std::runtime_error(why);}
Frame basis(){return {{0,0,0,1},{1,0,0},{0,1,0},{0,0,1}};}
void trajectory(Solver& cpu){
    auto a=std::make_unique<Arena>();
    constexpr int count=96;
    a->control={1.f/60,count,count*2,count};
    std::mt19937 rng(45);
    std::uniform_real_distribution<float> distribution(-3.5f,3.5f);
    float worst=0;
    for(int i=0;i<count;++i){
        auto& j=a->jobs[i];
        j.basis=basis();j.links={float(count+i),1,float(i),float(2000+i)};
        j.tune={1,120,0,0};j.gain={1,1,1};j.twist={.07f,.05f,.08f,1};
        j.low=j.pushLow={-4,-4,-4};j.high=j.pushHigh={4,4,4};
        j.spring=j.angular={160,220,280};j.drag=j.angularDrag={14,15,18};
        Q sphere{0,0,0,1};
        for(int k:{i,i+count}){
            auto& s=a->shapes[k];s={basis(),sphere,sphere,{float(k),1,1,0}};
            s.frame.origin.x=i*16.f;
        }
    }
    for(int frame=0;frame<240;++frame){
        for(int i=0;i<count;++i){
            auto& s=a->shapes[i];s.frame.origin.y=distribution(rng);
            s.frame.origin.z=distribution(rng);
            auto& j=a->jobs[i];j.target={i*16.f,0,0,frame==0?1.f:0.f};
        }
        check(cpu.solve(*a),"randomized CPU frames");
        for(int i=0;i<count;++i){
            auto& o=a->results[i];auto& p=a->shapes[i].frame.origin;
            float d=std::hypot(p.y,p.z),depth=std::max(0.f,2-d);
            float error=std::max({std::abs(o.offset.y+p.y*depth/d),std::abs(o.offset.z+p.z*depth/d),std::abs(o.offset.w-depth)});
            check(error<.0001f,"sphere contact oracle");worst=std::max(worst,error);
            auto& r=o.rx;
            check(std::abs(r.x*r.x+r.y*r.y+r.z*r.z-1)<.00001f,"rotation normalized");
        }
    }
    std::printf("PASS 23040 randomized CPU contacts, max component error %.8f\n",worst);
}
void advanced(Solver& cpu){
    auto a=std::make_unique<Arena>();
    a->control={1.f/60,1,4,3};
    auto& j=a->jobs[0];j.basis=basis();j.target.w=1;
    j.links={3,1,0,1024};j.tune={1,125,0,0};j.quality=qualityFor(0,4);
    j.low=j.pushLow={-5,-5,-5};j.high=j.pushHigh={5,5,5};
    Q point{0,0,0,1};
    for(int k=0;k<4;++k)a->shapes[k]={basis(),point,point,{float(k),0,1,0}};
    a->shapes[0].frame.origin.x=1;
    a->shapes[1].frame.origin.y=-1;
    a->shapes[2].frame.origin.x=200;
    auto run=[&](){check(cpu.solve(*a),"advanced dispatch");return a->results[0].offset;};
    auto p=run();
    check(std::abs(p.x+1)<.001f&&std::abs(p.y-1)<.001f,"orthogonal simultaneous contacts");
    std::swap(a->shapes[0],a->shapes[1]);p=run();
    check(std::abs(p.x+1)<.001f&&std::abs(p.y-1)<.001f,"order independence");
    a->shapes[0].frame.origin={-1,0,0,1};
    check(std::abs(run().x)<.001f,"opposing contacts");
    a->shapes[0].frame.origin={-200,0,0,1};
    a->shapes[1].a={1,-48,0,1};a->shapes[1].b={1,48,0,1};a->shapes[1].frame=basis();
    check(std::abs(run().x+1)<.001f,"large capsule");
    a->shapes[3].a={0,0,-32,1};a->shapes[3].b={0,0,32,1};
    check(std::abs(run().x+1)<.001f,"large target full scan");
    Solver scalar(true);
    std::mt19937 rng(955);
    std::uniform_real_distribution<float> coord(-38,38);
    a->control={1.f/60,1,129,128};j.links.x=128;
    for(int t=0;t<36;++t){
        for(int k=0;k<=128;++k){
            auto& s=a->shapes[k];s={basis(),{0,0,-2,4},{2,1,4,6},{float(k),0,1,0}};
            s.frame.origin={coord(rng)-55,coord(rng)+25,coord(rng),1};
        }
        auto fast=run();check(scalar.solve(*a),"scalar capsule test");auto brute=a->results[0].offset;
        check(std::abs(fast.x-brute.x)+std::abs(fast.y-brute.y)+std::abs(fast.z-brute.z)+std::abs(fast.w-brute.w)<.0001f,"SIMD versus scalar");
    }
    a->control={1.f/60,3,0,0};a->chains=true;
    for(int i=0;i<3;++i){
        auto& b=a->jobs[i];b.basis=basis();b.target.w=1;b.links={0,0,float(i),float(i+1)};
        b.gain.w=i==2?3.f:0;
    }
    j.chain={1,2,.2f,0};
    run();
    auto z=[&](int i){return a->results[i].offset.z;};
    check(z(0)>.5f&&z(2)<1.5f&&std::abs(z(0)+z(1)+z(2)-3)<.001f,"XPBD projection and centroid");
    j.chain.w=.1f;
    Pipeline queue(cpu);
    Packet input,out;
    std::swap(input.data,a);
    check(queue.post(input),"submit chain");
    input.data->jobs[2].gain.w=0;
    check(queue.receive(out,true)==1&&out.data->results[2].offset.z>2.8f,"input isolation and XPBD compliance");
    puts("PASS large shapes, tapered capsules, multi-contact, XPBD and queue isolation");
}
void compareSimd(){
    auto a=std::make_unique<Arena>(),baseline=std::make_unique<Arena>();
    Solver scalar(true),test;
    float worst=0;
    constexpr int n=131;
    a->control={1.f/60,n,3*n,2*n};a->chains=true;
    for(int i=0;i<n;++i){
        auto& j=a->jobs[i];j.basis=basis();j.links={float(2*n+i),1,float(i),float(5600+i)};
        j.quality={225,4};j.tune={1,75,.08f,0};j.response={0,.3f,.5f,1};
        j.spring=j.angular={190,185,190};j.drag=j.angularDrag={18,18,17};
        j.gain={1,1,1};j.spreadX={1,0,0};j.spreadY={0,1,0};j.spreadZ={0,0,1};
        j.rotX={0,1,0};j.rotZ={1,0,0};j.twist={.05f,.05f,.05f,1};
        j.low=j.pushLow=j.rotationLow={-4,-4,-4};j.high=j.pushHigh=j.rotationHigh={4,4,4};
        for(int k=0;k<3;++k){
            // Reverse source order to exercise block and tail masks.
            int slot=k==2?2*n+i:k*n+(n-1-i);
            auto& shape=a->shapes[slot];
            shape={basis(),{0,0,0,1},{0,0,1,1},{float(slot),0,1,0}};
            shape.frame.origin.x=float(7*i-455)+(k==0?1.2f:0);
            if(k==1)shape.frame.origin.y=1.7f;
            if(i%3==1)shape.b={.1f,.1f,.7f,.91f};
        }
    }
    a->jobs[64].chain={65,66,.045f,.0001f};
    for(int t=0;t<72;++t){
        if(t==23||t==43)std::swap(a->jobs[2],a->jobs[115]);
        for(int i=0;i<n;++i){
            float x=.08f*std::sin(float(t+i)*.27f);
            a->jobs[i].target={x,.22f*x,.33f*x,float(t==0)};
            if(t==15||t==34){
                auto& f=a->shapes[i].frame;
                f.x={0,-1,0};f.y={1,0,0};
            }
            a->shapes[i].frame.origin.z=x;
            a->shapes[i+n].frame.origin.y=1.7f+x;
        }
        baseline->control=a->control;baseline->chains=a->chains;
        std::copy_n(a->jobs,n,baseline->jobs);std::copy_n(a->shapes,3*n,baseline->shapes);
        check(scalar.solve(*baseline),"scalar reference");
        check(test.solve(*a),"SIMD replay");
        for(int i=0;i<n;++i){
            auto& p=a->results[i];auto& q=baseline->results[i];
            auto compare=[&](Q u,Q v){
                float e=std::abs(u.x-v.x)+std::abs(u.y-v.y)+std::abs(u.z-v.z)+std::abs(u.w-v.w);
                worst=std::max(e,worst);
                if(!(e<.002f))std::printf("Mismatch t %d i %d error %.7g\n",t,i,e);
                check(e<.002f,"scalar vs SIMD rotation or displacement");
            };
            compare(p.offset,q.offset);compare(p.rx,q.rx);compare(p.ry,q.ry);compare(p.rz,q.rz);
        }
    }
    Pipeline pipe(test);
    Packet first,second,out;
    *first.data=*a;first.epoch=31;
    *second.data=*a;second.epoch=32;
    check(pipe.post(first)&&pipe.post(second)&&pipe.full()&&!pipe.post(first),"two slot backpressure");
    first.data->control={};second.data->control={};
    for(unsigned epoch:{31u,32u}){
        check(pipe.receive(out,true)==1&&out.epoch==epoch&&out.data->control.y==n,"FIFO ownership");
        check(scalar.solve(*baseline),"queued reference");
        for(int i=0;i<n;++i)check(std::abs(out.data->results[i].offset.z-baseline->results[i].offset.z)<.002f,"queued history");
    }
    check(pipe.receive(out)==0&&test.solve(*a)&&scalar.solve(*baseline),"return to direct mode");
    for(int i=0;i<n;++i)check(std::abs(a->results[i].offset.z-baseline->results[i].offset.z)<.002f,"direct history");
    a->control.z=SHAPES+1;
    check(!test.solve(*a),"reject oversized frame");
    std::printf("PASS %s vs scalar, reordered slots, rotations, chain, two-frame queue and direct handoff, worst %.7g\n",test.simd,worst);
}
void packetChecks(){
    Solver scalar(true),fast,unfiltered(true);
    // Exercise both filter implementations against all sources, including
    // partial groups, a partial final cluster and large world coordinates.
    unfiltered.filter=[](const Bounds& b,float,float,float,float,float,float){return b.mask;};
    Packet packet;auto& a=*packet.data;
    a.control={1.f/60,1,260,259};
    auto& j=a.jobs[0];j.basis=basis();j.target.w=1;
    j.links={259,1,0,1};j.tune={1,30};j.quality=qualityFor(0,4);
    j.pushLow={-5,-5,-5};j.pushHigh={5,5,5};
    Q point{0,0,0,1};
    for(int i=0;i<260;++i){
        auto& s=a.shapes[i];s={basis(),point,point,{float(i),0,1,0}};
        s.frame.origin.x=500000.f+i*8;
    }
    for(int i:{0,15,16,127,254,255,256,258}){
        a.shapes[259].frame.origin.x=a.shapes[i].frame.origin.x+1;
        check(unfiltered.solve(a),"full contact scan");
        auto expected=a.results[0];
        check(expected.offset.w==1,"reference hit");
        for(auto solver:{&scalar,&fast})
            check(solver->solve(a)&&!std::memcmp(&expected,&a.results[0],sizeof(Pose)),"partial group contact");
    }
    j.target.w=0;
    const float hit=a.results[0].offset.x;
    a.control.w=0;
    check(fast.solve(a)&&a.results[0].offset.w==0&&a.results[0].offset.x>0&&a.results[0].offset.x<hit,
          "receiver without sources releases prior contact");
    const float release=a.results[0].offset.x;
    a.control.w=259;j.links.y=0;
    check(fast.solve(a)&&a.results[0].offset.w==0&&a.results[0].offset.x<release,
          "source-only frame continues release");
    j.links.y=1;j.target.w=1;
    a.shapes[258].a.w=NAN;
    check(fast.solve(a)&&a.results[0].offset.w==0,"invalid radius ignored");
    auto control=a.control;
    for(float dt:{0.f,-.01f,NAN,INFINITY}){
        a.control.x=dt;check(!fast.solve(a),"reject invalid timestep");
    }
    a.control=control;a.control.y=1.5f;check(!fast.solve(a),"reject fractional count");
    a.control=control;j.links.z=.5f;check(!fast.solve(a),"reject fractional slot");
    j.links.z=0;j.links.y=.5f;check(!fast.solve(a),"reject fractional shape span");
    j.links={0,0,0,1};a.control={1.f/60,161,0,0};a.chains=true;
    for(int i=0;i<161;++i){
        a.jobs[i]={};auto& job=a.jobs[i];job.basis=basis();job.target.w=1;
        job.links={0,0,float(i),float(i+1)};
    }
    for(int i:{0,30,63,95,126,158}){
        a.jobs[i].chain={float(i+1),float(i+2),.2f,0};
        a.jobs[i+2].gain.w=3;
    }
    for(int t=0;t<16;++t){
        check(fast.solve(a)&&a.results[0].offset.z>.5f,"solve disjoint chains");
        for(int i:{30,63,95,126,158})
            check(!std::memcmp(a.results,a.results+i,3*sizeof(Pose)),"cross-block chain matches local solve");
    }
    puts("PASS unfiltered contact reference, one-sided frames, malformed packets and cross-block solves");
}
void verify(Solver& cpu){
    advanced(cpu);
    auto a=std::make_unique<Arena>();a->control={1.f/60,1,2,1};
    auto& j=a->jobs[0];j.basis=basis();j.target.w=1;
    j.response={0,0,.55f,1};j.rotationLow={-3,-3,-3};j.rotationHigh={3,3,3};
    j.spreadX={1,0,0};j.spreadY={0,1,0};j.spreadZ={0,0,1};j.rotX={0,1,0};
    j.links={1,1,0,1};j.tune={1,120,0,0};j.gain={1,1,1};
    j.low=j.pushLow={-4,-4,-4};j.high=j.pushHigh={4,4,4};
    j.spring=j.angular={190,190,190};j.drag=j.angularDrag={18,18,18};
    j.twist={.1f,.1f,.1f,1};
    a->shapes[0]={basis(),{1,0,-2,1},{1,0,2,1},{1,1,1,1}};
    a->shapes[1]={basis(),{0,0,0,1},{0,0,0,1},{2,2,1,0}};
    auto run=[&](){check(cpu.solve(*a),"CPU solve");return a->results[0].offset;};
    auto p=run();check(std::abs(p.x+1)<1e-4&&p.w==1,"sphere capsule");
    a->shapes[1].a.y=-2;a->shapes[1].b.y=2;
    check(std::abs(run().x+1)<1e-4,"crossed capsules");
    a->shapes[0].tag.w=157;exclude(j,157,true);
    check(run().w>0,"self exclusion permits another actor");
    a->shapes[0].tag.x=2;
    check(run().w==0,"self exclusion");
    a->shapes[0].tag.x=1;exclude(j,157,false);
    check(run().w==0,"cross-actor exclusion beyond label 24");
    a->control.w=0;j.target.w=0;j.target.x=1;
    check(run().x<-.1f,"inertia");
    check(std::abs(a->results[0].rx.z)>0.00001f,"rotational response");
    j.target.x=2;j.links.w=2;
    check(run().x==0,"resumed bone resets previous CPU owner history");
    j.target.x=3;check(run().x<-.1f,"resumed motion");
    for(int i=0;i<120;++i)p=run();
    check(std::abs(p.x)<.001f,"settling");
    j.target.x=500;check(run().x==0,"teleport");
}
namespace fs=std::filesystem;
struct Installation {
    fs::path root=fs::temp_directory_path()/("kr-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::path folder=root/"KineticRig"/"Rigs";
    Installation(){
        if(!fs::create_directory(root))throw std::runtime_error("Test directory already exists");
        fs::create_directories(folder);
        fs::copy_file("settings/KineticRig.ini",root/"KineticRig.ini");
        fs::copy("presets",root/"KineticRig"/"Presets",fs::copy_options::recursive);
        for(auto& file:fs::directory_iterator("profiles"))fs::copy_file(file.path(),folder/file.path().filename());
    }
    ~Installation(){std::error_code ec;fs::remove_all(root,ec);}
};
void meshes(const fs::path& mods,const fs::path& path){
    Library lib;lib.load(path);
    for(auto& [name,file]:std::map<std::string,fs::path>{
        {"3ba","CBBE 3BA/CalienteTools/BodySlide/ShapeData/SE 3BBB Amazing/SE 3BBB Body Amazing v2.nif"},
        {"ube","UBE 2.0/CalienteTools/BodySlide/ShapeData/UBE SE 2.0 Release Body/UBE SE 2.0 Release Body.nif"}}){
        std::ifstream mesh(mods/file,std::ios::binary);
        check(bool(mesh),"mesh missing "+file.string());
        std::string bytes((std::istreambuf_iterator<char>(mesh)),{});
        int count=0;
        for(auto& r:lib.bind({true,false,.5f,0,"",{},name},{}))if(r.moving){
            auto size=uint32_t(r.name.size());
            auto nifString=std::string(reinterpret_cast<const char*>(&size),4)+r.name;
            check(bytes.find(nifString)!=bytes.npos,name+" missing NIF name "+r.name);
            ++count;
        }
        check(count==19,"expected 19 mapped nodes per body");
        std::printf("PASS %s %d/%d simulated names in %s\n",name.c_str(),count,count,file.filename().string().c_str());
    }
}
void gripChecks(std::istream& config){
    using namespace kr::grip;
    auto p=read(config,false,true);
    check(p.active&&p.firstPerson&&p.palm==7,"GRIP default camera policy");
    config.clear();config.seekg(0);
    check(!read(config,true,true).firstPerson,"GRIP full-body camera");
    auto policy=[](std::string text){
        std::istringstream stream("[Touch]\n"+text);
        return read(stream,true,true);
    };
    check(!policy("FirstPersonArm=Body").firstPerson&&!policy("FirstPersonArm=Both").firstPerson,"single body source");
    check(policy("FirstPersonArm = FirstPerson ; override").firstPerson,"explicit first person");
    check(!policy("Enabled=false").active&&!policy("[General]\nEnabled=0").active,"disabled GRIP");
    check(!policy("HandOffset=nan").palm&&policy("HandOffset=999").palm==10,"bounded reach");
    auto flags=update(update(0,"GRIP_Touch"),"GRIP_Grab");
    flags=update(flags,"GRIP_TouchEnd");
    check(flags==grab&&update(flags,"GRIP_Release")==0&&update(0,"GRIP_Mood")==0,"GRIP overlapping events");
    auto b=basis(),bad=basis();
    bad.origin.w=0;
    check(!redirect(Arm::hand,b,&bad)&&!redirect(Arm::hand,b,nullptr),"missing and hidden arms");
    bad=basis();bad.origin.z=500;
    check(!redirect(Arm::forearm,b,&bad),"stale arm");
    bad=basis();bad.x.x=NAN;
    check(!redirect(Arm::hand,b,&bad)&&!redirect(Arm::none,b,&b),"nonfinite and non-arm nodes");
    check(classify("npc r forearm [rlar]")==Arm::forearm&&classify("npc l hand [lhnd]")==Arm::hand,"arm names");
    puts("PASS GRIP camera selection, event transitions, bounds and fallback");
}
// A wrist can be well outside the breast sphere even while the palm rests
// against it. Rotate the XP32 local +Z axis across the chest in world X.
void armContacts(Solver& cpu,Arena& a,const std::vector<Rule>& rules){
    auto find=[&](const std::string& name)->const Rule&{
        auto it=std::ranges::find(rules,name,&Rule::name);
        check(it!=rules.end(),"missing "+name);
        return *it;
    };
    for(std::string side:{"L","R"})for(bool hand:{true,false}){
        auto& receiver=find(side+" Breast02");
        auto& arm=find("NPC "+side+(hand?" Hand ["+side+"Hnd]":" Forearm ["+side+"Lar]"));
        check(arm.source&&receiver.moving&&receiver.affected,"arm and chest roles");
        auto capsule=arm.geometry.at(0),sphere=receiver.geometry.at(0);
        auto old=hand?SpherePair{{0,0,0,2.15f},{0,4,0,1.75f}}:SpherePair{{0,1,0,2},{0,7,0,1.85f}};
        auto pose=basis();
        pose.x={0,0,1};pose.z={-1,0,0};
        pose.origin={hand?-7.f:-12.f,hand?4.2f:3.7f,0,1};
        for(float actor:{1.f,2.f})for(int fps:{30,60,120}){
            a.control={1.f/fps,1,2,1};
            auto& j=a.jobs[0];j=receiver.body;j.basis=basis();
            j.quality=qualityFor(0,4);j.quality.z=1;j.links={1,1,0,561};j.target.w=1;
            if(receiver.ignoreSelf.contains(lower(arm.name)))exclude(j,1,true);
            if(receiver.ignore.contains(lower(arm.name)))exclude(j,1,false);
            auto& src=a.shapes[0];
            src={pose,old.a,old.b,{actor,1,1,1}};
            a.shapes[1]={basis(),sphere.a,sphere.b,{1,2,1,2}};
            check(cpu.solve(a)&&a.results[0].offset.w==0,"old off-axis capsule should miss");
            j.target.w=0;
            src.a=capsule.a;src.b=capsule.b;
            for(int i=0;i<fps/2;++i)check(cpu.solve(a),"held arm contact");
            auto p=a.results[0].offset;
            check(p.w>0&&p.y<-.15f&&p.y>=j.pushLow.y,"palm or forearm should displace breast");
            src.frame.origin.y=20;
            for(int i=0;i<fps;++i)check(cpu.solve(a),"arm release");
            check(a.results[0].offset.w==0&&std::abs(a.results[0].offset.y)<.001f,"arm contact settles");
        }
    }
    puts("PASS bilateral rotated palms/forearms, self and cross-actor chest contact, release at 30/60/120 FPS");
}
void walking(Solver& cpu,const std::filesystem::path& path,std::string body){
    Library lib;lib.load(path);
    auto rules=lib.bind({true,false,.3f,0,"",{},body},{});
    std::printf("%s walking on %s\n",body.c_str(),cpu.simd);
    auto a=std::make_unique<Arena>();
    armContacts(cpu,*a,rules);
    auto center=std::ranges::find(rules,"L Breast02",&Rule::name);
    auto hand=std::ranges::find(rules,"NPC L Hand [LHnd]",&Rule::name);
    check(center!=rules.end()&&hand!=rules.end()&&center->affected&&hand->source,"profile collision roles");
    auto& j=a->jobs[0];j=center->body;j.basis=basis();j.links={1,1,0,501};j.target.w=1;
    auto palm=hand->geometry.at(0),target=center->geometry.at(0);
    a->control={1.f/60,1,2,1};
    a->shapes[0]={basis(),palm.a,palm.b,{1,0,1,0}};
    a->shapes[0].frame.origin.x=target.a.w+palm.a.w-.8f;
    a->shapes[1]={basis(),target.a,target.b,{1,1,1,1}};
    check(cpu.solve(*a)&&a->results[0].offset.x<-.01f&&a->results[0].offset.x>=j.pushLow.x,"native hand contact");
    a->shapes[0].frame.origin.x=40;j.target.w=0;
    for(int frame=0;frame<60;++frame)check(cpu.solve(*a),"release contact");
    check(std::abs(a->results[0].offset.x)<.001f,"no lingering push");
    puts("PASS native hand capsule response and release");
    // A player wrist on the body rig is far from the NPC. Only the
    // first-person palm reaches the NPC on this frame.
    auto arm=grip::classify(lower(hand->name));
    auto& source=a->shapes[0];source.tag.x=2;
    source.frame=basis();source.frame.origin.x=60;
    j.target.w=1;
    check(cpu.solve(*a)&&a->results[0].offset.w==0,"third-person hand missed");
    auto first=basis();first.origin.x=target.a.w+palm.b.w-.45f;first.origin.y=.7f;first.origin.z=-10;
    check(grip::redirect(arm,source.frame,&first),"first-person arm selected");
    check(cpu.solve(*a)&&a->results[0].offset.w==0,"short wrist capsule missed");
    source.b=grip::endpoint(arm,palm,10);
    check(source.b.z==10&&cpu.solve(*a)&&a->results[0].offset.x<-.01f,"GRIP player palm hit NPC");
    auto custom=palm;custom.b.z=5;
    check(grip::endpoint(arm,custom,10).z==5&&grip::endpoint(grip::Arm::forearm,palm,10).z==7,"custom shape retained");
    check(grip::endpoint(arm,palm,5).z==7,"GRIP must not shorten resting palm");
    check(grip::endpoint(arm,{{0,0,0,2.15f},{0,4,0,1.75f}},7).y==7,"legacy GRIP extension");
    source.b=grip::endpoint(arm,palm,0);
    j.target.w=0;
    for(int i=0;i<60;++i)check(cpu.solve(*a),"GRIP release");
    check(std::abs(a->results[0].offset.x)<.001f,"GRIP no residual push");
    puts("PASS GRIP first-person cross-actor palm contact and release");
    int count=0;
    for(auto& r:rules)if(r.name.starts_with("L Breast0")&&r.moving){
        auto& j=a->jobs[count];j=r.body;j.basis=basis();j.links={0,0,float(count),float(4000+count)};
        ++count;
    }
    check(count==3,"three paired chest groups");
    a->chains=true;a->jobs[0].chain={1,2,lib.slack,lib.compliance};
    for(int fps:{30,60,120}){
        a->control={1.f/fps,3,0,0};
        float peak=0,rest=0,steady=0,turn=0;
        for(int frame=0;frame<6*fps;++frame){
            float t=float(frame)/fps;
            for(int i=0;i<count;++i)a->jobs[i].target={0,130*std::min(t,4.f),t<2?1.4f*std::sin(t*12.566371f):0,frame==0?1.f:0.f};
            check(cpu.solve(*a),"walking dispatch");
            for(int i=0;i<count;++i){
                auto& p=a->results[i];
                float distance=std::hypot(p.offset.y,p.offset.z-a->jobs[i].gain.w);
                check(std::isfinite(distance),"finite walk");
                if(t>=1&&t<2){peak=std::max(peak,distance);turn=std::max(turn,std::abs(p.ry.z));}
                if(t>3.75f&&t<4)steady=std::max(steady,distance);
                if(t>5.75f)rest=std::max(rest,distance);
            }
        }
        check(peak>.03f&&peak<.6f&&turn<.1f&&rest<.03f&&steady<.03f,"motion limits, settling and uniform travel");
        std::printf("%d fps walk peak %.5f rotation %.5f constant speed %.5f rest %.5f\n",fps,peak,turn,steady,rest);
    }
}
void nativeProfiles(){
    Installation install;
    auto root=install.root,folder=install.folder;
    Library lib;
    ActorInfo a{true,false,.5f,0,"NordRace",{},"3ba"};
    auto select=[&](std::string name,Options opt={}){
        for(auto& r:lib.bind(a,opt))if(r.name==name)return r;
        return Rule{};
    };
    auto load=[&](){
        lib.load(root);
        check(lib.profiles.size()==11&&lib.warnings.empty(),"standalone rigs and four presets");
        check(lib.mesh&&lib.async&&lib.contacts==4&&std::abs(lib.compliance-.00012f)<1e-7f,"native solver settings");
        check(lib.normalCount==256&&lib.combatCount==256&&lib.collisionDistance==900&&lib.slots==std::vector<int>{32},"native population");
        auto center=select("L Breast02");
        check(center.source&&center.moving&&center.affected&&center.geometry.size()==1&&
              std::abs(center.geometry[0].a.w-2.825f)<.001f&&center.ignoreSelf.contains("r breast02"),"standalone contact");
        check(select("NPC L Hand [LHnd]").source&&!select("NPC L Hand [LHnd]").moving,"hand contact");
        check(!select("NPC L Breast").moving,"no legacy stack");
    };
    load();
    // Synthetic sentinels only, never access installed third-party presets.
    for(auto name:{"CBPCSystem.ini","CBPCSlotsConfig.txt","CBPConfig.txt","CBPCMasterConfig.txt","CBPCollisionConfig.txt"}){
        std::ofstream(root/name)<<"[Population]\nActors=1\nArmorSlots=35\n[bad]\n";
    }
    std::ofstream(folder/"CBPCSystem.ini")<<"[Profile]\nFormat=1\nPriority=99\n[Tune *]\nSimulate=0\n";
    std::ofstream(root/"KineticRig.ini",std::ios::app)<<"\n[Rig]\nReadCBPC=1\n";
    fs::create_directory(root/"KineticRig"/"Profiles");
    std::ofstream(root/"KineticRig"/"Profiles"/"10-3BA.ini")<<"[Match]\nBody=3BA\n[Bone *]\nSimulate=0\n";
    load();
    check(detectBody("00UBE_NordRaceVampire","",true)=="ube"&&detectBody("","UBE_AllRace.esp",true)=="ube"&&
          detectBody("NordRace","Skyrim.esm",true)=="3ba"&&detectBody("","",false)=="generic","body detection");
    auto chest=select("R Breast02");
    Options opt;opt.motion={"support",1};opt.collision={"Fit",1};
    auto scaled=select("R Breast02",opt);
    check(std::abs(scaled.body.response.w-chest.body.response.w*.3f)<.001f&&
          std::abs(scaled.geometry[0].a.w-chest.geometry[0].a.w*1.25f)<.001f,"named native channels");
    opt.stopped.insert("r breast02");
    check(!select("R Breast02",opt).moving&&select("R Breast02",opt).source&&select("L Breast02",opt).moving,"native stop");
    for(auto name:{"3ba","ube","bhunp"}){
        a.body=name;a.weight=0;
        auto small=select("L Breast02");
        a.weight=1;
        auto large=select("L Breast02");
        check(large.moving&&large.geometry.at(0).a.w>small.geometry.at(0).a.w,"body weight");
        a.armor=1;auto clothes=select("L Breast02");
        check(clothes.body.response.w==large.body.response.w,"clothes leave actor motion alone");
        a.armor=0;
    }
    a.body="ube";a.weight=.5f;
    check(select("R Breast02").body.gain.z!=chest.body.gain.z,"UBE distinct tuning");
    a.female=false;
    check(select("L Breast02").name.empty()&&select("NPC R Hand [RHnd]").source,"sex isolation");
    a.female=true;
    std::ofstream(folder/"99-Typo.ini")<<"[Profile]\nFormat=1\nBoddy=3BA\n[Tune *]\nSimulate=0\n";
    std::ofstream(folder/"98-Unknown.ini")<<"[Profile]\nFormat=9\n[Tune *]\nSimulate=0\n";
    std::ofstream(folder/"95-Test.ini")<<"[Profile]\nFormat=1\nBody=UBE\nActor=NPC\nPriority=95\nFaction=Test.esp|000810\n"
        "[Tune Chest.*]\nFrequencyHz=2,3,4\nDampingRatio=1\nMotion=0.2 | 0.6\nClearShapes=1\nCapsule=0,0,0,2 & 1,2,3,4 | 0,1,2,4 & 5,6,7,8\n"
        "[Group Accessory]\nNodes=Extra Node\nSimulate=1\nSource=1\nSphere=1,2,3,4\n";
    std::ofstream(root/"KineticRig.ini",std::ios::app)<<"[Population]\nArmorSlots=32,35,47,61,88\nActors=80\nSkipUpdates=2\n";
    lib.load(root);
    check(lib.warnings.size()==2&&lib.profiles.size()==12&&select("R Breast02").moving,"invalid selector and version rejected");
    check(lib.slots==std::vector<int>{32,35,47,61}&&lib.normalCount==80&&lib.skip==2,"native actor controls");
    check(select("Extra Node").name.empty()&&lib.factions.size()==1,"faction selector");
    a.factions.insert("test.esp|000810");
    auto l=select("L Breast01");
    check(std::abs(l.body.response.w-.4f)<.001f&&std::abs(l.body.drag.z-50.2655f)<.001f,"native Hz and weight curve");
    check(l.geometry.size()==1&&l.geometry.at(0).b.w==6&&select("Extra Node").source,"native custom shapes");
    a.player=true;check(select("Extra Node").name.empty(),"player isolation");
    puts("PASS native-only discovery, conflicting files ignored, body, weight, armor, slots, channels, shapes, stop and selectors");
}
struct CachedNode {Rule rule;std::string key;int slot=-1;};
void switches(){
    Options api;
    check(api.mix("A",.25f,"B",1)&&!api.mix("X",1,"Y",2)&&api.motion.key=="A","atomic rig channels");
    check(api.volume("L Hand",1,{1,2,3,4},1,false),"custom sphere");
    check(!api.volume("L Hand",1,{1,2,3,-1},1,false)&&api.extras.begin()->second.pair.a.w==4,"reject malformed volume");
    check(api.volume("L Hand",1,{1,2,3,4,5,6,7,8},.7f,false)&&api.extras.size()==1&&api.extras.begin()->second.pair.b.w==8,"replace with capsule");
    check(api.volume("l hand",1,{},1,false,true)&&api.extras.empty(),"remove volume");
    unsigned char raw[12]={0,0x38,0,0x34,0,0x30,0,0x30,18,36,13,25};
    check(packedWeight(raw,18)==.5f&&packedWeight(raw,36)==.25f&&packedWeight(raw,25)==.125f&&!packedWeight(raw,2),"packed weights");
    MotionMask alias;alias.set("NPC R RearCalf [LrClf]",false);
    check(!alias.allows("npc r rearcalf [rrclf]"),"BHUNP controller alias");
    DeliveredPoses delivered;delivered.remember(11,27,13);
    check(delivered.lookup(11,27)==13&&delivered.lookup(11,28)<0&&delivered.lookup(12,27)<0&&delivered.lookup(11,27,{80,0,0,0})<0,"stale async result");
    delivered.clear();check(delivered.lookup(11,27)<0,"retired generation");
    check(detailLevel(4000000,true,480,1200)==0&&detailLevel(481*481,false,480,1200)==1&&
          detailLevel(1201*1201,false,480,1200)==2&&qualityFor(2,4).y==1&&qualityFor(1,4).x==120,"distance budget");
    MotionMask first,second;
    std::vector<CachedNode> bones(3);
    bones[0].key="l breast01";bones[1].key="r breast01";bones[2].key="disabled";
    bones[0].rule.moving=bones[1].rule.moving=bones[0].rule.source=true;
    int token=0,stops=0;
    auto sync=[&]{first.sync(bones,[&](auto& b){b.slot=++token;},[&](auto& b){b.slot=-1;++stops;});};
    check(first.set("L Breast01",false)&&!first.set("l breast01",false),"duplicate ignored");
    sync();
    check(second.allows(bones[0].key)&&bones[0].slot==-1&&bones[1].slot==1,"pre-bind stop and actor isolation");
    first.set("L BREAST01",true);sync();
    check(bones[0].slot==2&&bones[1].slot==1&&bones[2].slot<0,"restart only eligible bone");
    first.set("L Breast01",false);first.set("L Breast01",true);sync();
    check(token==2&&stops==0,"opposing requests before collection");
    check(!MotionMask::valid({})&&!MotionMask::valid({"left"," "})&&
          !MotionMask::valid(std::vector<std::string>(129,"x")),"invalid batch");
    std::vector<std::string> group{"L Breast01","R Breast01","Disabled","Missing"};
    check(MotionMask::valid(group)&&first.batch(group,false)&&!first.batch(group,false),"idempotent batch");
    sync();sync();
    check(stops==2&&bones[0].rule.source,"stop once and keep collider");
    first.set("",false);first.batch(group,true);sync();
    check(token==2,"actor-wide pause has precedence");
    first.set("",true);sync();
    check(token==4&&bones[2].slot<0,"batch resumes eligible bones only");
    puts("PASS cached handoffs, duplicates, actor isolation, global pause and batch validation");
}
void handoffTiming(const Library& lib){
    const std::vector<std::string> names{"L Breast01","L Breast02","L Breast03","R Breast01","R Breast02","R Breast03",
        "NPC L Butt","NPC R Butt","NPC Belly","HDT Belly","NPC L FrontThigh","NPC R FrontThigh",
        "NPC L RearThigh","NPC R RearThigh","NPC L RearCalf [LrClf]","NPC R RearCalf [RrClf]",
        "NPC L Pussy01","NPC R Pussy01","NPC L Pussy02","NPC R Pussy02","NPC Pelvis [Pelv]","VaginaB1","Clitoral1"};
    ActorInfo actor{true,false,.3f,0,"NordRace",{},"3ba"};
    std::vector<CachedNode> bones;
    for(auto& r:lib.bind(actor,{}))bones.push_back({r,lower(r.name),r.moving?1:-1});
    using Clock=std::chrono::steady_clock;
    std::vector<double> oldTimes,newTimes;
    Options oldMask,newMask;
    for(int i=0;i<210;++i){
        bool run=i%2!=0;
        auto before=Clock::now();
        oldMask.batch(names,run);
        auto full=lib.bind(actor,oldMask);
        auto middle=Clock::now();
        newMask.batch(names,run);
        MotionMask pending=newMask;
        pending.sync(bones,[](auto& b){b.slot=1;},[](auto& b){b.slot=-1;});
        auto after=Clock::now();
        if(i>=10){
            oldTimes.push_back(std::chrono::duration<double,std::micro>(middle-before).count());
            newTimes.push_back(std::chrono::duration<double,std::micro>(after-middle).count());
        }
        for(auto& b:bones){
            auto it=std::ranges::find(full,b.rule.name,&Rule::name);
            check((b.slot>=0)==(it!=full.end()&&it->moving),"handoff matches complete profile bind");
            check(b.rule.source==(it!=full.end()&&it->source),"source retained after handoff");
        }
    }
    std::ranges::sort(oldTimes);std::ranges::sort(newTimes);
    std::printf("PASS 200 alternating 23-name handoffs, profile rebind median %.2f us, cached mask median %.2f us (host rules only)\n",oldTimes[100],newTimes[100]);
}
void fitFixtures(const fs::path& path,const fs::path& root){
    Library lib;lib.load(root);std::ifstream in(path);
    float first=0;int files=0;
    for(std::string line;std::getline(in,line);){
        std::istringstream header(line);std::string type,shape;unsigned vertices,groups;
        check(bool(header>>type>>shape>>vertices>>groups)&&bodyMesh(shape,vertices)==type,"mesh detection");
        auto rules=lib.bind({true,false,.5f,0,"",{},type},{});
        unsigned fitted=0;float radius=0;
        for(unsigned i=0;i<groups;++i){
            std::string node;std::getline(in,node);
            auto match=std::ranges::find(rules,node,&Rule::name);
            std::getline(in,line);std::istringstream values(line);float x,y,z,w;Cloud samples;
            while(values>>x>>y>>z>>w)samples.add(x,y,z,w);
            if(match==rules.end()||!match->fit)continue;
            auto pair=match->geometry.at(0);
            if(samples.fit(pair,lib.fitStrength)){
                ++fitted;
                if(node=="L Breast02")radius=pair.a.w;
            }
        }
        check(fitted>=9&&radius>0,"weighted vertex coverage");
        if(type=="3ba"){
            if(first)check(std::abs(first-radius)>.005f,"applied TRI morph changes fitted radius");
            first=radius;
        }
        std::printf("PASS %s %u vertices %u fitted regions center radius %.4f\n",type.c_str(),vertices,fitted,radius);
        ++files;
    }
    check(files==5,"expected 4 references and 1 TRI variation");
}
void armorTests(){
    Installation install;
    auto dir=install.root/"KineticRig"/"Assignments";
    fs::create_directory(dir);
    fs::copy_file("assignments/00-Armor.ini",dir/"00-Armor.ini");
    Library lib;lib.load(install.root);
    Assignments config;
    auto resolve=[](const FormToken& token)->ResolvedForm{
        if(token.plugin=="Tiny.esl")return {Target::armor,0xfe012000u|token.local(true)};
        if(token.id==0x800)return {Target::keyword,0x800};
        if(token.id==0x13ba2)return {Target::base,token.id};
        if(token.id==0x12e49||token.id==0x3619e)return {Target::armor,token.id};
        return {};
    };
    config.load(dir,lib,resolve);
    auto& rules=config.armor;
    check(lib.warnings.empty()&&rules.keywords.size()==14,"default armor mappings");
    using Tier=ArmorTier;
    auto worn=[&](Tier native,uint32_t id,std::initializer_list<const char*> tags){
        ArmorRules::Patch match;
        for(auto name:tags)rules.match(match,0,name);
        return rules.classify(id,native,match);
    };
    auto apply=[&](ActorInfo& a,WornArmor gear){rules.apply(a,gear,"gentle.ini");};
    for(auto body:{"3ba","ube","bhunp","generic"}){
        ActorInfo a{true,false,.5f,0,"",{},body};
        auto spring=[&](){
            for(auto& r:lib.bind(a,{}))if(r.name=="L Breast02"||r.name=="NPC L Breast")return r.body.spring.x;
            throw std::runtime_error("missing moving chest");
        };
        apply(a,{});float individual=spring();
        for(bool open:{false,true}){
            auto gear=[&](Tier t){return open?worn(t,1,{"sLa_ArmorHalfNakedBikini"}):worn(t,1,{});};
            apply(a,gear(Tier::clothes));
            check(a.preset=="gentle.ini"&&spring()==individual&&!a.motionOff,"clothes retain individual");
            apply(a,gear(Tier::light));
            check(a.preset==(open?"medium.ini":"firm.ini")&&!a.motionOff,"light armor action");
            float expected=(open?3.5f:4.2f)*6.2831853f;
            check(std::abs(spring()-expected*expected)<.002f,"actual light preset frequency");
            for(auto t:{Tier::medium,Tier::heavy}){
                apply(a,gear(t));
                if(open){
                    check(!a.motionOff&&a.preset=="firm.ini"&&spring()>individual,"revealing medium and heavy");
                }else{
                    Options extra;extra.volume("Added",0,{0,0,0,1},1,true,false);
                    auto bones=lib.bind(a,extra);
                    check(a.motionOff&&!bones.empty()&&std::ranges::all_of(bones,[](auto& r){
                        return !r.moving&&!r.affected&&r.source;
                    }),"covered medium and heavy stop all motion, retain animated sources");
                }
                apply(a,gear(Tier::clothes));
                check(a.preset=="gentle.ini"&&spring()==individual&&!a.motionOff,"restored actor tuning");
            }
        }
    }
    auto medium=worn(Tier::light,1,{"ArmorMedium","AND_ArmorTop_NoCover"});
    check(medium.tier==Tier::medium&&medium.revealing,"keyword classification");
    WornArmor pieces=medium;
    pieces.consider(worn(Tier::heavy,2,{}));
    pieces.consider(worn(Tier::heavy,3,{"SLA_ArmorTransparent"}));
    check(pieces.id==2&&!pieces.revealing,"strongest and covered tie");
    pieces=medium;pieces.consider(worn(Tier::medium,4,{}));
    check(pieces.id==4&&!pieces.revealing,"covered tie in reverse order");
    std::ofstream(dir/"90-Custom.ini")<<"ArmorRule = Light | Individual, Gentle\n"
        "Group = Favorites | Armor:0x12E49~Skyrim.esm, Armor:0xFE000801~Tiny.esl\n"
        "ArmorType = Medium | #Favorites\nCoverage = Covered | #Favorites\n"
        "Coverage = Revealing | Keyword:MyTag, Keyword:0x800\n"
        "Coverage = Covered | Keyword:Special\nArmorType = Light | Keyword:MyTag\n"
        "ArmorPreset = Default | Keyword:Restore\nArmorPreset = Individual | Armor:0x12E49~Skyrim.esm\n"
        "ArmorPreset = Auto | Armor:0x801~Tiny.esl\nArmorPreset = Off | Armor:0x3619E~Skyrim.esm\n";
    config.load(dir,lib,resolve);
    check(lib.warnings.empty(),"read user rules");
    ActorInfo a{true,false,.5f,0,"",{},"3ba"};
    apply(a,worn(Tier::heavy,0x12e49,{"MyTag","Restore"}));
    check(a.armor==int(Tier::medium)&&!a.revealing&&a.preset=="gentle.ini","item overrides tags independently");
    apply(a,worn(Tier::heavy,0xfe012801,{"MyTag","Restore"}));
    check(a.motionOff,"auto reverts to table for ESL");
    apply(a,worn(Tier::light,0x3619e,{}));check(a.motionOff,"specific armor off");
    apply(a,worn(Tier::heavy,9,{"Restore"}));check(!a.motionOff&&a.preset.empty(),"default action");
    apply(a,worn(Tier::heavy,9,{"Special","MyTag"}));
    check(a.armor==int(Tier::light)&&!a.revealing&&a.preset=="gentle.ini","independent keyword precedence");
    ArmorRules::Patch ids;rules.match(ids,0x800,"");check(ids.revealing.value,"keyword via form ID");
    std::ofstream(dir/"90-Custom.ini")<<"ArmorRule = Light | Unknown, Gentle\nCoverage = Bare | Keyword:MyTag\n"
        "ArmorPreset = Firm | Base:0x13BA2\nArmorType = Medium | Armor:0x1234~Missing.esp\n";
    config.load(dir,lib,resolve);
    apply(a,worn(Tier::light,0x3619e,{}));
    check(!lib.warnings.empty()&&a.preset=="firm.ini"&&rules.items.empty(),"invalid rules skipped, reload clears overrides");
    puts("PASS armor matrix, complete suppression, restoration, slot ties, keyword and item overrides, reload");
}
void conflictTests(){
    Installation install;
    auto root=install.root/"KineticRig",rules=root/"Assignments";
    fs::create_directories(rules/"Manual");
    fs::create_directories(root/"Presets"/"Pack");
    fs::copy_file("presets/Gentle.ini",root/"Presets"/"Pack"/"Walk.ini");
    Library lib;lib.load(install.root);
    check(findPreset(lib,"pack/walk.ini")&&lib.conflicts.empty(),"automatic nested preset discovery");
    std::ofstream(rules/"10-Baseline.ini")<<"Preset = Gentle.ini | Ref:0x14\nArmorRule = Light | Firm.ini, Medium.ini\n"
        "Coverage = Covered | Keyword:Special\nArmorPreset = Firm.ini | Armor:0x55\n";
    std::ofstream(rules/"80-Another.ini")<<"Preset = Firm.ini | Ref:0x14\n";
    std::ofstream(rules/"90-Winner.ini")<<"Preset = Pack/Walk.ini | Ref:0x14\nArmorRule = Light | Medium.ini, Gentle.ini\n"
        "Coverage = Revealing | Keyword:Special\nArmorPreset = Gentle.ini | Armor:0x55\n"
        "Preset = Gentle.ini | Class:0x10\nPreset = Firm.ini | Faction:0x12\n"
        "When = Medium.ini | Actor:Player\nWhen = Responsive.ini | Body:UBE, Actor:Player\n";
    auto resolve=[](const FormToken& t){return ResolvedForm{t.expected,t.id};};
    auto member=[](uint32_t id){return id==0x12;};
    Assignments active;
    active.load(rules,lib,resolve);
    check(lib.warnings.empty()&&active.conflicts.size()==4,"four nonfatal declaration conflicts");
    for(auto& w:active.conflicts)check(w.contains("10-Baseline.ini line")&&w.contains("winner 90-Winner.ini line"),"final winner and source");
    check(std::ranges::any_of(active.conflicts,[](auto& w){return w.contains("80-Another.ini")&&w.contains("Pack/Walk.ini");}),"three-way winner");
    ActorInfo actor{true,true,.5f,0,"",{},"ube"};
    WornArmor gear{42,ArmorTier::light};
    auto individual=active.select(0x14,7,0x10,member);
    check(individual=="pack/walk.ini","last valid ref wins");
    active.armor.apply(actor,gear,individual);
    active.applyConditions(actor,0x14,7,0x10,member);
    auto explain=[&]{return active.explain(actor,gear,0x14,7,0x10,member,{});};
    auto report=explain();
    check(report.contains("winner 90-Winner.ini line 8")&&report.contains("=> responsive.ini")&&
          report.contains("line 7")&&report.contains("line 2")&&report.contains("line 1")&&report.contains("line 6")&&
          explain().empty(),"actor/armor/When winner and deduplication");
    std::printf("PASS %s\n",report.c_str());
    std::ofstream(rules/"Manual/Override.ini")<<"Preset = Medium.ini | Ref:0x14\nPreset = Firm.ini | Ref:0x14\n";
    FileRequest request{true,"Manual/Override.ini"};
    check(request.apply(root,lib,active,resolve).empty()&&active.conflicts.size()==1&&
          active.select(0x14,7,0x10,member)=="firm.ini","live file with override is valid");
    check(restoreAssignments(root,lib,active,resolve).empty()&&active.conflicts.size()==1&&
          active.conflicts.front().contains("winner Manual/Override.ini line 2"),"saved override survives reload");
    fs::copy_file("presets/Firm.ini",root/"Presets"/"Pack"/"Firm.ini");
    lib.load(install.root);
    active.load(rules,lib,resolve);
    check(std::ranges::any_of(active.conflicts,[](auto& w){return w.contains("winner firm.ini (exact relative path)");}),
          "exact path beats short alias");
    // Simulate case variants visible in a case-sensitive virtual directory.
    auto copy=*findPreset(lib,"pack/walk.ini");
    copy.name="PACK/WALK.ini";copy.priority=90;
    lib.profiles.push_back(copy);
    lib.loadRigs(root/"Presets",true,"absent.ini");
    check(lib.conflicts.size()==1&&lib.conflicts.front().contains("winner PACK/WALK.ini")&&
          findPreset(lib,"pack/walk.ini")->priority==90,"one canonical path, higher priority wins");
    puts("PASS preset conflicts, automatic scan, exact paths and explicit selections");
}
void assignmentTests(){
    Installation install;
    auto dir=install.root/"KineticRig"/"Assignments";
    fs::create_directory(dir);
    Library lib;lib.load(install.root);
    Assignments assignments;
    auto resolve=[](const FormToken& t)->ResolvedForm{
        if(!t.editor.empty())return t.editor=="JobInnServer"?ResolvedForm{Target::faction,0xdee93}:ResolvedForm{};
        if(lower(t.plugin)=="tiny.esl")return {Target::base,0xfe080000|t.local(true)};
        if(lower(t.plugin)=="immersive wenches.esp")return {Target::faction,0x1a000000|t.local(false)};
        if(!t.plugin.empty()&&lower(t.plugin)!="skyrim.esm")return {};
        auto id=t.plugin.empty()?t.id:t.local(false);
        switch(id){
        case 0xd7505:return {Target::reference,id};
        case 0xa2c8e:case 0x13ba2:return {Target::base,id};
        case 0x1325d:return {Target::npcClass,id};
        case 0xdee93:case 0x5091b:return {Target::faction,id};
        default:return {};
        }
    };
    fs::copy_file("assignments/10-Examples.ini",dir/"10-Examples.ini");
    assignments.load(dir,lib,resolve);
    check(!assignments.size()&&lib.warnings.empty(),"shipped examples inactive");
    std::ofstream(dir/"20-Taverns.ini")<<"\xEF\xBB\xBFGroup = TavernStaff | Faction:0xDEE93~Skyrim.esm, Faction:0x042F1582~Immersive Wenches.esp\n"
        "Preset = Firm | Class:0x1325D~Skyrim.esm, Base:0x13BA2~Skyrim.esm\n"
        "Preset = Default | Ref:0xD7505~Skyrim.esm\n"
        "Preset = Firm | 0xA2C8E~Skyrim.esm, 0xFE000815~Tiny.esl\n";
    std::ofstream(dir/"30-Overrides.ini")<<"pResEt = GENTLE | #tavernstaff ; staff\nPreset = Firm | Faction:0x5091B\n"
        "Preset = Gentle | 000A2C8E\n";
    assignments.load(dir,lib,resolve);
    check(lib.warnings.empty()&&assignments.size()==8,"resolved assignments");
    std::set<uint32_t> member;
    auto choose=[&](uint32_t ref,uint32_t base,uint32_t cls){
        return assignments.select(ref,base,cls,[&](uint32_t id){return member.contains(id);});
    };
    check(choose(0,0,0).empty()&&choose(0,0xa2c8e,0)=="gentle.ini"&&choose(0,0xfe080815,0)=="firm.ini","raw IDs, last matching assignment and ESL");
    member={0xdee93};
    check(choose(0,0,0)=="gentle.ini"&&choose(0,0,0x1325d)=="firm.ini","class over faction");
    check(choose(0,0x13ba2,0)=="firm.ini"&&choose(0xd7505,0x13ba2,0).empty(),"individual override and opt-out");
    member.insert(0x5091b);check(choose(0,0,0)=="firm.ini","latest matching faction");
    member={0x1a2f1582};check(choose(0,0,0)=="gentle.ini","plugin with spaces, remapped full ID");
    for(auto body:{"3ba","ube","bhunp"}){
        ActorInfo a{true,false,.5f,1,"",{},body};
        auto center=[&](){
            for(auto& r:lib.bind(a,{}))if(r.name=="L Breast02")return r.body;
            throw std::runtime_error("missing chest node");
        };
        auto original=center();
        a.preset=choose(0,0,0);auto gentle=center();
        a.preset=choose(0,0,0x1325d);auto firm=center();
        check(gentle.spring.x<original.spring.x&&firm.spring.x>original.spring.x&&
              std::abs(gentle.response.z-.4f)<1e-5f&&std::abs(firm.response.z-.27f)<1e-5f,"assigned profile applied");
        check(a.armor==1&&firm.response.w==original.response.w,"clothes preserve individual gain");
    }
    std::ofstream(dir/"30-Overrides.ini")<<"Preset = Firm | Faction:JobInnServer\n"
        "Preset = Unknown | 0x13BA2\nPreset = Gentle | Base:0x1325D, 0xGG, 0x123~Absent.esm, #Unknown\n";
    assignments.load(dir,lib,resolve);
    member={0xdee93};
    check(!lib.warnings.empty()&&choose(0,0,0)=="firm.ini"&&choose(0,0xa2c8e,0)=="firm.ini"&&assignments.size()==6,
          "reload, EditorID and rejected invalid targets");
    check(Library{}.normalCount==256&&Library{}.combatCount==256,"fallback actor limits");
    auto presets=install.root/"KineticRig"/"Presets";
    for(auto folder:{"A","B"}){
        fs::create_directories(presets/folder);
        fs::copy_file("presets/Firm.ini",presets/folder/"Same.ini");
    }
    fs::copy_file("presets/Gentle.ini",presets/"A"/"My Tuning.ini");
    std::ofstream(install.folder/"37-Legacy.ini")<<"[Profile]\nFormat=1\nPreset=Special\n[Tune Chest.*]\nMotion=0.42\n";
    std::ofstream(dir/"20-Taverns.ini")<<"Preset = A\\Same.ini | Base:0x13BA2\n"
        "Preset = My Tuning.ini | Class:0x1325D\nPreset = Special | Faction:0xDEE93\n"
        "ArmorPreset = Presets/B/Same.ini | Keyword:SpecialArmor\n"
        "ArmorRule = Light | B/Same.ini, Data/SKSE/Plugins/KineticRig/Presets/A/Same.ini\n";
    std::ofstream(dir/"30-Overrides.ini")<<"Preset = Same.ini | Base:0x13BA2\n"
        "Preset = ../A/Same.ini | Base:0x13BA2\nPreset = C:\\A\\Same.ini | Base:0x13BA2\n";
    lib.load(install.root);assignments.load(dir,lib,resolve);
    check(lib.warnings.size()==3&&choose(0,0x13ba2,0)=="a/same.ini"&&choose(0,0,0x1325d)=="a/my tuning.ini"&&
          choose(0,0,0)=="special","nested, ambiguous, invalid and legacy assignments");
    check(assignments.armor.table[2][0]=="b/same.ini"&&assignments.armor.table[2][1]=="a/same.ini","armor file paths");
    fs::rename(presets/"A"/"Same.ini",presets/"A"/"Renamed.ini");
    lib.load(install.root);assignments.load(dir,lib,resolve);
    check(choose(0,0x13ba2,0)=="b/same.ini","reload reindexes unique basename");
    puts("PASS actor assignments, group expansion, reference/base/class/faction priority, reload, local IDs and named tuning");
}
void policyTests(const std::filesystem::path& root){
    Governor g;
    for(int i=0;i<55;++i){
        g.sampleFrame(16.6f);g.sampleSolve(40);
        g.finish(200,false,true,60,1500);
        g.choose(Schedule::adaptive,90,1500,60);
    }
    check(!g.queued,"adaptive stable small scene");
    check(g.choose(Schedule::adaptive,300,1500,60),"adaptive large scene");
    check(g.choose(Schedule::asynchronous,19,1500,60)&&!g.choose(Schedule::direct,4096,1500,60),"fixed modes");
    for(int i=0;i<60;++i){g.sampleFrame(28);g.finish(250,false,true,60,1500);}
    check(g.pressure==3&&g.limit(256)==128&&g.limit(3)==3&&g.detail(0,false)==2&&g.detail(2,true)==0,"frame budget");
    for(int i=0;i<400;++i){g.sampleFrame(16.6f);g.finish(400,false,true,60,1500);}
    check(!g.pressure&&g.limit(256)==256,"budget recovery");
    for(int i=0;i<40;++i)g.finish(3000,false,true,60,1500);
    check(g.pressure>=2,"main budget");
    g.finish(3000,false,false,60,1500);check(!g.pressure,"budget disabled");
    for(int i=0;i<12;++i)g.finish(100,true,true,60,1500);
    check(g.pressure==1,"queue pressure");
    Library lib;lib.load(root);
    check(lib.async&&!lib.adaptive&&lib.dynamicBudget&&lib.sbpAuto&&!lib.sbpNPCs&&lib.targetFPS==60,"shipped defaults");
    std::ofstream(root/"KineticRig.ini",std::ios::app)<<"\n[Population]\nActors=256\nCombatActors=999\nAsynchronous=2\nDynamicBudget=0\n"
        "MainBudgetUs=50\nTargetFPS=500\nSBPAuto=0\nSBPNPCs=9\nSBPRange=590\n";
    lib.load(root);
    check(lib.adaptive&&!lib.dynamicBudget&&!lib.sbpAuto&&lib.sbpNPCs==5&&lib.sbpRange==590&&
          lib.normalCount==256&&lib.combatCount==256&&lib.targetFPS==240&&lib.mainBudgetUs==100,"policy settings");
    std::filesystem::copy_file("settings/KineticRig.ini",root/"KineticRig.ini",std::filesystem::copy_options::overwrite_existing);
    auto path=root/"softbody.log";
    auto write=[&](const char* text){std::ofstream(path,std::ios::app)<<text;};
    SbpMonitor probe(path,root/"missing.dll");
    auto status=[&](){return probe.scan(true,L"softbody.1.dll",true);};
    check(probe.scan(false,L"",false)==SbpStatus::missing&&probe.scan(true,L"",true)==SbpStatus::installed,"SBP file only");
    check(probe.scan(true,L"softbody.1.dll",false)==SbpStatus::rendererMissing&&status()==SbpStatus::unreadable,"SBP module only");
    write("Soft body v0.89.21\nCommunity Shaders vertex deformation unavailable: CommunityShaders.dll is not loaded\n");
    check(status()==SbpStatus::stopped,"SBP renderer unavailable");
    write("Community Shaders vertex deformation API v1 provider registered\nCommunity Shaders v1 accepted CPU records at serial 3\n");
    check(status()==SbpStatus::registered,"SBP registration alone insufficient");
    write("Community Shaders v1 sampled its first Soft Body");
    check(status()==SbpStatus::registered,"SBP partial");
    write(" frame (3)\n");
    check(status()==SbpStatus::sampled&&status()==SbpStatus::sampled,"SBP sampled");
    SbpMonitor stale(path,{});stale.start={~0u,~0u};
    check(stale.scan(true,L"softbody.1.dll",true)==SbpStatus::unreadable,"stale prior session rejected");
    write("Community Shaders v1 sampled the zero-offset transition at serial 4\n");
    check(status()==SbpStatus::stopped,"SBP disabled");
    write("Community Shaders vertex deformation API v1 provider registered\nCommunity Shaders v1 sampled its first Soft Body frame (5)\n");
    check(status()==SbpStatus::sampled,"SBP reconnect");
    check(probe.scan(true,L"softbody.2.dll",true)!=SbpStatus::sampled,"SBP hot reload");
    std::ofstream(path)<<"Soft body v0.89.21\n";
    check(probe.scan(true,L"softbody.2.dll",true)==SbpStatus::waiting,"SBP log reset");
    Handoff owners{false,1,400};
    check(!owners.take(1,true,true,"3ba",0),"no external owner without evidence");
    owners.live=true;
    check(owners.take(1,true,true,"3ba",0)&&!owners.take(2,false,true,"bhunp",100)&&!owners.take(3,false,false,"3ba",100)
        &&!owners.take(4,false,true,"ube",400001)&&owners.take(5,false,true,"ube",900)&&!owners.take(6,false,true,"3ba",910),"SBP selection");
    std::set<uint32_t> ids{7};owners.exact=&ids;
    check(owners.take(7,false,true,"ube",900)&&!owners.take(5,false,true,"ube",900),"SBP explicit IDs");
    // Exercise the full 256 x 19 motion population and all 27 shape records per actor.
    Packet frame,out;Solver cpu;Pipeline queue(cpu);
    auto& a=*frame.data;
    constexpr int n=actorLimit*19,c=actorLimit*8;
    static_assert(n<=BONES&&n+c<=SHAPES);
    a.control={1.f/60,n,n+c,c};
    for(int i=0;i<n+c;++i){
        const int slot=i<c?i/8:(i-c)/19;
        auto& shape=a.shapes[i];shape={basis(),{0,0,0,1},{0,0,0,1},{float(slot+1),i<c?1.f:2.f,1,0}};
        shape.frame.origin.x=float(20*slot)+(i<c?.5f:0.f);
        if(i>=c){
            auto& job=a.jobs[i-c];job.basis=basis();job.target.w=1;
            job.links={float(i),1,float(i-c),float(i-c+1)};job.quality=qualityFor(0,4);
            job.tune={1,100};job.low=job.pushLow={-4,-4,-4};job.high=job.pushHigh={4,4,4};
        }
    }
    check(queue.post(frame)&&queue.receive(out,true)==1&&out.solveUs>0,"large population and worker timing");
    for(int i=0;i<n;++i)check(out.data->results[i].offset.w>0,"large population contact");
    puts("PASS 256 actors, 4864 simulated bones, 6912 shapes and timed worker");
    puts("PASS adaptive scheduling, sustained pressure, recovery, fixed modes, limits, SBP evidence, handoffs");
}
void userSettingsChecks(){
    Installation install;
    auto root=install.root,legacy=root/"KineticRig.ini",user=userIni(root);
    auto defaults=root/"KineticRig"/"Defaults.ini";
    fs::rename(legacy,defaults);
    auto bytes=[](const fs::path& file){
        std::ifstream in(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    check(migrateSettings(root)&&bytes(user)=="[Tuning]\r\nTuningVersion=0.9.7\r\n","stamp fresh settings before menu edits");
    auto initial=bytes(defaults);
    auto save=[&](auto section,auto key,auto value){
        check(WritePrivateProfileStringW(section,key,value,user.c_str())!=0,"save user key");
    };
    save(L"Regions",L"ButtJiggle",L"164");
    save(L"Tuning",L"BreastDamping",L"87");
    save(L"Bodies",L"PlayerPreset",L"Firm.ini");
    check(bytes(defaults)==initial,"user writes leave packaged settings unchanged");
    auto personal=bytes(user);
    std::ofstream(defaults)<<"[Population]\nActors=57\n[Regions]\nButtJiggle=80\nCalvesJiggle=119\n"
        "[Tuning]\nBreastMotion=88\nBreastDamping=120\n[GRIP]\nEnabled=0\n";
    Library updated;updated.load(root);
    check(updated.normalCount==57&&updated.regions.jiggle[1]==164&&updated.regions.jiggle[4]==119&&
          updated.breastMotion==88&&updated.breastDamping==87&&!updated.gripEnabled&&updated.playerPreset=="firm.ini",
          "new defaults and sparse personal keys");
    std::ofstream(legacy)<<"[Physics]\nEnabled=0\n[Regions]\nButtJiggle=111\nThighsJiggle=135\n"
        "[Tuning]\nContactStrength=81\n[GRIP]\nMatchPalm=0\n[Safeguards]\nMaxRotationDegrees=9\n"
        "[Bodies]\nPlayerPreset=Gentle.ini\n[Rules]\nFile=Personal/Rules.ini\n[Import]\nAttachments=80-CBPC-001.ini\n";
    check(!migrateSettings(root)&&bytes(user)==personal,"legacy migration never overwrites User.ini");
    auto old=bytes(legacy);
    updated.load(root);
    check(!updated.physicsEnabled&&updated.contactStrength==81&&!updated.matchPalm&&updated.safety.rotation==9&&
          updated.regions.jiggle[1]==164&&updated.regions.jiggle[3]==12&&updated.playerPreset=="firm.ini"&&
          updated.rulesFile=="Personal/Rules.ini"&&updated.attachmentFile=="80-CBPC-001.ini","legacy fallback precedence");
    save(L"Bodies",L"PlayerPreset",L"");save(L"Rules",L"File",L"");save(L"Import",L"Attachments",L"");
    updated.load(root);
    check(updated.playerPreset.empty()&&updated.rulesFile.empty()&&updated.attachmentFile.empty()&&bytes(legacy)==old,
          "explicit resets mask older saved selections");
    Installation upgrade;
    auto previous=upgrade.root/"KineticRig.ini";
    std::ofstream(previous,std::ios::binary)<<old;
    check(migrateSettings(upgrade.root)&&bytes(previous)==old,"translate legacy tuning once");
    auto converted=bytes(userIni(upgrade.root));
    check(converted.contains("TuningVersion=0.9.7")&&converted.contains("ButtJiggle=82")&&
          converted.contains("ThighsJiggle=12")&&!migrateSettings(upgrade.root)&&
          bytes(userIni(upgrade.root))==converted,"translated settings are stable");
    fs::rename(previous,upgrade.root/"old-install.ini");
    updated.load(upgrade.root);
    check(updated.regions.jiggle[3]==12&&updated.playerPreset=="gentle.ini"&&updated.contactStrength==81&&
          updated.rulesFile=="Personal/Rules.ini"&&updated.attachmentFile=="80-CBPC-001.ini","survives old file removal");
    for(auto version:{"","0.9.5","0.9.6","0.9.7","0.9.8"}){
        Installation fixture;
        auto target=userIni(fixture.root);
        std::ofstream(fixture.root/"KineticRig.ini")<<"[Regions]\nButtJiggle=111\n[Import]\nAttachments=Original.ini\n";
        std::ofstream(target)<<"[Regions]\nButtJiggle=129\nThighsJiggle=200\nCalvesJiggle=1\nSOSTNGJiggle=0\n"
            "BreastJiggle=163\nAbdomenJiggle=72\nCalvesGravity=93\n[Tuning]\nBreastDamping=121\nTuningVersion="<<version<<"\n";
        auto source=bytes(target);
        bool legacyScale=std::string_view(version)<"0.9.7";
        auto verify=[&]{
            Library now;now.loadSettings(fixture.root);
            auto expected=legacyScale?std::array{163,96,72,18,1,0}:std::array{163,129,72,200,1,0};
            check(now.regions.jiggle==expected&&now.regions.gravity[4]==93&&now.breastDamping==121&&
                  now.attachmentFile=="Original.ini","per-source version and precedence");
        };
        verify();
        if(std::string_view(version)=="0.9.8"){
            bool refused=false;
            try{migrateSettings(fixture.root);}catch(const std::exception&){refused=true;}
            check(refused&&bytes(target)==source,"preserve newer settings");
        }else{
            check(migrateSettings(fixture.root)==legacyScale&&!migrateSettings(fixture.root),"migrate a personal file once");
            if(legacyScale)check(bytes(target.string()+".pre-0.9.7")==source,"preserve personal backup");
            else check(bytes(target)==source,"current version left intact");
            verify();
        }
    }
    puts("PASS defaults, versioned conversion, precedence, backups and selection resets");
}
void menuChecks(){
    Installation install;
    auto file=userIni(install.root).wstring();
    Library runtime;runtime.load(install.root);
    RigOptions draft=runtime;
    MenuPage ui;
    check(!ui.connect([](const char*)->FARPROC{return nullptr;})&&!ui.advanced(),"missing framework fallback");
    static std::string action;
    static int input;
    static float decimal;
    ui.print=[](const char*,const char*){};
    ui.sameLine=[](float,float){};
    ui.combo=[](const char* label,int* out,const char* const*,int count,int){
        if(action!=label)return false;
        check(input>=0&&input<count,"body choice index");
        *out=input;return true;
    };
    ui.check=[](const char* label,bool* out){
        if(action!=label)return false;
        *out=!*out;return true;
    };
    ui.slider=[](const char* label,int* out,int,int,const char*,int){
        if(action!=label)return false;
        *out=input;return true;
    };
    ui.decimal=[](const char* label,float* out,float,float,const char*,int){
        if(action!=label)return false;
        *out=decimal;return true;
    };
    check(ui.advanced(),"advanced controls present");
    std::set<std::wstring> saved;
    bool writable=true;
    auto save=[&](const wchar_t* key,const wchar_t* value,const wchar_t* section){
        if(!writable)return;
        check(WritePrivateProfileStringW(section,key,value,file.c_str())!=0,"test INI write");
        saved.insert(key);
    };
    auto edit=[&](std::string label,int value=0,float fraction=0.f){
        action=label;input=value;decimal=fraction;
        check(ui.options(draft,save),"menu edit "+label);
        return runtime.apply(draft);
    };
    action.clear();
    check(!ui.options(draft,save)&&saved.empty(),"idle rendering does not edit the INI");
    action="32";
    check(!ui.options(draft,save)&&draft.slots==std::vector<int>{32},"cannot disable last slot");
    auto player=edit("Player body",2);
    check(player.player&&!player.npcs&&!player.mesh&&runtime.playerBody=="ube","live player-only change");
    auto npcs=edit("NPC body",3);
    check(!npcs.player&&npcs.npcs&&!npcs.mesh&&runtime.defaultBody=="bhunp","live NPC-only change");
    auto armor=edit("48");
    check(armor.npcs&&armor.player&&runtime.slots==std::vector<int>({32,48}),"live armor slots");
    edit("Log profile details");
    edit("Motion range",2300);edit("Contact range",1200);
    edit("Full detail range",1600);
    check(runtime.farRange==1600,"raise medium distance to full distance");
    edit("Medium detail range",2600);
    edit("Field of view (degrees)",250);edit("Use camera direction");edit("Require line of sight");
    edit("Updates to skip",2);edit("Contacts per bone",2);
    edit("Chain slack",0,.55f);edit("Chain compliance",0,.00034f);
    check(edit("Fit collision shapes to mesh").mesh&&!runtime.mesh,"mesh invalidation");
    edit("Mesh fit strength (%)",60);edit("Mesh refresh (ms)",900);
    edit("Pause clothed NPCs in crowds");edit("Nearby NPC threshold",9);edit("Crowd radius (game units)",333);
    edit("Touching You interaction guard");
    edit("Batch changed skeleton branches");edit("Sleep settled distant bones");
    edit("Allow far contacts inside contact range");
    edit("Medium body Hz (0 full)",28);edit("Far body Hz (0 full)",13);edit("Far behind camera body Hz (0 full)",6);
    edit("Medium attachment Hz (0 full)",23);edit("Far attachment Hz (0 full)",12);edit("Far behind camera attachment Hz (0 full)",5);
    edit("Imported attachment bone limit",400);edit("Routine NPC inspection budget (us, 0 unlimited)",333);
    check(edit("NPC mesh fallback interval multiplier",5).mesh,"live mesh interval multiplier");
    check(saved.size()==34,"all advanced settings persisted");
    Library restart;restart.load(install.root);
    for(auto cfg:{&runtime,&restart}){
        check(cfg->performance==Performance{false,false,true,28,13,6,23,12,5,400,333,5},"crowd performance settings survive restart");
        check(cfg->clothes.enabled&&cfg->clothes.threshold==9&&cfg->clothes.radius==333&&!cfg->interactionGuard,"crowd controls persist");
        check(cfg->playerBody=="ube"&&cfg->defaultBody=="bhunp"&&cfg->trace&&cfg->slots==std::vector<int>({32,48}),"body settings match disk");
        check(cfg->bounceDistance==2300&&cfg->collisionDistance==1200&&cfg->nearRange==1600&&cfg->farRange==2600&&
              cfg->angle==250&&cfg->camera&&cfg->lineOfSight&&cfg->skip==2,"range settings match disk");
        check(!cfg->mesh&&cfg->meshInterval==900&&std::abs(cfg->fitStrength-.6f)<1e-5f&&cfg->contacts==2&&
              std::abs(cfg->slack-.55f)<1e-6f&&std::abs(cfg->compliance-.00034f)<1e-8f,"contact settings match disk");
    }
    // Apply a live change to an actual simulation packet with persistence unavailable.
    writable=false;
    auto rig=runtime.profiles.data();
    edit("Contacts per bone",1);
    check(runtime.contacts==1&&runtime.profiles.data()==rig,"live edit without disk reload");
    Solver cpu;Packet packet;auto& a=*packet.data;
    a.control={1.f/60,1,3,2};
    Body rule{};rule.tune={1,125};rule.pushLow={-3,-3,-3};rule.pushHigh={3,3,3};
    for(int i=0;i<3;++i)a.shapes[i]={basis(),{0,0,0,1},{0,0,0,1},{float(i),0,1,0}};
    a.shapes[0].frame.origin.x=1;a.shapes[1].frame.origin.y=-1;
    auto run=[&](){
        a.beginCapture(1,1,1);a.control.y=1;
        auto& j=a.stage(0,rule,{2,1,0,1},qualityFor(0,runtime.contacts));j.basis=basis();j.target.w=1;
        check(cpu.solve(a),"live settings solver");
        return a.results[0].offset;
    };
    auto one=run();edit("Contacts per bone",2);auto two=run();
    check(std::abs(one.y)<.001f&&two.y>.99f,"next solve observes changed contact capacity");
    puts("PASS 22 live menu settings, INI round trip, selective refresh, failed persistence and next-solve response");
}
void addonChecks(){
    using namespace kr::addon;
    Installation install;
    Library lib;lib.load(install.root);
    check(lib.warnings.empty(),"helper profile loads");
    ActorInfo actor{false,false,.5f,0,"",{},"generic"};
    Links links;
    links.observe(weights[0],helpers[0]);
    check(!links.usable(all),"plain body does not activate helper chain");
    links.observe(weights[1],"Unrelated");
    check(links.usable(all)==1,"skip unlinked parent");
    for(int i=0;i<7;++i)links.observe(weights[i],helpers[i]);
    check(links.usable(all)==all&&links.usable(secondary)==secondary,"skin helper links");
    check(!smpMask("<per-vertex-shape name='MaleGenitals'><weight-threshold bone='NPC Genitals01 [Gen01]'/></per-vertex-shape><!-- <bone name='GenitalsLag02'/> -->"),"collision only XML");
    check(smpMask("<bone name='GenitalsLag04'/>")==chain&&
        smpMask("<bone name='NPC GenitalsScrotum [GenScrot]'/>")==secondary,"external ownership");
    auto count=[&](){return std::ranges::count(lib.bind(actor,{}),true,&Rule::moving);};
    check(count()==0,"no skin no bone writes");
    actor.addonMask=all;
    check(count()==7,"seven animated helpers");
    actor.motionOff=true;check(count()==0,"armor suppresses helpers");
    actor.motionOff=false;actor.addonMask=secondary;check(count()==1,"handoff chain only");
    actor.addonMask=all;
    Options blocked;
    for(auto name:helpers)blocked.set(std::string(name),false);
    check(!std::ranges::count(lib.bind(actor,blocked),true,&Rule::moving),"script stops");
    actor.female=true;actor.body="ube";
    check(count()==26,"add-on plus existing rig");
    actor.female=false;actor.body="generic";
    auto rules=lib.bind(actor,{});
    for(int hz:{30,60,120}){
        Solver engine;Packet packet;auto& a=*packet.data;
        int n=0;
        for(auto& r:rules)if(r.moving){
            check(bit(r.name)&&!r.affected&&!r.source,"only helper transforms");
            auto& j=a.jobs[n];j=r.body;j.basis=basis();j.links={0,0,float(n),float(n+1)};++n;
        }
        a.control={1.f/hz,float(n),0,0};a.guards=Guards(lib.safety);
        float peak[7]{};
        for(int f=0;f<hz*5;++f){
            for(int k=0;k<n;++k)a.jobs[k].target.z=f<3*hz?.65f*std::sin(12.f*f/hz):0.f;
            check(engine.solve(a),"helper spring dispatch");
            for(int k=0;k<n;++k){
                auto q=a.results[k].offset;
                check(std::isfinite(q.z)&&q.w>=0&&std::abs(q.z)<.321f,"bounded helper motion");
                peak[k]=std::max(peak[k],std::abs(q.z));
                if(f==hz*5-1)check(std::abs(q.z)<.001f,"helper settles");
            }
        }
        for(auto v:peak)check(v>.0001f,"helper responds");
    }
    puts("PASS SOS/TNG helper gating, armor, script stops, SMP conflicts and 30/60/120 Hz spring recovery");
}
void savedFileChecks(){
    Installation install;
    auto root=install.root/"KineticRig",dir=root/"Assignments",ini=install.root/"KineticRig.ini";
    fs::copy("assignments",dir,fs::copy_options::recursive);
    Library lib;lib.load(install.root);
    Assignments active;
    auto resolve=[](const FormToken& t)->ResolvedForm{
        if(t.expected!=Target::armor||t.id!=0x812)return {};
        if(t.plugin=="Test Outfit.esp")return {Target::armor,0x1A000000u|t.local(false)};
        if(t.plugin=="Light.esl")return {Target::armor,0xfe081000u|t.local(true)};
        return {};
    };
    auto persist=[&](const std::string& name){
        auto path=fs::path(name).wstring();
        return WritePrivateProfileStringW(L"Rules",L"File",name.empty()?nullptr:path.c_str(),ini.c_str())!=0;
    };
    SliderSettings values{{{85,96,112,180,15,108},{-1,0,105,42,182,66}},125,75,140};
    FileBrowser browser;
    static std::string button;
    MenuPage ui;
    ui.print=[](const char*,const char*){};
    ui.small=[](const char* label){return button==label;};
    ui.sameLine=[](float,float){};
    ui.inputText=[](const char*,char* name,size_t size,int,void*,void*){
        strcpy_s(name,size,"Tavern Walk.ini");return true;
    };
    auto click=[&](const char* action){button=action;browser.draw(ui,root,values,"responsive.ini");};
    click("Save Preset");click("Cancel");check(!browser.waiting&&!browser.saving,"cancel save");
    click("Save Preset");click("Save as new file");
    auto file=browser.request;
    check(browser.waiting&&file.snapshot==values&&file.source=="responsive.ini","menu captures all sliders");
    check(file.saveNew(root,lib).empty()&&file.path=="Custom/Tavern Walk.ini","save named preset");
    check(file.apply(root,lib,active,resolve).empty(),"load saved preset");
    auto key=lower(file.path);
    PresetPicker picker;picker.refresh(lib,false);picker.select(key);
    check(picker.edit==values,"loaded slider values in menu");
    static std::string copied;
    ui.clipboard=[](const char* text){copied=text;};
    ui.combo=[](const char*,int*,const char*const*,int,int){return false;};
    picker.armorTarget="Armor:0x812~Test Outfit.esp";
    button="Copy armor rule";
    picker.draw(ui,[](const auto&){return false;});
    check(copied=="ArmorPreset = Custom/Tavern Walk.ini | Armor:0x812~Test Outfit.esp","copy exact selected armor rule");
    picker.edit->motion=40;picker.select("");check(!picker.edit,"return to global defaults");
    picker.select(key);check(picker.edit==values,"discard preview edits");
    for(auto name:{"Tavern Walk","../Escape","C:/Escape","CON","COM1.ini",".ini","Name#Part"}){
        FileRequest invalid{false,name,SliderSettings{}};
        check(!invalid.saveNew(root,lib).empty(),"unsafe or duplicate filename refused");
    }
    FileRequest automatic{false,"",values},another=automatic;
    check(automatic.saveNew(root,lib).empty()&&another.saveNew(root,lib).empty()&&
        automatic.path=="Custom/Preset-001.ini"&&another.path=="Custom/Preset-002.ini","keyboard free names");
    lib.load(install.root);
    auto saved=findPreset(lib,key),plain=findPreset(lib,lower(automatic.path));
    check(lib.warnings.empty()&&saved&&saved->sliders==values&&plain&&plain->sliders==values&&
        plain->sections.empty(),"saved settings after fresh load");
    ActorInfo actor{true,true,.6f,0,"",{},"ube"};
    actor.preset="responsive.ini";auto before=lib.bind(actor,{});
    actor.preset=key;auto after=lib.bind(actor,{});
    check(before.size()==after.size()&&before.size()>10,"saved body bindings");
    for(size_t i=0;i<before.size();++i)
        check(!std::memcmp(&before[i].body,&after[i].body,sizeof(Body)),"copied base coefficients");
    Packet packet;auto& a=*packet.data;
    Body raw{};raw.response={0,0,1,1};raw.drag={1,1,1};raw.tune={1};
    a.beginCapture(.5f,0,2,{},values);
    auto& job=a.stage(0,raw,{0,0,0,1},{0,0,1},{},0,&*saved->sliders);
    auto& other=a.stage(1,raw,{0,0,1,2},{0,0,1},{},0);
    check(std::abs(job.response.z-.85f)<1e-5f&&job.response.w==1.25f&&job.drag.z==.75f&&
          std::abs(job.tune.x-1.4f)<1e-5f&&other.response.w==.5f&&other.tune.x==0&&other.drag.z==2,"no double tuning or leaked settings");
    a.control.y=2;
    auto adjusted=values;adjusted.motion=0;
    a.beginCapture(.5f,0,2,{},adjusted);
    a.stage(0,raw,{0,0,0,1},{0,0,1},{},0,&adjusted);
    check(job.response.w==0,"live preview invalidates job cache");
    auto legacy=presetText(nullptr,values);
    legacy.erase(legacy.find("TuningVersion="),std::string("TuningVersion=0.9.7\n").size());
    std::ofstream(root/"Presets"/"Custom"/"Unversioned.ini")<<legacy;
    check(FileRequest{false,"Custom/Unversioned.ini"}.apply(root,lib,active,resolve).empty(),"unversioned snapshot accepted");
    auto oldPreset=findPreset(lib,"custom/unversioned.ini");
    check(oldPreset&&oldPreset->sliders&&oldPreset->sliders->regions.jiggle==std::array{85,71,112,16,1,63},
          "translate old preset scales once");
    legacy.resize(legacy.find("SOSTNGJiggle="));
    std::ofstream(root/"Presets"/"Custom"/"Legacy.ini")<<legacy;
    check(FileRequest{false,"Custom/Legacy.ini"}.apply(root,lib,active,resolve).empty(),"0.9.4 snapshot accepted");
    auto legacyFile=findPreset(lib,"custom/legacy.ini");
    check(legacyFile&&legacyFile->sliders&&legacyFile->sliders->regions.jiggle[5]==100&&
        legacyFile->sliders->regions.gravity[5]==-1&&legacyFile->sliders->regions.gravity[4]==182,"legacy neutral SOS/TNG defaults");
    std::ofstream(root/"Presets"/"Custom"/"Partial.ini")<<legacy<<"SOSTNGJiggle=100\n";
    check(!FileRequest{false,"Custom/Partial.ini"}.apply(root,lib,active,resolve).empty(),"reject incomplete SOS/TNG pair");
    auto bad=root/"Presets"/"Custom"/"Broken.ini";
    std::ofstream(bad)<<"[Profile]\nFormat=1\n[Sliders]\nBreastJiggle=9999\n";
    check(FileRequest{false,"Custom/Broken.ini"}.apply(root,lib,active,resolve).contains("line 4"),"invalid slider range");
    auto rule=dir/"Examples"/"Outfits.ini";
    std::ofstream(rule)<<copied<<"\n"
                          "When = Gentle.ini | Item:0x812~Light.esl, Body:UBE\n";
    FileRequest select{true,"Examples/Outfits.ini"};
    check(select.apply(root,lib,active,resolve,persist).empty(),"persist selected file");
    Library restart;restart.load(install.root);
    Assignments restored;
    check(restart.rulesFile==select.path&&restoreAssignments(root,restart,restored,resolve).empty(),"restore after restart");
    auto wear=[&](unsigned id){
        restored.armor.apply(actor,restored.armor.classify(id,ArmorTier::heavy,{}),"");
        restored.applyConditions(actor,0,0,0,[](auto){return false;});
        return actor.preset;
    };
    check(wear(0x1A000812)==key&&wear(0xfe081812)=="gentle.ini"&&wear(0x1b000812).empty(),"plugin-specific ESP and ESL armor matches");
    FileRequest reset{true,""};
    check(!reset.apply(root,restart,restored,resolve,[](auto&){return false;}).empty()&&wear(0x1A000812)==key,"failed INI write keeps rules");
    std::ofstream(rule)<<"When = Off | Body:UBE\nBad\n";
    restart.load(install.root);
    check(!restoreAssignments(root,restart,restored,resolve).empty()&&restored.conditions.empty()&&
        restored.armor.table[4][0]=="off","corrupt saved rules fall back to automatic");
    fs::remove(rule);restart.load(install.root);
    check(!restoreAssignments(root,restart,restored,resolve).empty(),"missing saved rules warning");
    check(reset.apply(root,restart,restored,resolve,persist).empty(),"clear rules selection");
    restart.load(install.root);check(restart.rulesFile.empty(),"automatic selection survives restart");
    puts("PASS saved custom sliders, base copy, isolation, persistent rules and exact mod armor IDs");
}
void settingChecks(){
    Installation install;
    auto file=install.root/"KineticRig.ini";
    PendingSettings writes;
    int calls=0;
    auto writer=[&](auto section,auto key,auto value){
        ++calls;
        return WritePrivateProfileStringW(section,key,value,file.c_str())!=0;
    };
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    for(int i=0;i<180;++i)check(writer(L"Regions",L"BreastJiggle",std::to_wstring(i).c_str()),"baseline write");
    auto mid=Clock::now();
    calls=0;
    for(int i=0;i<180;++i){
        writes.queue(L"Regions",L"BreastJiggle",std::to_wstring(180-i).c_str(),i*8);
        writes.flush(writer,false,i*8);
    }
    auto end=Clock::now();
    writes.flush(writer,false,179*8+299);
    check(writes.busy()&&!calls,"no disk I/O while dragging");
    writes.flush(writer,false,179*8+300);
    check(!writes.busy()&&!writes.failed&&calls==1&&GetPrivateProfileIntW(L"Regions",L"BreastJiggle",0,file.c_str())==1,"save final drag value");
    printf("PASS 180 changes: %.3f ms synchronous vs %.3f ms queued, 1 deferred write\n",
        std::chrono::duration<double,std::milli>(mid-start).count(),std::chrono::duration<double,std::milli>(end-mid).count());
    writes.queue(L"Regions",L"SOSTNGGravity",L"65");
    writes.queue(L"Regions",L"ThighsGravity",L"70");
    writes.flush([&](auto section,auto key,auto value){
        if(std::wstring_view(key)==L"SOSTNGGravity"){
            writes.queue(section,key,L"90");
            return false;
        }
        return writer(section,key,value);
    },true);
    check(writes.failed&&writes.busy()&&calls==2,"partial failure");
    writes.flush(writer,true);
    check(!writes.failed&&!writes.busy()&&calls==3&&GetPrivateProfileIntW(L"Regions",L"SOSTNGGravity",0,file.c_str())==90,"reload flush preserves newer edits");
}

// Optional desktop smoke test. Use only this known cimgui ABI in a fresh
// checks.exe process. The plugin never reads the framework's IO structure.
void frameworkChecks(const char* dll){
    auto mod=LoadLibraryA(dll);
    check(mod!=nullptr,"framework DLL");
    auto get=[&](const char* name){return GetProcAddress(mod,name);};
    auto api=[&]<class Fn>(const char* name,Fn){
        auto address=get(name);
        check(address!=nullptr,name);
        return reinterpret_cast<Fn>(address);
    };
    using Size=MenuPage::Size;
    struct Head {int config,backend;Size size;float dt,rate;const char* ini;const char* log;void* user;void* fonts;};
    check(std::string_view(api("igGetVersion",(const char*(*)())nullptr)())=="1.90.8","requires ImGui 1.90.8");
    auto ctx=api("igCreateContext",(void*(*)(void*))nullptr)(nullptr);
    auto io=api("igGetIO",(Head*(*)())nullptr)();
    check(io&&io->size.x==-1&&io->size.y==-1&&io->fonts,"framework IO layout");
    io->ini=nullptr;io->log=nullptr;io->size={640,480};
    unsigned char* pixels{};int w=0,h=0;
    api("ImFontAtlas_GetTexDataAsRGBA32",(void(*)(void*,unsigned char**,int*,int*,int*))nullptr)(io->fonts,&pixels,&w,&h,nullptr);
    MenuPage page;
    check(page.connect(get)&&page.slider&&page.beginTable&&page.nextColumn&&page.endTable&&page.width,"framework slider/table APIs");
    static auto real=page.slider;
    static auto visible=api("igIsItemVisible",(bool(*)())nullptr);
    static auto itemMin=api("igGetItemRectMin",(void(*)(Size*))nullptr);
    static auto itemMax=api("igGetItemRectMax",(void(*)(Size*))nullptr);
    static int seen=0;
    static Size a,b;
    page.slider=[](const char* id,int* v,int lo,int hi,const char* fmt,int flags){
        bool changed=real(id,v,lo,hi,fmt,flags);
        if(visible())++seen;
        itemMin(&a);itemMax(&b);
        return changed;
    };
    auto beginFrame=api("igNewFrame",(void(*)())nullptr);
    auto setSize=api("igSetNextWindowSize",(void(*)(Size,int))nullptr);
    auto begin=api("igBegin",(bool(*)(const char*,bool*,int))nullptr);
    auto end=api("igEnd",(void(*)())nullptr);
    auto render=api("igRender",(void(*)())nullptr);
    auto mouse=api("ImGuiIO_AddMousePosEvent",(void(*)(Head*,float,float))nullptr);
    auto button=api("ImGuiIO_AddMouseButtonEvent",(void(*)(Head*,int,bool))nullptr);
    page.combo=nullptr; // basic menu without the advanced picker
    RegionalDefaults values;
    auto frame=[&]{
        seen=0;
        beginFrame();
        setSize({450,350},1);
        check(begin("Motion sliders",nullptr,0),"window");
        drawRegions(page,values,[](auto,int){});
        end();render();
        check(seen==12&&b.x>a.x&&b.y>a.y,"visible table");
    };
    frame();frame();
    mouse(io,(a.x+b.x)/2,(a.y+b.y)/2);frame();
    button(io,0,true);frame();button(io,0,false);frame();
    check(values.gravity[5]>80&&values.gravity[5]<120,"real framework SOS/TNG gravity click");
    check(page.circle&&page.itemOrigin&&page.dummy&&page.drawList,"collision chart exports");
    BoneEditor graph;
    graph.rows.push_back({"L Breast02",{},true,true,true,{{{0,0,0,2},{0,2,0,2}}}});
    page.combo=[](const char*,int*,const char* const*,int,int){return false;};
    beginFrame();begin("Collision view",nullptr,0);graph.diagram(page);end();render();
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<1000;++i)frame();
    auto us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/1000;
    api("igDestroyContext",(void(*)(void*))nullptr)(ctx);
    printf("PASS desktop 450x350, 12 visible sliders, last row click, 1000 idle frames %.2f us/frame\n",us);
}
void fileChecks(){
    Installation install;
    auto root=install.root/"KineticRig",dir=root/"Presets"/"Custom"/"More";
    fs::create_directories(dir);
    fs::copy("assignments",root/"Assignments",fs::copy_options::recursive);
    auto rules=root/"Assignments"/"Examples";
    Library lib;lib.load(install.root);
    Assignments active;
    auto resolve=[](const FormToken& key){return ResolvedForm{key.expected,key.id};};
    active.load(root/"Assignments",lib,resolve);
    check(lib.warnings.empty()&&active.conditions.empty(),"nested rules not autoloaded");
    std::ofstream(dir/"Invalid.ini")<<"[Profile]\nFormat=1\n[Tune Chest.*]\nMotion=bogus\n";
    fs::copy_file("presets/Gentle.ini",dir/"Custom.ini");
    FileBrowser b;
    MenuPage page;
    static std::string button;
    static int dialog=0;
    page.print=[](const char*,const char*){};
    page.sameLine=[](float,float){};
    page.small=[](const char* name){return name==button;};
    page.openPopup=[](const char*,int){++dialog;};
    page.beginModal=[](const char*,bool*,int){++dialog;return true;};
    page.closePopup=[](){++dialog;};page.endPopup=[](){++dialog;};
    auto click=[&](const char* name){button=name;b.draw(page,root);};
    auto submit=[&]{
        check(b.waiting,"file not queued");
        b.error=b.request.apply(root,lib,active,resolve);b.waiting=false;
        if(b.error.empty())b.browsing=false;
    };
    click("Load Preset");click("[Folder] Custom");click("[Folder] More");
    click("Up one folder");check(b.folder=="Custom","navigate parent");
    click("[Folder] More");click("Invalid.ini");submit();
    check(b.error.contains("line 4")&&!findPreset(lib,"custom/more/invalid.ini"),"diagnostic line");
    click("OK");check(dialog==4&&b.error.empty()&&b.browsing,"dismiss modal and retry");
    click("Custom.ini");submit();
    check(b.error.empty()&&findPreset(lib,"custom/more/custom.ini"),"new file without full rescan");
    std::ofstream(dir/"Custom.ini")<<"[Profile]\nFormat=1\n[Tune Chest.*]\nBogus=3\n";
    check(!b.request.apply(root,lib,active,resolve).empty()&&findPreset(lib,"custom/more/custom.ini"),"keep old preset");
    click("Load rules");click("[Folder] Examples");click("Conditions.ini");submit();
    check(b.error.empty()&&active.conditions.size()==3&&active.armor.table[4][0]=="off","sample rules");
    ActorInfo actor{true,false,.5f,0,"",{},"ube"};
    active.armor.apply(actor,{42,ArmorTier::clothes},"");
    active.applyConditions(actor,1,2,3,[](auto){return false;});
    check(actor.preset=="gentle.ini","last matching condition wins");
    std::ofstream(rules/"Test.ini")<<"When = Off | Armor:Clothes\nWhen = Missing.ini | Body:UBE\n";
    FileRequest file{true,"Examples/Test.ini"};
    check(file.apply(root,lib,active,resolve).contains("line 2")&&active.conditions.size()==3,"reject incomplete rules");
    std::ofstream(rules/"Test.ini")<<"When = Firm.ini | Faction:0xB, Ref:0x1, NPC:0x2, Class:0x3, Item:0x2A, PresetType:Gentle.ini, Body:UBE, Armor:Clothes\n"
                                      "When = Off | Preset:Firm.ini\n";
    check(file.apply(root,lib,active,resolve).empty(),"form conditions");
    active.applyConditions(actor,1,2,3,[](auto){return false;});
    check(actor.preset=="gentle.ini","membership required");
    active.applyConditions(actor,1,2,3,[](auto id){return id==11;});
    check(actor.preset=="firm.ini"&&!actor.motionOff,"one redirect, no cascading");
    check(FileRequest{true,""}.apply(root,lib,active,resolve).empty()&&active.conditions.empty()&&
          active.armor.table[4][0]=="off","return to automatic");
    RegionalDefaults values;
    static int count=0;
    page.slider=[](const char*,int* v,int lo,int hi,const char*,int){
        ++count;*v=lo<0?80:hi;return true;
    };
    auto save=[&](const std::string& key,int v){
        check(WritePrivateProfileStringW(L"Regions",std::wstring(key.begin(),key.end()).c_str(),std::to_wstring(v).c_str(),
              (install.root/"KineticRig.ini").c_str())!=0,"region save");
    };
    button.clear();drawRegions(page,values,save);lib.load(install.root);
    check(count==12&&lib.regions==values&&values.gravity[5]==80&&values.jiggle[0]==200,"twelve saved sliders");
    Packet packet;auto& a=*packet.data;
    unsigned seen=0;
    ActorInfo sample{true,true,.5f,0,"",{},"3ba"};sample.addonMask=addon::all;
    for(auto& r:lib.bind(sample,{})){
        int region=RegionalDefaults::index(r.profile);
        if(region<0)continue;
        seen|=1u<<region;
        Q links{0,0,0,1};a.beginCapture(1,1,1);
        auto& j=a.stage(0,r.body,links,{}, {},region);a.control.y=1;
        check(j.response.z==r.body.response.z&&j.spring.w==r.body.spring.w,"neutral tuning");
        a.beginCapture(1,1,1,values);a.stage(0,r.body,links,{},{},region);
        check(j.response.z==2*r.body.response.z&&j.spring.w>0,"refresh cached body");
    }
    check(seen==63,"six regional bindings");
    page.slider=[](const char*,int*,int,int,const char*,int){return false;};
    button="Reset regional defaults";drawRegions(page,values,save);lib.load(install.root);
    check(lib.regions==RegionalDefaults{},"reset sliders");
    puts("PASS nested file browsers, error modal, transactional rules, conditions and twelve regional controls");
}
void previewChecks(){
    Installation install;
    auto path=install.root/"KineticRig"/"Presets"/"Personal";
    fs::create_directories(path);
    std::ofstream(path/"Watch.ini")<<"[Profile]\nFormat=1\nBody=3BA\n[Tune Chest.*]\nMotion=1.2\n";
    std::ofstream(path/"Invalid.ini")<<"[Profile]\nFormat=9\n[Tune Chest.*]\nMotion=1.2\n";
    Library lib;lib.load(install.root);
    PresetPicker picker;picker.refresh(lib,false);
    check(picker.paths.size()==6&&picker.chosen.empty()&&findPreset(lib,"personal/watch.ini")&&
        !findPreset(lib,"../invalid.ini")&&!findPreset(lib,"personal/invalid.ini"),"indexed presets only");
    MenuPage page;
    static std::string button,choose;
    page.print=[](const char*,const char*){};
    page.sameLine=[](float,float){};
    page.small=[](const char* name){return name==button;};
    page.combo=[](const char*,int* ix,const char* const* paths,int count,int){
        for(int i=0;i<count;++i)if(choose==paths[i]){*ix=i;return true;}
        return false;
    };
    auto click=[&](std::string action,std::string file=""){
        button=action;choose=file;
        return picker.draw(page,[&](const std::string& key){
            auto value=fs::path(key).wstring();
            return WritePrivateProfileStringW(L"Bodies",L"PlayerPreset",key.empty()?nullptr:value.c_str(),
                (install.root/"KineticRig.ini").c_str())!=0;
        });
    };
    check(click("Preview + 3 second motion test","Responsive.ini")==PresetPicker::Action::test&&
        picker.chosen=="responsive.ini"&&picker.saved.empty(),"preview without saving");
    lib.load(install.root);check(lib.playerPreset.empty(),"no implicit save");
    picker.refresh(lib,true);check(picker.chosen=="responsive.ini","preview survives rescan");
    click("Save preview for player");lib.load(install.root);picker.refresh(lib,false);
    check(picker.saved=="responsive.ini"&&picker.chosen==picker.saved,"persisted relative path");
    click("Preview file","Personal/Watch.ini");check(picker.chosen=="personal/watch.ini","nested file");
    click("Revert preview");check(picker.chosen=="responsive.ini","revert to saved");
    click("Clear player default");lib.load(install.root);
    check(lib.playerPreset.empty()&&picker.chosen.empty(),"clear saved player choice");
    ActorInfo player{true,true,1,0,"00UBE_BretonRace",{},"ube","UBE_AllRace.esp"};
    ArmorRules armor;armor.table[int(ArmorTier::heavy)][0]="off";
    WornArmor none{},clothes{0xFE53A8A8,ArmorTier::clothes,true},heavy{123,ArmorTier::heavy,false};
    armor.apply(player,heavy,"");
    applyPlayerPreset(lib,armor,player,heavy,"responsive.ini");
    check(player.motionOff&&player.preset.empty(),"no bypass of armor");
    armor.apply(player,clothes,"");
    applyPlayerPreset(lib,armor,player,clothes,"personal/watch.ini");
    check(player.preset.empty(),"no body mismatch");
    auto npc=player;npc.player=false;
    applyPlayerPreset(lib,armor,npc,clothes,"responsive.ini");
    check(npc.preset.empty(),"preview isolation");
    auto measure=[&](WornArmor gear,std::string key){
        armor.apply(player,gear,"");
        applyPlayerPreset(lib,armor,player,gear,key);
        auto rules=lib.bind(player,{});
        check(std::ranges::count(rules,true,&Rule::moving)==19,"UBE binding count");
        Packet input,result;auto& a=*input.data;auto& b=*result.data;
        Solver solver;
        int n=0;
        for(auto& r:rules)if(r.name.starts_with("L Breast0")&&r.moving){
            auto& j=a.jobs[n];j=r.body;j.basis=basis();j.links={0,0,float(n),float(n+1)};
            ++n;
        }
        check(n==3,"UBE chest chain");
        if(key.empty())check(std::abs(a.jobs[1].gain.z-.92f)<.001f&&std::abs(a.jobs[1].drag.z-31.18f)<.01f,"reported UBE 100 weight tuning");
        a.control=b.control={1.f/60,3,0,0};a.chains=b.chains=true;
        a.jobs[0].chain={1,2,lib.slack,lib.compliance};
        float peak=0;
        for(int f=0;f<240;++f){
            for(int i=0;i<n;++i){
                a.jobs[i].target={0,float(i)*3,MotionCheck::stimulus(f/60.f),f?0.f:1.f};
                b.jobs[i]=a.jobs[i];b.jobs[i].target.z=MotionCheck::stimulus((f+1)/60.f);b.jobs[i].target.w=0;
            }
            check(solver.solve(a),"preview solve");
            deliverPoses(a,b);
            for(int i=0;i<n;++i){
                auto v=b.results[i].offset;
                check(v.w>=0&&std::isfinite(v.z),"preview delivery");
                peak=std::max(peak,std::abs(v.z));
                if(f==239)check(std::abs(v.z)<.015f,"stimulus settles");
            }
        }
        return peak;
    };
    auto original=measure(clothes,""),bare=measure(none,""),firm=measure(none,"firm.ini"),responsive=measure(none,"responsive.ini");
    std::printf("UBE weight 100 test at 60 Hz: clothed %.4f bare %.4f firm %.4f responsive %.4f\n",original,bare,firm,responsive);
    check(original==bare&&firm<bare&&responsive>bare,"preview motion separation");
    puts("PASS preset picker, custom paths, save, revert, armor, NPC isolation and UBE motion sample");
}
void motionChecks(){
    MotionCheck sample;
    float pulse=MotionCheck::stimulus(.625f);
    check(pulse>3&&MotionCheck::drive(0,pulse)==pulse&&MotionCheck::drive(-1,pulse)==0,"preview scope");
    for(int region=0;region<6;++region){
        check(MotionCheck::drive(region,pulse)>0&&MotionCheck::drive(region,MotionCheck::stimulus(3))==0,"regional preview");
        sample.measure(region,region+1,{0,0,-1});
        sample.measure(region,region+11,{0,0,1});
        check(sample.regions[region].travel2==0,"independent resting offsets");
        sample.measure(region,region+1,{0,0,-.75f});
        check(sample.regions[region].travel2==.0625f,"regional movement");
    }
    check(sample.travel().contains("Thighs 0.250"),"regional report");
    sample.begin({},true);
    check(sample.travel().contains("Thighs --")&&sample.firstOffset.empty(),"regional report reset");
    TaskGate gate;auto first=gate.claim();
    check(first&&!gate.claim(),"single queued task");
    gate.reset();auto next=gate.claim();gate.finish(first);
    check(gate.current(next)&&!gate.current(first),"late callback cannot clear new session");
    gate.finish(next);check(gate.claim()!=0,"task disposition releases gate");
    check(skipCapture(1,8,.016f)&&!skipCapture(3,8,.051f),"prevent stale skip interval");
    DeliveryHealth health;
    check(!health.received(true)&&!health.received(true)&&health.received(true),"persistent late packets");
    for(int i=0;i<60;++i)check(!health.requestQueue(true),"direct recovery");
    check(health.requestQueue(true),"automatic queue recovery");
    Body now{};now.basis=basis();Guards limits;
    HeldPose held{basis(),{},{{0,0,.35f,0},{1,0,0},{0,1,0},{0,0,1}}};
    for(int i=0;i<3;++i){
        auto out=held.project(now,limits);
        check(out.offset.z==.35f&&out.offset.w==0,"late frame restores pose on new animation base");
    }
    now.target.z=33;check(held.project(now,limits).offset.w<0,"reject held teleport");
    now.target={0,0,0,1};check(held.project(now,limits).offset.w<0,"reject held reset");
    puts("PASS task generation, update interval, delivery fallback and held pose guards");
}
void deliveryChecks(){
    Packet old,now,reference;auto& a=*old.data;auto& b=*now.data;auto& r=*reference.data;
    constexpr int n=513;
    Solver cpu;
    a.control=b.control=r.control={1.f/60,n,0,0};
    b.chains=r.chains=true;
    for(int i=0;i<n;++i){
        auto& j=a.jobs[i];j.basis=basis();j.target={0,float(i),0,0};
        j.links={0,0,float(n-1-i),float(i+1)};j.gain.w=.25f*(i%9);
    }
    check(cpu.solve(a),"prepare indexed output");
    for(int i=0;i<n;++i){
        auto& job=b.jobs[i];
        job=a.jobs[n-1-i];
        job.basis.x={.96f,0,.28f};job.basis.z={-.28f,0,.96f};
    }
    for(int i:{3,62,126,255,318,444,510})b.jobs[i].chain={float(i+1),float(i+2),0,0};
    b.jobs[63].links.w+=1; // reused slot in a chain crossing the 64-job boundary
    b.jobs[127].target.z+=33;
    b.jobs[256].links.z=600;
    b.jobs[320].basis.origin.x=NAN;
    b.jobs[511].basis.x={0,0,1};b.jobs[511].basis.z={-1,0,0};
    b.jobs[11].target.w=1;
    b.jobs[16].basis.origin.w=1.75f;
    b.jobs[23].links.w=0;
    b.jobs[24].links.z=24.5f;
    b.jobs[25].links.z=NAN;
    for(int i=0;i<n;++i){
        auto& job=r.jobs[i]=b.jobs[i];
        auto it=std::find_if(a.jobs,a.jobs+n,[&](const Body& prior){
            return job.links.w!=0&&prior.links.w==job.links.w&&prior.links.z==job.links.z;
        });
        if(it==a.jobs+n)r.results[i].offset.w=-1;
        else r.results[i]=delayedPose(*it,a.results[it-a.jobs],job,r.guards);
    }
    protectChains(r);
    for(int rep=0;rep<8;++rep){
        deliverPoses(a,b);
        for(int i=0;i<n;++i){
            auto& p=b.results[i];auto& q=r.results[i];
            check((p.offset.w<0&&q.offset.w<0)||std::memcmp(&p,&q,sizeof(Pose))==0,"parallel delivery vs linear lookup");
        }
    }
    for(int k:{62,126,255,318,510})for(int i=k;i<k+3;++i)
        check(b.results[i].offset.w<0,"invalid chain released together");
    for(int i:{3,4,5,444,445,446})check(b.results[i].offset.w>=0,"valid chain retained");
    check(b.results[11].offset.w<0&&b.results[16].offset.w<0&&b.results[23].offset.w<0,"reset, scale and expired token");
    a.control.y=1;check(cpu.solve(a),"slot retirement");
    deliverPoses(a,b);check(b.results[0].offset.w<0,"unused slots cleared");

    Body rule{};rule.response.w=.5f;rule.drag.x=4;rule.tune.x=.2f;
    auto stage=[&](float token,float motion){
        b.beginCapture(motion,.25f,2);
        auto& j=b.stage(0,rule,{1,1,4,token},{60,1,1,0});
        b.control.y=1;
        return &j;
    };
    auto j=stage(22,.5f);j->chain={1,2,.2f};j->quality.w=1;b.schedule[0]={15,23,true,MotionPlan::asleep};
    j=stage(22,.5f);
    check(j->chain.x==0&&j->quality.w==0&&j->response.w==.25f&&j->drag.x==8&&j->tune.x==.05f,"packet reuse refreshes LOD and chain, no compounded tuning");
    check(!b.schedule[0].hz&&b.schedule[0].state==MotionPlan::integrated,"packet reuse drops prior cadence");
    check(stage(22,1)->response.w==.5f,"live tuning invalidates cache");
    rule.response.w=.8f;
    check(stage(23,1)->response.w==.8f,"rebind invalidates cache");
    puts("PASS reordered and retired slots, crossed chains, invalid poses, packet cache and tuning changes");
}
void captureChecks(){
    ActorInfo cached{true,false,.5f,0,"",{},"3ba"};
    auto next=cached;
    next.teammate=next.inScene=next.playerScene=true;
    next.measured[0]=.65f;
    check(!cached.refresh(std::move(next))&&cached.teammate&&cached.inScene&&cached.playerScene&&
          cached.measured[0]==.65f,"refresh maintenance state without rebinding");
    next=cached;
    next.teammate=next.inScene=next.playerScene=false;
    check(!cached.refresh(std::move(next))&&!cached.teammate&&!cached.inScene&&!cached.playerScene,
          "clear follower and scene state without changing presets");
    next=cached;next.allowRegions=false;
    check(cached.refresh(std::move(next))&&!cached.allowRegions,"rebind on regional permission change");
    next=cached;next.regional[1]="new.ini";
    check(cached.refresh(std::move(next))&&cached.regional[1]=="new.ini","rebind on changed selection");

    // Multiplication is enough to distinguish engine world transforms from
    // recomposed paths through animated local transforms.
    struct alignas(16) Node {Node* parent;int local,world;};
    Node nodes[]={{nullptr,1,1},{&nodes[0],2,10},{&nodes[1],3,30},
                  {&nodes[2],4,120},{&nodes[3],5,600},{&nodes[1],7,70}};
    int base=11,tip=13;
    ParentPath<Node> path;
    path.bind(&nodes[4],nodes,[&](Node* p){return p==&nodes[2]?0:p==&nodes[4]?1:-1;});
    struct Binding {int slot,base;bool changed;};
    Binding bindings[]={{1,base,true},{2,tip,false}};
    int pose=0;
    check(path.neutral(&nodes[4],nodes,bindings,pose)&&pose==10*base*4*tip&&path.covered(bindings),"cached parent and nested writes");
    bindings[0].slot=-1;bindings[0].changed=false;
    check(path.neutral(&nodes[4],nodes,bindings,pose)&&pose==120*tip&&!path.covered(bindings),"cached ownership handoff");
    nodes[2].parent=nodes;
    check(!path.neutral(&nodes[4],nodes,bindings,pose),"ancestor replacement invalidates descendants");
    nodes[2].parent=&nodes[1];
    struct Branch {
        ParentPath<Node> path;
        bool changed;
        int passes=0;
        void update(){++passes;}
    };
    Branch branches[3]{};
    for(int i=0;i<3;++i){
        branches[i].changed=true;
        branches[i].path.bind(nodes[i+2].parent,nodes,[&](Node* p){return p>=nodes+2?int(p-nodes)-2:-1;});
    }
    check(updateBranches(branches)==1&&branches[0].passes==1,"only highest changed parent updates");
    branches[0].changed=false;
    check(updateBranches(branches)==1&&branches[1].passes==1,"changed child under stationary parent updates");
    branches[1].changed=branches[2].changed=false;
    check(updateBranches(branches)==0,"unchanged branch");
    Node deep[67]{};
    for(int i=1;i<67;++i)deep[i]={&deep[i-1],1,2};
    deep[0].world=1;
    path.bind(&deep[66],deep,[&](Node* p){return p==&deep[1]?1:-1;});
    check(path.neutral(&deep[66],deep,bindings,pose)&&pose==tip,"deep path retains simulated ancestor");
    deep[1].parent=nullptr;
    check(!path.neutral(&deep[66],deep,bindings,pose),"reject disconnected path");
    puts("PASS actor refresh, shared parent capture, ownership changes and deep skeletons");
}
void cadenceChecks(){
    bool grant[6]{};
    std::vector<AttachmentRequest> entries{
        {10,false,false,true,5,2,&grant[0]},{11,false,false,false,10,4,&grant[1]},
        {12,true,false,false,0,8,&grant[2]},{13,false,true,true,100,8,&grant[3]},
        {14,false,false,false,10,4,&grant[4]},{15,false,false,false,12,1,&grant[5]}};
    Performance perf;
    check(!perf.rate(0,true,false)&&!perf.rate(0,true,true)&&perf.rate(1,false,false)==30&&
          perf.rate(2,false,false)==15&&perf.rate(2,true,true)==10,"distance and behind-camera defaults");
    perf.clothFarHz=0;
    check(!perf.rate(2,false,true)&&perf.rate(2,false,false)==15,"independent clothing override");
    check(prioritize(entries,21)==6&&grant[2]&&grant[3]&&grant[1]&&!grant[4]&&!grant[0]&&grant[5],"whole sets, camera, follower, id tie");
    check(prioritize(entries,0)==27&&std::ranges::none_of(grant,[](bool g){return g;}),"release denied sets");
    check(prioritize(entries,attachmentLimit)==0&&std::ranges::all_of(grant,[](bool g){return g;}),"return all reservations");
    Solver solver;
    Packet packet;auto& a=*packet.data;
    a.control={1.f/60,1,0,0};
    auto& j=a.jobs[0];j.basis=basis();j.links={0,0,10,1};
    j.low={-3,-3,-3};j.high={3,3,3};j.response={0,0,.5f,1};
    j.spring={150,150,150};j.drag={15,15,15};j.gain={1,1,1};j.spreadZ={0,0,1};
    auto& plan=a.schedule[0];
    auto step=[&](){
        check(solver.solve(a)&&compat::safePose(a.results[0]),"valid scheduled pose");
        return plan.state;
    };
    for(int rate:{30,15,10,17}){
        plan={uint8_t(rate),75,false};++j.links.w;
        check(step()==MotionPlan::integrated,"new actor starts now");
        int due=0;
        for(int t=0;t<120;++t){j.target.z+=.01f;due+=step()==MotionPlan::integrated;}
        check(due==2*rate,"elapsed time scheduler");
    }
    plan={15,0,true};++j.links.w;
    for(int i=0;i<50;++i)step();
    check(step()==MotionPlan::asleep,"settled nonreceiver sleeps");
    j.target.z+=.1f;
    check(step()==MotionPlan::integrated&&a.results[0].offset.z!=0,"wake on animation");
    plan.hz=0;
    check(step()==MotionPlan::integrated,"full rate on approach");
    plan.hz=10;step();check(step()==MotionPlan::interpolated,"between ticks");
    j.target.z+=500;
    check(step()==MotionPlan::integrated&&a.results[0].offset.z==0,"reset teleport on skipped frame");
    ++j.links.w;check(step()==MotionPlan::integrated,"slot recycled on skipped frame");
    j.target.w=1;check(step()==MotionPlan::integrated,"explicit reset");
    j.target.w=0;
    for(int t=0;t<60;++t)step();
    check(step()==MotionPlan::asleep,"sleep again");
    j.links.y=1;a.control.z=1;
    check(step()==MotionPlan::integrated,"wake on entering contact range");
    j.basis.x.x=NAN;
    check(solver.solve(a)&&a.results[0].offset.w<0,"invalid basis rejected during interpolation");
    j.basis=basis();j.links.y=0;j.target={};++j.links.w;j.gain.w=.5f;
    step();
    j.gain.w=30;
    for(int i=0;i<6;++i)step();
    j.gain.w=0;
    for(int i=0;i<15;++i){
        step();
        if(i>=6)check(a.results[0].offset.z==0,"no stale interpolation after recovery");
    }
    for(float frame:{1.f/30,1.f/60,1.f/120}){
        a.control.x=frame;plan={15,128,false};++j.links.w;step();
        int count=0;
        for(int t=0;t<int(std::round(2/frame));++t)count+=step()==MotionPlan::integrated;
        check(count==30,"same rate across different game frame rates");
    }
    puts("PASS attachment priority, time-based cadence, wake, invalidation and recovery");
}
void releaseChecks(){
    CrowdOptions gate;
    check(!gate.pause(500,0,false,1),"crowds opt-in");
    gate.enabled=true;
    for(int n:{11,12,13,1,12,0})for(bool player:{false,true})for(int armor=0;armor<=4;++armor)
        for(int d:{0,2047,2048,2049})check(gate.pause(n,float(d*d),player,armor)==
            (!player&&armor==1&&n>=12&&d<=2048),"crowd threshold, radius and release");
    struct Item {Rule rule;std::string key;int slot=-1;bool attachment=false;};
    std::array<Item,3> bones{};
    int next=0;
    for(auto& b:bones){b.rule.moving=true;b.key=std::to_string(++next);}
    bones[0].rule.source=true;bones[2].attachment=true;
    auto sync=[&](int n){
        MotionMask mask;mask.set("2",false);
        if(gate.pause(n,0,false,1))for(auto& b:bones)if(!b.attachment)mask.set(b.key,false);
        mask.sync(bones,[&](auto& b){b.slot=++next;},[](auto& b){b.slot=-1;});
    };
    sync(11);int old=bones[0].slot,attachment=bones[2].slot;
    sync(12);check(bones[0].slot<0&&bones[0].rule.source&&bones[2].slot==attachment,"crowd keeps animated sources and equipment");
    sync(11);check(bones[0].slot>old&&bones[1].slot<0&&bones[2].slot==attachment,"fresh resume preserving script stop");
    check(chestBit("L Breast01")==1&&chestBit("R Breast03")==32&&!chestBit("L Breast04"),"3BA helper weights");
    check(!interactionMoved(.01f,.0001f)&&interactionMoved(.2f,0)&&interactionMoved(0,.01f),"external displacement");
    Installation install;
    Library lib;lib.load(install.root);
    ActorInfo actor{true,false,.5f,0,"",{},"3ba"};
    auto baseline=lib.bind(actor,{});
    BoneEdit e{75,140,120,80,135};
    check(BoneEdit::parse(e.encode())==e&&!BoneEdit::parse("-1,2,0,0,0")&&
        !BoneEdit::parse("100,100,100,100,100x"),"bone edit validation");
    std::istringstream edits("[BoneOverrides]\n3ba|L Breast02="+e.encode()+"\n[Population]\nCrowdNPCs=0\nCrowdRange=9000\n");
    lib.readSettings(edits);
    check(lib.clothes.threshold==1&&lib.clothes.radius==8192,"crowd bounds");
    int changes=0;
    auto rules=lib.bind(actor,{});
    for(auto& b:baseline)for(auto& r:rules)if(r.name==b.name){
        if(b.name=="L Breast02"){
            check(std::abs(r.body.response.w-b.body.response.w*.75f)<1e-5f&&
                std::abs(r.body.spring.y-b.body.spring.y*1.4f)<.001f&&std::abs(r.body.drag.x-b.body.drag.x*1.2f)<.001f&&
                std::abs(r.body.tune.x-b.body.tune.x*.8f)<.001f&&
                std::abs(r.geometry.at(0).a.w-b.geometry.at(0).a.w*1.35f)<.001f,"single-bone tuning");
            ++changes;
        }else check(!std::memcmp(&r.body,&b.body,sizeof(Body)),"not another node");
    }
    check(changes==1,"one exact bone");
    std::istringstream undo("[BoneOverrides]\n3ba|L Breast02=100,100,100,100,100\n");
    lib.readSettings(undo);check(lib.boneEdits.empty(),"restore defaults");
    auto frame=basis();frame.origin={1,2,3,2};
    auto point=BoneEditor::endpoint(frame,{2,1,0,3},1);
    check(point.x==5&&point.y==4&&point.z==3&&point.w==6,"collision view transform");
    for(bool scalar:{false,true})for(float hz:{30.f,60.f,120.f}){
        Solver solver(scalar);Packet packet;auto& a=*packet.data;a.control={1/hz,2,0,0};
        Body body{};
        for(auto& r:baseline)if(r.name=="L Breast02")body=r.body;
        for(int i=0;i<2;++i){
            auto& j=a.jobs[i];j=body;j.basis=basis();j.links={0,0,float(i),float(i+1)};j.quality={180,1,float(i),0};
        }
        float peak[2]{};
        for(int t=0;t<hz*2;t++){
            for(int i=0;i<2;++i)a.jobs[i].target.z=-600*std::min(t/hz,.5f);
            check(solver.solve(a),"landing solve");
            for(int i=0;i<2;++i){
                float z=std::abs(a.results[i].offset.z);
                check(std::isfinite(z),"finite impact");peak[i]=std::max(peak[i],z);
                if(t>hz*1.8f)check(z<.05f,"settles after landing");
            }
        }
        std::printf("Landing %.0f Hz: %.3f vs guarded %.3f\n",hz,peak[0],peak[1]);
        check(peak[1]<peak[0]&&peak[1]>0,"reduced impact without disabling motion");
    }
    puts("PASS crowd gates, mesh diagnostics, bone edits, collision view, vertical impact");
}
void safetyChecks(){
    Installation install;
    std::ofstream(install.root/"KineticRig.ini",std::ios::app)<<"[Safeguards]\nResetDistance=10\nMaxRotationDegrees=5\nLengthTolerancePercent=9\nAsyncRotationDegrees=20\nRotateHistory=0\nRecoveryMs=120\nResetRotationDegrees=70\n";
    Library lib;lib.load(install.root);
    auto& v=lib.safety;
    check(v.distance==10&&v.rotation==5&&v.length==9&&v.asyncAngle==20&&!v.rotate&&v.recovery==120&&v.resetAngle==70,"INI safety controls");
    Solver cpu;
    Packet packet;auto& a=*packet.data;
    a.control={.01f,3,0,0};a.chains=true;
    for(int i=0;i<3;++i){
        auto& j=a.jobs[i];j.basis=basis();j.quality.z=1;
        j.links={0,0,float(i),float(i+1)};j.target.z=float(i);
    }
    auto& root=a.jobs[0];auto& mid=a.jobs[1];auto& tip=a.jobs[2];
    root.chain={1,2,0,0};root.gain.w=.5f;mid.gain.w=-2;tip.gain.w=3;
    auto run=[&](){check(cpu.solve(a),"safety solve");return a.results[0].offset.z;};
    run();
    auto z=[&](int i){return a.results[i].offset.z;};
    for(int i:{1,2})check(std::abs(z(i)-z(i-1))<.1201f,"sibling stretch and inversion cap");
    mid.quality.w=tip.quality.w=1;run();
    check(std::abs(z(1))<.1201f&&std::abs(z(2))<.1201f,"inherited parent translation");
    a.guards=Guards(SafetySettings{.length=0});run();check(z(2)==3,"disable length limit");
    a.guards=Guards();a.chains=false;mid.gain.w=1;
    root.gain.w=20;
    float last=.5f;
    for(int i=0;i<10;++i){
        float next=run();check(next<last&&next>=0&&z(1)==1,"smooth isolated recovery");last=next;
    }
    root.gain.w=.25f;run();check(std::abs(run()-.25f)<1e-5f,"re-engage recovered bone");
    root.gain.w=NAN;
    check(run()>0&&std::isfinite(z(0))&&z(1)==1,"nonfinite output quarantined");
    root.basis.x.x=NAN;run();
    check(a.results[0].offset.w<0&&z(1)==1,"invalid parent isolated");
    root.basis=basis();root.gain.w=0;
    root.links.x=1;root.links.y=1;root.tune={1,300};root.twist={2,2,2,1};
    root.pushLow={-3,-3,-3};root.pushHigh={3,3,3};
    a.control.z=2;a.control.w=1;
    for(int i=0;i<2;++i)a.shapes[i]={basis(),{0,0,0,1},{0,0,0,1},{float(i),1,1,0}};
    a.shapes[0].frame.origin.x=1;
    run();auto& o=a.results[0];
    check(std::abs((o.rx.x+o.ry.y+o.rz.z-1)*.5f-std::cos(.20943951f))<1e-5f,"combined Cayley angle cap");
    auto old=root;
    root.basis.x={0,0,1};root.basis.z={-1,0,0};
    check(delayedPose(old,o,root,a.guards).offset.w<0,"orientation gate");
    root.links.y=0;root.tune.y=0;run();
    check(o.offset.x==0&&o.offset.z==0,"discontinuous turn reset");
    root=old;run();root.links.y=0;root.tune.y=0;root.target.x=33;run();
    check(o.offset.x==0,"movement reset");
    puts("PASS chain limits, recovery, invalid inputs, rotation limits, sudden animation and stale packets");
}
void equipmentChecks(const fs::path& folder,bool playerOnly,size_t expected){
    Installation install;
    auto root=install.root/"KineticRig";
    FileBrowser browser;
    browser.review=cbpc::scan(folder);
    browser.importing=true;
    MenuPage ui{};
    ui.print=[](const char*,const char*){};ui.sameLine=[](float,float){};
    ui.small=[](const char* label){return std::string_view(label)=="Select all equipment";};
    ui.check=[](const char*,bool*){return false;};
    browser.draw(ui,root);
    auto& parts=browser.review.attachments;
    auto name=cbpc::save(root,parts,true);
    cbpc::Attachments active;active.load(root,name);
    ActorInfo actor{false,true,.5f,4};actor.motionOff=true;
    auto rules=active.bind(actor,true);
    check(rules.size()==expected,"equipment count "+std::to_string(rules.size())+" / "+std::to_string(expected));
    actor.player=false;actor.female=true;
    check(active.bind(actor,false).size()==(playerOnly?0:expected),"equipment scope");
    float swordPeak=0;
    for(int fps:{30,60,120}){
        Solver cpu;
        auto arena=std::make_unique<Arena>();
        arena->control={1.f/fps,float(expected),0,0};
        std::vector<float> peaks(expected);
        for(size_t i=0;i<expected;++i){
            auto& j=arena->jobs[i];j=rules[i].body;
            j.basis=basis();j.links={0,0,float(i),float(i+1)};
        }
        for(int t=0;t<5*fps;++t){
            float d=t<2*fps?.65f*std::sin(12.56637f*t/fps):0;
            for(size_t i=0;i<expected;++i)arena->jobs[i].target={d,.65f*d,.8f*d,float(t==0)};
            check(cpu.solve(*arena),"equipment solve");
            for(size_t i=0;i<expected;++i){
                auto& p=arena->results[i];check(compat::safePose(p),"equipment finite");
                auto peak=std::max({std::abs(p.offset.x),std::abs(p.offset.y),std::abs(p.offset.z),
                    std::abs(p.rx.y),std::abs(p.rx.z),std::abs(p.ry.z)});
                peaks[i]=std::max(peaks[i],peak);
                if(t==5*fps-1)check(peak<.002f,"equipment drift "+rules[i].name);
            }
        }
        for(size_t i=0;i<expected;++i){
            check(peaks[i]>.00001f,"no response "+rules[i].name);
            if(fps==60&&rules[i].name=="MOV WeaponSwordDefault")swordPeak=peaks[i];
        }
    }
    std::printf("PASS %zu equipment mappings, %s, 30/60/120 FPS, sword peak %.7f\n",
        expected,playerOnly?"player only":"both",swordPeak);
}
void compatibilityChecks(){
    using namespace compat;
    check(gtBody("hdt smp object - simple.esp",0x81a)&&gtBody("hdt smp object - simple.esp",0x837)&&
          !gtBody("other.esp",0x81a),"GT armor detection");
    check(controller("3bbb.esp",0x801)&&controller("3bbb.esp",0x847)&&!controller("3bbb.esp",0x84a)&&
          !controller("other.esp",0x801),"Shape Physics 3BA controllers");
    check(model("BHUNP/A/BaseShapeFull_1.nif")&&model("BHUNP\\BHUNPSMPMesh3BBBP_1.nif")&&
          model("!UBE\\Armor\\Mu3B\\3BBBCollisionArmorP_1.nif")&&!model("Armor\\body.nif"),"Shape models");
    check(owner(false,true,true,true,true,false)==Owner::local&&owner(true,true,false,true,false,false)==Owner::local&&
          owner(true,true,true,true,true,true)==Owner::gt&&owner(true,false,false,true,true,false)==Owner::shape&&
          owner(true,false,false,true,true,true)==Owner::local,"SMP coexistence");
    for(auto event:{"OStim_Start","OStim_SceneChanged","OStim_End","ostim_thread_start","ostim_thread_scenechanged","ostim_thread_end"})
        check(sceneTransition(event),"OStim event");
    check(!sceneTransition("OStim_SpeedChanged")&&!sceneTransition("GRIP_Touch"),"unrelated events");
    Pose p{};p.rx.x=p.ry.y=p.rz.z=1;check(safePose(p),"identity pose");
    p.offset.y=std::numeric_limits<float>::quiet_NaN();check(!safePose(p),"drop invalid transform");
    ChestMeasure chest;check(chest.percent()==-1,"no size data");
    auto size=[](float depth){
        ChestMeasure c;
        for(int i=0;i<20;++i){
            c.add(0,7,85);c.add(0,7,96);c.add(6,7+depth,96);c.add(-6,7+depth,96);
        }
        return c.percent();
    };
    check(size(.2f)==0&&size(.8f)>0&&size(.8f)<size(1.6f)&&size(1.7f)==100&&size(5.f)==125,"size drive");
    Installation install;
    Library defaults;defaults.load(install.root);
    check(!defaults.adaptChest&&defaults.smpAuto,"preserve tuning by default");
    std::ofstream(install.root/"KineticRig.ini")<<"[Population]\nAdaptChest=1\nSMPAuto=0\n[Regions]\nBreastJiggle=146\n";
    Library custom;custom.load(install.root);
    check(custom.adaptChest&&!custom.smpAuto&&custom.regions.jiggle[0]==146,"size toggle keeps tuning");
    std::ofstream(install.root/"CBPCMasterConfig_Equipment.txt")<<"[ConfigMap]\nMOV WeaponSwordDefault=Sword=IsPlayer()\n"
        "WeaponSword=Sword\nMOV WeaponSword Head=Sword\nHair01=Sword\n";
    std::ofstream(install.root/"CBPConfig_Equipment.txt")<<"Sword.stiffness .02\nSword.linearX 0\nSword.rotationalX .03\n";
    equipmentChecks(install.root,true,1);
    auto isolated=install.root/"Shape";fs::create_directory(isolated);
    std::ofstream(isolated/"CBPCBounceinterpolationconfig_ShapeSmall.txt")<<"UniqueName = ShapeSmall\nBelly.amplitude .6 .4\n";
    auto rejects=[&](bool explicitImport){try{cbpc::scan(isolated,explicitImport);return false;}catch(const std::exception&){return true;}};
    check(rejects(false)&&cbpc::scan(isolated,true).body.size()==1,"Shape profiles require isolated scan");
    std::ofstream(isolated/"CBPCBounceinterpolationconfig_ShapeLarge.txt")<<"Belly.amplitude 1.2\n";
    check(rejects(true),"reject overlapping Shape profiles");
    puts("PASS GT, Shape SMP, OStim boundaries, pose guard and chest size");
}
void importChecks(fs::path folder={}){
    Installation install;
    auto root=install.root/"KineticRig";
    bool fixture=folder.empty();
    if(fixture){
        folder=root/"Import";fs::create_directory(folder);
        std::ofstream(folder/"CBPCMasterConfig.txt")<<"\xef\xbb\xbf[ConfigMap]\nNPC L Butt=Side=IsFemale()\n"
            "Hair01=Soft=IsFemale()\nSkirt 01=Soft\nL Earring=Soft\nBraid02=Soft=HasKeyword(X)\n"
            "NPC Head [Head]=Soft\nNecklace01=Other\n[Other]\nCloak=Soft\n";
        std::ofstream(folder/"CBPConfig.txt")<<"Side.stiffness 0.02 0.04\nSide.linearX 1 .2\n"
            "Soft.stiffness 0.03\nSoft.linearX .7 .3\nSoft.damping .045\nSoft.rotationalZ .04\n";
        std::ofstream(folder/"CBPConfig_2.ini")<<"Side.linearX = .8 .2 # later file\n"
            "Side.linearXspreadforceZ +.45 .15 // shared motion\nSoft.unknown invalid\n";
        std::ofstream(folder/"CBPConfig_3.txt")<<"Conditions = IsFemale()\nSide.linearX 0\nOther.linearX 1\n";
    }
    FileBrowser browser;
    static std::string click;
    MenuPage ui{};
    ui.print=[](const char*,const char*){};ui.sameLine=[](float,float){};
    ui.small=[](const char* label){return click==label;};
    ui.check=[](const char* label,bool* value){if(click!=label)return false;*value=!*value;return true;};
    auto press=[&](std::string label){click=label;browser.draw(ui,root);};
    press("Import CBPC");press("Scan KineticRig/Import");
    check(browser.waiting&&browser.request.action==cbpc::Action::folder,"CBPC menu scan");
    browser.waiting=false;browser.review=cbpc::scan(folder);
    auto& review=browser.review;
    std::printf("%s\n%s\n",folder.filename().string().c_str(),review.summary.c_str());
    if(fixture)check(review.body.size()==1&&review.attachments.size()==3,"CBPC node/condition filters");
    if(!review.body.empty()){
        press("Import and preview body");
        auto file=browser.request;
        check(file.action==cbpc::Action::body,"CBPC preview menu");
        file.path=cbpc::save(root,file.parts,false);
        Library lib;lib.load(install.root);
        Assignments assignments;
        auto error=file.apply(root,lib,assignments,{});
        check(error.empty(),error);
        check(findPreset(lib,lower(file.path))!=nullptr,"CBPC preset discovery");
        check(file.path!=cbpc::save(root,file.parts,false),"CBPC non-destructive reimport");
        for(float w:{0.f,.5f,1.f}){
            ActorInfo actor{true,true,w,0,"",{},"3ba"};actor.preset=lower(file.path);
            auto rules=lib.bind(actor,{});
            auto hips=std::ranges::find(rules,"NPC L Butt",&Rule::name);
            check(hips!=rules.end(),"CBPC body bind");
            if(fixture)check(std::abs(hips->body.gain.x-std::lerp(.2f,.8f,w))<.001f,"CBPC weight order");
            if(fixture)check(std::abs(hips->body.spreadX.z-std::lerp(.15f,.45f,w))<.001f,"CBPC spread");
        }
        browser.waiting=false;
    }
    if(!fixture)return;
    for(auto& part:review.attachments){check(!part.selected,"CBPC requires opt in");press(part.label);}
    press("Enable selected attachments");
    check(browser.request.action==cbpc::Action::attachments,"CBPC enable menu");
    cbpc::Attachments attached;
    auto name=cbpc::save(root,browser.request.parts,true);
    std::ofstream(root/"Attachments"/"80-CBPC-002.ini")<<"[Group Attachment.Hair.Any]\nNodes=NPC Head [Head]\n";
    attached.load(root,name);
    ActorInfo actor{true,true,.5f,4};actor.motionOff=true;
    auto rules=attached.bind(actor,false);
    check(rules.size()==3&&attached.bind(actor,true).size()==2,"CBPC gear independent of armor and hair owner");
    actor.female=false;
    check(attached.bind(actor,false).size()==2,"CBPC sex restriction");
    for(int fps:{30,60,120}){
        Solver cpu;
        auto a=std::make_unique<Arena>();
        a->control={1.f/fps,3,0,0};
        for(int i=0;i<3;++i){
            auto& j=a->jobs[i];j=rules[i].body;j.basis=basis();j.links={0,0,float(i),float(i+1)};
            check(std::abs(j.gain.x-.5f)<.001f,"CBPC secondary gain");
        }
        float peak[3]{};
        for(int t=0;t<5*fps;++t){
            for(int i=0;i<3;++i)a->jobs[i].target={t<2*fps?.65f*std::sin(12.56637f*t/fps):0,0,0,float(t==0)};
            check(cpu.solve(*a),"CBPC secondary solve");
            for(int i=0;i<3;++i){
                float offset=std::abs(a->results[i].offset.x);
                check(offset<=1.25f&& (t<5*fps-1||offset<.01f),"CBPC finite bounded settling");
                peak[i]=std::max(peak[i],offset);
            }
        }
        for(float p:peak)check(p>.01f,"CBPC motion");
    }
    auto rejected=[](auto fn){try{fn();return false;}catch(const std::exception&){return true;}};
    check(rejected([&]{attached.load(root,"80-CBPC-002.ini");})&&attached.file==name,"CBPC reject structural edits");
    check(rejected([&]{attached.load(root,"../bad.ini");}),"CBPC reject path");
    attached.load(root,"");check(attached.bind(actor,false).empty(),"CBPC disable");
    std::ofstream(folder/"CBPConfig.txt")<<"Soft.linearX nan\n";
    check(rejected([&]{cbpc::scan(folder);}),"CBPC reject invalid motion");
    puts("PASS CBPC preview, attachment selection, ownership and 30/60/120 FPS playback");
}
#include "migration.hpp"
#include "regional_runtime.hpp"
#include "snapshots.hpp"
#include "smp_lab.hpp"
#include "maintenance.hpp"
#include "smp_runtime.hpp"
void skinReplay(const fs::path& path,unsigned expected){
    std::ifstream input(path,std::ios::binary);
    auto read=[&](void* dst,size_t size){check(bool(input.read(static_cast<char*>(dst),size)),"skin replay truncated");};
    auto word=[&]{unsigned v;read(&v,sizeof(v));return v;};
    auto name=[&]{auto n=word();check(n<=512,"skin name length");std::string value(n,' ');read(value.data(),n);return value;};
    unsigned count=0,points=0,measured=0;
    while(input.peek()!=EOF){
        auto bones=word(),active=word(),vertices=word(),stride=word(),offset=word();
        check(bones<=256&&active<=bones&&vertices<=65535&&stride<=64,"skin replay header");
        unsigned bits[256]{},mask=0,wanted=0;int groups[256]{};
        for(unsigned i=0;i<bones;++i){
            auto key=name();bits[i]=himboBit(key);mask|=bits[i];groups[i]=measureGroup(key);
        }
        for(unsigned i=0;i<active;++i)wanted|=himboBit(name());
        float reference[4];read(reference,sizeof(reference));
        std::vector<unsigned char> data(size_t(vertices)*stride);read(data.data(),data.size());
        PackedSkin skin{data.data(),vertices,stride,offset};
        auto label=std::format(" in skin {}",count+1);
        check(skin.valid()&&wanted&&skin.helpers(bits,bones,mask)==wanted,"packed helpers differ from skin lists"+label);
        unsigned partitions=word(),paletteMask=0;
        check(partitions&&partitions<=128,"partition count"+label);
        for(unsigned i=0;i<partitions;++i){
            unsigned nv=word(),nb=word();
            check(nv<=vertices&&nb<=256,"partition header"+label);
            std::vector<std::uint16_t> palette(nb);std::vector<float> weights(4*nv);
            std::vector<unsigned char> channels(4*nv);
            read(palette.data(),nb*2);read(weights.data(),nv*16);read(channels.data(),nv*4);
            paletteMask|=partitionHelpers(bits,bones,palette.data(),nb,channels.data(),weights.data(),nv,mask&~paletteMask);
        }
        check(paletteMask==wanted,"partition helpers differ from skin lists"+label);
        for(int i=0;i<4;++i){
            float result=zoneExtent(skin,groups,bones,i,.3f);
            check(std::abs(result-reference[i])<.001f,std::format("zone {} size {} expected {}",i,result,reference[i])+label);
            measured+=result>=0;
        }
        ++count;points+=vertices;
    }
    check(count&&count==expected&&measured,"incomplete skin replay");
    std::cout<<std::format("PASS {} skins, {} vertices, {} game-unit measurements and all unavailable zones\n",count,points,measured);
}
int main(int argc,char** argv)try{
    if(argc==4&&std::string(argv[1])=="--skin-replay"){skinReplay(argv[2],std::stoul(argv[3]));return 0;}
    if(argc==1||std::string(argv[1])=="--maintenance"){maintenanceChecks();testRouting::verify();if(argc>1)return 0;}
    if(argc==1||std::string(argv[1])=="--regional")regionalRuntime();
    if(argc==1||std::string(argv[1])=="--import")migrationChecks();
    if(argc>=2&&std::string(argv[1])=="--regional"){migrationChecks(argc>2?argv[2]:"");return 0;}
    if(argc==3&&std::string(argv[1])=="--migrate"){
        check(migrateSettings(argv[2])&&!migrateSettings(argv[2]),"one migration per installation");
        return 0;
    }
    if(argc==1||std::string(argv[1])=="--import")userSettingsChecks();
    if(argc==3&&std::string(argv[1])=="--shape"){
        Installation install;
        int count=0;
        for(auto& set:fs::directory_iterator(argv[2])){
            auto review=cbpc::scan(set.path(),true);
            check(!review.body.empty()&&review.attachments.empty(),"Shape profile selection");
            auto path=cbpc::save(install.root/"KineticRig",review.body,false);
            Library lib;lib.loadRigs(install.root/"KineticRig"/"Presets",true,path);
            check(lib.profiles.size()==1&&lib.warnings.empty(),"Shape conversion "+set.path().filename().string());
            ++count;
        }
        std::printf("PASS %d Shape Physics profile selections\n",count);
        check(count==412,"Shape selection count");
        return 0;
    }
    if(argc==4&&std::string(argv[1])=="--equipment"){
        equipmentChecks(argv[2],std::string(argv[3])=="player",47);return 0;
    }
    if(argc==3&&std::string(argv[1])=="--size"){
        std::ifstream in(argv[2]);std::string name;int count;
        while(in>>name>>count){
            ChestMeasure chest;float x,y,z;
            for(int i=0;i<count;++i){check(bool(in>>x>>y>>z),"size data");chest.add(x,y,z);}
            std::printf("%s %d\n",name.c_str(),chest.percent());
        }
        return 0;
    }
    if(argc==1||std::string(argv[1])=="--import")compatibilityChecks();
    if(argc>1&&std::string(argv[1])=="--import"){
        if(argc==2)importChecks();
        for(int i=2;i<argc;++i)importChecks(argv[i]);
        return 0;
    }
    if(argc==1)importChecks();
    Installation install;
    if(argc>2&&std::string(argv[1])=="--smf"){frameworkChecks(argv[2]);return 0;}
    if(argc>2&&std::string(argv[1])=="--addon"){
        for(auto& [mod,expected]:std::map<std::string,unsigned>{{"CBBE 3BA",0},{"UBE 2.0",addon::secondary},
              {"SOFTBODY - More perfect physical collision of the body",addon::all}}){
            std::ifstream f(fs::path(argv[2])/mod/"SKSE/Plugins/hdtSkinnedMeshConfigs/MaleGenitals.xml");
            check(bool(f),"missing XML "+mod);
            auto actual=addon::smpMask(std::string(std::istreambuf_iterator<char>(f),{}));
            check(actual==expected,"SMP mask "+mod);
            std::printf("PASS %s / reserved %02X\n",mod.c_str(),actual);
        }
        return 0;
    }
    if(argc>2&&std::string(argv[1])=="--grip"){std::ifstream file(argv[2]);gripChecks(file);return 0;}
    std::istringstream gripDefaults("[General]\nEnabled=true\n[Touch]\nFirstPersonArm=Auto\nHandOffset=7\n");
    gripChecks(gripDefaults);
    if(argc>2&&std::string(argv[1])=="--fit"){fitFixtures(argv[2],install.root);return 0;}
    if(argc>2&&std::string(argv[1])=="--meshes"){meshes(argv[2],install.root);return 0;}
    if(argc>1&&std::string(argv[1])=="--walk"){
        Library l;l.load(install.root);
        handoffTiming(l);
        for(bool scalar:{false,true}){
            Solver cpu(scalar);
            for(auto body:{"3ba","ube","bhunp"})walking(cpu,install.root,body);
        }
        return 0;
    }
    captureChecks();cadenceChecks();releaseChecks();settingChecks();menuChecks();addonChecks();savedFileChecks();fileChecks();previewChecks();motionChecks();deliveryChecks();safetyChecks();armorTests();assignmentTests();conflictTests();policyTests(install.root);switches();nativeProfiles();compareSimd();packetChecks();
    for(bool scalar:{false,true}){
        Solver cpu(scalar);
        std::printf("CPU %s\n",cpu.simd);
        verify(cpu);trajectory(cpu);
    }
    puts("PASS");
}catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());return 1;}
