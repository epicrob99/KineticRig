#pragma once
#include "integration.hpp"
namespace kr::bridge {
template<class Page,class Model> void drawControls(Page& page,Model& shared){
    auto& v=shared.config;
    page.print(shared.status.c_str(),nullptr);
    if(!shared.ready)return;
    auto toggleOption=[&](const char* label,int index){
        bool b=v[index]!=0;
        if(page.check(label,&b)){v[index]=b;shared.changed=true;return true;}
        return false;
    };
    const char* slots[]={"48","50","51","60"};
    const char* cups[]={"A","B","C","D"};
    const char* fixes[]={"Automatic","Disabled","Always when SMP is loaded"};
    auto select=[&](const char* label,int index,const char* const* opts,int n){
        if(page.combo(label,&v[index],opts,n,-1))shared.changed=true;
    };
    auto hotkey=[&](const char* label,int key){
        if(page.slider(label,&v[key],-1,281,"%d",0))shared.changed=true;
    };
    page.print("Keys use SKSE scan codes. Set -1 to unbind. Changes are saved with the game.",nullptr);
    hotkey("Player hotkey",playerKey);hotkey("NPC hotkey",npcKey);
    if(v[playerKey]==v[npcKey]&&v[playerKey]>=0)page.print("Duplicate key. Player takes precedence.",nullptr);
    toggleOption("Female player only",playerFemale);toggleOption("Female NPCs only",npcFemale);
    select("Player slot",playerSlot,slots,4);select("NPC slot",npcSlot,slots,4);select("NPC SMP cup",cup,cups,4);
    page.print("Slot and cup changes apply on the next equip.",nullptr);
    toggleOption("Player spell",playerSpell);toggleOption("NPC spells",npcSpell);
    toggleOption("Multiple NPCs",multiple);toggleOption("Area spell adds SMP instead of removing it",addMultiple);
    toggleOption("Reset pose on switch",reset);toggleOption("Log checks",checks);
    toggleOption("Show switch notifications",notifications);
    select("OBody collision reset",resetMode,fixes,3);
    page.print("Groups handed to SMP",nullptr);
    for(int i=0;i<6;i++)if(toggleOption(labels[i],breast+i))v[overrideGroups]=1;
    auto push=[&](ID id,int action){shared.work.push_back({id,action});};
    if(page.small("Restore groups from PhysicsManager.json"))push(0,reloadGroups);
    if(page.small("Toggle player SMP"))push(0x14,toggle);
    if(page.small("Restore saved SMP list"))push(0,restoreAll);
    if(!shared.actors.empty()){
        if(!shared.confirmClear){
            if(page.small("Remove SMP from all listed actors..."))shared.confirmClear=true;
        }else{
            if(page.small("Confirm removing SMP from all listed actors")){push(0,clearList);shared.confirmClear=false;}
            if(page.small("Cancel removal"))shared.confirmClear=false;
        }
    }
    page.print("Saved SMP actors. Select a name to remove SMP.",nullptr);
    for(auto& [id,text]:shared.actors)if(page.small(text.c_str()))push(id,drop);
}
} // namespace kr::bridge
