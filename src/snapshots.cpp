#include "snapshots.hpp"
#include "json.hpp"
#include <format>
#include <chrono>
#include <fstream>
#include <set>
#include <algorithm>
#include <windows.h>

namespace kr::snapshots {
namespace fs=std::filesystem;
namespace {
constexpr size_t maxFile=1024*1024,maxTotal=16*maxFile;
void require(bool ok){if(!ok)throw std::runtime_error("Unsafe, changed or unreadable Kinetic Rig backup. Check the files and permissions.");}
bool linked(const Path& p){
    auto flags=GetFileAttributesW(p.c_str());
    if(flags==INVALID_FILE_ATTRIBUTES){
        auto e=GetLastError();require(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND);
        return false;
    }
    return (flags&FILE_ATTRIBUTE_REPARSE_POINT)!=0;
}
Path folder(const Path& root){
    auto dir=root/"Backups"/"Profiles";
    require(!linked(root)&&!linked(dir.parent_path())&&!linked(dir));return dir;
}
bool valid(std::string_view s){
    if(s.size()>210||s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _.-/")!=s.npos||
       s.find("..")!=s.npos||s.find("//")!=s.npos||s.find(" /")!=s.npos||s.find("./")!=s.npos)return false;
    return s=="User.ini"||s=="Assignments/zz-KineticRig-Editor.ini"||s=="Assignments/zz-KineticRig-Rules.ini"||
        (s.starts_with("SMP/")&&s.ends_with(".krlab"))||
        (s.ends_with(".ini")&&(s.starts_with("Assignments/Imported/")||s.starts_with("Presets/Custom/")||
         s.starts_with("Presets/Regional/")||s.starts_with("Presets/Imported/")||s.starts_with("Attachments/")));
}
Path checked(const Path& root,const std::string& name){
    require(valid(name));
    Path file=root;
    for(auto part:Path(name)){
        auto key=part.string();
        if(auto i=key.find('.');i!=key.npos)key.resize(i);
        for(char& c:key)if(c>='a'&&c<='z')c-=32;
        require(key!="CON"&&key!="NUL"&&key!="AUX"&&key!="PRN"&&
            !(key.size()==4&&(key.starts_with("COM")||key.starts_with("LPT"))&&std::isdigit(key[3])));
        file/=part;require(!linked(file));
    }
    if(fs::exists(file))require(fs::is_regular_file(file)&&fs::hard_link_count(file)==1);
    return file;
}
std::string read(const Path& p,size_t limit){
    require(!linked(p)&&fs::is_regular_file(p));
    auto size=fs::file_size(p);require(size<=limit);
    std::string out(size,'\0');std::ifstream in(p,std::ios::binary);
    require(bool(in.read(out.data(),size))&&in.peek()==EOF&&!in.bad());
    return out;
}
Files collect(const Path& root){
    folder(root);
    Files all;size_t bytes=0;
    auto add=[&](const std::string& s){
        auto file=checked(root,s);
        if(!fs::exists(file))return;
        auto data=read(file,maxFile);bytes+=data.size();require(bytes<=maxTotal&&all.size()<4096);
        all.emplace(s,std::move(data));
    };
    for(auto name:{"User.ini","Assignments/zz-KineticRig-Editor.ini","Assignments/zz-KineticRig-Rules.ini"})add(name);
    for(auto rel:{"Presets/Custom","Presets/Regional","Presets/Imported","Assignments/Imported","Attachments","SMP"}){
        auto dir=root/rel;
        require(!linked(dir.parent_path())&&!linked(dir));
        if(!fs::exists(dir))continue;
        for(auto& item:fs::recursive_directory_iterator(dir)){
            require(!linked(item.path()));
            if(!item.is_regular_file())continue;
            auto s=item.path().lexically_relative(root).generic_string();
            if((s.starts_with("SMP/")?s.ends_with(".krlab"):s.ends_with(".ini")))add(s);
        }
    }
    return all;
}
bool profile(const std::string& name){
    return (name.starts_with("Manual-")||name.starts_with("Auto-")||name.starts_with("Before-"))&&
        name.size()<80&&name.ends_with(".krbackup")&&name.find("..")==name.npos&&
        name.find_first_not_of("0123456789-",name.find('-'))==name.size()-9;
}
Files load(const Path& root,const std::string& name){
    require(profile(name));auto j=nlohmann::json::parse(read(folder(root)/name,4*maxTotal));
    require(j.at("format")=="KineticRig/1");
    auto data=j.at("files").get<Files>();require(data.size()<=4096);
    std::set<std::string> used;size_t bytes=0;
    for(auto& [s,content]:data){
        checked(root,s);
        auto id=s;for(auto& c:id)if(c>='A'&&c<='Z')c+=32;
        bytes+=content.size();
        require(used.insert(id).second&&content.size()<=maxFile&&bytes<=maxTotal&&content.find('\0')==content.npos);
    }
    return data;
}
void publish(const Path& file,const std::string& data,bool replace){
    fs::create_directories(file.parent_path());
    auto tmp=file;tmp+=L".tmp";
    auto h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    require(h!=INVALID_HANDLE_VALUE);
    DWORD n=0;bool ok=WriteFile(h,data.data(),DWORD(data.size()),&n,nullptr)&&n==data.size()&&FlushFileBuffers(h);
    ok=CloseHandle(h)&&ok;
    if(!ok||!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0))){
        std::error_code ec;fs::remove(tmp,ec);require(false);
    }
}
std::string archive(const Path& root,const Files& data,const char* kind){
    auto now=std::chrono::system_clock::now();
    auto name=std::format("{}-{:%Y%m%d-%H%M%S}-{}.krbackup",kind,std::chrono::floor<std::chrono::seconds>(now),now.time_since_epoch().count());
    auto encoded=nlohmann::json{{"format","KineticRig/1"},{"files",data}}.dump();
    require(encoded.size()<=4*maxTotal);
    publish(folder(root)/name,encoded,false);
    require(load(root,name)==data);return name;
}
}
std::vector<std::string> list(const Path& root){
    auto dir=folder(root);std::vector<std::string> names;
    if(fs::exists(dir))for(auto& entry:fs::directory_iterator(dir)){
        auto name=entry.path().filename().string();
        if(profile(name)&&!linked(entry.path())&&entry.is_regular_file())names.push_back(name);
    }
    std::ranges::sort(names,std::greater{},[](auto& name){return name.substr(name.find('-'));});
    return names;
}
std::string save(const Path& root,bool automatic){
    auto data=collect(root);require(!data.empty());
    if(automatic){
        for(auto& file:list(root))if(file.starts_with("Auto-")){
            if(load(root,file)==data)return {};
            break;
        }
    }
    return archive(root,data,automatic?"Auto":"Manual");
}
Plan preview(const Path& root,const std::string& name){
    return {name,collect(root),load(root,name)};
}
std::string Plan::summary()const{
    size_t add=0,replace=0;
    for(auto& [name,content]:after){
        auto f=before.find(name);
        if(f==before.end())++add;
        else if(f->second!=content)++replace;
    }
    return std::format("{} to add, {} to replace, {} current files unchanged. No files removed.",add,replace,before.size()-replace);
}
std::string restore(const Path& root,const Plan& plan){
    require(load(root,plan.name)==plan.after&&collect(root)==plan.before);
    auto fallback=archive(root,plan.before,"Before");
    std::vector<std::string> written;
    try{
        for(auto& [name,value]:plan.after){
            auto p=checked(root,name);
            auto prior=plan.before.find(name);
            if(prior!=plan.before.end()&&prior->second==value)continue;
            publish(p,value,prior!=plan.before.end());
            written.push_back(name);
        }
    }catch(...){
        for(auto& name:written){
            auto p=checked(root,name);
            if(plan.before.contains(name))publish(p,plan.before.at(name),true);
            else if(read(p,maxFile)==plan.after.at(name))fs::remove(p);
        }
        throw;
    }
    return fallback;
}
}
