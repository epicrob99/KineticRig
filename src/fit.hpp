#pragma once
#include "engine.hpp"
#include <cstring>
namespace kr {
// A flattened skin may omit its NiAVObject pointer. Accept only a transform
// that is exactly the world member of an entry in this actor's bone table.
template<class Entry,class Transform>
const Entry* worldEntry(const Entry* entries,unsigned count,const Transform* world){
    if(!entries||!count||count>8192||!world)return nullptr;
    auto start=reinterpret_cast<std::uintptr_t>(&entries[0].world);
    auto address=reinterpret_cast<std::uintptr_t>(world);
    if(address<start)return nullptr;
    auto distance=address-start;
    if(distance%sizeof(Entry)||distance/sizeof(Entry)>=count)return nullptr;
    auto entry=entries+distance/sizeof(Entry);
    return &entry->world==world?entry:nullptr;
}
// Compare both sides of the chest with the sternum and upper abdomen in
// unposed BodySlide coordinates. Average the front 12 samples per band to
// reduce sensitivity to tessellation. Missing bands mean no size adjustment.
struct ChestMeasure {
    struct Band {
        std::array<float,12> front{};
        unsigned count=0;
        void add(float y){
            if(count<front.size())front[count++]=y;
            else if(y>front[0]){
                front[0]=y;
            }else return;
            if(count==front.size())std::iter_swap(front.begin(),std::min_element(front.begin(),front.end()));
        }
        float mean() const {float sum=0;for(auto y:front)sum+=y;return sum/front.size();}
    } left,right,center,ribs;
    void add(float x,float y,float z){
        if(!(y>0&&y<35&&std::abs(x)<11))return;
        if(z>83&&z<88&&std::abs(x)<4)ribs.add(y);
        if(z<=90||z>=107||!std::isfinite(z))return;
        if(std::abs(x)<2)center.add(y);
        else (x<0?left:right).add(y);
    }
    int percent() const {
        for(auto band:{&left,&right,&center,&ribs})if(band->count<12)return -1;
        float side=(left.mean()+right.mean())*.5f;
        float depth=side-std::lerp(ribs.mean(),center.mean(),.45f);
        if(depth<=.45f)return 0;
        if(depth<1.7f)return std::max(1,int(std::round((depth-.45f)*80)));
        return std::min(125,100+int(std::round((depth-1.7f)*15)));
    }
};
inline std::string bodyMesh(std::string shape,unsigned count){
    auto name=lower(shape);
    if(name=="himbo"||name.starts_with("himbo - body")||name.starts_with("himbo body"))return "himbo";
    if(name=="3ba"||name.starts_with("cbbe 3ba"))return "3ba";
    if(name.starts_with("bhunp"))return "bhunp";
    if(name=="ube"||name.starts_with("ube body"))return "ube";
    if(name=="baseshape"||name=="body"||name=="femalebody"||name=="cbbe"){
        if(count==19035||count==19039)return "bhunp";
        if(count==29298)return "ube";
        if(count==18436)return "3ba";
    }
    return {};
}
// SSE packed vertices store four half weights followed by four global bone
// indices. These are distinct from the per-partition palette on UBE.
inline float packedWeight(const unsigned char* data,unsigned bone){
    for(int i=0;i<4;++i)if(data[8+i]==bone){
        std::uint16_t h;
        std::memcpy(&h,data+2*i,2);
        if(h<0x2800||h>0x3c00)continue;
        return std::ldexp(float(1024+(h&1023)),int(h>>10)-25);
    }
    return 0;
}
// The renderer can retain packed influences after stripping per-bone vertex lists.
struct PackedSkin {
    const unsigned char* bytes=nullptr;
    unsigned count=0,stride=0,offset=0;
    bool valid()const{
        return bytes&&count>0&&count<=65535&&stride>=28&&stride<=64&&offset>=16&&offset<=stride-12;
    }
    static float weight(const unsigned char* row,int channel){
        std::uint16_t h;
        std::memcpy(&h,row+2*channel,2);
        if(h<0x400||h>0x3c00)return 0;
        return std::ldexp(float(1024+(h&1023)),int(h>>10)-25);
    }
    unsigned helpers(const unsigned* bits,unsigned bones,unsigned missing)const{
        if(!valid()||!missing)return 0;
        unsigned found=0;
        for(unsigned i=0;i<count&&found!=missing;++i){
            auto row=bytes+size_t(i)*stride+offset;
            for(int j=0;j<4;++j){
                auto index=row[8+j];
                if(index<bones&&(bits[index]&missing)&&weight(row,j)>0)found|=bits[index]&missing;
            }
        }
        return found;
    }
};
inline unsigned partitionHelpers(const unsigned* bits,unsigned bones,const std::uint16_t* palette,unsigned entries,
                                 const unsigned char* channels,const float* weights,unsigned vertices,unsigned missing){
    if(!palette||!channels||!weights||!vertices||vertices>65535||entries>256||!entries)return 0;
    unsigned found=0;
    for(unsigned j=0;j<4*vertices&&found!=missing;++j){
        auto index=channels[j];
        if(index<entries&&palette[index]<bones&&weights[j]>0&&weights[j]<=1)
            found|=bits[palette[index]]&missing;
    }
    return found;
}
inline int measureGroup(std::string name){
    auto s=lower(name);
    if(s.contains("breast")||s.starts_with("soft_l")||s.starts_with("soft_r")||s.contains("smpbrs"))return 0;
    if(s.contains("butt")||s.contains("glute"))return 1;
    if(s.contains("belly")||s.contains("abdomen"))return 2;
    if(s.contains("thigh"))return 3;
    return -1;
}
// Use the central 80% of each axis to ignore seams and isolated weight paint.
// Positions must still be in mesh coordinates so both sides use the same midline.
inline float zoneExtent(PackedSkin skin,const int* groups,unsigned bones,int zone,float minimum){
    if(!skin.valid()||!bones||bones>512||zone<0||zone>3||!(minimum>=.05f&&minimum<=.95f))return -1;
    std::array<std::array<std::vector<float>,3>,2> sides;
    for(unsigned i=0;i<skin.count;++i){
        auto vertex=skin.bytes+size_t(i)*skin.stride;
        auto row=vertex+skin.offset;
        float sum=0;
        for(int j=0;j<4;++j){
            unsigned index=row[8+j];
            if(index<bones&&groups[index]==zone)sum+=PackedSkin::weight(row,j);
        }
        if(sum<minimum)continue;
        float p[3];std::memcpy(p,vertex,sizeof(p));
        if(!std::isfinite(p[0]+p[1]+p[2]))continue;
        auto& axes=sides[zone!=2&&p[0]<0];
        for(int j=0;j<3;++j)axes[j].push_back(p[j]);
    }
    auto percentile=[](std::vector<float>& v,float q){
        auto at=q*(v.size()-1);
        auto i=size_t(at);
        auto it=v.begin()+i;
        std::nth_element(v.begin(),it,v.end());
        return std::lerp(*it,*std::min_element(it+1,v.end()),at-i);
    };
    float total=0;int samples=0;
    for(auto& axes:sides)if(axes[0].size()>=12){
        float volume=1;
        for(auto& v:axes){
            float hi=percentile(v,.9f),lo=percentile(v,.1f);
            volume*=hi-lo;
        }
        if(volume>0&&std::isfinite(volume)){total+=std::cbrt(volume);++samples;}
    }
    return samples?total/samples:-1.f;
}
// Weighted moments in the node's bind space. A single extreme vertex cannot
// enlarge a shape without bound. Always blend against the authored geometry.
struct Cloud {
    float sum=0,x=0,y=0,z=0,r2=0;
    unsigned samples=0;
    void add(float a,float b,float c,float w){
        float d=a*a+b*b+c*c;
        if(!(w>=.035f&&w<=1.01f&&d<24*24))return;
        w*=w;
        x+=w*a;y+=w*b;z+=w*c;r2+=w*d;sum+=w;++samples;
    }
    bool fit(SpherePair& shape,float blend) const {
        if(samples<12||sum<.18f||blend<=0)return false;
        float a=x/sum,b=y/sum,c=z/sum;
        float spread=r2/sum-a*a-b*b-c*c;
        if(!(spread>.01f&&spread<144))return false;
        auto& v=shape.a;auto& t=shape.b;
        if(v.w<=0||v.w!=t.w||v.x!=t.x||v.y!=t.y||v.z!=t.z)return false;
        auto shift=[&](float old,float pos){return old+blend*std::clamp(pos-old,-.65f*v.w,.65f*v.w);};
        float radius=std::clamp(std::sqrt(spread)*.87f,.62f*v.w,1.72f*v.w);
        t={shift(v.x,a),shift(v.y,b),shift(v.z,c),std::lerp(v.w,radius,blend)};
        v=t;return true;
    }
};
struct DeliveredPoses {
    std::array<int,BONES> indexes{};
    std::array<unsigned,BONES> generations{};
    std::array<Q,BONES> targets{};
    void clear(){generations.fill(0);}
    void remember(int slot,unsigned token,int index,Q target={}){indexes[slot]=index;generations[slot]=token;targets[slot]=target;}
    int lookup(int slot,unsigned token,Q target={}) const {
        auto& t=targets[slot];float x=t.x-target.x,y=t.y-target.y,z=t.z-target.z;
        return token&&generations[slot]==token&&x*x+y*y+z*z<=4096?indexes[slot]:-1;
    }
};
inline int detailLevel(float squared,bool player,int close,int medium){
    return player||squared<=float(close*close)?0:squared<=float(medium*medium)?1:2;
}
inline Q qualityFor(int tier,int contacts){
    return {tier==0?180.f:tier==1?120.f:60.f,float(std::min(contacts,4>>tier)),0,0};
}
}
