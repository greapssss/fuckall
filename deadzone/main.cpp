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
#include <cstring>
#include <algorithm>

#if defined(_MSC_VER)
#define DZ_NOINLINE __declspec(noinline)
#elif defined(__GNUC__)
#define DZ_NOINLINE __attribute__((noinline))
#else
#define DZ_NOINLINE
#endif
#include <cstdio>

static HWND g_hwnd=nullptr; static HDC g_dc=nullptr; static HGLRC g_gl=nullptr; static bool renderingShadowPass=false;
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
static float worldHour=17.25f,daylight=1.0f,sunWarm=0.0f;static int dayNumber=1;
static bool wardrobeOpen=false,sleepActive=false,sleepSwitched=false;static float sleepTime=0.0f;
static float cameraViewH=15.0f;               // mouse wheel zoom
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
static GLuint makeProgram(const char* vs,const char* fs){
 GLuint a=compileShader(K_VS,vs),b=compileShader(K_FS,fs); if(!a||!b)return 0;
 GLuint p=pCreateProgram(); pAttachShader(p,a); pAttachShader(p,b); pLinkProgram(p);
 GLint ok=0; pGetProgramiv(p,K_LINK,&ok);
 if(!ok){char log[2048]{};pGetProgramInfoLog(p,2047,nullptr,log);OutputDebugStringA(log);return 0;}
 return p;
}

