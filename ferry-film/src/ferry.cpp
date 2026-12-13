// The Last Ferry. 12 seconds at 24 fps.
// Adapted from C++ 3D Styles #503 "Wet streets at night" (MIT): a second camera
// below the ground renders the mirrored world, and the wet surface samples it
// through its local slope, spread vertically in proportion to roughness.
// Units are metres. y is up, z runs away from the lens, colours are linear.
// Usage: ferry WIDTH HEIGHT FIRST COUNT  -> packed RGB24 frames on stdout.
#include "film.hpp"
#include <cstring>

constexpr V amber{1,.62,.24}, sodium{1,.48,.14}, warm{1,.64,.32}, white{.86,.93,1}, red{1,.035,.02}, green{.06,1,.48}, cool{.5,.72,1};
constexpr float FPS=24, eyeY=.09f, horiz=.45f, lens=2.0f, edgeZ=18.f, seaY=-.6f, focusZ=6.f;

// ---------------- Story clock ----------------
// 0.0-6.8  ferry recedes, stern windows toward us, and rounds out of sight
// 3.4-6.1  a bicycle wheel coasts in from the right through the puddle and stops
// 6.1-8.4  hold: the ripples die, the water becomes glass, the horizon is empty
// 8.4-12   the lights come back, bow on: red and green sidelights together
constexpr float wheelZ=6.f, R=.336f, xStop=-.27f, xStart=2.1f, tIn=3.4f, tStop=6.1f;

float wheelX(float t){
 float p=sat((t-tIn)/(tStop-tIn));
 float x=xStop+(xStart-xStop)*sq(1-p);
 float a=t-tStop;
 if(a>0)x+=.010f*sinf(a*7.f)*expf(-a*3.4f); // the bike settles back on its tyre
 return x;
}
float wheelSpeed(float t){return (wheelX(t+.005f)-wheelX(t-.005f))/.01f;}

struct Light{V p,c;float sig;};

// A lit rectangle facing the lens (window or lamp), and a dark hull block.
struct Glow{V c;float hw,hh;V L;};
struct Hull{V c,e;};
struct Ship{vector<Glow> g;vector<Hull> h;};

Ship ferry(float t){
 Ship s;RNG rnd{77};
 // Departure: stern toward us, drifting right as she clears the harbour, then gone round the point.
 float out=1-S(6.6f,7.2f,t);
 if(out>0){
  float z=50+14*t+2.3f*t*t, x=3+1.2f*t+.9f*t*t;
  s.h.push_back({{x,1.2f,z+16},{5.6f,1.8f,16}});           // hull
  s.h.push_back({{x,4.4f,z+14},{4.3f,1.4f,11}});           // saloon deck
  s.h.push_back({{x,6.6f,z+10},{2.4f,.8f,4}});             // wheelhouse
  for(int i=0;i<9;i++){float on=rnd()<.82f?1:.15f;s.g.push_back({{x-4.f+i*1.f,2.15f,z-.05f},.36f,.32f,warm*(2.4f*on*rnd(.7f,1.1f)*out)});}
  for(int i=0;i<7;i++){float on=rnd()<.9f?1:.2f;s.g.push_back({{x-3.f+i*1.f,4.5f,z+2.95f},.38f,.45f,warm*(2.0f*on*rnd(.6f,1.f)*out)});}
  s.g.push_back({{x,3.35f,z-.06f},.13f,.13f,white*(140*out)});      // stern light
  s.g.push_back({{x+.3f,8.4f,z+24},.12f,.12f,white*(110*out)});      // masthead, far end
  s.g.push_back({{x-5.2f,3.3f,z+1},.25f,.08f,amber*(30*out)});      // deck lamps
  s.g.push_back({{x+5.2f,3.3f,z+1},.25f,.08f,amber*(30*out)});
 }
 // Return: she has turned round. Bow on, so both sidelights show at once.
 float in=S(8.4f,10.0f,t);
 if(in>0){
  float u=sat((t-8.4f)/3.6f);
  float z=430-190*(1-sq(1-u)), x=-.040f*z;
  RNG q{91};
  s.h.push_back({{x,1.2f,z+16},{5.6f,1.8f,16}});
  s.h.push_back({{x,4.4f,z+18},{4.3f,1.4f,11}});
  s.h.push_back({{x,6.6f,z+12},{2.4f,.8f,4}});
  s.g.push_back({{x,9.4f,z+20},.14f,.14f,white*(150*in)});          // aft masthead, higher
  s.g.push_back({{x,7.9f,z+7.9f},.14f,.14f,white*(150*in)});        // forward masthead
  s.g.push_back({{x-4.4f,5.4f,z+9},.16f,.16f,green*(260*in)});      // starboard: our left
  s.g.push_back({{x+4.4f,5.4f,z+9},.16f,.16f,red*(260*in)});        // port: our right
  for(int i=0;i<5;i++)s.g.push_back({{x-1.6f+i*.8f,6.7f,z+7.95f},.3f,.25f,warm*(1.6f*in*q(.6f,1.f))});
  for(int i=0;i<7;i++)s.g.push_back({{x-3.f+i*1.f,4.5f,z+6.95f},.36f,.4f,warm*(1.8f*in*q(.6f,1.1f))});
 }
 return s;
}
void shore(float t,vector<Light>&L){
 RNG rnd{4242};
 for(int i=0;i<90;i++){
  float x=rnd(-1100,1100),z=rnd(2600,3400);
  float y=rnd(1,6)+70*sq(sat(.5f+.5f*sinf(x*.0021f+1.3f)))*rnd(.2f,1.f);
  V c=rnd()<.6f?sodium:white*.8f;
  L.push_back({{x,y,z},c*rnd(.12f,.55f),1.2f});
 }
 // A channel buoy off to the left flashes green every four seconds.
 float ph=fr(t/4.f+.3f);
 L.push_back({{-42,1.6f,310},green*(2.6f*S(0,.02f,ph)*(1-S(.05f,.16f,ph))+.02f),1.3f});
}

