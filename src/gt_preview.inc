// Session-only preview. Never edit the installed armor add-ons, race skin or ESP.
struct GTPreview {
    using Skin=RE::TESObjectARMO;
    Id actor=0,base=0;
    Skin* original=nullptr;
    Skin* replacement=nullptr;
    std::map<std::pair<Id,Skin*>,Skin*> cache;
    bool owns(Actor* a)const{
        auto npc=a->GetActorBase();
        return actor&&a->GetFormID()==actor&&npc&&npc->GetFormID()==base&&npc->skin==replacement;
    }
    void restore(bool update){
        if(!actor)return;
        auto npc=RE::TESForm::LookupByID<RE::TESNPC>(base);
        if(npc&&npc->skin==replacement){
            npc->skin=original;
            if(update)if(auto a=RE::TESForm::LookupByID<Actor>(actor);a&&a->GetActorBase()==npc&&a->Get3D(false))
                a->Update3DModel();
        }
        actor=base=0;original=replacement=nullptr;
    }
    std::string preview(Actor* a,bool installed,bool fsmp){
        if(!a||!a->Get3D(false))return "Aim at a loaded unique NPC.";
        auto npc=a->GetActorBase();
        if(!npc||!compat::canPreviewGT(a->IsPlayerRef(),npc->IsUnique(),npc->GetSex()==RE::SEX::kFemale,
            a->IsChild()||!a->GetRace()||a->GetRace()->IsChildRace(),npc->GetFormID()))
            return "Ultra preview requires the adult female player or a unique female NPC.";
        if(!installed||!fsmp)return "GT Softbody and FSMP are required for Ultra.";
        if(owns(a))return "GT Ultra is already active.";
        if(actor)return "End the previous Ultra preview first.";
        auto data=RE::TESDataHandler::GetSingleton();
        auto ultra=data?data->LookupForm<Skin>(0x81a,"HDT SMP Object - Simple.esp"):nullptr;
        if(!ultra||!std::filesystem::is_regular_file("Data/meshes/SexLab/femalenudesuit_0.nif")||
           !std::filesystem::is_regular_file("Data/meshes/SexLab/femalenudesuit_1.nif"))
            return "Missing GT Ultra armor or BodySlide outputs.";
        auto source=npc->skin?npc->skin:a->GetRace()->skin;
        if(!source||source==ultra)return "No original skin available or already using GT Ultra.";
        auto body=[](auto addon){return addon&&addon->HasPartOf(RE::BGSBipedObjectForm::BipedObjectSlot::kBody);};
        if(!std::ranges::any_of(ultra->armorAddons,body))return "Ultra has no body armor add-on.";
        auto& copy=cache[{npc->GetFormID(),source}];
        if(!copy){
            auto factory=RE::IFormFactory::GetConcreteFormFactoryByType<Skin>();
            auto temp=factory?static_cast<Skin*>(factory->Create()):nullptr;
            if(!temp)return "Cannot create a temporary GT skin.";
            temp->bipedModelData=source->bipedModelData;temp->race=source->race;
            for(auto item:source->armorAddons)if(item&&!body(item))temp->armorAddons.push_back(item);
            for(auto item:ultra->armorAddons)if(body(item))temp->armorAddons.push_back(item);
            copy=temp;
        }
        actor=a->GetFormID();base=npc->GetFormID();original=npc->skin;replacement=copy;
        npc->skin=copy;a->Update3DModel();
        return "Ultra preview active. End the preview before saving.";
    }
};