// ---------------------------------------------------------------- procedural textures (128x128 tileable, zero external files)
static constexpr float TEX_A=0.992f;
static GLuint texWhite=0,texSiding=0,texRoof=0,texStone=0,texBrick=0,texWood=0,texKnit=0,texAwning=0,texBark=0,texPlaster=0,texConcrete=0,texPaint=0,texMetal=0,texNeedle=0,texFoliage=0,texFrost=0;
static GLuint curMatTex=GLuint(-1);
static void useMatTex(GLuint tex){
 if(curMatTex==tex)return;
 curMatTex=tex;
 if(pActiveTexture){pActiveTexture(K_TEXTURE1);glBindTexture(GL_TEXTURE_2D,tex?tex:texWhite);pActiveTexture(0x84C0);}
}
static unsigned texHash(int x,int y,unsigned s){
 unsigned h=unsigned(x)*374761393u+unsigned(y)*668265263u+s*1442695041u;
 h=(h^(h>>13))*1274126177u;return h^(h>>16);
}
static float texRand(int x,int y,unsigned s){return float(texHash(x,y,s)&255u)/255.0f;}
static unsigned char texPix[256*256*4];static unsigned char texSrc[128*128*4];
static void uploadTex128(GLuint& id){
 glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x2901);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x2901);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,0x2703);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,0x2601);
 glTexParameterf(GL_TEXTURE_2D,0x84FE,8.0f); // anisotropic filtering (ignored where unsupported)
 glPixelStorei(GL_UNPACK_ALIGNMENT,1);
 // 128 -> 256: tileable Catmull-Rom upsample, then an unsharp pass and fine per-texel grain so materials stay crisp and rich up close
 memcpy(texSrc,texPix,sizeof(texSrc));
 {
  auto cr=[](float a,float b,float c,float d,float t){return 0.5f*((2.0f*b)+(-a+c)*t+(2.0f*a-5.0f*b+4.0f*c-d)*t*t+(-a+3.0f*b-3.0f*c+d)*t*t*t);};
  static float up[256*256*3];
  for(int y=0;y<256;++y)for(int x=0;x<256;++x){
   int sx=x>>1,sy=y>>1;float tx=(x&1)?0.75f:0.25f,ty=(y&1)?0.75f:0.25f;
   for(int c=0;c<3;++c){
    float col[4];
    for(int j=0;j<4;++j){int yy=(sy+j-1)&127;float v[4];for(int i=0;i<4;++i){int xx=(sx+i-1)&127;v[i]=texSrc[(yy*128+xx)*4+c]/255.0f;}col[j]=cr(v[0],v[1],v[2],v[3],tx);}
    up[(y*256+x)*3+c]=cr(col[0],col[1],col[2],col[3],ty);
   }
  }
  for(int y=0;y<256;++y)for(int x=0;x<256;++x){
   float g=(float(texHash(x,y,9001u)&255u)/255.0f-0.5f);float g2=(float(texHash(x>>1,y>>1,9002u)&255u)/255.0f-0.5f);
   for(int c=0;c<3;++c){
    float v=std::clamp(up[(y*256+x)*3+c],0.0f,1.0f);
    float bl=0.25f*(up[(y*256+((x+1)&255))*3+c]+up[(y*256+((x+255)&255))*3+c]+up[(((y+1)&255)*256+x)*3+c]+up[(((y+255)&255)*256+x)*3+c]);
    v+= std::clamp((v-bl)*0.22f,-0.035f,0.035f);   // very light, clamped sharpen: no dark halos around seams or specks
    v*= 1.0f+g*0.030f+g2*0.0f;                       // fine per-texel grain
    texPix[(y*256+x)*4+c]=(unsigned char)(std::clamp(v,0.0f,1.0f)*255.0f);
   }
   texPix[(y*256+x)*4+3]=255;
  }
 }
 int s=256;
 for(int lvl=0;s>=1;++lvl){
  glTexImage2D(GL_TEXTURE_2D,lvl,GL_RGBA,s,s,0,GL_RGBA,GL_UNSIGNED_BYTE,texPix);
  if(s==1)break;
  int ns=s>>1;
  for(int y=0;y<ns;++y)for(int x=0;x<ns;++x){
   for(int c=0;c<4;++c){
    int sum=texPix[((y*2)*s+(x*2))*4+c]+texPix[((y*2)*s+(x*2+1))*4+c]
           +texPix[((y*2+1)*s+(x*2))*4+c]+texPix[((y*2+1)*s+(x*2+1))*4+c];
    texPix[(y*ns+x)*4+c]=(unsigned char)(sum>>2);
   }
  }
  s=ns;
 }
}
template<typename Fn>
static void genTex128(GLuint& id,Fn fn){
 for(int y=0;y<128;++y)for(int x=0;x<128;++x){
  float r=1.0f,g=1.0f,b=1.0f;
  fn(x,y,r,g,b);
  int i=(y*128+x)*4;
  texPix[i]=(unsigned char)(std::clamp(r,0.0f,1.0f)*255.0f);
  texPix[i+1]=(unsigned char)(std::clamp(g,0.0f,1.0f)*255.0f);
  texPix[i+2]=(unsigned char)(std::clamp(b,0.0f,1.0f)*255.0f);
  texPix[i+3]=255;
 }
 uploadTex128(id);
}
static float tmix(float a,float b,float t){return a+(b-a)*t;}
// Tileable value noise (px,py = lattice period) and a 4-octave fbm over the [0,1) texture square.
static float tnoise(float x,float y,int px,int py,unsigned seed){
 int xi=int(std::floor(x)),yi=int(std::floor(y));float fx=x-float(xi),fy=y-float(yi);
 auto h=[&](int a,int b){a=((a%px)+px)%px;b=((b%py)+py)%py;return texRand(a,b,seed);};
 float u=fx*fx*(3.0f-2.0f*fx),v=fy*fy*(3.0f-2.0f*fy);
 return tmix(tmix(h(xi,yi),h(xi+1,yi),u),tmix(h(xi,yi+1),h(xi+1,yi+1),u),v);
}
static float tfbm(float u,float v,int fx,int fy,unsigned seed){
 float a=.5f,s=0,t=0;
 for(int o=0;o<4;++o){int px=fx<<o,py=fy<<o;s+=a*tnoise(u*float(px),v*float(py),px,py,seed+unsigned(o)*13u);t+=a;a*=.5f;}
 return s/t;
}
// Tileable Worley noise: distance to nearest / second nearest feature point and the nearest cell id.
static void tworley(float u,float v,int n,unsigned seed,float&d1,float&d2,int&id){
 float x=u*float(n),y=v*float(n);int cx=int(std::floor(x)),cy=int(std::floor(y));d1=9.0f;d2=9.0f;id=0;
 for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
  int gx=cx+i,gy=cy+j,wx=((gx%n)+n)%n,wy=((gy%n)+n)%n;
  float px=float(gx)+0.15f+0.7f*texRand(wx,wy,seed),py=float(gy)+0.15f+0.7f*texRand(wx,wy,seed+7u);
  float d=std::sqrt((px-x)*(px-x)+(py-y)*(py-y));
  if(d<d1){d2=d1;d1=d;id=wy*n+wx;}else if(d<d2)d2=d;
 }
}
static void buildProceduralTextures(){
 genTex128(texWhite,[](int,int,float&r,float&g,float&b){r=g=b=1.0f;});
 // Clapboard siding: per-board tone and warmth, long grain, knots, nail heads, frost lodged in the grooves.
 genTex128(texSiding,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;int row=y>>4,ly=y&15;
  float bt=0.84f+0.20f*texRand(row,3,11),warm=texRand(row,5,17)-0.5f;
  float gr=tfbm(u,v,2,28,23u);
  float edge=(ly<2)?0.48f:((ly==2)?1.10f:(0.84f+0.16f*float(ly)/15.0f));
  float k=bt*edge*(0.82f+0.34f*gr);
  float kx=float(int(texRand(row,9,31)*96.0f)+16),ky=float(row*16+8);
  float kd=std::hypot(float(x)-kx,(float(y)-ky)*1.6f);
  if(kd<4.5f&&texRand(row,2,37)>0.55f)k*=0.80f+0.04f*kd;
  if(ly==9&&((x+row*13)&31)==4)k*=0.62f;
  float fr=(ly<2)?0.10f:0.0f;
  r=k*(1.0f+warm*0.06f)+fr;g=k+fr;b=k*(1.0f-warm*0.07f)+fr*1.1f;
 });
 // Shingles: individual hue/tone, mossy patches, frost on the upper edges.
 genTex128(texRoof,[](int x,int y,float&r,float&g,float&b){
  int row=y>>5,ly=y&31,sx=(x+((row&1)?16:0))&127,col=sx>>5,lx=sx&31;
  float u=float(x)/128.0f,v=float(y)/128.0f;
  float dx=(float(lx)-15.5f)/15.5f,curve=28.0f-3.5f*dx*dx;
  float tone=0.74f+0.30f*texRand(col,row,29),hue=texRand(col,row,61)-0.5f;
  float shade=0.76f+0.26f*float(ly)/31.0f;
  if(float(ly)>curve)shade*=0.50f;else if(float(ly)>curve-2.2f)shade*=1.10f;
  if(lx<2)shade*=0.82f;
  float k=tone*shade*(0.86f+0.28f*tfbm(u,v,8,8,71u));
  float moss=std::max(0.0f,tfbm(u,v,3,3,89u)-0.60f)*2.4f;
  float cr=k*(1.0f+hue*0.22f),cg=k,cb=k*(1.0f-hue*0.22f);
  cr=tmix(cr,cr*0.80f,moss);cg=tmix(cg,cg*1.08f,moss);cb=tmix(cb,cb*0.78f,moss);
  if(ly<3){cr+=0.05f;cg+=0.06f;cb+=0.08f;}
  r=cr;g=cg;b=cb;
 });
 // Cobbles: irregular Worley stones with dark joints and a cold/warm tint per stone.
 genTex128(texStone,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;float d1,d2;int id;tworley(u,v,6,41u,d1,d2,id);
  float edge=d2-d1,t=std::min(1.0f,edge*9.0f);
  float tone=0.74f+0.32f*texRand(id,3,43),hue=texRand(id,8,47)-0.5f;
  float n=tfbm(u,v,10,10,53u),bev=0.82f+0.22f*std::min(1.0f,edge*5.0f);
  float k=tmix(0.42f,tone*bev*(0.84f+0.30f*n),t),cold=hue*0.14f*t;
  r=k*(1.0f+cold);g=k;b=k*(1.0f-cold*0.6f);
 });
 // Brick: per-brick colour, burnt bricks, sandy mortar, soot, bevels.
 genTex128(texBrick,[](int x,int y,float&r,float&g,float&b){
  int row=y>>4,ly=y&15,sx=(x+((row&1)?16:0))&127,col=sx>>5,lx=sx&31;
  float u=float(x)/128.0f,v=float(y)/128.0f;float n=tfbm(u,v,12,12,59u);
  if(ly<2||lx<2){float k=0.80f+0.10f*n;r=k*1.02f;g=k*0.98f;b=k*0.90f;return;}
  float tone=0.74f+0.32f*texRand(col,row,53),hue=texRand(col,row,97)-0.5f;
  float k=tone*(0.92f+0.14f*n)*(0.96f+0.07f*texRand(x,y,59));
  if(ly==2||lx==2)k*=1.10f;if(ly==15||lx==31)k*=0.84f;
  float burn=(texRand(col,row,101)>0.90f)?0.80f:1.0f;
  float soot=std::max(0.0f,tfbm(u,v,2,3,103u)-0.55f)*1.2f;
  k*=burn*(1.0f-soot*0.35f);
  r=k*(1.05f+hue*0.10f);g=k*(0.98f-hue*0.04f);b=k*(0.90f-hue*0.10f);
 });
 // Vertical planks: grain rings, knots, nail heads, per-board warmth.
 genTex128(texWood,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;int col=x>>5,lx=x&31;
  float seam=(lx<2)?0.60f:((lx==2)?1.08f:1.0f);
  float tone=0.88f+0.18f*texRand(col,1,67),warm=texRand(col,2,71)-0.5f;
  float gr=tfbm(u,v,36,3,73u);
  float ring=0.90f+0.12f*std::sin(float(lx)*0.55f+gr*9.0f+float(col)*1.7f);
  float k=seam*tone*ring*(0.92f+0.14f*gr);
  float kx=float(col*32+8+int(texRand(col,4,79)*16.0f)),ky=float(int(texRand(col,5,83)*110.0f)+9);
  float dd=std::hypot(float(x)-kx,(float(y)-ky)*0.7f);
  if(texRand(col,6,89)>0.45f&&dd<7.0f)k*=0.78f+0.03f*dd+0.07f*std::sin(dd*1.8f);
  if(lx>=2&&(y==6||y==121)&&(lx==8||lx==24))k*=0.60f;
  r=k*(1.03f+warm*0.08f);g=k;b=k*(0.94f-warm*0.08f);
 });
 genTex128(texKnit,[](int x,int y,float&r,float&g,float&b){
  int lx=(x&31)-16,ly=(y&31)-16;
  int d=std::abs(lx)+std::abs(ly);
  float stitch=0.92f+0.09f*(((x+y)&3)==0?1.0f:-0.4f);
  float pat=1.0f;
  if(d<9)pat=1.14f;
  else if(d==11||d==12)pat=0.76f;
  else if(((y>>2)&3)==0)pat=1.06f;
  float k=stitch*pat;r=k;g=k;b=k;
 });
 // Awning canvas: weave, soft vertical folds, uneven wear, darker hem.
 genTex128(texAwning,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;int stripe=(x>>4)&1;
  float weave=0.95f+0.05f*float((x^y)&1),fold=0.84f+0.16f*std::cos(float(x)*0.19635f);
  float trim=(y>118)?0.74f:1.0f,k=weave*fold*trim*(0.94f+0.10f*tfbm(u,v,6,6,107u));
  if(stripe){r=1.08f*k;g=1.06f*k;b=1.00f*k;}else{r=0.80f*k;g=0.80f*k;b=0.80f*k;}
 });
 // Bark: ridged vertical plates, deep cracks, green moss patches.
 genTex128(texBark,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;
  float n=tfbm(u,v,20,2,113u),ridge=1.0f-std::fabs(2.0f*n-1.0f);
  float f=0.40f+0.65f*ridge;if(tfbm(u,v,28,3,127u)<0.36f)f*=0.55f;
  float moss=std::max(0.0f,tfbm(u,v,3,3,131u)-0.62f)*2.5f;
  r=f*1.04f*(1.0f-moss*0.25f);g=f*0.98f*(1.0f+moss*0.10f);b=f*0.92f*(1.0f-moss*0.30f);
 });
 // Fine painted plaster: soft trowel variation, subtle hairline cracks and weathered lower edges.
 genTex128(texPlaster,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;
  float broad=tfbm(u,v,3,3,149u),fine=tfbm(u,v,31,27,151u);
  float grain=.91f+.13f*broad+.045f*fine;
  float seam=(y%64<2||x%64<2)?.91f:1.0f;
  float crack=(std::fabs(std::sin(float(x)*.19f+std::sin(float(y)*.07f)*2.0f))<.035f&&fine>.48f)?.82f:1.0f;
  float k=grain*seam*crack;
  r=k*1.015f;g=k*1.005f;b=k*.985f;
 });
 // Cast concrete / stonework: aggregate specks, broad cloudy tone and shallow block joints.
 genTex128(texConcrete,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;
  float n=tfbm(u,v,13,13,157u),coarse=texRand(x,y,163u);
  float joint=((y%32)<2||(x%64)<2)?.62f:1.0f;
  float pit=coarse>.965f?.72f:1.0f;
  float k=(.78f+.18f*n+.07f*(coarse-.5f))*joint*pit;
  r=k*.96f;g=k*.985f;b=k*1.025f;
 });
 // Painted timber: board seams, worn corners and small chips exposing warm wood.
 genTex128(texPaint,[](int x,int y,float&r,float&g,float&b){
  int lx=x&31,ly=y&31;float u=float(x)/128.0f,v=float(y)/128.0f;
  float n=tfbm(u,v,4,24,167u),grain=tfbm(u,v,30,3,173u);
  float brush=tfbm(u,v,3,60,181u);                       // long soft brush strokes, no tile seams
  float k=.90f+.12f*n+.07f*(brush-.5f)+.05f*(grain-.5f);
  (void)lx;(void)ly;
  r=k*1.025f;g=k*1.01f;b=k*.985f;
 });
 // Conifer needles: long streaks along the bough, dark interior, pale frosted tips, tiny twig lines.
 genTex128(texNeedle,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;
  float streak=tfbm(u,v,64,5,211u),fine=tfbm(u,v,96,9,217u),clump=tfbm(u,v,6,3,223u);
  float k=0.58f+0.50f*streak*0.6f+0.40f*fine*0.5f+0.25f*clump;
  float tip=std::max(0.0f,v-0.72f)*1.2f;            // tips toward high v are paler
  float twig=(std::fabs(std::sin(u*40.0f+clump*6.0f))<0.04f)?0.72f:1.0f;
  k*=twig;
  r=k*(0.92f+tip*0.30f);g=k*(1.0f+tip*0.14f);b=k*(0.90f+tip*0.34f);
 });
 // Broadleaf canopy: small overlapping leaf clusters with dark gaps and sun-bleached highlights.
 genTex128(texFoliage,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;float d1,d2;int id;tworley(u,v,28,233u,d1,d2,id);
  float edge=std::min(1.0f,(d2-d1)*9.0f);
  float tone=0.70f+0.46f*texRand(id,5,239),hue=texRand(id,9,241)-0.5f;
  float lobe=0.80f+0.30f*(1.0f-std::min(1.0f,d1*5.0f));
  float n=tfbm(u,v,14,14,247u);
  float k=tmix(0.58f,tone*lobe*(0.88f+0.22f*n),edge)*(0.90f+0.20f*tfbm(u,v,5,5,251u));
  r=k*(1.0f+hue*0.22f);g=k*(1.0f+0.06f*hue);b=k*(1.0f-hue*0.18f);
 });
 // Enamelled metal: cool brushed finish, rolled seams and tiny rivet marks.
 genTex128(texMetal,[](int x,int y,float&r,float&g,float&b){
  float u=float(x)/128.0f,v=float(y)/128.0f;
  float brush=tfbm(u,v,42,3,181u),panel=(x%32<2)?.70f:1.0f;
  float rivet=((x%32==4||x%32==28)&&(y%32==5||y%32==27))?.72f:1.0f;
  float k=(.88f+.12f*brush)*panel*rivet;
  r=k*.91f;g=k*.965f;b=k*1.04f;
 });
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
 {-25.0f,31.0f,13.0f,8.0f,8.8f,1.0f,.80f,.74f},
 {-7.0f,39.0f,14.0f,8.5f,9.4f,1.0f,.90f,.68f},
 {14.0f,31.0f,13.0f,8.0f,8.6f,.76f,.88f,.98f},
 {32.0f,24.0f,12.0f,8.0f,8.2f,.78f,.94f,.82f}
};
static const int NAPART=int(sizeof(apartments)/sizeof(apartments[0]));
static const CityBlock shops[]={
 {-25.0f,21.5f,6.4f,5.0f,3.7f,.92f,.72f,.58f},
 { 14.0f,21.5f,6.4f,5.0f,3.7f,.62f,.80f,.82f},
 { 17.0f,-27.5f,7.2f,5.8f,3.9f,.60f,.80f,.90f},
 {-17.0f,-27.5f,7.0f,5.6f,3.8f,.70f,.86f,.62f},
 {  0.0f, 20.5f,6.8f,5.4f,3.8f,.96f,.70f,.56f},
 { 31.0f, -7.0f,7.4f,6.0f,4.0f,.74f,.52f,.48f}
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
 h+=0.075f*std::sin(x*.46f+z*.31f)*std::cos(z*.39f-x*.22f);
 h+=mound(-8,-10,3.8f,.30f)+mound(8,-12,4.2f,.34f)+mound(10,2,3.6f,.24f);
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
 float broad=0.47f+0.028f*std::sin(x*.20f+std::sin(z*.14f))*std::cos(z*.18f-x*.08f);
 float ripples=0.006f*std::sin(x*.38f+z*.22f)*std::cos(z*.31f-x*.16f);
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
static void cube(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float a=1,float uvScale=0.45f){
 const float x0=x-sx*.5f,x1=x+sx*.5f,y0=y-sy*.5f,y1=y+sy*.5f,z0=z-sz*.5f,z1=z+sz*.5f;
 const float v[6][4][3]={{{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}},{{x1,y0,z0},{x0,y0,z0},{x0,y1,z0},{x1,y1,z0}},
  {{x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0}},{{x1,y0,z1},{x1,y0,z0},{x1,y1,z0},{x1,y1,z1}},
  {{x0,y1,z1},{x1,y1,z1},{x1,y1,z0},{x0,y1,z0}},{{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}}};
 const float n[6][3]={{0,0,1},{0,0,-1},{-1,0,0},{1,0,0},{0,1,0},{0,-1,0}};
 const float u[6]={sx*uvScale,sx*uvScale,sz*uvScale,sz*uvScale,sx*uvScale,sx*uvScale};
 const float w[6]={sy*uvScale,sy*uvScale,sy*uvScale,sy*uvScale,sz*uvScale,sz*uvScale};
 glColor4f(r,g,b,a);glBegin(GL_QUADS);
 for(int f=0;f<6;++f){
  glNormal3fv(n[f]);
  glTexCoord2f(0,0);glVertex3fv(v[f][0]);
  glTexCoord2f(u[f],0);glVertex3fv(v[f][1]);
  glTexCoord2f(u[f],w[f]);glVertex3fv(v[f][2]);
  glTexCoord2f(0,w[f]);glVertex3fv(v[f][3]);
 }
 glEnd();
}
static void cone(float cx,float cy,float cz,float r,float h,int sides,float rot,float cr,float cg,float cb,float under=.55f){
 float cen[3]={cx,cy+h*.3f,cz},apex[3]={cx,cy+h,cz};
 glBegin(GL_TRIANGLES);
 for(int i=0;i<sides;++i){
  float a0=rot+2*PI*i/sides,a1=rot+2*PI*(i+1)/sides;
  float p0[3]={cx+std::cos(a0)*r,cy,cz+std::sin(a0)*r},p1[3]={cx+std::cos(a1)*r,cy,cz+std::sin(a1)*r};
  float sh=1.0f+0.10f*std::sin(a0*2.0f+1.0f);
  glColor3f(cr*sh,cg*sh,cb*sh);glTexCoord2f(float(i)/sides,0);tri3(p0,p1,apex,cen);
  glColor3f(cr*under,cg*under,cb*under);float bc[3]={cx,cy,cz};float below[3]={cx,cy-1,cz};tri3(p0,p1,bc,below);
 }
 glEnd();
}
static void prism(float cx,float y0,float cz,float r,float h,int sides,float cr,float cg,float cb,float a=1.0f){
 float cen[3]={cx,y0+h*.5f,cz};glColor4f(cr,cg,cb,a);glBegin(GL_TRIANGLES);
 for(int i=0;i<sides;++i){
  float a0=2*PI*i/sides,a1=2*PI*(i+1)/sides;
  float b0[3]={cx+std::cos(a0)*r,y0,cz+std::sin(a0)*r},b1[3]={cx+std::cos(a1)*r,y0,cz+std::sin(a1)*r};
  float t0[3]={b0[0],y0+h,b0[2]},t1[3]={b1[0],y0+h,b1[2]},tc[3]={cx,y0+h,cz};
  glTexCoord2f(float(i)/sides,0);tri3(b0,b1,t1,cen);
  glTexCoord2f(float(i)/sides,1);tri3(b0,t1,t0,cen);
  tri3(t0,t1,tc,cen);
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

 // Smooth procedural character & prop primitives (precompiled into GL display lists at startup
 // so per-frame rendering has zero CPU trig overhead and works on any OpenGL 1.1+ GPU).
static GLuint listSphereHi=0,listSphereLo=0,listAcHead=0,listCatHead=0,listBearHead=0,listDogHead=0,listRaccoonHead=0,listSquirrelHead=0,listBunnyHead=0,listAcCoat=0,listCapsule=0,listAcEar=0,listTorus=0;
static GLuint listSquirrelTail=0,listCurvedTail=0,listAwning=0,listPuffFoliage=0,listPineSkirt=0,listSnowCap=0,listSnowSheet=0;
static GLuint listBough=0;static GLuint listPineTree=0,listRoundTree=0,listLamp=0,listBench=0,listMailbox=0,listSnowman=0,listCar=0;

// Forward declaration: the prop display lists use this helper before its definition.
static void drawListScaled(GLuint list,float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float a=1.0f);

// Lumpy snow blanket: unit sheet over x,z in [-1,1] (y 0..1). The border wobbles inwards, the rim is
// rounded like a pillow and the top is lumpy; scale it to the roof / ledge it lies on.
static void buildSnowSheet(){
 const int N=28;static float P[N+1][N+1][3];
 auto nz=[](float a,float b){return std::sin(a*3.1f+b*1.7f)*.5f+std::sin(a*7.3f-b*2.9f+1.3f)*.3f+std::sin(b*5.1f+a*.7f+2.1f)*.2f;};
 for(int j=0;j<=N;++j)for(int i=0;i<=N;++i){
  float u=-1.0f+2.0f*float(i)/float(N),v=-1.0f+2.0f*float(j)/float(N);
  float e0=std::max(std::fabs(u),std::fabs(v)),w=std::pow(e0,5.0f);
  float uu=u*(1.0f-0.09f*w*(0.5f+0.5f*nz(v*3.0f,2.3f))),vv=v*(1.0f-0.09f*w*(0.5f+0.5f*nz(u*3.0f,7.9f)));
  float t=std::min(1.0f,(1.0f-e0)/0.30f),prof=std::pow(t*t*(3.0f-2.0f*t),0.65f);
  float h=prof*(0.78f+0.22f*(0.5f+0.5f*nz(uu*2.4f+1.1f,vv*2.0f)))+0.04f*prof*nz(uu*9.0f,vv*9.0f);
  P[j][i][0]=uu;P[j][i][1]=h;P[j][i][2]=vv;
 }
 static float Nn[N+1][N+1][3];
 for(int j=0;j<=N;++j)for(int i=0;i<=N;++i){
  int i0=std::max(0,i-1),i1=std::min(N,i+1),j0=std::max(0,j-1),j1=std::min(N,j+1);
  float tx[3],tz[3];for(int c=0;c<3;++c){tx[c]=P[j][i1][c]-P[j][i0][c];tz[c]=P[j1][i][c]-P[j0][i][c];}
  float nx=tz[1]*tx[2]-tz[2]*tx[1],ny=tz[2]*tx[0]-tz[0]*tx[2],nz2=tz[0]*tx[1]-tz[1]*tx[0];
  float l=std::sqrt(nx*nx+ny*ny+nz2*nz2);if(l<1e-6f){nx=0;ny=1;nz2=0;l=1;}
  if(ny<0){nx=-nx;ny=-ny;nz2=-nz2;}
  Nn[j][i][0]=nx/l;Nn[j][i][1]=ny/l;Nn[j][i][2]=nz2/l;
 }
 listSnowSheet=glGenLists(1);glNewList(listSnowSheet,GL_COMPILE);glBegin(GL_TRIANGLES);
 auto vtx=[&](int j,int i){glNormal3fv(Nn[j][i]);glVertex3fv(P[j][i]);};
 for(int j=0;j<N;++j)for(int i=0;i<N;++i){vtx(j,i);vtx(j,i+1);vtx(j+1,i+1);vtx(j,i);vtx(j+1,i+1);vtx(j+1,i);}
 glEnd();glEndList();
}
static void snowOn(float x,float y,float z,float sx,float sy,float sz){drawListScaled(listSnowSheet,x,y,z,sx,sy,sz,.97f,.98f,1.0f);}
static void buildPropMeshes(){
 // 1. Sculpted snow-laden pine tree: trunk, dark inner core and rings of drooping needle boughs with snow clumps
 listPineTree=glGenLists(1);glNewList(listPineTree,GL_COMPILE);
 useMatTex(texBark);
 prism(0,-.12f,0,.24f,.40f,10,.34f,.22f,.16f,TEX_A);
 prism(0,.10f,0,.15f,1.35f,10,.36f,.24f,.17f,TEX_A);
 useMatTex(0);
 {
  const int T=6;float yy=.46f;unsigned hs=7u;
  for(int i=0;i<T;++i){
   float k=float(i)/(T-1),r=(1.50f-1.05f*k),h=(1.05f-.20f*k);
   float gr=.09f+.05f*k,gg=.27f+.10f*k,gb=.20f+.05f*k;
   useMatTex(texNeedle);
   glPushMatrix();glTranslatef(0,yy,0);glRotatef(float(i)*31.0f,0,1,0);
   drawListScaled(listPineSkirt,0,0,0,r*.52f,h*.90f,r*.52f,gr*.55f,gg*.58f,gb*.60f,TEX_A); // dark core hides the gaps
   glPopMatrix();
   int nb=int(9+7*(1.0f-k));
   for(int q=0;q<nb;++q){
    hs=hs*1664525u+1013904223u;float jr=float((hs>>8)&255u)/255.0f;
    hs=hs*1664525u+1013904223u;float jl=float((hs>>8)&255u)/255.0f;
    float ang=(float(q)+0.5f*float(i&1)+jr*.35f)/float(nb)*2.0f*PI;
    float len=r*(0.78f+0.34f*jl),tilt=-(16.0f+22.0f*(1.0f-k)+10.0f*jr);
    float tone=0.92f+0.20f*jr;
    glPushMatrix();glTranslatef(0,yy+h*.08f+jr*.05f,0);glRotatef(-ang*57.29578f,0,1,0);glRotatef(tilt,0,0,1);
    drawListScaled(listBough,0,0,0,len,len*(0.9f+0.3f*jl),len,gr*tone*1.55f,gg*tone*1.55f,gb*tone*1.40f,TEX_A);
    useMatTex(0);
    if((q+i)%3!=0){drawListScaled(listPuffFoliage,len*.56f,len*.085f,0,len*.19f,len*.050f,len*.15f,.96f,.98f,1.0f);}
    useMatTex(texNeedle);
    glPopMatrix();
   }
   useMatTex(0);
   // crown snow on the tier
   glPushMatrix();glTranslatef(0,yy,0);
   if(i>=T-2)drawListScaled(listSnowCap,0,h*.50f,0,r*.30f,h*.28f,r*.30f,.95f,.97f,1.0f);
   glPopMatrix();
   yy+=h*.50f;
  }
  useMatTex(texNeedle);
  drawListScaled(listPineSkirt,0,yy-.12f,0,.34f,.80f,.34f,.12f,.34f,.25f,TEX_A);
  useMatTex(0);
  drawListScaled(listSnowCap,0,yy+.30f,0,.22f,.40f,.22f,.96f,.98f,1.0f);
 }
 glEndList();

 // 2. Fluffy winter canopy tree: textured leaf clusters with height-graded colour, snow dusting and berries
 listRoundTree=glGenLists(1);glNewList(listRoundTree,GL_COMPILE);
 useMatTex(texBark);
 prism(0,-.12f,0,.27f,.42f,10,.38f,.25f,.18f,TEX_A);
 prism(0,.15f,0,.18f,1.45f,10,.42f,.28f,.20f,TEX_A);
 for(int br=0;br<4;++br){float a=float(br)*1.57f+.4f;glPushMatrix();glTranslatef(0,1.35f,0);glRotatef(-a*57.29578f,0,1,0);glRotatef(-48.0f,0,0,1);prism(0,0,0,.07f,.78f,6,.40f,.27f,.19f,TEX_A);glPopMatrix();}
 {
  const float puffs[14][4]={{0,2.30f,0,1.05f},{-.78f,1.95f,.42f,.80f},{.80f,1.98f,.36f,.78f},{.12f,1.92f,-.78f,.82f},{-.56f,2.46f,-.40f,.72f},{.52f,2.48f,-.28f,.70f},
   {-.30f,2.78f,.18f,.62f},{.40f,2.72f,.30f,.58f},{-1.02f,1.72f,-.30f,.58f},{1.04f,1.70f,-.12f,.56f},{.02f,1.62f,.78f,.60f},{-.46f,1.66f,-.72f,.54f},{.60f,1.70f,-.66f,.52f},{0.0f,3.00f,-.05f,.46f}};
  useMatTex(texFoliage);
  for(int i=0;i<14;++i){
   float px0=puffs[i][0],py0=puffs[i][1],pz0=puffs[i][2],pr=puffs[i][3];
   float hgt=std::clamp((py0-1.6f)/1.5f,0.0f,1.0f),jt=0.5f+0.5f*std::sin(float(i)*2.7f);
   float cr=.26f+.14f*hgt+.05f*jt,cg=.58f+.16f*hgt+.04f*jt,cb=.30f+.03f*hgt;
   drawListScaled(listPuffFoliage,px0,py0,pz0,pr,pr*.84f,pr,cr,cg,cb,TEX_A);
  }
  useMatTex(0);
  for(int i=0;i<14;++i){
   float px0=puffs[i][0],py0=puffs[i][1],pz0=puffs[i][2],pr=puffs[i][3];
   if(py0>1.75f)drawListScaled(listPuffFoliage,px0,py0+pr*.58f,pz0,pr*.72f,pr*.26f,pr*.72f,.96f,.98f,1.0f);
  }
  for(int i=0;i<7;++i){
   float a=float(i)*0.93f;
   drawListScaled(listSphereLo,std::cos(a)*.92f,1.92f+0.18f*float(i%3),std::sin(a)*.92f,.072f,.072f,.072f,.90f,.20f,.22f,.951f);
  }
 }
 glEndList();

 // 3. Ornate cast-iron town streetlamp
 listLamp=glGenLists(1);glNewList(listLamp,GL_COMPILE);
 useMatTex(texMetal);
 prism(0,-.08f,0,.24f,.22f,8,.18f,.20f,.24f);
 prism(0,.14f,0,.15f,.32f,8,.20f,.22f,.27f);
 prism(0,.42f,0,.085f,2.55f,8,.17f,.19f,.24f);
 cube(0,3.00f,0,.46f,.08f,.46f,.18f,.20f,.25f,TEX_A);
 useMatTex(0);
 drawListScaled(listTorus,0,.46f,0,.13f,.16f,.13f,.22f,.25f,.30f);
 drawListScaled(listTorus,0,2.92f,0,.14f,.18f,.14f,.22f,.25f,.30f);
 cube(0,3.26f,0,.34f,.46f,.34f,1.0f,.78f,.42f,.10f);
 for(int sx=-1;sx<=1;sx+=2)for(int sz=-1;sz<=1;sz+=2)
  cube(sx*.18f,3.26f,sz*.18f,.045f,.48f,.045f,.15f,.17f,.22f);
 cube(0,3.52f,0,.52f,.08f,.52f,.18f,.20f,.25f);
 cone(0,3.56f,0,.36f,.26f,4,PI*.25f,.18f,.20f,.25f,.6f);
 drawListScaled(listSphereLo,0,3.84f,0,.065f,.065f,.065f,.86f,.72f,.42f);
 drawListScaled(listPuffFoliage,0,3.68f,0,.28f,.10f,.28f,.95f,.97f,1.0f);
 glEndList();

 // 4. Curved-top Animal Crossing mailbox
 listMailbox=glGenLists(1);glNewList(listMailbox,GL_COMPILE);
 useMatTex(texWood);
 prism(0,-.08f,0,.07f,.96f,8,.42f,.28f,.19f,TEX_A);
 cube(0,.88f,0,.40f,.07f,.54f,.46f,.31f,.21f,TEX_A);
 useMatTex(0);
 cube(0,1.02f,0,.32f,.22f,.48f,.84f,.24f,.22f);
 glPushMatrix();glTranslatef(0,1.13f,0);glRotatef(90.0f,1,0,0);
 drawListScaled(listCapsule,0,0,0,.16f,.24f,.14f,.86f,.26f,.24f);
 glPopMatrix();
 cube(0,1.04f,.25f,.24f,.16f,.03f,.92f,.86f,.74f);
 cube(.18f,1.12f,.08f,.035f,.22f,.035f,.96f,.82f,.22f);
 drawListScaled(listPuffFoliage,0,1.25f,0,.17f,.065f,.24f,.95f,.97f,1.0f);
 glEndList();

 // 5. Detailed smooth snowman with scarf, hat and twig arms
 listSnowman=glGenLists(1);glNewList(listSnowman,GL_COMPILE);
 drawListScaled(listSphereHi,0,.44f,0,.62f,.52f,.62f,.96f,.98f,1.0f);
 drawListScaled(listSphereHi,0,1.16f,0,.46f,.42f,.46f,.96f,.98f,1.0f);
 drawListScaled(listSphereHi,0,1.76f,0,.35f,.33f,.35f,.97f,.99f,1.0f);
 for(int s=-1;s<=1;s+=2){
  drawListScaled(listSphereLo,s*.11f,1.84f,.31f,.045f,.045f,.025f,.08f,.08f,.10f);
  drawListScaled(listSphereLo,s*.18f,1.72f,.29f,.055f,.035f,.020f,.95f,.60f,.58f);
  glPushMatrix();glTranslatef(s*.40f,1.24f,0);glRotatef(float(s)*-52.0f,0,0,1);
  prism(0,0,0,.032f,.48f,6,.36f,.24f,.17f);
  drawListScaled(listSphereLo,0,.50f,0,.075f,.075f,.065f,.82f,.22f,.24f);
  glPopMatrix();
 }
 spike(0,1.76f,.32f,0,-.04f,1,.40f,.052f,.96f,.46f,.12f);
 useMatTex(texKnit);
 drawListScaled(listTorus,0,1.44f,0,.32f,.22f,.32f,.84f,.20f,.24f,TEX_A);
 drawListScaled(listCapsule,.16f,1.24f,.36f,.085f,.22f,.045f,.84f,.20f,.24f,TEX_A);
 useMatTex(0);
 prism(0,2.04f,0,.36f,.05f,14,.16f,.16f,.20f);
 prism(0,2.08f,0,.24f,.06f,14,.84f,.20f,.24f);
 prism(0,2.14f,0,.23f,.30f,14,.16f,.16f,.20f);
 for(int i=0;i<3;++i)drawListScaled(listSphereLo,0,.95f-i*.22f,.46f-i*.05f,.048f,.048f,.032f,.12f,.12f,.14f);
 glEndList();

 // 6. Park bench with cast-iron frame & wood slats
 listBench=glGenLists(1);glNewList(listBench,GL_COMPILE);
 useMatTex(texWood);
 for(int i=0;i<3;++i)cube(0,.42f,-.12f+i*.14f,2.05f,.065f,.11f,.54f,.36f,.24f,TEX_A);
 for(int i=0;i<2;++i)cube(0,.70f+i*.17f,-.24f,2.05f,.12f,.065f,.50f,.33f,.22f,TEX_A);
 useMatTex(0);
 for(int s=-1;s<=1;s+=2){
  cube(s*.88f,.22f,0,.09f,.42f,.44f,.18f,.20f,.22f);
  cube(s*.88f,.68f,-.24f,.08f,.52f,.08f,.18f,.20f,.22f);
  cube(s*.88f,.56f,0,.09f,.07f,.44f,.18f,.20f,.22f);
 }
 drawListScaled(listPuffFoliage,0,.92f,-.24f,.85f,.055f,.08f,.95f,.97f,1.0f);
 glEndList();

 // 7. Rounded retro kei-car (color-neutral body tinted? Actually painted cozy cream-mint/coral per list or multi-tone!)
 listCar=glGenLists(1);glNewList(listCar,GL_COMPILE);
 drawListScaled(listCapsule,0,.52f,0,1.10f,.38f,1.88f,.44f,.62f,.68f);
 drawListScaled(listCapsule,0,.96f,-.18f,.84f,.42f,1.08f,.94f,.92f,.86f);
 cube(0,.96f,-.18f,1.52f,.44f,1.50f,.26f,.36f,.42f);
 cube(0,.52f,1.85f,1.45f,.18f,.14f,.82f,.84f,.86f);
 cube(0,.52f,-1.85f,1.45f,.18f,.14f,.82f,.84f,.86f);
 for(int s=-1;s<=1;s+=2){
  drawListScaled(listSphereLo,s*.68f,.58f,1.86f,.13f,.13f,.06f,1.0f,.90f,.62f,.14f);
  drawListScaled(listSphereLo,s*.68f,.58f,-1.86f,.12f,.10f,.05f,.94f,.24f,.22f,.22f);
  for(int e=-1;e<=1;e+=2){
   glPushMatrix();glTranslatef(s*1.02f,.32f,e*1.18f);glRotatef(90.0f,0,0,1);
   drawListScaled(listTorus,0,0,0,.24f,.24f,.24f,.13f,.14f,.16f);
   drawListScaled(listSphereLo,0,0,0,.16f,.10f,.16f,.76f,.78f,.80f);
   glPopMatrix();
  }
 }
 drawListScaled(listPuffFoliage,0,1.34f,-.18f,.72f,.09f,.92f,.95f,.97f,1.0f);
 glEndList();
}

template<typename Fn>
static GLuint makeParamList(int rings,int sides,Fn fn){
 static float px[72][130],py[72][130],pz[72][130];
 for(int j=0;j<=rings;++j){
  float u=PI*float(j)/float(rings);
  for(int i=0;i<=sides;++i){
   float v=2.0f*PI*float(i)/float(sides);
   fn(u,v,px[j][i],py[j][i],pz[j][i]);
  }
 }
 auto emit=[&](int j,int i){
  if(j==0)glNormal3f(0,1,0);
  else if(j==rings)glNormal3f(0,-1,0);
  else{
   int im=(i+sides-1)%sides,ip=(i+1)%sides;
   float ux=px[j+1][i]-px[j-1][i],uy=py[j+1][i]-py[j-1][i],uz=pz[j+1][i]-pz[j-1][i];
   float vx=px[j][ip]-px[j][im],vy=py[j][ip]-py[j][im],vz=pz[j][ip]-pz[j][im];
   float nx=vy*uz-vz*uy,ny=vz*ux-vx*uz,nz=vx*uy-vy*ux;
   float nl=std::sqrt(nx*nx+ny*ny+nz*nz);
   if(nl>1e-6f)glNormal3f(nx/nl,ny/nl,nz/nl);else glNormal3f(0,1,0);
  }
  glTexCoord2f(float(i)/float(sides)*2.0f,float(j)/float(rings));
  glVertex3f(px[j][i],py[j][i],pz[j][i]);
 };
 GLuint id=glGenLists(1);glNewList(id,GL_COMPILE);glBegin(GL_TRIANGLES);
 for(int j=0;j<rings;++j)for(int i=0;i<sides;++i){
  emit(j,i);emit(j+1,i);emit(j+1,i+1);
  emit(j,i);emit(j+1,i+1);emit(j,i+1);
 }
 glEnd();glEndList();return id;
}

template<typename SpineFn,typename RadFn>
static GLuint makeSplineTubeList(int segs,int sides,SpineFn spine,RadFn radFn){
 float px[24][34],py[24][34],pz[24][34];
 for(int j=0;j<=segs;++j){
  float t=float(j)/float(segs);
  float cy,cz,cy1,cz1,cy0,cz0;
  spine(t,cy,cz);
  spine(std::min(1.0f,t+0.005f),cy1,cz1);
  spine(std::max(0.0f,t-0.005f),cy0,cz0);
  float dy=cy1-cy0,dz=cz1-cz0,dl=std::sqrt(dy*dy+dz*dz);
  if(dl>1e-6f){dy/=dl;dz/=dl;}else{dy=1.0f;dz=0.0f;}
  float ny=-dz,nz=dy,r=radFn(t);
  for(int i=0;i<=sides;++i){
   float v=2.0f*PI*float(i)/float(sides);
   float cv=std::cos(v),sv=std::sin(v);
   px[j][i]=r*cv;
   py[j][i]=cy+r*sv*ny;
   pz[j][i]=cz+r*sv*nz;
  }
 }
 auto emit=[&](int j,int i){
  int jm=std::max(0,j-1),jp=std::min(segs,j+1);
  int im=(i+sides-1)%sides,ip=(i+1)%sides;
  float ux=px[jp][i]-px[jm][i],uy=py[jp][i]-py[jm][i],uz=pz[jp][i]-pz[jm][i];
  float vx=px[j][ip]-px[j][im],vy=py[j][ip]-py[j][im],vz=pz[j][ip]-pz[j][im];
  float nx=vy*uz-vz*uy,ny=vz*ux-vx*uz,nz=vx*uy-vy*ux;
  float nl=std::sqrt(nx*nx+ny*ny+nz*nz);
  if(nl>1e-6f)glNormal3f(nx/nl,ny/nl,nz/nl);else glNormal3f(0,0,1);
  glTexCoord2f(float(i)/float(sides),float(j)/float(segs)*3.0f);
  glVertex3f(px[j][i],py[j][i],pz[j][i]);
 };
 GLuint id=glGenLists(1);glNewList(id,GL_COMPILE);glBegin(GL_TRIANGLES);
 for(int j=0;j<segs;++j)for(int i=0;i<sides;++i){
  emit(j,i);emit(j+1,i);emit(j+1,i+1);
  emit(j,i);emit(j+1,i+1);emit(j,i+1);
 }
 glEnd();glEndList();return id;
}

static void buildCharacterMeshes(){
 auto sphereFn=[](float u,float v,float&x,float&y,float&z){
  float su=std::sin(u);x=su*std::cos(v);y=std::cos(u);z=su*std::sin(v);
 };
 listSphereHi=makeParamList(34,56,sphereFn);
 listSphereLo=makeParamList(14,20,sphereFn);
 // Fur is no longer baked geometry: it is GPU shell fur (see drawFurShells + the uFurShell path in LIT_VS/LIT_FS).
 // Animal Crossing sculpted chibi head: full soft cheeks, smooth dome, gently flattened face.
 listAcHead=makeParamList(40,64,[](float u,float v,float&x,float&y,float&z){
  float su=std::sin(u),cy=std::cos(u),sv=std::sin(v),cv=std::cos(v);
  float cheek=1.0f+0.15f*std::exp(-((cy+0.20f)*(cy+0.20f))/0.14f);
  float dome=1.0f-0.04f*std::max(0.0f,cy);
  float chin=cy<-0.55f?1.0f-0.07f*((-cy-0.55f)/0.45f):1.0f;
  float r=cheek*dome*chin;
  float front=sv<0.0f?1.0f+0.03f*std::exp(-cy*cy*3.0f)*(-sv):1.0f;
  x=su*cv*r;y=cy;z=su*sv*r*front;
 });
 // Each villager gets a genuinely different cranium silhouette, not just different ears.
 // jaw controls lower-face taper; cheek controls cheek width; muzzle pushes the face forward.
 auto makeAnimalHead=[](float jaw,float cheek,float dome,float muzzle,float width,float height){
  return makeParamList(44,72,[=](float u,float v,float&x,float&y,float&z){
   float su=std::sin(u),cy=std::cos(u),sv=std::sin(v),cv=std::cos(v);
   float lower=std::clamp((-.02f-cy)/.98f,0.0f,1.0f);
   float cheekBulge=1.0f+cheek*std::exp(-((cy+.22f)*(cy+.22f))/.105f);
   float crown=1.0f-dome*std::max(0.0f,cy);
   float taper=1.0f-jaw*lower;
   float radius=cheekBulge*crown*taper;
   float front=1.0f+muzzle*std::exp(-((cy+.34f)*(cy+.34f))/.075f)*std::max(0.0f,-sv);
   x=su*cv*radius*width;y=cy*height;z=su*sv*radius*front;
  });
 };
 listCatHead=makeAnimalHead(.34f,.18f,.035f,.025f,.98f,1.04f);       // pointed, tapered jaw
 listBearHead=makeAnimalHead(.015f,.055f,.005f,.025f,1.10f,.98f);   // broad, simple bear cranium; restrained cheeks and muzzle
 listDogHead=makeAnimalHead(.12f,.10f,.025f,.36f,1.02f,1.02f);      // long projecting muzzle
 listRaccoonHead=makeAnimalHead(.18f,.27f,.025f,.14f,1.06f,.99f);   // broad cheek mask
 listSquirrelHead=makeAnimalHead(.27f,.30f,.045f,.06f,1.00f,1.07f);// high forehead, full cheeks
 listBunnyHead=makeAnimalHead(.12f,.12f,.02f,.02f,.99f,1.04f);      // narrow soft oval
 // Smooth A-line Animal Crossing sweater/coat torso (y in [0..1]).
 listAcCoat=makeParamList(30,48,[](float u,float v,float&x,float&y,float&z){
  float su=std::sin(u),cy=std::cos(u);
  float bell=0.86f-0.24f*cy+0.08f*std::sin(u*2.0f);
  x=su*std::cos(v)*bell;y=0.5f+0.5f*cy;z=su*std::sin(v)*bell;
 });
 // Plump rounded capsule / sleeve / boot / bunny ear.
 listCapsule=makeParamList(26,40,[](float u,float v,float&x,float&y,float&z){
  float su=std::sin(u),cu=std::cos(u);
  float r=std::pow(std::max(0.0f,su),0.66f);
  y=(cu>=0.0f?1.0f:-1.0f)*std::pow(std::fabs(cu),0.66f);
  x=r*std::cos(v);z=r*std::sin(v);
 });
 // Smooth rounded-tip leaf ear (pointing +Y, front -Z).
 listAcEar=makeParamList(26,36,[](float u,float v,float&x,float&y,float&z){
  float su=std::sin(u),cu=std::cos(u),t=0.5f+0.5f*cu;
  float w=su*(1.0f-0.36f*t),d=su*(0.42f-0.14f*t);
  x=w*std::cos(v);y=t;z=d*std::sin(v)+0.10f*su*(1.0f-std::fabs(std::cos(v)));
 });
 // Signature Animal Crossing curled squirrel swirl-tail.
 listSquirrelTail=makeSplineTubeList(20,16,
  [](float t,float&y,float&z){y=0.62f*std::sin(t*2.15f)+0.26f*t;z=0.42f*std::sin(t*2.30f)+0.22f*t;},
  [](float t){return 0.28f*std::sin(PI*std::pow(t,1.08f))*(0.45f+0.72f*t);});
 // Graceful upward-curled cat/raccoon/dog tail.
 listCurvedTail=makeSplineTubeList(16,14,
  [](float t,float&y,float&z){y=0.38f*t+0.09f*std::sin(t*PI);z=0.30f*std::sin(t*2.05f)+0.16f*t;},
  [](float t){return 0.090f*std::sin(PI*std::pow(t,0.72f))*(0.70f+0.40f*t);});
 // Soft sculpted cloud-puff foliage for Animal Crossing canopy trees & bushes.
 listPuffFoliage=makeParamList(14,22,[](float u,float v,float&x,float&y,float&z){
  float su=std::sin(u),cy=std::cos(u);
  float lobe=1.0f+0.12f*std::sin(v*5.0f)*su+0.07f*std::cos(u*3.0f);
  x=su*std::cos(v)*lobe;y=cy*(0.88f+0.08f*lobe);z=su*std::sin(v)*lobe;
 });
 // Drooping evergreen bough (x in [0..1] along the branch, fringed needle edge, tapers at both ends).
 listBough=makeParamList(7,12,[](float u,float v,float&x,float&y,float&z){
  float t=u/PI;
  float rad=std::sin(PI*std::pow(t,0.55f))*0.25f*(1.0f-0.34f*t);
  float fringe=1.0f+0.20f*std::cos(v*6.0f)*t;
  x=t;y=rad*std::cos(v)*0.52f*fringe-0.30f*t*t;z=rad*std::sin(v)*1.12f*fringe;
 });
 // Scalloped evergreen pine bough tier (y in [0..1]).
 listPineSkirt=makeParamList(10,24,[](float u,float v,float&x,float&y,float&z){
  float t=u/PI;
  float r=std::pow(t,0.82f)*(1.0f+0.07f*std::cos(v*8.0f));
  float droop=0.05f*t*std::cos(v*8.0f);
  x=r*std::cos(v);y=1.0f-t+droop;z=r*std::sin(v);
 });
 // Pillowy rounded snow cap for pine boughs (y in [0..1]).
 listSnowCap=makeParamList(10,24,[](float u,float v,float&x,float&y,float&z){
  float t=u/PI;
  float r=std::sin(t*PI*0.52f)*(1.0f+0.05f*std::cos(v*8.0f));
  x=r*std::cos(v);y=std::cos(t*PI*0.5f)*0.95f+0.03f*t*std::cos(v*8.0f);z=r*std::sin(v);
 });
 // Curved quarter-cylinder shop awning (x in [-0.5..0.5], z in [0..1], y in [0..1]).
 {
  const int segs=10,cols=16;
  listAwning=glGenLists(1);glNewList(listAwning,GL_COMPILE);glBegin(GL_TRIANGLES);
  for(int j=0;j<segs;++j){
   float a0=PI*0.5f*float(j)/segs,a1=PI*0.5f*float(j+1)/segs;
   float z0=std::sin(a0),y0=std::cos(a0),z1=std::sin(a1),y1=std::cos(a1);
   for(int i=0;i<cols;++i){
    float x0=-0.5f+float(i)/cols,x1=-0.5f+float(i+1)/cols;
    float u0=float(i)/cols*2.0f,u1=float(i+1)/cols*2.0f;
    float v0=float(j)/segs,v1=float(j+1)/segs;
    glNormal3f(0,y0,z0);glTexCoord2f(u0,v0);glVertex3f(x0,y0,z0);
    glNormal3f(0,y1,z1);glTexCoord2f(u0,v1);glVertex3f(x0,y1,z1);
    glNormal3f(0,y1,z1);glTexCoord2f(u1,v1);glVertex3f(x1,y1,z1);
    glNormal3f(0,y0,z0);glTexCoord2f(u0,v0);glVertex3f(x0,y0,z0);
    glNormal3f(0,y1,z1);glTexCoord2f(u1,v1);glVertex3f(x1,y1,z1);
    glNormal3f(0,y0,z0);glTexCoord2f(u1,v0);glVertex3f(x1,y0,z0);
   }
  }
  glEnd();glEndList();
 }
 // Smooth torus in XZ plane for rolled collars, scarves, cuffs, wheels and glasses.
 {
  const int rings=12,sides=24;
  listTorus=glGenLists(1);glNewList(listTorus,GL_COMPILE);glBegin(GL_TRIANGLES);
  for(int j=0;j<rings;++j){
   float p0=2.0f*PI*j/rings,p1=2.0f*PI*(j+1)/rings;
   for(int i=0;i<sides;++i){
    float t0=2.0f*PI*i/sides,t1=2.0f*PI*(i+1)/sides;
    auto tv=[&](float ph,float th){
     float cp=std::cos(ph),sp=std::sin(ph),ct=std::cos(th),st=std::sin(th);
     float rr=1.0f+0.28f*cp;
     glNormal3f(cp*ct,sp,cp*st);glTexCoord2f(th/(2.0f*PI)*2.0f,ph/(2.0f*PI));glVertex3f(rr*ct,0.28f*sp,rr*st);
    };
    tv(p0,t0);tv(p1,t0);tv(p1,t1);tv(p0,t0);tv(p1,t1);tv(p0,t1);
   }
  }
  glEnd();glEndList();
 }
}

static void drawListScaled(GLuint list,float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float a){
 glColor4f(r,g,b,a);glPushMatrix();glTranslatef(x,y,z);glScalef(sx,sy,sz);glCallList(list);glPopMatrix();
}

static void softBall(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float a=1){
 if(listSphereHi){drawListScaled(listSphereHi,x,y,z,sx,sy,sz,r,g,b,a);return;}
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
static float lightsW[96*6]; // x,y,z,r,g,b per light (world)
static int lightCount=0;
static void addWorldLight(float x,float y,float z,float r,float g,float b){
 if(lightCount>=96)return;
 float*L=&lightsW[lightCount++*6];L[0]=x;L[1]=y;L[2]=z;L[3]=r;L[4]=g;L[5]=b;
}

static void pine(float x,float z,float s,float rot,bool roundType=false){
 float y=snowSurface(x,z);
 glPushMatrix();glTranslatef(x,y,z);glRotatef(rot*57.29578f,0,1,0);glScalef(s,s,s);
 glCallList(roundType?listRoundTree:listPineTree);
 glPopMatrix();
}
static void rock(float x,float z,float s){
 float y=snowSurface(x,z);
 useMatTex(texStone);
 drawListScaled(listPuffFoliage,x,y+.14f*s,z,.52f*s,.38f*s,.48f*s,.52f,.54f,.60f,TEX_A);
 useMatTex(0);
 drawListScaled(listPuffFoliage,x,y+.34f*s,z,.38f*s,.15f*s,.35f*s,.95f,.97f,1.0f);
}
static void bush(float x,float z,float s){
 float y=snowSurface(x,z);
 drawListScaled(listPuffFoliage,x,y+.26f*s,z,.56f*s,.44f*s,.54f*s,.20f,.34f,.31f);
 drawListScaled(listPuffFoliage,x-.28f*s,y+.22f*s,z+.14f*s,.38f*s,.34f*s,.38f*s,.22f,.38f,.34f);
 drawListScaled(listPuffFoliage,x+.26f*s,y+.23f*s,z-.10f*s,.36f*s,.32f*s,.36f*s,.19f,.33f,.30f);
 drawListScaled(listPuffFoliage,x,y+.54f*s,z,.46f*s,.16f*s,.44f*s,.95f,.97f,1.0f);
 drawListScaled(listSphereLo,x+.18f*s,y+.36f*s,z+.32f*s,.034f*s,.034f*s,.034f*s,.68f,.27f,.32f);
}
static void lamp(float x,float z){
 float y=snowSurface(x,z);
 glPushMatrix();glTranslatef(x,y,z);glCallList(listLamp);glPopMatrix();
 addWorldLight(x,y+3.2f,z,1.0f,.72f,.38f);
}
static void mailbox(float x,float z,float yaw){
 float y=snowSurface(x,z);
 glPushMatrix();glTranslatef(x,y,z);glRotatef(yaw*57.29578f,0,1,0);glCallList(listMailbox);glPopMatrix();
}
static void crate(float x,float z,float yaw,float s,float cr,float cg,float cb){
 float y=snowSurface(x,z);glPushMatrix();glTranslatef(x,y,z);glRotatef(yaw*57.29578f,0,1,0);
 useMatTex(texWood);
 cube(0,.32f*s,0,.64f*s,.64f*s,.64f*s,cr,cg,cb,TEX_A);
 cube(0,.32f*s,0,.67f*s,.09f*s,.67f*s,.92f,.84f,.62f,TEX_A);cube(0,.32f*s,0,.09f*s,.67f*s,.67f*s,.92f,.84f,.62f,TEX_A);
 useMatTex(0);
 cube(0,.66f*s,0,.62f*s,.06f*s,.62f*s,.95f,.97f,1.0f);glPopMatrix();
}
static void snowman(float x,float z){
 float y=snowSurface(x,z);
 glPushMatrix();glTranslatef(x,y,z);glCallList(listSnowman);glPopMatrix();
}
static void picketFence(float x0,float z0,float x1,float z1,float r,float g,float b){
 float dx=x1-x0,dz=z1-z0,len=std::sqrt(dx*dx+dz*dz);int n=std::max(2,int(len/.42f));
 glPushMatrix();glTranslatef(x0,0,z0);glRotatef(std::atan2(dx,dz)*57.29578f,0,1,0);
 useMatTex(texPaint);
 for(int k=0;k<=n;++k){float z=len*float(k)/float(n),h=.56f+.05f*std::sin(float(k)*1.7f);
  cube(0,h*.5f,z,.09f,h,.05f,r,g,b,TEX_A);cone(0,h,z,.055f,.12f,4,PI*.25f,r,g,b,.8f);}
 cube(0,.20f,len*.5f,.05f,.06f,len,r*.9f,g*.9f,b*.9f,TEX_A);cube(0,.42f,len*.5f,.05f,.06f,len,r*.9f,g*.9f,b*.9f,TEX_A);
 useMatTex(0);glPopMatrix();
}
// Extra carpentry for the detached houses (drawn in the house's own frame, +z = front):
// curtains + lintels, eave fascia with rafter tails, dormers, gable vents, porch rails + step,
// wreath, barrel, woodpile and a picket fence around the sides and back.
static void houseDetails(int i,const House&H,float W,float D,float B,float Ht,float top,float o,float rh,float E,float L,float al){
 const float fz=D*.5f;useMatTex(0);
 useMatTex(texPaint);
 for(int s=-1;s<=1;s+=2){
  float wx=s*W*.30f,wy=B+Ht*.58f;int pal=(i+s+2)%3;
  float cr=pal==0?.80f:(pal==1?.62f:.86f),cg=pal==0?.36f:(pal==1?.74f:.62f),cb=pal==0?.34f:(pal==1?.62f:.30f);
  cube(wx-.31f,wy+.02f,fz+.085f,.26f,.84f,.025f,cr,cg,cb,TEX_A);cube(wx+.31f,wy+.02f,fz+.085f,.26f,.84f,.025f,cr,cg,cb,TEX_A);
  cube(wx,wy+.50f,fz+.085f,.92f,.08f,.03f,cr*.8f,cg*.8f,cb*.8f,TEX_A);
  cube(wx,wy+.66f,fz+.06f,1.34f,.12f,.10f,.60f,.52f,.44f);
  cube(wx,wy+.745f,fz+.06f,1.40f,.05f,.12f,.97f,.98f,1.0f);
 }
 useMatTex(0);
 for(int s=-1;s<=1;s+=2){
  glPushMatrix();glTranslatef(0,top+rh*.5f,s*E*.5f);glRotatef(s*al,1,0,0);
  cube(0,0,s*(L*.5f-.03f),W+2*o+.04f,.26f,.09f,.34f,.25f,.20f);
  for(int k=-6;k<=6;++k)cube(float(k)*(W+2*o)/13.0f,-.13f,s*(L*.5f-.20f),.10f,.12f,.46f,.36f,.27f,.21f);
  glPopMatrix();
 }
 const int dn=(i==0)?2:((i==2||i==4)?1:0);
 for(int k=0;k<dn;++k){
  float dx=(dn==2)?(k?1.0f:-1.0f)*W*.25f:-W*.20f,zd=E*.50f,ys=top+rh*(1.0f-zd/E);
  glPushMatrix();glTranslatef(dx,ys,zd);
  useMatTex(texSiding);cube(0,.22f,0,1.25f,1.40f,1.05f,H.wall[0]*.96f,H.wall[1]*.96f,H.wall[2]*.96f,TEX_A);useMatTex(0);
  cube(0,.36f,.535f,.84f,.72f,.05f,.95f,.92f,.84f);cube(0,.36f,.56f,.64f,.54f,.03f,1.0f,.78f,.42f,.14f);
  cube(0,.36f,.585f,.05f,.56f,.02f,.94f,.90f,.84f);cube(0,.36f,.585f,.66f,.05f,.02f,.94f,.90f,.84f);
  {float cen[3]={0,.9f,0},a[3]={-.625f,.92f,.526f},b[3]={.625f,.92f,.526f},c[3]={0,1.326f,.526f};
   glColor3f(H.wall[0]*.96f,H.wall[1]*.96f,H.wall[2]*.96f);glBegin(GL_TRIANGLES);tri3(a,b,c,cen);glEnd();}
  for(int s=-1;s<=1;s+=2){
   glPushMatrix();glTranslatef(s*.344f,1.107f,0);glRotatef(-s*33.0f,0,0,1);
   useMatTex(texRoof);cube(0,.04f,0,.82f,.08f,1.30f,H.roof[0],H.roof[1],H.roof[2],TEX_A);useMatTex(0);
   snowOn(0,.075f,0,.38f,.14f,.62f);
   glPopMatrix();
  }
  glPopMatrix();
 }
 for(int s=-1;s<=1;s+=2){
  cube(s*(W*.5f+.03f),top+.62f,0,.04f,.62f,.62f,.94f,.90f,.84f);
  drawListScaled(listSphereLo,s*(W*.5f+.06f),top+.62f,0,.03f,.25f,.25f,1.0f,.78f,.42f,.14f);
 }
 for(int s=-1;s<=1;s+=2){
  cube(s*.82f,B+.52f,fz+.55f,.07f,.08f,.96f,.92f,.88f,.80f);cube(s*.82f,B+.28f,fz+.55f,.06f,.06f,.96f,.92f,.88f,.80f);
  for(int q=0;q<4;++q)cube(s*.82f,B+.40f,fz+.15f+float(q)*.28f,.04f,.30f,.04f,.92f,.88f,.80f);
 }
 cube(0,.02f,fz+1.62f,1.5f,.18f,.46f,.54f,.55f,.60f);snowOn(0,.10f,fz+1.62f,.72f,.10f,.22f);
 for(int k=0;k<12;++k){float a=float(k)*PI/6.0f;drawListScaled(listSphereLo,std::cos(a)*.17f,B+1.12f+std::sin(a)*.17f,fz+.09f,.055f,.055f,.04f,.13f,.40f,.22f);}
 cube(0,B+.93f,fz+.10f,.16f,.10f,.04f,.80f,.16f,.16f);
 prism(W*.5f-.45f,0.0f,fz+.75f,.27f,.62f,8,.50f,.34f,.22f);snowOn(W*.5f-.45f,.62f,fz+.75f,.25f,.08f,.25f);
 {useMatTex(texWood);float wx0=-(W*.5f+.75f),wz0=-D*.15f;
  for(int r=0;r<3;++r)for(int c=0;c<6-r;++c){float t=float((r*5+c*3)%4)*.03f;
   cube(wx0,.12f+float(r)*.17f,wz0+(float(c)-float(5-r)*.5f)*.18f,.62f,.16f,.16f,.50f+t,.34f+t,.22f,TEX_A);}
  useMatTex(0);snowOn(wx0,.50f,wz0,.34f,.12f,.55f);}
 const float fx=W*.5f+1.55f,fzb=-(D*.5f+1.2f),fzf=fz+1.4f;
 picketFence(-fx,fzf,-fx,fzb,.90f,.86f,.78f);picketFence(fx,fzf,fx,fzb,.90f,.86f,.78f);picketFence(-fx,fzb,fx,fzb,.90f,.86f,.78f);
}
static void drawHouse(int i){
 const House&H=houses[i];float y=snowSurface(H.x,H.z);
 glPushMatrix();glTranslatef(H.x,y,H.z);glRotatef(houseYaw(i)*57.29578f,0,1,0);
 const float W=H.w,D=H.d,B=.38f,Ht=H.h,top=B+Ht;
 useMatTex(texConcrete);
 cube(0,-.22f,0,W+.32f,1.2f,D+.32f,.52f,.53f,.58f,TEX_A);
 cube(0,.16f,D*.5f+.65f,2.1f,.36f,1.35f,.54f,.55f,.60f,TEX_A);
 useMatTex(texSiding);
 cube(0,B+Ht*.5f,0,W,Ht,D,H.wall[0],H.wall[1],H.wall[2],TEX_A);
 useMatTex(0);
 for(int edge=-1;edge<=1;edge+=2){
  cube(edge*(W*.5f-.08f),B+Ht*.5f,D*.5f+.05f,.22f,Ht+.04f,.12f,.94f,.90f,.82f);
  cube(edge*(W*.5f-.08f),B+Ht*.5f,-D*.5f-.05f,.22f,Ht+.04f,.12f,.94f,.90f,.82f);
 }
 cube(0,top-.04f,0,W+.18f,.14f,D+.18f,.94f,.90f,.82f);
 const float o=.62f,rh=1.65f,E=D*.5f+o,L=std::sqrt(E*E+rh*rh),al=std::atan2(rh,E)*57.29578f;
 {float cen[3]={0,top+.4f,0};glColor3f(H.wall[0]*.94f,H.wall[1]*.94f,H.wall[2]*.94f);glBegin(GL_TRIANGLES);
  for(int s=-1;s<=1;s+=2){float a[3]={s*W*.5f,top,D*.5f},b[3]={s*W*.5f,top,-D*.5f},c[3]={s*W*.5f,top+rh*(D*.5f/E),0};tri3(a,b,c,cen);}glEnd();}
 for(int s=-1;s<=1;s+=2){
  glPushMatrix();glTranslatef(0,top+rh*.5f,s*E*.5f);glRotatef(s*al,1,0,0);
  useMatTex(texRoof);
  cube(0,.08f,0,W+2*o,.16f,L,H.roof[0],H.roof[1],H.roof[2],TEX_A);
  useMatTex(0);
  snowOn(0,.07f,0,(W+2*o)*.5f-.05f,.26f,L*.5f-.04f);
  glPopMatrix();
 }
 drawListScaled(listCapsule,0,top+rh+.20f,0,(W+2*o)*.52f,.14f,.24f,.96f,.98f,1.0f);
 // Icicles along front eave.
 for(int k=-4;k<=4;++k)if(k%2==0)spike(k*(W*.11f),top-.06f,D*.5f+o-.06f,0,-1,0,.22f+.06f*float(std::abs(k)%2),.035f,.86f,.94f,1.0f);
 // Brick chimney + cozy smoke puffs.
 useMatTex(texBrick);
 cube(W*.26f,top+rh*.7f+.4f,-D*.12f,.62f,1.55f,.62f,.66f,.36f,.30f,TEX_A);
 useMatTex(0);
 cube(W*.26f,top+rh*.7f+1.20f,-D*.12f,.76f,.14f,.76f,.95f,.97f,1.0f);
 // The chimney smoke itself is animated in the frame render pass.
 // Front porch canopy + columns + paneled wood door + lantern.
 useMatTex(texWood);
 cube(0,B+.62f,D*.5f+.03f,1.02f,1.26f,.08f,.44f,.28f,.20f,TEX_A);
 prism(-.82f,B+.10f,D*.5f+.98f,.075f,1.55f,8,.92f,.88f,.80f);
 prism(.82f,B+.10f,D*.5f+.98f,.075f,1.55f,8,.92f,.88f,.80f);
 useMatTex(0);
 cube(0,B+1.70f,D*.5f+.60f,1.95f,.14f,1.15f,H.roof[0],H.roof[1],H.roof[2]);
 cube(0,B+1.82f,D*.5f+.60f,1.88f,.12f,1.08f,.95f,.97f,1.0f);
 drawListScaled(listSphereLo,.32f,B+.60f,D*.5f+.08f,.055f,.055f,.055f,.96f,.80f,.32f);
 cube(.64f,B+1.15f,D*.5f+.12f,.18f,.28f,.18f,1.0f,.78f,.38f,.12f);
 // Detailed glowing windows with shutters & flower boxes.
 for(int s=-1;s<=1;s+=2){
  float wx=s*W*.30f,wy=B+Ht*.58f;
  cube(wx,wy,D*.5f+.02f,1.14f,1.14f,.06f,.96f,.94f,.88f);
  cube(wx,wy,D*.5f+.05f,.94f,.94f,.04f,1.0f,.78f,.42f,.12f);
  cube(wx,wy,D*.5f+.08f,.07f,.96f,.03f,.94f,.90f,.84f);cube(wx,wy,D*.5f+.08f,.96f,.07f,.03f,.94f,.90f,.84f);
  cube(wx-.68f,wy,D*.5f+.04f,.22f,1.08f,.06f,H.roof[0]*.9f,H.roof[1]*.9f,H.roof[2]*.9f);
  cube(wx+.68f,wy,D*.5f+.04f,.22f,1.08f,.06f,H.roof[0]*.9f,H.roof[1]*.9f,H.roof[2]*.9f);
  cube(wx,wy-.64f,D*.5f+.14f,1.22f,.22f,.24f,.46f,.30f,.20f);
  cube(wx,wy-.50f,D*.5f+.14f,1.16f,.08f,.20f,.95f,.97f,1.0f);
  cube(s*W*.5f+s*.02f,wy,0,.05f,.92f,.92f,1.0f,.78f,.42f,.12f);
 }
 houseDetails(i,H,W,D,B,Ht,top,o,rh,E,L,al);
 glPopMatrix();
 float lx,lz;doorPos(i,1.6f,lx,lz);addWorldLight(lx,y+1.7f,lz,1.0f,.64f,.30f);
 // Two separate warm light sources sit just outside the front windows.
 float hyaw=houseYaw(i);
 for(int side=-1;side<=1;side+=2){
  float wx=H.x+std::cos(hyaw)*side*W*.30f+std::sin(hyaw)*(D*.5f+.12f);
  float wz=H.z-std::sin(hyaw)*side*W*.30f+std::cos(hyaw)*(D*.5f+.12f);
  addWorldLight(wx,y+.38f+Ht*.58f,wz,.88f,.52f,.28f);
 }
 float mx=H.x+std::sin(houseYaw(i))*(D*.5f+1.6f)+std::cos(houseYaw(i))*(W*.5f+.3f);
 float mz=H.z+std::cos(houseYaw(i))*(D*.5f+1.6f)-std::sin(houseYaw(i))*(W*.5f+.3f);
 mailbox(mx,mz,houseYaw(i));
}
static void drawApartment(const CityBlock&B){
 float y=snowSurface(B.x,B.z),W=B.w,D=B.d,H=B.h;
 useMatTex((B.b>.78f)?texPlaster:texBrick);
 cube(B.x,y+H*.5f,B.z,W,H,D,B.r*1.22f,B.g*1.20f,B.b*1.18f,TEX_A);
 useMatTex(texConcrete);
 cube(B.x,y+.24f,B.z,W+.40f,.48f,D+.40f,.44f,.45f,.48f,TEX_A);
 useMatTex(0);
 useMatTex(texPaint);
 for(int edge=-1;edge<=1;edge+=2)
  cube(B.x+edge*(W*.5f-.16f),y+H*.51f,B.z+D*.5f+.055f,.24f,H-.42f,.14f,.90f,.86f,.78f,TEX_A);
 useMatTex(0);
 for(int floor=0;floor<3;++floor){
  float wy=y+1.65f+floor*2.15f;
  cube(B.x,wy-.72f,B.z+D*.5f+.045f,W-.26f,.12f,.12f,.90f,.86f,.78f);
  for(int side=-1;side<=1;++side){
   float wx=B.x+side*W*.31f;
   useMatTex(texPaint);
   cube(wx,wy,B.z+D*.5f+.075f,1.46f,1.36f,.12f,.92f,.88f,.80f,TEX_A);
   useMatTex(0);
   cube(wx,wy,B.z+D*.5f+.15f,1.16f,1.06f,.045f,.98f,.78f,.46f,.14f);
   addWorldLight(wx,wy,B.z+D*.5f+.24f,.78f,.55f,.34f);
   useMatTex(texPaint);
   cube(wx,wy,B.z+D*.5f+.19f,.075f,1.08f,.035f,.28f,.25f,.22f,TEX_A);
   cube(wx,wy,B.z+D*.5f+.19f,1.18f,.075f,.035f,.28f,.25f,.22f,TEX_A);
   useMatTex(0);
   useMatTex(texConcrete);
   cube(wx,wy-.78f,B.z+D*.5f+.43f,1.58f,.13f,.82f,.48f,.46f,.42f,TEX_A);
   useMatTex(texMetal);
   for(int q=-1;q<=1;++q)cube(wx+q*.58f,wy-.39f,B.z+D*.5f+.79f,.055f,.65f,.055f,.22f,.24f,.26f,TEX_A);
   cube(wx,wy-.12f,B.z+D*.5f+.79f,1.24f,.065f,.065f,.22f,.24f,.26f,TEX_A);
   useMatTex(0);
  }
  for(int side=-1;side<=1;++side){
   float wz=B.z+side*D*.30f;
   cube(B.x+W*.5f+.075f,wy,wz,.12f,1.32f,1.42f,.90f,.86f,.78f);
   cube(B.x+W*.5f+.15f,wy,wz,.045f,1.02f,1.12f,.96f,.76f,.44f,.12f);
  }
 }
 useMatTex(texRoof);
 cube(B.x,y+H+.14f,B.z,W+.65f,.30f,D+.65f,.66f,.52f,.64f,TEX_A);
 useMatTex(texConcrete);
 cube(B.x,y+H+.46f,B.z+D*.5f+.24f,W+.50f,.34f,.14f,.60f,.58f,.57f,TEX_A);cube(B.x,y+H+.46f,B.z-D*.5f-.24f,W+.50f,.34f,.14f,.60f,.58f,.57f,TEX_A);
 cube(B.x+W*.5f+.24f,y+H+.46f,B.z,.14f,.34f,D+.50f,.60f,.58f,.57f,TEX_A);cube(B.x-W*.5f-.24f,y+H+.46f,B.z,.14f,.34f,D+.50f,.60f,.58f,.57f,TEX_A);
 useMatTex(0);
 snowOn(B.x,y+H+.285f,B.z,(W+.36f)*.5f,.34f,(D+.36f)*.5f);
 useMatTex(texBrick);
 cube(B.x-W*.25f,y+H+.80f,B.z-D*.15f,.90f,1.0f,.90f,.62f,.36f,.30f,TEX_A);
 useMatTex(0);
 cube(B.x-W*.25f,y+H+1.34f,B.z-D*.15f,1.02f,.12f,1.02f,.95f,.97f,1.0f);
 cube(B.x,y+1.05f,B.z+D*.5f+.10f,1.10f,2.1f,.12f,.36f,.24f,.18f);
 cube(B.x,y+2.25f,B.z+D*.5f+.42f,2.1f,.20f,.88f,.38f,.40f,.44f);
 cube(B.x,y+2.38f,B.z+D*.5f+.42f,1.98f,.08f,.78f,.95f,.97f,1.0f);
 cube(B.x-1.0f,y+2.05f,B.z+D*.5f+.22f,.16f,.34f,.10f,.98f,.76f,.38f,.08f);
 cube(B.x+1.0f,y+2.05f,B.z+D*.5f+.22f,.16f,.34f,.10f,.98f,.76f,.38f,.08f);
 // belt courses, cornice, corner quoins, window lintels
 useMatTex(texStone);
 for(int f=0;f<2;++f)cube(B.x,y+2.74f+float(f)*2.15f,B.z+D*.5f+.035f,W+.06f,.12f,.09f,.66f,.64f,.62f,TEX_A);
 cube(B.x,y+H-.12f,B.z,W+.34f,.24f,D+.34f,.58f,.56f,.55f,TEX_A);
 for(int k=0;y+.80f+float(k)*.92f<y+H-.5f;++k)for(int s=-1;s<=1;s+=2){
  float w=(k%2)?.46f:.30f;cube(B.x+s*(W*.5f-w*.5f+.01f),y+.80f+float(k)*.92f,B.z+D*.5f+.03f,w,.44f,.12f,.70f,.67f,.62f,TEX_A);}
 for(int f=0;f<3;++f)for(int side=-1;side<=1;++side)cube(B.x+side*W*.31f,y+1.65f+float(f)*2.15f+.80f,B.z+D*.5f+.09f,1.62f,.14f,.14f,.62f,.60f,.58f,TEX_A);
 useMatTex(0);
 // rooftop clutter: water tank on legs, A/C unit
 {float tx=B.x+W*.27f,tz=B.z+D*.12f,ty=y+H+.30f;
  for(int k=0;k<4;++k){float a=float(k)*PI*.5f+PI*.25f;cube(tx+std::cos(a)*.42f,ty+.28f,tz+std::sin(a)*.42f,.07f,.58f,.07f,.30f,.27f,.25f);}
  useMatTex(texWood);prism(tx,ty+.55f,tz,.58f,.95f,10,.52f,.38f,.28f);useMatTex(0);
  cone(tx,ty+1.50f,tz,.64f,.34f,10,0,.34f,.28f,.26f);
  cube(B.x+W*.12f,y+H+.55f,B.z-D*.28f,.90f,.50f,.62f,.62f,.66f,.70f);prism(B.x+W*.12f,y+H+.80f,B.z-D*.28f,.26f,.06f,10,.26f,.28f,.30f);}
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
 if(pActiveTexture){pActiveTexture(K_TEXTURE1);glBindTexture(GL_TEXTURE_2D,shopSignTexture);pActiveTexture(0x84C0);}
 else{glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,shopSignTexture);}
 glColor4f(1,1,1,TEX_A);
 glBegin(GL_QUADS);glNormal3f(0,0,1);
 glTexCoord2f(0,1);glVertex3f(x0,y0,z);glTexCoord2f(1,1);glVertex3f(x1,y0,z);
 glTexCoord2f(1,0);glVertex3f(x1,y1,z);glTexCoord2f(0,0);glVertex3f(x0,y1,z);
 glEnd();
 curMatTex=GLuint(-1);useMatTex(0);
 glPopAttrib();
}

static void drawShop(const CityBlock&B,int index){
 float y=snowSurface(B.x,B.z),W=B.w,D=B.d,H=B.h,fz=B.z+D*.5f;
 useMatTex(texSiding);
 cube(B.x,y+H*.5f,B.z,W,H,D,B.r*1.18f,B.g*1.16f,B.b*1.14f,TEX_A);
 useMatTex(texConcrete);
 cube(B.x,y+.36f,B.z,W+.28f,.72f,D+.28f,.48f,.47f,.46f,TEX_A);
 useMatTex(texRoof);
 cube(B.x,y+H+.14f,B.z,W+.52f,.28f,D+.52f,.70f,.46f,.46f,TEX_A);
 {// rear and side elevations: framed windows, sills, back door, drainpipe, vents and a chimney stack
  const float bz=B.z-D*.5f,wy=y+H*.62f;
  useMatTex(texPaint);
  for(int k=-1;k<=1;k+=2){
   cube(B.x+k*W*.27f,wy,bz-.04f,.95f,1.05f,.10f,.92f,.88f,.80f,TEX_A);
   cube(B.x+k*W*.27f,wy-.58f,bz-.10f,1.12f,.08f,.20f,.80f,.76f,.70f,TEX_A);
  }
  cube(B.x,y+1.05f,bz-.05f,.92f,2.0f,.10f,.34f,.25f,.19f,TEX_A);                 // back door
  cube(B.x,y+.12f,bz-.55f,1.5f,.14f,1.0f,.78f,.77f,.80f,TEX_A);                   // back step
  for(int sd=-1;sd<=1;sd+=2){
   const float sx=B.x+sd*(W*.5f);
   for(int k=-1;k<=1;k+=2){cube(sx+sd*.04f,wy,B.z+k*D*.24f,.10f,1.0f,.85f,.92f,.88f,.80f,TEX_A);}
  }
  useMatTex(0);
  for(int k=-1;k<=1;k+=2){cube(B.x+k*W*.27f,wy,bz-.09f,.78f,.88f,.04f,.88f,.80f,.55f,.22f);}
  for(int sd=-1;sd<=1;sd+=2)for(int k=-1;k<=1;k+=2)cube(B.x+sd*(W*.5f+.09f),wy,B.z+k*D*.24f,.04f,.84f,.68f,.88f,.80f,.55f,.22f);
  useMatTex(texMetal);
  cube(B.x+W*.5f-.25f,y+H*.5f,bz-.09f,.12f,H,.12f,.45f,.47f,.50f,TEX_A);          // drainpipe
  cube(B.x-W*.5f+.9f,y+H+.78f,B.z-D*.18f,.62f,.9f,.62f,.36f,.30f,.28f,TEX_A);     // chimney stack
  cube(B.x-W*.5f+.9f,y+H+1.28f,B.z-D*.18f,.78f,.12f,.78f,.30f,.26f,.25f,TEX_A);
  cube(B.x+W*.18f,y+H+.55f,B.z+D*.18f,.55f,.34f,.55f,.52f,.54f,.58f,TEX_A);       // roof vent unit
  useMatTex(0);
  snowOn(B.x-W*.5f+.9f,y+H+1.38f,B.z-D*.18f,.42f,.12f,.42f);
 }
 useMatTex(texStone);
 cube(B.x,y+H+.44f,B.z+D*.5f+.20f,W+.40f,.30f,.12f,.58f,.56f,.55f,TEX_A);cube(B.x,y+H+.44f,B.z-D*.5f-.20f,W+.40f,.30f,.12f,.58f,.56f,.55f,TEX_A);
 cube(B.x+W*.5f+.20f,y+H+.44f,B.z,.12f,.30f,D+.40f,.58f,.56f,.55f,TEX_A);cube(B.x-W*.5f-.20f,y+H+.44f,B.z,.12f,.30f,D+.40f,.58f,.56f,.55f,TEX_A);
 for(int k=0;y+.80f+float(k)*.92f<y+H-.4f;++k)for(int s=-1;s<=1;s+=2){
  float w=(k%2)?.44f:.28f;cube(B.x+s*(W*.5f-w*.5f+.02f),y+.80f+float(k)*.92f,fz+.03f,w,.44f,.12f,.70f,.67f,.62f,TEX_A);}
 useMatTex(texPaint);
 for(float dxp=-W*.5f+.25f;dxp<W*.5f-.1f;dxp+=.42f)cube(B.x+dxp,y+H-.10f,fz+.10f,.20f,.14f,.14f,.92f,.87f,.76f,TEX_A);
 useMatTex(0);
 snowOn(B.x,y+H+.275f,B.z,(W+.20f)*.5f,.30f,(D+.20f)*.5f);
 for(int edge=-1;edge<=1;edge+=2)
  cube(B.x+edge*(W*.5f-.06f),y+H*.5f,fz+.04f,.24f,H,.14f,.92f,.87f,.76f);
 // Large warm glowing display windows & timber storefront frame.
 useMatTex(texPaint);
 cube(B.x,y+1.38f,fz+.045f,W*.84f,1.98f,.12f,.30f,.22f,.17f,TEX_A);
 useMatTex(0);
 addWorldLight(B.x,y+1.55f,fz+.34f,1.0f,.66f,.34f);
 cube(B.x-.95f,y+1.38f,fz+.12f,1.34f,1.58f,.05f,1.0f,.84f,.52f,.16f);
 cube(B.x+.95f,y+1.38f,fz+.12f,1.34f,1.58f,.05f,1.0f,.84f,.52f,.16f);
 useMatTex(texPaint);
 cube(B.x,y+1.38f,fz+.16f,.16f,1.66f,.08f,.92f,.87f,.76f,TEX_A);
 useMatTex(0);
 // Curved striped fabric awning across the storefront.
 {
  float ar=(index==2)?.26f:((index==3)?.30f:((index==4)?.24f:((index==5)?.58f:.82f)));
  float ag=(index==2)?.54f:((index==3)?.58f:((index==4)?.58f:((index==5)?.28f:.40f)));
  float ab=(index==2)?.68f:((index==3)?.34f:((index==4)?.34f:((index==5)?.24f:.32f)));
  useMatTex(texAwning);
  glPushMatrix();glTranslatef(B.x,y+2.20f,fz+.06f);glScalef(W*.92f,.42f,.82f);
  glColor4f(ar,ag,ab,TEX_A);glCallList(listAwning);
  glPopMatrix();
  useMatTex(0);
 }
 // Storefront signboard & optional DZT1 texture.
 useMatTex(texWood);
 cube(B.x,y+H-.46f,fz+.18f,W*.96f,.56f,.24f,.44f,.26f,.18f,TEX_A);
 useMatTex(0);
 cube(B.x,y+H-.46f,fz+.32f,W*.74f,.56f,.04f,.97f,.88f,.70f);
 texturedFrontQuad(B.x-W*.36f,y+H-.74f,B.x+W*.36f,y+H-.18f,fz+.345f);
 // Paneled wood shop door + flanking warm hanging lanterns.
 useMatTex(texWood);
 cube(B.x-W*.36f,y+.76f,fz+.16f,.76f,1.50f,.16f,.40f,.26f,TEX_A);
 useMatTex(0);
 drawListScaled(listSphereLo,B.x-W*.36f+.24f,y+.74f,fz+.26f,.048f,.048f,.048f,.95f,.82f,.36f);
 for(int side=-1;side<=1;side+=2){
  float lx=B.x+side*(W*.46f);
  cube(lx,y+2.65f,fz+.18f,.06f,.06f,.26f,.18f,.20f,.22f);
  cube(lx,y+2.42f,fz+.28f,.18f,.28f,.18f,1.0f,.76f,.38f,.10f);
  addWorldLight(lx,y+2.42f,fz+.28f,.92f,.62f,.34f);
  cube(lx,y+2.58f,fz+.28f,.24f,.06f,.24f,.18f,.20f,.22f);
 }
 // Shop-specific sculpted rooftop emblems & exterior furniture/props.
 if(index==4){ // Cozy Neighborhood Cafe
  cube(B.x,y+H+1.05f,fz+.75f,1.50f,.90f,.18f,.34f,.22f,.15f);
  cube(B.x,y+H+1.05f,fz+.87f,1.12f,.52f,.04f,.95f,.86f,.68f);
  drawListScaled(listCapsule,B.x-.16f,y+H+1.06f,fz+.91f,.18f,.22f,.06f,.96f,.94f,.88f);
  for(int i=0;i<3;++i){
   float x=B.x-2.55f+i*2.55f;
   useMatTex(texWood);
   prism(x,y,fz+.82f,.075f,.76f,8,.34f,.22f,.14f,TEX_A);
   prism(x,y+.74f,fz+.82f,.55f,.08f,12,.72f,.50f,.30f,TEX_A);
   useMatTex(0);
   drawListScaled(listCapsule,x-.16f,y+.88f,fz+.82f,.09f,.09f,.09f,.95f,.92f,.86f);
   drawListScaled(listPuffFoliage,x+.95f,y+.55f,fz+.62f,.36f,.40f,.36f,.20f,.46f,.30f);
  }
 }else if(index==2){ // Fish & Gear Market
  cube(B.x,y+H+1.05f,fz+.75f,1.40f,.88f,.18f,.26f,.34f,.36f);
  drawListScaled(listCapsule,B.x-.10f,y+H+1.06f,fz+.88f,.38f,.17f,.07f,.68f,.84f,.88f);
  spike(B.x+.28f,y+H+1.06f,fz+.88f,1,0,0,.34f,.15f,.68f,.84f,.88f);
  for(int i=0;i<3;++i){
   float x=B.x-2.6f+i*2.6f;
   useMatTex(texWood);
   prism(x,y,fz+.75f,.34f,.72f,10,.52f,.35f,.22f,TEX_A);
   useMatTex(0);
   drawListScaled(listTorus,x,y+.20f,fz+.75f,.28f,.12f,.28f,.22f,.24f,.26f);
   drawListScaled(listTorus,x,y+.56f,fz+.75f,.28f,.12f,.28f,.22f,.24f,.26f);
  }
 }else if(index==3){ // Garden & Seed Nursery
  cube(B.x,y+H+1.05f,fz+.75f,1.40f,.88f,.18f,.32f,.44f,.26f);
  cube(B.x,y+H+1.05f,fz+.87f,1.02f,.50f,.04f,.82f,.88f,.66f);
  for(int i=0;i<3;++i){
   float x=B.x-2.6f+i*2.6f;
   prism(x,y,fz+.75f,.34f,.54f,10,.70f,.38f,.24f);
   drawListScaled(listPuffFoliage,x,y+.76f,fz+.75f,.42f,.42f,.42f,.20f,.48f,.28f);
   drawListScaled(listPuffFoliage,x,y+1.06f,fz+.75f,.32f,.14f,.32f,.95f,.97f,1.0f);
  }
 }else if(index==5){ // Pub
  cube(B.x,y+H+1.05f,fz+.75f,1.75f,.88f,.18f,.28f,.18f,.13f);
  cube(B.x,y+H+1.08f,fz+.87f,1.35f,.52f,.04f,.92f,.76f,.50f);
  for(int side=-1;side<=1;side+=2){
   prism(B.x+side*2.45f,y,fz+.58f,.09f,1.85f,8,.28f,.18f,.12f);
   drawListScaled(listSphereLo,B.x+side*2.45f,y+1.98f,fz+.58f,.30f,.26f,.30f,1.0f,.70f,.36f,.10f);
  }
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
static void drawInteriorShell(float br,float bg,float bb,float sr,float sg,float sb,float fr,float fg,float fb,float tr,float tg,float tb){
 const float h=3.55f;
 cube(0,h*.5f,-5.0f,12.0f,h,.22f,br,bg,bb);
 cube(-6,h*.5f,0,.22f,h,10.0f,sr,sg,sb);
 cube(6,h*.5f,0,.22f,h,10.0f,sr,sg,sb);
 cube(-3.65f,h*.5f,5.0f,4.7f,h,.22f,fr,fg,fb);
 cube(3.65f,h*.5f,5.0f,4.7f,h,.22f,fr,fg,fb);
 cube(0,3.40f,5.0f,2.55f,.30f,.24f,tr,tg,tb);
}
static DZ_NOINLINE void drawInteriorDoorJambs(float r,float g,float b){
 cube(-1.28f,1.72f,4.91f,.16f,3.45f,.30f,r,g,b);
 cube(1.28f,1.72f,4.91f,.16f,3.45f,.30f,r,g,b);
}
static void drawInteriorRoom(){
 const float wallH=3.55f;
 // Worn floor, dark skirting and plaster walls. The open front keeps the whole room readable.
 cube(0,-.16f,0,12.0f,.30f,10.0f,.34f,.32f,.31f);
 for(int i=-5;i<=5;++i)cube(float(i),.002f,0,.018f,.012f,9.7f,.48f,.45f,.42f);
 if(interiorKind==1){
  drawInteriorShell(.48f,.43f,.34f,.42f,.39f,.32f,.46f,.41f,.33f,.46f,.41f,.33f);
  drawInteriorDoorJambs(.25f,.22f,.18f);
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
  drawInteriorShell(.34f,.46f,.47f,.30f,.40f,.42f,.35f,.45f,.45f,.35f,.45f,.45f);drawInteriorDoorJambs(.24f,.22f,.18f);
  for(int k=0;k<3;++k){float y=.62f+k*.82f;cube(0,y,-4.62f,8.8f,.12f,.62f,.42f,.30f,.20f);for(int j=0;j<9;++j){float x=-3.9f+j*.97f;cube(x,y+.25f,-4.45f,.48f,.42f,.34f,(j%3==0)?.72f:.34f,(j%3==1)?.56f:.42f,(j%3==2)?.34f:.48f);cube(x,y+.48f,-4.44f,.38f,.035f,.35f,.88f,.78f,.59f);}}
  cube(-4.65f,1.05f,-.35f,1.65f,2.05f,6.4f,.26f,.34f,.36f);cube(-4.65f,2.10f,-.35f,1.72f,.12f,6.5f,.62f,.78f,.78f);for(int i=0;i<5;++i){float z=-2.7f+i*1.15f;facetedBall(-4.60f,1.52f,z,.48f,.20f,.25f,(i&1)?.58f:.43f,.62f,.66f);spike(-4.95f,1.52f,z,-1,0,0,.28f,.12f,.58f,.67f,.68f);}
  cube(0,.62f,.45f,7.4f,1.18f,2.5f,.43f,.28f,.18f);cube(0,1.24f,.45f,7.55f,.14f,2.65f,.65f,.48f,.30f);cube(1.65f,1.43f,.25f,.62f,.30f,.48f,.28f,.31f,.31f);cube(1.65f,1.61f,.20f,.40f,.08f,.30f,.78f,.83f,.78f);
  for(int i=0;i<4;++i){float x=-2.7f+i*1.65f;facetedBall(x,1.43f,.60f,.54f,.16f,.22f,.48f+.08f*(i%2),.62f,.66f);spike(x-.42f,1.43f,.60f,-1,0,0,.28f,.11f,.62f,.72f,.72f);}
  for(int i=0;i<5;++i){float z=-3.25f+i*1.18f;glPushMatrix();glTranslatef(5.52f,1.75f,z);glRotatef(-13,0,0,1);cube(0,0,0,.055f,2.45f,.055f,.38f,.27f,.17f);cube(-.04f,-.72f,.08f,.22f,.18f,.12f,.72f,.57f,.34f);glPopMatrix();}
  cube(-4.35f,.35f,2.55f,1,.68f,1,.48f,.35f,.22f);cube(-4.35f,.72f,2.55f,1.04f,.08f,1.04f,.72f,.55f,.34f);for(int i=0;i<3;++i)cube(2.8f+i*.85f,2.55f,-4.72f,.46f,.55f,.10f,.72f,.76f,.68f);
  for(int side=-1;side<=1;side+=2){cube(side*4.8f,3.05f,-.5f,.28f,.16f,.42f,.22f,.23f,.24f);facetedBall(side*4.8f,2.91f,-.5f,.18f,.12f,.18f,1,.72f,.42f);}
 }else if(interiorKind==5){
   // Garden, seed and hand-tool shop: green-painted timber and practical displays.
   drawInteriorShell(.39f,.48f,.34f,.34f,.43f,.32f,.38f,.46f,.33f,.38f,.46f,.33f);
   for(int row=0;row<3;++row){float y=.72f+row*.88f;cube(0,y,-4.62f,9.0f,.12f,.62f,.42f,.29f,.18f);for(int j=0;j<10;++j){float x=-4.05f+j*.90f;float cr=(j%3==0)?.78f:((j%3==1)?.48f:.72f);cube(x,y+.27f,-4.48f,.48f,.48f,.12f,cr,.57f,.32f);cube(x,y+.27f,-4.40f,.28f,.22f,.025f,.88f,.78f,.56f);}}
   cube(5.48f,2.0f,-.5f,.12f,2.45f,8.4f,.30f,.35f,.25f);
   for(int i=0;i<7;++i){float z=-3.45f+i*1.12f;glPushMatrix();glTranslatef(5.20f,1.65f,z);glRotatef(-12,0,0,1);cube(0,0,0,.075f,2.15f,.075f,.57f,.37f,.20f);if(i%3==0){cube(-.12f,-.78f,0,.42f,.24f,.12f,.65f,.68f,.65f);cube(-.27f,-.78f,0,.13f,.24f,.13f,.65f,.68f,.65f);}else if(i%3==1)cube(-.02f,.88f,0,.40f,.22f,.13f,.62f,.65f,.62f);else cube(-.18f,-.78f,0,.44f,.14f,.12f,.68f,.70f,.66f);glPopMatrix();}
   for(int i=0;i<4;++i){float x=-4.3f+i*1.05f;cube(x,.42f,2.65f,.78f,.78f,.72f,.32f,.42f,.30f);cube(x,.83f,2.65f,.82f,.08f,.76f,.58f,.65f,.44f);for(int k=0;k<3;++k)cube(x-.20f+k*.20f,1.02f,2.65f,.12f,.28f,.12f,.23f,.47f,.23f);}
   cube(-4.65f,1.10f,-.3f,1.5f,2.1f,6.6f,.32f,.40f,.29f);for(int i=0;i<5;++i){float z=-2.7f+i*1.15f;cube(-4.6f,1.35f,z,.72f,.60f,.70f,.47f,.32f,.20f);cube(-4.6f,1.68f,z,.76f,.08f,.74f,.64f,.48f,.29f);}
   cube(0,.62f,.45f,7.4f,1.18f,2.5f,.43f,.30f,.19f);cube(0,1.24f,.45f,7.55f,.14f,2.65f,.66f,.50f,.32f);for(int i=0;i<6;++i)cube(-2.2f+i*.88f,1.40f,.62f,.48f,.30f,.10f,.72f,.63f,.38f);
   cube(-3.8f,.38f,1.8f,.82f,.76f,.82f,.47f,.31f,.18f);cube(3.8f,.38f,1.8f,.82f,.76f,.82f,.47f,.31f,.18f);
 }else if(interiorKind==6){
  // Warm neighbourhood cafe: timber walls, espresso bar, pastry case and small tables.
  drawInteriorShell(.48f,.34f,.25f,.42f,.30f,.23f,.48f,.34f,.25f,.48f,.34f,.25f);
  cube(0,.62f,-2.55f,8.5f,1.18f,1.45f,.35f,.20f,.13f);cube(0,1.25f,-2.55f,8.65f,.15f,1.58f,.67f,.48f,.30f);cube(-2.6f,1.55f,-3.15f,1.25f,.48f,.72f,.24f,.27f,.27f);cube(-2.6f,1.82f,-3.15f,.84f,.10f,.50f,.47f,.50f,.48f);cube(-1.35f,1.48f,-3.0f,.62f,.35f,.55f,.32f,.34f,.32f);
  cube(2.35f,1.48f,-3.05f,2.25f,.78f,1.0f,.55f,.65f,.62f,.24f);cube(2.35f,1.08f,-3.05f,2.35f,.12f,1.08f,.35f,.23f,.16f);for(int i=0;i<4;++i)facetedBall(1.55f+i*.52f,1.48f,-3.05f,.20f,.15f,.20f,.78f,.48f,.27f);
  cube(0,2.55f,-4.78f,3.8f,1.25f,.10f,.16f,.17f,.15f);cube(0,2.55f,-4.70f,3.5f,1.0f,.035f,.31f,.25f,.18f);for(int i=-1;i<=1;++i)cube(i*.88f,2.58f,-4.66f,.035f,.62f,.018f,.88f,.77f,.60f);
  for(int side=-1;side<=1;side+=2){float x=side*3.65f;cube(x,.42f,1.1f,1.65f,.78f,1.65f,.37f,.23f,.15f);cube(x,.84f,1.1f,1.72f,.10f,1.72f,.65f,.45f,.28f);cube(x,1.25f,1.1f,.08f,.78f,.08f,.27f,.18f,.12f);facetedBall(x,1.70f,1.1f,.46f,.40f,.44f,.42f,.27f,.18f);}
  for(int i=0;i<3;++i){float x=-3.5f+i*3.5f;cube(x,.44f,2.95f,1.10f,.12f,1.10f,.53f,.34f,.22f);cube(x,.85f,2.95f,.10f,.78f,.10f,.30f,.20f,.13f);facetedBall(x,1.55f,2.95f,.34f,.32f,.34f,.48f,.30f,.20f);}
  for(int i=-1;i<=1;++i){cube(i*3.2f,3.05f,-.6f,.24f,.12f,.24f,.24f,.18f,.12f);facetedBall(i*3.2f,2.88f,-.6f,.22f,.18f,.22f,1,.70f,.40f);}
 }else if(interiorKind==7){
  // A separate neighbourhood pub: dark timber, warm lamps, a long bar and snug seating.
  drawInteriorShell(.30f,.22f,.18f,.27f,.19f,.16f,.30f,.22f,.18f,.30f,.22f,.18f);
  cube(0,.66f,-2.85f,9.0f,1.28f,1.35f,.28f,.16f,.11f);cube(0,1.34f,-2.85f,9.2f,.16f,1.52f,.48f,.31f,.18f);
  cube(0,2.55f,-4.76f,8.7f,1.20f,.12f,.20f,.13f,.10f);for(int i=0;i<8;++i){float x=-3.55f+i*1.02f;cube(x,2.55f,-4.62f,.34f,.62f,.16f,.43f,.27f,.15f);facetedBall(x,2.98f,-4.60f,.18f,.16f,.16f,(i%2)?.60f:.78f,.35f,.19f);}
  for(int i=-2;i<=2;++i){float x=i*1.55f;cube(x,.48f,.25f,.76f,.12f,.76f,.42f,.27f,.16f);cube(x,.90f,.25f,.10f,.78f,.10f,.27f,.18f,.12f);facetedBall(x,1.42f,.25f,.32f,.32f,.32f,.38f,.24f,.15f);}
  cube(-4.85f,1.75f,-.65f,.10f,2.8f,7.5f,.22f,.15f,.12f);for(int i=0;i<5;++i){float z=-3.0f+i*1.2f;cube(-4.65f,1.65f,z,.28f,.48f,.25f,.58f,.35f,.18f);}
  for(int side=-1;side<=1;side+=2){cube(side*4.9f,3.05f,-.5f,.24f,.12f,.24f,.25f,.17f,.11f);facetedBall(side*4.9f,2.86f,-.5f,.23f,.18f,.23f,1.0f,.60f,.30f);}
 }else if(interiorKind==3){
  // Roofless garage workshop with a clear central aisle.
  drawInteriorShell(.39f,.40f,.40f,.34f,.35f,.36f,.37f,.38f,.39f,.37f,.38f,.39f);
  drawInteriorDoorJambs(.24f,.25f,.26f);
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
  drawInteriorShell(.57f,.49f,.39f,.54f,.46f,.38f,.57f,.49f,.39f,.57f,.49f,.39f);
  drawInteriorDoorJambs(.34f,.28f,.22f);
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
 for(int i=0;i<5;++i){
  float x=-27.0f+i*3.4f,z=4.2f,y=snowSurface(x,z);
  glPushMatrix();glTranslatef(x,y,z);glCallList(listCar);glPopMatrix();
 }
}
// Concrete entry steps and small benches beside apartment entrances.
static void drawWasteProps(){
 // Public litter bins: battered dark metal bodies, open rims and snow-dusted lids.
 const float binPts[9][2]={{-22,7},{-10,9},{5,10},{20,8},{-29,-20},{-17,-22},{-3,-20},{12,-21},{28,-17}};
 for(int i=0;i<9;++i){float x=binPts[i][0],z=binPts[i][1],y=snowSurface(x,z);
  cube(x,y+.48f,z,.72f,.92f,.68f,.62f,.82f,.74f);
  cube(x,y+.96f,z,.82f,.12f,.76f,.95f,.97f,1.0f);
  cube(x,y+.99f,z-.02f,.42f,.035f,.12f,.45f,.62f,.56f);
  cube(x,y+.22f,z+.345f,.38f,.12f,.025f,.38f,.39f,.35f);
 }
 // Communal refuse area beside the apartment blocks: concrete pad, plank fence and ribbed wheeled dumpsters.
 for(int i=0;i<3;++i){float x=-8.0f+i*16.0f,z=-8.5f,y=snowSurface(x,z);
  useMatTex(texConcrete);
  cube(x,y+.09f,z,7.8f,.18f,5.2f,.90f,.91f,.95f,TEX_A);
  cube(x,y+.20f,z,7.9f,.05f,5.3f,.74f,.75f,.78f,TEX_A);
  // plank fence: three sides, posts every ~1.3m, top rail, snow on the rail
  useMatTex(texWood);
  for(int sd=-1;sd<=1;sd+=2)cube(x+sd*3.8f,y+.66f,z,.14f,1.3f,5.2f,.86f,.72f,.58f,TEX_A);
  cube(x,y+.9f,z-2.55f,7.8f,1.7f,.14f,.86f,.72f,.58f,TEX_A);
  useMatTex(texPaint);
  for(int k=0;k<=6;++k){float pz=z-2.55f+0.0f,px=x-3.8f+k*(7.6f/6.0f);cube(px,y+1.00f,pz+.05f,.22f,2.0f,.22f,.52f,.40f,.30f,TEX_A);}
  for(int k=0;k<=4;++k){float pz=z-2.4f+k*1.2f;for(int sd=-1;sd<=1;sd+=2)cube(x+sd*3.82f,y+.72f,pz,.22f,1.5f,.22f,.52f,.40f,.30f,TEX_A);}
  cube(x,y+1.78f,z-2.55f,7.9f,.12f,.30f,.50f,.38f,.28f,TEX_A);
  for(int sd=-1;sd<=1;sd+=2)cube(x+sd*3.82f,y+1.40f,z,.30f,.12f,5.3f,.50f,.38f,.28f,TEX_A);
  useMatTex(0);
  snowOn(x,y+1.88f,z-2.55f,3.9f,.16f,.30f);
  for(int d=0;d<2;++d){float bx=x-1.65f+d*3.25f;
   const float cr=d?.30f:.26f,cg=d?.52f:.58f,cb=d?.66f:.40f; // one blue, one green bin
   useMatTex(texMetal);
   cube(bx,y+.88f,z,2.40f,1.56f,2.15f,cr,cg,cb,TEX_A);                       // body
   cube(bx,y+.46f,z+.02f,2.46f,.92f,2.20f,cr*.62f,cg*.60f,cb*.58f,TEX_A);       // grimy lower band
   cube(bx,y+1.64f,z,2.50f,.10f,2.25f,cr*.55f,cg*.55f,cb*.55f,TEX_A);           // rolled top rim
   for(int rb=-4;rb<=4;++rb){cube(bx+rb*.26f,y+.88f,z+1.095f,.055f,1.44f,.04f,cr*1.18f,cg*1.18f,cb*1.18f,TEX_A);cube(bx+rb*.26f,y+.88f,z-1.095f,.055f,1.44f,.04f,cr*1.18f,cg*1.18f,cb*1.18f,TEX_A);}
   for(int sd=-1;sd<=1;sd+=2)for(int rb=-3;rb<=3;++rb)cube(bx+sd*1.215f,y+.88f,z+rb*.30f,.04f,1.44f,.055f,cr*1.15f,cg*1.15f,cb*1.15f,TEX_A);
   useMatTex(0);
   // black hinged lid, slightly ajar, with a snow cap and grab handle
   glPushMatrix();glTranslatef(bx,y+1.70f,z-1.05f);glRotatef(d?-7.0f:-13.0f,1,0,0);
   cube(0,.05f,1.08f,2.52f,.12f,2.22f,.15f,.16f,.18f);
   cube(0,.14f,1.08f,2.20f,.03f,1.90f,.20f,.21f,.24f);
   cube(0,.10f,2.14f,1.00f,.10f,.10f,.10f,.10f,.12f);
   glPopMatrix();
   snowOn(bx,y+1.86f+(d?0.0f:.10f),z+.05f,1.05f,.13f,.85f);
   // wheels, lid hinge, fork pockets and a stencilled label plate
   for(int sd=-1;sd<=1;sd+=2){drawListScaled(listTorus,bx+sd*1.0f,y+.16f,z-.85f,.20f,.20f,.20f,.10f,.10f,.11f);cube(bx+sd*1.0f,y+.16f,z-.85f,.10f,.10f,.14f,.34f,.34f,.36f);}
   cube(bx,y+.34f,z+1.12f,.8f,.12f,.04f,.08f,.08f,.09f);
   cube(bx,y+1.05f,z+1.115f,.70f,.38f,.03f,.88f,.88f,.80f);
   cube(bx,y+1.05f,z+1.13f,.50f,.07f,.02f,.15f,.16f,.18f);cube(bx,y+.95f,z+1.13f,.40f,.05f,.02f,.15f,.16f,.18f);
  }
  // Loose bags and flattened cardboard near the enclosure, never arranged too neatly.
  facetedBall(x-3.1f,y+.32f,z+2.0f,.38f,.32f,.34f,.74f,.60f,.78f);
  facetedBall(x+3.0f,y+.28f,z+1.8f,.32f,.28f,.30f,.86f,.76f,.62f);
  facetedBall(x-2.6f,y+.22f,z+2.3f,.26f,.22f,.24f,.28f,.30f,.32f);
  cube(x+2.7f,y+.10f,z+2.45f,.85f,.12f,.62f,.39f,.31f,.22f);
  cube(x+2.55f,y+.17f,z+2.40f,.62f,.08f,.50f,.46f,.36f,.25f);
 }
 // A few scraps caught along curbs and beside benches.
 for(int i=0;i<14;++i){float x=-30.0f+i*4.4f,z=(i%2)?12.0f:-25.0f,y=snowSurface(x,z);
  if(i%3==0)facetedBall(x,y+.07f,z,.12f,.07f,.10f,.80f,.74f,.84f);
  else cube(x,y+.045f,z,.22f,.07f,.16f,.82f,.76f,.66f);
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
 for(int i=0;i<7;++i){
  float x=-31.0f+i*3.0f,z=-23.0f,y=snowSurface(x,z);
  glPushMatrix();glTranslatef(x,y,z);glCallList(listBench);glPopMatrix();
 }
 for(int i=0;i<5;++i){
  float x=-30.0f+i*5.0f,z=-30.0f;
  lamp(x,z);
 }
 // Town plaza benches & cozy stone lantern monument.
 {
  float py=snowSurface(PLAZA_X,PLAZA_Z-3.8f);
  useMatTex(texStone);
  prism(PLAZA_X,py,PLAZA_Z-3.8f,.62f,.36f,8,.62f,.62f,.66f,TEX_A);
  prism(PLAZA_X,py+.36f,PLAZA_Z-3.8f,.24f,1.45f,8,.68f,.68f,.72f,TEX_A);
  useMatTex(0);
  cube(PLAZA_X,py+1.98f,PLAZA_Z-3.8f,.52f,.42f,.52f,1.0f,.82f,.44f,.10f);
  cone(PLAZA_X,py+2.20f,PLAZA_Z-3.8f,.46f,.36f,4,PI*.25f,.34f,.36f,.42f,.6f);
  drawListScaled(listPuffFoliage,PLAZA_X,py+2.48f,PLAZA_Z-3.8f,.32f,.10f,.32f,.95f,.97f,1.0f);
  addWorldLight(PLAZA_X,py+2.0f,PLAZA_Z-3.8f,1.0f,.76f,.40f);
  for(int s=-1;s<=1;s+=2){
   float bx=PLAZA_X+s*4.2f,bz=PLAZA_Z,by=snowSurface(bx,bz);
   glPushMatrix();glTranslatef(bx,by,bz);glRotatef(float(s)*-90.0f,0,1,0);glCallList(listBench);glPopMatrix();
  }
 }
}
static void drawLake(){
 const float cx=29.0f,cz=-32.0f,rx=8.2f,rz=6.4f,y=.34f;
 glColor3f(.28f,.56f,.72f);glBegin(GL_TRIANGLE_FAN);glNormal3f(0,1,0);glVertex3f(cx,y,cz);
 for(int i=0;i<=48;++i){float a=2*PI*i/48.0f,w=1.0f+.055f*std::sin(a*5.0f)+.035f*std::cos(a*3.0f);
  glVertex3f(cx+std::cos(a)*rx*w,y+.025f*std::sin(a*4.0f),cz+std::sin(a)*rz*w);}
 glEnd();
 glColor3f(.62f,.82f,.90f);glBegin(GL_TRIANGLE_FAN);glNormal3f(0,1,0);glVertex3f(cx-.8f,y+.035f,cz+.2f);
 for(int i=0;i<=32;++i){float a=2*PI*i/32.0f;glVertex3f(cx-.8f+std::cos(a)*4.2f,y+.04f,cz+.2f+std::sin(a)*2.6f);}glEnd();
 // Wooden fishing pier on the west shore.
 useMatTex(texWood);
 cube(cx-rx*.76f,y+.22f,cz,3.2f,.12f,1.65f,.52f,.35f,.22f,TEX_A);
 for(int px0=-1;px0<=1;px0+=2)for(int pz0=-1;pz0<=1;pz0+=2)
  prism(cx-rx*.76f+px0*1.3f,y-.3f,cz+pz0*.70f,.08f,.88f,8,.38f,.25f,.16f,TEX_A);
 useMatTex(0);
 cube(cx-rx*.76f-1.3f,y+.72f,cz-.70f,.18f,.24f,.18f,1.0f,.78f,.38f,.12f);
 for(int i=0;i<18;++i){float a=2*PI*i/18.0f,x=cx+std::cos(a)*rx*1.04f,z=cz+std::sin(a)*rz*1.04f,gy=snowSurface(x,z);
  if(i%2==0)rock(x,z,.68f);else bush(x,z,.68f);}
 for(int i=0;i<7;++i){float a=.25f+i*.72f,x=cx+std::cos(a)*7.0f,z=cz+std::sin(a)*5.3f,gy=snowSurface(x,z);
  for(int k=0;k<3;++k)spike(x+(k-1)*.12f,gy,z,0,1,0,.48f+float(k%2)*.22f,.035f,.46f,.52f,.36f);}
}
static void drawNoticeBoard(){
 float x=-6.2f,z=-4.2f,y=snowSurface(x,z);
 useMatTex(texWood);
 cube(x,y+1.15f,z,2.30f,1.85f,.20f,.38f,.25f,.17f,TEX_A);
 cube(x-.84f,y+.45f,z,.18f,.92f,.20f,.32f,.21f,.14f,TEX_A);
 cube(x+.84f,y+.45f,z,.18f,.92f,.20f,.32f,.21f,.14f,TEX_A);
 useMatTex(texRoof);
 cube(x,y+2.18f,z,2.65f,.22f,.42f,.62f,.26f,.22f,TEX_A);
 useMatTex(0);
 cube(x,y+2.34f,z,2.52f,.12f,.38f,.95f,.97f,1.0f);
 cube(x,y+1.18f,z+.13f,1.98f,1.50f,.045f,.52f,.38f,.25f);
 for(int i=0;i<3;++i){
  float xx=x-.62f+i*.62f;
  cube(xx,y+1.26f,z+.17f,.50f,.94f,.025f,(i==0)?.96f:.92f,(i==1)?.90f:.94f,.78f);
  drawListScaled(listSphereLo,xx,y+1.66f,z+.195f,.038f,.038f,.025f,(i==0)?.86f:.24f,(i==1)?.64f:.32f,.24f);
  for(int ln=0;ln<3;++ln)cube(xx,y+1.42f-ln*.18f,z+.19f,.34f,.03f,.015f,.42f,.36f,.30f);
 }
}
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
 curMatTex=GLuint(-1);
 listWorld=glGenLists(1);glNewList(listWorld,GL_COMPILE);
 for(int i=0;i<NH;++i)drawHouse(i);
 for(int i=0;i<NAPART;++i)drawApartment(apartments[i]);
 for(int i=0;i<NSHOP;++i)drawShop(shops[i],i);
 drawGarageRow();drawStreetProps();drawWasteProps();drawApartmentEntries();drawPark();drawNoticeBoard();drawLake();
 // Irregular foreground dressing around the spawn plaza, away from the packed-snow route.
  pine(-7.3f,-7.8f,1.18f,.35f);pine(7.6f,-10.8f,1.24f,1.1f,true);
  rock(-5.8f,-8.8f,.92f);bush(5.6f,-6.6f,1.12f);bush(-8.6f,-3.4f,.98f);
  crate(-3.6f,-13.1f,.35f,.86f,.62f,.44f,.29f);crate(3.2f,-14.2f,-.25f,.76f,.72f,.52f,.34f);
  for(int i=0;i<NLAMP;++i)lamp(lampPts[i][0],lampPts[i][1]);
 for(int ti=0;ti<treeCount;++ti){const TreeInfo&t=trees[ti];pine(t.x,t.z,t.s,rnd()*6.0f,(ti%3)==0);}
 snowman(6.2f,-3.0f);
 crate(-3.6f,-23.3f,.3f,1.0f,.62f,.45f,.30f);crate(-2.7f,-23.6f,-.2f,.8f,.70f,.52f,.34f);crate(-3.1f,-23.1f,.5f,.6f,.55f,.40f,.28f);
 crate(3.6f,-23.4f,.1f,.9f,.62f,.45f,.30f);
 for(int i=0;i<105;++i){float x=rr(-52,52),z=rr(-52,52);if(blocked(x,z,.7f))continue;if(rnd()<.24f)rock(x,z,rr(.6f,1.5f));else bush(x,z,rr(.7f,1.3f));}
 useMatTex(0);
 glEndList();
 curMatTex=GLuint(-1);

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
  float ao=std::clamp(lap*1.1f,-.03f,.09f);
  float edgeNoise=.10f*std::sin(x*.73f+z*.41f)*std::sin(z*.57f-x*.29f);float pd=pathDist(x,z);float pm=1.0f-sstep(1.28f+edgeNoise,2.75f+edgeNoise,pd);
  float rd=1.0f-sstep(3.0f,4.8f,roadDist(x,z));
  float blob=0;
  for(int ti=0;ti<treeCount;++ti){const TreeInfo&t=trees[ti];float dx=x-t.x,dz=z-t.z,d=std::sqrt(dx*dx+dz*dz);blob=std::max(blob,1.0f-sstep(.5f*t.s,1.9f*t.s,d));}
  for(int i=0;i<NH;++i){float dx=x-houses[i].x,dz=z-houses[i].z;float d=std::sqrt(dx*dx+dz*dz);blob=std::max(blob,.9f*(1.0f-sstep(houses[i].w*.5f,houses[i].w*.5f+2.2f,d)));}
  float dark=std::clamp(ao+blob*.20f,0.0f,.40f);
  float r=.865f,g=.902f,b=.961f;
  r=r+(.78f-r)*pm;g=g+(.835f-g)*pm;b=b+(.925f-b)*pm;                 // broad, softly irregular packed-snow footpaths
  r=r+(.84f-r)*rd*.85f;g=g+(.86f-g)*rd*.85f;b=b+(.93f-b)*rd*.85f;                 // broad, cold asphalt under thin snow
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
struct TownNPC{int species;float x,z,homeX,homeZ,yaw,targetX,targetZ,wait,phase,idle;int schedulePeriod,routeStage;bool focused;};
static TownNPC townNPCs[]={
 {SPECIES_RACCOON,-32.0f,15.0f,-32.0f,15.0f,0,0,0,1.2f,0,0,-1,0,false},
 {SPECIES_SQUIRREL,-20.0f,16.0f,-20.0f,16.0f,1,0,0,2.4f,1,0,-1,0,false},
 {SPECIES_DOG,-10.0f,16.0f,-10.0f,16.0f,2,0,0,3.1f,2,0,-1,0,false},
 {SPECIES_CAT,0.0f,15.0f,0.0f,15.0f,3,0,0,1.8f,3,0,-1,0,false},
 {SPECIES_BEAR,10.0f,15.0f,10.0f,15.0f,.5f,0,0,2.7f,4,0,-1,0,false},
 {SPECIES_BUNNY,20.0f,15.0f,20.0f,15.0f,1.5f,0,0,3.6f,5,0,-1,0,false},
 {SPECIES_RACCOON,29.0f,14.0f,29.0f,14.0f,2.5f,0,0,1.4f,6,0,-1,0,false},
 {SPECIES_DOG,-36.0f,30.0f,-36.0f,30.0f,-.5f,0,0,2.1f,7,0,-1,0,false},
 {SPECIES_SQUIRREL,-12.0f,29.0f,-12.0f,29.0f,1.2f,0,0,3.0f,8,0,-1,0,false},
 {SPECIES_CAT,2.0f,29.0f,2.0f,29.0f,-1.0f,0,0,2.0f,9,0,-1,0,false},
 {SPECIES_BEAR,22.0f,12.0f,22.0f,12.0f,2.2f,0,0,3.4f,10,0,-1,0,false},
 {SPECIES_BUNNY,34.0f,12.0f,34.0f,12.0f,-.7f,0,0,1.6f,11,0,-1,0,false}
};
static constexpr int TOWN_NPC_COUNT=int(sizeof(townNPCs)/sizeof(townNPCs[0]));
static int nearbyNPCIndex(){if(interiorActive)return -1;int best=-1;float bd=2.35f;for(int i=0;i<TOWN_NPC_COUNT;++i){const TownNPC&n=townNPCs[i];float dx=n.x-px,dz=n.z-pz,d=std::sqrt(dx*dx+dz*dz);if(d<bd){bd=d;best=i;}}return best;}
static bool beginTalkWithNearbyNPC(){int i=nearbyNPCIndex();if(i<0)return false;conversationNPC=i;conversationActive=true;conversationChoice=0;conversationReply=-1;conversationTime=0;conversationAnim=0;moveVX=moveVZ=0;walkWeight=runWeight=0;return true;}
static void chooseConversationReply(){if(!conversationActive||conversationNPC<0)return;conversationReply=conversationChoice;if(conversationChoice==2){townNPCs[conversationNPC].wait=0.0f;conversationActive=false;return;}conversationChoice=(conversationChoice+1)%3;}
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
  float speed=n.focused?.66f:.42f;float step=std::min(d,speed*dt);n.x+=dx/d*step;n.z+=dz/d*step;n.yaw=std::atan2(-dx,-dz);n.phase+=dt*5.2f;
 }
}
static int playerSpecies=SPECIES_CAT;
struct OutfitColors{float jr,jg,jb,pr,pg,pb,sr,sg,sb;};
static const OutfitColors npcOutfits[6]={
 {.80f,.28f,.28f, .22f,.28f,.38f, .28f,.18f,.14f}, // Cozy berry-red knit
 {.34f,.58f,.36f, .30f,.26f,.20f, .22f,.17f,.13f}, // Sage Nordic knit
 {.88f,.64f,.24f, .24f,.25f,.30f, .24f,.17f,.13f}, // Mustard cardigan
 {.28f,.62f,.72f, .20f,.26f,.36f, .22f,.17f,.14f}, // Sky-teal sweater
 {.62f,.38f,.68f, .24f,.22f,.32f, .22f,.16f,.15f}, // Plum argyle knit
 {.86f,.78f,.64f, .34f,.26f,.22f, .26f,.18f,.14f}  // Cream winter knit
};
static float JACKET_R=.80f,JACKET_G=.28f,JACKET_B=.28f;
static float PANTS_R=.22f,PANTS_G=.28f,PANTS_B=.38f;
static float SHOE_R=.28f,SHOE_G=.18f,SHOE_B=.14f;
static int outfitStyle=0;
static const char* outfitNames[4]={"BERRY KNIT","SAGE WORKER","SKY PARKA","CREAM SWEATER"};
static void setOutfit(int style){
 outfitStyle=std::clamp(style,0,3);
 static const int map[4]={0,1,3,5};
 const OutfitColors&c=npcOutfits[map[outfitStyle]];
 JACKET_R=c.jr;JACKET_G=c.jg;JACKET_B=c.jb;
 PANTS_R=c.pr;PANTS_G=c.pg;PANTS_B=c.pb;
 SHOE_R=c.sr;SHOE_G=c.sg;SHOE_B=c.sb;
}
// ---- GPU shell fur ----------------------------------------------------------------------
// Fur is drawn as stacked copies of the real body mesh, pushed outwards by the vertex shader and
// cut into strands by the fragment shader. Only active while the main lit shader is bound.
static bool furShellsReady=false;
static GLint furLocShell=-1,furLocLen=-1,furLocMask=-1,furLocSc=-1,furLocSeed=-1;
static float characterFurScale=1.0f;
static void drawFurShells(GLuint list,float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float len,float mask,float seed,int shells);
static inline float furUnder(bool hiDetail){return(hiDetail&&furShellsReady&&!renderingShadowPass)?.70f:1.0f;}
static void rigLimb(float x,float y,float z,float upper,float lower,float swing,float r,float g,float b,bool arm,bool hiDetail,const OutfitColors&oc){
 GLuint sph=hiDetail?listSphereHi:listSphereLo;
 glPushMatrix();glTranslatef(x,y,z);glRotatef(swing*57.29578f,1,0,0);
 float cr=arm?oc.jr:oc.pr,cg=arm?oc.jg:oc.pg,cb=arm?oc.jb:oc.pb;
 useMatTex(arm?texKnit:0);
 drawListScaled(listCapsule,0,-upper*.44f,0,arm?.108f:.120f,upper*.60f,arm?.112f:.125f,cr,cg,cb,arm?TEX_A:1.0f);
 glTranslatef(0,-upper*.86f,0);glRotatef(-swing*.16f*57.29578f,1,0,0);
 drawListScaled(listCapsule,0,-lower*.38f,arm?-.006f:-.018f,arm?.100f:.116f,lower*.48f,arm?.104f:.125f,cr*.96f,cg*.96f,cb*.96f,arm?TEX_A:1.0f);
 useMatTex(0);
 if(arm){
  if(hiDetail)drawListScaled(listTorus,0,-lower*.72f,-.006f,.096f,.065f,.096f,.94f,.89f,.78f);
  {const float uc=furUnder(hiDetail);
   drawListScaled(sph,0,-lower*.84f,-.014f,.094f,.086f,.095f,r*uc,g*uc,b*uc,.965f);
   if(hiDetail)drawFurShells(sph,0,-lower*.84f,-.014f,.094f,.086f,.095f,r,g,b,.016f,0.0f,2.0f+(arm?1.0f:0.0f)*4.0f,10);}
 }else{
  drawListScaled(listCapsule,0,-lower*.78f,-.055f,.137f,.090f,.190f,oc.sr,oc.sg,oc.sb);
  drawListScaled(listCapsule,0,-.86f*lower,-.070f,.139f,.028f,.194f,.13f,.11f,.105f);
 }
 glPopMatrix();
}
static void drawOutfitTorso(float ts,bool hiDetail,const OutfitColors&oc){
 GLuint sph=hiDetail?listSphereHi:listSphereLo;
 useMatTex(texKnit);
 drawListScaled(listAcCoat,0,.36f,-.004f,.435f*ts,.745f*ts,.345f*ts,oc.jr,oc.jg,oc.jb,TEX_A);
 useMatTex(0);
 drawListScaled(listTorus,0,1.025f*ts,-.006f,.255f*ts,.070f*ts,.205f*ts,.94f,.89f,.79f);
 if(hiDetail){
  drawListScaled(listCapsule,0,.735f*ts,-.309f*ts,.014f,.19f*ts,.012f,oc.jr*.76f,oc.jg*.76f,oc.jb*.76f);
  for(int k=0;k<2;++k)drawListScaled(sph,0,(.72f+k*.17f)*ts,-.324f*ts,.018f,.018f,.012f,.91f,.76f,.51f);
  for(int side=-1;side<=1;side+=2)
   drawListScaled(listCapsule,side*.255f*ts,.70f*ts,-.258f*ts,.073f,.070f,.030f,oc.jr*.88f,oc.jg*.88f,oc.jb*.88f);
 }
}
static DZ_NOINLINE void drawBackpackMesh(bool hiDetail){
 useMatTex(texWood);
 drawListScaled(listCapsule,0,0,0,.30f,.36f,.14f,.48f,.30f,.19f,TEX_A);
 drawListScaled(listCapsule,0,.21f,-.02f,.29f,.10f,.15f,.38f,.23f,.14f,TEX_A);
 useMatTex(0);
 if(hiDetail){
  drawListScaled(listCapsule,0,-.09f,-.14f,.22f,.17f,.045f,.58f,.38f,.24f);
  drawListScaled(listSphereHi,0,.09f,-.16f,.038f,.038f,.022f,.92f,.80f,.46f);
  for(int strap=-1;strap<=1;strap+=2)
   drawListScaled(listCapsule,strap*.22f,.06f,.14f,.040f,.28f,.040f,.34f,.21f,.14f);
 }
}
static DZ_NOINLINE void drawCharacterPaw(float r,float g,float b,bool hiDetail){
 GLuint sph=hiDetail?listSphereHi:listSphereLo;
 {const float uc=furUnder(hiDetail);
  drawListScaled(sph,0,-.035f,-.010f,.096f,.085f,.092f,r*.97f*uc,g*.97f*uc,b*.97f*uc,.965f);
  if(hiDetail)drawFurShells(sph,0,-.035f,-.010f,.096f,.085f,.092f,r*.97f,g*.97f,b*.97f,.016f,0.0f,6.5f,10);}
 if(hiDetail)drawListScaled(sph,0,-.052f,-.055f,.046f,.040f,.040f,r*1.04f,g*1.04f,b*1.04f);
}
static void drawAcEyes(float eyeX,float eyeY,float eyeZ,float eyeOpen,bool hiDetail){
 GLuint sph=hiDetail?listSphereHi:listSphereLo;
 for(int side=-1;side<=1;side+=2){
  const float ex=side*eyeX*1.06f,ey=eyeY+.012f;
  drawListScaled(sph,ex,ey,eyeZ,.066f,.098f*eyeOpen,.030f,.10f,.07f,.07f,.951f);
  drawListScaled(sph,ex,ey-.004f,eyeZ-.012f,.056f,.086f*eyeOpen,.026f,.17f,.10f,.08f,.951f);
  if(eyeOpen>.4f){
   drawListScaled(sph,ex,ey-.030f,eyeZ-.022f,.044f,.040f,.014f,.40f,.23f,.14f,.951f);
   drawListScaled(sph,ex,ey-.046f,eyeZ-.026f,.030f,.020f,.010f,.66f,.40f,.22f,.951f); // warm lower iris glow
   drawListScaled(sph,ex-.017f*side,ey+.034f,eyeZ-.034f,.022f,.028f,.012f,1.0f,1.0f,.96f,.954f);
   if(hiDetail)drawListScaled(sph,ex+.019f*side,ey-.026f,eyeZ-.033f,.010f,.012f,.008f,.95f,.96f,1.0f,.954f);
  }
 }
}
static void drawRigCharacter(int species,float x,float z,float yaw,float wp,float rp,float walkW,float runW,int idleKind,float idleT,float bagPose=0.0f,float rummageT=0.0f,bool hiDetail=true,int outfitId=-1){
 const float previousFurScale=characterFurScale;
 const float charDX=x-camX,charDZ=z-camZ,charDist2=charDX*charDX+charDZ*charDZ;
 characterFurScale=hiDetail?(charDist2<64.0f?1.0f:(charDist2<225.0f?0.72f:0.52f)):0.0f;
 GLuint sph=hiDetail?listSphereHi:listSphereLo;
 const OutfitColors oc=(outfitId<0)?OutfitColors{JACKET_R,JACKET_G,JACKET_B,PANTS_R,PANTS_G,PANTS_B,SHOE_R,SHOE_G,SHOE_B}:npcOutfits[outfitId%6];
 const float w=std::clamp(walkW,0.0f,1.0f),run=std::clamp(runW,0.0f,1.0f),idle=std::clamp(1.0f-w-run,0.0f,1.0f);
 const float walkS=std::sin(wp),runS=std::sin(rp);
 const float bounce=(.5f-.5f*std::cos(wp*2.0f))*.012f*w+(.5f-.5f*std::cos(rp*2.0f))*.022f*run;
 const float bodyPitch=1.0f*w+4.0f*run+std::sin(rp)*.5f*run;
 const float bodySway=std::sin(wp*2.0f)*.38f*w+std::sin(rp*2.0f)*.72f*run+(idleKind==2?std::sin(idleT*1.55f)*1.1f*idle:0.0f);
 const float idleLook=idleKind==1?std::sin(idleT*1.25f)*6.0f*idle:0.0f;
 const float idleNod=idleKind==3?std::sin(idleT*2.2f)*1.7f*idle:0.0f;
 const float breath=std::sin(gTime*1.8f+species*.9f)*.010f*idle;
 const float blinkPhase=std::fmod(gTime*0.26f+species*.37f+std::fabs(x)*.11f,1.0f);
 const float eyeOpen=(blinkPhase>0.965f)?0.12f:1.0f;
 const bool bear=species==SPECIES_BEAR,bunny=species==SPECIES_BUNNY;
 const bool raccoon=species==SPECIES_RACCOON,squirrel=species==SPECIES_SQUIRREL,dog=species==SPECIES_DOG;
 const bool cat=species==SPECIES_CAT;
 const float furR=bear?.66f:(bunny?.93f:(raccoon?.64f:(squirrel?.82f:(dog?.88f:.90f))));
 const float furG=bear?.44f:(bunny?.86f:(raccoon?.54f:(squirrel?.46f:(dog?.68f:.64f))));
 const float furB=bear?.28f:(bunny?.80f:(raccoon?.44f:(squirrel?.24f:(dog?.38f:.40f))));
 const float headR=furR*1.025f,headG=furG*1.025f,headB=furB*1.025f;
 const float ts=bear?1.06f:(bunny?.99f:1.0f);
 const float hx=bear?.515f:(bunny?.475f:(dog?.505f:(cat?.475f:.495f)));
 const float hy=bear?.485f:(bunny?.475f:(dog?.465f:(cat?.510f:.475f)));
 const float hz=bear?.425f:(dog?.475f:(cat?.405f:.435f));
 const GLuint headMesh=cat?listCatHead:(bear?listBearHead:(dog?listDogHead:(raccoon?listRaccoonHead:(squirrel?listSquirrelHead:listBunnyHead))));
 glPushMatrix();glTranslatef(x,interiorActive?.065f:terrainHeight(x,z)+.065f,z);glRotatef(yaw*180.0f/PI,0,1,0);
 glPushMatrix();glTranslatef(0,bounce+breath,0);glRotatef(-bodyPitch,1,0,0);glRotatef(bodySway,0,0,1);
 drawOutfitTorso(ts,hiDetail,oc);
 const float uc=furUnder(hiDetail);
 drawListScaled(sph,0,1.055f*ts,-.012f,.205f*ts,.155f*ts,.180f*ts,furR*uc,furG*uc,furB*uc,.965f);
 if(hiDetail)drawFurShells(sph,0,1.055f*ts,-.012f,.205f*ts,.155f*ts,.180f*ts,furR,furG,furB,.026f,0.0f,1.3f+float(species)*5.7f,14);
 if(bagPose>=0.0f){
  glPushMatrix();glTranslatef(-.43f*bagPose,.82f,.315f-.19f*bagPose);
  glRotatef(68.0f*bagPose,0,1,0);glRotatef(15.0f*bagPose,1,0,0);
  drawBackpackMesh(hiDetail);glPopMatrix();
 }
 glPushMatrix();glTranslatef(0,1.475f,-.026f);glRotatef(bodyPitch*.22f+idleNod+15.0f,1,0,0);glRotatef(idleLook,0,1,0);
 drawListScaled(headMesh,0,0,0,hx,hy,hz,headR*uc,headG*uc,headB*uc,.965f);
 if(hiDetail)drawFurShells(headMesh,0,0,0,hx,hy,hz,headR,headG,headB,.032f,1.0f,7.7f+float(species)*3.1f,24);
 if(!bear&&!dog){
  for(int side=-1;side<=1;side+=2){
   const float tx=side*(cat?.405f:.395f),ty=-.135f,tz=-.115f;
   drawListScaled(sph,tx,ty,tz,.125f,.105f,.115f,headR*.98f*uc,headG*.98f*uc,headB*.98f*uc,.965f);
   if(hiDetail)drawFurShells(sph,tx,ty,tz,.125f,.105f,.115f,headR*.98f,headG*.98f,headB*.98f,.040f,0.0f,31.0f+side*3.0f+float(species),16);
  }
 }
 if(bear){
  for(int side=-1;side<=1;side+=2){
   drawListScaled(sph,side*.325f,.385f,-.005f,.088f,.088f,.075f,furR*.94f*uc,furG*.94f*uc,furB*.94f*uc,.965f);
   if(hiDetail)drawFurShells(sph,side*.325f,.385f,-.005f,.088f,.088f,.075f,furR*.94f,furG*.94f,furB*.94f,.020f,2.0f,11.0f+side,12);
   if(hiDetail)drawListScaled(sph,side*.325f,.385f,-.068f,.043f,.045f,.020f,.91f,.70f,.56f);
  }
 }else if(bunny){
  for(int side=-1;side<=1;side+=2){
   glPushMatrix();glTranslatef(side*.185f,.335f,.008f);
   glRotatef(float(side)*(-8.0f+walkS*w*.7f+runS*run*1.5f+(idleKind==3?std::sin(idleT*8.0f)*2.8f*idle:0.0f)),0,0,1);
   drawListScaled(listCapsule,0,.245f,0,.082f,.315f,.064f,furR*uc,furG*uc,furB*uc,.965f);
   if(hiDetail)drawFurShells(listCapsule,0,.245f,0,.082f,.315f,.064f,furR,furG,furB,.020f,2.0f,13.0f+side,14);
   if(hiDetail)drawListScaled(listCapsule,0,.245f,-.050f,.040f,.235f,.018f,.96f,.66f,.69f);
   glPopMatrix();
  }
 }else if(dog){
  for(int side=-1;side<=1;side+=2){
   glPushMatrix();glTranslatef(side*.345f,.185f,.015f);
   glRotatef(float(side)*38.0f+std::sin(idleT*1.7f+side)*2.0f,0,0,1);
   drawListScaled(listCapsule,0,-.145f,0,.145f,.255f,.105f,.49f*uc,.31f*uc,.20f*uc,.965f);
   if(hiDetail)drawFurShells(listCapsule,0,-.145f,0,.145f,.255f,.105f,.49f,.31f,.20f,.022f,0.0f,17.0f+side,14);
   glPopMatrix();
  }
 }else if(raccoon||squirrel||cat){
  for(int side=-1;side<=1;side+=2){
   glPushMatrix();glTranslatef(side*(cat?.292f:(raccoon?.305f:.315f)),cat?.355f:.305f,-.005f);
   glRotatef(float(side)*(cat?-12.0f:(raccoon?-25.0f:8.0f)),0,0,1);
   float ew=cat?.112f:(raccoon?.125f:.145f),eh=cat?.315f:(raccoon?.190f:.225f);
   drawListScaled(listAcEar,0,0,0,ew,eh,ew*.78f,furR*uc,furG*uc,furB*uc,.965f);
   if(hiDetail)drawFurShells(listAcEar,0,0,0,ew,eh,ew*.78f,furR,furG,furB,.020f,2.0f,19.0f+side,14);
   if(hiDetail)drawListScaled(listAcEar,0,.018f,-ew*.36f,ew*.59f,eh*.70f,ew*.25f,
                               cat?.96f:.94f,cat?.68f:.77f,cat?.70f:.60f,1.0f);
   glPopMatrix();
  }
 }
 if(raccoon){
  for(int side=-1;side<=1;side+=2)
   drawListScaled(sph,side*.166f,.045f,-.405f,.116f,.082f,.030f,.27f,.205f,.17f);
 }
 if(dog){
  drawListScaled(sph,0,-.155f,-.423f,.148f,.102f,.076f,.96f,.88f,.76f);
 }else if(bear||raccoon){
  drawListScaled(sph,0,-.125f,-.405f,bear?.142f:.112f,bear?.094f:.088f,bear?.060f:.063f,.96f,.88f,.76f);
 }else{
  for(int side=-1;side<=1;side+=2)
   drawListScaled(sph,side*(squirrel?.070f:.052f),-.174f,-.426f,squirrel?.092f:.070f,squirrel?.073f:.052f,.045f,
                  bunny?.99f:.97f,bunny?.94f:.87f,bunny?.89f:.73f);
 }
 drawListScaled(sph,0,-.120f,dog?-.496f:(bear||raccoon?-.455f:-.477f),
                dog?.036f:.028f,.022f,.021f,
                (cat||bunny)?.86f:.18f,(cat||bunny)?.42f:.12f,(cat||bunny)?.47f:.10f,.951f);
 if(hiDetail){
  for(int side=-1;side<=1;side+=2){
   glPushMatrix();glTranslatef(side*.024f,-.205f,-.469f);glRotatef(float(side)*-22.0f,0,0,1);
   drawListScaled(listCapsule,0,0,0,.009f,.035f,.009f,.25f,.17f,.15f);
   glPopMatrix();
  }
  for(int side=-1;side<=1;side+=2)
   drawListScaled(sph,side*.285f,-.105f,-.352f,.078f,.050f,.020f,1.0f,.60f,.62f);
 }
 drawAcEyes(bear?.170f:(bunny?.157f:.164f),.052f,-.426f,eyeOpen,hiDetail);
 if(cat&&hiDetail){
  for(int side=-1;side<=1;side+=2)for(int k=0;k<2;++k){
   // long, thin whiskers fanning outwards from the muzzle
   glPushMatrix();glTranslatef(side*.135f,-.150f-k*.034f,-.418f);
   glRotatef(float(side)*(-90.0f+(k==0?13.0f:-7.0f)),0,0,1);glRotatef(float(side)*-(k==0?9.0f:-5.0f),1,0,0);
   drawListScaled(listCapsule,0,.115f,0,.0042f,.115f,.0042f,.96f,.92f,.84f);
   glPopMatrix();
  }
 }
 glPopMatrix();
 for(int side=-1;side<=1;side+=2){
  const float armSwing=-(walkS*.22f*w+runS*.38f*run)*side;
  const float armX=side*.292f;
  if(bagPose>.08f&&side==-1){
   glPushMatrix();glTranslatef(armX,.965f,0);glRotatef(-38.0f*bagPose,0,0,1);
   float rummage=bagPose>.58f?std::sin(rummageT*7.0f)*.19f:0.0f;
   rigLimb(0,0,0,.22f,.145f,-.68f*bagPose+rummage,furR,furG,furB,true,hiDetail,oc);
   glPopMatrix();
   float handSwing=-.68f*bagPose+(bagPose>.58f?std::sin(rummageT*7.0f)*.19f:0.0f);
   glPushMatrix();glTranslatef(armX,.965f,0);glRotatef(-38.0f*bagPose,0,0,1);
   glRotatef(handSwing*57.29578f,1,0,0);glTranslatef(0,-.39f,0);
   drawCharacterPaw(furR,furG,furB,hiDetail);glPopMatrix();
  }else rigLimb(armX,.965f,0,.22f,.145f,armSwing,furR,furG,furB,true,hiDetail,oc);
  const float legSwing=(walkS*.34f*w+runS*.50f*run)*side;
  rigLimb(side*.135f,.425f,.018f,.165f,.125f,legSwing,furR*.96f,furG*.96f,furB*.96f,false,hiDetail,oc);
 }
 if(bear)drawListScaled(sph,0,.65f,.285f,.115f,.115f,.115f,.72f,.52f,.36f);
 else if(bunny)drawListScaled(sph,0,.65f,.290f,.120f,.120f,.120f,.98f,.95f,.90f);
 else if(raccoon){
  float sw=std::sin(gTime*1.3f+idleT)*5.0f;glPushMatrix();glTranslatef(0,.62f,.235f);glRotatef(sw,0,1,0);
  drawListScaled(listCurvedTail,0,0,0,1.18f,.95f,1.10f,.52f,.44f,.36f);
  if(hiDetail){drawListScaled(listTorus,0,.15f,.23f,.090f,.105f,.090f,.20f,.16f,.14f);drawListScaled(listTorus,0,.28f,.31f,.078f,.095f,.078f,.88f,.82f,.74f);}glPopMatrix();
 }else if(squirrel){
  float sw=std::sin(gTime*1.7f+idleT)*4.0f;glPushMatrix();glTranslatef(0,.62f,.235f);glRotatef(sw,0,1,0);
  drawListScaled(listSquirrelTail,0,0,0,1.0f,1.0f,.96f,furR,furG,furB);
  if(hiDetail)drawListScaled(listSquirrelTail,0,.02f,-.035f,.58f,.90f,.88f,.96f,.84f,.66f);glPopMatrix();
 }else if(dog){
  float wag=std::sin(gTime*2.8f+idleT)*12.0f;glPushMatrix();glTranslatef(0,.62f,.235f);glRotatef(wag,0,1,0);
  drawListScaled(listCurvedTail,0,0,0,.82f,.78f,.80f,.52f,.34f,.22f);glPopMatrix();
 }else{
  float sw=std::sin(gTime*(idleKind==3?4.5f:1.3f)+species*1.7f)*6.0f+walkS*4.0f*w;
  glPushMatrix();glTranslatef(0,.62f,.235f);glRotatef(sw,0,1,0);
  drawListScaled(listCurvedTail,0,0,0,.78f,.96f,.88f,furR,furG,furB);glPopMatrix();
 }
 glPopMatrix();glPopMatrix();characterFurScale=previousFurScale;
}
static void drawHumanShopkeeper(float x,float z,float yaw,float t){
 float breath=std::sin(t*1.6f)*.008f;
 glPushMatrix();glTranslatef(x,(interiorActive?.065f:terrainHeight(x,z)+.065f)+breath,z);glRotatef(yaw*180.0f/PI,0,1,0);
 useMatTex(texKnit);
 drawListScaled(listAcCoat,0,.46f,-.005f,.44f,.92f,.35f,.36f,.52f,.44f,TEX_A);
 useMatTex(0);
 drawListScaled(listTorus,0,.53f,-.005f,.33f,.12f,.27f,.28f,.42f,.35f);
 drawListScaled(listTorus,0,1.36f,-.015f,.22f,.16f,.21f,.94f,.90f,.82f);
 // Cozy cream shopkeeper apron.
 drawListScaled(listCapsule,0,.92f,-.290f,.24f,.36f,.035f,.95f,.92f,.85f);
 for(int k=0;k<3;++k)drawListScaled(listSphereHi,0,.78f+k*.18f,-.325f,.022f,.022f,.015f,.88f,.74f,.48f);
 for(int side=-1;side<=1;side+=2){
  drawListScaled(listCapsule,side*.32f,.96f,-.01f,.12f,.35f,.125f,.36f,.52f,.44f);
  drawListScaled(listSphereHi,side*.32f,.60f,-.025f,.102f,.102f,.102f,.88f,.68f,.54f);
 }
 for(int side=-1;side<=1;side+=2){
  drawListScaled(listCapsule,side*.155f,.27f,.01f,.125f,.24f,.13f,.26f,.28f,.32f);
  drawListScaled(listCapsule,side*.155f,.075f,-.055f,.155f,.085f,.23f,.22f,.18f,.16f);
 }
 drawListScaled(listAcHead,0,1.60f,-.030f,.385f,.365f,.345f,.90f,.70f,.56f);
 drawListScaled(listSphereHi,0,1.81f,.005f,.365f,.165f,.345f,.76f,.76f,.74f);
 for(int side=-1;side<=1;side+=2){
  drawListScaled(listCapsule,side*.33f,1.62f,.015f,.090f,.150f,.170f,.72f,.72f,.70f);
  drawListScaled(listSphereHi,side*.185f,1.50f,-.310f,.076f,.050f,.028f,.96f,.62f,.56f);
  glPushMatrix();glTranslatef(side*.125f,1.61f,-.355f);glRotatef(90.0f,1,0,0);
  drawListScaled(listTorus,0,0,0,.076f,.030f,.076f,.36f,.28f,.20f);
  glPopMatrix();
 }
 drawAcEyes(.125f,1.61f,-.352f,1.0f,true);
 drawListScaled(listCapsule,0,1.61f,-.354f,.012f,.045f,.012f,.36f,.28f,.20f);
 drawListScaled(listSphereHi,0,1.535f,-.372f,.046f,.036f,.034f,.86f,.62f,.50f);
 glPopMatrix();
}
static void drawCharacters(){
 drawRigCharacter(playerSpecies,px,pz,facing,walkPhase,runPhase,walkWeight,runWeight,idleVariant[playerSpecies],idleClock[playerSpecies],inventoryAnim,inventoryTime,true,-1);
 for(int i=0;i<TOWN_NPC_COUNT;++i){const TownNPC&n=townNPCs[i];
  if(interiorActive)continue;
  float moving=n.wait<0.0f?1.0f:0.0f;
  float dx=n.x-camX,dz=n.z-camZ;
  if(dx*dx+dz*dz>52.0f*52.0f)continue;
  bool hi=(dx*dx+dz*dz)<22.0f*22.0f;
  drawRigCharacter(n.species,n.x,n.z,n.yaw,n.phase,0.0f,moving,0.0f,int(i%4),n.idle,-1.0f,0.0f,hi,i%6);
 }
}

// ---------------------------------------------------------------- footprints + snowfall
static constexpr int TRAIL_N=256;static float trailX[TRAIL_N]{},trailZ[TRAIL_N]{},trailA[TRAIL_N]{},trailY[TRAIL_N]{},trailDepth[TRAIL_N]{};static int trailCount=0,trailHead=0;static float trailDistance=0;
static void addTrailPoint(float x,float z,float a){trailX[trailHead]=x;trailZ[trailHead]=z;trailA[trailHead]=a;trailDepth[trailHead]=snowDepth(x,z);trailY[trailHead]=snowSurface(x,z)+.004f;trailHead=(trailHead+1)%TRAIL_N;if(trailCount<TRAIL_N)++trailCount;}
static void drawSnowTrail(){
 if(trailCount<2)return;
 static const float lateral[11]={-.42f,-.34f,-.25f,-.17f,-.085f,0.0f,.085f,.17f,.25f,.34f,.42f};
 static const float drop[11]={0.0f,-.008f,.025f,.13f,.285f,.37f,.285f,.13f,.025f,-.008f,0.0f};
 struct TrailVertex{float x,y,z,nx,ny,nz,r,g,b;};
 auto emit=[](const TrailVertex&v){
  glNormal3f(v.nx,v.ny,v.nz);glColor3f(v.r,v.g,v.b);glVertex3f(v.x,v.y,v.z);
 };
 glDepthMask(GL_TRUE);glDepthFunc(GL_ALWAYS);glBegin(GL_TRIANGLE_STRIP);
 bool started=false;TrailVertex previousLast{};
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
  TrailVertex vertices[22];int vi=0;
  for(int j=0;j<11;++j){
   float baseSlope=(drop[std::min(10,j+1)]-drop[std::max(0,j-1)])/
                   (lateral[std::min(10,j+1)]-lateral[std::max(0,j-1)]);
   for(int end=0;end<2;++end){
    int idx=end?i1:i0;float edge=std::fabs(lateral[j])/.42f;
    float rough=std::sin(trailX[idx]*17.3f+trailZ[idx]*11.1f+j*1.9f);
    float off=lateral[j]*width[end]+rough*.010f*edge;
    float x=trailX[idx]+rx[end]*off,z=trailZ[idx]+rz[end]*off;
    float loose=std::sin(x*21.0f+z*14.0f)*.0045f*edge+
                std::sin(x*8.0f-z*11.0f)*.0035f;
    float y=trailY[idx]-drop[j]*scale[end]+loose;
    float slope=baseSlope*scale[end],nn=1.0f/std::sqrt(1.0f+slope*slope);
    float grain=rough*.012f;
    vertices[vi++]={x,y,z,-slope*rx[end]*nn,nn,-slope*rz[end]*nn,
                    .49f+.13f*edge+grain,.56f+.13f*edge+grain,.68f+.14f*edge+grain};
   }
  }
  if(started){emit(previousLast);emit(vertices[0]);emit(vertices[0]);}
  for(int k=started?1:0;k<22;++k)emit(vertices[k]);
  previousLast=vertices[21];started=true;
 }
 glEnd();glDepthFunc(GL_LESS);
}
static float windX=0.0f,windZ=0.0f,windStrength=0.0f;
static const int NFLAKE=460;static float flake[NFLAKE][3];static bool flakesInit=false;
static void updateFlakes(float dt){
 windStrength=.30f+.48f*(.5f+.5f*std::sin(gTime*.19f)+.22f*std::sin(gTime*.071f+1.7f));
 float gust=std::sin(gTime*.31f)+.42f*std::sin(gTime*.73f+2.1f);
 windX=gust*windStrength;windZ=std::cos(gTime*.23f+1.2f)*windStrength*.48f;
 const float floorY=snowSurface(px,pz)+.08f;
 if(!flakesInit){for(int i=0;i<NFLAKE;++i){flake[i][0]=px+rr(-16,16);flake[i][1]=rr(0,10);flake[i][2]=pz+rr(-16,16);}flakesInit=true;}
 for(int i=0;i<NFLAKE;++i){
  flake[i][1]-=dt*(1.1f+.5f*float(i%5)/4);
  flake[i][0]+=dt*(windX+.16f*std::sin(gTime*.7f+i));flake[i][2]+=dt*(windZ+.12f*std::sin(gTime*.5f+i*1.7f));
  if(flake[i][1]<floorY){flake[i][1]+=12;}
  if(flake[i][0]<px-16)flake[i][0]+=32;if(flake[i][0]>px+16)flake[i][0]-=32;
  if(flake[i][2]<pz-16)flake[i][2]+=32;if(flake[i][2]>pz+16)flake[i][2]-=32;
 }
}
static void drawFlakes(){
  glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_POINT_BIT|GL_CURRENT_BIT|GL_DEPTH_BUFFER_BIT|GL_TEXTURE_BIT);
  glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_POINT_SMOOTH);glEnable(0x8861);glTexEnvi(0x8861,0x8862,GL_TRUE);
  glHint(GL_POINT_SMOOTH_HINT,GL_NICEST);glDepthMask(GL_FALSE);
  // Three readable depth layers: crisp distant flakes, bright mid-ground snow,
  // and a few larger softly-lit flakes passing close to the camera.
  for(int layer=0;layer<3;++layer){
   glPointSize(layer==0?2.4f:(layer==1?5.0f:8.2f));
   glBegin(GL_POINTS);
   for(int i=layer;i<NFLAKE;i+=3){
    float variation=.90f+.10f*(.5f+.5f*std::sin(float(i)*12.731f));
    if(layer==0)glColor4f(.76f*variation,.85f*variation,1.0f*variation,.36f+.10f*variation);
    else if(layer==1)glColor4f(.88f*variation,.94f*variation,1.0f*variation,.54f+.12f*variation);
    else glColor4f(1.0f*variation,.975f*variation,.93f*variation,.62f+.12f*variation);
    glVertex3fv(flake[i]);
   }
   glEnd();
  }
  glDepthMask(GL_TRUE);glPopAttrib();
}

// ---------------------------------------------------------------- shaders
static const char* LIT_VS=R"GLSL(#version 120
uniform mat4 uLight,uLight2;
uniform float uFurShell,uFurLen,uFurMask,uTime;
uniform vec3 uUp;
uniform vec2 uSnap;
varying vec4 vShadow,vShadow2,vColor;
varying vec3 vNormal,vPos,vWorld,vFurCoord,vFurT,vFurB,vFurNObj;
varying vec2 vUV;
void main(){
 vec4 vp=gl_ModelViewMatrix*gl_Vertex;
 vec3 nv=gl_NormalMatrix*gl_Normal;
 vec3 on=normalize(gl_Normal);
 vec3 ot=normalize(cross(on,abs(on.y)<0.90?vec3(0.0,1.0,0.0):vec3(1.0,0.0,0.0)));
 vec3 ob=normalize(cross(on,ot));
 if(uFurShell>0.0){
  // Shell fur: push this layer outwards along the (eye-space) normal, let gravity comb it downwards,
  // and keep the face short-haired so eyes / muzzle / inner ears stay clean.
  vec3 nn=normalize(nv);
  vec3 od=normalize(gl_Vertex.xyz+vec3(0.0,0.0001,0.0));
  float lm=1.0;
  if(uFurMask>1.5)lm=1.0-smoothstep(0.10,0.60,-normalize(gl_Normal).z);
  else if(uFurMask>0.5)lm=mix(1.0,0.30,smoothstep(0.50,0.82,dot(od,normalize(vec3(0.0,-0.06,-1.0)))));
  vp.xyz+=nn*(uFurLen*uFurShell*lm)-uUp*(0.45*uFurLen*uFurShell*uFurShell*lm);
  // soft breeze: tips sway a little, phase follows the body-space position so the coat ripples
  vec3 wph=gl_Vertex.xyz*7.0;
  vec3 wind=vec3(sin(uTime*1.7+wph.x+wph.y*1.3),0.35*sin(uTime*1.3+wph.z*1.1),cos(uTime*1.45+wph.z+wph.x*0.7));
  vp.xyz+=wind*(0.16*uFurLen*uFurShell*uFurShell*lm);
 }
 vFurCoord=gl_Vertex.xyz;vFurNObj=on;
 vFurT=normalize((gl_ModelViewMatrix*vec4(ot,0.0)).xyz);
 vFurB=normalize((gl_ModelViewMatrix*vec4(ob,0.0)).xyz);
 vNormal=nv;vPos=vp.xyz;vWorld=gl_Vertex.xyz;
 vColor=gl_Color;vUV=gl_MultiTexCoord0.st;
 vShadow=uLight*vec4(vp.xyz+normalize(nv+vec3(0.0,0.0001,0.0))*0.07,1.0);
 vShadow2=uLight2*vec4(vp.xyz+normalize(nv+vec3(0.0,0.0001,0.0))*0.20,1.0);
 // PS1-style vertex snapping: snap the projected xy to the render-target pixel grid (fur layers
 // reuse the snap offset of the undisplaced vertex so strands never slide off the body).
 vec4 pb=ftransform();vec2 snapD=vec2(0.0);
 if(uSnap.x>0.0&&pb.w>0.8){vec2 nd=pb.xy/pb.w;snapD=floor(nd*uSnap+0.5)/uSnap-nd;}
 if(uFurShell>0.0)gl_Position=gl_ProjectionMatrix*vp;else gl_Position=pb;
 gl_Position.xy+=snapD*gl_Position.w;
}
)GLSL";

// Animal-Crossing style lighting: bright pastel hemisphere light, soft sun ramp, lavender shadows,
// warm lamp glow at night, soft PCF shadows and a gentle fresnel glow on silhouettes.
static const char* LIT_FS=R"GLSL(#version 120
uniform sampler2D uShadow,uShadow2,uAlbedo;
uniform int uMode,uUseShadow;
uniform vec3 uLightDir,uUp,uFogCol;
uniform float uFogDen,uTime,uShadowTexel,uDaylight,uWarmth;
uniform float uFurShell,uFurSeed;
uniform vec3 uFurSc;
uniform vec3 uLampPos[8],uLampCol[8];
varying vec4 vShadow,vShadow2,vColor;
varying vec3 vNormal,vPos,vWorld,vFurCoord,vFurT,vFurB,vFurNObj;
varying vec2 vUV;
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float vnoise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
// ---- shell fur -------------------------------------------------------------------------
// One jittered strand per lattice cell, evaluated on the plane facing the surface (no UVs needed,
// so it works on every mesh). Strands have random height and taper to a fine tip; only the 4
// nearest cells can touch a pixel, so one layer costs 4 hash lookups.
vec3 furHash(vec2 p){
 vec3 p3=fract(vec3(p.xyx)*vec3(0.1031,0.1030,0.0973));
 p3+=dot(p3,p3.yxz+33.33);
 return fract((p3.xxy+p3.yzz)*p3.zyx);
}
float furLayer(vec2 c,float s,float seed,out float tone){
 vec2 ci=floor(c);
 vec2 sd=step(vec2(0.5),c-ci)*2.0-1.0;
 float best=0.0;tone=0.5;
 for(int k=0;k<4;++k){
  vec2 id=ci+vec2(mod(float(k),2.0),floor(float(k)*0.5))*sd;
  vec3 h=furHash(mod(id,251.0)+seed);
  vec2 pc=id+0.5+(h.xy-0.5)*0.46;
  float clump=0.5+0.5*sin(id.x*0.83+sin(id.y*0.61)*2.1)*sin(id.y*0.97+sin(id.x*0.57)*1.9);
  float hh=min((0.42+0.58*sqrt(h.z))*(0.78+0.30*clump),1.0);
  float u=s/hh;
  if(u<1.0){
   float rad=0.60*(1.0-0.80*pow(u,1.3));
   float a=1.0-smoothstep(rad*0.70,rad,length(c-pc));
   if(a>best){best=a;tone=fract(h.z*37.17+h.x*5.3);}
  }
 }
 return best;
}
float shadowCmp(vec2 uv,float z){return (z<=texture2D(uShadow,uv).r)?1.0:0.0;}
float shadowCmp2(vec2 uv,float z){return (z<=texture2D(uShadow2,uv).r)?1.0:0.0;}
float shadowTapN(vec2 uv,float z){
 vec2 t=uv/uShadowTexel-0.5;vec2 f=fract(t);vec2 b=(floor(t)+0.5)*uShadowTexel;
 float a=shadowCmp2(b,z),bb=shadowCmp2(b+vec2(uShadowTexel,0.0),z);
 float c=shadowCmp2(b+vec2(0.0,uShadowTexel),z),d=shadowCmp2(b+vec2(uShadowTexel),z);
 return mix(mix(a,bb,f.x),mix(c,d,f.x),f.y);
}
// bilinear-filtered depth compare: removes the stair-stepped texel edges of a plain PCF tap
float shadowTap(vec2 uv,float z){
 vec2 t=uv/uShadowTexel-0.5;vec2 f=fract(t);vec2 b=(floor(t)+0.5)*uShadowTexel;
 float a=shadowCmp(b,z),bb=shadowCmp(b+vec2(uShadowTexel,0.0),z);
 float c=shadowCmp(b+vec2(0.0,uShadowTexel),z),d=shadowCmp(b+vec2(uShadowTexel),z);
 return mix(mix(a,bb,f.x),mix(c,d,f.x),f.y);
}
float shadowFar(float ndl){
 vec3 q=vShadow2.xyz/vShadow2.w*0.5+0.5;
 if(q.x<=0.0||q.x>=1.0||q.y<=0.0||q.y>=1.0||q.z>=1.0)return 1.0;
 float bias=0.0022+0.0040*(1.0-clamp(ndl,0.0,1.0));
 float t=uShadowTexel*1.6,sh=0.0;
 sh+=shadowTapN(q.xy+vec2(-t,-t*0.4),q.z-bias);
 sh+=shadowTapN(q.xy+vec2(t*0.4,-t),q.z-bias);
 sh+=shadowTapN(q.xy+vec2(t,t*0.4),q.z-bias);
 sh+=shadowTapN(q.xy+vec2(-t*0.4,t),q.z-bias);
 sh*=0.25;
 float e=min(min(q.x,1.0-q.x),min(q.y,1.0-q.y));
 return mix(1.0,sh,smoothstep(0.0,0.10,e));
}
float shadowTerm(float ndl){
 vec3 q=vShadow.xyz/vShadow.w*0.5+0.5;
 float edge=min(min(q.x,1.0-q.x),min(q.y,1.0-q.y));
 float farS=1.0;
 if(edge<0.12||q.z>=1.0)farS=shadowFar(ndl);
 if(edge<=0.0||q.z>=1.0)return farS;
 float bias=0.0015+0.0024*(1.0-clamp(ndl,0.0,1.0));
 const float ca=0.9238795,sa=0.3826834;
 float s=0.0;
 // Six bilinear Poisson taps (fixed orientation, so no shimmer): soft, smooth penumbrae.
 for(int i=0;i<4;++i){
  float r=sqrt((float(i)+0.5)/4.0);
  float a=float(i)*2.39996;
  vec2 d=vec2(cos(a),sin(a))*r;
  vec2 o=vec2(d.x*ca-d.y*sa,d.x*sa+d.y*ca)*uShadowTexel*3.2;
  s+=shadowTap(q.xy+o,q.z-bias);
 }
 s*=0.25;
 return mix(farS,s,smoothstep(0.0,0.12,edge));
}
void main(){
 vec3 n=normalize(vNormal+vec3(0.0,0.0001,0.0));
 float dist=length(vPos);
 if(uMode==1){
  // procedural snow relief via screen-space bump: big dunes, wind ripples, and a fine crust so the ground reads as snow, not one flat patch
  vec2 w=vWorld.xz;
  float h=vnoise(w*0.55)*0.55+vnoise(w*1.7+9.0)*0.25+vnoise(w*5.5+3.0)*0.12;
  h+=sin(dot(w,vec2(0.83,0.56))*3.1+vnoise(w*0.8)*6.0)*0.10*smoothstep(0.30,0.85,vnoise(w*0.09+7.0));
  float fadeB=1.0-smoothstep(25.0,70.0,dist);
  float hf=vnoise(w*17.0)*0.5+vnoise(w*41.0)*0.5;
  h+=hf*0.05*fadeB;
  vec3 dpx=dFdx(vPos),dpy=dFdy(vPos);
  float dhx=dFdx(h),dhy=dFdy(h);
  vec3 r1=cross(dpy,n),r2=cross(n,dpx);
  float det=dot(dpx,r1);
  if(abs(det)>1e-12){vec3 grad=sign(det)*(dhx*r1+dhy*r2);n=normalize(abs(det)*n-grad*0.55*fadeB);}
 }
 vec3 col;
 float emis=vColor.a<0.95?(1.0-vColor.a):0.0;
 if(uMode==2){
  vec2 pointUV=gl_PointCoord-vec2(0.5);
  float radius=length(pointUV);
  float softDisc=1.0-smoothstep(0.22,0.50,radius);
  float brightCore=1.0-smoothstep(0.015,0.24,radius);
  col=vColor.rgb*(0.84+0.16*brightCore);
  emis=vColor.a*softDisc;
 }
 else{
  float day=uDaylight;
  vec3 l=normalize(uLightDir);
  float furAO=1.0;vec3 furCol=vColor.rgb;float furMask=0.0,furTone=0.5,furS=0.0;
  if(uFurShell>0.0){
   float s=uFurShell;
   vec3 q=vFurCoord*uFurSc*(1.0/0.0058);
   // strand pitch follows the pixel footprint (like a mip chain), so fur stays ~1.5-3 px per strand at any zoom
   float fp=max(length(dFdx(q)),length(dFdy(q)));
   float lodv=max(0.0,log2(fp*1.6+0.0001));
   float lv=floor(lodv);float lf=lodv-lv;
   float sc=exp2(lv);
   vec3 an=abs(vFurNObj);
   vec2 c2;float ax;
   if(an.y>=an.x&&an.y>=an.z){c2=q.xz;ax=0.0;}
   else if(an.x>=an.z){c2=q.zy;ax=1.0;}
   else{c2=q.xy;ax=2.0;}
   float ang=0.62+ax*0.97;
   c2=vec2(cos(ang)*c2.x-sin(ang)*c2.y,sin(ang)*c2.x+cos(ang)*c2.y);
   float seed=uFurSeed+ax*23.0;
   float w=smoothstep(0.40,0.70,lf);
   // hair locks: neighbouring strands share a tint and a wave phase, so the coat reads as clumps, not noise
   float lockN=vnoise(c2/sc*0.085+seed)*0.65+vnoise(c2/sc*0.23+seed*1.7)*0.35;
   float lockT=smoothstep(0.22,0.80,lockN);
   // combing: strands lean along the coat flow (down the face / back from the forehead), locks wave a little
   vec3 fo=vec3(0.8*vFurCoord.x,-1.0,0.55);
   fo-=vFurNObj*dot(vFurNObj,fo);
   fo*=uFurSc;
   float fl3=length(fo);
   vec2 f2=vec2(0.0);
   if(fl3>1e-4){
    fo/=fl3;
    vec2 fb=(ax<0.5)?fo.xz:((ax<1.5)?fo.zy:fo.xy);
    f2=vec2(cos(ang)*fb.x-sin(ang)*fb.y,sin(ang)*fb.x+cos(ang)*fb.y);
    float wa=(lockN-0.5)*1.5;
    f2=vec2(cos(wa)*f2.x-sin(wa)*f2.y,sin(wa)*f2.x+cos(wa)*f2.y);
   }
   vec2 lean=f2*(s*s*0.5+s*0.9);
   float a1=0.0,a2=0.0,t1=0.5,t2=0.5;
   if(w<0.999)a1=furLayer(c2/sc-lean,s,seed,t1);
   if(w>0.001)a2=furLayer(c2/(sc*2.0)-lean*0.5,s,seed+11.0,t2);
   if(mix(a1,a2,w)<0.5)discard;
   float tone=mix(t1,t2,w);
   vec3 rootC=vColor.rgb*vec3(0.74,0.60,0.54);
   vec3 tipC=vColor.rgb*vec3(1.16,1.09,0.96)+vec3(0.030,0.022,0.010);
   furCol=mix(rootC,tipC,pow(s,0.85))*(0.86+0.16*tone)*mix(0.90,1.10,lockT);
   furAO=mix(0.40,1.0,pow(s,0.60));furMask=1.0;furTone=tone;furS=s;
  }
  vec3 furT=normalize(vFurT-n*dot(n,vFurT));
  vec3 furB=normalize(vFurB-n*dot(n,vFurB));
  if(vColor.a>0.955&&vColor.a<0.980){
   float grain=sin(dot(vFurCoord,vec3(148.0,212.0,176.0))+vnoise(vFurCoord.xz*92.0)*2.2);
   n=normalize(n+furT*grain*0.052+furB*cos(dot(vFurCoord,vec3(205.0,92.0,184.0)))*0.026);
  }else if(vColor.a>0.998&&vColor.a<1.0){
   float grain=sin(dot(vFurCoord,vec3(258.0,126.0,224.0))+vnoise(vFurCoord.xz*150.0)*2.0);
   n=normalize(n+furT*grain*0.085+furB*cos(dot(vFurCoord,vec3(174.0,238.0,118.0)))*0.040);
  }
  float ndl=dot(n,l);
  float lit=1.0;
  if(uUseShadow==1)lit=shadowTerm(ndl);
  float up=dot(n,uUp)*0.5+0.5;
  float wrap=clamp((ndl+0.30)/1.30,0.0,1.0);
  float ramp=mix(wrap,smoothstep(0.02,0.62,ndl),0.45);
  // hemisphere: pale periwinkle sky from above, rosy snow bounce from below
  vec3 skyTop=mix(vec3(0.38,0.40,0.60),vec3(0.86,0.90,0.98),day);
  vec3 bounce=mix(vec3(0.27,0.25,0.37),vec3(0.91,0.88,0.94),day);
  vec3 amb=mix(bounce,skyTop,smoothstep(0.02,0.98,up))*mix(0.62,0.70,day);
  // Cheap hemisphere cavity approximation: undersides and tight folds receive less ambient fill.
  float cavity=1.0-0.19*pow(1.0-up,2.0);
  amb*=cavity;
  vec3 sunCol=mix(vec3(0.30,0.34,0.62),mix(vec3(1.00,0.94,0.82),vec3(1.00,0.72,0.49),uWarmth*0.78),day)*mix(0.29,0.40,day);
  amb*=mix(1.0,0.72,1.0-lit);
  float dirAO=1.0;
  if(furMask>0.5){amb*=furAO;dirAO=mix(0.50,1.0,smoothstep(0.0,0.85,furS));}
  vec3 light=amb+sunCol*ramp*lit*dirAO;
  // Cool lavender fill keeps darker contact shadows readable.
  light+=vec3(0.075,0.065,0.115)*(1.0-ramp*lit)*(0.42+0.48*day);
  for(int i=0;i<8;++i){
   vec3 d=uLampPos[i]-vPos;float r=length(d);
   if(r<34.0){
   float flicker=0.965+0.025*sin(uTime*5.7+float(i)*17.3+uLampPos[i].x*0.31)+0.012*sin(uTime*11.9+float(i)*7.1);
   float at=1.0/(1.0+r*r*0.11)*(1.0-smoothstep(12.0,30.0,r));
   light+=uLampCol[i]*at*flicker*(dot(n,d/max(r,0.001))*0.5+0.5)*(0.14+1.45*pow(1.0-day,1.3));
   }
  }
  vec3 viewDir=normalize(-vPos);
  vec3 sunRaw=sunCol/mix(0.29,0.40,day);
  if(furMask>0.5){
   // strand tangent = derivative of the displaced shell curve (outward + gravity comb)
   vec3 Ts=normalize(n-uUp*0.9*furS);
   vec3 H=normalize(l+viewDir);
   float sh=(furTone-0.5)*0.30+0.10;
   vec3 T1=normalize(Ts+n*(sh-0.05)),T2=normalize(Ts+n*(sh+0.32));
   float d1=dot(T1,H),d2=dot(T2,H);
   float k1=pow(sqrt(max(1.0-d1*d1,0.0)),70.0),k2=pow(sqrt(max(1.0-d2*d2,0.0)),22.0);
   float facing=smoothstep(-0.05,0.35,ndl)*lit;
   light+=sunRaw*(vec3(1.0,0.96,0.88)*k1*0.40+vColor.rgb*k2*0.46)*facing*(0.35+0.65*furS)*(0.55+0.9*day)*(0.6+0.8*furTone);
   // sun shining through the coat when it sits behind the animal
   float tr=pow(clamp(-dot(l,viewDir)*0.5+0.5,0.0,1.0),3.0)*(1.0-ndl*0.6);
   light+=vColor.rgb*sunRaw*vec3(1.0,0.62,0.38)*tr*0.34*furS*lit*day;
   // warm subsurface bleed in the shadowed side of the fur
   light+=vColor.rgb*vec3(0.14,0.055,0.035)*(1.0-ramp)*(0.4+0.6*day)*(1.0-0.5*furS);
  }
  // Broad, restrained stylized sheen helps rounded forms read without a costly specular pass.
  vec3 halfDir=normalize(l+viewDir);
  float sheen=pow(max(dot(n,halfDir),0.0),18.0)*mix(0.035,0.075,day)*ramp*lit;
  light+=sunCol*sheen;
  float fres=pow(1.0-max(dot(n,viewDir),0.0),2.6);
  vec3 rimCol=mix(vec3(0.30,0.27,0.48),vec3(1.00,0.72,0.52),uWarmth);
  vec3 rimTint=(furMask>0.5)?clamp(vColor.rgb*1.35,0.0,1.0):vec3(1.0);
  light+=rimCol*rimTint*fres*(0.26+0.44*up)*(1.0+0.15*uFurShell);
  vec3 base=furCol;
  if(vColor.a>0.980&&vColor.a<0.997)base*=texture2D(uAlbedo,vUV).rgb;
  if(uMode==0&&furMask<0.5&&vColor.a>0.975){
   // material detail layer: cloudy tone drift + fine grain + faint speckle, so flat painted boxes don't read as plastic
   float k=(vColor.a<0.997)?0.65:1.0;
   vec3 wp=vWorld;
   float n1=(vnoise(wp.xz*1.1+17.0)+vnoise(wp.xy*1.1+31.0)+vnoise(wp.zy*1.1+53.0))*(1.0/3.0);
   float n2=(vnoise(wp.xz*5.0+7.0)+vnoise(wp.xy*5.0+23.0)+vnoise(wp.zy*5.0+41.0))*(1.0/3.0);
   base*=1.0+k*((n1-0.5)*0.16+(n2-0.5)*0.07);
   // slightly warmer/cooler variation so large faces are never one flat hue
   base*=vec3(1.0+k*(n1-0.5)*0.05,1.0,1.0-k*(n1-0.5)*0.05);
  }
  if(uMode==0&&vWorld.y>2.15){
   float capNoise=vnoise(vWorld.xz*1.9+vec2(2.7,8.1));
   float cap=smoothstep(0.78,0.94,up)*smoothstep(2.15,2.55,vWorld.y)*smoothstep(0.28,0.62,capNoise);
   base=mix(base,vec3(0.91,0.96,1.0),cap*0.82);
  }
  if(uMode==0){
   float variation=vnoise(vWorld.xz*0.42+vec2(13.2,4.7));
   base*=mix(0.992,1.008,variation);
  }
  if(uMode==1){
   // soft drifts: pale blue in the hollows, creamy white on the crests
   float m=vnoise(vWorld.xz*0.20)*0.72+vnoise(vWorld.xz*0.58+4.0)*0.28;
   base*=mix(vec3(0.965,0.978,1.00),vec3(1.0,0.998,0.992),smoothstep(0.22,0.78,m));
   // wind-blown ripples (sastrugi) that fade in and out across the field
   float rp=sin(dot(vWorld.xz,vec2(0.83,0.56))*2.6+vnoise(vWorld.xz*0.9)*5.0);
   float rm=smoothstep(0.35,0.9,vnoise(vWorld.xz*0.07+7.0));
   base*=1.0+0.022*rp*rm;
   base*=mix(vec3(0.84,0.90,1.05),vec3(1.0),clamp(lit*0.8+0.2,0.0,1.0)); // cold blue shade in the shadow
  }
  col=base*light*(furMask>0.5?1.0:furAO);
  if(uMode==1){
   vec2 cell=floor(vWorld.xz*7.5);float h=hash(cell);
   float tw=step(0.992,h)*(0.55+0.45*sin(uTime*2.4+h*80.0))*(0.35+0.65*lit)*day;
   col+=vec3(1.0,0.97,0.92)*tw*0.55;
   emis=tw*0.18;
   // fine view-dependent glitter, like sun catching ice crystals
   vec2 gc=floor(vWorld.xz*23.0);float gh=hash(gc+7.0);
   vec3 gH=normalize(l+viewDir);
   float gl=step(0.978,gh)*pow(max(dot(n,gH),0.0),6.0)*lit*day*(0.6+0.4*sin(uTime*3.1+gh*60.0));
   col+=vec3(1.0,0.96,0.88)*gl*0.9;
  }
  col=mix(col,vColor.rgb*1.30,emis);
  if(vColor.a>0.9500&&vColor.a<0.9525){
   // wet glass eye / nose: sun glint + sky reflection + fresnel, kept deliberately glossy
   vec3 Hh=normalize(l+viewDir);
   float g1=pow(max(dot(n,Hh),0.0),140.0)*lit;
   float g2=pow(max(dot(n,Hh),0.0),24.0)*0.18*lit;
   float fr=pow(1.0-max(dot(n,viewDir),0.0),3.0);
   col=col*0.96+sunRaw*(g1*1.25+g2)+skyTop*fr*(0.30+0.30*up);
  }else if(vColor.a>=0.9525&&vColor.a<0.9550){
   col=vColor.rgb*1.06;
  }
 }
 if(uFogDen>0.0){float f=1.0-exp(-pow(dist*uFogDen,2.0));col=mix(col,uFogCol,f);emis*=(1.0-f);}
 gl_FragColor=vec4(col,emis);
}
)GLSL";