// ---------------- Lights that shade nearby geometry ----------------
struct Lamp{V p,c;};
const Lamp lamps[]={{{-6.5f,5.f,13.f},sodium*22.f},{{9.f,6.f,26.f},cool*30.f}};

V shade(V eye,V p,V n,V alb,float gloss,float metal){
 V d=norm(eye-p);
 if(dot(n,d)<0)n=-n;
 V c=alb*(V(.008,.013,.024)*(.55f+.45f*n.y));
 V m=refl(-d,n);
 for(auto&l:lamps){
  V u=l.p-p;float D=dot(u,u);V L=u*(1/sqrtf(D));
  c+=alb*l.c*(max(0.f,dot(n,L))/D);
  float h=max(0.f,dot(m,L));
  c+=l.c*(gloss*powf(h,metal>0?260.f:40.f)*(1+6*metal)/D);
 }
 if(metal>0){
  float e=m.y;
  V env=e>0?mix(V(.045,.03,.022),V(.004,.007,.015),S(0,.25f,e)):V(.012,.014,.018);
  c+=env*metal;
 }
 return c;
}

// Specular glint on a thin cylinder: brightest where the half vector is square to its axis.
V spokeShade(V eye,V a,V b){
 V ax=norm(b-a),mid=(a+b)*.5f,vw=norm(eye-mid);
 V c=V(.006,.008,.012);
 for(auto&l:lamps){
  V u=l.p-mid;float D=dot(u,u);V L=u*(1/sqrtf(D));
  V h=norm(L+vw);float q=1-sq(dot(h,ax));
  c+=l.c*(.9f*powf(sat(q),180.f)/D+.02f/D);
 }
 return c;
}

