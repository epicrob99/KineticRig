inline V rotate3(Frame m,V u){
    return vec(dot3(xyz(m.x),u),dot3(xyz(m.y),u),dot3(xyz(m.z),u));
}
inline V inverse3(Frame m,V u){
    return xyz(m.x)*u.x+xyz(m.y)*u.y+xyz(m.z)*u.z;
}
inline Q endpoint(Frame m,Q p,R factor){
    return pack(xyz(m.origin)+rotate3(m,xyz(p))*factor,p.w*factor);
}
// Minimize |r+s*u+t*v|^2 - (k+s*p+t*q)^2 on the unit square.
// Each edge and the interior have at most one isolated minimum.
inline V separate(Volume f,Volume g,V shift){
    V r=xyz(f.a)-xyz(g.a)+shift,u=xyz(f.b)-xyz(f.a),v=xyz(g.a)-xyz(g.b);
    R k=R(f.a.w)+R(g.a.w),p=R(f.b.w)-R(f.a.w),q=R(g.b.w)-R(g.a.w);
    R A=dot3(u,u)-p*p,B=dot3(u,v)-p*q,C=dot3(v,v)-q*q;
    // For equal, parallel untapered segments the relative parameter
    // spans [-1,1]. This also covers two spheres (both axes zero).
    if(p==R(0)&&q==R(0)&&u.x==-v.x&&u.y==-v.y&&u.z==-v.z){
        V d=r;
        if(A>R(0))d=d+u*cap(-dot3(r,u)/A,R(-1),R(1));
        R d2=dot3(d,d);
        if(d2>=k*k)return zero();
        R len=sqrt(d2);
        if(len<R(.00001))return vec(R(0),k,R(0));
        return d*((k-len)/len);
    }
    R D=dot3(r,u)-k*p,E=dot3(r,v)-k*q;
    R best=R(0),ss=R(0),tt=R(0);
    for(int n=0;n<9;++n){
        R s=R(n%2),t=R((n/2)%2);
        if(n==4 || n==5){if(C<=R(0))continue;t=saturate(-(E+B*s)/C);}
        if(n==6 || n==7){if(A<=R(0))continue;t=R(n%2);s=saturate(-(D+B*t)/A);}
        if(n==8){
            R det=A*C-B*B;
            if(A<=R(0)||det<=R(0))continue;
            s=(B*E-C*D)/det;t=(B*D-A*E)/det;
            if(s<R(0)||s>R(1)||t<R(0)||t>R(1))continue;
        }
        V d=r+u*s+v*t;
        R radius=k+s*p+t*q;
        R score=dot3(d,d)-radius*radius;
        if(score<best){best=score;ss=s;tt=t;}
    }
    if(best>=R(0))return zero();
    V d=r+u*ss+v*tt;
    R len=sqrt(dot3(d,d)),radius=k+ss*p+tt*q;
    if(len<R(0.00001))return vec(R(0),radius,R(0));
    return d*((radius-len)/len);
}
inline bool blocked(Q lane,int index){
    int part=(index/24)%4;
    int bits=int(part==0?lane.x:(part==1?lane.y:(part==2?lane.z:lane.w)));
    return (bits & (1<<(index%24)))!=0;
}
inline V springStep(V velocity,V position,V stiffness,V drag,R dt){
    return div3(velocity-mul3(position,stiffness)*dt,ones()+drag*dt+stiffness*(dt*dt));
}
inline bool finite3(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline bool usable(const Frame& f,Q target){
    V x=xyz(f.x),y=xyz(f.y),z=xyz(f.z);
    V cross=vec(x.y*y.z-x.z*y.y,x.z*y.x-x.x*y.z,x.x*y.y-x.y*y.x);
    return f.origin.w>.001f&&f.origin.w<1000&&finite3(xyz(target))&&finite3(xyz(f.origin))&&
        abs(dot3(x,x)-1)<.02f&&abs(dot3(y,y)-1)<.02f&&abs(dot3(z,z)-1)<.02f&&
        abs(dot3(x,y))<.02f&&abs(dot3(y,z))<.02f&&abs(dot3(z,x))<.02f&&dot3(cross,z)>.97f;
}
inline Volume transformShape(const Shape& s){
    float k=maximum(.001f,1+(s.frame.origin.w-1)*s.tag.z);
    const auto first=endpoint(s.frame,s.a,k);
    // The built-in receivers are spheres with two identical endpoints.
    Volume volume{first,std::memcmp(&s.a,&s.b,sizeof(Q))==0?first:endpoint(s.frame,s.b,k),s.tag};
    if(!finite3(xyz(volume.a))||!finite3(xyz(volume.b))||
       !std::isfinite(volume.a.w)||!std::isfinite(volume.b.w))return {};
    return volume;
}
inline R turn(const Frame& a,const Frame& b){
    return cap((dot3(xyz(a.x),xyz(b.x))+dot3(xyz(a.y),xyz(b.y))+dot3(xyz(a.z),xyz(b.z))-1)*.5f,-1,1);
}
inline bool sameBasis(const Frame& a,const Frame& b){
    return a.origin.w==b.origin.w&&std::memcmp(&a.x,&b.x,sizeof(Q))==0&&
        std::memcmp(&a.y,&b.y,sizeof(Q))==0&&std::memcmp(&a.z,&b.z,sizeof(Q))==0;
}
inline V carry(const Frame& old,const Frame& now,V v){return inverse3(now,rotate3(old,v));}
inline V limitRotation(V v,const Guards& g){
    R n=dot3(v,v);
    if(g.angleLimit>0&&n>g.angleLimit*g.angleLimit)return v*(g.angleLimit/sqrt(n));
    return v;
}
inline Pose makePose(V offset,R depth,V a){
    Pose result;result.offset=pack(offset,depth);
    // Cayley rotation keeps the output orthogonal without trigonometry.
    V t=a*R(0.5);
    R w=R(2)/(R(1)+dot3(t,t));
    result.rx=pack(vec(R(1)-w*(t.y*t.y+t.z*t.z),w*(t.x*t.y-t.z),w*(t.x*t.z+t.y)),R(0));
    result.ry=pack(vec(w*(t.x*t.y+t.z),R(1)-w*(t.x*t.x+t.z*t.z),w*(t.y*t.z-t.x)),R(0));
    result.rz=pack(vec(w*(t.x*t.z-t.y),w*(t.y*t.z+t.x),R(1)-w*(t.x*t.x+t.y*t.y)),R(0));
    return result;
}
inline Pose rejected(){return makePose(zero(),-1,zero());}
inline void recover(Scene& scene,int i,History& h,R dt){
    auto& g=scene.arena.guards;
    // Recovery runs at frame rate. Neither interpolation endpoint may
    // survive it and reintroduce the offset after the fade has finished.
    scene.cadence[int(scene.arena.jobs[i].links.z)]={};
    h.remaining=maximum(0,h.remaining-dt);
    float blend=saturate(h.remaining/maximum(.001f,g.recovery));
    blend=blend*blend*(3-2*blend);
    scene.arena.results[i]=makePose(xyz(h.safeOffset)*blend,0,limitRotation(xyz(h.safeAngle)*blend,g));
    if(h.remaining==0)h.safeOffset=h.safeAngle={};
}
// Blend offsets and Cayley vectors, never the rows of a rotation matrix.
// Both endpoints are in the last integrated parent frame.
inline Pose between(const History& h,const Cadence& c,const Body& j,const Guards& g,float t){
    V offset=xyz(c.start)+(xyz(h.safeOffset)-xyz(c.start))*t;
    V angle=xyz(c.angle)+(xyz(h.safeAngle)-xyz(c.angle))*t;
    if(g.rotate&&!sameBasis(h.basis,j.basis)){
        offset=carry(h.basis,j.basis,offset)*(h.basis.origin.w/j.basis.origin.w);
        angle=carry(h.basis,j.basis,angle);
    }
    return makePose(offset,c.depth,limitRotation(angle,g));
}
inline void simulate(Scene& scene,int i){
    const Body& j=scene.arena.jobs[i];
    // solve() validates unique slots before dispatch. Only this job can
    // access its history, including during recovery and reset.
    History& h=scene.history[int(j.links.z)];
    auto& plan=scene.arena.schedule[i];
    auto& c=scene.cadence[int(j.links.z)];
    plan.state=MotionPlan::integrated;
    V movement=xyz(j.target)-xyz(h.last);
    R dt=R(scene.arena.control.x),scale=maximum(R(0.001),R(j.basis.origin.w));
    const auto& g=scene.arena.guards;
    // The stored axes already passed usable() on a real integration.
    bool identical=h.basis.origin.w>0&&sameBasis(h.basis,j.basis);
    bool valid=identical?finite3(xyz(j.target))&&finite3(xyz(j.basis.origin)):usable(j.basis,j.target);
    if(!valid){
        h={};c={};scene.arena.results[i]=rejected();return;
    }
    R ratio=h.basis.origin.w/scale;
    bool reset=j.links.w!=h.last.w || j.target.w>0 || dot3(movement,movement)>g.travel2 ||
        ratio<.67f || ratio>1.5f || turn(h.basis,j.basis)<=g.resetCos;
    // Schedule by elapsed game time, independent of packet order and frame rate.
    // Each actor starts at a stable phase. A skipped job retains its last real
    // sample so that its next drive uses the entire displacement and interval.
    bool blend=false;
    if(plan.hz||c.hz){
        bool receiver=j.links.y>0;
        bool changed=reset||c.hz!=plan.hz||receiver!=c.receiver||h.remaining>0;
        bool still=plan.sleep&&!receiver&&!changed&&dot3(movement,movement)==0&&identical;
        bool sleeping=c.quiet>=.5f;
        if(sleeping&&still){
            plan.state=MotionPlan::asleep;
            scene.arena.results[i]=makePose(xyz(h.safeOffset),0,limitRotation(xyz(h.safeAngle),g));
            return;
        }
        if(!reset&&!sleeping)dt+=c.elapsed;
        if(changed||sleeping){
            c={};c.hz=plan.hz;c.receiver=receiver;
            c.phase=plan.phase*(1.f/256);
        }else{
            if(!still)c.quiet=0;
            float frame=scene.arena.control.x;
            c.phase+=frame*plan.hz;
            if(c.phase<.99999f){
                c.elapsed=dt;
                plan.state=MotionPlan::interpolated;
                scene.arena.results[i]=between(h,c,j,g,saturate((dt+frame)*plan.hz));
                return;
            }
            c.phase-=floor(c.phase+.00001f);
            c.elapsed=0;
            blend=frame*plan.hz<.99999f;
        }
    }
    if(reset)h={};
    else if(g.rotate&&!identical){
        auto rebase=[&](Q& q,R factor){q=pack(carry(h.basis,j.basis,xyz(q))*factor,0);};
        rebase(h.displacement,ratio);rebase(h.velocity,ratio);rebase(h.contact,ratio);
        rebase(h.angular,1);rebase(h.spin,1);
        rebase(h.safeOffset,ratio);rebase(h.safeAngle,1);
    }
    if(plan.hz){c.start=h.safeOffset;c.angle=h.safeAngle;}
    h.basis=j.basis;
    h.last=pack(xyz(j.target),j.links.w);
    if(h.remaining>0&&g.recovery>0){recover(scene,i,h,dt);return;}
    h.remaining=0;
    V x=xyz(h.displacement),speed=xyz(h.velocity);
    V angle=xyz(h.angular),spin=xyz(h.spin);
    // Drive from the change of world velocity. Constant travel should settle.
    V previous=xyz(h.drive);
    V raw=reset?zero():movement*(R(1)/maximum(dt,R(0.003)));
    // Compress only fast vertical travel before filtering. Clipping the kick
    // alone leaves a large stored drive that can rebound on the next frame.
    if(j.quality.z>0&&abs(raw.z)>R(100)){
        R excess=abs(raw.z)-R(100);
        raw.z=(raw.z<0?R(-1):R(1))*(R(100)+R(100)*excess/(R(100)+excess));
    }
    // curve.w shortens the usual 25 ms filter. drag.w optionally couples
    // the spring to parent velocity as well as acceleration.
    V drive=previous+(raw-previous)*(dt/(dt+(R(0.025)-R(j.curve.w))));
    V impulse=inverse3(j.basis,previous-drive)*(R(j.response.z)/scale);
    // Independent rotation uses its own spring displacement in the parent
    // basis. Only convert to angles after integration and before the safety cap.
    bool independent=j.angularCurve.w>0;
    if(j.drag.w>0||independent){
        V travel=inverse3(j.basis,drive)*(dt*R(j.response.z)/scale);
        if(independent){
            V kick=impulse-mul3(xyz(j.angularDrag),travel)*R(j.angularCurve.w);
            spin=spin+clamp3(kick,ones()*R(-70),ones()*R(70));
        }
        impulse=impulse-mul3(xyz(j.drag),travel)*R(j.drag.w);
    }
    speed=speed+clamp3(impulse,ones()*R(-70),ones()*R(70));
    int steps=int(ceil(dt*(j.quality.x>0?R(j.quality.x):R(180))));
    if(steps<1)steps=1;
    R stepTime=dt/R(steps);
    V gravity=inverse3(j.basis,vec(R(0),R(0),R(-1)));
    R inversion=saturate((gravity.z-R(j.gravity.y))/maximum(R(0.001),R(j.gravity.z)-R(j.gravity.y)));
    R bias=R(j.gain.w)+R(j.gravity.x)*inversion;
    for(int part=0;part<steps;++part){
        V force=xyz(j.spring)+mul3(xyz(j.curve),abs3(x));
        speed=springStep(speed+gravity*(R(j.spring.w)*stepTime),x,force,xyz(j.drag),stepTime);
        V next=x+speed*stepTime;
        x=clamp3(next,xyz(j.low),xyz(j.high));
        if(x.x!=next.x)speed.x=R(0);
        if(x.y!=next.y)speed.y=R(0);
        if(x.z!=next.z)speed.z=R(0);
        if(independent){
            V angularK=xyz(j.angular)+mul3(xyz(j.angularCurve),abs3(angle));
            spin=springStep(spin+gravity*(R(j.angular.w)*stepTime),angle,angularK,xyz(j.angularDrag),stepTime);
            V nextAngle=angle+spin*stepTime;
            angle=clamp3(nextAngle,xyz(j.rotationLow),xyz(j.rotationHigh));
            // Keep a bounded angular velocity at a travel stop. Zeroing it
            // on first touch makes a loaded joint rebound prematurely.
            spin=clamp3(spin,ones()*R(-70),ones()*R(70));
        }else{
            V source=clamp3(x,xyz(j.rotationLow),xyz(j.rotationHigh));
            V goal=mul3(xyz(j.rotX)*source.x+xyz(j.rotY)*source.y+xyz(j.rotZ)*source.z,xyz(j.twist));
            V angularK=xyz(j.angular)+mul3(xyz(j.angularCurve),abs3(angle-goal));
            spin=springStep(spin,angle-goal,angularK,xyz(j.angularDrag),stepTime);
            angle=clamp3(angle+spin*stepTime,ones()*R(-0.35),ones()*R(0.35));
        }
    }
    V spread=xyz(j.spreadX)*x.x+xyz(j.spreadY)*x.y+xyz(j.spreadZ)*x.z;
    // Project rest trim without storing it as additional spring energy.
    if(j.gravity.w!=0)spread=spread+gravity*R(j.gravity.w);
    V lag=clamp3(mul3(spread,xyz(j.gain)),xyz(j.low),xyz(j.high))*R(j.response.w)+vec(R(0),R(0),bias);
    V shift=rotate3(j.basis,lag)*scale;
    V correction=zero();
    R greatest=R(0);
    V manifold[4];R depths[4];int ids[4];
    int capacity=int(cap(R(j.quality.y),R(1),R(4))),used=0;
    const int receivers=scene.groups?int(j.links.y):0;
    for(int a=0;a<receivers;++a){
        const Volume f=transformShape(scene.arena.shapes[int(j.links.x)+a]);
        V mid=(xyz(f.a)+xyz(f.b))*R(0.5)+shift;
        R radial=maximum(R(f.a.w),R(f.b.w));
        if(radial<=R(0))continue;
        V ext=abs3(xyz(f.a)-xyz(f.b))*R(0.5)+ones()*radial;
        // All filters visit overlapping groups and sources in original order.
        for(int base=0;base<scene.groups;base+=16){
          unsigned groups=scene.filter(scene.clusters[base/16],mid.x,mid.y,mid.z,ext.x,ext.y,ext.z);
          while(groups){
            int scan=base+std::countr_zero(groups);
            groups&=groups-1;
            const auto& box=scene.bounds[scan];
            unsigned candidates=scene.filter(box,mid.x,mid.y,mid.z,ext.x,ext.y,ext.z);
            while(candidates){
              int b=16*scan+std::countr_zero(candidates);
              candidates&=candidates-1;
              const Volume& g=scene.arena.volumes[b];
              V distance=abs3(mid-(xyz(g.a)+xyz(g.b))*R(0.5))-ext-abs3(xyz(g.a)-xyz(g.b))*R(0.5);
              R bound=maximum(R(g.a.w),R(g.b.w));
              if(bound<=R(0)||distance.x>bound||distance.y>bound||distance.z>bound)continue;
              if(g.tag.x==f.tag.x && g.tag.y==f.tag.y)continue;
              int label=int(g.tag.w);
              if(label>=0&&label<192){
                  if(blocked(j.ignoreAny[label/96],label))continue;
                  if(g.tag.x==f.tag.x && blocked(j.ignoreSelf[label/96],label))continue;
              }
              V delta=separate(f,g,shift);
              R depth=dot3(delta,delta);
              if(depth<=R(0))continue;
              int identifier=a*SHAPES+b;
              int rank=0;
              while(rank<used&&(depths[rank]>depth||(depths[rank]==depth&&ids[rank]<identifier)))++rank;
              if(rank>=capacity)continue;
              if(used<capacity)++used;
              for(int k=used-1;k>rank;--k){
                  depths[k]=depths[k-1];ids[k]=ids[k-1];manifold[k]=manifold[k-1];
              }
              depths[rank]=depth;ids[rank]=identifier;manifold[rank]=delta;
            }
          }
        }
    }
    // Project simultaneous contact half-spaces. Opposing pushes balance
    // rather than alternating with source insertion order.
    if(used>0){
        greatest=depths[0];
        if(used==1)correction=manifold[0];
        else for(int iter=0;iter<12;++iter){
            V residual=zero();int count=0;
            for(int k=0;k<used;++k){
                R gap=R(1)-dot3(correction,manifold[k])/maximum(depths[k],R(.00000001));
                if(gap>R(0)){residual=residual+manifold[k]*gap;++count;}
            }
            if(count==0)break;
            if(dot3(residual,residual)<R(.000000001))break;
            correction=correction+residual*(R(1)/R(count));
        }
    }
    V push=zero();
    if(greatest>R(0)&&j.tune.x>0){
        V local=inverse3(j.basis,correction)*(R(j.tune.x)*(R(1)-R(j.response.x))/scale);
        push=clamp3(local,xyz(j.pushLow),xyz(j.pushHigh));
        push=push+(clamp3(lag+push,xyz(j.low),xyz(j.high))-lag-push)*R(j.response.y);
    }
    V old=xyz(h.contact);
    R follow=dt*R(j.tune.y);
    push=old+(push-old)*(follow>=R(2)?R(1):follow/(R(1)+follow));
    h.drive=pack(drive,R(0));
    speed=speed*(R(1)-saturate(R(j.tune.z)*dt*R(60))*(greatest>R(0)?R(1):R(0)));
    h.velocity=pack(speed,R(0));h.displacement=pack(x,R(0));
    h.angular=pack(angle,R(0));h.spin=pack(spin,R(0));h.contact=pack(push,R(0));
    if(independent){
        V u=angle+gravity*R(j.angularDrag.w);
        V driveAngle=xyz(j.rotX)*u.x+xyz(j.rotY)*u.y+xyz(j.rotZ)*u.z;
        angle=mul3(driveAngle,xyz(j.twist))*saturate(R(j.response.w));
    }
    V a=angle*R(j.response.w)+mul3(vec(push.z,push.x,push.y),xyz(j.twist))*R(j.twist.w);
    V delta=lag+push;
    bool broken=!finite3(delta)||!finite3(a)||!finite3(speed)||!finite3(spin)||!std::isfinite(greatest);
    // Extreme excursions indicate a bad pose even with finite coordinates.
    R limit=j.quality.z>0?R(6):R(24);
    if(broken||dot3(delta,delta)>=R(9801)||(g.recovery>0&&dot3(delta,delta)>limit*limit)){
        h.remaining=g.recovery;
        h.velocity=h.displacement=h.angular=h.spin=h.contact=h.drive={};
    }
    if(h.remaining>0){
        recover(scene,i,h,dt);return;
    }
    if(broken||dot3(delta,delta)>=R(9801)){delta=a=zero();greatest=0;}
    a=limitRotation(a,g);
    h.safeOffset=pack(delta,0);h.safeAngle=pack(a,0);
    if(plan.hz){
        c.depth=sqrt(greatest);
        if(plan.sleep&&!c.receiver&&dot3(movement,movement)==0&&
           dot3(speed,speed)+dot3(spin,spin)+dot3(drive,drive)+dot3(push,push)<1e-8f&&
           dot3(delta-xyz(c.start),delta-xyz(c.start))+dot3(a-xyz(c.angle),a-xyz(c.angle))<1e-10f)
            c.quiet+=dt;
        else c.quiet=0;
        if(!blend){c.start=h.safeOffset;c.angle=h.safeAngle;}
        else{
            scene.arena.results[i]=between(h,c,j,g,scene.arena.control.x*plan.hz);
            return;
        }
    }
    scene.arena.results[i]=makePose(delta,sqrt(greatest),a);
}

// Each disjoint three-node chain has one writer. XPBD projects relative
// secondary displacements in world space, preserving the animation's rest pose.
inline void constrain(Scene& scene,int i){
    if(i>=int(scene.arena.control.y))return;
    Q spec=scene.arena.jobs[i].chain;
    if(spec.z<=0)return;
    int ids[3];ids[0]=i;ids[1]=int(spec.x);ids[2]=int(spec.y);
    if(ids[1]<=i||ids[2]<=ids[1]||ids[2]>=int(scene.arena.control.y))return;
    for(int k:ids)if(scene.arena.results[k].offset.w<0)return;
    V x[3];R lambda[2];lambda[0]=R(0);lambda[1]=R(0);
    R dt=maximum(R(.002),R(scene.arena.control.x));
    R alpha=R(spec.w)/(dt*dt);
    for(int k=0;k<3;++k){
        Frame f=scene.arena.jobs[ids[k]].basis;
        x[k]=rotate3(f,xyz(scene.arena.results[ids[k]].offset))*R(f.origin.w);
    }
    for(int iter=0;iter<4;++iter)for(int k=0;k<2;++k){
        V d=x[k+1]-x[k];
        R len=sqrt(dot3(d,d));
        if(len<R(.000001))continue;
        R dl=(len-R(spec.z)-alpha*lambda[k])/(R(2)+alpha);
        dl=maximum(dl,-lambda[k]);lambda[k]+=dl;
        V change=d*(dl/len);
        x[k]=x[k]+change;x[k+1]=x[k+1]-change;
    }
    for(int k=0;k<3;++k){
        int idx=ids[k];Frame f=scene.arena.jobs[idx].basis;
        V offset=inverse3(f,x[k])*(R(1)/maximum(R(.001),R(f.origin.w)));
        scene.arena.results[idx].offset=pack(offset,R(scene.arena.results[idx].offset.w));
    }
}