static const char* SKY_FS=R"GLSL(#version 120
uniform vec3 uR,uU,uF,uSun,uFogCol;
uniform vec2 uTan;
uniform float uTime,uDaylight,uWarmth;
varying vec2 vN;
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float vnoise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){return vnoise(p)*0.55+vnoise(p*2.07+3.1)*0.30+vnoise(p*4.3+7.7)*0.15;}
void main(){
 vec3 r=normalize(uF+vN.x*uTan.x*uR+vN.y*uTan.y*uU);
 float e=r.y;
 float s=max(dot(r,uSun),0.0);
 // night: deep indigo with a soft moon glow and twinkling stars
 vec3 night=mix(uFogCol,vec3(0.14,0.16,0.34),smoothstep(0.0,0.30,e));
 night=mix(night,vec3(0.07,0.08,0.20),smoothstep(0.20,0.85,e));
 night+=vec3(0.95,0.60,0.50)*(pow(s,8.0)*0.14+pow(s,60.0)*0.10)*(1.0-uDaylight*0.5);
 vec2 g=vec2(atan(r.z,r.x)*60.0,e*120.0);vec2 c=floor(g);
 float st=step(0.99,hash(c))*smoothstep(0.25,0.65,e)*(0.6+0.4*sin(uTime*3.0+hash(c+3.0)*50.0))*(1.0-uDaylight);
 night+=vec3(st);
 // day: powder blue zenith melting into a creamy peach horizon (storybook winter sky)
 vec3 zen=vec3(0.50,0.70,0.97),mid=vec3(0.74,0.86,0.99),hor=vec3(1.00,0.82,0.87);
 vec3 day=mix(hor,mid,smoothstep(0.0,0.22,e));
 day=mix(day,zen,smoothstep(0.18,0.95,e));
 day+=vec3(1.0,0.82,0.62)*(pow(s,6.0)*0.20+pow(s,32.0)*0.18)*(1.0-smoothstep(0.1,0.6,e)*0.5);
 day+=vec3(1.0,0.97,0.86)*smoothstep(0.9965,0.9985,s)*0.8;
 if(e>0.02){
  vec2 cp=r.xz/(e+0.10)*1.35+vec2(uTime*0.010,uTime*0.003);
  float d=fbm(cp);
  float cl=smoothstep(0.50,0.66,d);
  float under=smoothstep(0.50,0.80,fbm(cp+vec2(0.0,0.22)));
  vec3 cloud=mix(vec3(1.0,0.99,1.0),vec3(0.84,0.88,0.99),clamp(under-cl*0.2,0.0,1.0)*0.9);
  cloud+=vec3(1.0,0.86,0.70)*pow(s,6.0)*0.25;
  day=mix(day,cloud,cl*smoothstep(0.02,0.18,e)*0.92);
 }
 day=mix(day,day*vec3(1.055,0.89,0.87),uWarmth*0.78);
 vec3 sky=mix(night,day,uDaylight);
 gl_FragColor=vec4(sky,0.0);
}
)GLSL";

