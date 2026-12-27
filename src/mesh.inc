// The caller owns the scene for this main-thread inspection only. Never
// retain game vertex pointers across frames or pass them to the worker.
struct LiveMesh {
    using Tree=RE::BSFlattenedBoneTree;
    Tree* tree=nullptr;
    const Tree::BoneEntry* entry(RE::NiSkinInstance* s,unsigned i)const{
        if(!tree||!s->boneWorldTransforms)return nullptr;
        auto& data=tree->GetRuntimeData();
        return worldEntry(data.boneEntries,data.numBones,s->boneWorldTransforms[i]);
    }
    const char* boneName(RE::NiSkinInstance* s,unsigned i)const{
        if(auto bone=s->bones[i])return bone->parent?bone->name.c_str():nullptr;
        auto link=entry(s,i);
        return link?link->nodeName.c_str():nullptr;
    }
    bool matches(RE::NiSkinInstance* s,unsigned i,Object* node)const{
        if(s->bones[i])return s->bones[i]==node;
        auto link=entry(s,i);
        return link&&link->node==node;
    }
    RE::NiPointer<RE::NiSkinInstance> skin;
    std::string family;
    unsigned count=0,visited=0,geometries=0,culled=0,skinned=0,largest=0;
    bool inspectAddon=false;
    bool inspectMale=false,inspectChest=false;
    unsigned chestWeights=0;
    unsigned maleWeights=0;
    // A covered body can be split across several skinned garments. Select
    // per helper so a cropped body does not hide the shirt or pants.
    std::array<RE::NiPointer<RE::NiSkinInstance>,11> surfaces{};
    RE::NiPointer<RE::NiSkinInstance> addonSurface;
    // Share a weighted sample between measurement and fitting in this scan.
    // This cache dies with the inspector, including all negative results.
    mutable std::unordered_map<Object*,std::optional<Cloud>> samples;
    bool cloud(Object* node,Cloud& out)const{
        if(!node)return false;
        auto [it,first]=samples.try_emplace(node);
        if(first){
            Cloud value;
            if(sampleCloud(node,value))it->second=value;
        }
        if(!it->second)return false;
        out=*it->second;return true;
    }
    bool sampleCloud(Object* node,Cloud& out)const{
        auto preferred=skin.get();
        if(!node)return false;
        if(auto name=node->name.c_str()){
            if(auto mask=himboBit(name);mask&&surfaces[std::countr_zero(mask)])
                preferred=surfaces[std::countr_zero(mask)].get();
            if(std::string_view(name).starts_with("NPC Genitals")&&addonSurface)preferred=addonSurface.get();
        }
        if(preferred&&guardedSample(preferred,node,&out))return true;
        out={};
        return skin&&preferred!=skin.get()&&guardedSample(skin.get(),node,&out);
    }
    static PackedSkin packed(RE::NiSkinInstance* s){
        auto part=s->skinPartition.get();
        if(!part||!part->numPartitions||part->numPartitions>128||!part->partitions.data())return {};
        auto& first=part->partitions.data()[0];
        auto buf=first.buffData;
        if(!buf||!buf->rawVertexData)return {};
        auto desc=first.vertexDesc;
        if(!desc.HasFlag(RE::BSGraphics::Vertex::VF_VERTEX))desc=buf->vertexDesc;
        if(!desc.HasFlag(RE::BSGraphics::Vertex::VF_SKINNED)||!desc.HasFlag(RE::BSGraphics::Vertex::VF_VERTEX))return {};
        return {buf->rawVertexData,unsigned(part->vertexCount),unsigned(desc.GetSize()),
            unsigned(desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_SKINNING))};
    }
    unsigned weightedHelpers(RE::NiSkinInstance* instance,bool chest=false)const{
        __try{
            auto data=instance->skinData.get();
            auto count=data->GetBoneCount();
            if(count>512||!count||!data->GetBoneDataAddress(0))return 0;
            unsigned mask=0,missing=0,bits[512]{};
            for(unsigned i=0;i<count;++i){
                if(auto name=boneName(instance,i))bits[i]=chest?chestBit(name):himboBit(name);
                if(!bits[i])continue;
                if(data->GetBoneDataVerts(i))mask|=bits[i];else missing|=bits[i];
            }
            if(missing)mask|=packed(instance).helpers(bits,count,missing);
            auto part=instance->skinPartition.get();
            if((missing&~mask)&&part&&part->numPartitions<=128&&part->partitions.data())
                for(unsigned p=0;p<part->numPartitions;++p){
                    auto& sub=part->partitions.data()[p];
                    if(!sub.bones||!sub.weights||!sub.bonePalette||sub.bonesPerVertex!=4||
                       sub.numBones>256||sub.vertices>part->vertexCount)continue;
                    mask|=partitionHelpers(bits,count,sub.bones,sub.numBones,sub.bonePalette,sub.weights,sub.vertices,missing&~mask);
                    if(!(missing&~mask))break;
                }
            return mask;
        }__except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return 0;}
    }
    addon::Links links;
    void inspectSkin(RE::NiSkinInstance* instance,addon::Links* result)const{
        __try{
            auto n=instance->skinData->GetBoneCount();
            if(n>512)return;
            addon::Links observed;
            for(unsigned i=0;i<n;++i){
                auto* bone=instance->bones[i];
                if(!bone)if(auto link=entry(instance,i))bone=link->node;
                if(!bone||!bone->parent)continue;
                auto name=bone->name.c_str();
                if(!name||!std::string_view(name).starts_with("NPC Genitals"))continue;
                auto parent=bone->parent->name.c_str();
                observed.observe(name,parent?parent:"");
            }
            if(observed.skin&(addon::all^1u)){
                result->skin|=observed.skin;
                result->linked|=observed.linked;
            }
        }__except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){}
    }
    void find(Object* o,unsigned depth=0){
        if(!o||depth>40||++visited>3000)return;
        if(!depth)tree=netimmerse_cast<Tree*>(o->GetObjectByName(Text("NPC Root [Root]")));
        if(auto node=o->AsNode()){
            for(auto& child:node->GetChildren())if(child)find(child.get(),depth+1);
            return;
        }
        auto geo=o->AsGeometry();
        if(!geo)return;
        ++geometries;
        if(geo->GetAppCulled()){++culled;return;}
        auto instance=geo->GetGeometryRuntimeData().skinInstance;
        if(!instance||!instance->skinData||!instance->bones)return;
        if(inspectAddon&&links.linked!=addon::all){
            auto prev=links.linked;inspectSkin(instance.get(),&links);
            if(links.linked!=prev)addonSurface=instance;
        }
        if(!instance->skinPartition)return;
        auto n=instance->skinPartition->vertexCount;
        ++skinned;
        if(n<=65535)largest=std::max(largest,unsigned(n));
        if(inspectChest&&n>0&&n<=65535&&chestWeights!=63)chestWeights|=weightedHelpers(instance.get(),true);
        if(inspectMale&&n>0&&n<=65535){
            auto bits=weightedHelpers(instance.get());maleWeights|=bits;
            for(size_t i=0;i<surfaces.size();++i)if(bits&(1u<<i)){
                auto& prev=surfaces[i];
                if(!prev||prev->skinPartition->vertexCount<n)prev=instance;
            }
        }
        if(n<1500||n>65535||n<=count)return;
        auto type=bodyMesh(geo->name.c_str(),n);
        if(type.empty())return;
        skin=instance;family=type;count=n;
    }
    // Measure in unposed mesh space, before any bone transforms are applied.
    static int chestSize(RE::NiSkinInstance* s){
        auto part=s->skinPartition.get();
        if(!part||!part->numPartitions||!part->partitions.data()||part->vertexCount>65535)return -1;
        auto& first=part->partitions.data()[0];
        auto buf=first.buffData;
        if(!buf||!buf->rawVertexData)return -1;
        auto desc=first.vertexDesc;
        if(!desc.HasFlag(RE::BSGraphics::Vertex::VF_VERTEX))desc=buf->vertexDesc;
        auto stride=desc.GetSize();
        if(!desc.HasFlag(RE::BSGraphics::Vertex::VF_SKINNED)||stride<28||stride>64)return -1;
        ChestMeasure chest;
        for(unsigned i=0;i<part->vertexCount;++i){
            float v[3];std::memcpy(v,buf->rawVertexData+size_t(i)*stride,12);
            chest.add(v[0],v[1],v[2]);
        }
        return chest.percent();
    }
    static int measure(RE::NiSkinInstance* s){
        __try {return chestSize(s);}
        __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return -1;}
    }
    // The per-bone index list uses global vertex numbers even for split meshes.
    bool sample(RE::NiSkinInstance* s,Object* node,Cloud* out)const{
        auto data=s->skinData.get();auto part=s->skinPartition.get();
        if(!data||!part||!s->bones||!part->numPartitions||part->numPartitions>128||
           !part->partitions.data()||!data->GetBoneDataAddress(0))return false;
        auto n=data->GetBoneCount();if(!n||n>512)return false;
        unsigned bone=0;while(bone<n&&!matches(s,bone,node))++bone;
        if(bone==n)return false;
        auto& transform=data->GetBoneDataSkinToBone(bone);
        auto verts=data->GetBoneDataVerts(bone);
        auto weights=data->GetBoneDataBoneVertData(bone);
        auto& first=part->partitions.data()[0];
        auto buf=first.buffData;
        if(!buf||!buf->rawVertexData)return false;
        auto desc=first.vertexDesc;
        if(!desc.HasFlag(RE::BSGraphics::Vertex::VF_VERTEX))desc=buf->vertexDesc;
        auto stride=desc.GetSize();
        if(!desc.HasFlag(RE::BSGraphics::Vertex::VF_SKINNED)||stride<28||stride>64)return false;
        auto add=[&](unsigned idx,float weight){
            if(idx>=part->vertexCount||weight<.035f)return;
            RE::NiPoint3 v;
            std::memcpy(&v,buf->rawVertexData+size_t(idx)*stride,12);
            auto local=transform*v;
            out->add(local.x,local.y,local.z,weight);
        };
        if(weights&&verts&&verts<=part->vertexCount){
            for(unsigned k=0;k<verts;k+=std::max(1u,unsigned(verts)/256))add(weights[k].vert,weights[k].weight);
        }else{
            // Stripped per-bone lists can still carry a partition palette.
            for(unsigned p=0;p<part->numPartitions;++p){
                auto& partData=part->partitions.data()[p];
                if(!partData.bones||!partData.vertexMap||!partData.weights||!partData.bonePalette||
                    partData.bonesPerVertex!=4||partData.numBones>256||partData.vertices>part->vertexCount)continue;
                unsigned local=0;
                while(local<partData.numBones&&partData.bones[local]!=bone)++local;
                if(local==partData.numBones)continue;
                for(unsigned k=0;k<partData.vertices;k+=3)for(unsigned j=4*k;j<4*k+4;++j)
                    if(partData.bonePalette[j]==local)add(partData.vertexMap[k],partData.weights[j]);
            }
        }
        if(out->samples<12&&bone<256){
            auto offset=desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_SKINNING);
            if(offset>=16&&offset+12<=stride){
                *out={};
                for(unsigned k=0;k<part->vertexCount;k+=3)
                    add(k,packedWeight(buf->rawVertexData+size_t(k)*stride+offset,bone));
            }
        }
        return out->samples>=12;
    }
    bool guardedSample(RE::NiSkinInstance* s,Object* node,Cloud* out)const{
        // A third-party skin replacement can discard a renderer buffer.
        __try {return sample(s,node,out);}
        __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}
    }
    float physicalSize(RE::NiSkinInstance* s,int zone,float threshold)const{
        if(!s||!s->skinData||!s->bones)return -1;
        auto layout=packed(s);if(!layout.valid())return -1;
        auto n=s->skinData->GetBoneCount();if(!n||n>512)return -1;
        int groups[512];bool found=false;
        for(unsigned i=0;i<n;++i){
            auto name=boneName(s,i);
            groups[i]=name?measureGroup(name):-1;
            if(groups[i]==zone)found=true;
        }
        return found?zoneExtent(layout,groups,n,zone,threshold):-1;
    }
    float guardedSize(RE::NiSkinInstance* s,int zone,float threshold)const{
        __try{return physicalSize(s,zone,threshold);}
        __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return -1;}
    }
    static std::string modelKey(Actor* actor,bool female,bool worn){
        using Slot=RE::BGSBipedObjectForm::BipedObjectSlot;
        auto armor=worn?actor->GetWornArmor(Slot::kBody,true):nullptr;
        if(!armor)armor=actor->GetSkin();
        auto race=actor->GetRace();
        auto item=armor&&race?armor->GetArmorAddonByMask(race,Slot::kBody):nullptr;
        auto path=item?item->bipedModels[female?1:0].GetModel():nullptr;
        return path?ShapeMapping::model(path):"";
    }
    static float length(Object* root){
        constexpr const char* chain[]={"NPC Genitals01 [Gen01]","NPC Genitals02 [Gen02]","NPC Genitals03 [Gen03]",
            "NPC Genitals04 [Gen04]","NPC Genitals05 [Gen05]","NPC Genitals06 [Gen06]"};
        float total=0;int n=0;Object* last=nullptr;
        for(auto name:chain){
            auto node=root->GetObjectByName(Text(name));if(!node)break;
            if(last)total+=std::sqrt(node->world.translate.GetSquaredDistance(last->world.translate));
            ++n;last=node;
        }
        float scale=root->world.scale;
        return n>=3&&scale>.01f&&std::isfinite(total)?total/scale:-1;
    }
    void importSizes(Actor* actor,Object* root,ActorInfo& info,const Library& lib,Library::Layers layers,
                     ShapePopulation& population,const ActorInfo& previous)const{
        auto id=actor->GetFormID();
        population.forget(id);
        if(!info.allowRegions||info.motionOff)return;
        const auto native=info.sizes;
        for(size_t i=0;i<layers.size();++i){
            auto file=layers[i]?layers[i]:findPreset(lib,info.regional[i]);
            if(!file||!file->mapping.valid())continue;
            auto& m=file->mapping;
            auto path=m.fallback.empty()?"":modelKey(actor,info.female,m.worn);
            float value=-1;
            if(!(m.force&&m.fallback.contains(path))){
                if(m.source==4)value=length(root);
                else{
                    constexpr int index[]={0,3,2,5};
                    auto best=surfaces[index[m.source]].get();
                    value=guardedSize(best?best:skin.get(),m.source,m.threshold);
                    if(value<0&&best&&best!=skin.get())value=guardedSize(skin.get(),m.source,m.threshold);
                }
            }
            info.physical[i]=value<0&&m.fallback.contains(path)?-2.f:value;
            float scale=population.observe(id,m,value);
            float t=m.factor(value,scale>=0?scale:native[m.source],value>=0,path);
            float prior=!layers[i]&&previous.regional[i]==info.regional[i]&&previous.physical[i]>=0&&value>=0?previous.sizes[i]:-1.f;
            info.sizes[i]=ShapeMapping::step(t,file->shapeSteps,prior);
        }
    }
    // Measure a representative weighted cloud per zone before any authored
    // collider or preset changes. Missing zones fall back to actor weight.
    void measureZones(Object* root,ActorInfo& a,const RigOptions& options)const{
        const bool single=a.body=="himbo"||a.body=="generic";
        const char* nodes[][2]={{single?"NPC L Breast":"L Breast02",single?"NPC R Breast":"R Breast02"},
            {"NPC L Butt","NPC R Butt"},{"NPC Belly",nullptr},
            {"NPC L FrontThigh","NPC R FrontThigh"},{"NPC Genitals02 [Gen02]",nullptr}};
        constexpr float nominal[]={3.3f,3.8f,3.4f,3.1f,1.3f};
        for(size_t i=0;i<std::size(nodes);++i){
            float size=0;int sides=0;
            for(auto name:nodes[i])if(name){
                Cloud c;
                if(!cloud(root->GetObjectByName(Text(name)),c)||c.sum<.18f)continue;
                float r2=c.r2/c.sum-(c.x*c.x+c.y*c.y+c.z*c.z)/(c.sum*c.sum);
                if(r2>.01f&&r2<144){
                    size+=std::clamp((std::sqrt(r2)/nominal[i]-.55f)/.9f,0.f,1.f);++sides;
                }
            }
            a.measured[i]=sides?std::round(size*100/sides)/100:-1.f;
            a.sizes[i]=options.calibration[i].map(a.measured[i]);
        }
    }
};
