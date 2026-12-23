#pragma once
#include "policy.hpp"
#include <Windows.h>
#include <Psapi.h>
#include <fstream>

namespace kr {
// Read only. Never load a third-party DLL, call its entry point, or hold its module open.
struct SbpMonitor {
    std::filesystem::path logPath,dllPath;
    FILETIME start{};
    uint64_t cursor=0,baseline=0;
    std::string priorTail;
    FILETIME written{};
    SbpEvidence evidence;
    std::string partial;
    std::wstring generation;
    explicit SbpMonitor(std::filesystem::path log,std::filesystem::path dll):
        logPath(std::move(log)),dllPath(std::move(dll)){
        FILETIME exit,kernel,user;
        if(!GetProcessTimes(GetCurrentProcess(),&start,&exit,&kernel,&user))start={~0u,~0u};
        WIN32_FILE_ATTRIBUTE_DATA file{};
        if(GetFileAttributesExW(logPath.c_str(),GetFileExInfoStandard,&file)&&
           CompareFileTime(&file.ftLastWriteTime,&start)<0){
            baseline=(uint64_t(file.nFileSizeHigh)<<32)|file.nFileSizeLow;
            // Distinguish an appended old log from a truncated file that grew past the old end.
            priorTail.resize(size_t(std::min<uint64_t>(256,baseline)));
            std::ifstream old(logPath,std::ios::binary);
            if(!old.seekg(baseline-priorTail.size()).read(priorTail.data(),priorTail.size()))priorTail.clear();
        }
    }
    static std::wstring loaded(){
        if(GetModuleHandleW(L"softbody.dll"))return L"softbody.dll";
        // Skyrim Runtime Extender loads a numbered shadow copy, e.g. .loaded/softbody.1.dll.
        HMODULE mods[2048];DWORD bytes=0;
        HANDLE self=GetCurrentProcess();
        if(!EnumProcessModules(self,mods,sizeof(mods),&bytes))return {};
        for(size_t i=0;i<std::min(size_t(bytes)/sizeof(HMODULE),std::size(mods));++i){
            wchar_t name[MAX_PATH]{};
            auto len=GetModuleBaseNameW(self,mods[i],name,MAX_PATH);
            if(len<=13||len>=MAX_PATH||_wcsnicmp(name,L"softbody.",9)||_wcsicmp(name+len-4,L".dll"))continue;
            if(std::wstring_view(name+9,len-13).find_first_not_of(L"0123456789")==std::wstring_view::npos)return name;
        }
        return {};
    }
    SbpStatus scan(bool installed,std::wstring module,bool renderer){
        if(module!=generation){
            if(!generation.empty()){baseline=cursor;evidence={};partial.clear();priorTail.clear();}
            generation=std::move(module);
        }
        if(generation.empty())return installed?SbpStatus::installed:SbpStatus::missing;
        if(!renderer){
            evidence={};partial.clear();
            return SbpStatus::rendererMissing;
        }
        WIN32_FILE_ATTRIBUTE_DATA file{};
        if(!GetFileAttributesExW(logPath.c_str(),GetFileExInfoStandard,&file)||
           CompareFileTime(&file.ftLastWriteTime,&start)<0)return SbpStatus::unreadable;
        uint64_t size=(uint64_t(file.nFileSizeHigh)<<32)|file.nFileSizeLow;
        if(!priorTail.empty()){
            std::string tail(priorTail.size(),0);
            std::ifstream stream(logPath,std::ios::binary);
            if(size>=baseline){
                if(!stream.seekg(baseline-tail.size()).read(tail.data(),tail.size()))return SbpStatus::unreadable;
                if(tail!=priorTail)baseline=0;
            }
            priorTail.clear();
        }
        if(size<cursor||size<baseline||(size==cursor&&CompareFileTime(&file.ftLastWriteTime,&written)!=0)){
            cursor=baseline=0;partial.clear();evidence={};
        }
        cursor=std::max(cursor,baseline);
        written=file.ftLastWriteTime;
        if(size>cursor){
            std::ifstream stream(logPath,std::ios::binary);
            if(!stream.seekg(cursor))return SbpStatus::unreadable;
            std::string block(size_t(std::min<uint64_t>(size-cursor,262144)),0);
            if(!stream.read(block.data(),block.size()))return SbpStatus::unreadable;
            cursor+=block.size();
            for(char c:block){
                if(c=='\n'){evidence.line(partial);partial.clear();}
                else if(partial.size()<4096)partial.push_back(c);
            }
            if(size>cursor)return SbpStatus::waiting;
        }
        return evidence.status;
    }
    SbpStatus poll(){
        std::error_code ec;
        bool installed=std::filesystem::is_regular_file(dllPath,ec);
        auto cs=GetModuleHandleW(L"CommunityShaders.dll");
        bool renderer=cs&&GetProcAddress(cs,"CS_GetVertexDeformationAPI");
        std::wstring module;
        if(!generation.empty()&&GetModuleHandleW(generation.c_str()))module=generation;
        else if(installed||!generation.empty())module=loaded();
        return scan(installed,std::move(module),renderer);
    }
};
}
