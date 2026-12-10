// LITTLE TOWN (DEADZONE) - cozy low-poly winter delivery town.
// Win32 + OpenGL 2.1 (GLSL 1.20). Zero external assets: everything is procedural.
//
// Look: low-res render target upscaled with nearest filtering (PS1/Easy Delivery Co. feel),
// golden-hour sun with cold coloured shadows, hemisphere ambient, point lights from lamps and
// windows, fog that melts into a dusk sky, emissive bloom, snow sparkle, falling snow.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <gl/GL.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>

static HWND g_hwnd=nullptr; static HDC g_dc=nullptr; static HGLRC g_gl=nullptr;
static bool running=true, keys[256]{};
struct DZ_XINPUT_GAMEPAD{WORD buttons;BYTE lt,rt;SHORT lx,ly,rx,ry;};
struct DZ_XINPUT_STATE{DWORD packet;DZ_XINPUT_GAMEPAD gamepad;};
typedef DWORD (WINAPI* DZ_XINPUT_GET_STATE)(DWORD,DZ_XINPUT_STATE*);
static HMODULE xinputModule=nullptr;static DZ_XINPUT_GET_STATE xinputGetState=nullptr;static bool controllerAWasDown=false;
static bool inventoryOpenTarget=false,inventoryYWasDown=false,inventoryBWasDown=false,inventoryKeyYWasDown=false,inventoryKeyBWasDown=false;
static bool boardOpen=false,cafeMenuOpen=false,boardJustOpened=false,panelUpWasDown=false,panelDownWasDown=false;static int boardSelection=0,cafeMenuSelection=0;static bool boardAccepted[3]={};
static float inventoryAnim=0.0f,inventoryTime=0.0f;static int inventorySelection=0;
static bool inventoryLeftWasDown=false,inventoryRightWasDown=false,inventoryUpWasDown=false,inventoryDownWasDown=false;
static bool conversationActive=false,conversationKeyEWasDown=false,conversationUpWasDown=false,conversationDownWasDown=false;static float conversationAnim=0.0f,conversationTime=0.0f;static int conversationNPC=-1,conversationChoice=0,conversationReply=-1;
static int nearbyNPCIndex();static bool beginTalkWithNearbyNPC();static void chooseConversationReply();
static float interactionPromptAlpha=0.0f;
static float controllerMoveX=0.0f,controllerMoveY=0.0f;
static int width=1280,height=720;
static float px=0,pz=2,camX=0,camZ=2,camVX=0,camVZ=0,camYaw=0,camYawT=0,facing=0,gTime=0;
static float worldHour=17.0f,daylight=0.0f;static int dayNumber=1;
static bool wardrobeOpen=false,sleepActive=false,sleepSwitched=false;static float sleepTime=0.0f;
static float cameraViewH=16.0f;               // mouse wheel zoom
static float moveVX=0,moveVZ=0;
static bool interiorActive=false;
static int interiorKind=0; // 1 = shop, 2 = rented room, 3 = rented garage
static bool garageRented=false; // Locked at game start; rental system can enable this later.
static float savedOutsideX=0,savedOutsideZ=0,savedOutsideFacing=0,savedCamX=0,savedCamZ=0,savedCamYaw=0,savedCamYawT=0;
static bool transitionActive=false,transitionToInterior=false,transitionSwitched=false;
static bool shopBrowseActive=false,transitionToBrowse=false,transitionBrowseTarget=false;
static float transitionTime=0.0f,shopBrowseTime=0.0f;
static int shopBrowseSelection=0;
static bool controllerBWasDown=false;
static bool browseLeftWasDown=false,browseRightWasDown=false,browseUpWasDown=false,browseDownWasDown=false;
static int tvChannel=0;
static GLuint subtitleFont=0;
static float walkPhase=0,runPhase=0,walkWeight=0,runWeight=0,camRunBob=0;
static float idleClock[6]={0.0f,1.7f,3.1f,2.2f,4.0f,5.1f},idleNext[6]={4.2f,5.4f,4.8f,5.0f,4.5f,5.8f};
static int idleVariant[6]={0,1,2,0,1,2};
static LARGE_INTEGER freq,lastTick;
static constexpr float PI=3.1415926535f;
static constexpr float CAM_PITCH=45.0f, CAM_FOV=36.0f;

// ---------------------------------------------------------------- small helpers
static float sstep(float a,float b,float x){float t=std::clamp((x-a)/(b-a),0.0f,1.0f);return t*t*(3-2*t);}
static unsigned rngState=1234567u;
static float rnd(){rngState=rngState*1664525u+1013904223u;return float(rngState>>8)/16777216.0f;}
static float rr(float a,float b){return a+(b-a)*rnd();}

// ---------------------------------------------------------------- GL function loader
#define GLFN(X) \
 X(GLuint,CreateShader,(GLenum)) X(void,ShaderSource,(GLuint,GLsizei,const char*const*,const GLint*)) \
 X(void,CompileShader,(GLuint)) X(void,GetShaderiv,(GLuint,GLenum,GLint*)) \
 X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,char*)) X(GLuint,CreateProgram,(void)) \
 X(void,AttachShader,(GLuint,GLuint)) X(void,LinkProgram,(GLuint)) X(void,GetProgramiv,(GLuint,GLenum,GLint*)) \
 X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,char*)) X(void,UseProgram,(GLuint)) \
 X(GLint,GetUniformLocation,(GLuint,const char*)) X(void,Uniform1i,(GLint,GLint)) X(void,Uniform1f,(GLint,GLfloat)) \
 X(void,Uniform2f,(GLint,GLfloat,GLfloat)) X(void,Uniform3f,(GLint,GLfloat,GLfloat,GLfloat)) \
 X(void,Uniform3fv,(GLint,GLsizei,const GLfloat*)) X(void,UniformMatrix4fv,(GLint,GLsizei,GLboolean,const GLfloat*)) \
 X(void,GenFramebuffers,(GLsizei,GLuint*)) X(void,BindFramebuffer,(GLenum,GLuint)) \
 X(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint)) X(GLenum,CheckFramebufferStatus,(GLenum))
#define DZ_DECL(r,n,a) static r (APIENTRY *p##n)a=nullptr;
GLFN(DZ_DECL)
static constexpr GLenum K_VS=0x8B31,K_FS=0x8B30,K_COMPILE=0x8B81,K_LINK=0x8B82,K_FB=0x8D40,K_DEPTH_ATT=0x8D00,
  K_COLOR_ATT0=0x8CE0,K_FB_OK=0x8CD5,K_DEPTH24=0x81A6,K_CLAMP_EDGE=0x812F,K_TEXTURE1=0x84C1;
static void (APIENTRY *pActiveTexture)(GLenum)=nullptr;

static bool loadGLProc(void** out,const char* name){
 *out=(void*)wglGetProcAddress(name);
 if(!*out||*out==(void*)1||*out==(void*)2||*out==(void*)3||*out==(void*)-1)
  *out=(void*)GetProcAddress(GetModuleHandleA("opengl32.dll"),name);
 return *out!=nullptr;
}
static bool unpackData(const unsigned char*src,unsigned int packed,unsigned int raw,char*dst){
 unsigned int si=0,di=0;
 while(si<packed&&di<raw){unsigned char flags=src[si++];for(unsigned bit=0;bit<8&&di<raw;++bit){
  if(flags&(1u<<bit)){if(si+1>=packed)return false;unsigned token=src[si]|(unsigned(src[si+1])<<8);si+=2;unsigned dist=(token>>4)+1,len=(token&15)+3;if(dist>di||len>raw-di)return false;while(len--){dst[di]=dst[di-dist];++di;}}
  else{if(si>=packed)return false;dst[di++]=char(src[si++]);}
 }}if(di!=raw||si!=packed)return false;dst[di]=0;return true;
}
static GLuint compileShader(GLenum type,const char* src){
 GLuint sh=pCreateShader(type); pShaderSource(sh,1,&src,nullptr); pCompileShader(sh);
 GLint ok=0; pGetShaderiv(sh,K_COMPILE,&ok);
 if(!ok){char log[2048]{};pGetShaderInfoLog(sh,2047,nullptr,log);OutputDebugStringA(log);return 0;}
 return sh;
}
static GLuint makeProgramPacked(const unsigned char*vs,unsigned int vsSize,unsigned int vsRaw,const unsigned char*fs,unsigned int fsSize,unsigned int fsRaw){
 char text[4096];if(!unpackData(vs,vsSize,vsRaw,text))return 0;GLuint a=compileShader(K_VS,text);if(!a)return 0;
 if(!unpackData(fs,fsSize,fsRaw,text))return 0;GLuint b=compileShader(K_FS,text);if(!b)return 0;
 GLuint p=pCreateProgram();pAttachShader(p,a);pAttachShader(p,b);pLinkProgram(p);GLint ok=0;pGetProgramiv(p,K_LINK,&ok);
 if(!ok){char log[2048]{};pGetProgramInfoLog(p,2047,nullptr,log);OutputDebugStringA(log);return 0;}return p;
}
static GLuint makeProgramPackedFS(const char*vs,const unsigned char*fs,unsigned int fsSize,unsigned int fsRaw){
 char text[4096];GLuint a=compileShader(K_VS,vs);if(!a)return 0;if(!unpackData(fs,fsSize,fsRaw,text))return 0;GLuint b=compileShader(K_FS,text);if(!b)return 0;
 GLuint p=pCreateProgram();pAttachShader(p,a);pAttachShader(p,b);pLinkProgram(p);GLint ok=0;pGetProgramiv(p,K_LINK,&ok);if(!ok){char log[2048]{};pGetProgramInfoLog(p,2047,nullptr,log);OutputDebugStringA(log);return 0;}return p;
}
static GLuint makeProgram(const char* vs,const char* fs){
 GLuint a=compileShader(K_VS,vs),b=compileShader(K_FS,fs); if(!a||!b)return 0;
 GLuint p=pCreateProgram(); pAttachShader(p,a); pAttachShader(p,b); pLinkProgram(p);
 GLint ok=0; pGetProgramiv(p,K_LINK,&ok);
 if(!ok){char log[2048]{};pGetProgramInfoLog(p,2047,nullptr,log);OutputDebugStringA(log);return 0;}
 return p;
}

// ---------------------------------------------------------------- world layout
struct House{float x,z,w,d,h;float wall[3],roof[3];};
static const House houses[]={
 {  0,-25, 7.2f,5.4f,3.1f,{.95f,.80f,.52f},{.70f,.22f,.20f}},
 {-21,-15, 5.4f,4.6f,2.7f,{.40f,.66f,.70f},{.34f,.25f,.38f}},
 { 21,-15, 5.6f,4.6f,2.8f,{.90f,.52f,.44f},{.27f,.33f,.48f}},
 {-24,  5, 5.0f,4.4f,2.6f,{.72f,.66f,.88f},{.62f,.33f,.24f}},
 { 24,  5, 5.2f,4.4f,2.6f,{.58f,.82f,.60f},{.80f,.47f,.22f}},
};
static const int NH=int(sizeof(houses)/sizeof(houses[0]));
static const float PLAZA_X=0,PLAZA_Z=-6;
static const float lampPts[][2]={{-2.9f,3.5f},{2.9f,3.5f},{-5.4f,-8.5f},{5.4f,-8.5f},{-3.2f,-14.5f},{3.2f,-14.5f},{-1.5f,13},{2.5f,21}};
static const int NLAMP=int(sizeof(lampPts)/sizeof(lampPts[0]));
// New town districts: apartment blocks, shops, garages and a small park.
struct CityBlock{float x,z,w,d,h;float r,g,b;};
static const CityBlock apartments[]={
 {-25.0f,31.0f,13.0f,8.0f,8.8f,.55f,.57f,.58f},
 {-7.0f,39.0f,14.0f,8.5f,9.4f,.66f,.58f,.48f},
 {14.0f,31.0f,13.0f,8.0f,8.6f,.49f,.56f,.59f},
 {32.0f,24.0f,12.0f,8.0f,8.2f,.61f,.53f,.49f}
};
static const int NAPART=int(sizeof(apartments)/sizeof(apartments[0]));
static const CityBlock shops[]={
 {-25.0f,21.5f,6.4f,5.0f,3.7f,.66f,.49f,.37f},
 { 14.0f,21.5f,6.4f,5.0f,3.7f,.46f,.57f,.59f},
 { 17.0f,-27.5f,7.2f,5.8f,3.9f,.43f,.55f,.59f},
 {-17.0f,-27.5f,7.0f,5.6f,3.8f,.42f,.52f,.37f},
 {  0.0f, 20.5f,6.8f,5.4f,3.8f,.56f,.38f,.27f},
 { 31.0f, -7.0f,7.4f,6.0f,4.0f,.34f,.27f,.23f}
};
static const int NSHOP=int(sizeof(shops)/sizeof(shops[0]));
struct Road{float ax,az,bx,bz;};
static const Road cityRoads[]={
 {-38,38,-25,27},{-25,27,0,29},{0,29,25,27},{25,27,38,15},
 {-38,38,-35,2},{-35,2,-27,-20},{-27,-20,-10,-34},{-10,-34,14,-36},{14,-36,32,-25},{32,-25,38,15},
 {-25,27,-20,13},{-20,13,-8,3},{-8,3,0,-6},{0,-6,12,2},{12,2,25,27}
};
static const int NROAD=int(sizeof(cityRoads)/sizeof(cityRoads[0]));


static float houseYaw(int i){return std::atan2(PLAZA_X-houses[i].x,PLAZA_Z-houses[i].z);}
static void doorPos(int i,float off,float&x,float&z){
 float y=houseYaw(i); x=houses[i].x+std::sin(y)*(houses[i].d*.5f+off); z=houses[i].z+std::cos(y)*(houses[i].d*.5f+off);
}
struct Seg{float ax,az,bx,bz;};
static Seg segs[40];
static int segCount=0;
static void nearestRoadPoint(float x,float z,float&ox,float&oz){
 float best=1.0e30f;ox=x;oz=z;
 for(int i=0;i<NROAD;++i){const Road&r=cityRoads[i];float dx=r.bx-r.ax,dz=r.bz-r.az;
  float t=((x-r.ax)*dx+(z-r.az)*dz)/(dx*dx+dz*dz);t=std::clamp(t,0.0f,1.0f);
  float qx=r.ax+dx*t,qz=r.az+dz*t,ex=qx-x,ez=qz-z,d=ex*ex+ez*ez;
  if(d<best){best=d;ox=qx;oz=qz;}
 }
}
static void initPaths(){
 const float spine[][2]={{4,46},{3,30},{-1,18},{0,8},{PLAZA_X,PLAZA_Z}};
 for(int i=0;i<4;++i)segs[segCount++]={spine[i][0],spine[i][1],spine[i+1][0],spine[i+1][1]};
 segs[segCount++]={PLAZA_X,PLAZA_Z,29.0f,-32.0f};
 for(int i=0;i<NH;++i){float x,z;doorPos(i,1.6f,x,z);segs[segCount++]={PLAZA_X,PLAZA_Z,x,z};}
 for(int i=0;i<NSHOP;++i)segs[segCount++]={PLAZA_X,PLAZA_Z,shops[i].x,shops[i].z+shops[i].d*.5f+1.4f};
 // Direct compacted-snow connectors from every front door to the nearest street.
 for(int i=0;i<NH;++i){float x,z,rx,rz;doorPos(i,1.9f,x,z);nearestRoadPoint(x,z,rx,rz);segs[segCount++]={x,z,rx,rz};}
 for(int i=0;i<NAPART;++i){float x=apartments[i].x,z=apartments[i].z+apartments[i].d*.5f+1.8f,rx,rz;nearestRoadPoint(x,z,rx,rz);segs[segCount++]={x,z,rx,rz};}
 for(int i=0;i<NSHOP;++i){float x=shops[i].x,z=shops[i].z+shops[i].d*.5f+1.9f,rx,rz;nearestRoadPoint(x,z,rx,rz);segs[segCount++]={x,z,rx,rz};}
}
static float pathDist(float x,float z){
 float best=1e9f;
 for(int si=0;si<segCount;++si){
  const Seg&s=segs[si];
  float dx=s.bx-s.ax,dz=s.bz-s.az,t=((x-s.ax)*dx+(z-s.az)*dz)/(dx*dx+dz*dz);t=std::clamp(t,0.0f,1.0f);
  float ex=s.ax+dx*t-x,ez=s.az+dz*t-z;best=std::min(best,std::sqrt(ex*ex+ez*ez));
 }
 float pd=std::sqrt((x-PLAZA_X)*(x-PLAZA_X)+(z-PLAZA_Z)*(z-PLAZA_Z))-3.4f;
 return std::max(0.0f,std::min(best,pd));
}

static float roadDist(float x,float z){
 float best=1e9f;
 for(int i=0;i<NROAD;++i){const Road&r=cityRoads[i];float dx=r.bx-r.ax,dz=r.bz-r.az;
  float t=((x-r.ax)*dx+(z-r.az)*dz)/(dx*dx+dz*dz);t=std::clamp(t,0.0f,1.0f);
  float ex=r.ax+dx*t-x,ez=r.az+dz*t-z;best=std::min(best,std::sqrt(ex*ex+ez*ez));
 }
 return best;
}
static float terrainHeight(float x,float z){
 auto mound=[&](float x0,float z0,float r,float h){float dx=x-x0,dz=z-z0;return h*std::exp(-(dx*dx+dz*dz)/(r*r));};
 float h=0.42f*std::sin(x*0.105f+0.4f)*std::cos(z*0.092f-0.7f)+0.27f*std::sin((x+z)*0.065f)+0.17f*std::cos(x*0.19f-z*0.14f);
 h+=mound(-26,-8,6,1.6f)+mound(28,-20,7,2.0f)+mound(-22,16,7,1.5f)+mound(30,10,6,1.4f)+mound(1,30,5,1.2f);
 h+=mound(-42,-32,13,5.5f)+mound(40,-36,14,6.5f)+mound(2,-54,17,8.0f)+mound(-52,6,12,4.5f)+mound(54,2,12,5.0f);
 float lakeBlend=1.0f-sstep(.72f,1.18f,std::sqrt((x-29.0f)*(x-29.0f)/(8.2f*8.2f)+(z+32.0f)*(z+32.0f)/(6.4f*6.4f)));h=h*(1.0f-lakeBlend)+(-.12f)*lakeBlend;
 // flatten building sites and the plaza so houses sit on level ground
 float w=sstep(4.0f,9.5f,std::sqrt((x-PLAZA_X)*(x-PLAZA_X)+(z-PLAZA_Z)*(z-PLAZA_Z)));
 for(int i=0;i<NH;++i){float dx=x-houses[i].x,dz=z-houses[i].z;w*=sstep(houses[i].w*.8f,houses[i].w*.8f+4.5f,std::sqrt(dx*dx+dz*dz));}
 for(int i=0;i<NAPART;++i){float dx=x-apartments[i].x,dz=z-apartments[i].z;w*=sstep(6.0f,10.0f,std::sqrt(dx*dx+dz*dz));}
 for(int i=0;i<NSHOP;++i){float dx=x-shops[i].x,dz=z-shops[i].z;w*=sstep(4.0f,7.5f,std::sqrt(dx*dx+dz*dz));}
 return 0.12f+(h-0.12f)*w;
}
static float snowDepth(float x,float z){
 float broad=0.47f+0.055f*std::sin(x*.24f+std::sin(z*.16f))*std::cos(z*.21f-x*.09f);
 float ripples=0.018f*std::sin(x*.51f+z*.29f)*std::cos(z*.43f-x*.21f);
 float d=std::max(0.40f,broad+ripples);
 float edge=.08f*std::sin(x*.73f+z*.41f)*std::sin(z*.57f-x*.29f);return d-0.11f*(1.0f-sstep(1.05f+edge,2.55f+edge,pathDist(x,z)));
}
static float snowSurface(float x,float z){return terrainHeight(x,z)+snowDepth(x,z);}

// ---------------------------------------------------------------- flat-shaded primitives
static void tri3(const float*a,const float*b,const float*c,const float*cen){
 float ux=b[0]-a[0],uy=b[1]-a[1],uz=b[2]-a[2],vx=c[0]-a[0],vy=c[1]-a[1],vz=c[2]-a[2];
 float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
 float l=std::sqrt(nx*nx+ny*ny+nz*nz);if(l<1e-6f)return;nx/=l;ny/=l;nz/=l;
 if(nx*(a[0]-cen[0])+ny*(a[1]-cen[1])+nz*(a[2]-cen[2])<0){nx=-nx;ny=-ny;nz=-nz;}
 glNormal3f(nx,ny,nz);glVertex3fv(a);glVertex3fv(b);glVertex3fv(c);
}
static void cube(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float a=1){
 const float x0=x-sx*.5f,x1=x+sx*.5f,y0=y-sy*.5f,y1=y+sy*.5f,z0=z-sz*.5f,z1=z+sz*.5f;
 const float v[6][4][3]={{{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}},{{x1,y0,z0},{x0,y0,z0},{x0,y1,z0},{x1,y1,z0}},
  {{x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0}},{{x1,y0,z1},{x1,y0,z0},{x1,y1,z0},{x1,y1,z1}},
  {{x0,y1,z1},{x1,y1,z1},{x1,y1,z0},{x0,y1,z0}},{{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}}};
 const float n[6][3]={{0,0,1},{0,0,-1},{-1,0,0},{1,0,0},{0,1,0},{0,-1,0}};
 glColor4f(r,g,b,a);glBegin(GL_QUADS);
 for(int f=0;f<6;++f){glNormal3fv(n[f]);for(int k=0;k<4;++k)glVertex3fv(v[f][k]);}
 glEnd();
}
static void cone(float cx,float cy,float cz,float r,float h,int sides,float rot,float cr,float cg,float cb,float under=.55f){
 float cen[3]={cx,cy+h*.3f,cz},apex[3]={cx,cy+h,cz};
 glBegin(GL_TRIANGLES);
 for(int i=0;i<sides;++i){
  float a0=rot+2*PI*i/sides,a1=rot+2*PI*(i+1)/sides;
  float p0[3]={cx+std::cos(a0)*r,cy,cz+std::sin(a0)*r},p1[3]={cx+std::cos(a1)*r,cy,cz+std::sin(a1)*r};
  float sh=1.0f+0.10f*std::sin(a0*2.0f+1.0f);
  glColor3f(cr*sh,cg*sh,cb*sh);tri3(p0,p1,apex,cen);
  glColor3f(cr*under,cg*under,cb*under);float bc[3]={cx,cy,cz};float below[3]={cx,cy-1,cz};tri3(p0,p1,bc,below);
 }
 glEnd();
}
static void prism(float cx,float y0,float cz,float r,float h,int sides,float cr,float cg,float cb){
 float cen[3]={cx,y0+h*.5f,cz};glColor3f(cr,cg,cb);glBegin(GL_TRIANGLES);
 for(int i=0;i<sides;++i){
  float a0=2*PI*i/sides,a1=2*PI*(i+1)/sides;
  float b0[3]={cx+std::cos(a0)*r,y0,cz+std::sin(a0)*r},b1[3]={cx+std::cos(a1)*r,y0,cz+std::sin(a1)*r};
  float t0[3]={b0[0],y0+h,b0[2]},t1[3]={b1[0],y0+h,b1[2]},tc[3]={cx,y0+h,cz};
  tri3(b0,b1,t1,cen);tri3(b0,t1,t0,cen);tri3(t0,t1,tc,cen);
 }
 glEnd();
}
static void spike(float bx,float by,float bz,float dx,float dy,float dz,float length,float radius,float cr,float cg,float cb){
 float dl=std::sqrt(dx*dx+dy*dy+dz*dz);dx/=dl;dy/=dl;dz/=dl;
 float ux=dy,uy=-dx,uz=0,ul=std::sqrt(ux*ux+uy*uy);if(ul<.001f){ux=1;uy=0;ul=1;}ux/=ul;uy/=ul;
 float vx=dy*uz-dz*uy,vy=dz*ux-dx*uz,vz=dx*uy-dy*ux;
 float t[3]={bx+dx*length,by+dy*length,bz+dz*length};
 float c0[3]={bx+ux*radius,by+uy*radius,bz+uz*radius},c1[3]={bx+vx*radius,by+vy*radius,bz+vz*radius};
 float c2[3]={bx-ux*radius,by-uy*radius,bz-uz*radius},c3[3]={bx-vx*radius,by-vy*radius,bz-vz*radius};
 float cen[3]={bx,by,bz};glColor3f(cr,cg,cb);glBegin(GL_TRIANGLES);
 tri3(c0,c1,t,cen);tri3(c1,c2,t,cen);tri3(c2,c3,t,cen);tri3(c3,c0,t,cen);glEnd();
}

 // Smooth procedural ellipsoid for characters. Geometry is generated at runtime:
 // 6 latitude bands x 12 segments, with analytic normals and no stored mesh/assets.
static void softBall(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float a=1){
 const int rings=9,sides=18;
 auto vertex=[&](float u,float v){
  const float nx=std::cos(v)*std::sin(u),ny=std::cos(u),nz=std::sin(v)*std::sin(u);
  const float nl=std::sqrt((nx/sx)*(nx/sx)+(ny/sy)*(ny/sy)+(nz/sz)*(nz/sz));
  glNormal3f((nx/sx)/nl,(ny/sy)/nl,(nz/sz)/nl);
  glVertex3f(x+nx*sx,y+ny*sy,z+nz*sz);
 };
 glColor4f(r,g,b,a);glBegin(GL_TRIANGLES);
 for(int j=0;j<rings;++j){
  float u0=PI*j/rings,u1=PI*(j+1)/rings;
  for(int i=0;i<sides;++i){
   float v0=2*PI*i/sides,v1=2*PI*(i+1)/sides;
   vertex(u0,v0);vertex(u1,v0);vertex(u1,v1);
   vertex(u0,v0);vertex(u1,v1);vertex(u0,v1);
  }
 }
 glEnd();
}

// Low-poly ellipsoid used by rocks, bushes and snow props.
static void facetedBall(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
 const int rings=5,sides=10;float center[3]={x,y,z};glColor3f(r,g,b);glBegin(GL_TRIANGLES);
 auto vertex=[&](float u,float v,float*out){
  out[0]=x+std::cos(v)*std::sin(u)*sx;
  out[1]=y+std::cos(u)*sy;
  out[2]=z+std::sin(v)*std::sin(u)*sz;
 };
 for(int j=0;j<rings;++j){float u0=PI*j/rings,u1=PI*(j+1)/rings;
  for(int i=0;i<sides;++i){float v0=2*PI*i/sides,v1=2*PI*(i+1)/sides;
   float a[3],b0[3],c[3],d[3];vertex(u0,v0,a);vertex(u1,v0,b0);vertex(u1,v1,c);vertex(u0,v1,d);
   tri3(a,b0,c,center);tri3(a,c,d,center);
  }
 }
 glEnd();
}
// ---------------------------------------------------------------- props
struct TreeInfo{float x,z,s;};
static TreeInfo trees[210];
static int treeCount=0;
static float lightsW[13*6]; // x,y,z,r,g,b per light (world)
static int lightCount=0;
static void addWorldLight(float x,float y,float z,float r,float g,float b){
 if(lightCount>=13)return;
 float*L=&lightsW[lightCount++*6];L[0]=x;L[1]=y;L[2]=z;L[3]=r;L[4]=g;L[5]=b;
}

