// Exercise the same routing implementation as the DLL with a deterministic
// VM boundary. No live Skyrim objects or game files are needed.
#include "smp_controls.hpp"
namespace testRouting {
using Id=uint32_t;
using Text=std::string;
using Clock=std::chrono::steady_clock;
const fs::path plugins="Data/SKSE/Plugins";
inline void log(const std::string&){}
struct Actor {
    bool Get3D(bool){return true;}
    bool IsChild(){return false;}
};
namespace RE {
template<class T>using BSTSmartPointer=std::shared_ptr<T>;
struct TESForm {
    template<class T>static T* LookupByID(Id id){static T a;return id==20?&a:nullptr;}
};
namespace BSScript {
struct Object {};
struct Variable {bool value;bool IsBool()const{return true;}bool GetBool()const{return value;}};
struct IStackCallbackFunctor {
    virtual ~IStackCallbackFunctor()=default;
    virtual void SetObject(const BSTSmartPointer<Object>&)=0;
    virtual void operator()(Variable)=0;
};
}
struct Args {Text from,to;};
inline Args MakeFunctionArguments(Actor*,Text from,Text to,bool persistent,bool reset){
    check(!persistent&&!reset,"nonpersistent XML swap");return {from,to};
}
}
namespace scenes {
struct VM {
    std::shared_ptr<RE::BSScript::IStackCallbackFunctor> reply;
    RE::Args args;
    bool DispatchStaticCall(std::string script,std::string fn,RE::Args a,decltype(reply) cb){
        check(script=="DynamicHDT"&&fn=="SwapPhysicsFile","FSMP function");
        args=a;reply=cb;return true;
    }
};
inline VM machine;
inline VM* vm=&machine;
}
#include "../src/smp_runtime.inc"
void verify(){
    using namespace std::chrono_literals;
    MenuPage page{};
    page.print=[](const char*,const char*){};
    page.small=[](const char*){return false;};
    static int offered;
    page.combo=[](const char* title,int*,const char* const* values,int n,int){
        if(std::string_view(title)=="Region engine"){
            offered=0;
            for(int j=0;j<n;++j)if(std::string_view(values[j])=="FSMP")++offered;
        }
        return false;
    };
    RegionEditor editor;editor.open=true;editor.edit.driver=2;
    PresetPicker picker;
    offered=-1;editor.draw(page,picker,{});
    check(offered==0&&editor.edit.driver==0,"FSMP is hidden on a fresh profile");
    RegionalFSMP filter{true};
    editor.draw(page,picker,filter);check(offered==1,"FSMP appears on opt-in");
    filter.regions[editor.edit.zone]=false;
    editor.draw(page,picker,filter);check(offered==0,"per-region exclusion hides FSMP");
    Installation scratch;
    struct Restore { fs::path path=fs::current_path(); ~Restore(){fs::current_path(path);} } close;
    fs::current_path(scratch.root);
    auto root=plugins/"KineticRig"/"SMP";
    fs::create_directories(root);fs::create_directories("Data/Scripts");
    std::ofstream("Data/Scripts/DynamicHDT.pex")<<"fixture";
    std::ofstream(root/"Test.krmap")<<"Player\nSKSE\\Plugins\\Base.xml\n";
    std::string xml=R"(<system><bone-default><mass>1</mass></bone-default>
        <bone name="NPC L Breast"/><bone name="NPC L Butt"/></system>)";
    std::ofstream(root/"Test.xml")<<xml;
    std::ofstream(plugins/"Base.xml")<<xml;
    SmpRuntime smp;
    auto resolve=[](const FormToken&){return ResolvedForm{};};
    Clock::time_point now{};
    RegionalFSMP allow{true};
    smp.reload(resolve,true,{});smp.update(now+=1s);
    check(!smp.busy(20)&&!scenes::vm->reply&&smp.saved.empty()&&smp.desired.empty(),"no automatic swap when disabled");
    smp.reload(resolve,true,allow);
    const SmpMaps::Key key={20,"skse\\plugins\\base.xml"};
    auto send=[&]{
        smp.update(now+=1s);
        check(smp.flights.contains(key)&&smp.busy(20),"swap in flight");
    };
    auto confirm=[&](bool ok){
        (*scenes::vm->reply)({ok});smp.update(now+=1s);
    };
    send();confirm(true);
    check(smp.owns(20,"npc l breast")&&!smp.owns(21,"npc l breast"),"mapped actor only");
    Drivers modes{};modes[0]=Driver::kinetic;
    smp.policy(20,modes,now);send();
    check(smp.owns(20,"npc l breast"),"preserve previous owner until acknowledgement");
    confirm(false);
    check(smp.owns(20,"npc l breast"),"rejected transfer stays with SMP");
    smp.queue(20,now,false);send();smp.update(now+=9s);
    check(!smp.busy(20)&&smp.owns(20,"npc l breast"),"timeout preserves the previous dynamic bones");
    smp.queue(20,now,false);send();confirm(true);
    check(!smp.owns(20,"npc l breast")&&smp.owns(20,"npc l butt"),"independent KR and SMP regions");
    smp.policy(20,{},now);send();confirm(true);
    check(smp.owns(20,"npc l breast"),"scene exit restores mapped owner");
    LabControls::Request req{key};req.options[1].freeze=true;
    smp.apply(req);send();confirm(true);
    check(!smp.owns(20,"npc l butt"),"preview freeze");
    req.revert=true;req.options={};
    smp.apply(req);send();confirm(true);
    check(smp.owns(20,"npc l butt"),"revert preview");
    auto selective=allow;selective.regions[0]=false;
    smp.reload(resolve,true,selective);send();confirm(true);
    check(!smp.owns(20,"npc l breast")&&smp.owns(20,"npc l butt"),"regional exclusion freezes only excluded mapped bones");
    smp.reload(resolve,true,{});send();
    check(scenes::vm->args.to=="SKSE\\Plugins\\Base.xml"&&smp.owns(20,"npc l breast"),"switch off restores original and protects ownership");
    confirm(true);
    check(!smp.busy(20)&&smp.current.empty()&&smp.owns(20,"npc l breast"),"original external driver still protected");
    bool refused=false;
    try{smp.apply(req);}catch(const std::runtime_error&){refused=true;}
    check(refused&&!smp.busy(20),"disabled editor cannot enqueue a swap");
    selective.regions.fill(false);smp.reload(resolve,true,selective);
    check(!smp.busy(20)&&smp.desired.empty(),"no selected regions disables swaps");
    smp.reload(resolve,true,allow);send();
    smp.reload(resolve,true,{});confirm(true);
    check(smp.flights.contains(key)&&scenes::vm->args.to=="SKSE\\Plugins\\Base.xml","disable during active swap rolls back on acknowledgement");
    confirm(true);
    smp.reload(resolve,true,allow);send();confirm(true);
    fs::rename(root/"Test.krmap",root/"Disabled.txt");
    smp.reload(resolve,true,allow);send();
    check(scenes::vm->args.to=="SKSE\\Plugins\\Base.xml","exact rollback path");
    confirm(true);check(smp.current.empty(),"removed map no longer tracked");
    smp.reset();scenes::vm->reply.reset();
    puts("PASS optional FSMP menu, exclusions, in-flight rollback, rejected swap, mixed ownership, scene restoration and live preview");
}
}
