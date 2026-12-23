#include "assignments.hpp"
#include "fit.hpp"
#include "scheduler.hpp"
#include <cstdio>
#include <stdexcept>
using namespace kr;
void check(bool yes,const char* why){if(!yes)throw std::runtime_error(why);}
Frame frame(float sign=1){return {{0,0,0,1},{sign,0,0},{0,1,0},{0,0,sign}};}
int main()try{
    Library lib;lib.load("SKSE/Plugins");
    Assignments config;
    config.load("SKSE/Plugins/KineticRig/Assignments",lib,[](const FormToken& t)->ResolvedForm{
        if(t.id==0x14&&t.expected==Target::reference)return {Target::reference,0x14};
        return {};
    });
    for(auto& w:lib.warnings)puts(w.c_str());
    check(lib.warnings.empty(),"load preset");
    auto pick=[&](uint32_t id){return config.select(id,7,0,[](auto){return false;});};
    check(pick(0x14)=="personal/steady.ini"&&pick(123)=="","player selection");
    ActorInfo probe{true,true,.5f,0,"",{},"3ba"};
    config.armor.apply(probe,{1,ArmorTier::clothes,false},pick(0x14));
    check(probe.preset=="personal/steady.ini","clothes");
    config.armor.apply(probe,{1,ArmorTier::heavy,false},pick(0x14));
    check(probe.motionOff,"heavy");
    config.armor.apply(probe,{1,ArmorTier::light,true},pick(0x14));
    check(probe.preset=="medium.ini","light revealing");
    puts("body,preset,hz,turn_steps,before,max_world_x,fresh_wrong_steps,one_step_late_wrong_steps,settled,release,translation_peak");
    int wrong=0,refused=0;
    for(std::string body:{"3ba","ube","bhunp"})for(bool custom:{false,true})for(int fps:{30,60,120})for(int turns:{1,2,4,8,16}){
        ActorInfo actor{true,true,.5f,0,"",{},body};
        config.armor.apply(actor,{},custom?pick(0x14):std::string{});
        auto rules=lib.bind(actor,{});
        auto find=[&](std::string name)->Rule&{
            for(auto& r:rules)if(r.name==name)return r;
            throw std::runtime_error("missing node");
        };
        Packet pkt;auto& a=*pkt.data;Solver cpu;
        a.control={1.f/fps,3,4,1};a.chains=true;a.guards=Guards(lib.safety);
        auto hand=find("NPC L Hand [LHnd]").geometry.at(0);
        a.shapes[0]={frame(),hand.a,hand.b,{2,10,1,10}};
        a.shapes[0].frame.origin={1.5f,-2.f,0,1};
        for(int i=0;i<3;++i){
            auto& r=find("L Breast0"+std::to_string(i+1));
            auto& j=a.jobs[i];j=r.body;j.basis=frame();j.quality=qualityFor(0,lib.contacts);j.quality.z=1;
            j.links={float(i+1),1,float(i),float(i+1)};j.target={0,2.f*(i-1),0,0};
            auto g=r.geometry.at(0);a.shapes[i+1]={j.basis,g.a,g.b,{1,float(i),1,float(i)}};
            a.shapes[i+1].frame.origin={0,j.target.y,0,1};
            if(custom)check(std::abs(j.response.z-.3f)<1e-5f&&std::abs(j.pushHigh.x-.4f)<1e-5f,"custom tuning");
        }
        a.jobs[0].chain={1,2,lib.slack,lib.compliance};
        auto step=[&](){
            check(cpu.solve(a),"solve");
            for(int i=0;i<3;++i){
                auto& p=a.results[i];
                for(Q q:{p.offset,p.rx,p.ry,p.rz})check(std::isfinite(q.x+q.y+q.z+q.w),"finite");
            }
            return a.results[1].offset.x;
        };
        for(int t=0;t<fps;++t)step();
        float before=step();check(before<0,"stationary contact");
        Packet next;auto& d=*next.data;
        d.control=a.control;d.chains=true;d.guards=a.guards;
        int reversed=0;float first=0,after=0,worst=-1000,prevX=before,prevZ=0;
        int late=0;
        for(int t=0;t<fps+turns;++t){
            float a1=3.14159265f*std::min(t+1,turns)/turns;
            float c=std::cos(a1),ss=std::sin(a1);
            for(int i=0;i<3;++i){
                auto& j=d.jobs[i];j=a.jobs[i];
                j.basis.x={c,0,ss};j.basis.z={-ss,0,c};
                auto& s=a.shapes[i+1];s.frame.x=j.basis.x;s.frame.z=j.basis.z;
            }
            deliverPoses(a,d);
            Pose held=d.results[1];
            if(held.offset.w<0)++refused;
            else if(c*held.offset.x+ss*held.offset.z>0.0001f)++late;
            for(int i=0;i<3;++i)a.jobs[i]=d.jobs[i];
            prevX=step();prevZ=a.results[1].offset.z;
            after=c*prevX+ss*prevZ;
            if(!t)first=after;
            if(after>0.0001f)++reversed;
            worst=std::max(worst,after);
        }
        wrong+=late+reversed;
        check(after<0,"recovered");
        a.shapes[0].frame.origin.x=100;
        float rest=0;
        for(int t=0;t<2*fps;++t)rest=step();
        check(std::abs(rest)<.001f,"contact released");
        for(int i=0;i<3;++i)a.jobs[i].target.x=12;
        float peak=0;
        for(int t=0;t<fps;++t)peak=std::max(peak,std::abs(step()));
        for(int i=0;i<3;++i)a.jobs[i].target.x=120;
        check(std::abs(step())<.001f,"teleport history reset");
        printf("%s,%s,%d,%d,%.4f,%.4f,%d,%d,%.4f,%.4f,%.4f\n",
          body.c_str(),custom?"Personal/Steady.ini":"Default",fps,turns,before,worst,reversed,late,after,rest,peak);
    }

    check(!wrong&&refused>0,"wrong direction or missing stale pose rejection");
    fprintf(stderr,"PASS 90 turns, %d stale samples discarded\n",refused);
}catch(const std::exception& e){fprintf(stderr,"FAIL %s\n",e.what());return 1;}