static void pine(float x,float z,float s,float rot){
 float y=snowSurface(x,z)-0.15f;
 prism(x,y,z,.16f*s,.9f*s,6,.30f,.20f,.16f);
 const int T=4;float yy=y+.55f*s;
 for(int i=0;i<T;++i){
  float k=float(i)/(T-1);float r=(1.35f-.82f*k)*s,h=(1.45f-.25f*k)*s;
  float gr=.11f+.05f*k,gg=.27f+.08f*k,gb=.25f+.04f*k;
  cone(x,yy,z,r,h,7,rot+i*.7f,gr,gg,gb,.50f);
  // snow resting on the upper half of each tier
  cone(x,yy+h*.40f,z,r*.60f*1.04f,h*.60f*1.01f,7,rot+i*.7f,.94f,.96f,1.0f,.80f);
  yy+=h*.58f;
 }
}
static void rock(float x,float z,float s){
 float y=snowSurface(x,z);
 facetedBall(x,y+.10f*s,z,.55f*s,.42f*s,.50f*s,.42f,.44f,.54f);
 facetedBall(x,y+.34f*s,z,.40f*s,.20f*s,.37f*s,.95f,.97f,1.0f);
}
static void bush(float x,float z,float s){
 float y=snowSurface(x,z);
 facetedBall(x,y+.22f*s,z,.62f*s,.42f*s,.60f*s,.16f,.34f,.28f);
 facetedBall(x,y+.50f*s,z,.50f*s,.20f*s,.48f*s,.95f,.97f,1.0f);
}
static void lamp(float x,float z){
 float y=snowSurface(x,z)-.1f;
 prism(x,y,z,.10f,3.1f,6,.16f,.18f,.25f);
 cube(x,y+.12f,z,.34f,.24f,.34f,.20f,.22f,.30f);
 cube(x,y+3.28f,z,.42f,.46f,.42f,1.0f,.74f,.38f,.10f);             // emissive lantern
 cube(x,y+3.55f,z,.58f,.10f,.58f,.16f,.18f,.25f);
 cone(x,y+3.58f,z,.46f,.28f,4,PI*.25f,.95f,.97f,1.0f,.7f);        // snow cap
 addWorldLight(x,y+3.2f,z,1.0f,.70f,.36f);
}
static void mailbox(float x,float z,float yaw){
 float y=snowSurface(x,z);glPushMatrix();glTranslatef(x,y,z);glRotatef(yaw*57.29578f,0,1,0);
 prism(0,-.1f,0,.06f,1.0f,5,.36f,.26f,.2f);cube(0,1.08f,0,.34f,.26f,.5f,.82f,.22f,.2f);cube(0,1.23f,0,.30f,.07f,.46f,.95f,.97f,1.0f);
 cube(.2f,1.18f,.1f,.04f,.22f,.04f,.95f,.8f,.2f);glPopMatrix();
}
static void crate(float x,float z,float yaw,float s,float cr,float cg,float cb){
 float y=snowSurface(x,z);glPushMatrix();glTranslatef(x,y,z);glRotatef(yaw*57.29578f,0,1,0);
 cube(0,.32f*s,0,.64f*s,.64f*s,.64f*s,cr,cg,cb);
 cube(0,.32f*s,0,.67f*s,.09f*s,.67f*s,.92f,.84f,.62f);cube(0,.32f*s,0,.09f*s,.67f*s,.67f*s,.92f,.84f,.62f);
 cube(0,.66f*s,0,.62f*s,.06f*s,.62f*s,.95f,.97f,1.0f);glPopMatrix();
}
static void snowman(float x,float z){
 float y=snowSurface(x,z);
 facetedBall(x,y+.45f,z,.62f,.52f,.62f,.96f,.98f,1.0f);facetedBall(x,y+1.18f,z,.46f,.42f,.46f,.96f,.98f,1.0f);
 facetedBall(x,y+1.78f,z,.34f,.32f,.34f,.97f,.99f,1.0f);
 for(int s=-1;s<=1;s+=2)facetedBall(x+s*.12f,y+1.86f,z+.29f,.045f,.045f,.03f,.08f,.08f,.1f);
 spike(x,y+1.76f,z+.30f,0,-.05f,1,.42f,.05f,.95f,.45f,.12f);
 facetedBall(x,y+1.46f,z,.40f,.08f,.40f,.78f,.18f,.22f);
 cube(x,y+2.05f,z,.42f,.04f,.42f,.14f,.14f,.2f);cube(x,y+2.22f,z,.30f,.30f,.30f,.14f,.14f,.2f);
 for(int i=0;i<3;++i)facetedBall(x,y+.95f-i*.24f,z+.58f-i*.06f,.05f,.05f,.04f,.1f,.1f,.12f);
}
static void drawHouse(int i){
 const House&H=houses[i];float y=snowSurface(H.x,H.z);
 glPushMatrix();glTranslatef(H.x,y,H.z);glRotatef(houseYaw(i)*57.29578f,0,1,0);
 const float W=H.w,D=H.d,B=.34f,Ht=H.h,top=B+Ht;
 cube(0,-.25f,0,W+.2f,1.2f,D+.2f,.40f,.42f,.50f);                         // stone footing
 cube(0,B+Ht*.5f,0,W,Ht,D,H.wall[0],H.wall[1],H.wall[2]);                // walls
 cube(0,B+.06f,D*.5f+.01f,W+.04f,.12f,.04f,H.wall[0]*.75f,H.wall[1]*.75f,H.wall[2]*.75f);
  for(int row=0;row<5;++row){
   float sy=B+.42f+row*.43f;
   cube(0,sy,D*.5f+.035f,W-.18f,.035f,.045f,H.wall[0]*.86f,H.wall[1]*.86f,H.wall[2]*.86f);
  }
  for(int edge=-1;edge<=1;edge+=2)
   cube(edge*(W*.5f-.12f),B+Ht*.5f,D*.5f+.06f,.18f,Ht-.12f,.10f,.91f,.84f,.70f);
 const float o=.55f,rh=1.55f,E=D*.5f+o,L=std::sqrt(E*E+rh*rh),al=std::atan2(rh,E)*57.29578f;
 // gable ends
 {float cen[3]={0,top+.4f,0};glColor3f(H.wall[0]*.92f,H.wall[1]*.92f,H.wall[2]*.92f);glBegin(GL_TRIANGLES);
  for(int s=-1;s<=1;s+=2){float a[3]={s*W*.5f,top,D*.5f},b[3]={s*W*.5f,top,-D*.5f},c[3]={s*W*.5f,top+rh*(D*.5f/E),0};tri3(a,b,c,cen);}glEnd();}
 for(int s=-1;s<=1;s+=2){                                                 // roof slabs + snow
  glPushMatrix();glTranslatef(0,top+rh*.5f,s*E*.5f);glRotatef(s*al,1,0,0);
  cube(0,.07f,0,W+2*o,.14f,L,H.roof[0],H.roof[1],H.roof[2]);
  cube(0,.23f,0,W+2*o-.10f,.20f,L-.10f,.95f,.97f,1.0f);
  glPopMatrix();
 }
 cube(0,top+rh+.18f,0,W+2*o-.10f,.16f,.34f,.96f,.98f,1.0f);
 // chimney
 cube(W*.26f,top+rh*.7f+.4f,-D*.12f,.55f,1.5f,.55f,.50f,.28f,.26f);cube(W*.26f,top+rh*.7f+1.2f,-D*.12f,.72f,.14f,.72f,.95f,.97f,1.0f);
 // door
 cube(0,B+.60f,D*.5f+.02f,.95f,1.2f,.08f,.30f,.20f,.17f);cube(.30f,B+.58f,D*.5f+.07f,.07f,.07f,.05f,.9f,.75f,.3f);
 cube(0,B+1.28f,D*.5f+.05f,1.2f,.12f,.16f,.95f,.97f,1.0f);
 cube(0,B+.05f,D*.5f+.55f,1.7f,.18f,1.0f,.93f,.95f,1.0f);
 // glowing windows (alpha < 1 = emissive)
 for(int s=-1;s<=1;s+=2){
  float wx=s*W*.30f,wy=B+Ht*.58f;
  cube(wx,wy,D*.5f+.02f,1.12f,1.12f,.05f,.96f,.93f,.88f);
  cube(wx,wy,D*.5f+.045f,.92f,.92f,.04f,1.0f,.76f,.40f,.12f);
  cube(wx,wy,D*.5f+.07f,.07f,.94f,.03f,.30f,.22f,.18f);cube(wx,wy,D*.5f+.07f,.94f,.07f,.03f,.30f,.22f,.18f);
  cube(wx,wy-.62f,D*.5f+.10f,1.25f,.10f,.22f,.95f,.97f,1.0f);
  cube(s*W*.5f+s*.02f,wy,0,.05f,.9f,.9f,1.0f,.76f,.40f,.12f);          // side window
 }
 glPopMatrix();
 float lx,lz;doorPos(i,1.6f,lx,lz);addWorldLight(lx,y+1.7f,lz,1.0f,.60f,.28f);
 float mx=H.x+std::sin(houseYaw(i))*(D*.5f+1.5f)+std::cos(houseYaw(i))*(W*.5f+.2f);
 float mz=H.z+std::cos(houseYaw(i))*(D*.5f+1.5f)-std::sin(houseYaw(i))*(W*.5f+.2f);
 mailbox(mx,mz,houseYaw(i));
}
static void drawApartment(const CityBlock&B){
 float y=snowSurface(B.x,B.z),W=B.w,D=B.d,H=B.h;
 cube(B.x,y+H*.5f,B.z,W,H,D,B.r,B.g,B.b);
 cube(B.x,y+.22f,B.z,W+.35f,.44f,D+.35f,.31f,.32f,.34f);
 for(int edge=-1;edge<=1;edge+=2)
  cube(B.x+edge*(W*.5f-.16f),y+H*.51f,B.z+D*.5f+.055f,.22f,H-.42f,.12f,B.r*.78f,B.g*.78f,B.b*.78f);
 for(int floor=0;floor<3;++floor){
  float wy=y+1.65f+floor*2.15f;
  cube(B.x,wy-.72f,B.z+D*.5f+.045f,W-.30f,.11f,.10f,.88f,.84f,.75f);
  for(int side=-1;side<=1;++side){
   float wx=B.x+side*W*.31f;
   cube(wx,wy,B.z+D*.5f+.075f,1.42f,1.32f,.12f,.18f,.22f,.25f);
   cube(wx,wy,B.z+D*.5f+.15f,1.12f,1.02f,.045f,.78f,.69f,.50f,.12f);
   cube(wx,wy,B.z+D*.5f+.19f,.075f,1.05f,.035f,.24f,.27f,.29f);
   cube(wx,wy,B.z+D*.5f+.19f,1.15f,.075f,.035f,.24f,.27f,.29f);
   cube(wx,wy-.78f,B.z+D*.5f+.43f,1.55f,.13f,.82f,.42f,.40f,.36f);
   for(int q=-1;q<=1;++q)cube(wx+q*.58f,wy-.39f,B.z+D*.5f+.79f,.055f,.65f,.055f,.22f,.25f,.27f);
   cube(wx,wy-.12f,B.z+D*.5f+.79f,1.22f,.055f,.055f,.22f,.25f,.27f);
  }
  for(int side=-1;side<=1;++side){
   float wz=B.z+side*D*.30f;
   cube(B.x+W*.5f+.075f,wy,wz,.12f,1.32f,1.42f,.18f,.22f,.25f);
   cube(B.x+W*.5f+.15f,wy,wz,.045f,1.02f,1.12f,.74f,.66f,.47f,.10f);
  }
 }
 cube(B.x,y+H+.12f,B.z,W+.55f,.26f,D+.55f,.34f,.35f,.36f);
 cube(B.x,y+H+.28f,B.z,W+.25f,.08f,D+.25f,.94f,.96f,.98f);
 cube(B.x,y+1.05f,B.z+D*.5f+.10f,1.05f,2.1f,.12f,.20f,.22f,.24f);
 cube(B.x,y+2.25f,B.z+D*.5f+.38f,2.0f,.18f,.8f,.35f,.37f,.38f);
 cube(B.x-1.0f,y+2.05f,B.z+D*.5f+.22f,.16f,.34f,.10f,.96f,.72f,.35f,.08f);
 cube(B.x+1.0f,y+2.05f,B.z+D*.5f+.22f,.16f,.34f,.10f,.96f,.72f,.35f,.08f);
}

// ---------------------------------------------------------------- compact DZT1 game textures
static GLuint shopSignTexture=0;
static unsigned dztU16(const unsigned char*b,std::size_t p){
 return unsigned(b[p])|(unsigned(b[p+1])<<8);
}
static bool decodeDZT1(const unsigned char*b,std::size_t size,int&w,int&h,unsigned char*&rgba){
 rgba=nullptr;if(size<10||b[0]!='D'||b[1]!='Z'||b[2]!='T'||b[3]!='1')return false;
 w=int(dztU16(b,4));h=int(dztU16(b,6));unsigned colors=dztU16(b,8);
 if(w<1||h<1||w>4096||h>4096||colors<1)return false;
 const std::size_t pixels=std::size_t(w)*std::size_t(h),paletteEnd=10+std::size_t(colors)*4;
 if(paletteEnd>size||pixels>0xFFFFFFFFu/4u)return false;
 unsigned char*out=(unsigned char*)HeapAlloc(GetProcessHeap(),0,pixels*4);if(!out)return false;
 std::size_t p=paletteEnd,done=0;
 while(p+3<=size&&done<pixels){
  unsigned count=b[p++],index=unsigned(b[p])|(unsigned(b[p+1])<<8);p+=2;
  if(!count||index>=colors||count>pixels-done){HeapFree(GetProcessHeap(),0,out);return false;}
  const unsigned char*c=b+10+std::size_t(index)*4;
  for(unsigned i=0;i<count;++i){unsigned char*d=out+(done++)*4;d[0]=c[0];d[1]=c[1];d[2]=c[2];d[3]=c[3];}
 }
 if(done!=pixels||p!=size){HeapFree(GetProcessHeap(),0,out);return false;}
 rgba=out;return true;
}
static void loadShopSignTexture(){
 char path[MAX_PATH]{};DWORD n=GetModuleFileNameA(nullptr,path,MAX_PATH);if(!n||n>=MAX_PATH)return;
 char*slash=std::strrchr(path,'\\');if(!slash)return;slash[1]=0;
 const char*relative="textures\\shop_sign.dztx";if(std::strlen(path)+std::strlen(relative)>=MAX_PATH)return;
 std::size_t pathLen=std::strlen(path);std::memcpy(path+pathLen,relative,std::strlen(relative)+1);
 HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return;
 LARGE_INTEGER length{};if(!GetFileSizeEx(file,&length)||length.QuadPart<10||length.QuadPart>64ll*1024ll*1024ll){CloseHandle(file);return;}
 std::size_t size=std::size_t(length.QuadPart);unsigned char*bytes=(unsigned char*)HeapAlloc(GetProcessHeap(),0,size);
 if(!bytes){CloseHandle(file);return;}
 DWORD got=0;BOOL readOk=ReadFile(file,bytes,(DWORD)size,&got,nullptr);CloseHandle(file);
 if(!readOk||got!=size){HeapFree(GetProcessHeap(),0,bytes);return;}
 int w=0,h=0;unsigned char*pixels=nullptr;bool valid=decodeDZT1(bytes,size,w,h,pixels);HeapFree(GetProcessHeap(),0,bytes);if(!valid)return;
 glGenTextures(1,&shopSignTexture);glBindTexture(GL_TEXTURE_2D,shopSignTexture);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x2901);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x2901);
 glPixelStorei(GL_UNPACK_ALIGNMENT,1);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
 HeapFree(GetProcessHeap(),0,pixels);glBindTexture(GL_TEXTURE_2D,0);
}
static void texturedFrontQuad(float x0,float y0,float x1,float y1,float z){
 if(!shopSignTexture)return;
 glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT);
 glEnable(GL_TEXTURE_2D);glColor4f(1,1,1,.999f);
 glBegin(GL_QUADS);glNormal3f(0,0,1);
 glTexCoord2f(0,1);glVertex3f(x0,y0,z);glTexCoord2f(1,1);glVertex3f(x1,y0,z);
 glTexCoord2f(1,0);glVertex3f(x1,y1,z);glTexCoord2f(0,0);glVertex3f(x0,y1,z);
 glEnd();glPopAttrib();
}

