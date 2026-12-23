// Imported data is copied into fresh native files. Never touch a deployed mod.
void migrationChecks(fs::path optional={}){
    Installation install;
    auto root=install.root/"KineticRig",input=root/"Import"/"NBCPP";
    fs::create_directories(root/"Migration");
    fs::copy_file("migration/Stock.txt",root/"Migration"/"Stock.txt");
    auto defaults=migration::scan(input);
    check(defaults.files.size()==60&&defaults.rows==0,"60 independent stock choices");
    check(defaults.notes.size()==1&&defaults.notes.front().starts_with("No saved assignments"),"all shipped selectors recognized");
    if(!optional.empty()){
        auto other=migration::scan(optional);
        check(other.files==defaults.files,"archive and bundled stock presets match");
    }
    fs::create_directories(input/"UserPresets"/"Breasts");
    fs::create_directories(input/"Rules");
    std::ofstream(input/"UserPresets"/"Breasts"/"Big.txt")<<
        "Format=2\nRegion=Breasts\nName=Big\n[CBPC]\n*.amplitude=x1.6 x0.4\n"
        "*1L.linearX=x0.5\n*1R.linearX=x1.5\n[Simple]\nUpDown=0.5\n";
    std::ofstream(input/"Rules"/"Test.json")<<R"({"formatVersion":1,"rules":[
      {"name":"personal","enabled":false,"sex":"female","weightMin":30,"presets":{"Breasts":"Big"}},
      {"name":"blocked","enabled":true,"presets":{"Hands":"NoCollision"}}]})";
    std::ofstream(input/"UserRules.json")<<R"({"formatVersion":1,
      "enabledPackRules":["Test.json:personal"],"disabledPackRules":["Test.json:blocked"],
      "rules":[{"priority":15,"presets":{"Butt":"Big"},"follower":true,"races":["Nord","NordRace"],"unique":true},
      {"priority":35,"bodyMorph":{"name":"X","min":0.2},"presets":{"Belly":"Off"}},
      {"priority":35,"keywords":["Essential"],"presets":{"Hands":"NoCollision"}},
      {"priority":35,"unknown":true,"presets":{"Legs":"Off"}},
      {"priority":35,"races":["a, Actor:*"],"presets":{"Belly":"Big"}}]})";
    std::ofstream(input/"DistributeActive.ini")<<
        "[Distribute]\nEnabled=true\nOverRules=true\n[Group1]\nWho=Females\nIncludePlayer=false\n"
        "Region.Legs=Firm | Soft\nBlend=Weight\n";
    std::ofstream(input/"ManagedNPCs.json")<<R"({"formatVersion":1,"npcs":{
      "Player":{"presets":{"Hands":"Strong","Breasts":"NoCollision"}},
      "Example.esl|000821":{"presets":{"Butt":"Normal","Belly":"Small"},"tweaks":{"Belly":{"bounce":0.5}}},
      "FF018291":{"presets":{"Legs":"Off"}}}})";
    FileBrowser browser;
    static std::string click;
    MenuPage ui{};ui.print=[](const char*,const char*){};ui.sameLine=[](float,float){};
    ui.small=[](const char* label){return click==label;};
    auto press=[&](std::string name){click=name;browser.draw(ui,root);};
    press("Import NBCPP");press("Scan saved data");
    check(browser.waiting&&browser.request.transfer==Transfer::inspect,"scan menu");
    auto plan=migration::scan(input);
    check(plan.rows==10&&plan.notes.size()==3,"filter scope and missing references");
    browser.plan=std::make_shared<migration::Plan>(plan);browser.waiting=false;
    press("Save presets and activate assignments");
    check(browser.request.transfer==Transfer::activate&&browser.request.plan,"opt-in activation");
    auto name=migration::publish(root,plan,true);
    check(name=="Regions-001"&&migration::publish(root,plan,false)=="Regions-002","no replacement");
    check(!fs::exists(root/"Assignments"/"Imported"/"Regions-002.ini"),"preset-only export");
    std::ofstream(root/"User.ini")<<"[Import]\nRegionalRules="<<name<<".ini\n";
    fs::rename(root/"Import",root/"unavailable");
    fs::rename(root/"Migration",root/"unavailable-stock");
    fs::copy_file("assignments/00-Armor.ini",root/"Assignments"/"00-Armor.ini");
    Library lib;lib.load(install.root);
    Assignments rules;
    auto resolve=[](const FormToken& f)->ResolvedForm{
        if(f.plugin=="Example.esl"&&f.id==0x821)return {Target::reference,0xfe001821};
        if(f.editor=="Essential")return {Target::keyword,0x123};
        return {};
    };
    restoreAssignments(root,lib,rules,resolve);
    for(auto& warning:lib.warnings)std::cout<<warning<<"\n";
    check(lib.warnings.empty()&&rules.conditions.size()==10,"reload after removing source data");
    auto bone=[&](ActorInfo a,const std::string& key){
        auto bound=lib.bind(a,{});
        auto it=std::ranges::find(bound,key,&Rule::name);
        check(it!=bound.end(),"missing bone "+key);
        return *it;
    };
    ActorInfo base{true,false,.5f,0,"NordRace",{},"3ba"};
    base.unique=base.teammate=true;
    auto actor=[&](unsigned id,float w,ArmorTier tier=ArmorTier::none){
        auto a=base;a.player=id==0x14;a.weight=w;
        rules.armor.apply(a,{0,tier},"");
        rules.applyConditions(a,id,0,0,[](auto){return false;});return a;
    };
    auto close=[](float a,float b){return std::abs(a-b)<.0001f;};
    auto npc=actor(0xfe001821,.5f);
    check(close(bone(npc,"NPC Belly").body.response.w,.3f),"custom tweak");
    check(close(bone(npc,"NPC L Butt").body.response.w,bone(base,"NPC L Butt").body.response.w),"explicit neutral override");
    check(close(bone(actor(12,.5f),"NPC L Butt").body.response.w,bone(base,"NPC L Butt").body.response.w*1.25f),"follower selection");
    check(close(bone(npc,"L Breast01").body.gain.x,.16f)&&close(bone(npc,"R Breast01").body.gain.x,.48f),"independent sides");
    check(close(bone(npc,"L Breast01").body.gain.z,.23f),"simple controls");
    check(close(bone(actor(12,1),"L Breast01").body.response.w,1.6f)&&actor(12,.1f).regional[0].empty(),"weight endpoints and min filter");
    check(npc.regional[5].empty()&&actor(12,.5f).regional[2].empty(),"missing keyword or morph never widened");
    auto filtered=base;
    filtered.keywords.insert(0x123);filtered.morphs["x"]=.21f;
    rules.applyConditions(filtered,12,0,0,[](auto){return false;});
    check(!filtered.regional[5].empty()&&!filtered.regional[2].empty(),"morph and keyword matches");
    check(npc.regional[3].size()&&actor(0x14,.5f).regional[3].empty(),"group excludes player");
    check(bone(actor(12,0),"NPC L RearCalf [LrClf]").body.response.w<bone(actor(12,1),"NPC L RearCalf [LrClf]").body.response.w,"group blend");
    auto player=actor(0x14,.5f);
    auto preview=player;
    check(applyPlayerPreset(lib,rules.armor,preview,{},"firm.ini").starts_with("Using "),"preview active");
    rules.applyConditions(preview,0x14,0,0,[](auto){return false;});
    check(preview.regional[0].empty()&&preview.regional[5].empty(),"explicit player preset wins");
    auto hand=bone(base,"NPC L Hand [LHnd]").geometry.front().a.w;
    check(close(hand,2.15f),"player contact override isolated");
    check(bone(player,"L Breast02").geometry.empty()&&bone(player,"L Breast02").moving,"no collision keeps motion");
    check(close(bone(player,"NPC L Hand [LHnd]").geometry.front().a.w,2.15f*1.3f),"hand radius");
    auto heavy=actor(12,.5f,ArmorTier::heavy);
    check(heavy.motionOff&&heavy.regional[0].empty(),"armor still wins");
    lib.regionalFile.clear();restoreAssignments(root,lib,rules,resolve);
    check(rules.conditions.empty()&&actor(12,.5f).regional[0].empty(),"disable cleanly");
    // No input executables or CBPC master files. Reject malformed data without changing the saved selection.
    fs::create_directories(input/"UserPresets");
    std::ofstream(input/"UserPresets"/"Personal.txt")<<
        "Format=2\nRegion=Belly\nName=Personal\n[CBPC]\n*.amplitude=+=0.25 -=0.25\n";
    std::ofstream(input/"ManagedNPCs.json")<<"{invalid";
    bool failed=false;
    try{migration::scan(input);}catch(const std::exception&){failed=true;}
    check(failed,"invalid JSON fails scan");
    std::ofstream(input/"ManagedNPCs.json")<<R"({"formatVersion":1,"npcs":{"Player":{"presets":{"Belly":"Personal"}}}})";
    auto second=migration::scan(input);
    check(second.rows==1&&second.files.size()==1,"personal data alone");
    auto secondName=migration::publish(root,second,true);
    lib.load(install.root);
    check(lib.regionalFile=="Regions-001.ini","publication alone does not change active rules");
    lib.regionalFile=secondName+".ini";restoreAssignments(root,lib,rules,resolve);
    check(close(bone(actor(0x14,0),"NPC Belly").body.response.w,.75f)&&
          close(bone(actor(0x14,1),"NPC Belly").body.response.w,1.25f),"relative endpoints");
    check(rules.conditions.size()==1,"new import does not stack previous rules");
    puts("PASS regional import, 60 defaults, user overrides, priority, weights, scope, collision, independent reload and disable");
}
