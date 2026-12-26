#include <SKSE/SKSE.h>  // CommonLib must precede the Windows/D3D headers.
#include <ImGuiVRHelperClientSDK.h>
#include <wrl/client.h>
#undef small // Windows RPC macro conflicts with MenuPage::small
#include "vr_panel.hpp"
#include "options_ui.hpp"

namespace kr::vr {
namespace {
namespace api = ImGuiVRHelperPluginAPI;
using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
bool dismiss();

struct Panel {
    api::Client client;
    Sections draw{};
    Log log{};
    MenuPage ui{};
    ImGuiContext* context{};
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> immediate;
    Clock::time_point previous{};
    bool shown=false, reported=false, failed=false;

    bool initialize(ID3D11Device* next){
        if(context && device.Get()==next)return true;
        if(context){
            ImGui::SetCurrentContext(context);
            ImGui_ImplDX11_Shutdown();
            ImGui::DestroyContext(context);
        }
        device=next;
        device->GetImmediateContext(immediate.ReleaseAndGetAddressOf());
        context=ImGui::CreateContext();
        ImGui::SetCurrentContext(context);
        auto& io=ImGui::GetIO();
        io.IniFilename=nullptr;
        io.LogFilename=nullptr;
        io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
        if(!ImGui_ImplDX11_Init(device.Get(),immediate.Get())){
            ImGui::DestroyContext(context);
            context=nullptr;
            return false;
        }
        ui.print=ImGui::TextUnformatted;
        ui.dummy=[](MenuPage::Size s){ImGui::Dummy({s.x,s.y});};
        ui.itemOrigin=[](MenuPage::Size* s){auto pos=ImGui::GetItemRectMin();*s={pos.x,pos.y};};
        ui.drawList=[]()->void*{return ImGui::GetWindowDrawList();};
        ui.circle=[](void* list,MenuPage::Size point,float r,unsigned color,int n,float line){
            static_cast<ImDrawList*>(list)->AddCircle({point.x,point.y},r,color,n,line);
        };
        ui.radio=ImGui::RadioButton;
        ui.slider=ImGui::SliderInt;
        ui.beginTable=[](const char* id,int n,int flags,MenuPage::Size size,float inner){
            return ImGui::BeginTable(id,n,flags,{size.x,size.y},inner);
        };
        ui.nextColumn=ImGui::TableNextColumn;
        ui.endTable=ImGui::EndTable;
        ui.width=ImGui::SetNextItemWidth;
        ui.small=ImGui::SmallButton;
        ui.clipboard=ImGui::SetClipboardText;
        ui.inputText=[](const char* label,char* text,size_t size,int flags,void*,void*){
            return ImGui::InputText(label,text,size,flags);
        };
        ui.openPopup=ImGui::OpenPopup;
        ui.beginModal=ImGui::BeginPopupModal;
        ui.endPopup=ImGui::EndPopup;
        ui.closePopup=ImGui::CloseCurrentPopup;
        ui.check=ImGui::Checkbox;
        ui.combo=ImGui::Combo;
        ui.decimal=ImGui::SliderFloat;
        ui.sameLine=ImGui::SameLine;
        ui.closeMenu=dismiss;
        return true;
    }

    void controls(){
        constexpr const char* labels[]={"Physics","Presets","Motion","Safeguards","Rig options","Native 3BA"};
        auto size=ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos({0,0});
        ImGui::SetNextWindowSize(size);
        if(ImGui::Begin("Kinetic Rig",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove)){
            ImGui::TextUnformatted("Kinetic Rig  0.9.14");
            if(ImGui::BeginTabBar("Sections")){
                for(size_t i=0;i<draw.size();++i){
                    if(!draw[i]||!ImGui::BeginTabItem(labels[i]))continue;
                    if(ImGui::BeginChild(labels[i],{0,0},ImGuiChildFlags_None,ImGuiWindowFlags_AlwaysVerticalScrollbar)){
                        ImGui::PushTextWrapPos(0);
                        draw[i](ui);
                        ImGui::PopTextWrapPos();
                    }
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
    }

    void frame(){
        // Only draw while selected, plus one clear on focus loss.
        if(!client.HasFocus()&&!shown)return;
        api::PanelHandle target{};
        if(!client.Helper()->GetPanel(client.Id(),&target)||!target.rtv||!target.width||!target.height)return;
        api::ScopedImGuiContext restore;
        ComPtr<ID3D11Device> next;
        target.rtv->GetDevice(next.GetAddressOf());
        if(!next||!initialize(next.Get())){
            if(!failed)log("VR panel DX11 initialization failed. Use SKSE Menu Framework / Kinetic Rig.");
            failed=true;
            return;
        }
        ImGui::SetCurrentContext(context);
        auto now=Clock::now();
        ImGui::GetIO().DeltaTime=std::clamp(std::chrono::duration<float>(now-previous).count(),0.001f,0.1f);
        previous=now;
        auto& style=ImGui::GetStyle();
        float scale=std::clamp(std::min(target.width/820.f,target.height/540.f),0.8f,4.f);
        style.FontSizeBase=18*scale;
        style.FramePadding={6*scale,5*scale};
        style.ItemSpacing={8*scale,7*scale};
        style.ScrollbarSize=20*scale;
        style.WindowPadding={14*scale,12*scale};
        client.RenderMenu(immediate.Get(),shown,[this]{controls();});
        if(shown&&!reported){
            reported=true;
            log(std::format("ImGui VR Helper drew Kinetic Rig panel ({} x {}).",target.width,target.height));
        }
    }
};
// SKSE plugins and their registered callbacks stay loaded for the process lifetime.
Panel& panel(){static auto p=new Panel;return *p;}
bool dismiss(){
    panel().client.ReleaseFocus();
    return true;
}
void __stdcall event(int type){
    constexpr int afterRender=4;  // SKSE Menu Framework Event::kAfterRender
    if(type==afterRender)panel().frame();
}
}
bool connect(Subscribe subscribe,Sections sections,Log log){
    if(!subscribe)return false;
    auto& p=panel();
    if(p.client.IsConnected())return true;
    p.draw=sections;
    p.log=log;
    if(!p.client.Connect("Kinetic Rig","0.9.14",api::kClientFlag_RendersOnFocus|api::kClientFlag_OwnCursor))return false;
    if(subscribe(event)<=0){
        p.client.Disconnect();
        return false;
    }
    log("ImGui VR Helper registered Kinetic Rig for Quick Select.");
    return true;
}
}
