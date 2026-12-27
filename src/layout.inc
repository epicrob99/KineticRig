#define BONES 8192
#define SHAPES 16384
struct Frame { Q origin; Q x; Q y; Q z; };
struct Body {
    Frame basis;
    Q target;
    Q chain;
    Q quality;
    Q links; // Keep the entire per-frame job header in the first 128 bytes.
    Q spring;
    Q curve;
    Q drag;
    Q gain;
    Q twist;
    Q low;
    Q high;
    Q pushLow;
    Q pushHigh;
    Q tune;
    Q angular;
    Q angularDrag;
    Q angularCurve;
    Q rotationLow;
    Q rotationHigh;
    Q gravity;
    Q response;
    Q spreadX;
    Q spreadY;
    Q spreadZ;
    Q rotX;
    Q rotY;
    Q rotZ;
    Q ignoreAny[2];
    Q ignoreSelf[2];
};
struct Shape { Frame frame; Q a; Q b; Q tag; };
struct Volume { Q a; Q b; Q tag; };
struct History {
    Q last,displacement,velocity,angular,spin,contact,drive;
    Frame basis;
    Q safeOffset,safeAngle;
    float remaining=0;
};
struct SafetySettings {
    int rotate=1,length=12,rotation=12,resetAngle=75,distance=32,recovery=100,asyncAngle=30;
    struct Entry {const char* key; const char* label; int SafetySettings::*field; int maximum;};
    static constexpr Entry entries[]={
        {"RotateHistory","Rotate physics history",&SafetySettings::rotate,1},
        {"LengthTolerancePercent","Chest length tolerance (%)",&SafetySettings::length,60},
        {"MaxRotationDegrees","Maximum added rotation (degrees)",&SafetySettings::rotation,60},
        {"ResetRotationDegrees","Reset on turn (degrees)",&SafetySettings::resetAngle,180},
        {"ResetDistance","Reset on movement (units)",&SafetySettings::distance,64},
        {"RecoveryMs","Distortion recovery (ms)",&SafetySettings::recovery,1000},
        {"AsyncRotationDegrees","Reject delayed turn (degrees)",&SafetySettings::asyncAngle,180}
    };
};
// Compile angles once per settings change, outside the per-bone loops.
struct Guards {
    bool rotate;
    float tolerance,angleLimit,traceLimit,resetCos,travel2,recovery,asyncCos;
    static float threshold(int deg){return deg?std::cos(deg*.01745329252f):-2.f;}
    explicit Guards(SafetySettings s={}):rotate(s.rotate!=0),tolerance(.01f*s.length),
        angleLimit(2*std::tan(.00872664626f*s.rotation)),traceLimit(s.rotation?1+2*threshold(s.rotation):-1),resetCos(threshold(s.resetAngle)),
        travel2(s.distance?float(s.distance*s.distance):4096.f),recovery(.001f*s.recovery),
        asyncCos(threshold(s.asyncAngle)){}
};
struct Pose { Q offset; Q rx; Q ry; Q rz; };
struct RegionalDefaults {
    static constexpr std::array<const char*,6> names{"Breast","Butt","Abdomen","Thighs","Calves","SOSTNG"};
    std::array<int,names.size()> jiggle{100,100,100,100,100,100};
    std::array<int,names.size()> gravity{-1,-1,-1,-1,-1,-1};
    bool operator==(const RegionalDefaults&) const=default;
    static int index(std::string_view profile){
        if(profile.starts_with("chest."))return 0;
        if(profile=="hips")return 1;
        if(profile=="abdomen")return 2;
        if(profile=="legs.thigh")return 3;
        if(profile=="legs.calf")return 4;
        if(profile.starts_with("addon."))return 5;
        return -1;
    }
    void tune(Body& b,int region)const{
        if(region<0||region>=int(names.size()))return;
        // Drive the spring, leaving contacts and its rest position independent.
        b.response.z*=jiggle[region]*.01f;
        if(gravity[region]<0)return;
        float factor=gravity[region]*.01f;
        if(!b.spring.w&&!b.angular.w&&!b.gravity.w&&!b.angularDrag.w&&!b.gain.w){
            // A percentage of zero would make the leg controls do nothing.
            constexpr float drop[]={.45f,.35f,.30f,.18f,.10f,.025f};
            float distance=std::min(drop[region]*factor,std::max(0.f,-b.low.z));
            b.spring.w=distance*(b.spring.z+b.curve.z*distance);
        }else{
            b.spring.w*=factor;b.angular.w*=factor;b.gravity.w*=factor;
            b.angularDrag.w*=factor;b.gain.w*=factor;
        }
        b.gravity.x*=factor;
    }
};
// Absolute settings per actor. A snapshot replaces the global scales once.
struct SliderSettings {
    RegionalDefaults regions;
    int motion=100,damping=100,contact=100;
    bool operator==(const SliderSettings&) const=default;
    template<class Visit> void fields(Visit visit){
        visit("BreastMotion",motion,0,150);
        visit("BreastDamping",damping,50,250);
        visit("ContactStrength",contact,0,150);
        for(size_t i=0;i<RegionalDefaults::names.size();++i){
            std::string stem=RegionalDefaults::names[i];
            visit(stem+"Jiggle",regions.jiggle[i],0,200);
            visit(stem+"Gravity",regions.gravity[i],-1,200);
        }
    }
    Q scales()const{return {motion*.01f,contact*.01f,damping*.01f,0};}
};
// Zero rate means full rate. Output state belongs to the completed packet.
struct MotionPlan {
    enum State : uint8_t { integrated, interpolated, asleep };
    uint8_t hz=0,phase=0;
    bool sleep=false;
    State state=integrated;
};
struct Arena {
    MotionPlan schedule[BONES]{};
    Q control;
    Guards guards;
    bool chains=false;
    // Created by solve while checking links. Zero means absent, else job index + 1.
    std::array<uint16_t,BONES> bySlot{};
    Body jobs[BONES];
    Shape shapes[SHAPES];
    Volume volumes[SHAPES];
    Pose results[BONES];
    // Each packet owns its cache. A new binding always gets a new generation.
    // Only the coefficients survive reuse. Animation, geometry spans, LOD,
    // chain membership and inherited motion are supplied on every capture.
    Q tuning{};
    int reusable=0;
    RegionalDefaults regions;
    std::optional<SliderSettings> preview;
    void beginCapture(float motion,float contact,float damping,const RegionalDefaults& values={},
                      const std::optional<SliderSettings>& player={}){
        bool samePreview=preview==player;
        preview=player;
        reusable=(samePreview&&motion==tuning.x&&contact==tuning.y&&damping==tuning.z&&regions==values)?int(control.y):0;
        regions=values;
        tuning={motion,contact,damping,0};
        control.y=0; // Never reuse entries beyond the next completed capture.
    }
    Body& stage(int index,const Body& rule,Q links,Q quality,Q chain={},int region=-1,const SliderSettings* custom=nullptr){
        schedule[index]={};
        Body& j=jobs[index];
        if(index>=reusable||links.w==0||j.links.w!=links.w||j.links.z!=links.z){
            j=rule;
            auto scale=custom?custom->scales():tuning;
            (custom?custom->regions:regions).tune(j,region);
            if(quality.z>0){
                j.response.w*=scale.x;
                for(auto* v:{&j.drag,&j.angularDrag}){
                    v->x*=scale.z;v->y*=scale.z;v->z*=scale.z;
                }
            }
            j.tune.x*=scale.y;
        }
        j.quality=quality;j.chain=chain;j.links=links;
        return j;
    }
};
