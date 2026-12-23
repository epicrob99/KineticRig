#pragma once
#include "engine.hpp"
namespace kr::regional {
int region(std::string_view group);
bool valid(std::string_view key);
void adjust(Rule&,std::string_view key,float value,int armor);
}