// Post: FXAA, tilt-shift "miniature" depth of field, soft bloom, dreamy colour grade.
static const char* POST_FS=R"GLSL(#version 120
uniform sampler2D uTex,uDepth,uShadow2;
uniform mat4 uLm2;
uniform vec3 uSunE,uSunCol,uUpE,uLampE[6],uLampC[6];
uniform float uDay,uVolOn,uCamY;
uniform vec2 uRes,uTanA;
uniform float uTime;
uniform vec3 uGlowPos[8],uGlowCol[8];
varying vec2 vUV;
float luma(vec3 c){return dot(c,vec3(0.299,0.587,0.114));}
vec3 fxaa(vec2 uv,vec2 px){
 vec3 rgbM=texture2D(uTex,uv).rgb;
 vec3 rgbNW=texture2D(uTex,uv+vec2(-1.0,-1.0)*px).rgb;
 vec3 rgbNE=texture2D(uTex,uv+vec2(1.0,-1.0)*px).rgb;
 vec3 rgbSW=texture2D(uTex,uv+vec2(-1.0,1.0)*px).rgb;
 vec3 rgbSE=texture2D(uTex,uv+vec2(1.0,1.0)*px).rgb;
 float lM=luma(rgbM),lNW=luma(rgbNW),lNE=luma(rgbNE),lSW=luma(rgbSW),lSE=luma(rgbSE);
 float lMin=min(lM,min(min(lNW,lNE),min(lSW,lSE))),lMax=max(lM,max(max(lNW,lNE),max(lSW,lSE)));
 vec2 dir=vec2(-((lNW+lNE)-(lSW+lSE)),((lNW+lSW)-(lNE+lSE)));
 float dr=max((lNW+lNE+lSW+lSE)*0.25*0.125,1.0/128.0);
 float rcp=1.0/(min(abs(dir.x),abs(dir.y))+dr);
 dir=clamp(dir*rcp,-8.0,8.0)*px;
 vec3 aa=0.5*(texture2D(uTex,uv+dir*(1.0/3.0-0.5)).rgb+texture2D(uTex,uv+dir*(2.0/3.0-0.5)).rgb);
 vec3 bb=aa*0.5+0.25*(texture2D(uTex,uv+dir*-0.5).rgb+texture2D(uTex,uv+dir*0.5).rgb);
 float lb=luma(bb);
 return (lb<lMin||lb>lMax)?aa:bb;
}
float hash12(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float bayer4(vec2 p){
 vec2 a=mod(p,2.0);vec2 b=mod(floor(p*0.5),2.0);
 float lo=a.x*2.0+a.y*3.0-a.x*a.y*4.0;
 float hi=b.x*2.0+b.y*3.0-b.x*b.y*4.0;
 return (lo*4.0+hi+0.5)/16.0;
}
void main(){
 vec2 px=1.0/uRes;
 vec2 uv=vUV;
 float sc=uRes.y/720.0;
 vec3 col=fxaa(uv,px);
 {// gentle sharpen so the high-res image stays crisp after FXAA
  vec3 bl=0.25*(texture2D(uTex,uv+vec2(px.x,0.0)).rgb+texture2D(uTex,uv-vec2(px.x,0.0)).rgb+texture2D(uTex,uv+vec2(0.0,px.y)).rgb+texture2D(uTex,uv-vec2(0.0,px.y)).rgb);
  col+=clamp(col-bl,-0.10,0.10)*0.55;
 }
 vec2 centered=vUV-0.5;
 vec2 asp=vec2(uRes.x/uRes.y,1.0);
 float rd=length(centered*asp)/(0.5*length(asp));
 // Soft bloom from emissive alpha and bright snow highlights.
 vec3 bloom=vec3(0.0);float total=0.0;
 for(int i=0;i<8;++i){
  float ang=float(i)*2.39996;float rad=sqrt((float(i)+0.5)/8.0)*10.0*sc;
  vec4 sampleCol=texture2D(uTex,vUV+vec2(cos(ang),sin(ang))*rad*px);
  float hi=max(luma(sampleCol.rgb)-0.975,0.0)*1.20;
  float weight=1.0-rad/(11.0*sc);
  bloom+=(sampleCol.rgb*(sampleCol.a*1.1+hi))*weight;total+=weight;
 }
 col+=bloom/max(total,0.001)*0.23;
 // Volumetric light: march the view ray through the sun's far shadow map (visible shafts behind buildings/trees)
 // and through each lantern's cone of light, so lit air and light pools can actually be seen.
 if(uVolOn>0.5){
  float dP=texture2D(uDepth,vUV).r;
  float zn=0.5,zf=220.0;
  float zS=(dP<0.9999)?(2.0*zn*zf/(zf+zn-(2.0*dP-1.0)*(zf-zn))):90.0;
  vec2 ndc=vUV*2.0-1.0;
  vec3 dir=vec3(ndc.x*uTanA.x,ndc.y*uTanA.y,-1.0);
  float dl=length(dir);
  vec2 ip=floor(vUV*uRes);
  float ign=fract(52.9829189*fract(0.06711056*ip.x+0.00583715*ip.y));
  float tmax=min(zS,80.0);
  vec3 vol=vec3(0.0);
  {
   float acc=0.0;
   for(int i=0;i<10;++i){
    float t=(float(i)+ign)/10.0*tmax;
    vec3 pe=dir*t;
    vec4 c=uLm2*vec4(pe,1.0);vec3 q=c.xyz/c.w*0.5+0.5;
    float sh=1.0;
    if(q.x>0.0&&q.x<1.0&&q.y>0.0&&q.y<1.0&&q.z<1.0)sh=(q.z-0.0030<=texture2D(uShadow2,q.xy).r)?1.0:0.0;
    float wy=uCamY+dot(pe,uUpE);
    acc+=sh*exp(-t*0.008)*exp(-max(wy,0.0)*0.16);
   }
   acc*=tmax/10.0*dl;
   float cosT=dot(dir/dl,uSunE);
   float g=0.62;
   float hg=(1.0-g*g)/pow(1.0+g*g-2.0*g*cosT,1.5);
   vol+=uSunCol*acc*0.046*(0.30+hg*0.90)*uDay;
  }
  for(int i=0;i<4;++i){
   vec3 lc=uLampC[i];
   if(max(lc.r,max(lc.g,lc.b))>0.005){
    vec3 L=uLampE[i];
    float R=11.0;
    float a=dot(dir,dir),bq=-2.0*dot(dir,L),cq=dot(L,L)-R*R;
    float disc=bq*bq-4.0*a*cq;
    if(disc>0.0){
     float sq=sqrt(disc);
     float t0=max((-bq-sq)/(2.0*a),0.0),t1=min((-bq+sq)/(2.0*a),zS);
     if(t1>t0){
      float acc=0.0;
      for(int k=0;k<4;++k){
       float t=t0+(t1-t0)*((float(k)+ign)/4.0);
       vec3 P=dir*t-L;float r=length(P);
       float fall=1.0/(1.0+r*r*0.30)*(1.0-smoothstep(R*0.45,R,r));
       float cone=mix(0.30,1.0,smoothstep(-0.05,0.75,dot(P/max(r,0.001),-uUpE)));
       acc+=fall*cone;
      }
      acc*=(t1-t0)/4.0*dl;
      vol+=lc*acc*(0.007+0.050*(1.0-uDay));
     }
    }
   }
  }
  col+=vol;
 }
 // Screen-space ambient occlusion from the scene depth: contact darkening under props, feet and fur.
 if(uTanA.y>0.0){
  float d0=texture2D(uDepth,vUV).r;
  if(d0<0.9999){
   float zn=0.5,zf=220.0;
   float z0=2.0*zn*zf/(zf+zn-(2.0*d0-1.0)*(zf-zn));
   float R=0.50;
   vec2 ruv=vec2(R/(z0*2.0*uTanA.x),R/(z0*2.0*uTanA.y));
   ruv=min(ruv,vec2(0.06));
   float ang0=hash12(floor(vUV*uRes))*6.2831853;
   float occ=0.0;
   for(int i=0;i<8;++i){
    float fi=float(i);
    float rr=sqrt((fi+0.5)/8.0);
    float a=ang0+fi*2.39996;
    float d1=texture2D(uDepth,vUV+vec2(cos(a),sin(a))*rr*ruv).r;
    float z1=2.0*zn*zf/(zf+zn-(2.0*d1-1.0)*(zf-zn));
    float dz=z0-z1;
    occ+=smoothstep(0.07,0.20,dz)*(1.0-smoothstep(R*0.9,R*2.2,dz));
   }
   float ao=1.0-clamp(occ/8.0*1.45,0.0,0.80);
   col*=mix(vec3(0.66,0.63,0.78),vec3(1.0),ao);
  }
 }
 // One restrained grade ties the existing lighting and materials together.
 col=max(col,vec3(0.0));
 col=col/(1.0+0.10*col*col)*1.025;
 col=(col-0.46)*1.035+0.46;
 float lum=luma(col);
 col=mix(vec3(lum),col,1.025);
 col+=vec3(0.008,0.008,0.014)*(1.0-smoothstep(0.02,0.68,lum));
 col*=mix(vec3(0.992,0.996,1.008),vec3(1.018,1.008,0.995),smoothstep(0.20,0.82,lum));
 float vig=smoothstep(0.48,1.08,rd);
 col*=1.0-vig*0.11;
 float cellPx=max(1.0,floor(uRes.y/540.0));
 vec2 pp=floor(floor(vUV*uRes)/cellPx);
 // PS1-style 15-bit colour: 32 levels per channel, ordered 4x4 dither (cells grow with resolution).
 col=floor(clamp(col,0.0,1.0)*31.0+bayer4(pp)*0.92+0.04)/31.0;
 gl_FragColor=vec4(clamp(col,0.0,1.0),1.0);
}
)GLSL";

