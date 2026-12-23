#include "fit.hpp"
#include "scheduler.hpp"
#include <random>
#include <stdexcept>
#include <cstdio>
#include <cstring>
using namespace kr;
using Clock=std::chrono::steady_clock;
void require(bool b){if(!b)throw std::runtime_error("invalid crowd replay");}
struct Case{std::string body; int actors; bool hands,async;};
struct Row{double total,caller;int hits;double sum;};
void run(Library& lib,Case c,int block){
    auto rules=lib.bind({true,false,.5f,0,"",{},c.body},{});
    std::map<std::string,int> labels;
    auto id=[&](std::string s){return labels.try_emplace(lower(s),int(labels.size())).first->second;};
    for(auto& r:rules){
        id(r.name);
        for(auto& s:r.ignoreSelf)exclude(r.body,id(s),true);
        for(auto& s:r.ignore)exclude(r.body,id(s),false);
    }
    auto pos=[&](std::string s){
        float sign=s.starts_with("R ")||s.starts_with("NPC R ")?1.f:-1.f;
        if(s.find("Breast")!=s.npos)return Q{sign*5,2.f*(s.back()-'2'),55,1};
        if(s.find("Hand")!=s.npos)return c.hands?Q{sign*9,0,55,1}:Q{sign*17,1,32,1};
        if(s.find("Forearm")!=s.npos)return Q{sign*15,-2,43,1};
        if(s.find("Butt")!=s.npos)return Q{sign*5,-5,32,1};
        if(s.find("Belly")!=s.npos)return Q{0,1,43,1};
        if(s.find("Thigh")!=s.npos)return Q{sign*5,s.find("Front")!=s.npos?2.f:-2.f,24,1};
        if(s.find("Calf")!=s.npos)return Q{sign*5,-2,11,1};
        return Q{sign,1,32,1};
    };
    // Cached job and geometry records, no game pointers.
    auto model=std::make_unique<Arena>();
    int n=0,m=0,colliders=0,chains=0;
    Frame basis={{0,0,0,1},{1,0,0},{0,1,0},{0,0,1}};
    for(int pass:{0,1}){
        for(int k=0;k<c.actors;++k){
            int seq[2][3]={{-1,-1,-1},{-1,-1,-1}};
            for(auto& r:rules){
                auto f=basis; f.origin=pos(r.name); f.origin.x+=40*(k%16-8); f.origin.y+=40*(k/16-8);
                if(pass==1&&r.moving){
                    require(n<BONES);
                    auto& j=model->jobs[n];j=r.body;j.basis=basis;j.target=f.origin;
                    j.links={float(m),r.affected?float(r.geometry.size()):0.f,float(n),float(n+1)};
                    j.quality=qualityFor(0,lib.contacts);j.quality.z=r.name.find("Breast")!=std::string::npos?1.f:0.f;
                    if(r.name.find("Breast0")!=r.name.npos)seq[r.name[0]=='R'][r.name.back()-'1']=n;
                    ++n;
                }
                if(!pass?r.source:(r.moving&&r.affected))for(auto& g:r.geometry){
                    require(m<SHAPES);float l=float(id(r.name));
                    model->shapes[m++]={f,g.a,g.b,{float(k+1),l,g.scale,l}};
                }
            }
            if(pass)for(auto& s:seq){
                require(s[0]>=0&&s[1]>=0&&s[2]>=0);
                model->jobs[s[0]].chain={float(s[1]),float(s[2]),lib.slack,lib.compliance};++chains;
            }
        }
        if(!pass)colliders=m;
    }
    require(n==19*c.actors&&colliders==8*c.actors&&m==27*c.actors&&chains==2*c.actors);
    Solver solver;Pipeline queue(solver);Packet input,result;
    Packet display; std::vector<Row> rows;
    for(int t=0;t<110;++t){
        float dz[260]{},hand[260]{};
        for(int k=0;k<c.actors;++k){
            dz[k]=1.3f*std::sin(.15f*t+k*.35f);hand[k]=.7f*std::cos(.18f*t+k*.41f);
        }
        auto& d=*display.data;
        d.control={1.f/60,float(n),float(m),float(colliders)};d.chains=true;
        if(c.async)for(int i=0;i<n;++i){
            d.jobs[i]=model->jobs[i];d.jobs[i].target.z+=dz[i/19];d.jobs[i].target.w=0;
        }
        auto start=Clock::now();
        auto& a=*input.data;
        a.beginCapture(1,1,1);a.control=d.control;a.chains=true;
        for(int i=0;i<n;++i){
            auto& rule=model->jobs[i];auto& j=a.stage(i,rule,rule.links,rule.quality,rule.chain);
            j.target=rule.target;j.basis=rule.basis;j.target.z+=dz[i/19];j.target.w=t?0.f:1.f;
        }
        for(int i=0;i<m;++i){
            auto& s=a.shapes[i];s=model->shapes[i];int k=int(s.tag.x)-1;
            s.frame.origin.z+=dz[k];
            if(i<colliders && s.frame.origin.z>50 && std::abs(s.frame.origin.x-40*(k%16-8))>7)
                s.frame.origin.x+=hand[k];
        }
        double waiting=0;
        if(c.async){
            require(queue.post(input));auto sent=Clock::now();
            require(queue.waitReady());auto ready=Clock::now();
            require(queue.receive(result,false)==1&&result.data.get()==&a);
            waiting=std::chrono::duration<double,std::micro>(ready-sent).count();
            if(t)deliverPoses(a,d);
        }else require(solver.solve(a));
        double sum=0;int hits=0;
        for(int i=0;i<n;++i){
            auto& p=(c.async&&t?d:a).results[i];require(p.offset.w>=0);hits+=p.offset.w>0;
            sum+=p.offset.x*.5+p.offset.y+p.offset.z+p.rx.x+p.ry.y+p.rz.z+p.offset.w;
        }
        double us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        require(std::isfinite(sum)&&((hits>0)==c.hands));
        if(t>=30)rows.push_back({us,us-waiting,hits,sum});
    }
    int t=30;
    for(auto r:rows)printf("%d,%s,%s,%d,%d,%s,%s,%d,%.3f,%.3f,%d,%.16g\n",block,solver.simd,c.body.c_str(),c.actors,n,c.hands?"touch":"clear",c.async?"async":"direct",t++,r.total,r.caller,r.hits,r.sum);
}
int main(){
    Library lib;lib.load("build/crowd091/SKSE/Plugins");require(lib.warnings.empty());
    std::vector<Case> cases;
    for(auto body:{"3ba","ube"})for(int actors:{32,64,101,128,256})for(bool touch:{false,true})for(bool async:{false,true})
        cases.push_back({body,actors,touch,async});
    std::mt19937 rng(472);
    puts("block,simd,body,actors,bones,scene,mode,step,total_us,caller_us,hits,checksum");
    for(int block=1;block<=3;++block){
        std::shuffle(cases.begin(),cases.end(),rng);
        for(auto c:cases)run(lib,c,block);
    }
}