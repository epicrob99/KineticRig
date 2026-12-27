#include "cbpc.hpp"
#include "fit.hpp"
#include "scheduler.hpp"
#include "replay_scene.hpp"
#include <cstdio>
#include <random>
#include <stdexcept>

using namespace kr;
using Clock=std::chrono::steady_clock;
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct Case {int npcs;bool clothed,async;};
struct ActorJobs {
    int first,end,bodyEnd,tier;
    bool behind;
    float x,y;
};
struct Result {
    double us,caller,nearSum,cloth2,body2;
    int integrated,hits;
};
static void run(Library& lib,const cbpc::Attachments& outfit,Case test,int block){
    auto model=std::make_unique<Arena>();
    std::map<std::string,int> labels;
    auto id=[&](const std::string& name){return labels.try_emplace(lower(name),int(labels.size())).first->second;};
    std::vector<ActorJobs> actors;
    std::vector<std::vector<Rule>> bindings;
    int worn=0;
    for(int k=0;k<=test.npcs;++k){
        // Every ten NPCs have the same distance mix. Distribute clothing
        // across all tiers, independent of contact and player status.
        int place=k?(k-1)%10:-1;
        bool dressed=k&&test.clothed&&((k*37+19)%100)<30;
        int radius=!k?0:place<2?360:place<5?780:place<9?1500:1800;
        float angle=2.9f*(float((k*73)%257)/257-.5f);
        bool behind=place==9;
        int tier=detailLevel(float(radius*radius),!k,lib.nearRange,lib.farRange);
        actors.push_back({0,0,0,tier,behind,radius*std::sin(angle),radius*std::cos(angle)*(behind?-1:1)});
        ActorInfo info{true,k==0,.5f,dressed?1:0,"",{},"3ba"};
        auto& rules=bindings.emplace_back(lib.bind(info,{}));
        if(dressed){
            auto extra=outfit.bind(info,false);
            require(extra.size()==8,"skirt binding");
            rules.insert(rules.end(),extra.begin(),extra.end());++worn;
        }
        for(auto& r:rules){
            id(r.name);
            for(auto& s:r.ignoreSelf)exclude(r.body,id(s),true);
            for(auto& s:r.ignore)exclude(r.body,id(s),false);
        }
    }
    if(test.npcs==100){
        int tiers[4]{};
        for(int i=1;i<=test.npcs;++i)++tiers[actors[i].behind?3:actors[i].tier];
        require(worn==(test.clothed?30:0)&&tiers[0]==20&&tiers[1]==30&&tiers[2]==40&&tiers[3]==10,"100 NPC mix");
    }
    int n=0,m=0,sources=0;
    for(int pass=0;pass<2;++pass){
        for(int k=0;k<=test.npcs;++k){
            auto& actor=actors[k];
            const bool contacts=actor.x*actor.x+actor.y*actor.y<lib.collisionDistance*lib.collisionDistance;
            int seq[2][3]={{-1,-1,-1},{-1,-1,-1}};
            actor.first=n;
            for(auto& r:bindings[k]){
                Frame frame={{0,0,0,1},{1,0,0},{0,1,0},{0,0,1}};
                frame.origin=replayPosition(r.name,true);
                frame.origin.x+=actor.x;frame.origin.y+=actor.y;
                if(pass&&r.moving){
                    require(n<BONES,"capacity");
                    auto& j=model->jobs[n];j=r.body;j.basis=frame;j.target=frame.origin;
                    j.links={float(m),contacts&&r.affected?float(r.geometry.size()):0.f,float(n),float(n+1)};
                    j.quality=qualityFor(actor.tier,lib.contacts);
                    if(r.name.find("Breast")!=r.name.npos)j.quality.z=1;
                    if(r.name.find("Breast0")!=r.name.npos)seq[r.name[0]=='R'][r.name.back()-'1']=n;
                    ++n;
                }
                if(contacts&&(!pass?r.source:r.moving&&r.affected))for(auto& g:r.geometry){
                    require(m<SHAPES,"shape capacity");
                    float key=float(id(r.name));
                    model->shapes[m++]={frame,g.a,g.b,{float(k+1),key,g.scale,key}};
                }
            }
            if(pass){
                actor.end=n;actor.bodyEnd=actor.first+19;
                require(n==actor.bodyEnd||n==actor.bodyEnd+8,"19 body and optional 8 clothing jobs");
                for(auto& s:seq){
                    require(s[0]>=0&&s[1]>s[0]&&s[2]>s[1],"chest chain");
                    model->jobs[s[0]].chain={float(s[1]),float(s[2]),actor.tier<2?lib.slack:0,lib.compliance};
                }
            }
        }
        if(!pass)sources=m;
    }
    require(n==19*(test.npcs+1)+8*worn,"total jobs");
    Solver solver;Pipeline queue(solver);Packet input,output,display;
    std::vector<Result> rows;
    constexpr int warmup=60;
    for(int t=0;t<warmup+120;++t){
        float dz[256]{},hand[256]{};
        auto& d=*display.data;
        d.control={1.f/60,float(n),float(m),float(sources)};d.chains=true;
        for(int k=0;k<=test.npcs;++k){
            auto& actor=actors[k];
            dz[k]=1.3f*std::sin(.15f*t+k*.35f);hand[k]=.7f*std::cos(.18f*t+k*.41f);
            if(test.async)for(int i=actor.first;i<actor.end;++i){
                auto& j=d.jobs[i];j=model->jobs[i];j.target.w=0;
                j.target.z+=1.3f*std::sin(.15f*(t+1)+k*.35f);
            }
        }
        auto start=Clock::now();
        auto& a=*input.data;
        a.beginCapture(1,1,1);a.control=d.control;a.chains=true;
        for(int k=0;k<=test.npcs;++k){
            auto& actor=actors[k];
#ifndef KR_BASELINE
            auto plan=[&](bool cloth){
                return MotionPlan{uint8_t(lib.performance.rate(actor.tier,actor.behind,cloth)),
                    uint8_t(((k+1)*2654435761u)>>24),lib.performance.sleep};
            };
            auto body=plan(false),gear=plan(true);
#endif
            for(int i=actor.first;i<actor.end;++i){
                auto& r=model->jobs[i];
                auto& j=a.stage(i,r,r.links,r.quality,r.chain);
                j.target=r.target;j.target.z+=dz[k];j.target.w=t?0.f:1.f;j.basis=r.basis;
#ifndef KR_BASELINE
                a.schedule[i]=i<actor.bodyEnd?body:gear;
#endif
            }
        }
        for(int i=0;i<m;++i){
            auto& s=a.shapes[i];s=model->shapes[i];int k=int(s.tag.x)-1;
            s.frame.origin.z+=dz[k];
            if(i<sources&&s.frame.origin.z>50&&std::abs(s.frame.origin.x-actors[k].x)>7)s.frame.origin.x+=hand[k];
        }
        double waiting=0;
        if(test.async){
            require(queue.post(input),"post");auto sent=Clock::now();
            require(queue.waitReady(),"wait");auto ready=Clock::now();
            require(queue.receive(output,false)==1&&output.data.get()==&a,"receive");
            waiting=std::chrono::duration<double,std::micro>(ready-sent).count();
            deliverPoses(a,d);
        }else require(solver.solve(a),"solve");
        double us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        double nearSum=0,cloth2=0,body2=0;int integrated=n,hits=0;
        for(auto& actor:actors)for(int i=actor.first;i<actor.end;++i){
            auto& p=(test.async?d:a).results[i];
            require(p.offset.w>=0&&std::isfinite(p.rx.x+p.ry.y+p.rz.z),"bad pose");
            hits+=p.offset.w>0;
            double norm=p.offset.x*p.offset.x+p.offset.y*p.offset.y+p.offset.z*p.offset.z;
            if(!actor.tier)nearSum+=norm+p.offset.w+p.rx.x+p.ry.y+p.rz.z;
            if(i>=actor.bodyEnd)cloth2+=norm;
            else body2+=norm;
#ifndef KR_BASELINE
            integrated-=a.schedule[i].state!=MotionPlan::integrated;
#endif
        }
        require(hits>0&&std::isfinite(body2+cloth2)&&(!worn||cloth2>0||!t),"contacts and clothing motion");
        if(t>=warmup)rows.push_back({us,us-waiting,nearSum,cloth2,body2,integrated,hits});
    }
    int frame=0;
    for(auto r:rows)std::printf("%d,%s,%d,%d,%d,%s,%d,%.3f,%.3f,%d,%d,%.16g,%.9g,%.9g\n",
        block,solver.simd,test.npcs,worn,n,test.async?"async":"direct",frame++,r.us,r.caller,r.integrated,r.hits,r.nearSum,r.body2,r.cloth2);
}
int main()try{
    Library lib;lib.load("SKSE/Plugins");require(lib.warnings.empty(),"profile load");
    auto root=std::filesystem::path("SKSE/Plugins/KineticRig");
    auto parts=cbpc::scan(root/"Import").attachments;
    for(auto& part:parts)part.selected=true;
    cbpc::Attachments outfit;outfit.load(root,cbpc::save(root,parts,true));
    std::vector<Case> cases;
    for(int npcs:{10,50,100,255})for(bool clothed:{false,true})for(bool async:{false,true})cases.push_back({npcs,clothed,async});
    std::mt19937 rng(915);
    puts("block,simd,npcs,worn,jobs,mode,frame,total_us,caller_us,integrated,hits,near_sum,body2,cloth2");
    for(int block=0;block<3;++block){
        std::shuffle(cases.begin(),cases.end(),rng);
        for(auto c:cases)run(lib,outfit,c,block);
    }
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