static const char* DEPTH_VS="#version 120\nuniform mat4 uLight; void main(){ gl_Position=uLight*gl_ModelViewMatrix*gl_Vertex; }";
static const char* DEPTH_FS="#version 120\nvoid main(){ }";
static const char* SKY_VS="#version 120\nvarying vec2 vN; void main(){ gl_Position=gl_Vertex; vN=gl_Vertex.xy; }";
static const char* POST_VS="#version 120\nvarying vec2 vUV; void main(){ gl_Position=gl_Vertex; vUV=gl_Vertex.xy*0.5+0.5; }";

// ---------------------------------------------------------------- render targets + frame
static GLfloat gLm2[16];static float gSunE[3]={0,1,0},gUpE[3]={0,1,0},gLampE[36],gLampC[36];static int gLampN=0;static float gCamY=0;
static GLuint shadowFbo2=0,shadowTex2=0;static const float SHADOW_FAR_HALF=118.0f;
static GLuint shadowFbo=0,shadowTex=0,rtFbo=0,rtColor=0,rtDepth=0;
static GLfloat cachedShadowVP[16]{},cachedShadowVP2[16]{};
static bool shadowNearValid=false,shadowFarValid=false,shadowCacheWasEnabled=false;
static float nearShadowX=0,nearShadowY=0,nearShadowZ=0,nearSunX=0,nearSunY=0,nearSunZ=0,nearShadowHalf=0;
static float farShadowX=0,farShadowZ=0,farSunX=0,farSunY=0,farSunZ=0;
static GLuint progLit=0,progDepth=0,progSky=0,progPost=0;
static void drawFurShells(GLuint list,float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float len,float mask,float seed,int shells){
 if(!furShellsReady||renderingShadowPass||!list||furLocShell<0)return;
 // fewer layers when the camera is zoomed out: strands are sub-pixel there anyway
 const float zs=cameraViewH<=12.0f?1.0f:(cameraViewH<=20.0f?.75f:.55f);
 const int n=std::max(6,int(float(shells)*zs*characterFurScale+.5f));
 pUniform3f(furLocSc,sx,sy,sz);pUniform1f(furLocLen,len);pUniform1f(furLocMask,mask);pUniform1f(furLocSeed,seed);
 glColor4f(r,g,b,1.0f);
 glPushMatrix();glTranslatef(x,y,z);glScalef(sx,sy,sz);
 for(int i=1;i<=n;++i){pUniform1f(furLocShell,float(i)/float(n));glCallList(list);}
 pUniform1f(furLocShell,0.0f);
 glPopMatrix();
}
static const float PSX_VIRT_H=504.0f; // virtual PS1-ish vertex grid (lines); the picture itself renders at full res
static int rtW=0,rtH=0,pixMode=2;static const int pixModes[]={360,540,1080,0};
static bool fancy=false;
static constexpr int SHADOW_SIZE=2048;static float SHADOW_HALF=26.0f;static bool shadowsOn=true;
static float sunX=-.62f,sunY=.46f,sunZ=.30f;
static float FOG_COL[3]={.80f,.88f,.97f};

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
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR); // linear: the post shader snaps to texel centres itself and blurs with the in-between taps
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
static DZ_NOINLINE void beginOverlay(bool disableFog){
 glPushAttrib(GL_ALL_ATTRIB_BITS);if(pUseProgram)pUseProgram(0);
 glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);
 if(disableFog)glDisable(GL_FOG);
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
}
static DZ_NOINLINE void endOverlay(){
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}
static void drawTVSubtitle(){
 if(!subtitleFont||interiorKind!=2)return;
 if(!tvTextReady){if(!unpackData(TV_TEXT,sizeof(TV_TEXT),TV_TEXT_RAW,tvText))return;tvTextReady=true;}
 int line=int(gTime/7.0f)%4;
 beginOverlay(false);
 glColor4f(.015f,.018f,.02f,.88f);glBegin(GL_QUADS);glVertex2f(width*.18f,36);glVertex2f(width*.82f,36);glVertex2f(width*.82f,78);glVertex2f(width*.18f,78);glEnd();
 glColor3f(.94f,.91f,.82f);glRasterPos2f(width*.20f,51);glListBase(subtitleFont);const char* msg=tvText+TV_TEXT_OFFSETS[tvChannel*4+line];glCallLists((GLsizei)std::strlen(msg),GL_UNSIGNED_BYTE,msg);
 endOverlay();
}
static DZ_NOINLINE void renderPostProcess(){
 pBindFramebuffer(K_FB,0);glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 pUseProgram(progPost);glBindTexture(GL_TEXTURE_2D,rtColor);
 pUniform1i(pGetUniformLocation(progPost,"uTex"),0);pUniform2f(pGetUniformLocation(progPost,"uTanA"),0.0f,0.0f);
 pUniform2f(pGetUniformLocation(progPost,"uRes"),float(rtW),float(rtH));
 pUniform1f(pGetUniformLocation(progPost,"uTime"),gTime);
 glBegin(GL_QUADS);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);glEnd();
 pUseProgram(0);glEnable(GL_DEPTH_TEST);
}
struct SceneView{
 float clearR,clearG,clearB,fov,farClip,cameraY,cameraZ,pitch,offsetY;
 float ambientR,ambientG,ambientB,diffuseR,diffuseG,diffuseB,lightX,lightY,lightZ;
};
static DZ_NOINLINE void beginSceneView(const SceneView&v){
 if(fancy)ensureTargets();
 if(fancy)pBindFramebuffer(K_FB,rtFbo);
 glViewport(0,0,fancy?rtW:width,fancy?rtH:height);
 glClearColor(v.clearR,v.clearG,v.clearB,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
 glDisable(GL_FOG);glDisable(GL_BLEND);if(pUseProgram)pUseProgram(0);
 float aspect=float(width)/float(height),top=.5f*std::tan(v.fov*PI/180.0f);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,.25,v.farClip);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 glTranslatef(0,v.cameraY,v.cameraZ);glRotatef(v.pitch,1,0,0);glTranslatef(0,v.offsetY,0);
 glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);
 glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 GLfloat amb[4]={v.ambientR,v.ambientG,v.ambientB,1},dif[4]={v.diffuseR,v.diffuseG,v.diffuseB,1},lp[4]={v.lightX,v.lightY,v.lightZ,1};
 glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);glLightfv(GL_LIGHT0,GL_POSITION,lp);
}
static DZ_NOINLINE void endSceneView(){
 glDisable(GL_LIGHTING);
 if(fancy)renderPostProcess();
}
static void renderShopBrowse(){
 static const SceneView view={.105f,.095f,.082f,29.0f,60.0f,-2.55f,-10.8f,19.0f,-.15f,.72f,.68f,.60f,.90f,.82f,.68f,-3.0f,7.0f,4.5f};
 beginSceneView(view);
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
}
static void renderInterior(){
 // Fixed room framing: camera stays anchored to the interior, not the player.
 static const SceneView view={.075f,.070f,.068f,32.0f,80.0f,0.0f,-11.5f,34.0f,-1.05f,.68f,.62f,.54f,.82f,.72f,.58f,-2.8f,6.5f,3.5f};
 beginSceneView(view);
 drawInteriorRoom();
 if(interiorKind==4)drawRigCharacter(SPECIES_CAT,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==5)drawRigCharacter(SPECIES_RACCOON,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==6)drawRigCharacter(SPECIES_BUNNY,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==7)drawRigCharacter(SPECIES_BEAR,0.0f,-1.62f,PI,0,0,0,0,1,shopBrowseTime,-1.0f,0.0f);else if(interiorKind==1)drawHumanShopkeeper(0.0f,-1.62f,PI,shopBrowseTime);
 drawRigCharacter(playerSpecies,px,pz,facing,walkPhase,runPhase,walkWeight,runWeight,idleVariant[playerSpecies],idleClock[playerSpecies],inventoryAnim,inventoryTime);
 endSceneView();
 drawTVSubtitle();
 if(!wardrobeOpen&&interiorKind==2&&subtitleFont){
  const char* prompt=nullptr;
  if(std::fabs(px-5.12f)<1.9f&&std::fabs(pz-.45f)<1.9f)prompt="E - OPEN WARDROBE";
  else if(std::fabs(px-3.35f)<1.9f&&std::fabs(pz+2.25f)<2.0f)prompt="E - SLEEP UNTIL MORNING";
  if(prompt){
   beginOverlay(false);
   glColor4f(.015f,.02f,.025f,.78f);glBegin(GL_QUADS);glVertex2f(width*.36f,105);glVertex2f(width*.64f,105);glVertex2f(width*.64f,139);glVertex2f(width*.36f,139);glEnd();
   glColor3f(.94f,.91f,.82f);glListBase(subtitleFont);glRasterPos2f(width*.38f,117);glCallLists((GLsizei)std::strlen(prompt),GL_UNSIGNED_BYTE,prompt);
   endOverlay();
  }
 }
 if(wardrobeOpen){
  beginOverlay(false);
  glColor4f(.025f,.03f,.035f,.92f);glBegin(GL_QUADS);glVertex2f(width*.28f,height*.25f);glVertex2f(width*.72f,height*.25f);glVertex2f(width*.72f,height*.75f);glVertex2f(width*.28f,height*.75f);glEnd();
  if(subtitleFont){glListBase(subtitleFont);glColor3f(.92f,.89f,.80f);
   const char* title="WARDROBE - CHOOSE YOUR CLOTHES";glRasterPos2f(width*.32f,height*.68f);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);
   for(int i=0;i<4;++i){char line[96];std::sprintf(line,"%d  %s%s",i+1,outfitNames[i],i==outfitStyle?"   < SELECTED >":"");glRasterPos2f(width*.34f,height*(.59f-i*.075f));glCallLists((GLsizei)std::strlen(line),GL_UNSIGNED_BYTE,line);}
   const char* hint="PRESS 1-4 TO CHANGE | E TO CLOSE";glRasterPos2f(width*.32f,height*.31f);glCallLists((GLsizei)std::strlen(hint),GL_UNSIGNED_BYTE,hint);
  }
  endOverlay();
 }
}
static void drawBreathPuff(float x,float z,float yaw,float phase){
 float cycle=std::fmod(gTime+phase,4.8f);if(cycle>1.65f||daylight<0.08f)return;
 float t=cycle/1.65f;float alpha=(1.0f-t)*0.20f*(1.0f-daylight*0.55f);
 float wx=-std::sin(yaw),wz=-std::cos(yaw);
 glPushMatrix();glTranslatef(x+wx*(.52f+t*.18f)+windX*t*.10f,terrainHeight(x,z)+1.34f+t*.27f,z+wz*(.52f+t*.18f)+windZ*t*.10f);
 glColor4f(.78f,.86f,.94f,alpha);
 glPushMatrix();glScalef(.105f+t*.12f,.075f+t*.08f,.095f+t*.10f);glCallList(listSphereLo);glPopMatrix();
 glPushMatrix();glTranslatef(wx*.10f,.055f,wz*.10f);glScalef(.075f+t*.09f,.055f+t*.07f,.070f+t*.08f);glCallList(listSphereLo);glPopMatrix();
 glPopMatrix();
}
static void drawBreath(){
 if(interiorActive)return;
 glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_DEPTH_BUFFER_BIT|GL_LIGHTING_BIT);
 glDisable(GL_LIGHTING);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
 drawBreathPuff(px,pz,facing,0.0f);
 for(int i=0;i<TOWN_NPC_COUNT;++i){const TownNPC&n=townNPCs[i];float dx=n.x-camX,dz=n.z-camZ;if(dx*dx+dz*dz<28.0f*28.0f)drawBreathPuff(n.x,n.z,n.yaw,float(i)*.83f);}
 glDepthMask(GL_TRUE);glPopAttrib();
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
static void drawLampGroundGlow(){
 if(interiorActive)return;
 glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_DEPTH_BUFFER_BIT|GL_TEXTURE_BIT);
 glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_TEXTURE_2D);
 if(pActiveTexture){pActiveTexture(K_TEXTURE1);glDisable(GL_TEXTURE_2D);pActiveTexture(0x84C0);}
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);
 float power=std::clamp(.20f+.42f*sunWarm+.68f*(1.0f-daylight),.12f,1.0f);
 glBegin(GL_TRIANGLES);
 for(int i=0;i<lightCount;++i){
  const float*L=&lightsW[i*6];float x=L[0],z=L[2];
  float dx=x-camX,dz=z-camZ;if(dx*dx+dz*dz>40.0f*40.0f)continue;
  float y=snowSurface(x,z)+.024f,h=L[1]-y;
  float radius=h>2.65f?2.48f:(h>1.45f?1.98f:1.62f);
  float pulse=.975f+.025f*std::sin(gTime*2.0f+float(i)*1.713f)+.010f*std::sin(gTime*7.1f+float(i)*3.7f);
  float alpha=(h>2.65f?.118f:.086f)*power*pulse;
  for(int j=0;j<20;++j){
   float a0=2.0f*PI*float(j)/20.0f,a1=2.0f*PI*float(j+1)/20.0f;
   glColor4f(L[3],L[4]*.78f,L[5]*.56f,alpha);glVertex3f(x,y,z);
   glColor4f(L[3],L[4]*.70f,L[5]*.48f,0.0f);glVertex3f(x+std::cos(a0)*radius,y,z+std::sin(a0)*radius);
   glColor4f(L[3],L[4]*.70f,L[5]*.48f,0.0f);glVertex3f(x+std::cos(a1)*radius,y,z+std::sin(a1)*radius);
  }
 }
 glEnd();
 glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);glPopAttrib();
}
static void drawChimneySmoke(){
 if(interiorActive)return;
 glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_DEPTH_BUFFER_BIT|GL_TEXTURE_BIT);
 glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_TEXTURE_2D);
 if(pActiveTexture){pActiveTexture(K_TEXTURE1);glDisable(GL_TEXTURE_2D);pActiveTexture(0x84C0);}
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
 for(int i=0;i<NH;++i){
  const House&H=houses[i];float yaw=houseYaw(i),lx=H.w*.26f,lz=-H.d*.12f;
  float x=H.x+std::cos(yaw)*lx+std::sin(yaw)*lz,z=H.z-std::sin(yaw)*lx+std::cos(yaw)*lz;
  float baseY=snowSurface(H.x,H.z)+.38f+H.h+1.65f*.70f+1.52f;
  for(int p=0;p<3;++p){
   float phase=std::fmod(gTime*.22f+float(i)*.39f+float(p)*.34f,1.0f);
   float drift=phase*(.20f+windStrength*.24f),ss=.075f+phase*.10f;
   float alpha=.17f*(1.0f-phase);
   float sx=x+windX*phase*.20f+std::sin(gTime*.72f+float(i+p))*drift;
   float sz=z+windZ*phase*.20f+std::cos(gTime*.61f+float(i+p)*1.3f)*drift*.45f;
   drawListScaled(listSphereLo,sx,baseY+phase*1.18f,sz,ss,ss*1.28f,ss,.72f,.78f,.88f,alpha);
  }
 }
 glDepthMask(GL_TRUE);glPopAttrib();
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
 beginOverlay(true);
 glColor4f(.28f,.78f,.42f,a*(.055f+.035f*pulse));promptRoundRect(cx-panelW*.5f-7,cy-panelH*.5f-7,cx+panelW*.5f+7,cy+panelH*.5f+7,18.0f);
 glColor4f(.035f,.055f,.052f,a*.88f);promptRoundRect(cx-panelW*.5f,cy-panelH*.5f,cx+panelW*.5f,cy+panelH*.5f,14.0f);
 glColor4f(.18f,.72f,.34f,a*(.22f+.16f*pulse));glBegin(GL_TRIANGLE_FAN);glVertex2f(cx-66,cy);
 for(int i=0;i<=24;++i){float t=2.0f*PI*i/24.0f;glVertex2f(cx-66+19.0f*std::cos(t),cy+19.0f*std::sin(t));}glEnd();
 glColor4f(.18f,.62f,.31f,a);glBegin(GL_TRIANGLE_FAN);glVertex2f(cx-66,cy);
 for(int i=0;i<=24;++i){float t=2.0f*PI*i/24.0f;glVertex2f(cx-66+15.0f*std::cos(t),cy+15.0f*std::sin(t));}glEnd();
 glColor4f(1.0f,.98f,.91f,a);glListBase(subtitleFont);glRasterPos2f(cx-70,cy-5);glCallLists(1,GL_UNSIGNED_BYTE,"A");
 glColor4f(.94f,.93f,.86f,a);glRasterPos2f(cx-40,cy-5);glCallLists((GLsizei)std::strlen(label),GL_UNSIGNED_BYTE,label);
 endOverlay();
}
static void drawClockOverlay(){
 if(!subtitleFont||inventoryAnim>.01f)return;
 int hh=int(worldHour),mm=int((worldHour-hh)*60.0f);char clock[64];std::sprintf(clock,"DAY %02d   %02d:%02d",dayNumber,hh,mm);
 beginOverlay(false);
 glColor4f(.015f,.02f,.025f,.62f);glBegin(GL_QUADS);glVertex2f(width-190,height-42);glVertex2f(width-18,height-42);glVertex2f(width-18,height-12);glVertex2f(width-190,height-12);glEnd();
 glColor3f(.88f,.88f,.82f);glListBase(subtitleFont);glRasterPos2f(width-178,height-32);glCallLists((GLsizei)std::strlen(clock),GL_UNSIGNED_BYTE,clock);
 endOverlay();
}

