#pragma once
#include "engine.hpp"
#include <sstream>
#include <stdexcept>
#include <cstring>

namespace kr {
// Store a complete regional layer in the SKSE co-save. Neither a dynamic actor
// ID nor an in-progress preview is published to the global preset folders.
struct Personal {
    struct Ultra {
        uint32_t ref=0,base=0,mode=0;
        bool valid()const{return ref&&base&&(ref>>24)!=0xff&&(base>>24)!=0xff&&mode>=1&&mode<=3;}
        bool wants(bool scene,bool withPlayer)const{
            return valid()&&(mode==1||(mode==2&&scene)||(mode==3&&withPlayer));
        }
    };
    std::map<uint32_t,Ultra> ultra;
    struct Key {
        uint32_t ref=0,base=0,zone=0;
        auto operator<=>(const Key&)const=default;
    };
    struct Entry {
        std::string text;
        Library::Native preset;
    };
    static constexpr size_t maxRecord=65536,maxRecords=1024;
    std::map<Key,Entry> saved;
    std::optional<std::pair<Key,Entry>> preview;
    bool shapes=false;
    static Entry parse(std::string text){
        if(text.empty()||text.size()>maxRecord||text.contains('\0'))throw std::runtime_error("Invalid private preset size.");
        Library scratch;std::istringstream reader(text);
        Library::Native f;f.name="private.ini";f.selectable=true;
        if(lower(text).contains("[sliders]"))throw std::runtime_error("Private presets require Tune sections.");
        scratch.readRig(reader,std::move(f),{});
        if(!scratch.warnings.empty()||scratch.profiles.size()!=1||
            std::ranges::any_of(scratch.profiles.front().sections,[](auto& s){return !s.tune;}))
            throw std::runtime_error("Cannot read private regional preset.");
        return {std::move(text),std::move(scratch.profiles.front())};
    }
    void assign(Key key,std::string value,bool temporary=false){
        if(!key.ref||!key.base||key.zone>=regionNames.size())throw std::runtime_error("Invalid private actor or region.");
        if(temporary)preview=std::make_pair(key,parse(std::move(value)));
        else{
            if(value.empty())saved.erase(key);
            else{
                if(!saved.contains(key)&&saved.size()>=maxRecords)throw std::runtime_error("Private preset limit reached.");
                saved.insert_or_assign(key,parse(std::move(value)));
            }
            if(preview&&preview->first==key)preview.reset();
        }
        shapes=(preview&&preview->second.preset.shapeSteps)||std::ranges::any_of(saved,[](auto& p){return p.second.preset.shapeSteps;});
    }
    Library::Layers layers(uint32_t ref,uint32_t base)const{
        Library::Layers result{};
        for(auto i=saved.lower_bound({ref,base,0});i!=saved.end()&&i->first.ref==ref&&i->first.base==base;++i)
            result[i->first.zone]=&i->second.preset;
        if(preview&&preview->first.ref==ref&&preview->first.base==base)
            result[preview->first.zone]=&preview->second.preset;
        return result;
    }
    static std::string encode(Key k,const Entry& e){
        uint32_t header[]={k.ref,k.base,k.zone};
        return std::string(reinterpret_cast<const char*>(header),sizeof(header))+e.text;
    }
    template<class Resolve> bool decode(std::string_view data,Resolve resolve){
        uint32_t h[3];
        if(data.size()<=sizeof(h)||data.size()>maxRecord+sizeof(h))return false;
        std::memcpy(h,data.data(),sizeof(h));data.remove_prefix(sizeof(h));
        Key key{resolve(h[0]),resolve(h[1]),h[2]};
        if(!key.ref||!key.base||key.zone>=regionNames.size()||saved.contains(key))return false;
        try{assign(key,std::string(data));return true;}
        catch(const std::exception&){return false;}
    }
};
}
