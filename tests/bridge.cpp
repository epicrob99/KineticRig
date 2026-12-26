#include "integration_ui.hpp"
#include <stdexcept>
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace kr::bridge;
void check(bool ok){if(!ok)throw std::runtime_error("3BA regression");}
struct TestUI {
    std::string pressed;
    int clicks=0;
    bool hit(const char* id){if(pressed!=id)return false;++clicks;return true;}
    void print(const char*,const char*){}
    bool small(const char* label){return hit(label);}
    bool check(const char* label,bool* v){if(!hit(label))return false;*v=!*v;return true;}
    bool combo(const char* label,int* index,const char* const*,int n,int){
        if(!hit(label))return false;*index=n-1;return true;
    }
    bool slider(const char* label,int* key,int lo,int,const char*,int){
        if(!hit(label))return false;*key=lo;return true;
    }
};
struct TestModel {
    bool changed=false,ready=false,confirmClear=false;
    std::string status;
    Settings config;
    std::vector<Request> work;
    std::vector<std::pair<ID,std::string>> actors{{42,"NPC [0000002A]"}};
};
void uiTests(){
    Handshake link;
    check(link.due(0)&&!link.fallback()&&!link.due(0));
    check(link.due(2)&&link.fallback());
    for(int n=2;n<12;++n)check(link.due(2));
    check(!link.due(0)&&!link.due(1));
    for(int n=0;n<6;++n)check(!link.due(2));
    check(link.due(2));
    link.restart();check(link.due(0)&&link.attempts==1);
    TestModel model;
    TestUI ui{"Toggle player SMP"};
    drawControls(ui,model);check(model.work.empty()&&!model.changed);
    model.ready=true;
    auto click=[&](const char* name){
        ui.pressed=name;ui.clicks=0;drawControls(ui,model);check(ui.clicks==1);
    };
    click("Player hotkey");click("NPC hotkey");
    click("Player slot");click("NPC slot");click("NPC SMP cup");
    check(model.changed&&model.config[playerKey]==-1&&model.config[npcKey]==-1);
    check(model.config.armor(true)==3&&model.config.armor(false)==19);
    for(auto label:labels)click(label);
    check(model.config[overrideGroups]&&model.config.groups()==0);
    for(auto label:{"Player spell","NPC spells","Multiple NPCs","Female player only",
        "Female NPCs only","Area spell adds SMP instead of removing it","Reset pose on switch",
        "Log checks","Show switch notifications","OBody collision reset"})click(label);
    check(model.config[resetMode]==2&&model.config[multiple]&&!model.config[addMultiple]&&model.config.valid());
    click("Toggle player SMP");click("Restore saved SMP list");click("Restore groups from PhysicsManager.json");
    click("NPC [0000002A]");click("Remove SMP from all listed actors...");click("Cancel removal");
    check(model.work.size()==4&&model.work[0].id==20&&model.work[0].op==toggle&&model.work[1].op==restoreAll);
    check(model.work[2].op==reloadGroups&&model.work[3].op==drop&&model.work[3].id==42);
    click("Remove SMP from all listed actors...");click("Confirm removing SMP from all listed actors");
    check(model.work.back().op==clearList&&!model.confirmClear);
    puts("PASS menu interactions and clear confirmation");
}
int main(int argc,char** argv)try{
    uiTests();
    std::array<unsigned,2> owned{12,14};
    auto equipped=[](unsigned bit){return bit==1?12u:bit==(1u<<31)?71u:0u;};
    check(blockedSlot(1|2,owned,equipped)==0);
    check(blockedSlot(1|(1u<<31),owned,equipped)==61);
    check(blockedSlot(1,owned,[](unsigned){return 19u;})==30);
    if(argc==2){
        std::ifstream file(argv[1]);std::ostringstream text;text<<file.rdbuf();
        auto mask=readGroups(text.str());check(mask.has_value());printf("Imported mask = %d\n",*mask);
    }
    Settings s;check(s.valid()&&s.groups()==63);
    s[playerKey]=-1;check(s.valid());s[playerKey]=282;check(!s.valid());
    s[playerKey]=78;
    for(int cupIndex=0;cupIndex<4;cupIndex++)for(int slot=0;slot<4;slot++){
        s[cup]=cupIndex;s[playerSlot]=s[npcSlot]=slot;
        check(s.armor(true)==slot&&s.armor(false)==4+4*cupIndex+slot);
    }
    check(!readGroups("")&&!readGroups("{}")&&!readGroups("{"));
    for(int i=0;i<=all;i++){
        std::string doc=R"({"PhysicsManage":{"SMP":{)";
        for(int j=0;j<6;j++){
            if(j)doc+=",";
            doc+=std::string("\"")+labels[j]+"\":"+((i&(1<<j))?(j%2?"true":"1"):(j%2?"false":"0"));
        }
        auto mask=readGroups(doc+"}}}");check(mask&&*mask==i);
        s.groups(i);check(s.groups()==i&&s.valid());
        Owners owners;owners.change(14,scene,true);owners.assign(14,true,i);owners.assign(25,true,all);
        check(owners.mask(14)==(i|scene)&&owners.mask(25)==all);
        kr::MotionMask base;base.set("Arm",false);merge(base,i);
        check(!base.allows("arm"));
        for(int j=0;j<6;j++)for(auto n:nodes(j))check(base.allows(kr::lower(n))==!(i&(1<<j)));
        if(i==all)check(base.stopped.size()==24);
        kr::MotionMask handoff;merge(handoff,scene);
        check(handoff.stopped.size()==7&&!handoff.allows("genitalslag06")&&!handoff.allows("genitalsscrotumlag"));
        owners.assign(14,false,0);check(owners.mask(14)==scene&&owners.listed.size()==1);
        owners.change(14,scene,false);check(!owners.mask(14));
    }
    check(!canAdd(s,true,true,false)&&canAdd(s,false,true,true)&&!canAdd(s,false,false,true));
    check(resolve(toggle,true,false,true)==drop&&resolve(toggle,false,true,true)==drop);
    check(resolve(multi,false,false,true)==add&&resolve(multi,false,false,false)==drop);
    check(!s.fix(false,false)&&s.fix(true,false)&&s.fix(false,true));
    s[resetMode]=1;check(!s.fix(true,true));s[resetMode]=2;check(s.fix(false,false));
    puts("PASS 64 group combinations, state separation, slots, switches, SMP and OBody policies");
}catch(const std::exception& e){puts(e.what());return 1;}
