#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace kr::snapshots {
using Files=std::map<std::string,std::string>;
using Path=std::filesystem::path;
struct Plan {
    std::string name;
    Files before,after;
    std::string summary()const;
};
std::vector<std::string> list(const Path&);
std::string save(const Path&,bool automatic=false);
Plan preview(const Path&,const std::string&);
std::string restore(const Path&,const Plan&);
}