struct PanelView{float clearR,clearG,clearB,fov,cameraY,cameraZ,pitch,ambientR,ambientG,ambientB,diffuseR,diffuseG,diffuseB,lightX,lightY,lightZ;};
static DZ_NOINLINE void beginPanelScene(int panelX,int panelW,int viewH,const PanelView&v);
static DZ_NOINLINE void endPanelScene();
static void renderConversationPanel(){
 if(conversationAnim<.002f||conversationNPC<0)return;
 const int panelW=std::max(1,int(width*.44f)),panelX=width-int(panelW*conversationAnim),viewH=std::max(1,int(height*.72f));
 static const PanelView view={.055f,.066f,.065f,24.0f,-1.28f,-5.4f,0.0f,.72f,.68f,.60f,.94f,.87f,.76f,-2.0f,5.0f,4.0f};
 beginPanelScene(panelX,panelW,viewH,view);
 const TownNPC&n=townNPCs[conversationNPC];drawRigCharacter(n.species,0,0,0,0,0,0,0,1,conversationTime,-1,0);
 endPanelScene();
 glColor4f(.018f,.025f,.026f,.94f);glBegin(GL_QUADS);glVertex2f(0,0);glVertex2f(width,0);glVertex2f(width,height*.285f);glVertex2f(0,height*.285f);glEnd();glColor4f(.68f,.53f,.36f,.95f);glBegin(GL_QUADS);glVertex2f(0,height*.285f-4);glVertex2f(width,height*.285f-4);glVertex2f(width,height*.285f);glVertex2f(0,height*.285f);glEnd();
 if(subtitleFont){glListBase(subtitleFont);const char* title=tvText+DIALOG_TEXT_OFFSETS[0];glColor3f(.78f,.66f,.49f);glRasterPos2f(34,height*.235f);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);
  const char* lines[3]={tvText+DIALOG_TEXT_OFFSETS[1],tvText+DIALOG_TEXT_OFFSETS[2],tvText+DIALOG_TEXT_OFFSETS[3]};const char* reply=conversationReply==0?tvText+DIALOG_TEXT_OFFSETS[4]:(conversationReply==1?tvText+DIALOG_TEXT_OFFSETS[5]:nullptr);
  if(reply){glColor3f(.94f,.89f,.78f);glRasterPos2f(34,height*.185f);glCallLists((GLsizei)std::strlen(reply),GL_UNSIGNED_BYTE,reply);}
  for(int i=0;i<3;++i){float y=height*(.125f-i*.042f);bool sel=i==conversationChoice;glColor3f(sel?.98f:.58f,sel?.84f:.62f,sel?.63f:.42f);char mark[2]={sel?'>':' ',0};glRasterPos2f(38,y);glCallLists(1,GL_UNSIGNED_BYTE,mark);glRasterPos2f(58,y);glCallLists((GLsizei)std::strlen(lines[i]),GL_UNSIGNED_BYTE,lines[i]);}
  glColor3f(.58f,.64f,.60f);const char* hint=tvText+DIALOG_TEXT_OFFSETS[6];glRasterPos2f(34,20);glCallLists((GLsizei)std::strlen(hint),GL_UNSIGNED_BYTE,hint);
 }
 endOverlay();
}

