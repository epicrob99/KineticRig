#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace kr {
struct MenuPage;
namespace vr {
using Draw = void (*)(MenuPage&);
using Sections = std::array<Draw,6>;
using Subscribe = std::int64_t (*)(void (__stdcall *)(int));
using Log = void (*)(std::string);
// Called at SKSE startup milestones. Only the framework's render thread touches ImGui.
bool connect(Subscribe subscribe, Sections sections, Log log);
}
}
