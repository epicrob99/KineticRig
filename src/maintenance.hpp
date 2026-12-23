#pragma once
#include <array>
#include <charconv>
#include <cstdint>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <type_traits>
#include <set>

namespace kr::maintenance {
using namespace std::chrono_literals;
using Time=std::chrono::steady_clock::time_point;
// Direct cell starts can reach gameplay without a NewGame or PostLoadGame
// message. Only consider the initial boot, never a load already in progress.
struct DirectStart {
    bool candidate=false;
    bool ready(bool hud,bool paused,bool loading,bool world){
        bool valid=hud&&!paused&&!loading&&world;
        bool start=candidate&&valid;
        candidate=valid;
        return start;
    }
};
enum Action {player,target,followers,nearby,reload,inspect,diagnose,backup,actionCount};
inline constexpr std::array<std::string_view,actionCount> names={
    "resetplayer","resettarget","resetfollowers","resetnearby","reload","inspecttarget","selftest","backup"};
inline int integer(std::string_view s,int fallback=-1){
    int n=0,base=10;
    if(s.starts_with("0x")){s.remove_prefix(2);base=16;}
    auto [last,ec]=std::from_chars(s.data(),s.data()+s.size(),n,base);
    return ec==std::errc{}&&last==s.data()+s.size()?n:fallback;
}
struct Chord {
    int mods=0,key=0;
    bool operator==(const Chord&)const=default;
    static int primary(std::string_view s){
        if(s.size()==1&&s[0]>='a'&&s[0]<='z')return s[0]-32;
        if(s.size()==1&&s[0]>='0'&&s[0]<='9')return s[0];
        if(s.starts_with("f")){
            int n=integer(s.substr(1));
            return n>0&&n<=24?111+n:0;
        }
        if(s.size()==4&&s.starts_with("num")){
            auto i=std::string_view("0123456789*+ -./").find(s.back());
            return i==s.npos?0:96+int(i);
        }
        int k=integer(s);
        if(k<8||k>254||k==32||(k>=16&&k<=18)||(k>=160&&k<=165)||k==91||k==92)return 0;
        return k;
    }
    static Chord parse(std::string text){
        for(auto& c:text)if(c>='A'&&c<='Z')c+=32;
        std::istringstream in(text);Chord chord;
        for(std::string word;in>>word;){
            int bit=word=="ctrl"||word=="control"?1:word=="shift"?2:word=="alt"?4:0;
            if(bit){
                if(chord.mods&bit)return {};
                chord.mods|=bit;
            }else if(chord.key||!(chord.key=primary(word)))return {};
        }
        return (chord.mods&(chord.mods-1))&&chord.key?chord:Chord{};
    }
};
struct Keys {
    bool enabled=true,notify=true;
    std::array<std::string,actionCount> bindings{};
    std::array<Chord,actionCount> keys{};
    void compile(std::vector<std::string>& warnings){
        for(size_t i=0;i<keys.size();++i)keys[i]=Chord::parse(bindings[i]);
        auto raw=keys;
        for(size_t i=0;i<keys.size();++i){
            if(bindings[i].empty()||bindings[i]=="0"||bindings[i]=="off")continue;
            if(!keys[i].key||std::count(raw.begin(),raw.end(),keys[i])!=1){
                warnings.emplace_back("Invalid or duplicate shortcut disabled: "+std::string(names[i]));
                keys[i]={};
            }
        }
    }
};
struct Keyboard {
    std::array<bool,actionCount> held{};
    bool armed=false;
    template<class Down> std::optional<Action> poll(const Keys& keys,bool focus,Down down){
        if(!keys.enabled||!focus){armed=false;return {};}
        int mods=int(down(17))|int(down(16))*2|int(down(18))*4;
        if(down(91)||down(92))mods=0;
        std::optional<Action> result;
        for(int i=0;i<actionCount;++i){
            auto chord=keys.keys[i];
            bool pressed=chord.key&&down(chord.key);
            if(armed&&pressed&&!held[i]&&mods==chord.mods&&!result)result=Action(i);
            held[i]=pressed;
        }
        armed=true;return result;
    }
};
enum Trigger {load,cell,raceMenu,teleport,sceneStart,sceneChange,sceneEnd,outfit,inventory,furniture,follower,rest,guard,triggerCount};
inline constexpr std::array<std::string_view,triggerCount> events={
    "load","cell","racemenu","teleport","scenestart","scenechange","sceneend","outfit","inventory","furniture","follower","rest","guard"};
enum Engine {native=1,smp=2,both=3};
inline float decimal(std::string_view s,float lo,float hi){
    float n{};
    auto [last,ec]=std::from_chars(s.data(),s.data()+s.size(),n);
    return ec==std::errc{}&&last==s.data()+s.size()&&n>=lo&&n<=hi?n:-1;
}
inline auto duration(float n){return std::chrono::duration_cast<Time::duration>(std::chrono::duration<double>(n));}
struct Rule {
    float delay=-1;
    Action scope=player;
    unsigned engine=both;
    static Rule read(std::string s){
        std::replace(s.begin(),s.end(),',',' ');
        std::istringstream in(s);std::string wait,who,what,extra;
        if(!(in>>wait>>who>>what)||in>>extra)return {};
        Rule r;r.delay=decimal(wait,0,300);
        if(r.delay<0)return {};
        if(who=="followers")r.scope=followers;
        else if(who=="nearby")r.scope=nearby;
        else if(who=="involved")r.scope=target;
        else if(who!="player")return {};
        if(what=="kr")r.engine=native;
        else if(what=="smp")r.engine=smp;
        else if(what!="both")return {};
        return r;
    }
};
struct Limits {
    float gap=20,window=120,pause=10;
    int count=3;
};
struct Guard {
    float blowout=50,jitter=0,stuck=0,stuckTime=8;
    int reversals=8;
};
enum class Fault {none,invalid,blowout,jitter,stuck};
struct Monitor {
    using Vec=std::array<float,3>;
    Vec previous{},step{};
    std::deque<Time> turns;
    std::optional<Time> last,away;
    bool over=false,stationary=false;
    Fault sample(const Guard& cfg,Time now,Vec offset,bool still){
        if(last&&(now<*last||now-*last>1s))*this={};
        auto dot=[](Vec a,Vec b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        float r2=dot(offset,offset);
        if(!std::isfinite(r2)){*this={};return Fault::invalid;}
        bool high=cfg.blowout>0&&r2>cfg.blowout*cfg.blowout;
        if(high&&over){*this={};return Fault::blowout;}
        over=high;
        Vec delta{};
        if(still&&stationary&&last)for(size_t i=0;i<3;++i)delta[i]=offset[i]-previous[i];
        stationary=still;
        previous=offset;last=now;
        if(!still){turns.clear();step={};away.reset();return Fault::none;}
        if(cfg.jitter>0){
            while(!turns.empty()&&now-turns.front()>3s)turns.pop_front();
            if(dot(delta,delta)>=cfg.jitter*cfg.jitter){
                if(dot(step,delta)<0)turns.push_back(now);
                if(turns.size()>=size_t(cfg.reversals)){*this={};return Fault::jitter;}
                step=delta;
            }
        }
        if(cfg.stuck>0&&r2>cfg.stuck*cfg.stuck){
            if(!away)away=now;
            if(now-*away>=duration(cfg.stuckTime)){*this={};return Fault::stuck;}
        }else away.reset();
        return Fault::none;
    }
};
struct Config {
    Keys shortcuts;
    Guard monitor;
    Limits limits;
    std::string recoveryFile;
    std::vector<std::string> rejected;
    bool automatic=false;
    bool autoBackup=false;
    std::array<Rule,triggerCount> rules{};
    std::array<std::string,triggerCount> invalid{};
    void read(std::string_view section,std::string_view k,const std::string& v){
        if(section=="[backups]"){
            if(k=="automatic")autoBackup=v=="1"||v=="true";
        }
        if(section=="[hotkeys]"){
            if(k=="enabled")shortcuts.enabled=v=="1"||v=="true";
            if(k=="shownotifications")shortcuts.notify=v=="1"||v=="true";
            for(int i=0;i<actionCount;++i)if(k==names[i])shortcuts.bindings[i]=v;
        }
        if(section=="[autoreset]"){
            if(k=="enabled")automatic=v=="1"||v=="true";
            for(int i=0;i<triggerCount;++i)if(k==events[i]){
                rules[i]=Rule::read(v);
                if(rules[i].scope==target&&i!=sceneStart&&i!=sceneEnd&&i!=sceneChange&&i!=outfit&&i!=furniture&&i!=follower)rules[i]={};
                invalid[i]=rules[i].delay<0&&v!="off"&&v!="0"?"Invalid auto reset rule: "+std::string(k):"";
            }
        }
        if(section=="[resetguard]"||section=="[resetlimits]"){
            auto set=[&](auto& field,float lo,float hi,bool disable=false){
                auto n=disable&&(v=="off"||v=="0")?0:decimal(v,lo,hi);
                if(n<0||(std::is_integral_v<std::remove_reference_t<decltype(field)>>&&n!=std::trunc(n)))
                    rejected.push_back("Invalid recovery value: "+std::string(k));
                else field=static_cast<std::remove_reference_t<decltype(field)>>(n);
            };
            if(section=="[resetlimits]"){
                if(k=="minsecondspercharacter")set(limits.gap,5,600);
                else if(k=="maxrounds")set(limits.count,1,20);
                else if(k=="windowseconds")set(limits.window,10,1800);
                else if(k=="pauseminutes")set(limits.pause,1,120);
            }else if(k=="blowoutdistance")set(monitor.blowout,5,1000,true);
            else if(k=="jitteramount")set(monitor.jitter,.2f,50,true);
            else if(k=="jittercount")set(monitor.reversals,3,12);
            else if(k=="stuckdistance")set(monitor.stuck,1,200,true);
            else if(k=="stuckseconds")set(monitor.stuckTime,2,120);
        }
    }
    void compile(std::vector<std::string>& warnings){
        shortcuts.compile(warnings);
        warnings.insert(warnings.end(),rejected.begin(),rejected.end());
        for(auto& e:invalid)if(!e.empty())warnings.push_back(e);
    }
    bool readRecovery(const std::string& contents){
        if(contents.size()>16384||contents.contains('\0'))return false;
        std::istringstream input(contents);
        Config check;
        std::string section;
        std::set<std::string> seen;
        for(std::string line;std::getline(input,line);){
            if(line.ends_with('\r'))line.pop_back();
            if(line.empty())continue;
            for(auto& ch:line)if(ch>='A'&&ch<='Z')ch+=32;
            if(line=="[autoreset]"||line=="[resetguard]"||line=="[resetlimits]"){section=line;continue;}
            auto eq=line.find('=');
            if(eq==line.npos||section.empty())return false;
            auto k=line.substr(0,eq),v=line.substr(eq+1);
            if(!seen.insert(k).second)return false;
            if(section=="[autoreset]"){
                if(std::ranges::find(events,k)==events.end())return false;
            }else if(section=="[resetguard]"){
                if(k!="blowoutdistance"&&k!="jitteramount"&&k!="jittercount"&&k!="stuckdistance"&&k!="stuckseconds")return false;
            }else if(k!="minsecondspercharacter"&&k!="maxrounds"&&k!="windowseconds"&&k!="pauseminutes")return false;
            check.read(section,k,v);
        }
        for(int i=0;i<triggerCount;++i)if(!seen.contains(std::string(events[i]))||!check.invalid[i].empty())return false;
        if(!check.rejected.empty())return false;
        rules=check.rules;monitor=check.monitor;limits=check.limits;
        return true;
    }
};
struct Schedule {
    struct Job { Time due; unsigned engine; };
    struct Limit {std::vector<Time> times;Time resume{};};
    using Id=std::uint32_t;
    std::map<std::pair<Id,int>,Job> jobs;
    std::map<Id,Limit> limits;
    void queue(const Config& cfg,Trigger event,Id id,bool isPlayer,bool teammate,Time now){
        auto r=cfg.rules[event];
        if(!cfg.automatic||r.delay<0||!id)return;
        if(!isPlayer&&(r.scope==player||(!teammate&&r.scope==followers)))return;
        // Guard is sampled every quarter second. Repeated samples must not postpone a repair.
        if(event==guard&&jobs.contains({id,event}))return;
        jobs[{id,event}]={now+duration(r.delay),r.engine};
    }
    template<class Ready,class Apply,class Warn> void run(Time now,Ready ready,Apply apply,Warn warn,Limits settings={}){
        std::map<Id,unsigned> due;
        std::erase_if(jobs,[&](const auto& item){
            auto id=item.first.first;
            if(now<item.second.due)return false;
            if(!ready(id))return now>item.second.due+15s;
            due[id]|=item.second.engine;return true;
        });
        for(auto [id,engine]:due){
            auto& l=limits[id];
            if(now<l.resume)continue;
            std::erase_if(l.times,[&](Time t){return now-t>=duration(settings.window);});
            if(l.times.size()>=size_t(settings.count)){l.resume=now+duration(settings.pause*60);l.times.clear();warn(id);continue;}
            if(apply(id,engine)){l.resume=now+duration(settings.gap);l.times.push_back(now);}
        }
        std::erase_if(limits,[&](auto& v){return now>=v.second.resume&&(v.second.times.empty()||now-v.second.times.back()>=duration(settings.window));});
    }
};
// Track only confirmed OStim membership. A thread event alone never selects bystanders.
struct SceneReset {
    Trigger event;
    int thread;
    Time at;
    std::set<std::uint32_t> delivered;
    template<class Members> void collect(Schedule& schedule,const Config& cfg,const Members& members,Time now){
        if(!cfg.automatic||cfg.rules[event].scope!=target||cfg.rules[event].delay<0||thread<0)return;
        for(auto& [id,m]:members){
            if(m.thread!=thread||now-m.answered>4s||(event!=sceneEnd&&m.answered<at))continue;
            if(delivered.insert(id).second)schedule.queue(cfg,event,id,id==20,false,at);
        }
    }
};
}