static DZ_NOINLINE void beginPanelScene(int panelX,int panelW,int viewH,const PanelView&v){
 glPushAttrib(GL_ALL_ATTRIB_BITS);glEnable(GL_SCISSOR_TEST);glScissor(panelX,0,panelW,height);glViewport(panelX,0,panelW,viewH);
 glClearColor(v.clearR,v.clearG,v.clearB,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glDisable(GL_FOG);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);if(pUseProgram)pUseProgram(0);
 float aspect=float(panelW)/float(viewH),top=.5f*std::tan(v.fov*PI/180.0f);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glFrustum(-top*aspect,top*aspect,-top,top,.25,40);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glTranslatef(0,v.cameraY,v.cameraZ);if(v.pitch!=0)glRotatef(v.pitch,1,0,0);
 glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 GLfloat amb[4]={v.ambientR,v.ambientG,v.ambientB,1},dif[4]={v.diffuseR,v.diffuseG,v.diffuseB,1},lp[4]={v.lightX,v.lightY,v.lightZ,1};
 glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);glLightfv(GL_LIGHT0,GL_POSITION,lp);
}
static DZ_NOINLINE void endPanelScene(){
 glDisable(GL_LIGHTING);glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopMatrix();
 glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);glDisable(GL_SCISSOR_TEST);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,0,height,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}
