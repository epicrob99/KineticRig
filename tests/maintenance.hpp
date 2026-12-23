void importedRecoveryChecks(){
    namespace m=kr::maintenance;
    using namespace std::chrono_literals;
    Installation install;auto root=install.root/"KineticRig",input=root/"Import"/"NBCPP";
    fs::rename(install.root/"KineticRig.ini",root/"Defaults.ini");
    fs::create_directories(input);fs::create_directories(root/"Migration");
    fs::copy_file("migration/Stock.txt",root/"Migration"/"Stock.txt");
    std::ofstream(input/"Reset.ini")<<
        "[Reset]\nAutoEnabled=true\nHotkey=22\n[Event.SceneEnd]\nOn=true\nWho=Involved\nDelay=8.5\nWhat=Both\n"
        "[Event.EquipBody]\nOn=1\nWho=Involved\nDelay=0.25\nWhat=CBPC\n"
        "[Event.SaveLoad]\nOn=true\nWho=PlayerFollowers\nDelay=7\nWhat=SMP\n"
        "[Guard]\nBlowout=true\nBlowoutDistance=65\nJitter=true\nJitterCount=3\nJitterAmount=1.25\nStuck=true\n"
        "StuckDistance=9\nStuckSeconds=2\nWhat=CBPC\nFollowers=false\n"
        "[Safety]\nMaxRounds=2\nPauseMinutes=2.5\nMinSecondsPerCharacter=10\nWindowSeconds=90\n";
    auto plan=migration::scan(input);
    FileBrowser browser;browser.transferring=true;browser.plan=std::make_shared<migration::Plan>(plan);
    MenuPage ui{};ui.print=[](const char*,const char*){};ui.sameLine=[](float,float){};
    ui.small=[](const char* label){return std::string_view(label)=="Import reset rules only";};
    browser.draw(ui,root);
    check(browser.waiting&&browser.request.transfer==Transfer::recovery&&browser.request.plan,"separate reset import action");
    check(!plan.recovery.empty()&&!plan.recovery.contains("Enabled")&&!plan.recovery.contains("Hotkey"),"no legacy hotkey or master switch");
    auto name=migration::publishRecovery(root,plan);
    check(name=="Reset-001.ini"&&migration::publishRecovery(root,plan)=="Reset-002.ini","preserve earlier schedule");
    std::ofstream(root/"User.ini")<<"[Import]\nRecoveryRules="<<name<<"\n[AutoReset]\nLoad=4, Player, KR\n";
    Library lib;lib.load(install.root);
    auto cfg=lib.upkeep;
    check(lib.warnings.empty()&&!cfg.automatic&&cfg.shortcuts.keys[m::player]==m::Chord{3,117}&&
        cfg.rules[m::sceneEnd].delay==8.5f&&cfg.rules[m::sceneEnd].scope==m::target&&cfg.rules[m::outfit].engine==m::native&&
        cfg.rules[m::load].delay==4&&cfg.rules[m::cell].delay<0&&cfg.monitor.jitter==1.25f&&cfg.monitor.blowout==65&&
        cfg.limits.count==2&&cfg.limits.pause==2.5f&&cfg.limits.gap==10,"import opt-in, exact delays, guard, limits and personal precedence");
    cfg.automatic=true;
    m::Schedule schedule;
    struct Member {int thread;m::Time answered;};
    auto at=m::Time{}+10s;
    std::map<unsigned,Member> members{{8,{3,at-1s}},{9,{2,at}},{10,{3,at-5s}}};
    m::SceneReset exit{m::sceneEnd,3,at};
    exit.collect(schedule,cfg,members,at);
    check(schedule.jobs.size()==1&&schedule.jobs.contains({8,m::sceneEnd}),"scene exit uses fresh members of the right thread");
    check(schedule.jobs.at({8,m::sceneEnd}).due==at+8500ms,"exact fractional scene delay");
    cfg.rules[m::sceneStart]=m::Rule::read("0 involved kr");
    m::SceneReset start{m::sceneStart,3,at};
    start.collect(schedule,cfg,members,at);
    check(schedule.jobs.size()==1,"stale pre-start reply ignored");
    members[8].answered=at+1s;start.collect(schedule,cfg,members,at+1s);
    check(schedule.jobs.size()==2&&schedule.jobs.contains({8,m::sceneStart}),"new membership resolves involved scope");
    schedule.jobs.clear();start.collect(schedule,cfg,members,at+2s);
    check(schedule.jobs.empty(),"scene event delivered once");
    int applied=0,paused=0;
    for(int t:{0,9,10,20,80,171}){
        schedule.queue(cfg,m::outfit,8,false,false,at+std::chrono::seconds(t));
        schedule.run(at+std::chrono::seconds(t)+250ms,[](auto){return true;},
            [&](auto,unsigned){++applied;return true;},[&](auto){++paused;},cfg.limits);
    }
    check(applied==3&&paused==1,"imported rate limits and pause expiry");
    m::Monitor monitor;
    auto sample=[&](int ms,float x,bool still=true){return monitor.sample(cfg.monitor,at+std::chrono::milliseconds(ms),{x,0,0},still);};
    check(sample(0,70)==m::Fault::none&&sample(250,70)==m::Fault::blowout,"two consecutive extreme samples");
    for(int i=0;i<=8;++i)check(sample(500+i*250,i%2?2.f:-2.f,false)==m::Fault::none,"ignore movement jitter");
    sample(2750,0);sample(3000,2);sample(3250,-2);sample(3500,2);
    check(sample(3750,-2)==m::Fault::jitter,"repeated reversals");
    for(int i=0;i<8;++i)check(sample(4000+i*250,11)==m::Fault::none,"wait for sustained offset");
    check(sample(6000,11)==m::Fault::stuck&&sample(6250,NAN)==m::Fault::invalid,"stuck and nonfinite recovery");
    check(!cfg.readRecovery(plan.recovery+"[Hotkeys]\nEnabled=0\n")&&cfg.shortcuts.enabled,"recovery files cannot change shortcuts");
    std::ofstream(root/"User.ini")<<"[Import]\nRecoveryRules=../Defaults.ini\n[AutoReset]\nEnabled=1\n";
    lib.load(install.root);
    check(!lib.warnings.empty()&&!lib.upkeep.automatic,"invalid selection suspends automatic resets");
    std::ofstream(input/"Reset.ini",std::ios::app)<<"MaxRounds=0\n";
    check(migration::scan(input).recovery.empty(),"unsafe limits do not partially activate");
    puts("PASS NBCPP recovery, personal precedence, fractional scheduling, OStim participant isolation and guard checks");
}
void maintenanceChecks(){
    importedRecoveryChecks();
    namespace m=kr::maintenance;
    m::DirectStart boot;
    check(!boot.ready(false,false,false,true)&&!boot.ready(true,false,false,false),"no HUD or missing cell");
    check(!boot.ready(true,false,false,true)&&!boot.ready(true,true,false,true)&&
          !boot.ready(true,false,false,true)&&!boot.ready(true,false,true,true),"pause and loading interrupt direct start");
    check(!boot.ready(true,false,false,true)&&boot.ready(true,false,false,true),"two consecutive live HUD samples");
    using namespace std::chrono_literals;
    Installation install;auto root=install.root/"KineticRig";
    fs::rename(install.root/"KineticRig.ini",root/"Defaults.ini");
    Library lib;lib.load(install.root);
    check(lib.warnings.empty(),"clean defaults");
    for(auto& k:lib.upkeep.shortcuts.keys)check(k.key!=0,"all stock shortcuts bound");
    check(!lib.upkeep.automatic&&lib.upkeep.rules[m::load].delay==5,"opt-in reset defaults");
    ShapeScale scale{10,60,80,40};
    check(scale.map(0)==0&&scale.map(1)==1&&std::abs(scale.map(.6f)-.5f)<.001f&&
          std::abs(scale.map(.7f)-.75f)<.001f&&std::abs(scale.map(-1)-.4f)<.001f,"calibration knots");
    std::ofstream(root/"User.ini")<<"[Shape]\nBreastsSmall=10\nBreastsMedium=60\nBreastsLarge=80\nBreastsFallback=40\nLegsRadius=120\nAlwaysMeasure=1\n";
    lib.load(install.root);
    check(lib.alwaysMeasure&&lib.calibration[0]==scale&&lib.calibration[3].radius==120,"shape settings");
    std::ofstream(root/"User.ini")<<"[Shape]\nBreastsSmall=90\n";
    lib.load(install.root);
    check(!lib.warnings.empty()&&lib.calibration[0]==ShapeScale{},"invalid thresholds reset");
    for(auto bad:{"Ctrl F6","Shift Alt","Shift Shift F5","Ctrl Alt F25","Shift Ctrl 32","Ctrl Alt 0xA0","Ctrl Alt 1 2","Ctrl Alt 0x01","Ctrl Alt space"})
        check(!m::Chord::parse(bad).key,"reject invalid shortcut "+std::string(bad));
    check(m::Chord::parse("sHiFt ALT Num+")==m::Chord{6,107}&&m::Chord::parse("Ctrl Shift Num5")==m::Chord{3,101}&&
        m::Chord::parse("Alt Ctrl F24")==m::Chord{5,135}&&m::Chord::parse("Shift Alt 0x74")==m::Chord{6,116},"Profiler-style keys");
    m::Keyboard k;std::set<int> down;
    auto poll=[&](bool focused=true){return k.poll(lib.upkeep.shortcuts,focused,[&](int key){return down.contains(key);});};
    check(!poll(),"arm");down={16,17,117};
    check(poll()==m::player&&!poll()&&!poll(false)&&!poll(),"debounce and refocus");
    down.clear();poll();down={16,17,18,117};
    check(!poll(),"exact modifiers");down.erase(18);check(!poll(),"no modifier-release trigger");
    std::ofstream(root/"User.ini")<<"[Hotkeys]\nResetPlayer=Ctrl Alt F7\nSelfTest=0\n[AutoReset]\nEnabled=1\nLoad=2, Followers, KR\n";
    lib.load(install.root);
    auto& cfg=lib.upkeep;
    check(lib.warnings.size()==2&&!cfg.shortcuts.keys[m::player].key&&!cfg.shortcuts.keys[m::nearby].key&&
        !cfg.shortcuts.keys[m::diagnose].key&&cfg.shortcuts.keys[m::inspect].key,"duplicates disable both only");
    m::Schedule schedule;
    auto queue=[&](int sec){schedule.queue(cfg,m::load,8,false,true,m::Time{}+std::chrono::seconds(sec));};
    schedule.queue(cfg,m::load,9,false,false,{});check(schedule.jobs.empty(),"follower scope");
    int calls=0,warns=0;
    auto run=[&](int sec,bool available=true){
        schedule.run(m::Time{}+std::chrono::seconds(sec),[&](auto){return available;},[&](auto id,unsigned engines){
            check(id==8&&engines==m::native,"scope and engine");++calls;return true;},[&](auto){++warns;});
    };
    queue(0);run(1);run(2,false);check(!calls,"wait for swap");run(3);
    queue(4);run(6);check(calls==1,"cooldown");
    for(int t:{23,46,69,92}){queue(t);run(t+2);}
    check(calls==3&&warns==1,"automatic reset storm protection");
    queue(680);run(682);check(calls==4,"cooldown recovery");
    auto guardCfg=cfg;guardCfg.rules[m::guard]=m::Rule::read("2 nearby kr");
    for(int t:{710,711,712})schedule.queue(guardCfg,m::guard,8,false,false,m::Time{}+std::chrono::seconds(t));
    run(712);check(calls==5,"persistent guard samples cannot defer a delayed reset");
    namespace b=kr::snapshots;
    fs::create_directories(root/"Presets/Custom");
    auto file=root/"Presets/Custom/Demo.ini";
    std::ofstream(file)<<"saved";
    auto stamp=b::save(root);
    check(b::list(root)==std::vector{stamp},"backup picker");
    check(!b::save(root,true).empty()&&b::save(root,true).empty(),"skip identical automatic snapshots");
    auto p=b::preview(root,stamp);check(p.after.size()==2,"exclude shipped files");
    auto fails=[](auto fn){try{fn();}catch(...){return true;}return false;};
    std::ofstream(file)<<"changed";
    check(fails([&]{b::restore(root,p);}),"reject changed live files");
    p=b::preview(root,stamp);
    check(p.summary().contains("1 to replace"),"preview");
    auto recovery=b::restore(root,p);
    check(b::preview(root,recovery).after==p.before&&b::preview(root,stamp).before==p.after,"restore and safety copy");
    check(fails([&]{b::preview(root,"../"+stamp);}),"reject backup traversal");
    std::ofstream(root/"Backups/Profiles"/stamp)<<R"({"format":"KineticRig/1","files":{"Presets/Custom/../../Defaults.ini":"bad"}})";
    check(fails([&]{b::preview(root,stamp);}),"reject payload traversal");
    std::string xml=R"(<system>
      <bone-default><mass>2</mass><linearDamping>0.55</linearDamping></bone-default>
      <bone name="NPC L Breast"/><bone name="NPC R Butt"/><bone name="Anchor"><mass>0</mass></bone>
      <generic-constraint-default><linearStiffness x="4" y="2" z="1"/></generic-constraint-default>
      <generic-constraint bodyA="NPC L Breast" bodyB="NPC Spine"><angularLowerLimit x="-1" y="0" z="1"/></generic-constraint>
      </system>)";
    lab::Settings settings;settings[0]={180,75,150,50,200,false};
    auto edited=lab::edit(xml,settings);
    check(edited.changes==5&&edited.dynamic.size()==2&&edited.xml.contains("<mass>3.6</mass>")&&
        edited.xml.contains("x=\"8\"")&&edited.xml.contains("x=\"-0.5\"")&&
        edited.xml.contains("<linearDamping>0.7</linearDamping>"),"live XML inherited properties");
    auto dest=lab::publish(root,edited);
    auto user=root/"SMP"/"Test.krlab";
    lab::save(user,settings);check(lab::load(user)==settings,"saved live SMP choices");
    check(lab::read(root/"SMP"/"Live"/fs::path(dest).filename()).dynamic==edited.dynamic,"live XML roundtrip");
    settings[0].freeze=true;
    check(lab::edit(xml,settings).dynamic==std::set<std::string>{"npc r butt"},"static mass never claimed");
    check(fails([&]{lab::edit("<!DOCTYPE test><system/>",settings);}),"block external XML declarations");
    puts("PASS native FSMP editor, constraints, anchors and ownership");
    puts("PASS shortcuts, automatic recovery, scoped backups and previewed restore");
}
