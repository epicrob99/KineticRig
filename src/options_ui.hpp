#pragma once
#include "engine.hpp"
#include <format>
namespace kr {
// SKSE Menu Framework exposes the C ImGui API. Keep the callbacks independent
// of SKSE types so host tests can drive the same controls and persistence.
struct MenuPage {
    void (*print)(const char*,const char*){};
    bool (*radio)(const char*,bool){};
    bool (*slider)(const char*,int*,int,int,const char*,int){};
    bool (*small)(const char*){};
    bool (*check)(const char*,bool*){};
    bool (*combo)(const char*,int*,const char* const*,int,int){};
    bool (*decimal)(const char*,float*,float,float,const char*,int){};
    void (*sameLine)(float,float){};
    bool (*closeMenu)(){};
    struct Size {float x,y;};
    void (*dummy)(Size){};
    void (*itemOrigin)(Size*){};
    void* (*drawList)(){};
    void (*circle)(void*,Size,float,unsigned,int,float){};
    bool (*beginTable)(const char*,int,int,Size,float){};
    bool (*nextColumn)(){};
    void (*endTable)(){};
    void (*width)(float){};
    void (*clipboard)(const char*){};
    bool (*inputText)(const char*,char*,size_t,int,void*,void*){};
    void (*openPopup)(const char*,int){};
    bool (*beginModal)(const char*,bool*,int){};
    void (*endPopup)(){};
    void (*closePopup)(){};
    template<class Lookup> bool connect(Lookup find){
        print=reinterpret_cast<decltype(print)>(find("igTextUnformatted"));
        radio=reinterpret_cast<decltype(radio)>(find("igRadioButton_Bool"));
        slider=reinterpret_cast<decltype(slider)>(find("igSliderInt"));
        small=reinterpret_cast<decltype(small)>(find("igSmallButton"));
        check=reinterpret_cast<decltype(check)>(find("igCheckbox"));
        combo=reinterpret_cast<decltype(combo)>(find("igCombo_Str_arr"));
        decimal=reinterpret_cast<decltype(decimal)>(find("igSliderFloat"));
        sameLine=reinterpret_cast<decltype(sameLine)>(find("igSameLine"));
        closeMenu=reinterpret_cast<decltype(closeMenu)>(find("CloseMainMenu"));
        clipboard=reinterpret_cast<decltype(clipboard)>(find("igSetClipboardText"));
        inputText=reinterpret_cast<decltype(inputText)>(find("igInputText"));
        openPopup=reinterpret_cast<decltype(openPopup)>(find("igOpenPopup_Str"));
        beginModal=reinterpret_cast<decltype(beginModal)>(find("igBeginPopupModal"));
        endPopup=reinterpret_cast<decltype(endPopup)>(find("igEndPopup"));
        closePopup=reinterpret_cast<decltype(closePopup)>(find("igCloseCurrentPopup"));
        beginTable=reinterpret_cast<decltype(beginTable)>(find("igBeginTable"));
        nextColumn=reinterpret_cast<decltype(nextColumn)>(find("igTableNextColumn"));
        endTable=reinterpret_cast<decltype(endTable)>(find("igEndTable"));
        width=reinterpret_cast<decltype(width)>(find("igSetNextItemWidth"));
        auto version=reinterpret_cast<const char*(*)()>(find("igGetVersion"));
        // cimgui 1.90 uses output parameters for ImVec2. Do not assume that ABI on other versions.
        if(version&&std::string_view(version()).starts_with("1.90.")){
            dummy=reinterpret_cast<decltype(dummy)>(find("igDummy"));
            itemOrigin=reinterpret_cast<decltype(itemOrigin)>(find("igGetItemRectMin"));
            drawList=reinterpret_cast<decltype(drawList)>(find("igGetWindowDrawList"));
            circle=reinterpret_cast<decltype(circle)>(find("ImDrawList_AddCircle"));
        }
        return print&&radio&&small;
    }
    bool advanced()const{return slider&&check&&combo&&decimal&&sameLine;}
    template<class Save> bool options(RigOptions& v,Save save)const{
        bool changed=false;
        auto write=[&](const wchar_t* key,std::wstring value,const wchar_t* section=L"Population"){
            changed=true;
            save(key,value.c_str(),section);
        };
        auto toggle=[&](const char* label,const wchar_t* key,bool& field,const wchar_t* section=L"Population"){
            if(check(label,&field))write(key,field?L"1":L"0",section);
        };
        auto integer=[&](const char* label,const wchar_t* key,int& field,int lo,int hi){
            if(slider(label,&field,lo,hi,"%d",0)){
                field=std::clamp(field,lo,hi);
                write(key,std::to_wstring(field));
            }
        };
        auto body=[&](const char* label,const wchar_t* key,std::string& value){
            const char* choices[]={"Auto","3BA","UBE","BHUNP","Generic","HIMBO",value.c_str()};
            int selection=0;
            while(selection<6&&lower(choices[selection])!=value)++selection;
            if(combo(label,&selection,choices,selection==6?7:6,-1)&&selection>=0&&selection<6){
                value=lower(choices[selection]);
                write(key,std::wstring(value.begin(),value.end()),L"Bodies");
            }
        };
        print("Changes apply when physics next updates.",nullptr);
        body("Player body",L"Player",v.playerBody);
        body("NPC body",L"NPC",v.defaultBody);
        toggle("Log profile details",L"LogProfiles",v.trace,L"Bodies");
        print("Simulation and visibility",nullptr);
        integer("Motion range",L"MotionRange",v.bounceDistance,0,8192);
        integer("Contact range",L"ContactRange",v.collisionDistance,0,8192);
        integer("Full detail range",L"FullRange",v.nearRange,0,8192);
        if(v.farRange<v.nearRange){
            v.farRange=v.nearRange;
            write(L"MediumRange",std::to_wstring(v.farRange));
        }
        integer("Medium detail range",L"MediumRange",v.farRange,v.nearRange,8192);
        integer("Field of view (degrees)",L"ViewDegrees",v.angle,0,360);
        toggle("Use camera direction",L"UseCamera",v.camera);
        toggle("Require line of sight",L"RequireVisibility",v.lineOfSight);
        integer("Updates to skip",L"SkipUpdates",v.skip,0,8);
        print("Crowd performance",nullptr);
        toggle("Batch changed skeleton branches",L"BatchBranches",v.performance.batch);
        toggle("Sleep settled distant bones",L"SleepIdle",v.performance.sleep);
        toggle("Allow far contacts inside contact range",L"FarContacts",v.performance.farContacts);
        integer("Medium body Hz (0 full)",L"MediumHz",v.performance.mediumHz,0,120);
        integer("Far body Hz (0 full)",L"FarHz",v.performance.farHz,0,120);
        integer("Far behind camera body Hz (0 full)",L"BehindHz",v.performance.behindHz,0,120);
        integer("Medium attachment Hz (0 full)",L"ClothMediumHz",v.performance.clothMediumHz,0,120);
        integer("Far attachment Hz (0 full)",L"ClothFarHz",v.performance.clothFarHz,0,120);
        integer("Far behind camera attachment Hz (0 full)",L"ClothBehindHz",v.performance.clothBehindHz,0,120);
        integer("Imported attachment bone limit",L"AttachmentBudget",v.performance.attachmentBudget,0,attachmentLimit);
        integer("Routine NPC inspection budget (us, 0 unlimited)",L"InspectionUs",v.performance.inspectionUs,0,10000);
        integer("NPC mesh fallback interval multiplier",L"MeshMultiplier",v.performance.meshMultiplier,1,10);
        print("Crowded areas / NPC body motion",nullptr);
        toggle("Pause clothed NPCs in crowds",L"CrowdClothes",v.clothes.enabled);
        integer("Nearby NPC threshold",L"CrowdNPCs",v.clothes.threshold,1,256);
        integer("Crowd radius (game units)",L"CrowdRange",v.clothes.radius,1,8192);
        print("Counts loaded living adult NPCs around you before the actor limit. Clothes only.",nullptr);
        toggle("Touching You interaction guard",L"InteractionGuard",v.interactionGuard);
        print("Contacts and mesh fitting",nullptr);
        integer("Contacts per bone",L"ContactsPerBone",v.contacts,1,4);
        if(decimal("Chain slack",&v.slack,0,4,"%.3f",0)){
            v.slack=std::clamp(v.slack,0.f,4.f);
            write(L"ChainSlack",std::format(L"{:.6f}",v.slack));
        }
        if(decimal("Chain compliance",&v.compliance,0,.1f,"%.6f",0)){
            v.compliance=std::clamp(v.compliance,0.f,.1f);
            write(L"ChainCompliance",std::format(L"{:.6f}",v.compliance));
        }
        toggle("Fit collision shapes to mesh",L"MeshFit",v.mesh);
        int percent=int(std::lround(v.fitStrength*100));
        integer("Mesh fit strength (%)",L"FitPercent",percent,0,100);
        v.fitStrength=percent*.01f;
        integer("Mesh refresh (ms)",L"MeshIntervalMs",v.meshInterval,300,10000);
        toggle("Measure region sizes for inspection",L"AlwaysMeasure",v.alwaysMeasure,L"Shape");
        static int zone=0;
        constexpr const char* regions[]={"Chest","Butt","Belly","Legs","Add-on"};
        combo("Calibrate region",&zone,regions,5,5);
        zone=std::clamp(zone,0,4);
        auto& c=v.calibration[zone];
        for(auto& e:ShapeScale::entries){
            auto lo=e.low,hi=e.high;
            if(e.field==&ShapeScale::small)hi=c.medium-1;
            if(e.field==&ShapeScale::medium){lo=c.small+1;hi=c.large-1;}
            if(e.field==&ShapeScale::large)lo=c.medium+1;
            auto& n=c.*e.field;
            if(slider(e.label,&n,lo,hi,"%d",0)){
                n=std::clamp(n,lo,hi);
                auto id=std::string(regionNames[zone])+e.key;
                write(std::wstring(id.begin(),id.end()).c_str(),std::to_wstring(n),L"Shape");
            }
        }
        print("Armor slots (32 is the torso). Keep at least one selected.",nullptr);
        for(int slot=30;slot<=61;++slot){
            if((slot-30)%8)sameLine(0,-1);
            auto it=std::lower_bound(v.slots.begin(),v.slots.end(),slot);
            bool on=it!=v.slots.end()&&*it==slot;
            if(!check(std::to_string(slot).c_str(),&on))continue;
            if(on)v.slots.insert(it,slot);
            else if(v.slots.size()>1)v.slots.erase(it);
            else continue;
            std::wstring slots;
            for(int id:v.slots){
                if(!slots.empty())slots+=L",";
                slots+=std::to_wstring(id);
            }
            write(L"ArmorSlots",slots);
        }
        return changed;
    }
};
}