static void renderInventoryPanel(){
 if(inventoryAnim<.002f)return;
 const int panelW=std::max(1,int(width*.44f)),panelX=width-int(panelW*inventoryAnim);
 static const PanelView view={.055f,.067f,.066f,27.0f,-.32f,-8.1f,17.0f,.70f,.65f,.57f,.92f,.84f,.72f,-2.0f,6.0f,4.0f};
 beginPanelScene(panelX,panelW,height,view);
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
 endPanelScene();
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
  glEnable(GL_LIGHTING);glCallList(listTerrain);drawSnowTrail();drawWorld();glDisable(GL_LIGHTING);drawLampGroundGlow();drawChimneySmoke();glDisable(GL_FOG);renderInventoryPanel();renderConversationPanel();renderTownPanels();return;
 }
 ensureTargets();
 const float sl=std::sqrt(sunX*sunX+sunY*sunY+sunZ*sunZ),sx=sunX/sl,sy=sunY/sl,sz=sunZ/sl;
 const float pitchR=CAM_PITCH*PI/180,dist=cameraViewH*1.0f,tgtY=terrainHeight(camX,camZ)+.9f+camRunBob;
 // ---- light matrix (texel-snapped so shadows don't shimmer)
GLfloat lightVP[16],lightVP2[16];
 auto buildLight=[&](float half,float eyeDist,float zfar,GLfloat*out){
  GLfloat proj[16];
  float fx=-sx,fy=-sy,fz=-sz;float rx=fz,rz=-fx,rl=std::sqrt(rx*rx+rz*rz);rx/=rl;rz/=rl;
  float ux=-rz*fy,uy=rz*fx-rx*fz,uz=rx*fy;
  float texel=2*half/SHADOW_SIZE,tx=camX,ty=tgtY,tz=camZ;
  float lx=rx*tx+rz*tz,ly=ux*tx+uy*ty+uz*tz;
  float dl=std::floor(lx/texel+.5f)*texel-lx,du=std::floor(ly/texel+.5f)*texel-ly;
  tx+=rx*dl+ux*du;ty+=uy*du;tz+=rz*dl+uz*du;
  float ex=tx+sx*eyeDist,ey=ty+sy*eyeDist,ez=tz+sz*eyeDist;
  GLfloat view[16]={rx,ux,-fx,0, 0,uy,-fy,0, rz,uz,-fz,0, 0,0,0,1};
  view[12]=-(rx*ex+0*ey+rz*ez);view[13]=-(ux*ex+uy*ey+uz*ez);view[14]=(fx*ex+fy*ey+fz*ez);
  glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(-half,half,-half,half,1,zfar);glGetFloatv(GL_PROJECTION_MATRIX,proj);glPopMatrix();
  matMul(proj,view,out);
 };
 SHADOW_HALF=std::clamp(cameraViewH*1.6f,15.0f,28.0f); // near cascade follows the zoom: close-ups get finer texels
 buildLight(SHADOW_HALF,40.0f,90.0f,lightVP);
 buildLight(SHADOW_FAR_HALF,70.0f,150.0f,lightVP2);
  // Cache the world-space shadow maps. They are refreshed only after meaningful camera/sun movement;
 // the cached light matrices stay paired with the cached depth textures between updates.
 const float nearMoveX=camX-nearShadowX,nearMoveZ=camZ-nearShadowZ;
 const float nearSunDX=sx-nearSunX,nearSunDY=sy-nearSunY,nearSunDZ=sz-nearSunZ;
 const float farMoveX=camX-farShadowX,farMoveZ=camZ-farShadowZ;
 const float farSunDX=sx-farSunX,farSunDY=sy-farSunY,farSunDZ=sz-farSunZ;
 bool refreshNear=shadowsOn&&(!shadowNearValid||!shadowCacheWasEnabled||
  nearMoveX*nearMoveX+nearMoveZ*nearMoveZ>0.30f*0.30f||
  std::fabs(tgtY-nearShadowY)>0.22f||std::fabs(SHADOW_HALF-nearShadowHalf)>0.20f||
  nearSunDX*nearSunDX+nearSunDY*nearSunDY+nearSunDZ*nearSunDZ>0.0012f*0.0012f);
 bool refreshFar=shadowFbo2&&shadowsOn&&(!shadowFarValid||!shadowCacheWasEnabled||
  farMoveX*farMoveX+farMoveZ*farMoveZ>2.2f*2.2f||
  farSunDX*farSunDX+farSunDY*farSunDY+farSunDZ*farSunDZ>0.0045f*0.0045f);
 if(!shadowsOn)shadowCacheWasEnabled=false;else shadowCacheWasEnabled=true;
 if(shadowsOn&&!refreshNear&&shadowNearValid)memcpy(lightVP,cachedShadowVP,sizeof(lightVP));
 if(shadowsOn&&!refreshFar&&shadowFarValid)memcpy(lightVP2,cachedShadowVP2,sizeof(lightVP2));
 if(refreshNear){
  pBindFramebuffer(K_FB,shadowFbo);glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);
  glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
  glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glClearDepth(1.0);glClear(GL_DEPTH_BUFFER_BIT);
  pUseProgram(progDepth);pUniformMatrix4fv(pGetUniformLocation(progDepth,"uLight"),1,GL_FALSE,lightVP);
  glMatrixMode(GL_MODELVIEW);glLoadIdentity();glCallList(listWorld);
  renderingShadowPass=true;drawCharacters();renderingShadowPass=false;pUseProgram(0);
  memcpy(cachedShadowVP,lightVP,sizeof(lightVP));shadowNearValid=true;
  nearShadowX=camX;nearShadowY=tgtY;nearShadowZ=camZ;nearShadowHalf=SHADOW_HALF;
  nearSunX=sx;nearSunY=sy;nearSunZ=sz;
 }
 if(refreshFar){
  pBindFramebuffer(K_FB,shadowFbo2);glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);
  glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
  glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glClearDepth(1.0);glClear(GL_DEPTH_BUFFER_BIT);
  pUseProgram(progDepth);pUniformMatrix4fv(pGetUniformLocation(progDepth,"uLight"),1,GL_FALSE,lightVP2);
  glMatrixMode(GL_MODELVIEW);glLoadIdentity();glCallList(listWorld);pUseProgram(0);
  memcpy(cachedShadowVP2,lightVP2,sizeof(lightVP2));shadowFarValid=true;
  farShadowX=camX;farShadowZ=camZ;farSunX=sx;farSunY=sy;farSunZ=sz;
 }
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
 pUniform1f(pGetUniformLocation(progSky,"uDaylight"),daylight);pUniform1f(pGetUniformLocation(progSky,"uWarmth"),sunWarm);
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
 matMul(lightVP,inv,lm);GLfloat lm2[16];matMul(lightVP2,inv,lm2);memcpy(gLm2,lm2,sizeof(lm2));gCamY=inv[13];
 pUseProgram(progLit);
 pUniformMatrix4fv(pGetUniformLocation(progLit,"uLight"),1,GL_FALSE,lm);pUniformMatrix4fv(pGetUniformLocation(progLit,"uLight2"),1,GL_FALSE,lm2);
 pUniform1i(pGetUniformLocation(progLit,"uShadow2"),2);
 if(pActiveTexture){pActiveTexture(0x84C2);glBindTexture(GL_TEXTURE_2D,shadowTex2);pActiveTexture(0x84C0);}
 float ld[3],uv[3];rotV(mv,sx,sy,sz,ld);rotV(mv,0,1,0,uv);
 pUniform3f(pGetUniformLocation(progLit,"uLightDir"),ld[0],ld[1],ld[2]);pUniform3f(pGetUniformLocation(progLit,"uUp"),uv[0],uv[1],uv[2]);
 pUniform2f(pGetUniformLocation(progLit,"uSnap"),PSX_VIRT_H*.5f*aspect,PSX_VIRT_H*.5f);
 pUniform3f(pGetUniformLocation(progLit,"uFogCol"),FOG_COL[0],FOG_COL[1],FOG_COL[2]);
 pUniform1f(pGetUniformLocation(progLit,"uDaylight"),daylight);pUniform1f(pGetUniformLocation(progLit,"uWarmth"),sunWarm);
 pUniform1i(pGetUniformLocation(progLit,"uUseShadow"),shadowsOn?1:0);pUniform1f(pGetUniformLocation(progLit,"uFogDen"),.0098f+.0040f*(1.0f-daylight));pUniform1f(pGetUniformLocation(progLit,"uTime"),gTime);
 pUniform1f(pGetUniformLocation(progLit,"uShadowTexel"),1.0f/SHADOW_SIZE);pUniform1i(pGetUniformLocation(progLit,"uShadow"),0);pUniform1i(pGetUniformLocation(progLit,"uAlbedo"),1);
 // nearest 8 lights, converted to view space and projected for screen-space shafts.
 float screenGlowPos[24]{},screenGlowCol[24]{};float lampScr[24]{};
 {
  int n=lightCount;bool used[96]={};float lp[24]{},lc[24]{};
  for(int k=0;k<8&&k<n;++k){
   int best=-1;float bestD=1.0e30f;
   for(int i=0;i<n;++i)if(!used[i]){float dx=lightsW[i*6]-camX,dz=lightsW[i*6+2]-camZ,d2=dx*dx+dz*dz;if(d2<bestD){bestD=d2;best=i;}}
   if(best<0)break;used[best]=true;const float*L=&lightsW[best*6];
   lp[k*3]=mv[0]*L[0]+mv[4]*L[1]+mv[8]*L[2]+mv[12];lp[k*3+1]=mv[1]*L[0]+mv[5]*L[1]+mv[9]*L[2]+mv[13];lp[k*3+2]=mv[2]*L[0]+mv[6]*L[1]+mv[10]*L[2]+mv[14];
   float fl=1.0f;lc[k*3]=L[3]*fl;lc[k*3+1]=L[4]*fl;lc[k*3+2]=L[5]*fl;
   float vz=lp[k*3+2];
   if(k<8&&vz<-.5f){
    float nx=lp[k*3]/(-vz*tanH*aspect),ny=lp[k*3+1]/(-vz*tanH);
    float u=.5f+.5f*nx,v=.5f+.5f*ny;
    if(u>-.15f&&u<1.15f&&v>-.15f&&v<1.15f){
     screenGlowPos[k*3]=u;screenGlowPos[k*3+1]=v;screenGlowPos[k*3+2]=1.0f;
     float nightBoost=.28f+.72f*(1.0f-daylight);
     screenGlowCol[k*3]=L[3]*nightBoost;screenGlowCol[k*3+1]=L[4]*nightBoost;screenGlowCol[k*3+2]=L[5]*nightBoost;
    }
   }
  }
  pUniform3fv(pGetUniformLocation(progLit,"uLampPos"),8,lp);pUniform3fv(pGetUniformLocation(progLit,"uLampCol"),8,lc);
  memcpy(gLampE,lp,sizeof(lp));memcpy(gLampC,lc,sizeof(lc));gLampN=std::min(n,8);{float sd[3];rotV(mv,sx,sy,sz,sd);memcpy(gSunE,sd,sizeof(sd));float uu[3];rotV(mv,0,1,0,uu);memcpy(gUpE,uu,sizeof(uu));}
 }
 glBindTexture(GL_TEXTURE_2D,shadowTex);
 GLint modeLoc=pGetUniformLocation(progLit,"uMode");
 pUniform1i(modeLoc,1);glCallList(listTerrain);
 pUniform1i(modeLoc,0);drawSnowTrail();furShellsReady=(furLocShell>=0);drawWorld();furShellsReady=false;
 pUseProgram(0);drawLampGroundGlow();drawChimneySmoke();drawBreath();pUseProgram(progLit);
 pUniform1i(modeLoc,2);drawFlakes();
 pUseProgram(0);
 // ---- post: nearest-neighbour upscale, bloom, grade, dither
 pBindFramebuffer(K_FB,0);glViewport(0,0,width,height);glDisable(GL_DEPTH_TEST);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 pUseProgram(progPost);glBindTexture(GL_TEXTURE_2D,rtColor);
 if(pActiveTexture){pActiveTexture(K_TEXTURE1);glBindTexture(GL_TEXTURE_2D,rtDepth);pActiveTexture(0x84C0);}
 pUniform1i(pGetUniformLocation(progPost,"uTex"),0);pUniform1i(pGetUniformLocation(progPost,"uDepth"),1);pUniform2f(pGetUniformLocation(progPost,"uTanA"),tanH*aspect,tanH);
 if(pActiveTexture){pActiveTexture(0x84C2);glBindTexture(GL_TEXTURE_2D,shadowTex2);pActiveTexture(0x84C0);}
 pUniform1i(pGetUniformLocation(progPost,"uShadow2"),2);pUniformMatrix4fv(pGetUniformLocation(progPost,"uLm2"),1,GL_FALSE,gLm2);
 pUniform3f(pGetUniformLocation(progPost,"uSunE"),gSunE[0],gSunE[1],gSunE[2]);pUniform3f(pGetUniformLocation(progPost,"uUpE"),gUpE[0],gUpE[1],gUpE[2]);
 {const float w=sunWarm;pUniform3f(pGetUniformLocation(progPost,"uSunCol"),1.0f,.88f-.20f*w,.66f-.30f*w);}
 pUniform1f(pGetUniformLocation(progPost,"uCamY"),gCamY);pUniform1f(pGetUniformLocation(progPost,"uDay"),daylight);pUniform1f(pGetUniformLocation(progPost,"uVolOn"),shadowsOn?1.0f:0.0f);
 pUniform3fv(pGetUniformLocation(progPost,"uLampE"),6,gLampE);pUniform3fv(pGetUniformLocation(progPost,"uLampC"),6,gLampC);
 pUniform2f(pGetUniformLocation(progPost,"uRes"),float(rtW),float(rtH));pUniform1f(pGetUniformLocation(progPost,"uTime"),gTime);
 pUniform3fv(pGetUniformLocation(progPost,"uGlowPos"),8,screenGlowPos);
 pUniform3fv(pGetUniformLocation(progPost,"uGlowCol"),8,screenGlowCol);
 glBegin(GL_QUADS);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);glEnd();
 pUseProgram(0);glEnable(GL_DEPTH_TEST);renderInventoryPanel();renderConversationPanel();renderTownPanels();
}

static void renderTownPanels(){
 if((!boardOpen&&!cafeMenuOpen)||!subtitleFont)return;beginOverlay(true);float x0=width*.20f,x1=width*.80f,y0=height*.19f,y1=height*.81f;glColor4f(.035f,.045f,.043f,.94f);glBegin(GL_QUADS);glVertex2f(x0,y0);glVertex2f(x1,y0);glVertex2f(x1,y1);glVertex2f(x0,y1);glEnd();glColor3f(.78f,.58f,.34f);glLineWidth(3);glBegin(GL_LINE_LOOP);glVertex2f(x0,y0);glVertex2f(x1,y0);glVertex2f(x1,y1);glVertex2f(x0,y1);glEnd();glListBase(subtitleFont);
 if(boardOpen){const char* title="TOWN NOTICEBOARD";glColor3f(.96f,.86f,.68f);glRasterPos2f(x0+28,y1-42);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);const char* items[3]={"LOST MITTEN - RETURN TO THE CAFE","HELP SET UP THE NEW CAFE","CLEAR SNOW AROUND THE PLAZA BENCHES"};for(int i=0;i<3;++i){float y=y1-112-i*62;glColor4f(.78f,.67f,.51f,.20f);glBegin(GL_QUADS);glVertex2f(x0+22,y-14);glVertex2f(x1-22,y-14);glVertex2f(x1-22,y+26);glVertex2f(x0+22,y+26);glEnd();glColor3f(i==boardSelection?1.0f:.72f,i==boardSelection?.88f:.76f,i==boardSelection?.66f:.68f);glRasterPos2f(x0+36,y);char mark[2]={i==boardSelection?'>':' ',0};glCallLists(1,GL_UNSIGNED_BYTE,mark);glRasterPos2f(x0+58,y);glCallLists((GLsizei)std::strlen(items[i]),GL_UNSIGNED_BYTE,items[i]);if(boardAccepted[i]){const char* tag="PINNED";glColor3f(.55f,.82f,.58f);glRasterPos2f(x1-92,y);glCallLists(6,GL_UNSIGNED_BYTE,tag);}}}
 else{const char* title="THE LITTLE TOWN CAFE";glColor3f(.96f,.86f,.68f);glRasterPos2f(x0+28,y1-42);glCallLists((GLsizei)std::strlen(title),GL_UNSIGNED_BYTE,title);const char* items[4]={"FILTER COFFEE       3 COINS","HOT CHOCOLATE       4 COINS","CINNAMON BUN        3 COINS","TEA                 2 COINS"};for(int i=0;i<4;++i){float y=y1-112-i*54;glColor3f(i==cafeMenuSelection?1.0f:.75f,i==cafeMenuSelection?.88f:.76f,i==cafeMenuSelection?.66f:.68f);glRasterPos2f(x0+42,y);char mark[2]={i==cafeMenuSelection?'>':' ',0};glCallLists(1,GL_UNSIGNED_BYTE,mark);glRasterPos2f(x0+68,y);glCallLists((GLsizei)std::strlen(items[i]),GL_UNSIGNED_BYTE,items[i]);}const char* note="MENU PREVIEW - ORDERING COMES LATER";glColor3f(.62f,.70f,.63f);glRasterPos2f(x0+30,y0+28);glCallLists((GLsizei)std::strlen(note),GL_UNSIGNED_BYTE,note);}
 const char* hint=boardOpen?"DPAD / ARROWS SELECT    A / ENTER PIN    B CLOSE":"DPAD / ARROWS SELECT    B CLOSE";glColor3f(.62f,.70f,.63f);glRasterPos2f(x0+28,y0+12);glCallLists((GLsizei)std::strlen(hint),GL_UNSIGNED_BYTE,hint);endOverlay();
}
#undef DZ_NOINLINE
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
 float dawn= sstep(5.4f,6.8f,worldHour)*(1.0f-sstep(8.0f,9.5f,worldHour));
 float dusk= sstep(16.0f,17.5f,worldHour)*(1.0f-sstep(19.0f,20.5f,worldHour));
 sunWarm=std::clamp(std::max(dawn,dusk),0.0f,1.0f);
 float night=1.0f-daylight;
 FOG_COL[0]=.80f*daylight+.09f*night+.08f*sunWarm;
 FOG_COL[1]=.88f*daylight+.10f*night+.025f*sunWarm;
 FOG_COL[2]=.97f*daylight+.22f*night-.035f*sunWarm;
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
 buildProceduralTextures();
 loadShopSignTexture();
 buildCharacterMeshes();
 buildPropMeshes();
 buildSnowSheet();
 buildWorld();
 if(ok){
  // Shaders in this source are raw NUL-terminated GLSL strings, not packed byte arrays.
  progLit=makeProgram(LIT_VS,LIT_FS);progDepth=makeProgram(DEPTH_VS,DEPTH_FS);progSky=makeProgram(SKY_VS,SKY_FS);progPost=makeProgram(POST_VS,POST_FS);
  if(progLit&&progDepth&&progSky&&progPost){
   furLocShell=pGetUniformLocation(progLit,"uFurShell");furLocLen=pGetUniformLocation(progLit,"uFurLen");furLocMask=pGetUniformLocation(progLit,"uFurMask");
   furLocSc=pGetUniformLocation(progLit,"uFurSc");furLocSeed=pGetUniformLocation(progLit,"uFurSeed");
   pGenFramebuffers(1,&shadowFbo);glGenTextures(1,&shadowTex);glBindTexture(GL_TEXTURE_2D,shadowTex);
   glTexImage2D(GL_TEXTURE_2D,0,K_DEPTH24,SHADOW_SIZE,SHADOW_SIZE,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812D);
   const GLfloat shadowBorder[4]={1.0f,1.0f,1.0f,1.0f};glTexParameterfv(GL_TEXTURE_2D,0x1004,shadowBorder);
   glTexParameteri(GL_TEXTURE_2D,0x884C,0);
   pBindFramebuffer(K_FB,shadowFbo);glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
   pFramebufferTexture2D(K_FB,K_DEPTH_ATT,GL_TEXTURE_2D,shadowTex,0);
   fancy=pCheckFramebufferStatus(K_FB)==K_FB_OK;pBindFramebuffer(K_FB,0);
   if(fancy){
    pGenFramebuffers(1,&shadowFbo2);glGenTextures(1,&shadowTex2);glBindTexture(GL_TEXTURE_2D,shadowTex2);
    glTexImage2D(GL_TEXTURE_2D,0,K_DEPTH24,SHADOW_SIZE,SHADOW_SIZE,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812D);
    const GLfloat sb2[4]={1.0f,1.0f,1.0f,1.0f};glTexParameterfv(GL_TEXTURE_2D,0x1004,sb2);glTexParameteri(GL_TEXTURE_2D,0x884C,0);
    pBindFramebuffer(K_FB,shadowFbo2);glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
    pFramebufferTexture2D(K_FB,K_DEPTH_ATT,GL_TEXTURE_2D,shadowTex2,0);
    if(pCheckFramebufferStatus(K_FB)!=K_FB_OK){shadowFbo2=0;}
    pBindFramebuffer(K_FB,0);
   }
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
  if(w=='P')pixMode=(pixMode+1)%4;              // cycle internal resolution: 360 / 540 / 1080 / native
  if(w=='O')shadowsOn=!shadowsOn;                // toggle soft shadows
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
