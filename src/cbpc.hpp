#pragma once
#include "engine.hpp"

namespace kr::cbpc {
enum class Action { none, scan, folder, body, attachments, disable };
struct Part {
    std::string label,section;
    bool selected=false;
};
struct Review {
    std::vector<Part> body,attachments;
    std::string summary;
    std::vector<std::string> notes;
};
Review scan(const std::filesystem::path& folder,bool isolated=false);
// All output names are generated locally and never replace an existing preset.
std::string save(const std::filesystem::path& root,const std::vector<Part>& parts,bool attachments);
struct Attachments {
    Library library;
    std::string file;
    void load(const std::filesystem::path& root,const std::string& name);
    std::vector<Rule> bind(ActorInfo actor,bool dynamicHair)const;
};
}