static void drawShop(const CityBlock&B,int index){
 float y=snowSurface(B.x,B.z);
 cube(B.x,y+B.h*.5f,B.z,B.w,B.h,B.d,B.r,B.g,B.b);
 cube(B.x,y+.22f,B.z,B.w+.25f,.44f,B.d+.25f,.30f,.29f,.27f);
 cube(B.x,y+B.h+.13f,B.z,B.w+.42f,.24f,B.d+.42f,.31f,.32f,.34f);
 cube(B.x,y+1.34f,B.z+B.d*.5f+.045f,B.w*.82f,1.92f,.12f,.19f,.20f,.19f);
 cube(B.x-.85f,y+1.35f,B.z+B.d*.5f+.12f,1.22f,1.55f,.05f,.65f,.78f,.78f,.18f);
 cube(B.x+.85f,y+1.35f,B.z+B.d*.5f+.12f,1.22f,1.55f,.05f,.65f,.78f,.78f,.18f);
 cube(B.x,y+1.35f,B.z+B.d*.5f+.16f,.12f,1.62f,.08f,.24f,.19f,.15f);
 cube(B.x,y+B.h-.48f,B.z+B.d*.5f+.18f,B.w*.96f,.54f,.24f,.34f,.20f,.15f);
 cube(B.x,y+B.h-.48f,B.z+B.d*.5f+.32f,B.w*.72f,.58f,.04f,.96f,.83f,.63f);
 texturedFrontQuad(B.x-B.w*.36f,y+B.h-.77f,B.x+B.w*.36f,y+B.h-.19f,B.z+B.d*.5f+.343f);
 cube(B.x,y+2.42f,B.z+B.d*.5f+.36f,B.w*.94f,.20f,.82f,.82f,.43f,.27f);
 for(int i=-3;i<=3;++i)cube(B.x+i*.82f,y+2.31f,B.z+B.d*.5f+.43f,.32f,.10f,.86f,(i&1)?.94f:.72f,(i&1)?.84f:.42f,(i&1)?.68f:.30f);
 cube(B.x-B.w*.36f,y+.72f,B.z+B.d*.5f+.16f,.72f,1.44f,.16f,.29f,.22f,.18f);
 cube(B.x+B.w*.38f,y+3.0f,B.z+B.d*.5f+.55f,.85f,.62f,.12f,.77f,.58f,.31f);
 cube(B.x+B.w*.38f,y+3.0f,B.z+B.d*.5f+.64f,.62f,.38f,.04f,.94f,.85f,.67f);
 cube(B.x-B.w*.48f,y+2.55f,B.z+B.d*.5f+.30f,.18f,.38f,.18f,.96f,.70f,.34f,.08f);
 if(index==4){cube(B.x,y+B.h+.48f,B.z+B.d*.5f+.34f,B.w*.92f,.16f,.92f,.40f,.25f,.17f);cube(B.x,y+B.h+1.05f,B.z+B.d*.5f+.82f,1.45f,.86f,.18f,.31f,.20f,.14f);cube(B.x,y+B.h+1.05f,B.z+B.d*.5f+.94f,1.05f,.48f,.04f,.91f,.80f,.63f);facetedBall(B.x-.18f,y+B.h+1.08f,B.z+B.d*.5f+.98f,.22f,.28f,.07f,.93f,.83f,.65f);cube(B.x+.35f,y+B.h+1.10f,B.z+B.d*.5f+.98f,.34f,.22f,.08f,.30f,.19f,.13f);for(int i=0;i<3;++i){float x=B.x-2.65f+i*2.65f;cube(x,y+.42f,B.z+B.d*.5f+.72f,.90f,.72f,.88f,.40f,.25f,.16f);cube(x,y+.82f,B.z+B.d*.5f+.72f,.94f,.10f,.92f,.68f,.47f,.29f);cube(x,y+1.28f,B.z+B.d*.5f+.72f,.08f,.82f,.08f,.25f,.16f,.11f);facetedBall(x,y+1.72f,B.z+B.d*.5f+.72f,.48f,.42f,.45f,.36f,.23f,.16f);}}else if(index==2){cube(B.x,y+B.h+.48f,B.z+B.d*.5f+.34f,B.w*.92f,.16f,.92f,.28f,.43f,.48f);for(int k=-3;k<=3;++k)cube(B.x+k*.46f,y+B.h+.37f,B.z+B.d*.5f+.78f,.22f,.28f,.08f,(k&1)?.88f:.96f,(k&1)?.86f:.93f,(k&1)?.72f:.78f);cube(B.x,y+B.h+1.05f,B.z+B.d*.5f+.82f,1.35f,.86f,.18f,.25f,.31f,.29f);facetedBall(B.x-.12f,y+B.h+1.08f,B.z+B.d*.5f+.94f,.42f,.20f,.08f,.72f,.80f,.76f);spike(B.x+.27f,y+B.h+1.08f,B.z+B.d*.5f+.94f,1,0,0,.38f,.16f,.72f,.80f,.76f);for(int i=0;i<3;++i){float x=B.x-2.8f+i*2.8f;cube(x,y+.34f,B.z+B.d*.5f+.65f,.82f,.68f,.78f,.48f,.32f,.20f);cube(x,y+.70f,B.z+B.d*.5f+.65f,.86f,.08f,.82f,.72f,.54f,.34f);}}else if(index==3){cube(B.x,y+B.h+.48f,B.z+B.d*.5f+.34f,B.w*.92f,.16f,.92f,.31f,.48f,.30f);for(int k=-3;k<=3;++k)cube(B.x+k*.46f,y+B.h+.37f,B.z+B.d*.5f+.78f,.22f,.28f,.08f,(k&1)?.74f:.91f,(k&1)?.83f:.72f,.38f);cube(B.x,y+B.h+1.05f,B.z+B.d*.5f+.82f,1.35f,.86f,.18f,.31f,.40f,.25f);cube(B.x,y+B.h+1.05f,B.z+B.d*.5f+.94f,.95f,.48f,.04f,.78f,.83f,.62f);for(int i=0;i<3;++i){float x=B.x-2.8f+i*2.8f;cube(x,y+.34f,B.z+B.d*.5f+.65f,.82f,.68f,.78f,.48f,.32f,.20f);cube(x,y+.70f,B.z+B.d*.5f+.65f,.86f,.08f,.82f,.72f,.54f,.34f);}}else if(index==5){
  cube(B.x,y+B.h+.48f,B.z+B.d*.5f+.34f,B.w*.94f,.18f,.96f,.27f,.20f,.16f);
  cube(B.x,y+B.h+1.05f,B.z+B.d*.5f+.84f,1.75f,.88f,.18f,.23f,.16f,.12f);
  cube(B.x,y+B.h+1.08f,B.z+B.d*.5f+.96f,1.35f,.52f,.035f,.88f,.73f,.48f);
  for(int i=-3;i<=3;++i){float x=B.x+i*.46f;cube(x,y+B.h+.39f,B.z+B.d*.5f+.82f,.24f,.28f,.09f,(i&1)?.68f:.82f,.36f,.20f);}
  for(int side=-1;side<=1;side+=2){cube(B.x+side*2.45f,y+1.12f,B.z+B.d*.5f+.48f,.16f,1.65f,.16f,.30f,.19f,.13f);facetedBall(B.x+side*2.45f,y+2.10f,B.z+B.d*.5f+.48f,.34f,.28f,.34f,1.0f,.68f,.36f);}
 }
}
static void drawInteriorShelf(float x,float z,float w){
 glPushMatrix();glTranslatef(x,0,z);
 cube(0,1.20f,-.18f,w,2.4f,.16f,.34f,.25f,.19f);
 for(int k=0;k<4;++k){
  float y=.28f+k*.58f;
  cube(0,y,0,w,.09f,.62f,.48f,.36f,.25f);
  for(int j=0;j<5;++j){
   float xx=-w*.40f+j*w*.20f;
   float h=.24f+.08f*float((j+k)%3);
   float cr=(j%3==0)?.72f:((j%3==1)?.48f:.78f);
   float cg=(k%2==0)?.27f:.52f,cb=(j%2==0)?.18f:.34f;
   cube(xx,y+.08f+h*.5f,.12f,.16f,h,.20f,cr,cg,cb);
   cube(xx,y+.08f+h+.025f,.12f,.17f,.035f,.21f,.88f,.76f,.55f);
  }
 }
 glPopMatrix();
}
// Home furniture is stored as compact transform records so a later editor can move,
// rotate, remove and save placements without changing the room renderer.
struct HomeDecoration{int type;float x,z,yaw,scale;};
static HomeDecoration homeDecorations[12]={{0,-4.75f,2.1f,0,1.0f},{1,5.45f,-2.8f,0,1.0f},{2,-2.55f,-4.68f,0,1.0f}};
static int homeDecorationCount=3;
static void drawHomeDecorations(){for(int i=0;i<homeDecorationCount;++i){const HomeDecoration&d=homeDecorations[i];glPushMatrix();glTranslatef(d.x,0,d.z);glRotatef(d.yaw,0,1,0);glScalef(d.scale,d.scale,d.scale);if(d.type==0){cube(0,.35f,0,.42f,.70f,.42f,.42f,.22f,.15f);facetedBall(0,.92f,0,.42f,.58f,.42f,.20f,.42f,.25f);facetedBall(-.22f,1.12f,.08f,.25f,.36f,.24f,.27f,.52f,.30f);}else if(d.type==1){cube(0,1.05f,0,.10f,2.1f,.10f,.28f,.22f,.17f);facetedBall(0,2.18f,0,.34f,.28f,.34f,.94f,.72f,.43f);}else if(d.type==2){cube(0,2.15f,0,1.25f,.92f,.08f,.30f,.22f,.16f);cube(0,2.15f,-.05f,1.08f,.75f,.025f,.65f,.73f,.65f);facetedBall(-.18f,2.08f,-.08f,.22f,.25f,.035f,.38f,.52f,.40f);}glPopMatrix();}}
static void drawInteriorRoom(){
 const float wallH=3.55f;
 // Worn floor, dark skirting and plaster walls. The open front keeps the whole room readable.
 cube(0,-.16f,0,12.0f,.30f,10.0f,.34f,.32f,.31f);
 for(int i=-5;i<=5;++i)cube(float(i),.002f,0,.018f,.012f,9.7f,.48f,.45f,.42f);
 if(interiorKind==1){
  cube(0,wallH*.5f,-5.0f,12.0f,wallH,.22f,.48f,.43f,.34f);
  cube(-6,wallH*.5f,0,.22f,wallH,10.0f,.42f,.39f,.32f);
  cube(6,wallH*.5f,0,.22f,wallH,10.0f,.42f,.39f,.32f);
  cube(-3.65f,wallH*.5f,5.0f,4.7f,wallH,.22f,.46f,.41f,.33f);
  cube(3.65f,wallH*.5f,5.0f,4.7f,wallH,.22f,.46f,.41f,.33f);
  cube(0,3.40f,5.0f,2.55f,.30f,.24f,.46f,.41f,.33f);
  cube(-1.28f,1.72f,4.91f,.16f,3.45f,.30f,.25f,.22f,.18f);
  cube(1.28f,1.72f,4.91f,.16f,3.45f,.30f,.25f,.22f,.18f);
   // Open ceiling: the shop is intentionally roofless.
  // Old fluorescent fixtures and a warm counter lamp.
  cube(-2.2f,3.20f,-.8f,2.0f,.08f,.32f,.88f,.78f,.56f);
  cube(2.4f,3.20f,-2.0f,1.5f,.08f,.30f,.88f,.78f,.56f);
  // Back-wall display and shelves.
  cube(0,2.82f,-4.82f,4.8f,.48f,.08f,.58f,.20f,.15f);
  cube(0,2.82f,-4.75f,4.2f,.27f,.04f,.91f,.78f,.58f);
  drawInteriorShelf(-3.55f,-4.18f,2.0f);
  drawInteriorShelf(0,-4.18f,2.0f);
  drawInteriorShelf(3.55f,-4.18f,2.0f);
  // Refrigerated cases along the left wall.
  for(int i=0;i<2;++i){
   float z=-2.2f+i*2.35f;
   cube(-5.18f,1.25f,z,1.25f,2.5f,1.55f,.31f,.37f,.39f);
   cube(-4.52f,1.30f,z, .055f,2.12f,1.25f,.32f,.57f,.62f);
   cube(-4.48f,1.30f,z,.035f,1.92f,1.06f,.55f,.70f,.70f);
   for(int k=0;k<4;++k)cube(-4.43f,.48f+k*.48f,z,.045f,.035f,1.05f,.82f,.78f,.63f);
  }
  // Long checkout counter and broad display surface.
  cube(0,.62f,.35f,7.45f,1.18f,2.55f,.49f,.31f,.21f);
  cube(0,1.24f,.35f,7.62f,.14f,2.72f,.68f,.51f,.35f);
  for(int side=-1;side<=1;side+=2)for(int z=-1;z<=1;z+=2)cube(side*3.48f,.64f,.35f+z*.98f,.16f,1.22f,.16f,.34f,.23f,.16f);
  cube(1.35f,1.43f,.12f,.62f,.30f,.48f,.24f,.25f,.25f);
  cube(1.35f,1.60f,.05f,.40f,.10f,.30f,.16f,.20f,.22f);
  cube(-1.45f,1.36f,.25f,.52f,.18f,.35f,.83f,.72f,.52f);
  // Crates and a small stack of goods make the shop feel used.
  cube(-3.8f,.32f,1.35f,.78f,.64f,.78f,.53f,.34f,.22f);
  cube(-3.8f,.68f,1.35f,.82f,.08f,.82f,.70f,.52f,.34f);
  cube(3.9f,.38f,1.0f,.72f,.76f,.72f,.42f,.29f,.20f);
  cube(3.9f,.82f,1.0f,.76f,.10f,.76f,.72f,.55f,.34f);
  // A faded poster on the right-hand wall.
  cube(5.84f,2.25f,-2.7f,.035f,.92f,1.25f,.72f,.62f,.45f);
  cube(5.81f,2.25f,-2.7f,.035f,.72f,1.02f,.42f,.48f,.42f);
 }else if(interiorKind==4){
  cube(0,wallH*.5f,-5.0f,12,wallH,.22f,.34f,.46f,.47f);cube(-6,wallH*.5f,0,.22f,wallH,10,.30f,.40f,.42f);cube(6,wallH*.5f,0,.22f,wallH,10,.30f,.40f,.42f);cube(-3.65f,wallH*.5f,5,4.7f,wallH,.22f,.35f,.45f,.45f);cube(3.65f,wallH*.5f,5,4.7f,wallH,.22f,.35f,.45f,.45f);cube(0,3.4f,5,2.55f,.30f,.24f,.35f,.45f,.45f);cube(-1.28f,1.72f,4.91f,.16f,3.45f,.30f,.24f,.22f,.18f);cube(1.28f,1.72f,4.91f,.16f,3.45f,.30f,.24f,.22f,.18f);
  for(int k=0;k<3;++k){float y=.62f+k*.82f;cube(0,y,-4.62f,8.8f,.12f,.62f,.42f,.30f,.20f);for(int j=0;j<9;++j){float x=-3.9f+j*.97f;cube(x,y+.25f,-4.45f,.48f,.42f,.34f,(j%3==0)?.72f:.34f,(j%3==1)?.56f:.42f,(j%3==2)?.34f:.48f);cube(x,y+.48f,-4.44f,.38f,.035f,.35f,.88f,.78f,.59f);}}
  cube(-4.65f,1.05f,-.35f,1.65f,2.05f,6.4f,.26f,.34f,.36f);cube(-4.65f,2.10f,-.35f,1.72f,.12f,6.5f,.62f,.78f,.78f);for(int i=0;i<5;++i){float z=-2.7f+i*1.15f;facetedBall(-4.60f,1.52f,z,.48f,.20f,.25f,(i&1)?.58f:.43f,.62f,.66f);spike(-4.95f,1.52f,z,-1,0,0,.28f,.12f,.58f,.67f,.68f);}
  cube(0,.62f,.45f,7.4f,1.18f,2.5f,.43f,.28f,.18f);cube(0,1.24f,.45f,7.55f,.14f,2.65f,.65f,.48f,.30f);cube(1.65f,1.43f,.25f,.62f,.30f,.48f,.28f,.31f,.31f);cube(1.65f,1.61f,.20f,.40f,.08f,.30f,.78f,.83f,.78f);
  for(int i=0;i<4;++i){float x=-2.7f+i*1.65f;facetedBall(x,1.43f,.60f,.54f,.16f,.22f,.48f+.08f*(i%2),.62f,.66f);spike(x-.42f,1.43f,.60f,-1,0,0,.28f,.11f,.62f,.72f,.72f);}
  for(int i=0;i<5;++i){float z=-3.25f+i*1.18f;glPushMatrix();glTranslatef(5.52f,1.75f,z);glRotatef(-13,0,0,1);cube(0,0,0,.055f,2.45f,.055f,.38f,.27f,.17f);cube(-.04f,-.72f,.08f,.22f,.18f,.12f,.72f,.57f,.34f);glPopMatrix();}
  cube(-4.35f,.35f,2.55f,1,.68f,1,.48f,.35f,.22f);cube(-4.35f,.72f,2.55f,1.04f,.08f,1.04f,.72f,.55f,.34f);for(int i=0;i<3;++i)cube(2.8f+i*.85f,2.55f,-4.72f,.46f,.55f,.10f,.72f,.76f,.68f);
  for(int side=-1;side<=1;side+=2){cube(side*4.8f,3.05f,-.5f,.28f,.16f,.42f,.22f,.23f,.24f);facetedBall(side*4.8f,2.91f,-.5f,.18f,.12f,.18f,1,.72f,.42f);}
 }else if(interiorKind==5){
   // Garden, seed and hand-tool shop: green-painted timber and practical displays.
   cube(0,wallH*.5f,-5,12,wallH,.22f,.39f,.48f,.34f);cube(-6,wallH*.5f,0,.22f,wallH,10,.34f,.43f,.32f);cube(6,wallH*.5f,0,.22f,wallH,10,.34f,.43f,.32f);cube(-3.65f,wallH*.5f,5,4.7f,wallH,.22f,.38f,.46f,.33f);cube(3.65f,wallH*.5f,5,4.7f,wallH,.22f,.38f,.46f,.33f);cube(0,3.4f,5,2.55f,.3f,.24f,.38f,.46f,.33f);
   for(int row=0;row<3;++row){float y=.72f+row*.88f;cube(0,y,-4.62f,9.0f,.12f,.62f,.42f,.29f,.18f);for(int j=0;j<10;++j){float x=-4.05f+j*.90f;float cr=(j%3==0)?.78f:((j%3==1)?.48f:.72f);cube(x,y+.27f,-4.48f,.48f,.48f,.12f,cr,.57f,.32f);cube(x,y+.27f,-4.40f,.28f,.22f,.025f,.88f,.78f,.56f);}}
   cube(5.48f,2.0f,-.5f,.12f,2.45f,8.4f,.30f,.35f,.25f);
   for(int i=0;i<7;++i){float z=-3.45f+i*1.12f;glPushMatrix();glTranslatef(5.20f,1.65f,z);glRotatef(-12,0,0,1);cube(0,0,0,.075f,2.15f,.075f,.57f,.37f,.20f);if(i%3==0){cube(-.12f,-.78f,0,.42f,.24f,.12f,.65f,.68f,.65f);cube(-.27f,-.78f,0,.13f,.24f,.13f,.65f,.68f,.65f);}else if(i%3==1)cube(-.02f,.88f,0,.40f,.22f,.13f,.62f,.65f,.62f);else cube(-.18f,-.78f,0,.44f,.14f,.12f,.68f,.70f,.66f);glPopMatrix();}
   for(int i=0;i<4;++i){float x=-4.3f+i*1.05f;cube(x,.42f,2.65f,.78f,.78f,.72f,.32f,.42f,.30f);cube(x,.83f,2.65f,.82f,.08f,.76f,.58f,.65f,.44f);for(int k=0;k<3;++k)cube(x-.20f+k*.20f,1.02f,2.65f,.12f,.28f,.12f,.23f,.47f,.23f);}
   cube(-4.65f,1.10f,-.3f,1.5f,2.1f,6.6f,.32f,.40f,.29f);for(int i=0;i<5;++i){float z=-2.7f+i*1.15f;cube(-4.6f,1.35f,z,.72f,.60f,.70f,.47f,.32f,.20f);cube(-4.6f,1.68f,z,.76f,.08f,.74f,.64f,.48f,.29f);}
   cube(0,.62f,.45f,7.4f,1.18f,2.5f,.43f,.30f,.19f);cube(0,1.24f,.45f,7.55f,.14f,2.65f,.66f,.50f,.32f);for(int i=0;i<6;++i)cube(-2.2f+i*.88f,1.40f,.62f,.48f,.30f,.10f,.72f,.63f,.38f);
   cube(-3.8f,.38f,1.8f,.82f,.76f,.82f,.47f,.31f,.18f);cube(3.8f,.38f,1.8f,.82f,.76f,.82f,.47f,.31f,.18f);
 }else if(interiorKind==6){
  // Warm neighbourhood cafe: timber walls, espresso bar, pastry case and small tables.
  cube(0,wallH*.5f,-5,12,wallH,.22f,.48f,.34f,.25f);cube(-6,wallH*.5f,0,.22f,wallH,10,.42f,.30f,.23f);cube(6,wallH*.5f,0,.22f,wallH,10,.42f,.30f,.23f);cube(-3.65f,wallH*.5f,5,4.7f,wallH,.22f,.48f,.34f,.25f);cube(3.65f,wallH*.5f,5,4.7f,wallH,.22f,.48f,.34f,.25f);cube(0,3.4f,5,2.55f,.30f,.24f,.48f,.34f,.25f);
  cube(0,.62f,-2.55f,8.5f,1.18f,1.45f,.35f,.20f,.13f);cube(0,1.25f,-2.55f,8.65f,.15f,1.58f,.67f,.48f,.30f);cube(-2.6f,1.55f,-3.15f,1.25f,.48f,.72f,.24f,.27f,.27f);cube(-2.6f,1.82f,-3.15f,.84f,.10f,.50f,.47f,.50f,.48f);cube(-1.35f,1.48f,-3.0f,.62f,.35f,.55f,.32f,.34f,.32f);
  cube(2.35f,1.48f,-3.05f,2.25f,.78f,1.0f,.55f,.65f,.62f,.24f);cube(2.35f,1.08f,-3.05f,2.35f,.12f,1.08f,.35f,.23f,.16f);for(int i=0;i<4;++i)facetedBall(1.55f+i*.52f,1.48f,-3.05f,.20f,.15f,.20f,.78f,.48f,.27f);
  cube(0,2.55f,-4.78f,3.8f,1.25f,.10f,.16f,.17f,.15f);cube(0,2.55f,-4.70f,3.5f,1.0f,.035f,.31f,.25f,.18f);for(int i=-1;i<=1;++i)cube(i*.88f,2.58f,-4.66f,.035f,.62f,.018f,.88f,.77f,.60f);
  for(int side=-1;side<=1;side+=2){float x=side*3.65f;cube(x,.42f,1.1f,1.65f,.78f,1.65f,.37f,.23f,.15f);cube(x,.84f,1.1f,1.72f,.10f,1.72f,.65f,.45f,.28f);cube(x,1.25f,1.1f,.08f,.78f,.08f,.27f,.18f,.12f);facetedBall(x,1.70f,1.1f,.46f,.40f,.44f,.42f,.27f,.18f);}
  for(int i=0;i<3;++i){float x=-3.5f+i*3.5f;cube(x,.44f,2.95f,1.10f,.12f,1.10f,.53f,.34f,.22f);cube(x,.85f,2.95f,.10f,.78f,.10f,.30f,.20f,.13f);facetedBall(x,1.55f,2.95f,.34f,.32f,.34f,.48f,.30f,.20f);}
  for(int i=-1;i<=1;++i){cube(i*3.2f,3.05f,-.6f,.24f,.12f,.24f,.24f,.18f,.12f);facetedBall(i*3.2f,2.88f,-.6f,.22f,.18f,.22f,1,.70f,.40f);}
 }else if(interiorKind==7){
  // A separate neighbourhood pub: dark timber, warm lamps, a long bar and snug seating.
  cube(0,wallH*.5f,-5,12,wallH,.22f,.30f,.22f,.18f);cube(-6,wallH*.5f,0,.22f,wallH,10,.27f,.19f,.16f);cube(6,wallH*.5f,0,.22f,wallH,10,.27f,.19f,.16f);cube(-3.65f,wallH*.5f,5,4.7f,wallH,.22f,.30f,.22f,.18f);cube(3.65f,wallH*.5f,5,4.7f,wallH,.22f,.30f,.22f,.18f);cube(0,3.4f,5,2.55f,.30f,.24f,.30f,.22f,.18f);
  cube(0,.66f,-2.85f,9.0f,1.28f,1.35f,.28f,.16f,.11f);cube(0,1.34f,-2.85f,9.2f,.16f,1.52f,.48f,.31f,.18f);
  cube(0,2.55f,-4.76f,8.7f,1.20f,.12f,.20f,.13f,.10f);for(int i=0;i<8;++i){float x=-3.55f+i*1.02f;cube(x,2.55f,-4.62f,.34f,.62f,.16f,.43f,.27f,.15f);facetedBall(x,2.98f,-4.60f,.18f,.16f,.16f,(i%2)?.60f:.78f,.35f,.19f);}
  for(int i=-2;i<=2;++i){float x=i*1.55f;cube(x,.48f,.25f,.76f,.12f,.76f,.42f,.27f,.16f);cube(x,.90f,.25f,.10f,.78f,.10f,.27f,.18f,.12f);facetedBall(x,1.42f,.25f,.32f,.32f,.32f,.38f,.24f,.15f);}
  cube(-4.85f,1.75f,-.65f,.10f,2.8f,7.5f,.22f,.15f,.12f);for(int i=0;i<5;++i){float z=-3.0f+i*1.2f;cube(-4.65f,1.65f,z,.28f,.48f,.25f,.58f,.35f,.18f);}
  for(int side=-1;side<=1;side+=2){cube(side*4.9f,3.05f,-.5f,.24f,.12f,.24f,.25f,.17f,.11f);facetedBall(side*4.9f,2.86f,-.5f,.23f,.18f,.23f,1.0f,.60f,.30f);}
 }else if(interiorKind==3){
  // Roofless garage workshop with a clear central aisle.
  cube(0,wallH*.5f,-5.0f,12.0f,wallH,.22f,.39f,.40f,.40f);
  cube(-6,wallH*.5f,0,.22f,wallH,10.0f,.34f,.35f,.36f);
  cube(6,wallH*.5f,0,.22f,wallH,10.0f,.34f,.35f,.36f);
  cube(-3.65f,wallH*.5f,5.0f,4.7f,wallH,.22f,.37f,.38f,.39f);
  cube(3.65f,wallH*.5f,5.0f,4.7f,wallH,.22f,.37f,.38f,.39f);
  cube(0,3.35f,5.0f,2.55f,.30f,.24f,.37f,.38f,.39f);
  cube(-1.28f,1.72f,4.91f,.16f,3.45f,.30f,.24f,.25f,.26f);
  cube(1.28f,1.72f,4.91f,.16f,3.45f,.30f,.24f,.25f,.26f);
  for(int i=-2;i<=2;++i)cube(float(i)*2.1f,.012f,0,.035f,.018f,8.7f,.63f,.58f,.45f);
  // Workbench, drawers and pegboard on the rear wall.
  cube(-2.0f,.62f,-3.65f,4.2f,1.15f,1.35f,.43f,.29f,.19f);
  cube(-2.0f,1.23f,-3.65f,4.35f,.14f,1.48f,.57f,.43f,.28f);
  for(int i=0;i<4;++i){
   cube(-3.48f+i*.98f,.62f,-2.94f,.78f,.42f,.035f,.29f,.20f,.14f);
   cube(-3.48f+i*.98f,.62f,-2.90f,.10f,.07f,.035f,.76f,.63f,.42f);
  }
  cube(-2.0f,2.25f,-4.78f,4.7f,1.45f,.12f,.42f,.34f,.25f);
  for(int i=0;i<8;++i){float x=-4.0f+i*.57f;cube(x,2.42f,-4.68f,.055f,.42f,.07f,.70f,.63f,.45f);cube(x+.13f,2.30f,-4.66f,.18f,.06f,.08f,.22f,.23f,.22f);}
  // Storage shelves with bins along the left wall.
  cube(-5.05f,1.45f,-1.25f,1.45f,2.9f,5.4f,.30f,.27f,.23f);
  for(int k=0;k<4;++k){float y=.35f+k*.72f;cube(-4.95f,y,-1.25f,1.55f,.09f,5.2f,.53f,.39f,.25f);for(int j=0;j<4;++j){float z=-3.25f+j*1.32f;cube(-4.88f,y+.30f,z,.82f,.48f,.82f,(j&1)?.36f:.55f,(k&1)?.40f:.31f,.22f);cube(-4.88f,y+.55f,z,.58f,.035f,.60f,.70f,.57f,.39f);}}
  // Utility sink, heater and wall-mounted tools.
  cube(5.05f,.75f,-2.8f,1.55f,1.5f,1.65f,.43f,.44f,.42f);
  cube(5.05f,1.53f,-2.8f,1.72f,.13f,1.82f,.65f,.66f,.61f);
  cube(5.05f,1.68f,-2.8f,.42f,.14f,.38f,.34f,.40f,.40f);
  cube(5.72f,1.35f,1.1f,.35f,1.65f,1.0f,.48f,.34f,.23f);
  for(int k=0;k<5;++k)cube(5.51f,.72f+k*.27f,1.1f,.045f,.035f,.72f,.72f,.62f,.47f);
  // Empty raised beds reserved for future cultivation gameplay.
  for(int i=0;i<2;++i){float x=-1.65f+i*3.35f;cube(x,.30f,1.35f,2.65f,.56f,2.45f,.40f,.25f,.15f);cube(x,.59f,1.35f,2.42f,.08f,2.22f,.20f,.16f,.11f);cube(x,.65f,1.35f,2.28f,.06f,2.08f,.28f,.22f,.15f);}
  // Exposed wall lamps; no ceiling geometry.
  for(int i=-1;i<=1;i+=2){cube(float(i)*4.8f,3.05f,-.5f,.28f,.16f,.42f,.22f,.23f,.24f);facetedBall(float(i)*4.8f,2.91f,-.5f,.18f,.12f,.18f,.95f,.72f,.42f);}
 }else{
  cube(0,wallH*.5f,-5.0f,12.0f,wallH,.22f,.57f,.49f,.39f);
  cube(-6,wallH*.5f,0,.22f,wallH,10.0f,.54f,.46f,.38f);
  cube(6,wallH*.5f,0,.22f,wallH,10.0f,.54f,.46f,.38f);
  cube(-3.65f,wallH*.5f,5.0f,4.7f,wallH,.22f,.57f,.49f,.39f);
  cube(3.65f,wallH*.5f,5.0f,4.7f,wallH,.22f,.57f,.49f,.39f);
  cube(0,3.40f,5.0f,2.55f,.30f,.24f,.57f,.49f,.39f);
  cube(-1.28f,1.72f,4.91f,.16f,3.45f,.30f,.34f,.28f,.22f);
  cube(1.28f,1.72f,4.91f,.16f,3.45f,.30f,.34f,.28f,.22f);
   // Open ceiling: the apartment is intentionally roofless.
  // Back window with a thick painted frame.
  cube(-2.6f,2.05f,-4.84f,2.65f,1.55f,.07f,.27f,.24f,.21f);
  cube(-2.6f,2.05f,-4.78f,2.35f,1.28f,.035f,.42f,.55f,.62f);
  cube(-2.6f,2.05f,-4.74f,.08f,1.30f,.025f,.25f,.22f,.18f);
  cube(-2.6f,2.05f,-4.74f,2.40f,.08f,.025f,.25f,.22f,.18f);
  // Rug and low table.
  cube(-.15f,.015f,.05f,4.0f,.035f,2.7f,.42f,.25f,.22f);
  cube(-.15f,.40f,.05f,1.85f,.18f,1.15f,.43f,.29f,.20f);
  for(int x=-1;x<=1;x+=2)for(int z=-1;z<=1;z+=2)
   cube(-.15f+x*.76f,.19f,.05f+z*.43f,.10f,.40f,.10f,.28f,.20f,.15f);
  // Sofa along the back-left side.
  cube(-3.65f,.52f,-2.7f,2.55f,.72f,1.05f,.38f,.25f,.22f);
  cube(-3.65f,1.02f,-3.12f,2.65f,.72f,.28f,.43f,.30f,.25f);
  for(int i=0;i<3;++i)cube(-4.45f+i*.8f,.92f,-2.55f,.72f,.42f,.72f,.55f,.40f,.33f);
  // Bed and bedside cabinet.
  cube(3.35f,.30f,-2.25f,2.55f,.48f,3.45f,.38f,.34f,.30f);
  cube(3.35f,.58f,-2.25f,2.48f,.18f,3.36f,.77f,.72f,.62f);
  cube(3.35f,.78f,-3.52f,2.5f,.38f,.42f,.48f,.39f,.31f);
  cube(4.95f,.48f,-4.0f,.72f,.88f,.72f,.39f,.28f,.20f);
  cube(4.95f,.95f,-4.0f,.78f,.08f,.78f,.68f,.54f,.38f);
  // Kitchen cabinets and a sink on the left wall.
  for(int i=0;i<3;++i){
   float z=-.4f+i*1.35f;
   cube(-5.05f,.52f,z,1.55f,1.02f,1.12f,.45f,.34f,.24f);
   cube(-4.23f,1.10f,z, .12f,.12f,1.20f,.68f,.61f,.48f);
   cube(-5.02f,1.10f,z,.08f,.82f,.78f,.30f,.24f,.19f);
   cube(-4.93f,1.10f,z,.05f,.12f,.12f,.82f,.76f,.62f);
  }
  cube(-4.96f,1.34f,-.4f,1.55f,.12f,1.2f,.60f,.58f,.52f);
  // Old television on a low stand; its picture is procedurally animated.
  cube(2.55f,.42f,-4.30f,2.25f,.72f,.72f,.24f,.22f,.20f);
  cube(2.55f,.84f,-4.30f,2.34f,.12f,.78f,.36f,.31f,.25f);
  cube(2.55f,2.10f,-4.57f,2.18f,1.52f,.22f,.10f,.105f,.11f);
  cube(2.55f,2.10f,-4.435f,1.92f,1.27f,.045f,.08f,.13f,.16f);
  {float q=gTime*.55f;float r=.18f+.16f*std::sin(q+tvChannel),g=.22f+.18f*std::sin(q*1.3f+2+tvChannel),b=.28f+.2f*std::sin(q*.8f+4+tvChannel);
   cube(2.55f,2.10f,-4.405f,1.78f,1.12f,.018f,r,g,b);
   if(tvChannel==0){cube(2.55f,2.25f,-4.39f,.68f,.36f,.012f,.75f,.63f,.39f);cube(2.55f,1.82f,-4.39f,1.35f,.07f,.012f,.83f,.80f,.67f);}
   else if(tvChannel==1){cube(2.30f,2.12f,-4.39f,.50f,.72f,.012f,.19f,.31f,.34f);cube(2.95f,2.12f,-4.39f,.72f,.72f,.012f,.62f,.47f,.31f);}
   else if(tvChannel==2){for(int k=0;k<5;++k)cube(1.95f+k*.30f,2.10f,-4.39f,.16f,1.0f,.012f,.25f+.12f*k,.28f+.07f*k,.34f+.08f*k);}
   else{cube(2.55f,2.1f,-4.39f,1.7f,.12f,.012f,.76f,.72f,.58f);cube(2.55f,2.1f,-4.38f,.12f,1.0f,.012f,.76f,.72f,.58f);}
  }
  // Wardrobe with two doors and small handles.
  cube(5.12f,1.25f,.45f,1.25f,2.5f,1.05f,.40f,.30f,.22f);
  cube(4.82f,1.25f,-.095f,.58f,2.25f,.045f,.48f,.36f,.27f);
  cube(5.42f,1.25f,-.095f,.58f,2.25f,.045f,.45f,.33f,.25f);
  cube(5.12f,1.25f,-.13f,.035f,2.28f,.055f,.28f,.22f,.17f);
  cube(5.30f,1.25f,-.16f,.035f,.16f,.035f,.82f,.68f,.48f);
  cube(4.94f,1.25f,-.16f,.035f,.16f,.035f,.82f,.68f,.48f);
  // Standing lamp.
  cube(-2.25f,2.42f,-.55f,.08f,.10f,.08f,.90f,.66f,.36f);
  cube(-2.25f,2.42f,-.55f,.08f,.10f,.08f,.90f,.66f,.36f);
  facetedBall(-2.25f,2.25f,-.55f,.24f,.22f,.24f,1.0f,.73f,.42f);
 }
 if(interiorKind==2)drawHomeDecorations();
 // Shared door threshold, frame and overhead timber beams.
 cube(0,.06f,4.95f,2.45f,.12f,.52f,.42f,.34f,.25f);
 cube(0,3.35f,-.02f,12.0f,.12f,.16f,.30f,.27f,.24f);
 cube(-5.82f,3.35f,0,.14f,.12f,9.8f,.30f,.27f,.24f);
 cube(5.82f,3.35f,0,.14f,.12f,9.8f,.30f,.27f,.24f);
}
static bool nearInteriorDoor(){
 if(interiorActive)return false;
 float best=3.0f;
 for(int i=0;i<NSHOP;++i){float dx=px-shops[i].x,dz=pz-(shops[i].z+shops[i].d*.5f+1.35f);best=std::min(best,std::sqrt(dx*dx+dz*dz));}
 for(int i=0;i<NH;++i){float x,z;doorPos(i,1.8f,x,z);float dx=px-x,dz=pz-z;best=std::min(best,std::sqrt(dx*dx+dz*dz));}
 if(garageRented)for(int i=0;i<9;++i){float x=24.0f+i*3.0f,z=-10.47f,dx=px-x,dz=pz-z;best=std::min(best,std::sqrt(dx*dx+dz*dz));}
 // Noticeboard interaction is handled separately from building doors.
  return best<3.0f;
}
static bool enterNearbyInterior(){
 if(interiorActive)return false;
 float best=3.0f;int kind=0;
 for(int i=0;i<NSHOP;++i){
  float dx=px-shops[i].x,dz=pz-(shops[i].z+shops[i].d*.5f+1.35f);
  float d=std::sqrt(dx*dx+dz*dz);if(d<best){best=d;kind=(i==2?4:(i==3?5:(i==4?6:(i==5?7:1))));}
 }
 for(int i=0;i<NH;++i){
  float x,z;doorPos(i,1.8f,x,z);float dx=px-x,dz=pz-z,d=std::sqrt(dx*dx+dz*dz);
  if(d<best){best=d;kind=2;}
 }
 if(garageRented)for(int i=0;i<9;++i){float x=24.0f+i*3.0f,z=-10.47f,dx=px-x,dz=pz-z,d=std::sqrt(dx*dx+dz*dz);if(d<best){best=d;kind=3;}}
 if(!kind)return false;
 savedOutsideX=px;savedOutsideZ=pz;savedOutsideFacing=facing;
 savedCamX=camX;savedCamZ=camZ;savedCamYaw=camYaw;savedCamYawT=camYawT;
 interiorKind=kind;interiorActive=true;
 px=0.0f;pz=3.65f;camX=px;camZ=pz;camVX=camVZ=moveVX=moveVZ=0;
 camYaw=camYawT=0;facing=0;walkWeight=runWeight=0;camRunBob=0;
 return true;
}
static void leaveInterior(){
 if(!interiorActive)return;
 interiorActive=false;interiorKind=0;
 px=savedOutsideX;pz=savedOutsideZ;facing=savedOutsideFacing;
 camX=savedCamX;camZ=savedCamZ;camYaw=savedCamYaw;camYawT=savedCamYawT;
 camVX=camVZ=moveVX=moveVZ=0;walkWeight=runWeight=0;camRunBob=0;
}
static void performInteraction(){
 if(transitionActive||sleepActive||shopBrowseActive||conversationActive||boardOpen||cafeMenuOpen)return;
  if(!interiorActive&&std::sqrt((px+6.2f)*(px+6.2f)+(pz+2.2f)*(pz+2.2f))<2.1f){boardOpen=true;boardJustOpened=true;boardSelection=0;return;}
  if(interiorActive&&interiorKind==6&&std::fabs(px)<3.9f&&pz>1.55f&&pz<3.95f){cafeMenuOpen=true;cafeMenuSelection=0;return;}
 if(!interiorActive&&beginTalkWithNearbyNPC())return;
 if(interiorActive&&(interiorKind==1||interiorKind==4||interiorKind==5)&&std::fabs(px)<3.9f&&pz>1.75f&&pz<3.95f){transitionActive=true;transitionToBrowse=true;transitionBrowseTarget=true;transitionSwitched=false;transitionTime=0;return;}
 if(interiorActive&&interiorKind==2&&wardrobeOpen){wardrobeOpen=false;return;}
 if(interiorActive&&interiorKind==2&&std::fabs(px-5.12f)<1.65f&&std::fabs(pz-.45f)<1.65f){wardrobeOpen=true;return;}
 if(interiorActive&&interiorKind==2&&std::fabs(px-3.35f)<1.65f&&std::fabs(pz+2.25f)<1.75f){sleepActive=true;sleepTime=0.0f;sleepSwitched=false;wardrobeOpen=false;return;}
 bool canExit=interiorActive&&!wardrobeOpen&&std::fabs(px)<1.65f&&pz>3.0f;
 bool canEnter=!interiorActive&&nearInteriorDoor();
 if(canExit||canEnter){transitionActive=true;transitionToInterior=canEnter;transitionSwitched=false;transitionTime=0;}
}
static const char* interactionHint(){
 if(transitionActive||sleepActive||wardrobeOpen||shopBrowseActive||conversationActive)return nullptr;
 if(interiorActive){
  if(interiorKind==6&&std::fabs(px)<3.9f&&pz>1.55f&&pz<3.95f)return "VIEW CAFE MENU";
   if((interiorKind==1||interiorKind==4||interiorKind==5)&&std::fabs(px)<3.9f&&pz>1.75f&&pz<3.95f)return interiorKind==4?"BROWSE FISH & GEAR":(interiorKind==5?"BROWSE GARDEN TOOLS":"BROWSE GOODS");
  if(interiorKind==2&&std::fabs(px-5.12f)<1.9f&&std::fabs(pz-.45f)<1.9f)return "WARDROBE";
  if(interiorKind==2&&std::fabs(px-3.35f)<1.9f&&std::fabs(pz+2.25f)<2.0f)return "SLEEP";
  if(std::fabs(px)<1.65f&&pz>3.0f)return "LEAVE";
  return nullptr;
 }
 if(!interiorActive&&std::sqrt((px+6.2f)*(px+6.2f)+(pz+2.2f)*(pz+2.2f))<2.1f)return "READ NOTICEBOARD";
  if(!interiorActive&&nearbyNPCIndex()>=0)return "TALK";
 return nearInteriorDoor()?"ENTER":nullptr;
}
static void updateInteriorMovement(float dt){
 float mx=0,mz=0;
 if(keys['W']||keys[VK_UP])mz-=1;if(keys['S']||keys[VK_DOWN])mz+=1;
 if(keys['A']||keys[VK_LEFT])mx-=1;if(keys['D']||keys[VK_RIGHT])mx+=1;
 mx+=controllerMoveX;mz-=controllerMoveY;
 float rawLen=std::sqrt(mx*mx+mz*mz),len=std::min(1.0f,rawLen);if(rawLen>.0001f){mx/=rawLen;mz/=rawLen;}else{mx=0;mz=0;}
 float speed=(keys[VK_SHIFT]?3.8f:2.25f)*len;
 moveVX+=(mx*speed-moveVX)*(1.0f-std::exp(-dt*12.0f));
 moveVZ+=(mz*speed-moveVZ)*(1.0f-std::exp(-dt*12.0f));
 px=std::clamp(px+moveVX*dt,-4.85f,4.85f);
 pz=std::clamp(pz+moveVZ*dt,-4.0f,4.10f);
 float v=std::sqrt(moveVX*moveVX+moveVZ*moveVZ);
 bool moving=v>.12f,run=keys[VK_SHIFT]&&moving;
 float tw= moving&&!run?1.0f:0.0f,tr=run?1.0f:0.0f;
 walkWeight+=(tw-walkWeight)*(1.0f-std::exp(-dt*12.0f));
 runWeight+=(tr-runWeight)*(1.0f-std::exp(-dt*12.0f));
 if(walkWeight>.001f)walkPhase+=dt*8.0f;
 if(runWeight>.001f)runPhase+=dt*13.0f;
 if(moving)facing=std::atan2(-moveVX,-moveVZ);
 else{moveVX*=std::exp(-dt*10.0f);moveVZ*=std::exp(-dt*10.0f);}
 camX=px;camZ=pz;
}


