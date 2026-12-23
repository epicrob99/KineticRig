void regionalRuntime(){
    check(compat::canPreviewGT(true,false,true,false,7)&&compat::canPreviewGT(false,true,true,false,8)&&
          !compat::canPreviewGT(false,false,true,false,8)&&!compat::canPreviewGT(true,true,true,true,8)&&
          !compat::canPreviewGT(true,true,false,false,8)&&!compat::canPreviewGT(false,true,true,false,0xff000008),"GT preview scope");
    Installation install;
    auto root=install.root/"KineticRig";
    Library lib;lib.load(install.root);
    auto none=[](auto){return false;};
    ActorInfo man{false,false,.5f,0,"NordRace",{},"himbo"};
    check(bodyMesh("HIMBO - Body HP",11712)=="himbo","HIMBO detection");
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
    auto plan=migration::scan(input);
    check(plan.rows==3,"scene and measured endpoints");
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
    small.sizes[2]=0;big.sizes[2]=1;small.sizes[3]=0;big.sizes[3]=1;
    check(bone(small,"NPC Belly").body.response.w<bone(big,"NPC Belly").body.response.w,"body blend changes independent of actor weight");
    check(bone(small,"NPC L FrontThigh").body.response.w<bone(big,"NPC L FrontThigh").body.response.w,"leg size blend");
    auto scene=man;scene.inScene=true;
    check(rules.scenes&&resolve(scene).regional[2]==small.regional[2],"exclude unrelated thread");
    scene.playerScene=true;
    check(resolve(scene).regional[2]!=small.regional[2],"scene wins");
    auto edit=RegionEdit{};edit.target="Ref:0x7B~Example.esp";edit.side=1;edit.motion=50;edit.radius=0;
    edit.save(root,lib);
    auto group=RegionEdit{};group.target="Actor:NPC";group.motion=120;group.save(root,lib);
    load();
    auto edited=resolve(man);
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
