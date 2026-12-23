#pragma once
#include <filesystem>
#include <fstream>
#include <optional>
#include <string_view>
#include <Windows.h>

namespace kr {
// Open and close each record. A later process exit must not lose the last stage.
class StartupLog {
    std::filesystem::path trace, normal;

    static bool write(const std::filesystem::path& path,std::string_view text,
                      std::ios::openmode mode=std::ios::app) noexcept {
        if(path.empty())return false;
        try{
            std::ofstream out(path,mode);
            out<<text<<'\n';
            out.close();
            return bool(out);
        }catch(...){return false;}
    }
public:
    void begin() noexcept {
        try{
            std::error_code ec;
            auto dir=std::filesystem::temp_directory_path(ec);
            if(ec)return;
            auto file=dir/L"KineticRig-startup.log";
            if(write(file,"Kinetic Rig 0.9.13 | SKSEPlugin_Load entered",std::ios::trunc))
                trace=std::move(file);
        }catch(...){}
    }
    void open(const std::optional<std::filesystem::path>& dir) noexcept {
        try{
            if(dir){
                auto file=*dir/L"KineticRig.log";
                if(write(file,"Kinetic Rig 0.9.13",std::ios::trunc)){
                    normal=std::move(file);
                    return;
                }
            }
        }catch(...){}
        stage("KineticRig.log unavailable. Continuing with the temporary log.");
    }
    void stage(std::string_view line) const noexcept {
        write(trace,line);
        write(normal,line);
    }
    void record(std::string_view line) const noexcept {
        if(!write(normal,line))write(trace,line);
    }
};
}