static void drawGarageRow(){
 for(int i=0;i<9;++i){
  float x=24.0f+i*3.0f,z=-13.0f,y=snowSurface(x,z);
  cube(x,y+1.35f,z,2.8f,2.7f,5.0f,.39f,.40f,.42f);
  cube(x,y+1.15f,z+2.53f,2.45f,2.15f,.08f,.28f,.30f,.32f);
  for(int k=-1;k<=1;++k)cube(x+k*.72f,y+1.1f,z+2.59f,.045f,1.9f,.025f,.49f,.50f,.51f);
  cube(x,y+2.78f,z,2.9f,.16f,5.1f,.26f,.28f,.30f);
 }
}
static void drawStreetProps(){
 // Parking bays and a few angular, deliberately low-poly cars.
 for(int i=0;i<5;++i){
  float x=-27.0f+i*3.4f,z=4.2f,y=snowSurface(x,z);
  cube(x,y+.48f,z,2.45f,.78f,4.0f,.28f+.035f*i,.31f,.34f);
  cube(x,y+.98f,z-.25f,1.85f,.72f,2.15f,.39f,.43f,.47f);
  cube(x,y+1.0f,z-.25f,1.55f,.48f,1.75f,.30f,.38f,.43f);
  for(int side=-1;side<=1;side+=2)for(int end=-1;end<=1;end+=2)
   facetedBall(x+side*1.05f,y+.34f,z+end*1.35f,.24f,.27f,.24f,.09f,.10f,.12f);
 }
}
// Concrete entry steps and small benches beside apartment entrances.
static void drawWasteProps(){
 // Public litter bins: battered dark metal bodies, open rims and snow-dusted lids.
 const float binPts[9][2]={{-22,7},{-10,9},{5,10},{20,8},{-29,-20},{-17,-22},{-3,-20},{12,-21},{28,-17}};
 for(int i=0;i<9;++i){float x=binPts[i][0],z=binPts[i][1],y=snowSurface(x,z);
  cube(x,y+.48f,z,.72f,.92f,.68f,.19f,.22f,.22f);
  cube(x,y+.96f,z,.82f,.12f,.76f,.12f,.14f,.14f);
  cube(x,y+.99f,z-.02f,.42f,.035f,.12f,.055f,.065f,.065f);
  cube(x,y+.22f,z+.345f,.38f,.12f,.025f,.38f,.39f,.35f);
 }
 // Communal refuse area beside the apartment blocks: concrete pad, fence and dumpsters.
 for(int i=0;i<3;++i){float x=-8.0f+i*16.0f,z=-8.5f,y=snowSurface(x,z);
  cube(x,y+.09f,z,7.8f,.18f,5.2f,.34f,.35f,.34f);
  cube(x-3.8f,y+1.05f,z, .16f,2.1f,5.2f,.24f,.25f,.24f);
  cube(x,y+1.05f,z-2.55f,7.8f,2.1f,.16f,.24f,.25f,.24f);
  for(int side=-1;side<=1;side+=2)cube(x+side*3.8f,y+1.05f,z, .16f,2.1f,5.2f,.24f,.25f,.24f);
  for(int d=0;d<2;++d){float bx=x-1.65f+d*3.25f;
   cube(bx,y+.92f,z,2.45f,1.72f,2.25f,.20f,.25f,.24f);
   cube(bx,y+1.82f,z,2.55f,.16f,2.35f,.13f,.17f,.16f);
   cube(bx,y+1.0f,z+1.14f,.72f,.54f,.045f,.09f,.12f,.11f);
   for(int q=-1;q<=1;++q)cube(bx+q*.78f,y+.24f,z+1.16f,.09f,.30f,.04f,.12f,.15f,.14f);
  }
  // Loose bags and flattened cardboard near the enclosure, never arranged too neatly.
  facetedBall(x-3.1f,y+.32f,z+2.0f,.38f,.32f,.34f,.12f,.14f,.13f);
  facetedBall(x+3.0f,y+.28f,z+1.8f,.32f,.28f,.30f,.16f,.15f,.13f);
  cube(x+2.7f,y+.10f,z+2.45f,.85f,.12f,.62f,.39f,.31f,.22f);
 }
 // A few scraps caught along curbs and beside benches.
 for(int i=0;i<14;++i){float x=-30.0f+i*4.4f,z=(i%2)?12.0f:-25.0f,y=snowSurface(x,z);
  if(i%3==0)facetedBall(x,y+.07f,z,.12f,.07f,.10f,.42f,.40f,.34f);
  else cube(x,y+.045f,z,.22f,.07f,.16f,.34f,.32f,.27f);
 }
}
static void drawApartmentEntries(){
 for(int i=0;i<NAPART;++i){const CityBlock&B=apartments[i];float y=snowSurface(B.x,B.z),z=B.z+B.d*.5f+.55f;
  for(int k=0;k<4;++k)cube(B.x,y+.12f+k*.16f,z+k*.32f,1.65f,.24f,.38f,.39f,.39f,.37f);
  cube(B.x,y+.76f,z+1.35f,2.0f,.16f,.18f,.31f,.32f,.31f);
  if(i<3){float bx=B.x+B.w*.5f+1.65f,bz=B.z+B.d*.5f+1.0f,by=snowSurface(bx,bz);
   cube(bx,by+.48f,bz,1.65f,.18f,.48f,.34f,.24f,.17f);
   cube(bx,by+.86f,bz-.18f,1.65f,.62f,.14f,.29f,.21f,.16f);
   for(int q=-1;q<=1;++q)cube(bx+q*.62f,by+.68f,bz-.18f,.08f,.42f,.12f,.25f,.18f,.14f);
  }
 }
}
static void drawPark(){
 // A small, quiet park between the old edge and the apartment district.
 for(int i=0;i<7;++i){
  float x=-31.0f+i*3.0f,z=-23.0f;
  float y=snowSurface(x,z);
  cube(x,y+.28f,z,2.1f,.42f,.55f,.34f,.25f,.19f);
  cube(x,y+.53f,z-.18f,2.1f,.12f,.18f,.27f,.20f,.16f);
 }
 for(int i=0;i<5;++i){
  float x=-30.0f+i*5.0f,z=-30.0f;
  float y=snowSurface(x,z);
  prism(x,y,z,.12f,2.8f,6,.22f,.24f,.25f);
  cube(x,y+2.65f,z,.38f,.30f,.38f,.92f,.72f,.43f,.12f);
  addWorldLight(x,y+2.6f,z,.65f,.58f,.42f);
 }
}
static void drawLake(){
 const float cx=29.0f,cz=-32.0f,rx=8.2f,rz=6.4f,y=.34f;
 glColor3f(.28f,.48f,.59f);glBegin(GL_TRIANGLE_FAN);glVertex3f(cx,y,cz);
 for(int i=0;i<=48;++i){float a=2*PI*i/48.0f,w=1.0f+.055f*std::sin(a*5.0f)+.035f*std::cos(a*3.0f);
  glVertex3f(cx+std::cos(a)*rx*w,y+.025f*std::sin(a*4.0f),cz+std::sin(a)*rz*w);}
 glEnd();
 glColor3f(.58f,.73f,.79f);glBegin(GL_TRIANGLE_FAN);glVertex3f(cx-.8f,y+.035f,cz+.2f);
 for(int i=0;i<=32;++i){float a=2*PI*i/32.0f;glVertex3f(cx-.8f+std::cos(a)*4.0f,y+.04f,cz+.2f+std::sin(a)*2.5f);}glEnd();
 for(int i=0;i<18;++i){float a=2*PI*i/18.0f,x=cx+std::cos(a)*rx*1.04f,z=cz+std::sin(a)*rz*1.04f,gy=snowSurface(x,z);
  if(i%2==0)facetedBall(x,gy+.20f,z,.48f,.30f,.42f,.48f,.52f,.57f);else bush(x,z,.62f);}
 for(int i=0;i<7;++i){float a=.25f+i*.72f,x=cx+std::cos(a)*7.0f,z=cz+std::sin(a)*5.3f,gy=snowSurface(x,z);
  for(int k=0;k<3;++k)spike(x+(k-1)*.12f,gy,z,0,1,0,.48f+float(k%2)*.22f,.035f,.43f,.48f,.34f);}
}
static void drawNoticeBoard(){float x=-6.2f,z=-4.2f,y=snowSurface(x,z);cube(x,y+1.15f,z,2.25f,1.85f,.20f,.30f,.20f,.14f);cube(x,y+2.18f,z,2.55f,.22f,.32f,.25f,.17f,.12f);cube(x,y+1.18f,z+.13f,1.95f,1.48f,.045f,.43f,.31f,.21f);for(int i=0;i<3;++i){float xx=x-.62f+i*.62f;cube(xx,y+1.30f,z+.17f,.48f,.92f,.025f,(i==0)?.84f:.88f,(i==1)?.78f:.82f,.65f);cube(xx,y+1.68f,z+.19f,.28f,.055f,.018f,.46f,.31f,.20f);}cube(x-.72f,y+.40f,z,.16f,.80f,.18f,.28f,.19f,.13f);cube(x+.72f,y+.40f,z,.16f,.80f,.18f,.28f,.19f,.13f);cube(x,y+2.34f,z,.72f,.10f,.38f,.31f,.21f,.14f);}
static bool blocked(float x,float z,float m){
 if(std::sqrt(x*x+(z-2)*(z-2))<3.5f)return true;
 if(((x-29.0f)*(x-29.0f)/(8.8f*8.8f)+(z+32.0f)*(z+32.0f)/(7.0f*7.0f))<1.0f+m*.10f)return true;
 if(pathDist(x,z)<m+1.8f)return true;
  if(std::fabs(x+6.2f)<2.0f+m&&std::fabs(z+4.2f)<1.2f+m)return true;
 if(std::sqrt((x-PLAZA_X)*(x-PLAZA_X)+(z-PLAZA_Z)*(z-PLAZA_Z))<7.0f+m)return true;
 for(int i=0;i<NH;++i){float dx=x-houses[i].x,dz=z-houses[i].z;if(std::sqrt(dx*dx+dz*dz)<std::max(houses[i].w,houses[i].d)*.75f+m+1.2f)return true;}
 for(int i=0;i<NAPART;++i){float dx=x-apartments[i].x,dz=z-apartments[i].z;if(std::fabs(dx)<apartments[i].w*.62f+m&&std::fabs(dz)<apartments[i].d*.62f+m)return true;}
 for(int i=0;i<NSHOP;++i){float dx=x-shops[i].x,dz=z-shops[i].z;if(std::fabs(dx)<shops[i].w*.62f+m&&std::fabs(dz)<shops[i].d*.62f+m)return true;}
 return false;
}
static bool npcClear(float x,float z){
 if(x<-43||x>43||z<-43||z>43)return false;
 for(int i=0;i<NH;++i){float dx=x-houses[i].x,dz=z-houses[i].z;if(std::fabs(dx)<houses[i].w*.58f+1.0f&&std::fabs(dz)<houses[i].d*.58f+1.0f)return false;}
 for(int i=0;i<NAPART;++i){float dx=x-apartments[i].x,dz=z-apartments[i].z;if(std::fabs(dx)<apartments[i].w*.57f+1.0f&&std::fabs(dz)<apartments[i].d*.57f+1.0f)return false;}
 for(int i=0;i<NSHOP;++i){float dx=x-shops[i].x,dz=z-shops[i].z;if(std::fabs(dx)<shops[i].w*.58f+1.0f&&std::fabs(dz)<shops[i].d*.58f+1.0f)return false;}
 return true;
}


static GLuint listTerrain=0,listWorld=0;
static void buildWorld(){
 initPaths();rngState=20240607u;
 for(int i=0;i<1500&&treeCount<210;++i){
  float x=rr(-58,58),z=rr(-58,58);
  if(blocked(x,z,1.6f))continue;
  bool ok=true;for(int ti=0;ti<treeCount;++ti){const TreeInfo&t=trees[ti];float dx=t.x-x,dz=t.z-z;if(dx*dx+dz*dz<(1.8f+(t.s+1)*.5f)*(1.8f+(t.s+1)*.5f)*.55f){ok=false;break;}}
  if(ok)trees[treeCount++]={x,z,rr(.85f,1.55f)};
 }
 listWorld=glGenLists(1);glNewList(listWorld,GL_COMPILE);
 for(int i=0;i<NH;++i)drawHouse(i);
 for(int i=0;i<NAPART;++i)drawApartment(apartments[i]);
 for(int i=0;i<NSHOP;++i)drawShop(shops[i],i);
 drawGarageRow();drawStreetProps();drawWasteProps();drawApartmentEntries();drawPark();drawNoticeBoard();drawLake();
 for(int i=0;i<NLAMP;++i)lamp(lampPts[i][0],lampPts[i][1]);
 for(int ti=0;ti<treeCount;++ti){const TreeInfo&t=trees[ti];pine(t.x,t.z,t.s,rnd()*6.0f);}
 snowman(6.2f,-3.0f);
 crate(-3.6f,-23.3f,.3f,1.0f,.62f,.45f,.30f);crate(-2.7f,-23.6f,-.2f,.8f,.70f,.52f,.34f);crate(-3.1f,-23.1f,.5f,.6f,.55f,.40f,.28f);
 crate(3.6f,-23.4f,.1f,.9f,.62f,.45f,.30f);
 for(int i=0;i<105;++i){float x=rr(-52,52),z=rr(-52,52);if(blocked(x,z,.7f))continue;if(rnd()<.24f)rock(x,z,rr(.6f,1.5f));else bush(x,z,rr(.7f,1.3f));}
 glEndList();

 // terrain with baked vertex colour: snow tint, concavity AO, packed-snow paths, blob shadows under trees/houses
 const int C=128;const float E=64.0f,st=2*E/C;
 static float hv[129*129];
 static float cv[129*129*3]; // zero-initialized storage; no heap or C++ allocator
 #define HT(z,x) hv[(z)*(C+1)+(x)]
 #define CL(z,x) (&cv[((z)*(C+1)+(x))*3])
 for(int iz=0;iz<=C;++iz)for(int ix=0;ix<=C;++ix)HT(iz,ix)=snowSurface(-E+ix*st,-E+iz*st);
 for(int iz=0;iz<=C;++iz)for(int ix=0;ix<=C;++ix){
  float x=-E+ix*st,z=-E+iz*st;
  float c=HT(iz,ix),xm=HT(iz,std::max(0,ix-1)),xp=HT(iz,std::min(C,ix+1)),zm=HT(std::max(0,iz-1),ix),zp=HT(std::min(C,iz+1),ix);
  float lap=(xm+xp+zm+zp-4*c)/(st*st);
  float ao=std::clamp(lap*2.2f,-.10f,.22f);
  float edgeNoise=.10f*std::sin(x*.73f+z*.41f)*std::sin(z*.57f-x*.29f);float pd=pathDist(x,z);float pm=1.0f-sstep(1.28f+edgeNoise,2.75f+edgeNoise,pd);
  float rd=1.0f-sstep(3.0f,4.8f,roadDist(x,z));
  float blob=0;
  for(int ti=0;ti<treeCount;++ti){const TreeInfo&t=trees[ti];float dx=x-t.x,dz=z-t.z,d=std::sqrt(dx*dx+dz*dz);blob=std::max(blob,1.0f-sstep(.5f*t.s,1.9f*t.s,d));}
  for(int i=0;i<NH;++i){float dx=x-houses[i].x,dz=z-houses[i].z;float d=std::sqrt(dx*dx+dz*dz);blob=std::max(blob,.9f*(1.0f-sstep(houses[i].w*.5f,houses[i].w*.5f+2.2f,d)));}
  float dark=std::clamp(ao+blob*.20f,0.0f,.40f);
  float r=.80f,g=.85f,b=.93f;
  r=r+(.79f-r)*pm;g=g+(.76f-g)*pm;b=b+(.72f-b)*pm;                 // broad, softly irregular packed-snow footpaths
  r=r+(.49f-r)*rd;g=g+(.53f-g)*rd;b=b+(.59f-b)*rd;                 // broad, cold asphalt under thin snow
  float k=1.0f-dark;
  CL(iz,ix)[0]=r*(k-dark*.15f);CL(iz,ix)[1]=g*(k-dark*.05f);CL(iz,ix)[2]=b*(k+dark*.06f);
 }
 listTerrain=glGenLists(1);glNewList(listTerrain,GL_COMPILE);glBegin(GL_TRIANGLES);
 for(int iz=0;iz<C;++iz)for(int ix=0;ix<C;++ix){
  int vx[6]={ix,ix+1,ix+1,ix,ix+1,ix},vz[6]={iz,iz,iz+1,iz,iz+1,iz+1};
  for(int k=0;k<6;++k){
   int gx=vx[k],gz=vz[k];int xm=std::max(0,gx-1),xp=std::min(C,gx+1),zm=std::max(0,gz-1),zp=std::min(C,gz+1);
   float nx=-(HT(gz,xp)-HT(gz,xm))/((xp-xm)*st),nz=-(HT(zp,gx)-HT(zm,gx))/((zp-zm)*st);float nl=std::sqrt(nx*nx+1+nz*nz);
   glColor3fv(CL(gz,gx));glNormal3f(nx/nl,1/nl,nz/nl);glVertex3f(-E+gx*st,HT(gz,gx),-E+gz*st);
  }
 }
 glEnd();glEndList();
 #undef HT
 #undef CL
}

