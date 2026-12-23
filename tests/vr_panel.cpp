// Drive the real client SDK over a simulated helper and a software D3D11 panel.
#include <SKSE/SKSE.h>
#include <ImGuiVRHelperAPI.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <d3d11.h>
#include <wrl/client.h>
#undef small
#include "live_files.hpp"
#include "vr_panel.hpp"
using Microsoft::WRL::ComPtr;

static void require(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
namespace ImGuiVRHelperPluginAPI {
struct Fake final:IImGuiVRHelperInterface001{
    PanelHandle target{};
    OnFrameFn receive{};
    void* data{};
    int registrations=0;
    float x=0,y=0;
    uint32_t GetBuildNumber()override{return 1;}
    uint32_t RegisterClient(const char* name,const char* version,OnFrameFn fn,void* user,uint32_t flags)override{
        require(std::string(name)=="Kinetic Rig"&&std::string(version)=="0.9.13","unexpected identity");
        require(flags&kClientFlag_RendersOnFocus,"Quick Select disabled");
        ++registrations;receive=fn;data=user;return 42;
    }
    void UnregisterClient(uint32_t)override{receive=nullptr;}
    bool GetPanel(uint32_t id,PanelHandle* out)override{*out=target;return id==42&&target.rtv;}
    bool GetPointer(uint32_t,float* u,float* v,uint32_t*)override{*u=x;*v=y;return true;}
    ComboId RegisterCombo(uint32_t,const InputCombo*,size_t,float,const char*,ComboRebindFn,void*)override{return 0;}
    bool ComboFired(ComboId)override{return false;}
    void StartComboRecording(uint32_t,const char*,ComboRecordedFn,void*,float)override{}
    void CancelComboRecording(uint32_t)override{}
    bool IsOverlayVisible()override{return true;}
    void RequestFocus(uint32_t)override{throw std::runtime_error("stole focus");}
    int releases=0;
    void ReleaseFocus(uint32_t)override{++releases;}
    void TriggerHaptic(uint32_t,uint32_t,uint32_t,float,float)override{}
    bool ImportLegacySettings(const char*)override{return false;}
    void FeedVREvent(uint32_t,uint32_t,bool,float,float)override{}
    bool IsDashboardVisible()override{return false;}
    void RebindCombo(ComboId,const InputCombo*,size_t)override{}
} fake;
bool ready=false;
IImGuiVRHelperInterface001* GetImGuiVRHelperInterface001(){return ready?&fake:nullptr;}
IImGuiVRHelperInterface002* GetImGuiVRHelperInterface002(){return nullptr;}
IImGuiVRHelperInterface003* GetImGuiVRHelperInterface003(){return nullptr;}
IImGuiVRHelperInterface004* GetImGuiVRHelperInterface004(){return nullptr;}
IImGuiVRHelperInterface005* GetImGuiVRHelperInterface005(){return nullptr;}
IImGuiVRHelperInterface006* GetImGuiVRHelperInterface006(){return nullptr;}
}
using namespace ImGuiVRHelperPluginAPI;
static void (__stdcall *callback)(int);
static int draws=0;
static bool dismissPanel=false;
static int selected=-1;
static std::vector<ImVec2> tabs;
static bool setting=false;
static kr::RegionalDefaults regions;
static int visibleSliders=0;
static kr::FileBrowser browser;
static void controls(kr::MenuPage& ui){
    require(ui.advanced()&&ui.radio&&ui.small&&ui.print,"incomplete widgets");
    auto bar=ImGui::GetCurrentTabBar();
    tabs.clear();
    for(const auto& tab:bar->Tabs){
        if(tab.ID==bar->SelectedTabId)selected=int(tabs.size());
        tabs.push_back({(bar->BarRect.Min.x+tab.Offset+tab.Width/2)/fake.target.width,
                        bar->BarRect.GetCenter().y/fake.target.height});
    }
    ++draws;
    if(selected==1&&!browser.error.empty()){
        require(ui.openPopup&&ui.beginModal&&ui.endPopup&&ui.closePopup,"VR modal API");
        browser.draw(ui,{});
        if(auto* popup=ImGui::FindWindowByName("Kinetic Rig - file error")){
            auto point=popup->DC.CursorPosPrevLine;
            fake.x=(point.x-8)/fake.target.width;
            fake.y=(point.y+6)/fake.target.height;
        }
        return;
    }
    if(selected==2){
        auto copy=ui;
        visibleSliders=0;
        copy.slider=[](const char* id,int* v,int lo,int hi,const char* fmt,int flags){
            bool changed=ImGui::SliderInt(id,v,lo,hi,fmt,flags);
            if(ImGui::IsItemVisible())++visibleSliders;
            auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
            fake.x=(a.x+b.x)*.5f/fake.target.width;
            fake.y=(a.y+b.y)*.5f/fake.target.height;
            return changed;
        };
        kr::drawRegions(copy,regions,[](auto,int){});
        return;
    }
    ui.check("Dynamic budget",&setting);
    if(dismissPanel)require(ui.closeMenu&&ui.closeMenu(),"return to gameplay");
    auto at=ImGui::GetItemRectMin();
    fake.x=(at.x+6)/fake.target.width;
    fake.y=(at.y+6)/fake.target.height;
}
int main(int argc,char**)try{
    bool native=argc>1;
    kr::vr::Sections pages{controls,controls,controls,controls,controls,native?controls:nullptr};
    auto log=[](std::string s){puts(s.c_str());};
    auto subscribe=[](void(__stdcall *fn)(int))->int64_t{require(!callback,"duplicate subscription");callback=fn;return 1;};
    require(!kr::vr::connect(nullptr,pages,log),"missing framework");
    require(!kr::vr::connect(subscribe,pages,log),"missing helper");
    ready=true;
    require(kr::vr::connect(subscribe,pages,log)&&kr::vr::connect(subscribe,pages,log),"late registration");
    require(callback&&fake.receive&&fake.registrations==1,"registration count");
    auto tick=[](bool focus,bool held=false){
        Frame f{};f.struct_size=sizeof(f);f.flags=focus?kFrameFlag_HasFocus:0;
        if(held)f.right.buttons_held=1u<<static_cast<unsigned>(Button::TriggerClick);
        fake.receive(&f,fake.data);callback(4);
        require(!ImGui::GetCurrentContext(),"context leaked");
    };
    tick(true);require(draws==0,"rendered without panel");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    require(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,
        device.GetAddressOf(),nullptr,ctx.GetAddressOf())),"WARP unavailable");
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=1024;desc.Height=768;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> tex,readback;
    ComPtr<ID3D11RenderTargetView> view;
    require(SUCCEEDED(device->CreateTexture2D(&desc,nullptr,tex.GetAddressOf())),"texture");
    require(SUCCEEDED(device->CreateRenderTargetView(tex.Get(),nullptr,view.GetAddressOf())),"view");
    fake.target={desc.Width,desc.Height,view.Get()};
    desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    require(SUCCEEDED(device->CreateTexture2D(&desc,nullptr,readback.GetAddressOf())),"staging");
    auto visible=[&](){
        ctx->CopyResource(readback.Get(),tex.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        require(SUCCEEDED(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&m)),"readback");
        bool opaque=static_cast<unsigned char*>(m.pData)[384*m.RowPitch+512*4+3]!=0;
        ctx->Unmap(readback.Get(),0);
        return opaque;
    };
    callback(3);tick(false);require(!draws,"background render");
    tick(true);tick(true);tick(true);
    require(draws==3&&visible(),"empty VR panel");
    tick(true,true);tick(true);tick(true);
    require(setting,"trigger click did not update control");
    require(tabs.size()==(native?6:5),"optional 3BA tab");
    for(int i=1;i<(native?6:5);++i){
        auto at=tabs.at(i);
        for(bool held:{false,true,false,false}){
            fake.x=at.x;fake.y=at.y;
            tick(true,held);
        }
        require(selected==i,"wand tab switch");
        if(i==2){
            require(visibleSliders==12,"VR regional sliders clipped");
            tick(true);tick(true,true);tick(true);
            require(regions.gravity[5]>80&&regions.gravity[5]<120,"VR last gravity slider");
        }
        if(i==1){
            browser.error="Malformed.ini line 5 invalid value for motion";
            tick(true);tick(true);tick(true);
            tick(true,true);tick(true);tick(true);
            require(browser.error.empty(),"VR file error dialog trigger");
        }
    }
    require(!fake.releases,"unexpected focus release");
    dismissPanel=true;tick(true);dismissPanel=false;
    require(fake.releases==1,"explicit preview close");
    int last=draws;
    tick(false);tick(false);
    require(draws==last&&!visible(),"stale VR overlay");
    tick(true);require(draws==last+1&&visible(),"focus recovery");
    puts("PASS VR registration, DX11 panel, file error dialog, wand trigger, focus release and reopen");
    return 0;
}catch(const std::exception& e){puts(e.what());return 1;}
