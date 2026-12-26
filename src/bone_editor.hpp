#pragma once
#include "options_ui.hpp"

namespace kr {
// Menu snapshots contain copied numbers and names only, never a scene pointer.
struct BoneEditor {
    struct Entry {
        std::string name;
        BoneEdit saved;
        bool moving,source,receiver;
        std::vector<SpherePair> volumes;
    };
    std::vector<Entry> rows;
    std::string body,notice;
    int selected=0,view=0;
    BoneEdit edit;
    bool open=false;
    static Q endpoint(Frame frame,Q local,float scale){
        auto dot=[&](Q axis){return axis.x*local.x+axis.y*local.y+axis.z*local.z;};
        float k=std::max(.001f,1+(frame.origin.w-1)*scale);
        return {frame.origin.x+k*dot(frame.x),frame.origin.y+k*dot(frame.y),
                frame.origin.z+k*dot(frame.z),local.w*k};
    }
    void diagram(MenuPage& page){
        const auto& row=rows[selected];
        if(row.volumes.empty()){page.print("This bone has no collision shapes.",nullptr);return;}
        const char* views[]={"Front (XZ)","Side (YZ)","Top (XY)"};
        page.combo("Collision view",&view,views,3,3);
        const auto& focus=row.volumes.front().a;
        for(const auto& s:row.volumes){
            page.print(std::format("Snapshot radii {:.2f} / {:.2f}   length {:.2f}",s.a.w,s.b.w,
                std::hypot(s.a.x-s.b.x,s.a.y-s.b.y,s.a.z-s.b.z)).c_str(),nullptr);
        }
        if(!page.dummy||!page.itemOrigin||!page.drawList||!page.circle){
            page.print("Diagram requires SKSE Menu Framework with ImGui 1.90 or the VR panel.",nullptr);return;
        }
        page.print("Gold selected / cyan source / green receiver. Actor axes, snapshot on inspect.",nullptr);
        page.dummy({290,210});
        MenuPage::Size origin;page.itemOrigin(&origin);
        auto list=page.drawList();if(!list)return;
        float extent=12;
        for(auto& shape:row.volumes)for(auto q:{shape.a,shape.b})
            extent=std::max(extent,std::hypot(q.x-focus.x,q.y-focus.y,q.z-focus.z)+q.w*2);
        float scale=100/extent;
        auto draw=[&](const Entry& entry,bool current){
            for(auto& s:entry.volumes){
                int steps=s.a.x==s.b.x&&s.a.y==s.b.y&&s.a.z==s.b.z?0:8;
                for(int i=0;i<=steps;++i){
                    float t=i*.125f;
                    float x=std::lerp(s.a.x,s.b.x,t)-focus.x;
                    float y=std::lerp(s.a.y,s.b.y,t)-focus.y;
                    float z=std::lerp(s.a.z,s.b.z,t)-focus.z;
                    float r=std::lerp(s.a.w,s.b.w,t)*(current?float(edit.radius)/entry.saved.radius:1.f);
                    if(!(r>0&&r<=200&&std::hypot(x,y,z)<=extent*1.5f))continue;
                    float u=scale*(view==1?y:x),v=-scale*(view==2?y:z);
                    if(std::abs(u)+scale*r>143||std::abs(v)+scale*r>103)continue;
                    unsigned color=current?0xff48cfff:entry.source?0xbbffd354:0xaa80eb70;
                    page.circle(list,{origin.x+145+u,origin.y+105+v},scale*r,color,40,current?2.f:1.f);
                }
            }
        };
        for(auto& entry:rows)if(&entry!=&row)draw(entry,false);
        draw(row,true);
    }
    template<class Request,class Save> void show(MenuPage& page,Request request,Save save){
        if(page.small(open?"Close bone editor":"Bone editor and collision view"))open=!open;
        if(!open)return;
        page.print("Inspect, resume play, then return here. Reinspect after saving or changing outfits.",nullptr);
        if(page.small("Read player bones"))request(1);
        page.sameLine(0,-1);
        if(page.small("Read target bones"))request(2);
        page.print(notice.c_str(),nullptr);
        if(rows.empty())return;
        std::vector<const char*> names;
        for(auto& r:rows)names.push_back(r.name.c_str());
        if(page.combo("Bone",&selected,names.data(),int(names.size()),12))edit=rows.at(selected).saved;
        auto& row=rows.at(selected);
        page.print(std::format("All {} actors, including the player / motion {} / source {} / receiver {}",
            body,row.moving,row.source,row.receiver).c_str(),nullptr);
        page.slider("Bone motion",&edit.motion,0,200,"%d%%",0);
        page.slider("Bone stiffness",&edit.stiffness,25,200,"%d%%",0);
        page.slider("Bone damping",&edit.damping,25,200,"%d%%",0);
        page.slider("Bone contact gain",&edit.contact,0,200,"%d%%",0);
        page.slider("Bone collision radius",&edit.radius,25,200,"%d%%",0);
        if(page.small("Reset draft to 100%"))edit={};
        page.sameLine(0,-1);
        if(page.small("Undo draft"))edit=row.saved;
        page.sameLine(0,-1);
        if(page.small("Save bone")){
            auto key=BoneEdit::key(body,row.name);
            if(key.size()>200||key.find_first_of("=;#\r\n")!=key.npos||
               std::ranges::any_of(key,[](unsigned char c){return c<32||c>=127;}))
                notice="This node name cannot be stored in User.ini.";
            else if(!BoneEdit::parse(edit.encode()))notice="Value outside the supported range.";
            else{
                save(key,edit.encode());
                notice="Queued. Resume and inspect again to see the updated shapes.";
            }
        }
        diagram(page);
    }
};
}