// ---------------------------------------------------------------- characters (shared articulated rig)
enum CharacterSpecies{SPECIES_CAT=0,SPECIES_BEAR=1,SPECIES_BUNNY=2,SPECIES_RACCOON=3,SPECIES_SQUIRREL=4,SPECIES_DOG=5};
struct TownNPC{int species;float x,z,homeX,homeZ,yaw,targetX,targetZ,wait,phase,idle;};
struct TownNPC{int species;float x,z,homeX,homeZ,yaw,targetX,targetZ,wait,phase,idle;int schedulePeriod,routeStage;bool focused;};
static TownNPC townNPCs[]={
 {SPECIES_RACCOON,-29.0f,18.0f,-29.0f,18.0f,0,0,0,1.2f,0,0},
 {SPECIES_SQUIRREL,-20.0f,18.0f,-20.0f,18.0f,1,0,0,2.4f,1,0},
 {SPECIES_DOG,-10.0f,18.0f,-10.0f,18.0f,2,0,0,3.1f,2,0},
 {SPECIES_CAT,0.0f,18.0f,0.0f,18.0f,3,0,0,1.8f,3,0},
 {SPECIES_BEAR,10.0f,18.0f,10.0f,18.0f,.5f,0,0,2.7f,4,0},
 {SPECIES_BUNNY,20.0f,18.0f,20.0f,18.0f,1.5f,0,0,3.6f,5,0},
 {SPECIES_RACCOON,29.0f,18.0f,29.0f,18.0f,2.5f,0,0,1.4f,6,0},
 {SPECIES_DOG,-28.0f,24.0f,-28.0f,24.0f,-.5f,0,0,2.1f,7,0},
 {SPECIES_SQUIRREL,-12.0f,24.0f,-12.0f,24.0f,1.2f,0,0,3.0f,8,0},
 {SPECIES_CAT,2.0f,24.0f,2.0f,24.0f,-1.0f,0,0,2.0f,9,0},
 {SPECIES_BEAR,22.0f,17.0f,22.0f,17.0f,2.2f,0,0,3.4f,10,0},
 {SPECIES_BUNNY,32.0f,17.0f,32.0f,17.0f,-.7f,0,0,1.6f,11,0,-1,0,false}
};
static constexpr int TOWN_NPC_COUNT=int(sizeof(townNPCs)/sizeof(townNPCs[0]));
static int nearbyNPCIndex(){if(interiorActive)return -1;int best=-1;float bd=2.35f;for(int i=0;i<TOWN_NPC_COUNT;++i){const TownNPC&n=townNPCs[i];float dx=n.x-px,dz=n.z-pz,d=std::sqrt(dx*dx+dz*dz);if(d<bd){bd=d;best=i;}}return best;}
static bool beginTalkWithNearbyNPC(){int i=nearbyNPCIndex();if(i<0)return false;conversationNPC=i;conversationActive=true;conversationChoice=0;conversationReply=-1;conversationTime=0;conversationAnim=0;moveVX=moveVZ=0;walkWeight=runWeight=0;return true;}
static void chooseConversationReply(){if(!conversationActive||conversationNPC<0)return;conversationReply=conversationChoice;if(conversationChoice==2){townNPCs[conversationNPC].wait=0.0f;conversationActive=false;return;}conversationChoice=(conversationChoice+1)%3;}
static void npcScheduleDestination(int index,TownNPC&n,int period){
 float tx=n.homeX,tz=n.homeZ;
 if(period==1){int shop=(index*3+1)%std::max(1,NSHOP-1);tx=shops[shop].x;tz=shops[shop].z+shops[shop].d*.5f+2.0f;}
 else if(period==2){int choice=index%4;if(choice==0){tx=shops[4].x;tz=shops[4].z+shops[4].d*.5f+2.0f;}else if(choice==1){tx=0;tz=-13.0f;}else if(choice==2){tx=shops[1].x;tz=shops[1].z+shops[1].d*.5f+2.0f;}else{tx=20.0f;tz=-27.0f;}}
 else if(period==3){if(index%3==0){tx=shops[0].x;tz=shops[0].z+shops[0].d*.5f+2.0f;}else if(index%3==1){tx=shops[3].x;tz=shops[3].z+shops[3].d*.5f+2.0f;}else{tx=0;tz=-13.0f;}}
 else if(period==4){if(index%3==0){tx=shops[5].x;tz=shops[5].z+shops[5].d*.5f+2.0f;}else if(index%3==1){tx=shops[4].x;tz=shops[4].z+shops[4].d*.5f+2.0f;}else{tx=20.0f;tz=-27.0f;}}
 float rx,rz;nearestRoadPoint(n.x,n.z,rx,rz);n.targetX=rx;n.targetZ=rz;n.routeStage=0;
 n.schedulePeriod=period;n.wait=-1.0f;
 // Keep the intended stop as a compact second waypoint after reaching the street.
 n.homeX=n.homeX; n.homeZ=n.homeZ;
 n.idle+=0.0f;
 // Store final destination in the extra route fields encoded by target when routeStage changes.
 n.routeStage=0;
 static float destinations[TOWN_NPC_COUNT][2];
 destinations[index][0]=tx;destinations[index][1]=tz;
}
static float npcDestinations[TOWN_NPC_COUNT][2]{};
static void setNPCSchedule(int index,TownNPC&n,int period){
 float tx=n.homeX,tz=n.homeZ;
 if(period==1){int shop=(index*3+1)%5;tx=shops[shop].x;tz=shops[shop].z+shops[shop].d*.5f+2.0f;}
 else if(period==2){int choice=index%4;if(choice==0){tx=shops[4].x;tz=shops[4].z+shops[4].d*.5f+2.0f;}else if(choice==1){tx=0;tz=-13.0f;}else if(choice==2){tx=shops[1].x;tz=shops[1].z+shops[1].d*.5f+2.0f;}else{tx=20.0f;tz=-27.0f;}}
 else if(period==3){if(index%3==0){tx=shops[0].x;tz=shops[0].z+shops[0].d*.5f+2.0f;}else if(index%3==1){tx=shops[3].x;tz=shops[3].z+shops[3].d*.5f+2.0f;}else{tx=0;tz=-13.0f;}}
 else if(period==4){if(index%3==0){tx=shops[5].x;tz=shops[5].z+shops[5].d*.5f+2.0f;}else if(index%3==1){tx=shops[4].x;tz=shops[4].z+shops[4].d*.5f+2.0f;}else{tx=20.0f;tz=-27.0f;}}
 npcDestinations[index][0]=tx;npcDestinations[index][1]=tz;
 float rx,rz;nearestRoadPoint(n.x,n.z,rx,rz);n.targetX=rx;n.targetZ=rz;n.routeStage=0;n.schedulePeriod=period;n.wait=-1.0f;
}
static void updateTownNPCs(float dt){
 int period=worldHour<6.0f?0:(worldHour<9.0f?1:(worldHour<13.0f?2:(worldHour<17.0f?3:(worldHour<22.0f?4:5))));
 for(int i=0;i<TOWN_NPC_COUNT;++i){TownNPC&n=townNPCs[i];n.idle+=dt;
  float pdx=n.x-px,pdz=n.z-pz;n.focused=!interiorActive&&(pdx*pdx+pdz*pdz<24.0f*24.0f);
  if(conversationActive&&i==conversationNPC){float dx=px-n.x,dz=pz-n.z;n.yaw=std::atan2(-dx,-dz);n.wait=1.0f;n.phase+=dt*.35f;continue;}
  if(n.schedulePeriod!=period)setNPCSchedule(i,n,period);
  if(n.wait>=0.0f){n.wait-=dt;n.phase+=dt*.35f;if(n.wait<=0.0f){float a=rr(0.0f,2.0f*PI),r=n.focused?2.0f:3.5f;float tx=n.x+std::cos(a)*r,tz=n.z+std::sin(a)*r;if(npcClear(tx,tz)){n.targetX=tx;n.targetZ=tz;n.routeStage=2;n.wait=-1.0f;}else n.wait=rr(1.5f,4.0f);}continue;}
  float dx=n.targetX-n.x,dz=n.targetZ-n.z,d=std::sqrt(dx*dx+dz*dz);
  if(d<.28f){
   if(n.routeStage==0){n.targetX=npcDestinations[i][0];n.targetZ=npcDestinations[i][1];n.routeStage=1;continue;}
   n.wait=rr(n.focused?5.0f:8.0f,n.focused?10.0f:18.0f);n.phase+=dt*.35f;continue;
  }
  if(!npcClear(n.x+dx*std::min(1.0f,.12f/std::max(d,.001f)),n.z+dz*std::min(1.0f,.12f/std::max(d,.001f)))){
   float rx,rz;nearestRoadPoint(n.x,n.z,rx,rz);if(std::fabs(rx-n.x)+std::fabs(rz-n.z)>.5f){n.targetX=rx;n.targetZ=rz;n.routeStage=0;}else n.wait=rr(2.0f,4.0f);continue;
  }
  float speed=n.focused?.82f:.48f;float step=std::min(d,speed*dt);n.x+=dx/d*step;n.z+=dz/d*step;n.yaw=std::atan2(-dx,-dz);n.phase+=dt*5.2f;
 }
}
static int playerSpecies=SPECIES_CAT;
// One shared outfit palette and silhouette for every species.
static float JACKET_R=.30f,JACKET_G=.39f,JACKET_B=.48f;
static float PANTS_R=.22f,PANTS_G=.25f,PANTS_B=.29f;
static float SHOE_R=.16f,SHOE_G=.14f,SHOE_B=.13f;
static int outfitStyle=0;
static const char* outfitNames[4]={"BLUE WINTER","OLIVE WORKER","BURGUNDY","LIGHT PARKA"};
static void setOutfit(int style){
 outfitStyle=std::clamp(style,0,3);
 static const float palette[4][9]={
  {.30f,.39f,.48f,.22f,.25f,.29f,.16f,.14f,.13f},
  {.31f,.37f,.25f,.27f,.25f,.19f,.17f,.15f,.12f},
  {.43f,.20f,.24f,.20f,.21f,.27f,.13f,.12f,.13f},
  {.66f,.62f,.49f,.25f,.29f,.34f,.19f,.17f,.14f}
 };
 JACKET_R=palette[outfitStyle][0];JACKET_G=palette[outfitStyle][1];JACKET_B=palette[outfitStyle][2];
 PANTS_R=palette[outfitStyle][3];PANTS_G=palette[outfitStyle][4];PANTS_B=palette[outfitStyle][5];
 SHOE_R=palette[outfitStyle][6];SHOE_G=palette[outfitStyle][7];SHOE_B=palette[outfitStyle][8];
}
static void rigLimb(float x,float y,float z,float upper,float lower,float swing,float r,float g,float b,bool arm){
 glPushMatrix();glTranslatef(x,y,z);glRotatef(swing*57.29578f,1,0,0);
 float cr=arm?JACKET_R:PANTS_R,cg=arm?JACKET_G:PANTS_G,cb=arm?JACKET_B:PANTS_B;
 softBall(0,-upper*.43f,0,arm?.125f:.145f,upper*.61f,arm?.135f:.15f,cr,cg,cb);
 glTranslatef(0,-upper*.88f,0);glRotatef(-swing*.20f*57.29578f,1,0,0);
 softBall(0,-lower*.40f,arm?-.012f:-.035f,arm?.115f:.145f,lower*.50f,arm?.125f:.16f,cr*.96f,cg*.96f,cb*.96f);
 glTranslatef(0,-lower*.78f,arm?-.015f:-.075f);
 if(arm)softBall(0,0,0,.115f,.105f,.12f,r,g,b);
 else{
  softBall(0,-.015f,-.025f,.17f,.12f,.25f,SHOE_R,SHOE_G,SHOE_B);
  softBall(0,-.075f,-.055f,.17f,.035f,.25f,.10f,.095f,.09f);
 }
 glPopMatrix();
}
static void drawOutfitTorso(float phase,float motion){
 // Rounded winter coat with soft silhouette and small tailored details.
 softBall(0,.99f,.005f,.405f,.535f,.315f,JACKET_R,JACKET_G,JACKET_B);
 softBall(0,.69f,-.015f,.325f,.105f,.265f,JACKET_R*.86f,JACKET_G*.86f,JACKET_B*.86f);
 softBall(0,1.405f,-.025f,.245f,.105f,.245f,JACKET_R*.78f,JACKET_G*.78f,JACKET_B*.78f);
 softBall(0,1.04f,-.310f,.018f,.36f,.018f,.17f,.22f,.27f);
 for(int side=-1;side<=1;side+=2){
  softBall(side*.285f,.86f,-.285f,.105f,.105f,.045f,JACKET_R*.78f,JACKET_G*.78f,JACKET_B*.78f);
  softBall(side*.285f,.86f,-.324f,.018f,.018f,.012f,.78f,.70f,.52f);
  softBall(side*.245f,1.18f,-.17f,.075f,.22f,.10f,JACKET_R*.90f,JACKET_G*.90f,JACKET_B*.90f);
 }
 softBall(0,1.02f,.315f,.34f,.405f,.205f,.38f,.25f,.17f);
 softBall(0,1.00f,.492f,.255f,.245f,.045f,.48f,.32f,.21f);
 softBall(0,1.27f,.385f,.205f,.065f,.11f,.54f,.38f,.24f);
}
static void drawRigCharacter(int species,float x,float z,float yaw,float wp,float rp,float walkW,float runW,int idleKind,float idleT,float bagPose=0.0f,float rummageT=0.0f){
 const float w=std::clamp(walkW,0.0f,1.0f),run=std::clamp(runW,0.0f,1.0f),idle=std::clamp(1.0f-w-run,0.0f,1.0f);
 const float walkS=std::sin(wp),runS=std::sin(rp),phase=wp*w+rp*run;
 const float bounce=(.5f-.5f*std::cos(wp*2.0f))*.014f*w+(.5f-.5f*std::cos(rp*2.0f))*.028f*run;
 const float bodyPitch=1.2f*w+5.2f*run+std::sin(rp)*.65f*run;
 const float bodySway=std::sin(wp*2.0f)*.45f*w+std::sin(rp*2.0f)*.85f*run+
                       (idleKind==2?std::sin(idleT*1.55f)*1.4f*idle:0.0f);
 const float idleLook=idleKind==1?std::sin(idleT*1.25f)*7.0f*idle:0.0f;
 const float idleNod=idleKind==3?std::sin(idleT*2.2f)*2.0f*idle:0.0f;
 const float breath=std::sin(gTime*1.8f+species*.9f)*.012f*idle;
 const bool bear=species==SPECIES_BEAR,bunny=species==SPECIES_BUNNY;
 const bool raccoon=species==SPECIES_RACCOON,squirrel=species==SPECIES_SQUIRREL,dog=species==SPECIES_DOG;
 const float furR=bear?.52f:(bunny?.82f:(raccoon?.48f:(squirrel?.68f:(dog?.66f:.80f))));
 const float furG=bear?.34f:(bunny?.72f:(raccoon?.49f:(squirrel?.36f:(dog?.43f:.55f))));
 const float furB=bear?.24f:(bunny?.62f:(raccoon?.52f:(squirrel?.20f:(dog?.28f:.34f))));
 const float headR=furR*1.05f,headG=furG*1.05f,headB=furB*1.05f;
 const float ts=bear?1.12f:(bunny?.91f:1.0f);
 glPushMatrix();glTranslatef(x,interiorActive?.065f:terrainHeight(x,z)+.065f,z);glRotatef(yaw*180.0f/PI,0,1,0);
 glPushMatrix();glTranslatef(0,bounce+breath,0);glRotatef(-bodyPitch,1,0,0);glRotatef(bodySway,0,0,1);
 softBall(0,.94f,.025f,(bear?.43f:(bunny?.34f:.385f))*ts,(bear?.57f:.55f)*ts,(bear?.33f:.29f)*ts,furR,furG,furB);
 softBall(0,1.30f,-.015f,bear?.265f:(bunny?.225f:.245f),bear?.255f:.245f,bear?.25f:.235f,furR*1.04f,furG*1.04f,furB*1.04f);
 if(!bear&&!bunny)softBall(0,.96f,-.17f,.20f,.30f,.15f,.96f,.88f,.76f);                // cream belly
 // Wardrobe-selected winter outfit replaces the old delivery uniform.
 drawOutfitTorso(phase,w+run);
 if(bagPose>=0.0f){
  glPushMatrix();glTranslatef(-.50f*bagPose,1.02f,.36f-.21f*bagPose);glRotatef(72.0f*bagPose,0,1,0);glRotatef(18.0f*bagPose,1,0,0);
  cube(0,0,0,.62f,.72f,.28f,.34f,.20f,.13f);cube(0,-.08f,-.155f,.48f,.38f,.055f,.43f,.27f,.17f);
  cube(0,.31f,-.015f,.58f,.12f,.31f,.28f,.16f,.11f);
  for(int strap=-1;strap<=1;strap+=2)cube(strap*.245f,.12f,.17f,.075f,.62f,.065f,.24f,.15f,.11f);
  glPopMatrix();
 }else{
  glPushMatrix();glTranslatef(0,1.02f,.385f);
  cube(0,0,0,.62f,.72f,.28f,.34f,.20f,.13f);cube(0,-.08f,-.155f,.48f,.38f,.055f,.43f,.27f,.17f);
  cube(0,.31f,-.015f,.58f,.12f,.31f,.28f,.16f,.11f);
  for(int strap=-1;strap<=1;strap+=2)cube(strap*.245f,.12f,.17f,.075f,.62f,.065f,.24f,.15f,.11f);
  glPopMatrix();
 }
 glPushMatrix();glTranslatef(0,1.64f,-.045f);glRotatef(bodyPitch*.24f+idleNod,1,0,0);glRotatef(idleLook,0,1,0);
 softBall(0,0,0,bear?.43f:(bunny?.355f:(dog?.39f:.405f)),bear?.37f:(bunny?.365f:.365f),bear?.35f:(dog?.34f:.30f),headR,headG,headB);
 if(bear){
  softBall(-.30f,.285f,-.005f,.145f,.15f,.12f,furR*.92f,furG*.92f,furB*.92f);softBall(.30f,.285f,-.005f,.145f,.15f,.12f,furR*.92f,furG*.92f,furB*.92f);
  softBall(0,-.135f,-.285f,.205f,.145f,.12f,.80f,.66f,.52f);softBall(0,-.075f,-.394f,.060f,.045f,.032f,.19f,.13f,.12f);
 }else if(bunny){
  for(int s=-1;s<=1;s+=2){glPushMatrix();glTranslatef(s*.19f,.27f,.005f);glRotatef(float(s)*(-9.0f+walkS*w*.7f+runS*run*1.8f+(idleKind==3?std::sin(idleT*8.0f)*3.0f*idle:0.0f)),0,0,1);
   softBall(0,.22f,0,.105f,.31f,.09f,.82f,.72f,.62f);softBall(0,.23f,-.071f,.045f,.22f,.018f,.92f,.52f,.55f);glPopMatrix();}
  softBall(0,-.13f,-.275f,.17f,.12f,.10f,.92f,.82f,.72f);
 }else if(raccoon){
  softBall(-.30f,.245f,-.015f,.115f,.16f,.11f,.36f,.37f,.39f);softBall(.30f,.245f,-.015f,.115f,.16f,.11f,.36f,.37f,.39f);
  softBall(0,-.13f,-.292f,.20f,.13f,.115f,.67f,.66f,.62f);
 }else if(squirrel){
  spike(-.22f,.19f,-.01f,-.25f,1,0,.27f,.12f,furR,furG,furB);spike(.22f,.19f,-.01f,.25f,1,0,.27f,.12f,furR,furG,furB);
  softBall(0,-.14f,-.29f,.13f,.10f,.075f,.86f,.69f,.48f);
 }else if(dog){
  softBall(-.30f,.15f,.015f,.14f,.23f,.12f,.38f,.25f,.19f);softBall(.30f,.15f,.015f,.14f,.23f,.12f,.38f,.25f,.19f);
  softBall(0,-.13f,-.30f,.22f,.145f,.145f,.78f,.68f,.53f);
  softBall(0,-.12f,-.425f,.065f,.045f,.035f,.12f,.09f,.08f);
 }else{
  spike(-.245f,.20f,-.015f,-.42f,1.0f,0,.34f,.145f,furR*.95f,furG*.95f,furB*.95f);spike(.245f,.20f,-.015f,.42f,1.0f,0,.34f,.145f,furR*.95f,furG*.95f,furB*.95f);
  softBall(-.065f,-.18f,-.305f,.085f,.058f,.045f,.96f,.88f,.78f);softBall(.065f,-.18f,-.305f,.085f,.058f,.045f,.96f,.88f,.78f);
 }
 // Plush cheek pads create a softer transition from skull to muzzle.
 if(!bear&&!bunny){
  for(int side=-1;side<=1;side+=2)
   softBall(side*(dog?.155f:.205f),-.105f,raccoon?-.255f:-.265f,dog?.105f:.115f,.095f,.075f,
            dog?.82f:(raccoon?.72f:.96f),dog?.72f:(raccoon?.70f:.88f),dog?.57f:(raccoon?.66f:.76f));
 }
 if(raccoon)softBall(0,.025f,-.292f,.30f,.105f,.055f,.19f,.19f,.20f); // dark eye mask
 const float eyeX=bear?.155f:(bunny?.125f:.145f),eyeY=bear?-.005f:.025f,eyeZ=bear?-.315f:-.292f;
 for(int s=-1;s<=1;s+=2){
  softBall(s*eyeX,eyeY,eyeZ,.047f,.064f,.032f,.08f,.07f,.07f);
  softBall(s*eyeX-.012f,eyeY+.018f,eyeZ-.029f,.013f,.018f,.01f,1.0f,.96f,.85f);
 }
 if(!bear)softBall(0,-.105f,-.345f,.04f,.028f,.025f,bunny?.90f:.45f,bunny?.52f:.25f,bunny?.55f:.25f);
 glPopMatrix();
 for(int side=-1;side<=1;side+=2){
  const float armSwing=-(walkS*.25f*w+runS*.43f*run)*side;
  const float armX=side*(bear?.315f:.29f);
  if(bagPose>.08f&&side==-1){
   glPushMatrix();glTranslatef(armX,1.13f,0);glRotatef(-42.0f*bagPose,0,0,1);
   float rummage=bagPose>.58f?std::sin(rummageT*7.0f)*.24f:0.0f;
   rigLimb(0,0,0,bear?.29f:.27f,.20f,-.72f*bagPose+rummage,furR,furG,furB,true);
   glPopMatrix();
  }else rigLimb(armX,1.13f,0,bear?.29f:.27f,.20f,armSwing,furR,furG,furB,true);
  if(bagPose>.08f&&side==-1){
   float handSwing=-.72f*bagPose+(bagPose>.58f?std::sin(rummageT*7.0f)*.24f:0.0f);
   glPushMatrix();glTranslatef(armX,1.13f,0);glRotatef(-42.0f*bagPose,0,0,1);glRotatef(handSwing*57.29578f,1,0,0);glTranslatef(0,-.50f,0);
   softBall(0,-.055f,-.012f,.135f,.105f,.125f,furR*.94f,furG*.94f,furB*.94f);
   for(int toe=-1;toe<=1;++toe)softBall(toe*.065f,-.105f,-.075f,.043f,.052f,.052f,furR*.90f,furG*.90f,furB*.90f);
   glPopMatrix();
  }else{
   glPushMatrix();glTranslatef(armX,.88f,0);glRotatef(armSwing*1.8f,0,0,1);
   softBall(0,-.055f,-.012f,.135f,.105f,.125f,furR*.94f,furG*.94f,furB*.94f);
   for(int toe=-1;toe<=1;++toe)softBall(toe*.065f,-.105f,-.075f,.043f,.052f,.052f,furR*.90f,furG*.90f,furB*.90f);
   glPopMatrix();
  }
  const float legSwing=(walkS*.38f*w+runS*.58f*run)*side;
  rigLimb(side*.135f,.52f,.025f,bunny?.31f:.28f,.22f,legSwing,furR*.96f,furG*.96f,furB*.96f,false);
  if(bunny)softBall(side*.135f,.16f,-.12f,.16f,.10f,.22f,.91f,.86f,.79f);
 }
 if(bear)softBall(0,.82f,.31f,.13f,.13f,.13f,.58f,.42f,.32f);
 else if(bunny)softBall(0,.82f,.32f,.13f,.13f,.13f,.96f,.90f,.82f);
 else if(raccoon){
  float sw=std::sin(gTime*1.3f+idleT)*.045f;
  softBall(sw,.93f,.46f,.14f,.36f,.15f,.46f,.47f,.49f);
  softBall(sw,1.02f,.55f,.145f,.12f,.16f,.15f,.16f,.18f);
  softBall(sw,1.12f,.61f,.145f,.10f,.16f,.78f,.77f,.72f);
 }else if(squirrel){
  float sw=std::sin(gTime*1.7f+idleT)*.055f;
  softBall(sw,.98f,.48f,.23f,.43f,.20f,.68f,.34f,.17f);
  softBall(sw,1.20f,.54f,.17f,.25f,.16f,.84f,.57f,.30f);
 }else if(dog){
  softBall(0,.91f,.42f,.09f,.25f,.12f,.48f,.30f,.20f);
  softBall(std::sin(gTime*1.8f)*.04f,1.08f,.52f,.075f,.10f,.08f,.32f,.19f,.14f);
 }else{
  float sw=std::sin(gTime*(idleKind==3?4.8f:1.25f)+species*1.7f)*(.035f+(idleKind==3?.035f:0.0f)*idle)+walkS*.035f*w+runS*.07f*run;
  softBall(0,.78f,.30f,.095f,.12f,.22f,furR,furG,furB);softBall(sw*.5f,.95f,.47f,.09f,.18f,.17f,furR*1.05f,furG*1.05f,furB*1.05f);
  softBall(sw,1.08f,.50f,.075f,.10f,.10f,.96f,.88f,.76f);
 }
 glPopMatrix();glPopMatrix();
}
static void drawHumanShopkeeper(float x,float z,float yaw,float t){
 glPushMatrix();glTranslatef(x,interiorActive?.065f:terrainHeight(x,z)+.065f,z);glRotatef(yaw*180.0f/PI,0,1,0);
 // Elderly human shopkeeper: natural skin, grey hair, glasses and a warm cardigan.
 softBall(0,.94f,.02f,.39f,.53f,.30f,.39f,.43f,.48f);
 softBall(0,1.30f,-.015f,.245f,.255f,.235f,.76f,.57f,.43f);
 softBall(0,1.22f,-.224f,.145f,.105f,.045f,.79f,.61f,.48f);
 softBall(0,1.37f,-.245f,.035f,.055f,.025f,.38f,.25f,.20f);
 // Grey swept-back hair and side tufts.
 softBall(0,1.52f,-.005f,.255f,.105f,.24f,.68f,.69f,.67f);
 for(int side=-1;side<=1;side+=2){softBall(side*.225f,1.37f,.005f,.075f,.15f,.18f,.64f,.65f,.63f);softBall(side*.105f,1.34f,-.238f,.058f,.018f,.018f,.57f,.43f,.37f);}
 // Glasses, eyebrows and eyes.
 for(int side=-1;side<=1;side+=2){float gx=side*.105f;cube(gx,1.405f,-.270f,.16f,.012f,.018f,.28f,.24f,.20f);cube(gx,1.285f,-.270f,.16f,.012f,.018f,.28f,.24f,.20f);cube(gx-side*.075f,1.345f,-.270f,.012f,.12f,.018f,.28f,.24f,.20f);cube(gx+side*.075f,1.345f,-.270f,.012f,.12f,.018f,.28f,.24f,.20f);softBall(gx,1.35f,-.274f,.025f,.031f,.012f,.16f,.13f,.11f);}
 cube(0,1.35f,-.266f,.10f,.018f,.018f,.34f,.29f,.23f);
 // Coat, collar, scarf, buttons and sleeves.
 softBall(0,.99f,-.015f,.405f,.53f,.315f,.35f,.39f,.34f);
 softBall(0,1.40f,-.025f,.22f,.095f,.22f,.72f,.68f,.58f);
 cube(0,1.10f,-.326f,.075f,.48f,.025f,.77f,.70f,.57f);
 for(int k=0;k<3;++k)softBall(0,.91f+k*.16f,-.353f,.025f,.025f,.015f,.78f,.69f,.50f);
 for(int side=-1;side<=1;side+=2){softBall(side*.31f,.99f,-.01f,.13f,.40f,.14f,.35f,.39f,.34f);softBall(side*.31f,.64f,-.035f,.105f,.11f,.11f,.73f,.55f,.42f);}
 softBall(0,.42f,.005f,.30f,.13f,.25f,.24f,.26f,.27f);
 for(int side=-1;side<=1;side+=2){softBall(side*.18f,.22f,.015f,.13f,.27f,.14f,.27f,.29f,.30f);softBall(side*.18f,.075f,-.06f,.17f,.09f,.25f,.19f,.17f,.15f);}
 glPopMatrix();
}
static void drawCharacters(){
 drawRigCharacter(playerSpecies,px,pz,facing,walkPhase,runPhase,walkWeight,runWeight,idleVariant[playerSpecies],idleClock[playerSpecies],inventoryAnim,inventoryTime);
 for(int i=0;i<TOWN_NPC_COUNT;++i){const TownNPC&n=townNPCs[i];
  if(interiorActive)continue;
  float moving=n.wait<0.0f?1.0f:0.0f;
  drawRigCharacter(n.species,n.x,n.z,n.yaw,n.phase,0.0f,moving,0.0f,int(i%4),n.idle,-1.0f,0.0f);
 }
}

// ---------------------------------------------------------------- footprints + snowfall
static constexpr int TRAIL_N=256;static float trailX[TRAIL_N]{},trailZ[TRAIL_N]{},trailA[TRAIL_N]{},trailY[TRAIL_N]{},trailDepth[TRAIL_N]{};static int trailCount=0,trailHead=0;static float trailDistance=0;
static void addTrailPoint(float x,float z,float a){trailX[trailHead]=x;trailZ[trailHead]=z;trailA[trailHead]=a;trailDepth[trailHead]=snowDepth(x,z);trailY[trailHead]=snowSurface(x,z)+.004f;trailHead=(trailHead+1)%TRAIL_N;if(trailCount<TRAIL_N)++trailCount;}
static void drawSnowTrail(){
 if(trailCount<2)return;
 static const float lateral[11]={-.42f,-.34f,-.25f,-.17f,-.085f,0.0f,.085f,.17f,.25f,.34f,.42f};
 // Rounded shoulders: the packed centre is below the loose snow, with uneven soft edges.
 static const float drop[11]={0.0f,-.008f,.025f,.13f,.285f,.37f,.285f,.13f,.025f,-.008f,0.0f};
 glDepthMask(GL_TRUE);glDepthFunc(GL_ALWAYS);
 for(int i=0;i<trailCount-1;++i){
  int i0=(trailHead-trailCount+i+TRAIL_N)%TRAIL_N,i1=(i0+1)%TRAIL_N;
  float dx=trailX[i1]-trailX[i0],dz=trailZ[i1]-trailZ[i0];
  if(dx*dx+dz*dz>.65f*.65f)continue;
  float cx=(trailX[i0]+trailX[i1])*.5f-px,cz=(trailZ[i0]+trailZ[i1])*.5f-pz;
  if(cx*cx+cz*cz>900.0f)continue;
  const float rx[2]={std::cos(trailA[i0]),std::cos(trailA[i1])};
  const float rz[2]={-std::sin(trailA[i0]),-std::sin(trailA[i1])};
  const float scale[2]={trailDepth[i0]/.47f,trailDepth[i1]/.47f};
  const float width[2]={
   .83f+.07f*std::sin(trailX[i0]*8.1f+trailZ[i0]*4.7f),
   .83f+.07f*std::sin(trailX[i1]*8.1f+trailZ[i1]*4.7f)
  };
  glBegin(GL_TRIANGLE_STRIP);
  for(int j=0;j<11;++j){
   float baseSlope=(drop[std::min(10,j+1)]-drop[std::max(0,j-1)])/
                   (lateral[std::min(10,j+1)]-lateral[std::max(0,j-1)]);
   for(int end=0;end<2;++end){
    int idx=end?i1:i0;
    float edge=std::fabs(lateral[j])/.42f;
    float rough=std::sin(trailX[idx]*17.3f+trailZ[idx]*11.1f+j*1.9f);
    float off=lateral[j]*width[end]+rough*.010f*edge;
    float x=trailX[idx]+rx[end]*off,z=trailZ[idx]+rz[end]*off;
    float loose=std::sin(x*21.0f+z*14.0f)*.0045f*edge+
                std::sin(x*8.0f-z*11.0f)*.0035f;
    float y=trailY[idx]-drop[j]*scale[end]+loose;
    float slope=baseSlope*scale[end],nn=1.0f/std::sqrt(1.0f+slope*slope);
    glNormal3f(-slope*rx[end]*nn,nn,-slope*rz[end]*nn);
    // Muted blue-grey packed snow instead of a bright white stripe.
    float grain=rough*.012f;
    glColor3f(.49f+.13f*edge+grain,.56f+.13f*edge+grain,.68f+.14f*edge+grain);
    glVertex3f(x,y,z);
   }
  }
  glEnd();
 }
 glDepthFunc(GL_LESS);
}
static const int NFLAKE=460;static float flake[NFLAKE][3];static bool flakesInit=false;
static void updateFlakes(float dt){
 const float floorY=snowSurface(px,pz)+.08f;
 if(!flakesInit){for(int i=0;i<NFLAKE;++i){flake[i][0]=px+rr(-16,16);flake[i][1]=rr(0,10);flake[i][2]=pz+rr(-16,16);}flakesInit=true;}
 for(int i=0;i<NFLAKE;++i){
  flake[i][1]-=dt*(1.1f+.5f*float(i%5)/4);
  flake[i][0]+=dt*(.45f+.25f*std::sin(gTime*.7f+i));flake[i][2]+=dt*.12f*std::sin(gTime*.5f+i*1.7f);
  if(flake[i][1]<floorY){flake[i][1]+=12;}
  if(flake[i][0]<px-16)flake[i][0]+=32;if(flake[i][0]>px+16)flake[i][0]-=32;
  if(flake[i][2]<pz-16)flake[i][2]+=32;if(flake[i][2]>pz+16)flake[i][2]-=32;
 }
}
static void drawFlakes(){
 glPointSize(2.0f);glColor4f(.62f,.68f,.80f,1);glBegin(GL_POINTS);
 for(int i=0;i<NFLAKE;++i)glVertex3fv(flake[i]);glEnd();
}

