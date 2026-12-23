#pragma once
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>

namespace kr {
inline std::filesystem::path userIni(const std::filesystem::path& plugins){
    return plugins/"KineticRig"/"User.ini";
}
// Publish only after successful SKSE registration. Loading is read-only.
bool migrateSettings(const std::filesystem::path& plugins);
// UI callbacks only copy the latest value. The existing timer submits a
// batch after a quiet interval, without holding the simulation's mutex.
class PendingSettings {
    using Batch=std::map<std::pair<std::wstring,std::wstring>,std::wstring>;
    Batch pending;
    std::mutex edits,worker;
    std::atomic_int64_t deadline{0};
    std::atomic_bool writing{false};
public:
    std::atomic_bool failed{false};
    static int64_t now(){
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    void queue(const wchar_t* section,const wchar_t* key,const wchar_t* value,int64_t time=now()){
        std::lock_guard lock(edits);
        pending[{section,key}]=value;
        deadline=time+300;
    }
    bool busy()const{return deadline.load()!=0||writing.load();}
    template<class Writer>
    void flush(Writer write,bool force=false,int64_t time=now()){
        auto due=[&]{auto d=deadline.load();return d&&time>=d;};
        if(!force&&!due())return;
        std::unique_lock serial(worker,std::defer_lock);
        if(force)serial.lock();
        else if(!serial.try_lock())return;
        Batch batch;
        {
            std::lock_guard lock(edits);
            if(pending.empty()||(!force&&!due()))return;
            writing=true;
            batch.swap(pending);
            deadline=0;
        }
        std::erase_if(batch,[&](const auto& item){
            return write(item.first.first.c_str(),item.first.second.c_str(),item.second.c_str());
        });
        failed=!batch.empty();
        if(!batch.empty()){
            std::lock_guard lock(edits);
            pending.merge(batch); // a newer value queued during I/O wins
            if(!deadline)deadline=time+5000;
        }
        writing=false;
    }
};
}
