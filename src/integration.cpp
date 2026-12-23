#include "integration.hpp"
#include "json.hpp"
namespace kr::bridge {
bool Settings::valid()const{
    for(int k=0;k<count;k++){
        int lo=k<=npcKey?-1:0;
        int hi=k<=npcKey?281:k<=npcSlot?3:k==resetMode?2:1;
        if(v[k]<lo||v[k]>hi)return false;
    }
    return true;
}
int Settings::groups()const{
    int mask=0;
    for(int i=0;i<6;i++)if(v[breast+i])mask|=1<<i;
    return mask;
}
void Settings::groups(int mask){
    for(int i=0;i<6;i++)v[breast+i]=(mask>>i)&1;
}
std::optional<int> readGroups(std::string_view json){
    if(json.empty()||json.size()>65536)return {};
    auto root=nlohmann::json::parse(json,nullptr,false);
    if(!root.contains("PhysicsManage")||!root["PhysicsManage"].contains("SMP"))return {};
    const auto& groups=root["PhysicsManage"]["SMP"];
    int mask=0;
    for(int i=0;i<6;i++){
        if(!groups.contains(labels[i]))return {};
        auto& value=groups.at(labels[i]);
        if(value.is_boolean()?value.get<bool>():value.is_number()&&value==1)mask|=1<<i;
        else if(!value.is_boolean()&&(!value.is_number()||value!=0))return {};
    }
    return mask;
}
const std::vector<std::string>& nodes(int bit){
    static const std::vector<std::string> table[]={
        {"L Breast01","L Breast02","L Breast03","R Breast01","R Breast02","R Breast03"},
        {"NPC Belly","HDT Belly"},{"NPC L Butt","NPC R Butt"},
        {"NPC L FrontThigh","NPC R FrontThigh","NPC L RearThigh","NPC R RearThigh",
         "NPC L RearCalf [LrClf]","NPC R RearCalf [RrClf]"},
        {"NPC L Pussy01","NPC R Pussy01","VaginaB1","Clitoral1"},
        {"NPC L Pussy02","NPC R Pussy02","NPC Pelvis [Pelv]"},
        {"GenitalsLag01","GenitalsLag02","GenitalsLag03","GenitalsLag04","GenitalsLag05","GenitalsLag06","GenitalsScrotumLag"}
    };
    return table[bit];
}
void merge(MotionMask& target,int groups){
    for(int i=0;i<7;i++)if(groups&(1<<i))target.batch(nodes(i),false);
}
}
