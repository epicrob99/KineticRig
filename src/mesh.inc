// The caller owns the scene for this main-thread inspection only. Never
// retain game vertex pointers across frames or pass them to the worker.
struct LiveMesh {
    RE::NiPointer<RE::NiSkinInstance> skin;
    std::string family;
    unsigned count=0,visited=0;
    bool inspectAddon=false;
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
        auto n=instance->skinPartition->vertexCount;
        if(n<1500||n>65535||n<=count)return;
        auto type=bodyMesh(geo->name.c_str(),n);
        if(type.empty())return;
        skin=instance;family=type;count=n;
    }
    // Read the CPU skin buffer, including RaceMenu's applied morph. The
    // per-bone index list uses global vertex numbers even for split meshes.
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
};