// ---------------------------------------------------------------- shaders
static const unsigned char LIT_VS[]={
 0x00,0x23,0x76,0x65,0x72,0x73,0x69,0x6f,0x6e,0x00,0x20,0x31,0x32,0x30,0x0a,0x75,
0x6e,0x69,0x00,0x66,0x6f,0x72,0x6d,0x20,0x6d,0x61,0x74,0x00,0x34,0x20,0x75,0x4c,
0x69,0x67,0x68,0x74,0x00,0x3b,0x76,0x61,0x72,0x79,0x69,0x6e,0x67,0x00,0x20,0x76,
0x65,0x63,0x34,0x20,0x76,0x53,0x20,0x68,0x61,0x64,0x6f,0x77,0x49,0x01,0x33,0x20,
0x24,0x76,0x4e,0x30,0x03,0x61,0x6c,0x4c,0x01,0x50,0x6f,0x82,0x73,0x1c,0x01,0x57,
0x6f,0x72,0x6c,0x64,0xfc,0x04,0x20,0x43,0x6f,0x6c,0x6f,0x72,0x39,0x01,0x32,0x20,
0x00,0x76,0x55,0x56,0x3b,0x76,0x6f,0x69,0x64,0x41,0x50,0x08,0x69,0x6e,0x28,0x29,
0x7b,0x83,0x02,0x70,0x00,0x3d,0x67,0x6c,0x5f,0x4d,0x6f,0x64,0x65,0x00,0x6c,0x56,
0x69,0x65,0x77,0x4d,0x61,0x74,0x10,0x72,0x69,0x78,0x2a,0x20,0x01,0x56,0x65,0x72,
0x90,0x74,0x65,0x78,0x3b,0x12,0x06,0x6e,0x76,0x41,0x02,0x0f,0xd3,0x08,0x17,0x02,
0xd5,0x09,0x73,0x00,0x3d,0x6e,0x76,0x3b,0x01,0xb1,0x09,0x3d,0x76,0x70,0x2e,0x78,
0x79,0x7a,0xfe,0x3b,0x53,0x09,0x71,0x03,0x93,0x04,0x43,0x01,0x62,0x09,0x41,0x01,
0xf4,0x09,0x04,0x55,0x56,0xe2,0x07,0x75,0x6c,0x74,0x69,0x54,0x00,0x65,0x78,0x43,
0x6f,0x6f,0x72,0x64,0x30,0xac,0x2e,0x73,0xc0,0x11,0xf3,0x10,0x3d,0xb3,0x12,0x2a,
0xa1,0x0a,0x12,0x28,0x83,0x05,0x2b,0x6e,0xe2,0x06,0x69,0x7a,0x65,0x00,0x28,0x6e,
0x76,0x29,0x2a,0x30,0x2e,0x30,0x80,0x37,0x2c,0x31,0x2e,0x30,0x29,0x3b,0x70,0x04,
0x09,0xe0,0x07,0x69,0x74,0x30,0x17,0x3d,0x66,0x74,0x72,0x08,0x61,0x6e,0x73,0x21,
0x17,0x28,0x29,0x3b,0x7d,
};
static const unsigned short LIT_VS_RAW=395;
static const unsigned char LIT_FS[]={
 0x00,0x23,0x76,0x65,0x72,0x73,0x69,0x6f,0x6e,0x00,0x20,0x31,0x32,0x30,0x0a,0x75,
0x6e,0x69,0x00,0x66,0x6f,0x72,0x6d,0x20,0x73,0x61,0x6d,0x00,0x70,0x6c,0x65,0x72,
0x32,0x44,0x20,0x75,0x80,0x53,0x68,0x61,0x64,0x6f,0x77,0x3b,0x9f,0x01,0x80,0x75,
0x41,0x6c,0x62,0x65,0x64,0x6f,0x96,0x01,0x00,0x69,0x6e,0x74,0x20,0x75,0x4d,0x6f,
0x64,0x02,0x65,0x16,0x01,0x76,0x65,0x63,0x33,0x20,0x75,0x00,0x4c,0x69,0x67,0x68,
0x74,0x44,0x69,0x72,0x00,0x2c,0x75,0x55,0x70,0x2c,0x75,0x46,0x6f,0x10,0x67,0x43,
0x6f,0x6c,0x26,0x02,0x66,0x6c,0x6f,0x06,0x61,0x60,0x03,0x50,0x01,0x44,0x65,0x6e,
0x2c,0x75,0x20,0x54,0x69,0x6d,0x65,0x2c,0x24,0x07,0x54,0x65,0x00,0x78,0x65,0x6c,
0x2c,0x75,0x44,0x61,0x79,0x0e,0x6c,0x11,0x04,0x5d,0x05,0x70,0x08,0x50,0x6f,0x73,
0x5b,0x34,0x38,0x5d,0x8f,0x01,0x70,0x10,0x06,0x81,0x01,0x76,0x61,0x20,0x72,0x79,
0x69,0x6e,0x67,0x81,0x01,0x34,0x20,0x86,0x76,0x84,0x0c,0x48,0x01,0x33,0x20,0x76,
0x4e,0x80,0x03,0x1c,0x61,0x6c,0x4c,0x01,0x70,0x05,0x1c,0x01,0x57,0x6f,0x72,0x4c,
0x6c,0x64,0xfc,0x04,0x40,0x06,0x6f,0x72,0x39,0x01,0x32,0x20,0x20,0x76,0x55,0x56,
0x3b,0x13,0x0d,0x68,0x61,0x08,0x73,0x68,0x28,0x32,0x01,0x70,0x29,0x7b,0x72,0x00,
0x65,0x74,0x75,0x72,0x6e,0x20,0x66,0x72,0x00,0x61,0x63,0x74,0x28,0x73,0x69,0x6e,
0x28,0x40,0x64,0x6f,0x74,0x28,0x70,0x2c,0xe1,0x01,0x28,0x00,0x31,0x32,0x37,0x2e,
0x31,0x2c,0x33,0x31,0x00,0x31,0x2e,0x37,0x29,0x29,0x29,0x2a,0x34,0x00,0x33,0x37,
0x35,0x38,0x2e,0x35,0x34,0x35,0x10,0x33,0x29,0x3b,0x7d,0xa3,0x04,0x76,0x6e,0x6f,
0x98,0x69,0x73,0x65,0xc6,0x04,0x72,0x00,0x69,0x3d,0xb0,0x01,0x00,0x6f,0x72,0x28,
0x70,0x29,0x2c,0x66,0x3d,0x11,0x73,0x05,0x70,0x29,0x3b,0xa0,0x00,0x2a,0x66,0x2a,
0x00,0x28,0x33,0x2e,0x30,0x2d,0x32,0x2e,0x30,0x10,0x2a,0x66,0x29,0x3b,0x94,0x07,
0x6d,0x69,0x78,0x46,0x28,0x31,0x00,0x52,0x09,0x69,0x29,0x2c,0x73,0x00,0x2b,0x11,
0x03,0x08,0x2c,0x30,0x29,0x50,0x04,0x2e,0x78,0x29,0xc6,0x2c,0x27,0x02,0xa3,0x01,
0x30,0x2c,0x31,0xa0,0x01,0xcb,0x02,0x23,0x11,0x01,0xc2,0x02,0x66,0x2e,0x79,0x20,
0x0a,0x76,0x6f,0x60,0x69,0x64,0x20,0x6d,0x61,0x30,0x0d,0x92,0x09,0x33,0x90,0x20,
0x6e,0x3d,0x6e,0x22,0x15,0x69,0x7a,0x20,0x0b,0x07,0xd3,0x15,0x80,0x09,0x82,0x0c,
0x64,0x69,0x73,0x74,0x3d,0x60,0x6c,0x65,0x6e,0x67,0x74,0xa0,0x11,0x30,0x16,0x29,
0x1a,0x3b,0x12,0x03,0x63,0xe0,0x20,0x03,0x02,0x65,0x6d,0x69,0x18,0x73,0x3d,0x31,
0xd0,0x0b,0xb3,0x15,0x2e,0x61,0x3b,0x08,0x69,0x66,0x28,0x22,0x25,0x3d,0x3d,0x32,
0x29,0x0a,0x7b,0x80,0x02,0x3d,0x94,0x01,0x72,0x67,0x62,0x3b,0x01,0xd2,0x02,0x30,
0x2e,0x30,0x3b,0x7d,0x65,0x6c,0x74,0x73,0x65,0xd3,0x07,0x6c,0xd8,0x07,0x86,0x27,
0xf5,0x07,0x6e,0xc8,0x64,0x6c,0x3d,0x91,0x17,0x6e,0x2c,0x20,0x09,0xe2,0x02,0x04,
0x71,0x3d,0x54,0x21,0x2e,0x78,0x79,0x7a,0x2f,0x81,0xb5,0x00,0x77,0x2a,0x30,0x2e,
0x35,0x2b,0x30,0x00,0x31,0x74,0x03,0x6c,0x69,0x74,0x51,0x09,0xc1,0x08,0x71,0x2e,
0xa4,0x78,0x3e,0x20,0x07,0x26,0x26,0x80,0x00,0x3c,0x30,0x01,0x55,0x81,0x00,0x79,
0x15,0x01,0x79,0x15,0x01,0x7a,0x15,0x01,0x7a,0x89,0x11,0x01,0x29,0x7b,0x63,0x04,
0x62,0x69,0x61,0xf2,0x0a,0x08,0x30,0x31,0x36,0xc0,0x05,0x30,0x30,0x32,0x38,0xa4,
0x2a,0x28,0xc1,0x0e,0x63,0x6c,0x10,0x2b,0x28,0xc0,0x09,0x1a,0x2c,0x50,0x01,0x2c,
0x01,0x03,0xd2,0x09,0x32,0x20,0x74,0x06,0x3d,0x32,0x17,0xe9,0x30,0x2a,0x31,0x2e,
0x33,0x35,0x23,0xf5,0x0c,0xd3,0x0f,0x73,0x2b,0x3d,0x60,0x09,0x7a,0x2d,0x41,0xe1,
0x05,0x3c,0x3d,0x74,0x65,0x78,0x10,0x1f,0x65,0x14,0x32,0x44,0x65,0x03,0x2c,0x90,
0x0a,0x79,0x29,0x2e,0xe8,0x72,0x29,0x3f,0x90,0x05,0x3a,0x0f,0x03,0x0f,0x03,0x01,
0x03,0xd1,0xd3,0x1e,0x74,0x2e,0x78,0x31,0x09,0x29,0xef,0x03,0xef,0x03,0x7d,0xea,
0x03,0x2d,0xef,0x03,0xef,0x03,0xef,0x03,0xdb,0x07,0xd1,0x10,0x74,0x7f,0x40,0x26,
0xef,0x03,0xef,0x03,0xdf,0x07,0xef,0x03,0xe1,0x03,0xa1,0x1c,0x73,0x05,0xe0,0x1d,
0x32,0x15,0x27,0x64,0x67,0x65,0x3d,0x6d,0xef,0xd0,0x2b,0x31,0x00,0xb0,0x03,0xe1,
0x17,0x2d,0x70,0x00,0xb1,0x30,0x01,0x01,0xbe,0x79,0x04,0x01,0x60,0x04,0xb2,0x03,
0x11,0x32,0x10,0x01,0x2c,0xb0,0x00,0x00,0x2c,0x73,0x6d,0x6f,0x6f,0x74,0x68,0x73,
0x98,0x74,0x65,0x70,0xb2,0x06,0x30,0x00,0x35,0x2c,0xf1,0x04,0x83,0xa0,0x02,0x94,
0x3b,0x77,0x72,0x61,0x70,0x3d,0xe3,0x1d,0x83,0xf1,0x1d,0x50,0x1f,0x31,0x38,0x29,
0x2f,0x31,0x50,0x00,0x63,0xa6,0x1e,0x73,0x28,0x73,0x75,0x6e,0x70,0x2d,0xe1,0x1e,
0x33,0x49,0xb0,0x04,0x39,0x35,0xe0,0x01,0x37,0x34,0x40,0x00,0x35,0xc4,0x38,0x29,
0xc0,0x0a,0x36,0x32,0x2a,0x57,0x50,0xf2,0x02,0xc0,0x64,0x61,0x79,0x41,0x6d,0x62,
0xd2,0x08,0x34,0x03,0x8c,0x31,0x36,0xe0,0x02,0x42,0x00,0x32,0x36,0x29,0x91,0x45,
0xa5,0x41,0x01,0x32,0x51,0x09,0x32,0x37,0x40,0x00,0x34,0x40,0x01,0x9f,0xa3,0x2f,
0x40,0x58,0x31,0x05,0xf2,0x2d,0x81,0x00,0x38,0x35,0x23,0x05,0x92,0x61,0xfb,0x04,
0x30,0x34,0x41,0x08,0x30,0x35,0x52,0x00,0x7c,0x39,0x35,0xd0,0x03,0x22,0x07,0xe7,
0x58,0x94,0x0b,0xb2,0x00,0x3d,0x55,0xc0,0x03,0x2b,0x33,0x0c,0x2a,0x31,0x0f,0x2a,
0xe0,0x11,0x3b,0x25,0x20,0x59,0x28,0x21,0x61,0x69,0x3d,0x90,0x33,0x3c,0x38,0x90,
0x3b,0x2b,0x2b,0x69,0x24,0x42,0x64,0x3d,0xd6,0x5b,0x58,0x69,0x5d,0x2d,0xd2,0x56,
0xf3,0x12,0x72,0xd5,0x41,0x64,0x15,0x25,0x2e,0x61,0x92,0x37,0x2f,0x31,0x17,0x2b,
0x72,0x2a,0xb2,0x72,0x91,0x1b,0x32,0x29,0x63,0x33,0xe8,0x17,0x36,0xc1,0x14,0xd9,
0x10,0x4f,0x2c,0x72,0x62,0x1a,0x10,0x09,0x2b,0x23,0x06,0x71,0x60,0x40,0x69,0x5d,
0x2a,0x61,0x74,0x2a,0x22,0x57,0x6e,0x10,0x2c,0x64,0x2f,0x72,0xd8,0x0f,0x32,0x2e,
0x36,0xc3,0x10,0x4c,0x21,0x09,0x62,0x61,0x73,0x65,0xb9,0x45,0xa0,0x3e,0x83,0x35,
0x48,0xb0,0x3c,0x39,0x39,0x38,0x26,0x26,0xf5,0x00,0xdb,0x22,0x3d,0xf1,0x02,0x2a,
0xe9,0x27,0xb3,0x70,0x2c,0x00,0x60,0xf0,0x26,0xcb,0x03,0x04,0x84,0x4b,0x31,0xf5,
0x3f,0x6d,0x3d,0x95,0x5c,0xd2,0x64,0xa8,0x2e,0x78,0x7a,0xd0,0x3c,0x31,0x02,0x1e,
0x2b,0x9e,0x01,0xc8,0x34,0x2e,0x33,0x91,0x01,0x34,0x3b,0x93,0x06,0x99,0x21,0xe2,
0x39,0x51,0x1e,0x39,0x38,0x29,0x51,0x32,0xa2,0x1a,0x01,0x1e,0x82,0x30,0x41,0x01,
0x30,0x34,0x29,0x2a,0x6d,0xb5,0x14,0xb8,0x69,0x70,0x3d,0xa1,0x66,0x25,0x05,0xc0,
0x0e,0x31,0x6f,0x06,0xe9,0xb0,0x07,0x29,0x2a,0xe0,0x13,0x2b,0x24,0x01,0x21,0x09,
0x82,0x07,0x17,0xf3,0x4f,0xc3,0x07,0xd0,0x06,0x37,0xf1,0x00,0x30,0x34,0x2a,0xf9,
0x50,0x05,0x3b,0x7d,0x71,0x58,0x92,0x01,0x13,0x29,0xaa,0x0e,0x82,0x4b,0xb0,0x63,
0x65,0x6c,0x6c,0x04,0x6a,0xa7,0x06,0x37,0xd1,0x2e,0x1d,0xc4,0x71,0x3d,0x32,0x65,
0x61,0x02,0x25,0x01,0x74,0x77,0x3d,0x41,0x94,0x34,0x39,0x39,0x34,0x2c,0x68,0xb2,
0x0f,0x32,0x4a,0x2a,0xe0,0x00,0x33,0x91,0x07,0x36,0x35,0x21,0x25,0x29,0x9a,0x3b,
0x90,0x07,0x2b,0xb5,0x10,0x31,0x34,0x38,0x38,0x42,0x34,0x34,0x2a,0x74,0x22,0x5b,
0x35,0x23,0x61,0xc2,0x00,0x31,0x38,0xf7,0x73,0x0a,0x21,0x2d,0x70,0x00,0x2c,0xb7,
0x1d,0x41,0x17,0x80,0x3a,0x90,0x02,0x05,0x76,0x3a,0x66,0x42,0x67,0x65,0x78,0x70,
0x28,0x2d,0xd0,0x70,0x6f,0x77,0x28,0x71,0x6a,0x2a,0x25,0x89,0x60,0x25,0x37,0x40,
0x25,0xa9,0x04,0x24,0x8c,0x2c,0xe0,0x75,0x51,0x04,0x2a,0x3d,0x03,0xe2,0x28,0xd0,
0x00,0x67,0x6c,0x5f,0x46,0x72,0x61,0x69,0xb1,0x01,0x6f,0x72,0x51,0x0a,0x34,0xe2,
0x02,0x94,0x06,
};
static const unsigned short LIT_FS_RAW=2407;
static const unsigned char SKY_FS[]={
 0x00,0x23,0x76,0x65,0x72,0x73,0x69,0x6f,0x6e,0x00,0x20,0x31,0x32,0x30,0x0a,0x75,
0x6e,0x69,0x00,0x66,0x6f,0x72,0x6d,0x20,0x76,0x65,0x63,0x00,0x33,0x20,0x75,0x52,
0x2c,0x75,0x55,0x2c,0x80,0x75,0x46,0x2c,0x75,0x53,0x75,0x6e,0x70,0x00,0x40,0x6f,
0x67,0x43,0x6f,0x6c,0x3b,0x28,0x02,0x32,0x20,0x20,0x75,0x54,0x61,0x6e,0x16,0x01,
0x66,0x6c,0x08,0x6f,0x61,0x74,0x20,0x01,0x69,0x6d,0x65,0x2c,0x00,0x75,0x44,0x61,
0x79,0x6c,0x69,0x67,0x68,0x00,0x74,0x3b,0x76,0x61,0x72,0x79,0x69,0x6e,0x22,0x67,
0xf3,0x02,0x76,0x4e,0x3b,0x53,0x02,0x68,0x61,0x08,0x73,0x68,0x28,0x22,0x01,0x70,
0x29,0x7b,0x72,0x00,0x65,0x74,0x75,0x72,0x6e,0x20,0x66,0x72,0x00,0x61,0x63,0x74,
0x28,0x73,0x69,0x6e,0x28,0x40,0x64,0x6f,0x74,0x28,0x70,0x2c,0xe1,0x01,0x28,0x00,
0x31,0x32,0x37,0x2e,0x31,0x2c,0x33,0x31,0x00,0x31,0x2e,0x37,0x29,0x29,0x29,0x2a,
0x34,0x00,0x33,0x37,0x35,0x38,0x2e,0x35,0x34,0x35,0x00,0x33,0x29,0x3b,0x7d,0x76,
0x6f,0x69,0x64,0x48,0x20,0x6d,0x61,0x00,0x03,0x29,0x7b,0x12,0x0b,0x72,0x04,0x3d,
0x6e,0x80,0x08,0x61,0x6c,0x69,0x7a,0x65,0x00,0x28,0x75,0x46,0x2b,0x76,0x4e,0x2e,
0x78,0xd6,0x2a,0x21,0x0a,0x61,0x00,0x52,0xe1,0x00,0x79,0xe3,0x00,0x60,0x00,0x04,
0x55,0x29,0x94,0x08,0x65,0x3d,0x72,0x2e,0x79,0x02,0x3b,0xe2,0x03,0x73,0x6b,0x79,
0x3d,0x6d,0x69,0x0e,0x78,0xa0,0x03,0xa2,0x0e,0x01,0x08,0x33,0x28,0x30,0x2e,0x08,
0x31,0x36,0x2c,0x44,0x00,0x32,0x38,0x29,0x2c,0x00,0x73,0x6d,0x6f,0x6f,0x74,0x68,
0x73,0x74,0x14,0x65,0x70,0xa0,0x01,0x30,0x41,0x01,0x30,0x2c,0x65,0x38,0x29,0x29,
0x3b,0xc5,0x03,0x70,0x00,0x85,0x03,0x30,0x35,0x95,0xe0,0x01,0x30,0xd2,0x03,0x34,
0x8c,0x03,0x31,0x32,0x50,0x01,0x0c,0x38,0x35,0x92,0x03,0x73,0x08,0x73,0x3d,0x6d,
0x61,0x6a,0x78,0x92,0x0f,0x72,0x02,0x17,0x29,0xb1,0x03,0x62,0x05,0x2b,0x6a,0x3d,
0xf4,0x04,0x39,0x20,0x01,0x34,0x31,0x05,0x70,0x08,0x2a,0x00,0x28,0x70,0x6f,0x77,
0x28,0x73,0x2c,0x35,0x95,0x40,0x02,0x2a,0xf1,0x04,0x2b,0xf3,0x00,0x34,0x38,0x04,
0x01,0x41,0x50,0x00,0x28,0x31,0x2e,0x30,0x2d,0xfe,0x0a,0x36,0x13,0x40,0x07,0x00,
0x02,0x34,0x29,0x41,0x0f,0x32,0x20,0x67,0x01,0xd1,0x05,0x32,0x28,0x61,0x74,0x61,
0x6e,0x28,0x00,0x72,0x2e,0x7a,0x2c,0x72,0x2e,0x78,0x29,0x84,0x2a,0x37,0xa1,0x02,
0x65,0x2a,0x31,0x34,0x32,0x08,0x09,0x72,0x02,0x63,0x3d,0x70,0x0a,0x6f,0x72,0x28,
0x67,0x09,0x06,0x0b,0x74,0x3d,0x54,0x05,0x39,0x39,0x34,0x2c,0x6d,0x02,0x1d,0x63,
0x10,0x1a,0xfa,0x06,0x33,0x02,0x07,0x61,0x0e,0x2a,0x69,0xd0,0x00,0x36,0x2b,0x60,
0x07,0x2a,0x01,0x1e,0x42,0x22,0x2a,0x50,0x33,0x2e,0x30,0x2b,0x73,0x03,0x2b,0xa0,
0x00,0x29,0xbc,0x2a,0x35,0xd1,0x06,0x64,0x0b,0x06,0x24,0x29,0x10,0x73,0xd0,0x00,
0x61,0x92,0x1a,0x64,0x61,0x79,0x53,0xf4,0x16,0xb4,0x11,0x35,0x46,0x38,0x91,0x06,
0xb1,0x16,0x37,0x36,0x29,0x05,0x18,0x32,0xe5,0x51,0x16,0x33,0x41,0x00,0x34,0x37,
0x9f,0x1b,0xf5,0x17,0x99,0x1b,0x03,0x83,0x05,0xe7,0x2b,0x29,0x3b,0x67,0x6c,0x5f,
0x46,0xa4,0x72,0x61,0xf1,0x20,0x6f,0x72,0x51,0x08,0x34,0x72,0x02,0x01,0x72,0x11,
0x7d,
};
static const unsigned short SKY_FS_RAW=828;
static const unsigned char POST_FS[]={
 0x00,0x23,0x76,0x65,0x72,0x73,0x69,0x6f,0x6e,0x00,0x20,0x31,0x32,0x30,0x0a,0x75,
0x6e,0x69,0x00,0x66,0x6f,0x72,0x6d,0x20,0x73,0x61,0x6d,0x00,0x70,0x6c,0x65,0x72,
0x32,0x44,0x20,0x75,0x10,0x54,0x65,0x78,0x3b,0x65,0x01,0x76,0x65,0x63,0x40,0x32,
0x20,0x75,0x52,0x65,0x73,0x16,0x01,0x66,0x10,0x6c,0x6f,0x61,0x74,0x40,0x02,0x69,
0x6d,0x65,0x00,0x3b,0x76,0x61,0x72,0x79,0x69,0x6e,0x67,0x21,0x53,0x02,0x76,0x55,
0x56,0x3b,0xc3,0x01,0x62,0x61,0x0a,0x79,0x90,0x04,0x28,0x52,0x01,0x61,0x29,0x7b,
0x61,0x02,0x3d,0x60,0x01,0x6f,0x72,0x28,0x61,0x29,0x3b,0x00,0x72,0x65,0x74,0x75,
0x72,0x6e,0x20,0x66,0x00,0x72,0x61,0x63,0x74,0x28,0x61,0x2e,0x78,0x00,0x2f,0x32,
0x2e,0x30,0x2b,0x61,0x2e,0x79,0x02,0x2a,0x31,0x00,0x30,0x2e,0x37,0x35,0x29,0x3b,
0x3a,0x7d,0x38,0x04,0x34,0x36,0x04,0x84,0x03,0x94,0x05,0x30,0x2e,0x10,0x35,0x2a,
0x61,0x29,0x00,0x03,0x32,0x35,0x2b,0x87,0x24,0x01,0xc0,0x05,0x94,0x03,0x68,0x61,
0x73,0x68,0x73,0x03,0x06,0x70,0x76,0x03,0x03,0x07,0x73,0x69,0x6e,0x28,0x64,0x20,
0x6f,0x74,0x28,0x70,0x2c,0xe1,0x01,0x28,0x31,0x00,0x32,0x2e,0x39,0x38,0x39,0x38,
0x2c,0x37,0x00,0x38,0x2e,0x32,0x33,0x33,0x29,0x29,0x29,0x00,0x2a,0x34,0x33,0x37,
0x35,0x38,0x2e,0x35,0x18,0x34,0x35,0x33,0xd0,0x04,0x22,0x04,0x73,0x6e,0x61,0x52,
0x70,0xc3,0x04,0x75,0x76,0xd5,0x04,0x28,0xe3,0x0c,0x75,0x24,0x76,0x2a,0x81,0x11,
0x29,0x2b,0xd0,0x08,0x29,0x2f,0x01,0x32,0x12,0x7d,0x76,0x6f,0x69,0x64,0x20,0x6d,
0x52,0x61,0x70,0x06,0x29,0x7b,0x23,0x08,0x3d,0x60,0x11,0x2d,0x23,0x10,0x02,0xa4,
0x11,0x72,0x32,0x3d,0x13,0x08,0x70,0x29,0x02,0x3b,0x02,0x02,0x6f,0x66,0x66,0x3d,
0x70,0x2a,0x11,0x10,0x0d,0x30,0x30,0x34,0x90,0x04,0x30,0x32,0x32,0x08,0x2a,0x72,
0x32,0xb2,0x01,0x34,0x20,0x63,0x67,0x10,0x3d,0x74,0x65,0x78,0x20,0x07,0x65,0x32,
0x44,0x8a,0x28,0x61,0x19,0x2c,0xe3,0x08,0x55,0x56,0x29,0x12,0x02,0x40,0x33,0x20,
0x63,0x6f,0x6c,0x3d,0x81,0x00,0x28,0x0b,0x7f,0x02,0x72,0x02,0x2b,0xe0,0x05,0x29,
0x29,0x2e,0x72,0xc0,0x2c,0x63,0x67,0x2e,0x67,0x2c,0x4f,0x02,0x42,0x02,0x6a,0x2d,
0x43,0x02,0x62,0x34,0x05,0x62,0x24,0x05,0xc0,0x08,0x29,0x51,0x54,0x0b,0x74,0x77,
0x3d,0xd0,0x00,0x3b,0xf0,0x1f,0x28,0x00,0x69,0x6e,0x74,0x20,0x69,0x3d,0x30,0x3b,
0x00,0x69,0x3c,0x38,0x3b,0x2b,0x2b,0x69,0x29,0x06,0x7b,0x13,0x02,0x32,0x1e,0x61,
0x74,0x28,0x69,0x29,0x00,0x2a,0x32,0x2e,0x33,0x39,0x39,0x39,0x36,0x81,0x05,0x0f,
0x3d,0x73,0x71,0x72,0x74,0x28,0x31,0x13,0xcb,0xe2,0x01,0xd3,0x12,0x38,0xb0,0x05,
0x2a,0x37,0x20,0x05,0x72,0x0e,0x8e,0x73,0x6d,0x0e,0x91,0x0b,0x22,0x1a,0x63,0x6f,
0x73,0x90,0x1d,0x6a,0x2c,0x81,0x1b,0x61,0xf0,0x19,0x72,0x62,0x16,0x55,0x09,0x77,
0x40,0x3d,0x31,0x2e,0x30,0x2d,0x72,0xc1,0x04,0x3b,0x00,0x62,0x6c,0x2b,0x3d,0x73,
0x2e,0x72,0x67,0x00,0x62,0x2a,0x73,0x2e,0x61,0x2a,0x77,0x3b,0x80,0x74,0x77,0x2b,
0x3d,0x77,0x3b,0x7d,0xf1,0x11,0x0c,0x63,0x6c,0xa0,0x2d,0x90,0x04,0x6c,0x2b,0x62,
0x6c,0xa0,0x2f,0x74,0x77,0x2a,0x31,0x50,0x23,0x2c,0xe0,0x0c,0xf6,0x2c,0xd0,0x03,
0xa5,0x04,0x6c,0x52,0x19,0x30,0x02,0x91,0x21,0xa1,0x0f,0x88,0x32,0x39,0x39,0x30,
0x02,0x35,0x38,0x37,0x50,0x00,0x18,0x31,0x31,0x34,0xf0,0x16,0xa1,0x04,0x6d,0x69,
0x78,0x41,0xc1,0x20,0x33,0x28,0x6c,0x29,0x2c,0xc1,0x02,0x30,0xbc,0x2e,0x38,0x20,
0x04,0x95,0x01,0x11,0x01,0x30,0x00,0x2a,0x31,0x00,0xdc,0x28,0x33,0xa0,0x09,0xc0,
0x2d,0xc1,0x00,0x29,0x91,0x04,0x90,0x2d,0x93,0x71,0x01,0xa5,0x15,0x39,0x30,0x40,
0x01,0x39,0x37,0x31,0x08,0x56,0x38,0x94,0x01,0xc2,0x0c,0x32,0xe0,0x09,0x35,0xf1,
0x00,0x2b,0xbc,0x3d,0x28,0x82,0x2c,0xb3,0x26,0x00,0x11,0xc3,0x26,0x29,0xb1,0x24,
0xc9,0x91,0x2f,0x30,0x32,0x25,0x25,0x64,0x3d,0xb4,0x32,0xaf,0x02,0x98,0x2e,0x34,
0x37,0xd2,0x09,0x93,0x01,0x6d,0x61,0x33,0x0a,0xc9,0x81,0x1d,0x2a,0x34,0x50,0x00,
0x2b,0x64,0xd3,0x18,0xb1,0x00,0x00,0x3b,0x67,0x6c,0x5f,0x46,0x72,0x61,0x67,0xa0,
0x43,0x6f,0x6c,0x6f,0x72,0x51,0x0a,0x34,0xb2,0x02,0x01,0x32,0x12,0x7d,
};
static const unsigned short POST_FS_RAW=1074;


static const char* DEPTH_VS="#version 120\nuniform mat4 uLight; void main(){ gl_Position=uLight*gl_ModelViewMatrix*gl_Vertex; }";
static const char* DEPTH_FS="#version 120\nvoid main(){ }";
static const char* SKY_VS="#version 120\nvarying vec2 vN; void main(){ gl_Position=gl_Vertex; vN=gl_Vertex.xy; }";

static const char* POST_VS="#version 120\nvarying vec2 vUV; void main(){ gl_Position=gl_Vertex; vUV=gl_Vertex.xy*0.5+0.5; }";


// ---------------------------------------------------------------- render targets + frame
static GLuint shadowFbo=0,shadowTex=0,rtFbo=0,rtColor=0,rtDepth=0;
static GLuint progLit=0,progDepth=0,progSky=0,progPost=0;
static int rtW=0,rtH=0,pixMode=1;static const int pixModes[]={270,360,540,0};
static bool fancy=false;
static constexpr int SHADOW_SIZE=1024;static const float SHADOW_HALF=18.0f;
static float sunX=-.62f,sunY=.46f,sunZ=.30f;
static float FOG_COL[3]={.17f,.19f,.27f};