struct Scene{
 int w,h,W,H;
 Frame r0,m0,r,m;
 struct Surf{float x,z,dx,dy,rough,fres,base,paint,pool;};
 vector<Surf> surf;
 Scene(int w,int h):w(w),h(h),W(2*w),H(2*h),r0(W,H),m0(W,H),r(W,H),m(W,H),surf(W*H){
  for(Frame*b:{&r0,&m0}){
   b->eye={0,b==&r0?eyeY:-eyeY,0};b->dir=Z;b->up=Y;b->rt=X;
   b->cx=W*.5f;b->cy=H*horiz;b->focal=lens*W;
   background(*b,b==&m0);
   statics(*b);
  }
  buildGround();
 }
 float hill(float x){return 18+40*fb(x*.004f+3,1.7f,4)+30*sq(sat(.5f+.5f*sinf(x*.0021f+1.3f)));}
 void background(Frame&b,bool mirror){
  for(int j=0;j<H;j++)for(int i=0;i<W;i++){
   int k=i+j*W;
   float u=(i+.5f-b.cx)/b.focal,e=(b.cy-j-.5f)/b.focal;
   V c;float d=1e9f;
   if(e>=0){
    float glow=expf(-e*22)+.35f*expf(-e*6);
    c=V(.0012,.0022,.0052)+V(.010,.0075,.0068)*glow;
    float cloud=fb(u*3.1f+.4f,e*14.f+2.f,5);
    c+=V(.006,.0045,.0045)*S(.5f,.78f,cloud)*expf(-e*6);
    float y=b.eye.y+e*3200;
    if(y<hill(u*3200)){c=V(.0009,.0012,.0018)+V(.0015,.0011,.0009)*S(40,0,y);d=3200;}
   }else c=mirror?V(.002,.003,.005):V(.004,.006,.009);
   b.c[k]=c;b.depth[k]=d;
  }
 }
 void statics(Frame&b){
  // Cast-iron bollard near the pier edge.
  V base{1.9f,0,11.5f};
  auto iron=[&](V p,V n,float y){return shade(b.eye,p,n,V(.018,.018,.019),.7f,0);};
  b.mesh(20,6,[&](float a,float v){
   float y=v*.46f,rad=.14f-.045f*S(.1f,.6f,v)+.05f*S(.75f,1,v);
   V n{cosf(a*TAU),0,sinf(a*TAU)};V p=base+V(n.x*rad,y,n.z*rad);
   return b.pt(p,iron(p,n,y));
  });
  b.ball(base+V(0,.47f,0),X*.15f,Y*.06f,Z*.15f,[&](V p,V n){return iron(p,n,0);},20,8);
  // Breakwater on the right: the ferry slips behind its end on the way out.
  {float lo=&b==&m0?0.f:-.6f;b.box({211,(lo+5.f)*.5f,124},{189,(5.f-lo)*.5f,4},V(.0016,.0019,.0025));}
  // Fender timber along the far edge, a low dark line.
  for(int s=-1;s<=1;s+=2){}
  V tc=shade(b.eye,{0,.1f,edgeZ},{0,0,-1},V(.008,.007,.006),.05f,0);
  b.box({0,.06f,edgeZ+.15f},{30,.06f,.15f},tc);
 }
 void buildGround(){
  for(int j=0;j<H;j++)for(int i=0;i<W;i++){
   int k=i+j*W;
   float v=(j+.5f-r0.cy)/r0.focal,u=(i+.5f-r0.cx)/r0.focal;
   if(v<.0004f){surf[k].z=-1;continue;}
   float z=eyeY/v,x=u*z;
   if(z>edgeZ){surf[k].z=-1;continue;}
   float grit=h2(int(floorf(x*160)),int(floorf(z*150))),grain=n2(x*62,z*55);
   float broad=fb(x*.9f,z*.55f,5);
   // One wide puddle the wheel crosses, a smaller one near the bollard, damp concrete between.
   float ex=(x-.25f)/3.3f,ez=(z-5.0f)/4.3f;
   float blob=1-sqrtf(ex*ex+ez*ez)+.45f*(broad-.5f)+.06f*(grain-.5f);
   float pool=S(-.02f,.12f,blob);
   float ex2=(x-2.8f)/1.4f,ez2=(z-12.5f)/2.2f;
   pool=max(pool,S(.0f,.15f,1-sqrtf(ex2*ex2+ez2*ez2)+.4f*(broad-.5f)));
   pool=max(pool,.5f*S(.56f,.7f,broad));
   float base=.34f+.5f*grain+.5f*grit;
   float rough=(.0025f+.045f*(1-pool))*(.6f+.8f*grit);
   float fine=n2(x*48.f,z*36.f)+.5f*n2(x*110.f,z*90.f)-.75f;
   float dx=(n2(x*6.f,z*4.f)-.5f)*.010f+fine*rough*.7f;
   float dy=(n2(x*5.f,z*15.f)-.5f)*.012f+(n2(x*40.f,z*70.f)-.5f+.4f*fine)*rough*1.4f;
   dx*=1-.85f*pool;dy*=1-.85f*pool;
   // Worn yellow safety line before the edge, and expansion joints across the slab.
   float paint=0;
   if(z>16.6f&&z<17.0f)paint=S(.3f,.6f,grit*.5f+grain*.6f+broad*.3f);
   float joint=bump((fr(z/3.f)-.5f)*120.f);
   base*=1-.6f*joint*(1-pool);
   float cosv=v/sqrtf(1+u*u+v*v);
   float fres=(.02f+.98f*f5(1-cosv))*(.12f+.85f*pool+.15f*grit*(1-pool));
   surf[k]={x,z,dx,dy,rough,fres,base,paint,pool};
  }
 }
 // ---------------- Wheel ----------------
 void drawWheel(Frame&b,float t){
  float x=wheelX(t);
  if(x-R>2.4f)return;
  V c{x,R,wheelZ};
  float th=-(x-xStop)/R;
  auto P=[&](float ang,float rad,float zz){return c+V(cosf(ang)*rad,sinf(ang)*rad,zz);};
  // Tyre: a torus, wet black rubber.
  b.mesh(120,10,[&](float a,float s){
   float ang=a*TAU,ps=s*TAU;float rr=R-.017f+.017f*cosf(ps);
   V p=P(ang,rr,.016f*sinf(ps));
   V n=norm(V(cosf(ang)*cosf(ps),sinf(ang)*cosf(ps),sinf(ps)));
   return b.pt(p,shade(b.eye,p,n,V(.018,.018,.019),.55f,0));
  });
  // Rim: polished alloy.
  b.mesh(120,8,[&](float a,float s){
   float ang=a*TAU,ps=s*TAU;float rr=R-.040f+.009f*cosf(ps);
   V p=P(ang,rr,.010f*sinf(ps));
   V n=norm(V(cosf(ang)*cosf(ps),sinf(ang)*cosf(ps),sinf(ps)));
   return b.pt(p,shade(b.eye,p,n,V(.25,.26,.27),.9f,1));
  });
  // Hub.
  b.tube(c+V(0,0,-.05f),c+V(0,0,.05f),.019f,.019f,[&](V p,V n,float){return shade(b.eye,p,n,V(.2,.2,.21),.8f,1);},14);
  for(int s:{-1,1})b.tube(c+V(0,0,s*.034f),c+V(0,0,s*.030f),.032f,.032f,[&](V p,V n,float){return shade(b.eye,p,n,V(.2,.2,.21),.8f,1);},18);
  // 32 spokes, alternate flanges, tangential lacing.
  for(int i=0;i<32;i++){
   int side=i%2?1:-1;
   float ang=th+i*TAU/32,lace=(i/2%2?1:-1)*.42f;
   V a=P(ang+lace,.031f,side*.032f),e=P(ang,R-.044f,0);
   b.line(a,e,.0011f,spokeShade(b.eye,a,e));
  }
  // Fork blades rising out of frame.
  for(int s:{-1,1}){
   V a=c+V(0,0,s*.058f),e=c+V(.26f,.95f,s*.07f);
   b.tube(a,e,.011f,.014f,[&](V p,V n,float){return shade(b.eye,p,n,V(.06,.012,.01),.7f,0);},10);
  }
 }
 // ---------------- Water ----------------
 vector<array<float,4>> wakes; // x, z, time, amplitude
 void buildWakes(float t){
  wakes.clear();
  for(float tau=tIn;tau<=min(t,tStop+.25f);tau+=1/40.f){
   float x=wheelX(tau),sp=fabsf(wheelSpeed(tau));
   float k=surfPool(x,wheelZ);if(k<.2f)continue;
   float amp=.08f*sat(sp/1.6f)+.11f*bump((tau-tStop)*5.f);
   wakes.push_back({x,wheelZ+.0f,tau,amp*k});
  }
 }
 float surfPool(float x,float z){
  float grain=n2(x*62,z*55),broad=fb(x*.9f,z*.55f,5);
  float ex=(x-.25f)/3.3f,ez=(z-5.0f)/4.3f;
  return S(-.02f,.12f,1-sqrtf(ex*ex+ez*ez)+.45f*(broad-.5f)+.06f*(grain-.5f));
 }
 void ripples(float x,float z,float t,float&dx,float&dy){
  for(auto&w:wakes){
   float a=t-w[2];if(a<=0)continue;
   float tx=x-w[0],tz=z-w[1];
   float d=sqrtf(tx*tx+tz*tz+1e-6f),rr=.06f+.55f*a;
   float f=d-rr;if(f>.08f||f<-.35f)continue;
   float slope=w[3]*sinf(f*60.f)*bump((f+.09f)*9.f)*expf(-a*.8f)/sqrtf(d+.2f);
   dx+=tx/d*slope;dy+=tz/d*slope;
  }
  // Light drizzle: a few rings at a time on the open water.
  for(int l=0;l<2;l++){
   float sc=l?2.6f:1.7f,fx=x*sc+1.9f*l,fz=z*sc*.8f+.6f*l;
   int cx=floorf(fx),cz=floorf(fz);
   float uu=fr(fx)-.5f+.3f*(h2(cx,cz+118)-.5f),vv=fr(fz)-.5f+.3f*(h2(cx+162,cz)-.5f);
   float ph=fr(.37f*t+h2(cx-712,cz+381));
   if(ph>.5f)continue;
   float ll=sqrtf(uu*uu+vv*vv+1e-7f),f=ll-.6f*ph;
   if(f>.08f||f<-.12f)continue;
   float v0=.006f*(1-S(.1f,.5f,ph))*S(0,.03f,ph)*bump((f+.02f)*16)*sinf(f*90.f)/ll;
   dx+=v0*uu;dy+=v0*vv;
  }
 }
 V ground(int i,int j,float t){
  int k=i+j*W;Surf s=surf[k];
  float wx=wheelX(t);
  if(s.pool>.05f){
   float dx=0,dy=0;ripples(s.x,s.z,t,dx,dy);
   s.dx+=dx*s.pool;s.dy+=dy*s.pool;
  }
  float F=r0.focal;
  float mX=i+s.dx*F*.9f,mY=2*H*horiz-j-1+s.dy*F*1.1f;
  float sx=s.rough*F*.05f,sy=s.rough*F*.9f;
  V spec=m.sample(mX,mY)*.42f;
  for(int n=0;n<6;n++)spec+=m.sample(mX+(n%2?sx:-sx),mY+(n-2.5f)*sy*.35f)*(.58f/6);
  V scatter{};
  for(int l=0;l<6;l++)scatter+=m.sample(mX+sx*(l%2?.8f:-.8f),mY+(l-2.5f)*sy)*(1/6.f);
  spec=mix(spec,scatter,.15f+.55f*(1-s.pool));
  // Diffuse: the sodium lamp off to the left pools on the slab.
  V p{s.x,0,s.z},diff=V(.004,.006,.009);
  for(auto&l:lamps){V u=l.p-p;float D=dot(u,u);diff+=l.c*(l.p.y/(D*sqrtf(D)));}
  V alb=V(.07,.068,.066)*s.base+V(.16,.12,.02)*s.paint;
  float wt=1-.75f*s.pool;
  // Contact shadow where the tyre sits.
  float cs=bump((s.x-wx)*9.f)*bump((s.z-wheelZ)*14.f);
  V c=alb*diff*wt*(1-.8f*cs)+spec*s.fres*(1-.55f*s.paint)*(1-.5f*cs);
  return c;
 }
 V sea(int i,int j,float t){
  float v=(j+.5f-r0.cy)/r0.focal,u=(i+.5f-r0.cx)/r0.focal;
  float z=(eyeY-seaY)/v,x=u*z;
  float wv=n2(x*.08f+t*.3f,z*.02f)+.5f*n2(x*.2f-t*.4f,z*.06f);
  float dy=(wv-.75f)*.006f,dx=(n2(x*.05f,z*.015f+t*.2f)-.5f)*.002f;
  float F=r0.focal;
  float mX=i+dx*F,mY=2*H*horiz-j-1+dy*F;
  V spec{};
  for(int n=0;n<7;n++)spec+=m.sample(mX,mY+(n-3)*F*.0016f)*(1/7.f);
  return V(.002,.003,.005)+spec*.8f;
 }
 void splat(Frame&f,const Light&l){
  V q=f.project(l.p);if(q.z<=.5f)return;
  float sig=l.sig*W/2048.f;int Rr=int(ceilf(sig*3));
  float nrm=1/(TAU*sig*sig)*sq(W/2048.f);
  for(int y=int(q.y)-Rr;y<=int(q.y)+Rr;y++)for(int x=int(q.x)-Rr;x<=int(q.x)+Rr;x++){
   if(x<0||y<0||x>=f.w||y>=f.h)continue;
   int k=x+y*f.w;if(f.depth[k]<q.z)continue;
   float g=expf(-(sq(x+.5f-q.x)+sq(y+.5f-q.y))/(2*sig*sig));
   f.c[k]+=l.c*(g*nrm);
  }
 }
 void glowRect(Frame&f,const Glow&g){
  V a=f.project(g.c-V(g.hw,g.hh,0)),b=f.project(g.c+V(g.hw,g.hh,0));
  if(a.z<=.5f)return;
  float x0=min(a.x,b.x),x1=max(a.x,b.x),y0=min(a.y,b.y),y1=max(a.y,b.y);
  for(int y=max(0,int(floorf(y0)));y<=min(f.h-1,int(floorf(y1)));y++){
   float oy=min(y+1.f,y1)-max(float(y),y0);if(oy<=0)continue;
   for(int x=max(0,int(floorf(x0)));x<=min(f.w-1,int(floorf(x1)));x++){
    float ox=min(x+1.f,x1)-max(float(x),x0);if(ox<=0)continue;
    int k=x+y*f.w;if(f.depth[k]<a.z-.3f)continue;
    f.c[k]+=g.L*(ox*oy);
   }
  }
 }
 void expose(int f){
  float t=f/FPS;
  float sp=fabsf(wheelSpeed(t));
  int passes=sp>.05f?7:1;
  Buffer ar(W,H),am(W,H);
  for(int pss=0;pss<passes;pss++){
   float tt=t+.5f/FPS*((pss+.5f)/passes-.5f);
   r=r0;m=m0;
   drawWheel(r,tt);drawWheel(m,tt);
   for(int k=0;k<W*H;k++){ar.c[k]+=r.c[k]*(1.f/passes);am.c[k]+=m.c[k]*(1.f/passes);}
  }
  swap(r.c,ar.c);swap(m.c,am.c);
  Ship sh=ferry(t);
  for(Frame*fr:{&r,&m}){
   bool mir=fr==&m;
   for(auto&hb:sh.h){
    V c=hb.c,e=hb.e;
    if(mir){float lo=max(0.f,c.y-e.y),hi=c.y+e.y;c.y=(lo+hi)*.5f;e.y=(hi-lo)*.5f;}
    fr->box(c,e,V(.0022,.0026,.0034));
   }
   for(auto&g:sh.g)glowRect(*fr,g);
  }
  vector<Light> L;shore(t,L);
  for(auto&l:L){splat(r,l);splat(m,l);}
  buildWakes(t);
  Buffer b(w,h);vector<float> zbuf(w*h,0);
  for(int j=0;j<H;j++)for(int i=0;i<W;i++){
   int k=j*W+i;V c=r.c[k];float z=r.depth[k];
   if(j+.5f>r.cy){
    float gz=surf[k].z;
    if(gz>0&&gz<r.depth[k]){c=ground(i,j,t);z=gz;}
    else if(gz<0&&r.depth[k]>1e8f){c=sea(i,j,t);z=1e4;}
   }
   b(i/2,j/2)+=c*.25f;zbuf[i/2+j/2*w]+=min(z,1e4f)*.25f;
  }
  print(b,zbuf,f);
 }
 void print(Buffer&b,vector<float>&zb,int f){
  Buffer s1=b,s2=b;for(int i=0;i<3;i++){s1.blur(max(1,w/900));s2.blur(max(1,w/330));}
  for(int k=0;k<w*h;k++){
   float z=max(.2f,zb[k]);
   float coc=sat(fabsf(1/z-1/focusZ)*2.4f);
   b.c[k]=coc<.5f?mix(b.c[k],s1.c[k],coc*2):mix(s1.c[k],s2.c[k],coc*2-1);
  }
  b.glow(.18f,max(4,w/110),.25f);b.glow(.22f,max(6,w/28),.18f);b.glow(.14f,max(8,w/9),.12f);
  vector<unsigned char> o(w*h*3);
  float fade=S(0,.5f,f/FPS)*(1-S(11.6f,12.f,(f+1)/FPS));
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){
   float vig=1-.9f*sq(float(x)/w-.5f)-.7f*sq(float(y)/h-.47f);
   int k=x+w*y;V c=b.c[k]*vig*1.6f*fade;
   float grain=(hash1(k+67307u*f)+hash1(k*13u+9731u*f)-1)*.012f;
   V l=hi(c-V(.0025f),V(0));
   for(int n=0;n<3;n++){
    float z=l[n]*1.32f;
    float out=powf(sat(z*(2.47f*z+.085f)/(z*(2.39f*z+.761f)+.201f)),.493f);
    o[k*3+n]=int(255*sat(out+.010f+grain)+.5f);
   }
  }
  fwrite(o.data(),1,o.size(),stdout);
 }
};
int main(int argc,char**v){
 if(argc!=5){fprintf(stderr,"usage: ferry W H FIRST COUNT\n");return 2;}
 int w=atoi(v[1]),h=atoi(v[2]),first=atoi(v[3]),count=atoi(v[4]);
 Scene sc(w,h);
 for(int i=0;i<count;i++)sc.expose(first+i);
 return 0;
}
