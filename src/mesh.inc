// The caller owns the scene for this main-thread inspection only. Never
// retain game vertex pointers across frames or pass them to the worker.
struct LiveMesh {
    RE::NiPointer<RE::NiSkinInstance> skin;
    std::string family;
    unsigned count=0,visited=0;
    bool inspectAddon=false;
    bool inspectMale=false;
    unsigned maleWeights=0;
    static unsigned weightedHelpers(RE::NiSkinInstance* instance){
        __try{
            auto data=instance->skinData.get();
            auto count=data->GetBoneCount();
            if(count>512||!count||!data->GetBoneDataAddress(0))return 0;
            unsigned mask=0;
            for(unsigned i=0;i<count;++i){
                auto bone=instance->bones[i];
                if(!bone||!bone->parent||!data->GetBoneDataVerts(i))continue;
                if(auto name=bone->name.c_str())mask|=himboBit(name);
            }
            return mask;
        }__except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return 0;}
    }
    addon::Links links;
    static void inspectSkin(RE::NiSkinInstance* instance,addon::Links* result){
        __try{
            auto n=instance->skinData->GetBoneCount();
            if(n>512)return;
            addon::Links observed;
            for(unsigned i=0;i<n;++i){
                auto* bone=instance->bones[i];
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
        if(auto node=o->AsNode()){
            for(auto& child:node->GetChildren())if(child)find(child.get(),depth+1);
            return;
        }
        auto geo=o->AsGeometry();
        if(!geo||geo->GetAppCulled())return;
        auto instance=geo->GetGeometryRuntimeData().skinInstance;
        if(!instance||!instance->skinData||!instance->bones)return;
        if(inspectAddon&&links.linked!=addon::all)inspectSkin(instance.get(),&links);
        if(!instance->skinPartition)return;
        if(inspectMale)maleWeights|=weightedHelpers(instance.get());
        auto n=instance->skinPartition->vertexCount;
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
    static bool sample(RE::NiSkinInstance* s,Object* node,Cloud* out){
        auto data=s->skinData.get();auto part=s->skinPartition.get();
        if(!data||!part||!s->bones||!part->numPartitions||part->numPartitions>128||
           !part->partitions.data()||!data->GetBoneDataAddress(0))return false;
        auto n=data->GetBoneCount();if(!n||n>512)return false;
        unsigned bone=0;while(bone<n&&s->bones[bone]!=node)++bone;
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
    static bool guardedSample(RE::NiSkinInstance* s,Object* node,Cloud* out){
        // A third-party skin replacement can discard a renderer buffer.
        __try {return sample(s,node,out);}
        __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}
    }
    // Measure a representative weighted cloud per zone before any authored
    // collider or preset changes. Missing zones fall back to actor weight.
    void measureZones(Object* root,ActorInfo& a)const{
        if(!skin)return;
        const bool single=a.body=="himbo"||a.body=="generic";
        const char* nodes[]={single?"NPC L Breast":"L Breast02","NPC L Butt","NPC Belly",
            "NPC L FrontThigh","NPC Genitals02 [Gen02]"};
        constexpr float nominal[]={3.3f,3.8f,3.4f,3.1f,1.3f};
        for(size_t i=0;i<std::size(nodes);++i){
            auto node=root->GetObjectByName(Text(nodes[i]));
            Cloud cloud;
            if(!node||!guardedSample(skin.get(),node,&cloud)||cloud.sum<.18f)continue;
            float r2=cloud.r2/cloud.sum-(cloud.x*cloud.x+cloud.y*cloud.y+cloud.z*cloud.z)/(cloud.sum*cloud.sum);
            if(r2>.01f&&r2<144){
                float size=std::clamp((std::sqrt(r2)/nominal[i]-.55f)/.9f,0.f,1.f);
                a.sizes[i]=std::round(size*100)/100;
            }
        }
    }
};
