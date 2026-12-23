// Host replay using the same binding and solver as the SKSE DLL.
#include "fit.hpp"
#include "addon.hpp"
#include "scheduler.hpp"
#include <fstream>
#include <stdexcept>
#include <cstring>
#include <iostream>
using namespace kr;
static void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Point {float x,y,z;};
int main(int argc,char** argv)try{
    bool disabled=argc==7&&std::string_view(argv[6])=="disabled";
    require(argc==6||disabled,"usage: tuning baseline selected motion.bin poses.bin fps");
    Library original, lib;
    original.load(argv[1]);lib.load(argv[2]);
    for(auto& w:lib.warnings)std::cerr<<w<<"\n";
    require(lib.warnings.empty()&&original.warnings.empty(),"profile load failed");
    std::ifstream path(argv[3],std::ios::binary);
    std::ofstream out(argv[4],std::ios::binary);
    require(path.good()&&out.good(),"trace files");
    Packet packet;auto& a=*packet.data;Solver cpu;
    const int count=disabled?17:24;
    a.beginCapture(1,1,1,lib.regions);
    a.control={1.f/std::stoi(argv[5]),float(count),0,0};a.guards=Guards(lib.safety);
    auto stage=[&](int slot,const Rule& r){
        int region=RegionalDefaults::index(r.profile);
        auto quality=qualityFor(0,lib.contacts);quality.z=region==0?1.f:0.f;
        auto& j=a.stage(slot,r.body,{0,0,float(slot),float(slot+1)},quality,{},region);
        j.basis={{0,0,0,1},{1,0,0},{0,1,0},{0,0,1}};
    };
    const char* names[]{"L Breast01","L Breast02","L Breast03","NPC L Butt","NPC Belly"};
    for(int k=0;k<3;k++){
        ActorInfo actor{true,false,k*.5f,0,"",{},"3ba"};
        for(auto body:{"ube","bhunp","generic","3ba"}){
            actor.body=body;
            auto before=original.bind(actor,{}),after=lib.bind(actor,{});
            require(before.size()==after.size(),"node count changed");
            for(size_t i=0;i<before.size();++i){
                require(before[i].name==after[i].name,"node order");
                int region=RegionalDefaults::index(before[i].profile);
                if(region>=0&&region<3)require(after[i].body.drag.w>0,"shared region missing motion");
                else if(region==3||region==4){
                    auto expected=before[i].body;
                    expected.spring.w=after[i].body.spring.w;
                    expected.response.z=after[i].body.response.z;
                    require(!std::memcmp(&expected,&after[i].body,sizeof(Body)),"leg tuning changed unrelated settings");
                }else
                    require(!std::memcmp(&before[i].body,&after[i].body,sizeof(Body)),"unrelated profile changed");
            }
        }
        actor.preset="firm.ini";
        for(auto& r:lib.bind(actor,{}))if(r.name=="L Breast01")
            require(std::abs(r.body.response.z-(.24f+.03f*k))<.0001f,"preset precedence");
        actor.preset.clear();
        auto rules=lib.bind(actor,{});
        for(int i=0;i<5;i++){
            auto r=std::find_if(rules.begin(),rules.end(),[&](auto& rule){return rule.name==names[i];});
            require(r!=rules.end()&&r->body.drag.w>0,"missing tuning");
            if(i<4){
                auto mirror=std::string(names[i]);mirror[i<3?0:4]='R';
                auto right=std::find_if(rules.begin(),rules.end(),[&](auto& rule){return rule.name==mirror;});
                require(right!=rules.end()&&right->body.twist.z>0&&
                        right->body.twist.z==-r->body.twist.z,"mirrored yaw");
            }
            stage(k*5+i,*r);
        }
    }
    ActorInfo adult{false,true,.5f,0,"",{},"generic"};
    adult.addonMask=addon::all;
    auto helperRules=lib.bind(adult,{});
    require(std::ranges::count(helperRules,true,&Rule::moving)==(disabled?0:7),"SOS/TNG mode");
    auto legs=lib.bind(ActorInfo{true,false,.5f,0,"",{},"3ba"},{});
    for(int i=15;i<count;++i){
        auto& rules=i<17?legs:helperRules;
        auto name=i==15?"NPC L FrontThigh":i==16?"NPC L RearCalf [LrClf]":addon::helpers[i-17];
        auto r=std::ranges::find(rules,name,&Rule::name);
        require(r!=rules.end()&&r->moving,"missing leg or helper");
        stage(i,*r);
    }
    // Check every optional file via normal preset selection, including decreasing weights.
    if(std::filesystem::is_directory(std::filesystem::path(argv[2])/"KineticRig/Presets/Motion")){
        for(std::string family:{"verysoft","realistic","elasticity"})for(int low=0;low<4;low++)for(int high=0;high<4;high++){
            for(auto body:{"3ba","bhunp","ube","generic"}){
            ActorInfo actor{true,true,.5f,0,"",{},body};
            actor.preset="motion/"+family+"/"+char('a'+low)+"-"+char('a'+high)+".ini";
            int found=0;
            for(auto& r:lib.bind(actor,{}))if(r.profile.starts_with("chest.")){
                float hz=family=="verysoft"?1.6824f:family=="realistic"?1.805f:2.958f;
                if(r.name=="L Breast01")require(std::abs(std::sqrt(r.body.spring.z)/6.2831853f-hz)<.01f,"style");
                require(std::abs(r.body.response.w-(.1f+.15f*(low+high)))<.0001f,"weight curve");
                ++found;
            }
            require(found==(actor.body=="generic"?2:6),"missing paired preset nodes");
            }
        }
    }
    std::ofstream rotation(std::string(argv[4])+".angles",std::ios::binary);
    std::ofstream extra(std::string(argv[4])+".extra",std::ios::binary);
    Point point;
    while(path.read(reinterpret_cast<char*>(&point),sizeof(point))){
        for(int i=0;i<count;++i)a.jobs[i].target={point.x,point.y,point.z,0};
        require(cpu.solve(a),"solver failed");
        for(int i=0;i<count;++i){
            auto& pose=a.results[i];
            Point angle{(pose.rz.y-pose.ry.z)*.5f,(pose.rx.z-pose.rz.x)*.5f,(pose.ry.x-pose.rx.y)*.5f};
            require(std::isfinite(angle.x+angle.y+angle.z)&&
                angle.x*angle.x+angle.y*angle.y+angle.z*angle.z<.044f,"rotation limit");
            if(i<15)rotation.write(reinterpret_cast<const char*>(&angle),sizeof(angle));
            auto q=pose.offset;
            require(q.w>=0&&std::isfinite(q.x+q.y+q.z),"rejected or nonfinite pose");
            Point result{q.x,q.y,q.z};
            (i<15?out:extra).write(reinterpret_cast<const char*>(&result),sizeof(result));
        }
    }
    require(path.eof()&&out.good()&&rotation.good()&&extra.good(),"trace I/O failure");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