static void matMul(const GLfloat*a,const GLfloat*b,GLfloat*r){
 for(int c=0;c<4;++c)for(int row=0;row<4;++row){r[c*4+row]=0;for(int k=0;k<4;++k)r[c*4+row]+=a[k*4+row]*b[c*4+k];}
}
static void rotV(const GLfloat*m,float x,float y,float z,float*o){
 o[0]=m[0]*x+m[4]*y+m[8]*z;o[1]=m[1]*x+m[5]*y+m[9]*z;o[2]=m[2]*x+m[6]*y+m[10]*z;
}
static void ensureTargets(){
 int lh=pixModes[pixMode];if(lh<=0||lh>height)lh=height;
 int lw=std::max(1,int(std::lround(lh*float(width)/float(height))));
 if(rtFbo&&lw==rtW&&lh==rtH)return;
 rtW=lw;rtH=lh;
 if(!rtFbo){pGenFramebuffers(1,&rtFbo);glGenTextures(1,&rtColor);glGenTextures(1,&rtDepth);}
 glBindTexture(GL_TEXTURE_2D,rtColor);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,K_CLAMP_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,K_CLAMP_EDGE);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,rtW,rtH,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
 glBindTexture(GL_TEXTURE_2D,rtDepth);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexImage2D(GL_TEXTURE_2D,0,K_DEPTH24,rtW,rtH,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
 pBindFramebuffer(K_FB,rtFbo);
 pFramebufferTexture2D(K_FB,K_COLOR_ATT0,GL_TEXTURE_2D,rtColor,0);pFramebufferTexture2D(K_FB,K_DEPTH_ATT,GL_TEXTURE_2D,rtDepth,0);
 if(pCheckFramebufferStatus(K_FB)!=K_FB_OK)fancy=false;
 pBindFramebuffer(K_FB,0);
}
static const unsigned char TV_TEXT[]={
 0x00,0x2e,0x2e,0x2e,0x61,0x6e,0x64,0x20,0x74,0x00,0x68,0x65,0x20,0x72,0x6f,0x61,
 0x64,0x73,0x00,0x20,0x61,0x72,0x65,0x20,0x73,0x74,0x69,0x00,0x6c,0x6c,0x20,0x63,
 0x6f,0x76,0x65,0x72,0x00,0x65,0x64,0x20,0x69,0x6e,0x20,0x69,0x63,0x10,0x65,0x2e,
 0x00,0x54,0x30,0x02,0x63,0x69,0x74,0x02,0x79,0x80,0x01,0x75,0x6e,0x63,0x69,0x6c,
 0x20,0x00,0x73,0x61,0x79,0x73,0x20,0x72,0x65,0x70,0x40,0x61,0x69,0x72,0x73,0x20,
 0x77,0x21,0x03,0x77,0x40,0x61,0x69,0x74,0x20,0x75,0x6e,0xe0,0x03,0x20,0x40,0x73,
 0x70,0x72,0x69,0x6e,0x67,0x50,0x03,0x65,0x00,0x6d,0x70,0x65,0x72,0x61,0x74,0x75,
 0x72,0x02,0x65,0x44,0x02,0x64,0x72,0x6f,0x70,0x20,0x61,0x0c,0x67,0x61,0x70,0x05,
 0x11,0x06,0x6e,0x69,0x67,0x68,0x80,0x74,0x2e,0x00,0x53,0x74,0x61,0x79,0xa0,0x06,
 0x00,0x73,0x69,0x64,0x65,0x20,0x69,0x66,0x20,0x00,0x79,0x6f,0x75,0x20,0x63,0x61,
 0x6e,0x2e,0x08,0x20,0x4d,0x6f,0x00,0x09,0x61,0x66,0x74,0x65,0x02,0x72,0x42,0x0a,
 0x62,0x72,0x65,0x61,0x6b,0x2e,0x80,0x00,0x57,0x65,0x6c,0x63,0x6f,0x6d,0xe0,0x00,
 0x40,0x61,0x63,0x6b,0x2e,0x20,0x48,0x70,0x0a,0x20,0x20,0x69,0x73,0x20,0x74,0x6f,
 0xc2,0x04,0x27,0x73,0x00,0x20,0x6c,0x6f,0x63,0x61,0x6c,0x20,0x66,0x11,0xb0,0x03,
 0x63,0x61,0x73,0xd0,0x05,0x41,0x20,0x71,0x00,0x75,0x69,0x65,0x74,0x20,0x65,0x76,
 0x65,0x02,0x6e,0x60,0x09,0x20,0x61,0x63,0x72,0x6f,0x73,0x03,0x00,0x03,0x10,0x05,
 0x64,0x69,0x73,0x74,0x72,0x69,0x02,0x63,0x40,0x02,0x56,0x69,0x73,0x69,0x62,0x69,
 0x0a,0x6c,0x21,0x0e,0x6d,0xc0,0x08,0x62,0x65,0x20,0x70,0x80,0x6f,0x6f,0x72,0x20,
 0x6e,0x65,0x61,0xb3,0x07,0x4a,0x68,0xd0,0x0b,0x73,0x71,0x10,0x61,0x74,0xd1,0x06,
 0x61,0xc7,0xb0,0x0c,0x10,0x06,0xa2,0x01,0x77,0x65,0x61,0x60,0x00,0xb0,0x00,0x87,
 0x13,0x08,0x41,0x02,0x10,0x02,0x77,0x65,0x65,0x6b,0xc0,0x08,0x10,0x63,0x68,0x61,
 0x72,0x12,0x03,0x63,0x6c,0x69,0x1c,0x6d,0x62,0xe2,0x07,0xd1,0x0f,0x51,0x09,0x66,
 0x61,0x6d,0xb3,0x00,0x07,0xf0,0x05,0x73,0x6f,0x60,0x01,0xd1,0x04,0x61,0xe0,0x15,
 0x44,0x6c,0x64,0x85,0x0a,0x2e,0x00,0x4c,0xe0,0x09,0x65,0x84,0x6e,0x65,0x10,0x16,
 0x6b,0x65,0x65,0x70,0x30,0x11,0x0c,0x6c,0x6c,0x11,0x04,0xc0,0x13,0x66,0x72,0x6f,
 0x6d,0x81,0xc2,0x07,0x6e,0x6f,0x72,0x74,0x68,0x20,0x91,0x13,0xd8,0x2e,0x00,0x59,
 0x70,0x13,0x21,0x1c,0x6c,0x62,0x03,0x91,0x02,0x00,0x74,0x6f,0x20,0x6c,0x61,0x74,
 0x65,0x2d,0x01,0x82,0x09,0x20,0x72,0x61,0x64,0x69,0x6f,0x20,0x00,0x54,0x56,0x2e,
 0x00,0x50,0x6c,0x65,0x61,0x86,0x73,0xb1,0x1e,0xf1,0x1f,0x62,0x79,0x2e,0x20,0xf1,
 0x1d,0x30,0x73,0x69,0x67,0x6e,0x80,0x13,0xb0,0x0a,0x75,0x6e,0x09,0x90,0x01,0x62,
 0x6c,0x20,0x05,0x41,0x20,0x74,0x65,0x40,0x73,0x74,0x20,0x70,0x61,0x74,0x40,0x18,
 0x6e,0x9b,0x00,0x1f,0xb0,0x1c,0x6e,0xe0,0x0f,0x36,0x19,0x69,0x6e,0x90,0x00,0x0a,
 0x66,0x30,0x18,0x6e,0x61,0x22,0x4e,0x6f,0x20,0x66,0x26,0x75,0x00,0x09,0xc0,0x01,
 0x69,0x6e,0x10,0x0d,0x6d,0x61,0x18,0x74,0x69,0x6f,0x20,0x24,0x10,0x03,0x76,0x61,
 0x69,0x7a,0x6c,0x33,0x05,0x42,0xc1,0x26,0xa1,0x19,0x23,0x21,0xb0,0x21,0x75,0x49,
 0xd0,0x1c,0x73,0x68,0x90,0x0c,0x6c,0x79,0x40,0x0f,0x4f,0x00,0x43,0x41,0x4c,0x20,
 0x52,0x45,0x53,0x49,0x00,0x44,0x45,0x4e,0x54,0x00,0x48,0x4f,0x57,0x00,0x27,0x53,
 0x20,0x4c,0x49,0x46,0x45,0x20,0x00,0x49,0x4e,0x20,0x54,0x48,0x49,0x53,0x20,0x00,
 0x54,0x4f,0x57,0x4e,0x3f,0x00,0x4b,0x4e,0x40,0x4f,0x57,0x20,0x41,0x4e,0x59,0x20,
 0x01,0x4e,0x52,0x47,0xb0,0x01,0x54,0x45,0x30,0x03,0x54,0xb0,0x00,0x3f,0x00,0x00,
 0x53,0x45,0x45,0x20,0x59,0x4f,0x55,0x5f,0x70,0x0e,0x00,0x0b,0x10,0x1d,0xf2,0x1f,
 0x41,0x0e,0x61,0xf1,0x21,0x77,0x15,0x31,0x1c,0x49,0x50,0x12,0x6b,0xc0,0x25,0x62,
 0x6f,0x75,0x13,0xe0,0x19,0x41,0x1b,0x72,0x79,0x02,0x0d,0x6c,0x61,0x6b,0x84,0x65,
 0x2c,0xd1,0x08,0x70,0x73,0x2c,0x20,0x14,0x1e,0x08,0x6e,0x6f,0x74,0x50,0x30,0x62,
 0x6f,0x61,0x72,0x02,0x64,0x20,0x11,0x52,0x52,0x4f,0x57,0x53,0x20,0x00,0x2f,0x20,
 0x44,0x2d,0x50,0x41,0x44,0x20,0x80,0x53,0x45,0x4c,0x45,0x43,0x54,0x20,0x01,0x00,
 0x02,0x41,0x40,0x01,0x45,0x20,0x54,0x41,0x4c,0x4b,0x01,0xe2,0x00,0x42,0x20,0x43,
 0x4c,0x4f,0x53,0x45,0x00,0x00
};
static const unsigned short TV_TEXT_RAW=871;
static const unsigned short TV_TEXT_OFFSETS[16]={0,43,97,137,183,231,268,307,344,381,417,464,506,547,594,631};
static const unsigned short DIALOG_TEXT_OFFSETS[7]={662,677,702,729,738,781,822};
static char tvText[872];static bool tvTextReady=false;
static void drawTVSubtitle(){
 if(!subtitleFont||interiorKind!=2)return;
 if(!tvTextReady){if(!unpackData(TV_TEXT,sizeof(TV_TEXT),TV_TEXT_RAW,tvText))return;tvTextReady=true;}
 int line=int(gTime/7.0f)%4;
 glPushAttrib(GL_ALL_ATTRIB_BITS);if(pUseProgram)pUseProgram(0);
 glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 glColor4f(.015f,.018f,.02f,.88f);glBegin(GL_QUADS);glVertex2f(width*.18f,36);glVertex2f(width*.82f,36);glVertex2f(width*.82f,78);glVertex2f(width*.18f,78);glEnd();
 glColor3f(.94f,.91f,.82f);glRasterPos2f(width*.20f,51);glListBase(subtitleFont);const char* msg=tvText+TV_TEXT_OFFSETS[tvChannel*4+line];glCallLists((GLsizei)std::strlen(msg),GL_UNSIGNED_BYTE,msg);
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}
static void renderShopBrowse(){
 float aspect=float(width)/float(height);
 if(fancy)ensureTargets();
 if(fancy)pBindFramebuffer(K_FB,rtFbo);
 glViewport(0,0,fancy?rtW:width,fancy?rtH:height);
 glClearColor(.105f,.095f,.082f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
 glDisable(GL_FOG);glDisable(GL_BLEND);if(pUseProgram)pUseProgram(0);
 float top=.5f*std::tan(29.0f*PI/180.0f);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,.25,60);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 // Close, slightly elevated customer view, as if leaning over the counter.
 glTranslatef(0,-2.55f,-10.8f);glRotatef(19,1,0,0);glTranslatef(0,-.15f,0);
 glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 GLfloat amb[4]={.72f,.68f,.60f,1},dif[4]={.90f,.82f,.68f,1},lp[4]={-3,7,4.5f,1};
 glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);glLightfv(GL_LIGHT0,GL_POSITION,lp);
 // A broad wooden counter fills the close-up frame.
 cube(0,1.18f,0,7.9f,.28f,3.35f,.48f,.34f,.24f);
 cube(0,.62f,0,7.65f,.92f,3.08f,.36f,.23f,.15f);
 for(int side=-1;side<=1;side+=2)for(int z=-1;z<=1;z+=2)
  cube(side*3.55f,.62f,z*1.35f,.16f,1.05f,.16f,.28f,.18f,.12f);
 // Fifteen physical goods arranged in three rows of five.
 for(int row=0;row<3;++row)for(int col=0;col<5;++col){
  int idx=row*5+col;float x=(col-2)*1.48f,z=(row-1)*.91f;
  glDisable(GL_LIGHTING);glLineWidth(idx==shopBrowseSelection?2.4f:1.35f);
  if(idx==shopBrowseSelection)glColor3f(.98f,.97f,.91f);else glColor3f(.43f,.44f,.43f);
  glBegin(GL_LINE_LOOP);
  glVertex3f(x-.61f,1.333f,z-.36f);glVertex3f(x+.61f,1.333f,z-.36f);
  glVertex3f(x+.61f,1.333f,z+.36f);glVertex3f(x-.61f,1.333f,z+.36f);
  glEnd();glEnable(GL_LIGHTING);
  float lift=idx==shopBrowseSelection?.13f+.035f*std::sin(shopBrowseTime*2.7f):0.0f;
  float spin=idx==shopBrowseSelection?shopBrowseTime*34.0f:float(idx*17);
  glPushMatrix();glTranslatef(x,1.39f+lift,z);glRotatef(spin,0,1,0);
  switch(idx%5){
   case 0:cube(0,.22f,0,.62f,.44f,.48f,.73f,.39f,.24f);cube(0,.46f,0,.48f,.08f,.38f,.88f,.76f,.58f);break;
   case 1:softBall(0,.25f,0,.31f,.30f,.31f,.72f,.48f,.32f);cube(0,.56f,0,.20f,.10f,.20f,.84f,.72f,.48f);break;
   case 2:cube(0,.24f,0,.48f,.48f,.48f,.30f,.48f,.55f);cube(0,.50f,0,.42f,.08f,.42f,.82f,.79f,.68f);break;
   case 3:prism(0,.02f,0,.31f,.55f,7,.66f,.31f,.24f);cube(0,.59f,0,.38f,.08f,.38f,.86f,.77f,.60f);break;
   default:softBall(0,.23f,0,.38f,.22f,.30f,.43f,.58f,.39f);cube(0,.43f,0,.50f,.08f,.38f,.77f,.67f,.48f);break;
  }
  glPopMatrix();
 }
 glDisable(GL_LIGHTING);
 if(fancy){
  pBindFramebuffer(K_FB,0);glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);
  glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
  pUseProgram(progPost);glBindTexture(GL_TEXTURE_2D,rtColor);
  pUniform1i(pGetUniformLocation(progPost,"uTex"),0);
  pUniform2f(pGetUniformLocation(progPost,"uRes"),float(rtW),float(rtH));
  pUniform1f(pGetUniformLocation(progPost,"uTime"),gTime);
  glBegin(GL_QUADS);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);glEnd();
  pUseProgram(0);glEnable(GL_DEPTH_TEST);
 }
}
static void renderInterior(){
 float aspect=float(width)/float(height);
 if(fancy)ensureTargets();
 if(fancy)pBindFramebuffer(K_FB,rtFbo);
 glViewport(0,0,fancy?rtW:width,fancy?rtH:height);
 glClearColor(.075f,.070f,.068f,1.0f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
 glDisable(GL_FOG);glDisable(GL_BLEND);if(pUseProgram)pUseProgram(0);
 float top=.5f*std::tan(32.0f*PI/180.0f);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,.25,80.0);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 // Fixed room framing: camera stays anchored to the interior, not the player.
  glTranslatef(0,0,-11.5f);glRotatef(34.0f,1,0,0);glTranslatef(0,-1.05f,0);
 glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);
 glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 GLfloat amb[4]={.68f,.62f,.54f,1},dif[4]={.82f,.72f,.58f,1},lp[4]={-2.8f,6.5f,3.5f,1};
 glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);glLightfv(GL_LIGHT0,GL_POSITION,lp);
 drawInteriorRoom();
 if(interiorKind==4)drawRigCharacter(SPECIES_CAT,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==5)drawRigCharacter(SPECIES_RACCOON,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==6)drawRigCharacter(SPECIES_BUNNY,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==7)drawRigCharacter(SPECIES_BEAR,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==1)drawHumanShopkeeper(0.0f,-1.62f,PI,shopBrowseTime);
 drawRigCharacter(playerSpecies,px,pz,facing,walkPhase,runPhase,walkWeight,runWeight,idleVariant[playerSpecies],idleClock[playerSpecies],inventoryAnim,inventoryTime);
 glDisable(GL_LIGHTING);
 if(fancy){
  pBindFramebuffer(K_FB,0);glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);
  glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
  pUseProgram(progPost);glBindTexture(GL_TEXTURE_2D,rtColor);
  pUniform1i(pGetUniformLocation(progPost,"uTex"),0);
  pUniform2f(pGetUniformLocation(progPost,"uRes"),float(rtW),float(rtH));
  pUniform1f(pGetUniformLocation(progPost,"uTime"),gTime);
  glBegin(GL_QUADS);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);glEnd();
  pUseProgram(0);glEnable(GL_DEPTH_TEST);
 }
 drawTVSubtitle();
 if(!wardrobeOpen&&interiorKind==2&&subtitleFont){
  const char* prompt=nullptr;
  if(std::fabs(px-5.12f)<1.9f&&std::fabs(pz-.45f)<1.9f)prompt="E - OPEN WARDROBE";
  else if(std::fabs(px-3.35f)<1.9f&&std::fabs(pz+2.25f)<2.0f)prompt="E - SLEEP UNTIL MORNING";
  if(prompt){
   glPushAttrib(GL_ALL_ATTRIB_BITS);if(pUseProgram)pUseProgram(0);
   glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
   glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
   glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
   glColor4f(.015f,.02f,.025f,.78f);glBegin(GL_QUADS);glVertex2f(width*.36f,105);glVertex2f(width*.64f,105);glVertex2f(width*.64f,139);glVertex2f(width*.36f,139);glEnd();
   glColor3f(.94f,.91f,.82f);glListBase(subtitleFont);glRasterPos2f(width*.38f,117);glCallLists((GLsizei)std::strlen(prompt),GL_UNSIGNED_BYTE,prompt);
   glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
  }
 }
 if(wardrobeOpen){
  glPushAttrib(GL_ALL_ATTRIB_BITS);if(pUseProgram)pUseProgram(0);
  glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
  glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
  glColor4f(.025f,.03f,.035f,.92f);glBegin(GL_QUADS);glVertex2f(width*.28f,height*.25f);glVertex2f(width*.72f,height*.25f);glVertex2f(width*.72f,height*.75f);glVertex2f(width*.28f,height*.75f);glEnd();
  if(subtitleFont){glListBase(subtitleFont);glColor3f(.92f,.89f,.80f);
   const char* title="WARDROBE - CHOOSE YOUR CLOTHES";glRasterPos2f(width*.32f,height*.68f);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);
   for(int i=0;i<4;++i){char line[96];std::sprintf(line,"%d  %s%s",i+1,outfitNames[i],i==outfitStyle?"   < SELECTED >":"");glRasterPos2f(width*.34f,height*(.59f-i*.075f));glCallLists((GLsizei)std::strlen(line),GL_UNSIGNED_BYTE,line);}
   const char* hint="PRESS 1-4 TO CHANGE | E TO CLOSE";glRasterPos2f(width*.32f,height*.31f);glCallLists((GLsizei)std::strlen(hint),GL_UNSIGNED_BYTE,hint);
  }
  glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
 }
}
static void drawWorld(){
 if(shopSignTexture){
  if(fancy&&pActiveTexture){pActiveTexture(K_TEXTURE1);glBindTexture(GL_TEXTURE_2D,shopSignTexture);pActiveTexture(0x84C0);}
  else glBindTexture(GL_TEXTURE_2D,shopSignTexture);
 }
 glCallList(listWorld);
 if(shopSignTexture){
  if(fancy&&pActiveTexture){pActiveTexture(K_TEXTURE1);glBindTexture(GL_TEXTURE_2D,0);pActiveTexture(0x84C0);}
  else glBindTexture(GL_TEXTURE_2D,0);
 }
 drawCharacters();
}
static void promptRoundRect(float x0,float y0,float x1,float y1,float r){
 const float cx=(x0+x1)*.5f,cy=(y0+y1)*.5f;
 glBegin(GL_TRIANGLE_FAN);glVertex2f(cx,cy);
 const float centers[4][2]={{x1-r,y0+r},{x1-r,y1-r},{x0+r,y1-r},{x0+r,y0+r}};
 const float starts[4]={-90.0f,0.0f,90.0f,180.0f};
 for(int c=0;c<4;++c)for(int j=0;j<=6;++j){float a=(starts[c]+15.0f*j)*PI/180.0f;glVertex2f(centers[c][0]+std::cos(a)*r,centers[c][1]+std::sin(a)*r);}
 glEnd();
}
static void drawInteractionPrompt(){
 if(!subtitleFont||inventoryAnim>.01f||conversationAnim>.01f||interactionPromptAlpha<.015f)return;
 const char* label=interactionHint();if(!label)return;
 float a=interactionPromptAlpha,pulse=.5f+.5f*std::sin(gTime*2.6f),bob=std::sin(gTime*2.0f)*2.0f;
 const float cx=width*.5f,cy=78.0f+bob,panelW=190.0f,panelH=48.0f;
 glPushAttrib(GL_ALL_ATTRIB_BITS);if(pUseProgram)pUseProgram(0);
 glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 glColor4f(.28f,.78f,.42f,a*(.055f+.035f*pulse));promptRoundRect(cx-panelW*.5f-7,cy-panelH*.5f-7,cx+panelW*.5f+7,cy+panelH*.5f+7,18.0f);
 glColor4f(.035f,.055f,.052f,a*.88f);promptRoundRect(cx-panelW*.5f,cy-panelH*.5f,cx+panelW*.5f,cy+panelH*.5f,14.0f);
 glColor4f(.18f,.72f,.34f,a*(.22f+.16f*pulse));glBegin(GL_TRIANGLE_FAN);glVertex2f(cx-66,cy);
 for(int i=0;i<=24;++i){float t=2.0f*PI*i/24.0f;glVertex2f(cx-66+19.0f*std::cos(t),cy+19.0f*std::sin(t));}glEnd();
 glColor4f(.18f,.62f,.31f,a);glBegin(GL_TRIANGLE_FAN);glVertex2f(cx-66,cy);
 for(int i=0;i<=24;++i){float t=2.0f*PI*i/24.0f;glVertex2f(cx-66+15.0f*std::cos(t),cy+15.0f*std::sin(t));}glEnd();
 glColor4f(1.0f,.98f,.91f,a);glListBase(subtitleFont);glRasterPos2f(cx-70,cy-5);glCallLists(1,GL_UNSIGNED_BYTE,"A");
 glColor4f(.94f,.93f,.86f,a);glRasterPos2f(cx-40,cy-5);glCallLists((GLsizei)std::strlen(label),GL_UNSIGNED_BYTE,label);
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}
static void drawClockOverlay(){
 if(!subtitleFont||inventoryAnim>.01f)return;
 int hh=int(worldHour),mm=int((worldHour-hh)*60.0f);char clock[64];std::sprintf(clock,"DAY %02d   %02d:%02d",dayNumber,hh,mm);
 glPushAttrib(GL_ALL_ATTRIB_BITS);if(pUseProgram)pUseProgram(0);
 glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 glColor4f(.015f,.02f,.025f,.62f);glBegin(GL_QUADS);glVertex2f(width-190,height-42);glVertex2f(width-18,height-42);glVertex2f(width-18,height-12);glVertex2f(width-190,height-12);glEnd();
 glColor3f(.88f,.88f,.82f);glListBase(subtitleFont);glRasterPos2f(width-178,height-32);glCallLists((GLsizei)std::strlen(clock),GL_UNSIGNED_BYTE,clock);
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}

static void renderConversationPanel(){
 if(conversationAnim<.002f||conversationNPC<0)return;
 const int panelW=std::max(1,int(width*.44f)),panelX=width-int(panelW*conversationAnim),viewH=std::max(1,int(height*.72f));
 glPushAttrib(GL_ALL_ATTRIB_BITS);glEnable(GL_SCISSOR_TEST);glScissor(panelX,0,panelW,height);glViewport(panelX,0,panelW,viewH);glClearColor(.055f,.066f,.065f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDisable(GL_FOG);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);if(pUseProgram)pUseProgram(0);
 float aspect=float(panelW)/float(viewH),top=.5f*std::tan(24.0f*PI/180.0f);glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,.25,40);glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glTranslatef(0,-1.28f,-5.4f);
 glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);GLfloat amb[4]={.72f,.68f,.60f,1},dif[4]={.94f,.87f,.76f,1},lp[4]={-2,5,4,1};glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);glLightfv(GL_LIGHT0,GL_POSITION,lp);
 const TownNPC&n=townNPCs[conversationNPC];drawRigCharacter(n.species,0,0,0,0,0,0,0,1,conversationTime,-1,0);
 glDisable(GL_LIGHTING);glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopMatrix();glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);glDisable(GL_SCISSOR_TEST);glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glColor4f(.018f,.025f,.026f,.94f);glBegin(GL_QUADS);glVertex2f(0,0);glVertex2f(width,0);glVertex2f(width,height*.285f);glVertex2f(0,height*.285f);glEnd();glColor4f(.68f,.53f,.36f,.95f);glBegin(GL_QUADS);glVertex2f(0,height*.285f-4);glVertex2f(width,height*.285f-4);glVertex2f(width,height*.285f);glVertex2f(0,height*.285f);glEnd();
 if(subtitleFont){glListBase(subtitleFont);const char* title=tvText+DIALOG_TEXT_OFFSETS[0];glColor3f(.78f,.66f,.49f);glRasterPos2f(34,height*.235f);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);
  const char* lines[3]={tvText+DIALOG_TEXT_OFFSETS[1],tvText+DIALOG_TEXT_OFFSETS[2],tvText+DIALOG_TEXT_OFFSETS[3]};const char* reply=conversationReply==0?tvText+DIALOG_TEXT_OFFSETS[4]:(conversationReply==1?tvText+DIALOG_TEXT_OFFSETS[5]:nullptr);
  if(reply){glColor3f(.94f,.89f,.78f);glRasterPos2f(34,height*.185f);glCallLists((GLsizei)std::strlen(reply),GL_UNSIGNED_BYTE,reply);}
  for(int i=0;i<3;++i){float y=height*(.125f-i*.042f);bool sel=i==conversationChoice;glColor3f(sel?.98f:.58f,sel?.84f:.62f,sel?.63f:.42f);char mark[2]={sel?'>':' ',0};glRasterPos2f(38,y);glCallLists(1,GL_UNSIGNED_BYTE,mark);glRasterPos2f(58,y);glCallLists((GLsizei)std::strlen(lines[i]),GL_UNSIGNED_BYTE,lines[i]);}
  glColor3f(.58f,.64f,.60f);const char* hint=tvText+DIALOG_TEXT_OFFSETS[6];glRasterPos2f(34,20);glCallLists((GLsizei)std::strlen(hint),GL_UNSIGNED_BYTE,hint);
 }
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}
static void renderInventoryPanel(){
 if(inventoryAnim<.002f)return;
 const int panelW=std::max(1,int(width*.44f)),panelX=width-int(panelW*inventoryAnim);
 glPushAttrib(GL_ALL_ATTRIB_BITS);
 glEnable(GL_SCISSOR_TEST);glScissor(panelX,0,panelW,height);
 glViewport(panelX,0,panelW,height);glClearColor(.055f,.067f,.066f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glDisable(GL_FOG);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
 if(pUseProgram)pUseProgram(0);
 float aspect=float(panelW)/float(height),top=.5f*std::tan(27.0f*PI/180.0f);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,.25,40);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 glTranslatef(0,-.32f,-8.1f);glRotatef(17,1,0,0);
 glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 GLfloat amb[4]={.70f,.65f,.57f,1},dif[4]={.92f,.84f,.72f,1},lp[4]={-2,6,4,1};
 glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);glLightfv(GL_LIGHT0,GL_POSITION,lp);
 // Open canvas backpack: padded shell, dark lining, folded rim and front pocket.
 cube(0,.05f,0,3.10f,.82f,2.10f,.34f,.22f,.15f);
 cube(0,.48f,0,2.62f,.10f,1.56f,.105f,.09f,.075f);
 cube(0,.53f,-.79f,2.82f,.22f,.20f,.52f,.34f,.22f);
 cube(0,.53f,.79f,2.82f,.22f,.20f,.52f,.34f,.22f);
 cube(-1.31f,.53f,0,.20f,.22f,1.50f,.47f,.30f,.20f);
 cube(1.31f,.53f,0,.20f,.22f,1.50f,.47f,.30f,.20f);
 cube(0,-.28f,1.13f,1.65f,.42f,.16f,.42f,.27f,.18f);
 cube(0,-.24f,1.225f,1.42f,.30f,.035f,.25f,.16f,.11f);
 static const float itemX[8]={-.96f,-.32f,.32f,.96f,-.96f,-.32f,.32f,.96f};
 static const float itemZ[8]={-.34f,-.34f,-.34f,-.34f,.36f,.36f,.36f,.36f};
 static const char* inventoryNames[8]={"THERMOS","NOTEBOOK","APPLE","FLASHLIGHT","KEYS","SCARF","FOLDED MAP","TIN"};
 for(int i=0;i<8;++i){
  float x=itemX[i],z=itemZ[i],selected=i==inventorySelection?1.0f:0.0f;
  glDisable(GL_LIGHTING);glLineWidth(selected?2.5f:1.0f);glColor3f(selected?.96f:.38f,selected?.91f:.40f,selected?.72f:.39f);
  glBegin(GL_LINE_LOOP);glVertex3f(x-.34f,.67f,z-.31f);glVertex3f(x+.34f,.67f,z-.31f);glVertex3f(x+.34f,.67f,z+.31f);glVertex3f(x-.34f,.67f,z+.31f);glEnd();glEnable(GL_LIGHTING);
  float lift=selected?.13f+.025f*std::sin(inventoryTime*2.8f):0.0f;
  glPushMatrix();glTranslatef(x,.72f+lift,z);glRotatef(selected?std::sin(inventoryTime*1.3f)*5.0f:float(i*9),0,1,0);
  switch(i){
   case 0:cube(0,.27f,0,.27f,.54f,.25f,.67f,.70f,.67f);cube(0,.57f,0,.20f,.09f,.20f,.30f,.32f,.31f);break;
   case 1:cube(0,.18f,0,.48f,.34f,.10f,.30f,.38f,.35f);cube(0,.19f,-.065f,.43f,.28f,.018f,.78f,.72f,.57f);break;
   case 2:softBall(0,.25f,0,.25f,.25f,.23f,.72f,.25f,.19f);cube(0,.50f,0,.045f,.12f,.045f,.30f,.22f,.12f);break;
   case 3:cube(0,.16f,0,.48f,.16f,.16f,.23f,.26f,.26f);softBall(.24f,.16f,0,.09f,.12f,.12f,.77f,.72f,.55f);break;
   case 4:glDisable(GL_LIGHTING);glColor3f(.78f,.68f,.42f);glBegin(GL_LINE_LOOP);for(int k=0;k<20;++k){float a=2*PI*k/20;glVertex3f(std::cos(a)*.18f,.18f,std::sin(a)*.18f);}glEnd();glEnable(GL_LIGHTING);cube(.22f,.18f,0,.17f,.07f,.12f,.68f,.58f,.37f);break;
   case 5:cube(0,.10f,0,.48f,.17f,.34f,.48f,.24f,.18f);cube(.04f,.25f,.02f,.38f,.12f,.28f,.62f,.37f,.27f);break;
   case 6:cube(0,.10f,0,.48f,.10f,.35f,.76f,.69f,.50f);cube(0,.17f,0,.42f,.035f,.29f,.42f,.52f,.39f);break;
   default:cube(0,.22f,0,.32f,.42f,.30f,.58f,.62f,.56f);cube(0,.44f,0,.28f,.06f,.26f,.36f,.38f,.34f);break;
  }
  glPopMatrix();
 }
 glDisable(GL_LIGHTING);
 glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopMatrix();
 glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);glDisable(GL_SCISSOR_TEST);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 // Header and footer bands frame the second camera without obscuring the backpack.
 glColor4f(.018f,.026f,.027f,.82f);glBegin(GL_QUADS);
 glVertex2f(panelX, height-88);glVertex2f(width,height-88);glVertex2f(width,height);glVertex2f(panelX,height);
 glVertex2f(panelX,0);glVertex2f(width,0);glVertex2f(width,92);glVertex2f(panelX,92);glEnd();
 glColor4f(.62f,.49f,.34f,.95f);glBegin(GL_QUADS);glVertex2f(panelX+5,0);glVertex2f(panelX+8,0);glVertex2f(panelX+8,height);glVertex2f(panelX+5,height);glEnd();
 if(subtitleFont){
  glListBase(subtitleFont);glColor3f(.94f,.88f,.76f);
  const char* title="BACKPACK";glRasterPos2f(panelX+28,height-46);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);
  glColor3f(.60f,.65f,.61f);const char* sub="PERSONAL BELONGINGS";glRasterPos2f(panelX+29,height-68);glCallLists((GLsizei)std::strlen(sub),GL_UNSIGNED_BYTE,sub);
  
  const char* selected=inventoryNames[inventorySelection];glColor3f(.95f,.89f,.75f);glRasterPos2f(panelX+28,70);glCallLists((GLsizei)std::strlen(selected),GL_UNSIGNED_BYTE,selected);
  glColor3f(.60f,.65f,.61f);const char* hint="D-PAD / ARROWS  SELECT     Y / B  CLOSE";glRasterPos2f(panelX+28,42);glCallLists((GLsizei)std::strlen(hint),GL_UNSIGNED_BYTE,hint);
 }
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
 glPopAttrib();
}
static void renderTownPanels();
static void render(){
 if(shopBrowseActive){renderShopBrowse();return;}
 if(interiorActive){renderInterior();renderInventoryPanel();renderConversationPanel();renderTownPanels();return;}
 float aspect=float(width)/float(height);
 if(!fancy){ // fixed-function fallback for very old drivers
  glViewport(0,0,width,height);glClearColor(FOG_COL[0],FOG_COL[1],FOG_COL[2],1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  float top=.5f*std::tan(CAM_FOV*.5f*PI/180),dist=cameraViewH*1.0f;
  glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,.5,220);
  glMatrixMode(GL_MODELVIEW);glLoadIdentity();glTranslatef(0,0,-dist);glRotatef(CAM_PITCH,1,0,0);glRotatef(camYaw*57.29578f,0,1,0);glTranslatef(-camX,-(terrainHeight(camX,camZ)+.9f+camRunBob),-camZ);
  GLfloat lp[]={sunX,sunY,sunZ,0};glLightfv(GL_LIGHT0,GL_POSITION,lp);
  GLfloat amb[]={.045f+.38f*daylight,.055f+.43f*daylight,.095f+.50f*daylight,1};
  GLfloat dif[]={.20f+.80f*daylight,.22f+.58f*daylight,.30f+.42f*daylight,1};glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);
  glEnable(GL_FOG);glFogi(GL_FOG_MODE,GL_EXP2);glFogf(GL_FOG_DENSITY,.02f);glFogfv(GL_FOG_COLOR,FOG_COL);
  glEnable(GL_LIGHTING);glCallList(listTerrain);drawSnowTrail();drawWorld();glDisable(GL_LIGHTING);glDisable(GL_FOG);renderInventoryPanel();renderConversationPanel();renderTownPanels();return;
 }
 ensureTargets();
 const float sl=std::sqrt(sunX*sunX+sunY*sunY+sunZ*sunZ),sx=sunX/sl,sy=sunY/sl,sz=sunZ/sl;
 const float pitchR=CAM_PITCH*PI/180,dist=cameraViewH*1.0f,tgtY=terrainHeight(camX,camZ)+.9f+camRunBob;
 // ---- light matrix (texel-snapped so shadows don't shimmer)
 GLfloat lightVP[16],proj[16];
 {
  float fx=-sx,fy=-sy,fz=-sz;float rx=fz,rz=-fx,rl=std::sqrt(rx*rx+rz*rz);rx/=rl;rz/=rl;
  float ux=-rz*fy,uy=rz*fx-rx*fz,uz=rx*fy;
  float texel=2*SHADOW_HALF/SHADOW_SIZE,tx=camX,ty=tgtY,tz=camZ;
  float lx=rx*tx+rz*tz,ly=ux*tx+uy*ty+uz*tz;
  float dl=std::floor(lx/texel+.5f)*texel-lx,du=std::floor(ly/texel+.5f)*texel-ly;
  tx+=rx*dl+ux*du;ty+=uy*du;tz+=rz*dl+uz*du;
  float ex=tx+sx*40,ey=ty+sy*40,ez=tz+sz*40;
  GLfloat view[16]={rx,ux,-fx,0, 0,uy,-fy,0, rz,uz,-fz,0, 0,0,0,1};
  view[12]=-(rx*ex+0*ey+rz*ez);view[13]=-(ux*ex+uy*ey+uz*ez);view[14]=(fx*ex+fy*ey+fz*ez);
  glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(-SHADOW_HALF,SHADOW_HALF,-SHADOW_HALF,SHADOW_HALF,1,90);glGetFloatv(GL_PROJECTION_MATRIX,proj);glPopMatrix();
  matMul(proj,view,lightVP);
 }
  // ---- shadow pass
 pBindFramebuffer(K_FB,shadowFbo);
 glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
 glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glClearDepth(1.0);glClear(GL_DEPTH_BUFFER_BIT);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 pUseProgram(progDepth);pUniformMatrix4fv(pGetUniformLocation(progDepth,"uLight"),1,GL_FALSE,lightVP);
 glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.0f,1.5f);
 glCallList(listWorld);drawCharacters();
 glDisable(GL_POLYGON_OFFSET_FILL);
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
 glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
