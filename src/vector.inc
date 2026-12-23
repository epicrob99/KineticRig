inline R dot3(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V xyz(Q a){return vec(R(a.x),R(a.y),R(a.z));}
inline V ones(){return vec(R(1),R(1),R(1));}
inline V zero(){return vec(R(0),R(0),R(0));}
inline V mul3(V a,V b){return vec(a.x*b.x,a.y*b.y,a.z*b.z);}
inline V div3(V a,V b){return vec(a.x/b.x,a.y/b.y,a.z/b.z);}
inline R maximum(R a,R b){return a>b?a:b;}
inline R cap(R a,R b,R d){return a<b?b:(a>d?d:a);}
inline R saturate(R a){return cap(a,R(0),R(1));}
inline V clamp3(V a,V b,V d){return vec(cap(a.x,b.x,d.x),cap(a.y,b.y,d.y),cap(a.z,b.z,d.z));}
inline V abs3(V a){return vec(abs(a.x),abs(a.y),abs(a.z));}
