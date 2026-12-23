#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>
#include <sstream>
#include <string>
#include <cstdint>
#include <vector>
namespace kr {
std::string lower(std::string);
struct ShapeMapping {
    int source=-1;
    float minimum=0,maximum=0,threshold=.3f;
    bool worn=false,force=false;
    std::map<std::string,float> fallback;
    bool manual()const{return maximum>minimum;}
    bool valid()const{
        return source>=0&&source<5&&threshold>=.05f&&threshold<=.95f&&minimum>=0&&maximum<=10000&&
            ((minimum==0&&maximum==0)||manual());
    }
    // Paths are compared as data only. No model paths from a preset are opened.
    static std::string model(std::string path){
        if(path.empty()||path.size()>512||path.find_first_of("\r\n\t#;|:=*?")!=path.npos||
            path.find('\0')!=path.npos||path.contains(".."))return {};
        std::replace(path.begin(),path.end(),'/','\\');
        path=lower(path);
        if(path.starts_with("meshes\\"))path.erase(0,7);
        if(path.empty()||path.front()=='\\'||!path.ends_with(".nif"))return {};
        if(path.ends_with("_1.nif"))path[path.size()-5]='0';
        return path;
    }
    bool add(const std::string& path,float v){
        auto key=model(path);
        return !key.empty()&&v>=0&&v<=1&&fallback.size()<512&&fallback.emplace(key,v).second;
    }
    bool parse(const std::string& line){
        std::istringstream in(line);std::string tail;
        return bool(in>>source>>minimum>>maximum>>threshold>>worn>>force)&&!(in>>tail)&&valid();
    }
    std::string text()const{
        if(source<0)return {};
        std::string data=std::format("ShapeMeasure={} {} {} {} {} {}\n",source,minimum,maximum,threshold,int(worn),int(force));
        for(auto& [path,value]:fallback)data+=std::format("ShapeModel={}|{}\n",value,path);
        return data;
    }
    float factor(float extent,float native,bool measured,const std::string& path)const{
        bool available=manual()?extent>=0&&std::isfinite(extent):measured;
        if(force||!available)if(auto it=fallback.find(model(path));it!=fallback.end())return it->second;
        if(manual())return available?std::clamp((extent-minimum)/(maximum-minimum),0.f,1.f):-1.f;
        return native;
    }
    static float step(float t,int steps,float previous=-1){
        if(t<0||steps<1)return t;
        float exact=std::clamp(t,0.f,1.f)*steps;
        if(previous>=0&&previous<=1&&std::abs(exact-previous*steps)<.65f)return previous;
        return std::round(exact)/steps;
    }
};
// The active set is bounded by the simulation budget. Only compare measurements
// from the same zone and vertex cutoff, regardless of the destination region.
struct ShapePopulation {
    struct Entry { float threshold=0,value=-1; };
    std::array<std::map<std::uint32_t,Entry>,5> zones;
    void forget(std::uint32_t id){for(auto& zone:zones)zone.erase(id);}
    float observe(std::uint32_t id,const ShapeMapping& m,float value){
        if(!m.valid()||m.manual()||!std::isfinite(value)||value<=0)return -1;
        auto& zone=zones[m.source];
        zone[id]={m.threshold,value};
        std::vector<float> values;
        values.reserve(zone.size());
        for(auto& [_,entry]:zone)if(entry.threshold==m.threshold)values.push_back(entry.value);
        std::ranges::sort(values);
        auto rank=[&](float f){return values[size_t(std::round((values.size()-1)*f))];};
        float lo=rank(.1f),hi=rank(.9f);
        if(values.size()<5||lo==hi){
            float mid=(lo+hi)*.5f;
            lo=.85f*mid;hi=1.15f*mid;
        }
        return hi>lo?std::clamp((value-lo)/(hi-lo),0.f,1.f):.5f;
    }
};
}
