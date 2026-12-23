#include "regional.hpp"

namespace kr::regional {
int region(std::string_view g){
    if(g.starts_with("chest."))return 0;
    if(g=="hips")return 1;
    if(g=="abdomen")return 2;
    if(g.starts_with("legs."))return 3;
    if(g.starts_with("addon."))return 4;
    if(g=="hands"||g=="forearms")return 5;
    if(g=="pelviccontact")return 6;
    return -1;
}
namespace {
struct Field {std::string_view name;Q Body::*member;float lo,hi;};
constexpr Field fields[]={
    {"spring",&Body::spring,9.86f,3950},{"angular",&Body::angular,9.86f,3950},
    {"drag",&Body::drag,.1f,377},{"angulardrag",&Body::angularDrag,.1f,377},
    {"curve",&Body::curve,0,400},{"angularcurve",&Body::angularCurve,0,400},
    {"gain",&Body::gain,-3,3},{"twist",&Body::twist,-.6f,.6f},
    {"low",&Body::low,-16,0},{"high",&Body::high,0,16},
    {"rotationlow",&Body::rotationLow,-12,0},{"rotationhigh",&Body::rotationHigh,0,12},
    {"spreadx",&Body::spreadX,-2,2},{"spready",&Body::spreadY,-2,2},{"spreadz",&Body::spreadZ,-2,2}
};
const Field* field(std::string_view name){
    if(name.size()<2||std::string_view("xyz").find(name.back())==name.npos)return nullptr;
    name.remove_suffix(1);
    for(auto& f:fields)if(f.name==name)return &f;
    return nullptr;
}
}
bool valid(std::string_view key){
    if(!key.starts_with("mul.")&&!key.starts_with("add."))return false;
    key.remove_prefix(4);
    if(key.starts_with("l.")||key.starts_with("r."))key.remove_prefix(2);
    return field(key)||key=="motion"||key=="radius"||key=="gravity"||key=="trim"||
        key=="clothes"||key=="light"||key=="heavy"||key=="contact";
}
void adjust(Rule& r,std::string_view key,float amount,int armor){
    bool mul=key.starts_with("mul.");
    key.remove_prefix(4);
    if(key.starts_with("l.")||key.starts_with("r.")){
        bool left=r.name.starts_with("L ")||r.name.starts_with("NPC L ");
        bool right=r.name.starts_with("R ")||r.name.starts_with("NPC R ");
        if(!(key.front()=='l'?left:right))return;
        key.remove_prefix(2);
    }
    auto edit=[&](float& x,float lo,float hi){x=std::clamp(mul?x*amount:x+amount,lo,hi);};
    auto& b=r.body;
    if(auto f=field(key)){
        auto& v=b.*(f->member);
        edit(key.back()=='x'?v.x:key.back()=='y'?v.y:v.z,f->lo,f->hi);
    }else if(key=="motion"||(key=="clothes"&&armor==1)||(key=="light"&&armor==2)||(key=="heavy"&&armor>=3))
        edit(b.response.w,0,2);
    else if(key=="contact")edit(b.tune.x,0,4);
    else if(key=="gravity")edit(b.spring.w,-200,200);
    else if(key=="trim")edit(b.gravity.w,-4,4);
    else if(key=="radius"){
        for(auto& shape:r.geometry){
            edit(shape.a.w,0,100);edit(shape.b.w,0,100);
        }
        std::erase_if(r.geometry,[](auto& s){return s.a.w<=0||s.b.w<=0;});
        if(r.geometry.empty())r.source=r.affected=r.fit=false;
    }
}
}
