#pragma once
#include <array>
#include <string>
#include <set>
#include <filesystem>

namespace kr::lab {
struct Tune {
    int mass=100,gravity=100,damping=100,range=100,stiffness=100;
    bool freeze=false;
    bool operator==(const Tune&)const=default;
};
using Settings=std::array<Tune,7>;
struct Edited {
    std::string xml;
    std::set<std::string> dynamic;
    int changes=0;
};
Edited edit(const std::string& xml,const Settings& options);
Edited read(const std::filesystem::path& path,const Settings& options={});
std::string publish(const std::filesystem::path& root,const Edited& output);
Settings load(const std::filesystem::path&);
void save(const std::filesystem::path&,const Settings&);
}