// ---- main pass into the low-res target
 pBindFramebuffer(K_FB,rtFbo);glViewport(0,0,rtW,rtH);glClearColor(FOG_COL[0],FOG_COL[1],FOG_COL[2],0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 float cy=std::cos(camYaw),sy_=std::sin(camYaw),cp=std::cos(pitchR),sp=std::sin(pitchR);
 float fw[3]={cp*sy_,-sp,-cp*cy},rg[3]={cy,0,sy_},up[3]={sy_*sp,cp,-cy*sp};
 float tanH=std::tan(CAM_FOV*.5f*PI/180);
 // sky
 glDisable(GL_DEPTH_TEST);pUseProgram(progSky);
 pUniform3f(pGetUniformLocation(progSky,"uR"),rg[0],rg[1],rg[2]);pUniform3f(pGetUniformLocation(progSky,"uU"),up[0],up[1],up[2]);
 pUniform3f(pGetUniformLocation(progSky,"uF"),fw[0],fw[1],fw[2]);pUniform3f(pGetUniformLocation(progSky,"uSun"),sx,sy,sz);
 pUniform3f(pGetUniformLocation(progSky,"uFogCol"),FOG_COL[0],FOG_COL[1],FOG_COL[2]);
 pUniform1f(pGetUniformLocation(progSky,"uDaylight"),daylight);
 pUniform2f(pGetUniformLocation(progSky,"uTan"),tanH*aspect,tanH);pUniform1f(pGetUniformLocation(progSky,"uTime"),gTime);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 glBegin(GL_QUADS);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);glEnd();
 glEnable(GL_DEPTH_TEST);
 // camera
 float nearP=.5f,top=nearP*tanH;
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,nearP,220);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();glTranslatef(0,0,-dist);glRotatef(CAM_PITCH,1,0,0);glRotatef(camYaw*57.29578f,0,1,0);glTranslatef(-camX,-tgtY,-camZ);
 GLfloat mv[16],inv[16],lm[16];glGetFloatv(GL_MODELVIEW_MATRIX,mv);
 glPushMatrix();glLoadIdentity();glTranslatef(camX,tgtY,camZ);glRotatef(-camYaw*57.29578f,0,1,0);glRotatef(-CAM_PITCH,1,0,0);glTranslatef(0,0,dist);glGetFloatv(GL_MODELVIEW_MATRIX,inv);glPopMatrix();
 matMul(lightVP,inv,lm);
 pUseProgram(progLit);
 pUniformMatrix4fv(pGetUniformLocation(progLit,"uLight"),1,GL_FALSE,lm);
 float ld[3],uv[3];rotV(mv,sx,sy,sz,ld);rotV(mv,0,1,0,uv);
 pUniform3f(pGetUniformLocation(progLit,"uLightDir"),ld[0],ld[1],ld[2]);pUniform3f(pGetUniformLocation(progLit,"uUp"),uv[0],uv[1],uv[2]);
 pUniform3f(pGetUniformLocation(progLit,"uFogCol"),FOG_COL[0],FOG_COL[1],FOG_COL[2]);
 pUniform1f(pGetUniformLocation(progLit,"uDaylight"),daylight);
 pUniform1f(pGetUniformLocation(progLit,"uFogDen"),.034f);pUniform1f(pGetUniformLocation(progLit,"uTime"),gTime);
 pUniform1f(pGetUniformLocation(progLit,"uShadowTexel"),1.0f/SHADOW_SIZE);pUniform1i(pGetUniformLocation(progLit,"uShadow"),0);pUniform1i(pGetUniformLocation(progLit,"uAlbedo"),1);
 // nearest 8 lights, converted to view space
 {
  int n=lightCount;bool used[13]={};float lp[24]{},lc[24]{};
  for(int k=0;k<8&&k<n;++k){
   int best=-1;float bestD=1.0e30f;
   for(int i=0;i<n;++i)if(!used[i]){float dx=lightsW[i*6]-camX,dz=lightsW[i*6+2]-camZ,d2=dx*dx+dz*dz;if(d2<bestD){bestD=d2;best=i;}}
   if(best<0)break;used[best]=true;const float*L=&lightsW[best*6];
   lp[k*3]=mv[0]*L[0]+mv[4]*L[1]+mv[8]*L[2]+mv[12];lp[k*3+1]=mv[1]*L[0]+mv[5]*L[1]+mv[9]*L[2]+mv[13];lp[k*3+2]=mv[2]*L[0]+mv[6]*L[1]+mv[10]*L[2]+mv[14];
   float fl=1.0f;lc[k*3]=L[3]*fl;lc[k*3+1]=L[4]*fl;lc[k*3+2]=L[5]*fl;}
  pUniform3fv(pGetUniformLocation(progLit,"uLampPos"),8,lp);pUniform3fv(pGetUniformLocation(progLit,"uLampCol"),8,lc);
 }
 glBindTexture(GL_TEXTURE_2D,shadowTex);
 GLint modeLoc=pGetUniformLocation(progLit,"uMode");
 pUniform1i(modeLoc,1);glCallList(listTerrain);
 pUniform1i(modeLoc,0);drawSnowTrail();drawWorld();
 pUniform1i(modeLoc,2);drawFlakes();
 pUseProgram(0);
 // ---- post: nearest-neighbour upscale, bloom, grade, dither
 pBindFramebuffer(K_FB,0);glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 pUseProgram(progPost);glBindTexture(GL_TEXTURE_2D,rtColor);
 pUniform1i(pGetUniformLocation(progPost,"uTex"),0);pUniform2f(pGetUniformLocation(progPost,"uRes"),float(rtW),float(rtH));pUniform1f(pGetUniformLocation(progPost,"uTime"),gTime);
 glBegin(GL_QUADS);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);glEnd();
 pUseProgram(0);glEnable(GL_DEPTH_TEST);renderInventoryPanel();renderConversationPanel();renderTownPanels();
}

static void renderTownPanels(){
 if((!boardOpen&&!cafeMenuOpen)||!subtitleFont)return;glPushAttrib(GL_ALL_ATTRIB_BITS);if(pUseProgram)pUseProgram(0);glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();float x0=width*.20f,x1=width*.80f,y0=height*.19f,y1=height*.81f;glColor4f(.035f,.045f,.043f,.94f);glBegin(GL_QUADS);glVertex2f(x0,y0);glVertex2f(x1,y0);glVertex2f(x1,y1);glVertex2f(x0,y1);glEnd();glColor3f(.78f,.58f,.34f);glLineWidth(3);glBegin(GL_LINE_LOOP);glVertex2f(x0,y0);glVertex2f(x1,y0);glVertex2f(x1,y1);glVertex2f(x0,y1);glEnd();glListBase(subtitleFont);
 if(boardOpen){const char* title="TOWN NOTICEBOARD";glColor3f(.96f,.86f,.68f);glRasterPos2f(x0+28,y1-42);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);const char* items[3]={"LOST MITTEN - RETURN TO THE CAFE","HELP SET UP THE NEW CAFE","CLEAR SNOW AROUND THE PLAZA BENCHES"};for(int i=0;i<3;++i){float y=y1-112-i*62;glColor4f(.78f,.67f,.51f,.20f);glBegin(GL_QUADS);glVertex2f(x0+22,y-14);glVertex2f(x1-22,y-14);glVertex2f(x1-22,y+26);glVertex2f(x0+22,y+26);glEnd();glColor3f(i==boardSelection?1.0f:.72f,i==boardSelection?.88f:.76f,i==boardSelection?.66f:.68f);glRasterPos2f(x0+36,y);char mark[2]={i==boardSelection?'>':' ',0};glCallLists(1,GL_UNSIGNED_BYTE,mark);glRasterPos2f(x0+58,y);glCallLists((GLsizei)std::strlen(items[i]),GL_UNSIGNED_BYTE,items[i]);if(boardAccepted[i]){const char* tag="PINNED";glColor3f(.55f,.82f,.58f);glRasterPos2f(x1-92,y);glCallLists(6,GL_UNSIGNED_BYTE,tag);}}}
 else{const char* title="THE LITTLE TOWN CAFE";glColor3f(.96f,.86f,.68f);glRasterPos2f(x0+28,y1-42);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);const char* items[4]={"FILTER COFFEE       3 COINS","HOT CHOCOLATE       4 COINS","CINNAMON BUN        3 COINS","TEA                 2 COINS"};for(int i=0;i<4;++i){float y=y1-112-i*54;glColor3f(i==cafeMenuSelection?1.0f:.75f,i==cafeMenuSelection?.88f:.76f,i==cafeMenuSelection?.66f:.68f);glRasterPos2f(x0+42,y);char mark[2]={i==cafeMenuSelection?'>':' ',0};glCallLists(1,GL_UNSIGNED_BYTE,mark);glRasterPos2f(x0+68,y);glCallLists((GLsizei)std::strlen(items[i]),GL_UNSIGNED_BYTE,items[i]);}const char* note="MENU PREVIEW - ORDERING COMES LATER";glColor3f(.62f,.70f,.63f);glRasterPos2f(x0+30,y0+28);glCallLists((GLsizei)std::strlen(note),GL_UNSIGNED_BYTE,note);}
 const char* hint=boardOpen?"DPAD / ARROWS SELECT    A / ENTER PIN    B CLOSE":"DPAD / ARROWS SELECT    B CLOSE";glColor3f(.62f,.70f,.63f);glRasterPos2f(x0+28,y0+12);glCallLists((GLsizei)std::strlen(hint),GL_UNSIGNED_BYTE,hint);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}
static void drawTransitionFade(){
 if(!transitionActive&&!sleepActive)return;
 float alpha=0.0f;
 if(sleepActive){float t=std::clamp(sleepTime/.90f,0.0f,1.0f);alpha=t<.5f?t*2.0f:(1.0f-t)*2.0f;}
 else{float t=std::clamp(transitionTime/.36f,0.0f,1.0f);alpha=t<.5f?t*2.0f:(1.0f-t)*2.0f;}
 if(alpha<=0.001f)return;
 glPushAttrib(GL_ALL_ATTRIB_BITS);
 glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_TEXTURE_2D);
 if(pUseProgram)pUseProgram(0);
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(-1,1,-1,1,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 glColor4f(0,0,0,alpha);glBegin(GL_QUADS);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);glEnd();
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
 glPopAttrib();
}
static void updateDayLighting(){
 float a=(worldHour-6.0f)*(2.0f*PI/24.0f);
 sunY=std::sin(a);sunX=-.78f*std::cos(a);sunZ=.34f;
 daylight=sstep(-.16f,.20f,sunY);
 float night=1.0f-daylight;
 FOG_COL[0]=.42f*daylight+.055f*night;FOG_COL[1]=.49f*daylight+.065f*night;FOG_COL[2]=.60f*daylight+.12f*night;
}
static void update(float dt){
 dt=std::clamp(dt,0.0f,.05f);gTime+=dt;
 bool aDown=false,bDown=false,yDown=false;WORD controllerButtons=0;controllerMoveX=controllerMoveY=0.0f;
 if(xinputGetState){DZ_XINPUT_STATE state{};if(xinputGetState(0,&state)==0){controllerButtons=state.gamepad.buttons;aDown=(controllerButtons&0x1000)!=0;bDown=(controllerButtons&0x2000)!=0;yDown=(controllerButtons&0x0800)!=0;
  float sx=state.gamepad.lx/32767.0f,sy=state.gamepad.ly/32767.0f,mag=std::sqrt(sx*sx+sy*sy);
  const float deadzone=.18f;if(mag>deadzone){float scaled=std::min(1.0f,(mag-deadzone)/(1.0f-deadzone));controllerMoveX=(sx/mag)*scaled;controllerMoveY=(sy/mag)*scaled;}
 }}
 bool aPressed=aDown&&!controllerAWasDown;
  if(aPressed&&!shopBrowseActive&&!inventoryOpenTarget&&inventoryAnim<.01f&&!boardOpen&&!cafeMenuOpen){if(conversationActive)chooseConversationReply();else performInteraction();}controllerAWasDown=aDown;
 const float promptTarget=interactionHint()?1.0f:0.0f;
 interactionPromptAlpha+=(promptTarget-interactionPromptAlpha)*(1.0f-std::exp(-dt*8.0f));
 if(sleepActive){
  sleepTime+=dt;
  if(!sleepSwitched&&sleepTime>=.45f){worldHour=7.0f;dayNumber++;sleepSwitched=true;updateDayLighting();}
  if(sleepTime>=.90f){sleepActive=false;sleepTime=0.0f;sleepSwitched=false;moveVX=moveVZ=0;}
  return;
 }
 worldHour+=dt*(24.0f/900.0f);if(worldHour>=24.0f)worldHour-=24.0f;
 updateDayLighting();
 bool keyY=keys['Y'],keyB=keys['B'];bool keyE=keys['E'],ePressed=keyE&&!conversationKeyEWasDown;conversationKeyEWasDown=keyE;
 bool yPressed=(yDown&&!inventoryYWasDown)||(keyY&&!inventoryKeyYWasDown);
 bool bPressed=(bDown&&!inventoryBWasDown)||(keyB&&!inventoryKeyBWasDown);
 inventoryYWasDown=yDown;inventoryBWasDown=bDown;inventoryKeyYWasDown=keyY;inventoryKeyBWasDown=keyB;
 if(boardOpen||cafeMenuOpen){moveVX=moveVZ=0;walkWeight=runWeight=0;bool up=(keys[VK_UP]||keys['W']||(controllerButtons&0x0001)),down=(keys[VK_DOWN]||keys['S']||(controllerButtons&0x0004));if(boardJustOpened)boardJustOpened=false;else{if(up&&!panelUpWasDown){if(boardOpen)boardSelection=(boardSelection+2)%3;else cafeMenuSelection=(cafeMenuSelection+3)%4;}if(down&&!panelDownWasDown){if(boardOpen)boardSelection=(boardSelection+1)%3;else cafeMenuSelection=(cafeMenuSelection+1)%4;}if(boardOpen&&(aPressed||ePressed)&&!boardAccepted[boardSelection])boardAccepted[boardSelection]=true;}panelUpWasDown=up;panelDownWasDown=down;if(bPressed){boardOpen=false;cafeMenuOpen=false;panelUpWasDown=panelDownWasDown=false;}return;}
 if(transitionActive){
  transitionTime+=dt;
  if(!transitionSwitched&&transitionTime>=.18f){
   if(transitionToBrowse){shopBrowseActive=transitionBrowseTarget;shopBrowseTime=0;shopBrowseSelection=0;controllerBWasDown=false;browseLeftWasDown=browseRightWasDown=browseUpWasDown=browseDownWasDown=false;}
   else if(transitionToInterior)enterNearbyInterior();else leaveInterior();
   transitionTime=.18f; // hold a fully black frame while the scene changes
   transitionSwitched=true;
  }
  if(transitionTime>=.36f){transitionActive=false;transitionToBrowse=false;transitionTime=0;transitionSwitched=false;}
  return;
 }
 if(conversationActive){conversationTime+=dt;conversationAnim+=(1.0f-conversationAnim)*(1.0f-std::exp(-dt*9.0f));moveVX=moveVZ=0;walkWeight=runWeight=0;camRunBob=0;updateTownNPCs(dt);
  if(bPressed){if(conversationNPC>=0)townNPCs[conversationNPC].wait=0.0f;conversationActive=false;}
  else{bool up=(keys[VK_UP]||keys['W']||(controllerButtons&0x0001)),down=(keys[VK_DOWN]||keys['S']||(controllerButtons&0x0004));if(up&&!conversationUpWasDown)conversationChoice=(conversationChoice+2)%3;if(down&&!conversationDownWasDown)conversationChoice=(conversationChoice+1)%3;conversationUpWasDown=up;conversationDownWasDown=down;if(ePressed)chooseConversationReply();}
  return;
 }
 if(!conversationActive&&conversationAnim>.001f){conversationAnim+=(0.0f-conversationAnim)*(1.0f-std::exp(-dt*9.0f));if(conversationAnim<.002f){conversationAnim=0;conversationNPC=-1;conversationReply=-1;}}
 if(!shopBrowseActive&&!transitionActive&&!sleepActive&&!wardrobeOpen&&!boardOpen&&!cafeMenuOpen){
  if(yPressed)inventoryOpenTarget=!inventoryOpenTarget;
  if(inventoryOpenTarget&&bPressed)inventoryOpenTarget=false;
 }
 inventoryAnim+=(float(inventoryOpenTarget)-inventoryAnim)*(1.0f-std::exp(-dt*9.0f));
 if(inventoryAnim<.001f&&!inventoryOpenTarget)inventoryAnim=0.0f;
 if(inventoryOpenTarget||inventoryAnim>.01f){
  inventoryTime+=dt;moveVX=moveVZ=0;walkWeight=runWeight=0;camRunBob=0;
  bool left=(keys[VK_LEFT]||keys['A'])||((controllerButtons&0x0002)!=0);
  bool right=(keys[VK_RIGHT]||keys['D'])||((controllerButtons&0x0008)!=0);
  bool up=(keys[VK_UP]||keys['W'])||((controllerButtons&0x0001)!=0);
  bool down=(keys[VK_DOWN]||keys['S'])||((controllerButtons&0x0004)!=0);
  if(left&&!inventoryLeftWasDown)inventorySelection=(inventorySelection/4)*4+(inventorySelection%4+3)%4;
  if(right&&!inventoryRightWasDown)inventorySelection=(inventorySelection/4)*4+(inventorySelection%4+1)%4;
  if(up&&!inventoryUpWasDown)inventorySelection=(inventorySelection+4)%8;
  if(down&&!inventoryDownWasDown)inventorySelection=(inventorySelection+4)%8;
  inventoryLeftWasDown=left;inventoryRightWasDown=right;inventoryUpWasDown=up;inventoryDownWasDown=down;
  return;
 }
 if(shopBrowseActive){
  shopBrowseTime+=dt;
  if((bDown&&!controllerBWasDown)||keys['B']){
   transitionActive=true;transitionToBrowse=true;transitionBrowseTarget=false;transitionSwitched=false;transitionTime=0;keys['B']=false;
  }
  controllerBWasDown=bDown;
  bool left=(keys[VK_LEFT]||keys['A']),right=(keys[VK_RIGHT]||keys['D']);
  bool up=(keys[VK_UP]||keys['W']),down=(keys[VK_DOWN]||keys['S']);
  WORD dpad=0;if(xinputGetState){DZ_XINPUT_STATE st{};if(xinputGetState(0,&st)==0)dpad=st.gamepad.buttons;}
  left=left||((dpad&0x0002)!=0);right=right||((dpad&0x0008)!=0);
  up=up||((dpad&0x0001)!=0);down=down||((dpad&0x0004)!=0);
  if(left&&!browseLeftWasDown)shopBrowseSelection=(shopBrowseSelection/5)*5+(shopBrowseSelection%5+4)%5;
  if(right&&!browseRightWasDown)shopBrowseSelection=(shopBrowseSelection/5)*5+(shopBrowseSelection%5+1)%5;
  if(up&&!browseUpWasDown)shopBrowseSelection=(shopBrowseSelection+10)%15;
  if(down&&!browseDownWasDown)shopBrowseSelection=(shopBrowseSelection+5)%15;
  browseLeftWasDown=left;browseRightWasDown=right;browseUpWasDown=up;browseDownWasDown=down;
  return;
 }
 if(interiorActive){
  if(interiorKind==2){
   if(wardrobeOpen){for(int k='1';k<='4';++k)if(keys[k]){setOutfit(k-'1');keys[k]=false;}}
   else for(int k='1';k<='4';++k)if(keys[k]){tvChannel=k-'1';keys[k]=false;}
  }
  if(!wardrobeOpen)updateInteriorMovement(dt);else{moveVX=moveVZ=0;walkWeight=runWeight=0;}
  return;
 }
 float mx=0,mz=0;
 if(keys['W']||keys[VK_UP])mz-=1;if(keys['S']||keys[VK_DOWN])mz+=1;
 if(keys['A']||keys[VK_LEFT])mx-=1;if(keys['D']||keys[VK_RIGHT])mx+=1;
 mx+=controllerMoveX;mz-=controllerMoveY;
 if(keys['Q'])camYawT-=dt*1.6f;if(keys['E'])camYawT+=dt*1.6f;
 camYaw+=(camYawT-camYaw)*(1.0f-std::exp(-dt*10.0f));
 float rawLen=std::sqrt(mx*mx+mz*mz),len=std::min(1.0f,rawLen);if(rawLen>.0001f){mx/=rawLen;mz/=rawLen;}else{mx=0;mz=0;}
 float wx=std::cos(camYaw)*mx-std::sin(camYaw)*mz,wz=std::sin(camYaw)*mx+std::cos(camYaw)*mz;
 const bool hasInput=len>.01f;
 const float speed=(keys[VK_SHIFT]?4.65f:2.65f)*len;
 const float moveBlend=1.0f-std::exp(-dt*(hasInput?10.5f:13.0f));
 moveVX+=(wx*speed-moveVX)*moveBlend;moveVZ+=(wz*speed-moveVZ)*moveBlend;
 float oldX=px,oldZ=pz;px=std::clamp(px+moveVX*dt,-45.0f,45.0f);pz=std::clamp(pz+moveVZ*dt,-45.0f,45.0f);
 float vx=px-oldX,vz=pz-oldZ,moved=std::sqrt(vx*vx+vz*vz);trailDistance+=moved;
 while(trailDistance>=.18f){
  float back=trailDistance-.18f,d=moved>.00001f?back/moved:0.0f;
  addTrailPoint(px-vx*d,pz-vz*d,std::atan2(-moveVX,-moveVZ));trailDistance-=.18f;
 }
 float velocity=std::sqrt(moveVX*moveVX+moveVZ*moveVZ);
 const bool wantsRun=keys[VK_SHIFT]&&velocity>.15f;
 const float targetRun=wantsRun?1.0f:0.0f,targetWalk=(!wantsRun&&velocity>.15f)?1.0f:0.0f;
 const float gaitBlend=1.0f-std::exp(-dt*12.0f);
 walkWeight+=(targetWalk-walkWeight)*gaitBlend;runWeight+=(targetRun-runWeight)*gaitBlend;
 if(walkWeight>.001f)walkPhase+=dt*(8.2f+velocity*.65f);
 if(runWeight>.001f)runPhase+=dt*(13.3f+velocity*1.12f);
 const float bobTarget=(.5f-.5f*std::cos(runPhase*2.0f))*runWeight*.052f;
 camRunBob+=(bobTarget-camRunBob)*(1.0f-std::exp(-dt*11.0f));
 if(velocity>.05f){
  float tf=std::atan2(-moveVX,-moveVZ),ad=std::atan2(std::sin(tf-facing),std::cos(tf-facing));
  facing+=ad*(1.0f-std::exp(-dt*9.0f));
 }
 for(int i=0;i<3;++i){
  if(i==playerSpecies&&(walkWeight+runWeight)>.06f)idleClock[i]=0.0f;
  else{
   idleClock[i]+=dt;
   if(idleClock[i]>=idleNext[i]){
    int next=int(rnd()*4.0f);if(next==idleVariant[i])next=(next+1)%4;
    idleVariant[i]=next;idleClock[i]=0.0f;idleNext[i]=3.8f+rr(0.0f,4.8f);
   }
  }
 }
 {const float w=5.0f,tx=px+moveVX*.20f,tz=pz+moveVZ*.20f;
  camVX+=(w*w*(tx-camX)-2*w*camVX)*dt;camVZ+=(w*w*(tz-camZ)-2*w*camVZ)*dt;
  camX+=camVX*dt;camZ+=camVZ*dt;
 }
 updateFlakes(dt);
 updateTownNPCs(dt);
}

static void initRenderer(){
 bool ok=true;
#define DZ_LOAD(r,n,a) ok&=loadGLProc((void**)&p##n,"gl" #n);
 GLFN(DZ_LOAD)
 loadGLProc((void**)&pActiveTexture,"glActiveTexture");if(!pActiveTexture)ok=false;
 glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glShadeModel(GL_SMOOTH);glEnable(GL_NORMALIZE);glDisable(GL_DITHER);
 // fixed-function fallback lighting
 glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 GLfloat amb[]={.42f,.40f,.52f,1},dif[]={1.0f,.80f,.60f,1};
 glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);
 loadShopSignTexture();
 buildWorld();
 if(ok){
  progLit=makeProgramPacked(LIT_VS,sizeof(LIT_VS),LIT_VS_RAW,LIT_FS,sizeof(LIT_FS),LIT_FS_RAW);progDepth=makeProgram(DEPTH_VS,DEPTH_FS);progSky=makeProgramPackedFS(SKY_VS,SKY_FS,sizeof(SKY_FS),SKY_FS_RAW);progPost=makeProgramPackedFS(POST_VS,POST_FS,sizeof(POST_FS),POST_FS_RAW);
  if(progLit&&progDepth&&progSky&&progPost){
   pGenFramebuffers(1,&shadowFbo);glGenTextures(1,&shadowTex);glBindTexture(GL_TEXTURE_2D,shadowTex);
   glTexImage2D(GL_TEXTURE_2D,0,K_DEPTH24,SHADOW_SIZE,SHADOW_SIZE,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812D);
   const GLfloat shadowBorder[4]={1.0f,1.0f,1.0f,1.0f};glTexParameterfv(GL_TEXTURE_2D,0x1004,shadowBorder);
   glTexParameteri(GL_TEXTURE_2D,0x884C,0);
   pBindFramebuffer(K_FB,shadowFbo);glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
   pFramebufferTexture2D(K_FB,K_DEPTH_ATT,GL_TEXTURE_2D,shadowTex,0);
   fancy=pCheckFramebufferStatus(K_FB)==K_FB_OK;pBindFramebuffer(K_FB,0);
  }
 }
}

#ifndef DZ_HEADLESS
static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_MOUSEWHEEL:cameraViewH*=(GET_WHEEL_DELTA_WPARAM(w)>0)?0.88f:1.13636f;cameraViewH=std::clamp(cameraViewH,7.0f,30.0f);return 0;
 case WM_SIZE:width=std::max(1,int(LOWORD(l)));height=std::max(1,int(HIWORD(l)));return 0;
 case WM_KEYDOWN:
  if(w=='E'&&!keys['E']&&!inventoryOpenTarget&&inventoryAnim<.01f&&!conversationActive){performInteraction();conversationKeyEWasDown=true;}
  if(w=='B')keys['B']=true;
  if(w<256)keys[w]=true;
  if(!interiorActive){if(w=='1')playerSpecies=SPECIES_CAT;if(w=='2')playerSpecies=SPECIES_BEAR;if(w=='3')playerSpecies=SPECIES_BUNNY;}
  if(w=='P')pixMode=(pixMode+1)%4;              // cycle internal resolution: 270 / 360 / 540 / native
  if(w==VK_ESCAPE)running=false;
  return 0;
 case WM_KEYUP:if(w<256)keys[w]=false;return 0;
 case WM_DESTROY:running=false;PostQuitMessage(0);return 0;
 }
 return DefWindowProc(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
 WNDCLASSA wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=WndProc;wc.hInstance=inst;wc.lpszClassName="DEADZONE_WINDOW";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 RegisterClassA(&wc);
 g_hwnd=CreateWindowA(wc.lpszClassName,"LITTLE TOWN - prototype",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,1280,720,nullptr,nullptr,inst,nullptr);
 if(!g_hwnd)return 1;
 RECT rc;GetClientRect(g_hwnd,&rc);width=std::max(1,int(rc.right));height=std::max(1,int(rc.bottom));
 g_dc=GetDC(g_hwnd);
 PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof(pfd);pfd.nVersion=1;pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
 pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=24;pfd.cDepthBits=24;pfd.iLayerType=PFD_MAIN_PLANE;
 int pf=ChoosePixelFormat(g_dc,&pfd);if(!pf||!SetPixelFormat(g_dc,pf,&pfd))return 2;
 g_gl=wglCreateContext(g_dc);if(!g_gl||!wglMakeCurrent(g_dc,g_gl))return 3;
 initRenderer();
 xinputModule=LoadLibraryA("xinput1_4.dll");if(!xinputModule)xinputModule=LoadLibraryA("xinput9_1_0.dll");if(!xinputModule)xinputModule=LoadLibraryA("xinput1_3.dll");
 if(xinputModule)xinputGetState=(DZ_XINPUT_GET_STATE)GetProcAddress(xinputModule,"XInputGetState");
 {HFONT font=CreateFontA(18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FF_DONTCARE,"Arial");
  HGDIOBJ old=SelectObject(g_dc,font);subtitleFont=glGenLists(256);if(subtitleFont)wglUseFontBitmapsA(g_dc,0,256,subtitleFont);SelectObject(g_dc,old);DeleteObject(font);}
 updateDayLighting();

 { typedef BOOL(WINAPI*SWAP)(int);SWAP sw=(SWAP)(void*)wglGetProcAddress("wglSwapIntervalEXT");if(sw)sw(1); }   // vsync
 QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&lastTick);
 ShowWindow(g_hwnd,SW_SHOW);UpdateWindow(g_hwnd);
 MSG msg{};
 while(running){
  while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessage(&msg);}
  LARGE_INTEGER now;QueryPerformanceCounter(&now);
  float dt=float(double(now.QuadPart-lastTick.QuadPart)/double(freq.QuadPart));lastTick=now;dt=std::clamp(dt,0.0f,.05f);
  update(dt);render();drawClockOverlay();drawInteractionPrompt();drawTransitionFade();SwapBuffers(g_dc);
 }
 wglMakeCurrent(nullptr,nullptr);wglDeleteContext(g_gl);ReleaseDC(g_hwnd,g_dc);
 return 0;
}
#endif
