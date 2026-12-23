#define ENABLE_COMMONLIBSSE_TESTING
#include "SKSE/Impl/PCH.h"
#include "REL/Module.h"

extern "C" __declspec(dllexport) bool SetTestRuntime(){
    return REL::Module::mock({1,6,1170,0});
}

// Resolve the CommonLib log path locally so a test can never truncate a player's log.
namespace SKSE::log {
std::optional<std::filesystem::path> log_directory(){
    return std::filesystem::current_path()/L"logs";
}
}
