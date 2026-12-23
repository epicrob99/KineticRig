void importedMeasurements(){
    Installation install;
    auto root=install.root/"KineticRig",input=root/"Import"/"NBCPP";
    fs::create_directories(input);fs::create_directories(root/"Migration");
    fs::copy_file("migration/Stock.txt",root/"Migration"/"Stock.txt");
    auto source=input/"Shape.ini";
    std::ofstream(source)<<"[Shape]\nEnabled=true\nForceFallback=1\nZoneThreshold=0.25\nMeasureWorn=1\n"
        "[Zone.Belly]\nEnabled=true\nSmall=Small\nLarge=Big\nAutoThresholds=false\nSmallAt=5\nLargeAt=15\nSteps=10\n"
        "[Fallback]\nActors\\Test\\MaleBody_0.nif = -1, -1, 0.8, -1, -1\n";
    auto plan=migration::scan(input);
    check(plan.rows==1,"manual shape zone imported");
    auto name=migration::publish(root,plan,true);
    std::ofstream(root/"User.ini")<<"[Import]\nRegionalRules="<<name<<".ini\n";
    fs::rename(input,root/"moved");
    Library lib;lib.load(install.root);Assignments rules;
    rules.load(root/"Assignments",lib,[](const FormToken& f){return ResolvedForm{f.expected,f.id};});
    ActorInfo who{false,false,.4f,0,"NordRace",{},"himbo"};who.himboMask=2047;
    rules.applyConditions(who,123,0,0,[](auto){return false;});
    auto preset=findPreset(lib,who.regional[2]);
    check(lib.warnings.empty()&&preset&&preset->shapeSteps==10,"standalone measurement settings reload");
    auto m=preset->mapping;
    check(m.valid()&&m.manual()&&m.source==2&&m.force&&m.worn&&m.threshold==.25f,"manual range retained");
    std::string path="Meshes/Actors/Test/MaleBody_1.nif";
    check(m.factor(10,1,true,path)==.8f&&m.factor(10,1,true,"Actors/Other/MaleBody_1.nif")==.5f,"exact model fallback respects folder");
    m.force=false;
    check(m.factor(10,0,true,path)==.5f&&m.factor(-1,0,false,path)==.8f&&m.factor(-1,1,false,"")==-1,"missing measurement fallback");
    ShapePopulation cohort;auto automatic=m;automatic.minimum=automatic.maximum=0;
    check(std::abs(cohort.observe(1,automatic,10)-.5f)<.001f,"single-member calibration");
    for(int i=2;i<=11;++i)cohort.observe(i,automatic,float(i*10));
    check(cohort.observe(6,automatic,60)==.5f&&cohort.observe(1,automatic,10)==0&&cohort.observe(11,automatic,110)==1,
          "population range uses the middle 80 percent");
    automatic.threshold=.4f;
    check(std::abs(cohort.observe(6,automatic,80)-.5f)<.001f,"separate vertex cutoffs");
    cohort.forget(6);check(!cohort.zones[2].contains(6),"remove stale population measurements");
    check(ShapeMapping::step(.56f,10,.5f)==.5f&&ShapeMapping::step(.57f,10,.5f)==.6f,"hysteresis stops boundary chatter");
    auto motion=[&](float extent){
        who.sizes[2]=m.factor(extent,1,true,"");
        auto bones=lib.bind(who,{});
        return std::ranges::find(bones,"NPC Belly",&Rule::name)->body.response.w;
    };
    auto a=motion(4),b=motion(10),c=motion(16);
    check(a<b&&b<c&&motion(10.2f)==b,"physical thresholds, midpoint and step quantization");
    RegionEdit copy;copy.zone=2;copy.source=who.regional[2];
    auto edited=Personal::parse(copy.generate(lib));
    check(edited.preset.mapping.text()==preset->mapping.text(),"regional and save-local copies keep mapping");
    check(presetText(preset,{}).contains(preset->mapping.text()),"snapshot keeps calibration");
    fs::rename(root/"moved",input);
    std::ofstream(source,std::ios::app)<<"[Zone.Belly]\nLargeAt=3\n";
    check(migration::scan(input).rows==0,"reversed thresholds cannot silently broaden rules");
    unsigned char bytes[28]{};unsigned bits[]{1,2};
    PackedSkin p{bytes,1,28,16};bytes[24]=1;
    check(!p.helpers(bits,2,3),"zero weights ignored");bytes[17]=0x3c;
    check(p.helpers(bits,2,3)==2,"stripped weights represented in packed data");
    bytes[24]=2;check(!p.helpers(bits,2,3),"unknown packed bones ignored");
    p.offset=20;check(!p.valid()&&!p.helpers(bits,2,3),"bad skin offsets rejected");
    puts("PASS physical shape thresholds, model fallbacks, co-save copies and stripped skin detection");
}
void regionalRuntime(){
    importedMeasurements();
    Personal::Ultra ultra{0x14,7,3};
    check(ultra.wants(true,true)&&!ultra.wants(true,false)&&!ultra.wants(false,false),"GT player thread scope");
    ultra.mode=2;check(ultra.wants(true,false)&&!ultra.wants(false,false),"GT scene restoration");
    ultra.ref=0xff001234;check(!ultra.valid(),"GT excludes spawned references");
    check(compat::canPreviewGT(true,false,true,false,7)&&compat::canPreviewGT(false,true,true,false,8)&&
          !compat::canPreviewGT(false,false,true,false,8)&&!compat::canPreviewGT(true,true,true,true,8)&&
          !compat::canPreviewGT(true,true,false,false,8)&&!compat::canPreviewGT(false,true,true,false,0xff000008),"GT preview scope");
    Installation install;
    auto root=install.root/"KineticRig";
    Library lib;lib.load(install.root);
    auto none=[](auto){return false;};
    ActorInfo man{false,false,.5f,0,"NordRace",{},"himbo"};
    check(bodyMesh("HIMBO - Body HP",11712)=="himbo","HIMBO detection");
    struct FlatEntry { int local,world; unsigned tag; };
    FlatEntry tree[3]{},unrelatedBone{};
    check(worldEntry(tree,3,&tree[0].world)==tree&&worldEntry(tree,3,&tree[2].world)==tree+2&&
          !worldEntry(tree,2,&tree[2].world)&&!worldEntry(tree,3,&tree[1].local)&&
          !worldEntry(tree,3,&unrelatedBone.world)&&!worldEntry(tree,0,&tree[0].world)&&
          !worldEntry(tree,9000,&tree[0].world)&&!worldEntry(tree,3,static_cast<const int*>(nullptr)),
          "flattened skin links require exact world member, valid bounds and this actor's table");
    auto moving=[](auto rules){return std::ranges::count_if(rules,[](auto& r){return r.moving;});};
    check(!moving(lib.bind(man,{})),"no HIMBO movement on empty XP32 nodes");
    man.himboMask=himboBit("NPC Belly");
    check(moving(lib.bind(man,{}))==1,"partial male weights");
    man.himboMask=2047;
    auto refs=lib.bind(man,{});
    check(moving(refs)==11,"male body physics count");
    auto a=std::make_unique<Arena>();Solver cpu;
    auto hand=std::ranges::find(refs,"NPC L Hand [LHnd]",&Rule::name);
    check(hand!=refs.end()&&hand->source,"male hand");
    int count=0;
    for(auto& r:refs)if(r.moving){
        check(himboBit(r.name)&&r.fit&&r.affected&&r.geometry.size()==1,"weighted male helpers only");
        auto& j=a->jobs[0];j=r.body;j.basis=basis();
        j.links={1,1,0,float(++count)};j.target.w=1;
        auto v=r.geometry.front(),p=hand->geometry.front();
        a->shapes[1]={basis(),v.a,v.b,{1,2,1,2}};
        a->shapes[0]={basis(),p.a,p.b,{2,1,1,1}};
        a->shapes[0].frame.origin={v.a.x+v.a.w+1,v.a.y,v.a.z,1};
        a->control={1.f/60,1,2,1};
        check(cpu.solve(*a)&&a->results[0].offset.x<-.01f,"male contact "+r.name);
        j.target.w=0;a->shapes[0].frame.origin.x=90;
        for(int k=0;k<60;++k)check(cpu.solve(*a),"male release");
        check(std::abs(a->results[0].offset.x)<.001f,"no residual male push");
    }
    auto input=root/"Import"/"NBCPP";fs::create_directories(input);
    fs::create_directories(root/"Migration");
    fs::copy_file("migration/Stock.txt",root/"Migration"/"Stock.txt");
    std::ofstream(input/"Shape.ini")<<"[Shape]\nEnabled=true\nPlayer=false\n[Zone.Belly]\nEnabled=true\nSmall=Small\nLarge=Big\nSteps=4\n";
    std::ofstream(input/"DistributeActive.ini")<<"[Group1]\nWho=Males\nBlend=Body\nRegion.Legs=Firm | Soft\n";
    std::ofstream(input/"Integrations.ini")<<"[Scenes]\nEnabled=true\nMode=CBPC\nPlayerScenesOnly=true\n[Scenes.Presets]\nBelly=Off\n";
    std::ofstream(input/"EngineOverrides.ini")<<
        "[Engines]\nPlayer = Belly:Off, Breasts:CBPC\nExample.esp|0x7B = Belly:SMP, Legs:CBPC, Hands:Off, Invalid:Auto, Butt:Maybe\n"
        "Example.esp|0x2A = Breasts:Off\nFF012345 = Legs:Off\n";
    auto plan=migration::scan(input);
    check(plan.rows==9&&plan.rules.contains("Engine.belly = smp | Ref:0x7b~example.esp")&&
          !plan.rules.contains("ff012345"),"scene, size and independent engine rows exclude invalid records");
    auto ruleset=migration::publish(root,plan,true);
    std::ofstream(root/"User.ini")<<"[Import]\nRegionalRules="<<ruleset<<".ini\n";
    Assignments rules;
    auto load=[&]{
        lib.load(install.root);
        rules.load(root/"Assignments",lib,[](const FormToken& f){return ResolvedForm{f.expected,f.id};});
        for(auto& warning:lib.warnings)std::cerr<<warning<<"\n";
        check(lib.warnings.empty(),"regional reload");
    };
    load();
    auto resolve=[&](ActorInfo who,unsigned id=123){
        rules.applyConditions(who,id,0,0,none);return who;
    };
    auto bone=[&](ActorInfo info,std::string name){
        auto nodes=lib.bind(info,{});
        auto it=std::ranges::find(nodes,name,&Rule::name);
        check(it!=nodes.end(),"missing "+name);
        return *it;
    };
    auto small=resolve(man),big=small;
    check(!lib.regionalFSMP.enabled&&small.engines[2]==Driver::smp&&bone(small,"NPC Belly").driver==Driver::kinetic,
          "stock FSMP opt-out keeps imported choice dormant");
    std::ofstream(root/"User.ini",std::ios::app)<<"[RegionalFSMP]\nEnabled=1\nBelly=0\n";
    load();
    check(lib.regionalFSMP.allows(0)&&!lib.regionalFSMP.allows(2)&&bone(small,"NPC Belly").driver==Driver::kinetic,
          "regional opt-out overrules SMP");
    std::ofstream(root/"User.ini",std::ios::app)<<"Belly=1\n";
    load();
    auto other=resolve(man,999),playerEngine=man;playerEngine.player=true;
    check(other.engines==Drivers{}&&other.regional==small.regional,"engine override preserves tuning and bystander");
    check(resolve(playerEngine,20).engines[2]==Driver::disabled&&resolve(playerEngine,20).engines[0]==Driver::kinetic,
          "player engine translation");
    check(bone(small,"NPC Belly").driver==Driver::smp&&bone(small,"NPC L RearCalf [LrClf]").driver==Driver::kinetic&&
          bone(small,"NPC L FrontThigh").driver==Driver::kinetic&&small.engines[5]==Driver::disabled,
          "separate policies per region, applied consistently to every bone");
    auto blocked=man;blocked.allowRegions=false;
    check(resolve(blocked).engines==Drivers{},"armor precedence over imported engine choice");
    std::ofstream(root/"Assignments"/"zz-EngineTest.ini")<<"Engine.Belly = Auto | Scene:Player, Ref:0x7B~Example.esp\n";
    load();
    small.sizes[2]=0;big.sizes[2]=1;small.sizes[3]=0;big.sizes[3]=1;
    check(bone(small,"NPC Belly").body.response.w<bone(big,"NPC Belly").body.response.w,"body blend changes independent of actor weight");
    check(bone(small,"NPC L FrontThigh").body.response.w<bone(big,"NPC L FrontThigh").body.response.w,"leg size blend");
    auto scene=man;scene.inScene=true;
    check(rules.scenes&&resolve(scene).regional[2]==small.regional[2],"exclude unrelated thread");
    scene.playerScene=true;
    check(resolve(scene).regional[2]!=small.regional[2],"scene wins");
    check(resolve(scene).engines[2]==Driver::automatic&&resolve(man).engines[2]==Driver::smp,"scene engine override and exit");
    auto edit=RegionEdit{};edit.target="Ref:0x7B~Example.esp";edit.side=1;edit.motion=50;edit.radius=0;
    edit.save(root,lib);
    auto group=RegionEdit{};group.target="Actor:NPC";group.motion=120;group.save(root,lib);
    load();
    auto edited=resolve(man);
    check(bone(resolve(man,42),"NPC L Breast").driver==Driver::disabled,"tuning-only edit inherits independent policy");
    RegionEdit automatic;automatic.driver=4;automatic.target="Ref:0x2A~Example.esp";
    automatic.save(root,lib);load();
    check(bone(resolve(man,42),"NPC L Breast").driver==Driver::automatic,"explicit automatic cancels inherited policy");
    automatic.remove=true;automatic.save(root,lib);load();
    check(bone(resolve(man,42),"NPC L Breast").driver==Driver::disabled,"removing local override restores import");
    auto left=bone(edited,"NPC L Breast"),right=bone(edited,"NPC R Breast");
    check(left.geometry.empty()&&!right.geometry.empty()&&left.body.response.w==.5f*right.body.response.w,"regional editor asymmetric motion and collision");
    check(bone(resolve(man,999),"NPC L Breast").body.response.w>right.body.response.w,"editor bystander");
    edit.remove=true;edit.save(root,lib);load();
    check(resolve(man).regional[0]==resolve(man,999).regional[0],"remove override restores group");
    auto copied=group;copied.source="firm.ini";
    check(!copied.generate(lib).contains("hips"),"starting preset scoped to chosen region");
    copied.zone=5;bool rejected=false;
    try{copied.generate(lib);}catch(const std::runtime_error&){rejected=true;}
    check(rejected,"incompatible regional source rejected");
    Distribution dist;dist.body=4;dist.low=40;dist.high=80;dist.unique=1;
    auto custom=group;custom.target=dist.selector();custom.gravity=130;custom.rotation=80;custom.angularDrag=145;
    custom.driver=2;custom.save(root,lib);load();
    auto unique=man;unique.unique=true;
    check(resolve(unique).regional[0]!=resolve(man).regional[0],"graphical compound filter targets");
    check(bone(resolve(unique),"NPC L Breast").driver==Driver::smp&&bone(resolve(man),"NPC L Breast").driver==Driver::automatic,
          "engine selection scoped to actor and region");
    unique.weight=.3f;
    check(resolve(unique).regional[0]==resolve(man).regional[0],"weight outside custom distribution");
    auto all=RegionEdit::existing(root);
    auto selected=std::ranges::find(all,custom.target,&RegionEdit::target);
    check(selected!=all.end(),"list custom assignment");
    auto stale=*selected;stale.remove=true;
    custom.bySize=2;custom.motion=60;custom.largeMotion=140;custom.radius=80;custom.largeRadius=120;
    custom.save(root,lib);load();
    bool refused=false;try{stale.save(root,lib);}catch(const std::runtime_error&){refused=true;}
    check(refused,"prevent a stale saved-rule deletion");
    unique.weight=.6f;unique.sizes[0]=.01f;
    auto little=bone(resolve(unique),"NPC L Breast");
    unique.sizes[0]=.99f;
    auto largeBone=bone(resolve(unique),"NPC L Breast");
    check(largeBone.geometry.front().a.w>little.geometry.front().a.w*1.4f&&
        largeBone.body.response.w>little.body.response.w*2,"editor measured motion and radius endpoints");
    all=RegionEdit::existing(root);selected=std::ranges::find(all,custom.target,&RegionEdit::target);
    check(selected!=all.end(),"find saved replacement");selected->remove=true;selected->save(root,lib);load();
    check(resolve(unique).regional[0]==resolve(man).regional[0],"remove custom assignment from manager");
    Personal per;Personal::Key key{0xff000123,123,0};
    edit.remove=false;
    per.assign(key,edit.generate(lib));
    auto layer=per.layers(key.ref,key.base);
    check(layer[0]&&!per.layers(key.ref,key.base+1)[0],"private base guard");
    auto applied=lib.bind(man,{},layer);
    auto byName=[](auto& v){return std::ranges::find(v,"NPC L Breast",&Rule::name);};
    check(byName(applied)!=applied.end()&&byName(applied)->geometry.empty(),"private layer effective");
    per.assign(key,group.generate(lib),true);
    auto preview=lib.bind(man,{},per.layers(key.ref,key.base));
    check(!byName(preview)->geometry.empty(),"temporary preview wins");
    auto record=Personal::encode(key,per.saved.at(key));
    Personal copy;
    check(copy.decode(record,[](auto id){return id+1;})&&copy.layers(key.ref+1,key.base+1)[0]&&
          !copy.preview&&copy.saved.begin()->second.text==edit.generate(lib),"co-save remapping excludes preview");
    check(!copy.decode(record,[](auto){return 0u;})&&!copy.decode("short",[](auto id){return id;}),"invalid save records rejected");
    per.assign(key,"");check(!per.layers(key.ref,key.base)[0],"remove private assignment");
    auto dir=root/"SMP";fs::create_directories(dir);
    SmpMaps maps;std::vector<std::string> notes;
    auto map=[&](std::string key,std::string ref,std::string original){
        std::ofstream(dir/(key+".krmap"))<<ref<<"\n"<<original<<"\n";
        std::ofstream(dir/(key+".xml"))<<"<system/>";
    };
    map("One","Player","SKSE\\Plugins\\Original.xml");
    map("Two","My.esp|0x7b","meshes\\Physics.xml");
    map("Three","Player","meshes\\..\\bad.xml");
    auto read=[&]{maps.read(dir,[](auto& token){return ResolvedForm{Target::reference,token.id};},notes);};
    read();
    check(maps.routes.size()==2&&notes.size()==1&&maps.routes.contains({123,"meshes\\physics.xml"}),"FSMP stable actor keys and relative paths");
    map("Dup","Player","SKSE\\Plugins\\original.xml");read();
    check(maps.routes.size()==1&&maps.routes.begin()->first.first==123,"ambiguous FSMP mapping excluded");
    puts("PASS weighted HIMBO contacts, partial mesh, shape blending, scene filters and persistent regional editor");
}
