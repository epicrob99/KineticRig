#pragma once
#include "engine.hpp"
namespace kr::migration {
struct Plan {
    std::map<std::string,std::string> files;
    std::vector<std::string> notes;
    std::string rules,summary;
    int rows=0;
};
Plan scan(const std::filesystem::path& input);
std::string publish(const std::filesystem::path& root,const Plan& plan,bool assignments);
}
