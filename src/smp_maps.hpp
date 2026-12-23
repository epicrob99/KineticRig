#pragma once
#include "assignments.hpp"
#include <charconv>
#include <fstream>

namespace kr {
struct SmpMaps {
    using Key=std::pair<uint32_t,std::string>;
    std::map<Key,std::string> routes;
    std::map<Key,std::string> sources;
    static bool source(std::string path){
        path=lower(path);
        return (path.starts_with("skse\\")||path.starts_with("meshes\\"))&&path.ends_with(".xml")&&
            !path.starts_with("skse\\plugins\\kineticrig\\smp\\")&&
            !path.contains("..")&&path.size()<256&&path.find_first_of(":/|*?<>\"\r\n\t")==path.npos&&!path.contains('\0');
    }
    void read(const std::filesystem::path& dir,const ResolveForm& resolve,std::vector<std::string>& warnings){
        namespace fs=std::filesystem;
        routes.clear();sources.clear();
        if(!fs::is_directory(dir)||fs::is_symlink(dir))return;
        std::set<Key> ambiguous;
        for(auto& item:fs::directory_iterator(dir,fs::directory_options::skip_permission_denied)){
            auto file=item.path();
            if(file.extension()!=".krmap"||item.is_symlink()||!item.is_regular_file())continue;
            auto reject=[&]{warnings.push_back("Skipped SMP mapping "+file.filename().string());};
            if(item.file_size()>1024){reject();continue;}
            auto name=file.stem().string();
            auto xml=dir/(name+".xml");
            if(name.empty()||name.size()>64||name.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-")!=name.npos||
                !fs::is_regular_file(xml)||fs::is_symlink(xml)||!fs::file_size(xml)){reject();continue;}
            std::string who,original,extra;
            std::ifstream input(file);
            if(!std::getline(input,who)||!std::getline(input,original)||std::getline(input,extra)||!source(original)){
                reject();continue;
            }
            unsigned id=0x14;
            if(who!="Player"){
                auto bar=who.find('|');
                if(!bar||bar==who.npos||who.find_first_of(":/\\\t")!=who.npos){reject();continue;}
                FormToken t;t.expected=Target::reference;t.plugin=who.substr(0,bar);
                auto ext=lower(t.plugin);
                if(!ext.ends_with(".esp")&&!ext.ends_with(".esm")&&!ext.ends_with(".esl")){reject();continue;}
                std::string_view value(who);value.remove_prefix(bar+1);
                if(value.starts_with("0x")||value.starts_with("0X"))value.remove_prefix(2);
                auto end=value.data()+value.size();
                auto p=std::from_chars(value.data(),end,t.id,16);
                if(p.ec!=std::errc{}||p.ptr!=end||!t.id||t.id>0xffffff){reject();continue;}
                auto found=resolve(t);
                if(found.type!=Target::reference||!found.id){reject();continue;}
                id=found.id;
            }
            Key k{id,lower(original)};
            if(ambiguous.contains(k)||routes.contains(k)){
                routes.erase(k);ambiguous.insert(k);reject();continue;
            }
            routes.emplace(k,"SKSE\\Plugins\\KineticRig\\SMP\\"+name+".xml");
            sources[k]=original;
        }
    }
};
}
