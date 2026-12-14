#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <gl/GL.h>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include <commctrl.h>

#pragma comment(lib,"opengl32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")

static HWND wnd; static HDC dc; static HGLRC rc; static bool alive=true,keys[256]{};
static int ww=1280,wh=720;
static float px=0,pz=0,py=1.68f,yaw=0,pitch=0,velX=0,velZ=0;
static float bob=0,roll=0,headX=0,headY=0,prevYaw=0,prevPitch=0,clockSec=0;
static bool captured=false,firstMouse=true; static int mouseX=0,mouseY=0;
static LARGE_INTEGER timerFreq,lastTime;
static constexpr float PI=3.14159265358979323846f;
static constexpr int RW=640,RH=360;

typedef char GLchar;
#define GLFN(X) \
 X(void,GenFramebuffers,(GLsizei,GLuint*)) X(void,BindFramebuffer,(GLenum,GLuint)) \
 X(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint)) X(GLenum,CheckFramebufferStatus,(GLenum)) \
 X(void,GenRenderbuffers,(GLsizei,GLuint*)) X(void,BindRenderbuffer,(GLenum,GLuint)) \
 X(void,RenderbufferStorage,(GLenum,GLenum,GLsizei,GLsizei)) X(void,FramebufferRenderbuffer,(GLenum,GLenum,GLenum,GLuint)) \
 X(GLuint,CreateShader,(GLenum)) X(void,ShaderSource,(GLuint,GLsizei,const GLchar*const*,const GLint*)) \
 X(void,CompileShader,(GLuint)) X(void,GetShaderiv,(GLuint,GLenum,GLint*)) X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,GLchar*)) \
 X(GLuint,CreateProgram,(void)) X(void,AttachShader,(GLuint,GLuint)) X(void,LinkProgram,(GLuint)) \
 X(void,GetProgramiv,(GLuint,GLenum,GLint*)) X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,GLchar*)) \
 X(void,UseProgram,(GLuint)) X(GLint,GetUniformLocation,(GLuint,const GLchar*)) \
 X(void,Uniform1i,(GLint,GLint)) X(void,Uniform1f,(GLint,GLfloat)) X(void,Uniform2f,(GLint,GLfloat,GLfloat)) X(void,ActiveTexture,(GLenum))
#define DECL(ret,name,args) static ret (APIENTRY *p##name) args=nullptr;
GLFN(DECL)
static bool loadGL(void**p,const char*n){*p=(void*)wglGetProcAddress(n);return *p&&*p!=(void*)1&&*p!=(void*)2&&*p!=(void*)3&&*p!=(void*)-1;}
static constexpr GLenum FBO=0x8D40,COLOR0=0x8CE0,DEPTH=0x8D00,RENDERBUFFER=0x8D41,DEPTH24=0x81A6;
static GLuint fbo=0,sceneTex=0,depthBuf=0,postProgram=0,oldTex=0;
static bool postOK=false;
static int fxValues[9]={55,24,58,68,30,22,20,115,25};
static const char* fxNames[9]={"Pixelation","Chromatic aberration","Ordered dithering","Color depth","Vignette","Lens distortion","Film grain","Saturation","Motion blur"};
static const int fxMax[9]={100,100,100,100,100,100,100,200,100};
static HWND fxPanel=nullptr,fxLabels[9]{},fxSliders[9]{},fxTitle=nullptr,fxHint=nullptr;
static HBRUSH fxBrush=nullptr;
static bool fxOpen=false,fxDragging=false;
static int fxDragIndex=-1;
static GLuint fxFontBase=0;

static float clampf(float x,float a,float b){return std::max(a,std::min(b,x));}
static float smooth(float a,float b,float x){float t=clampf((x-a)/(b-a),0,1);return t*t*(3-2*t);}
static unsigned rng=0x91e10da5u;
static unsigned rnd(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static float noise(){return float(rnd()&65535)/65535.0f;}
static unsigned texHash(int x,int y,int seed){
 x=(x%16+16)%16;y=(y%16+16)%16;
 unsigned h=(unsigned)(x*0x45d9f3b+y*0x119de1f3+seed*0x3449);
 h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;return h;
}
static void makeTexture(GLuint &id,int seed,int kind){
 // Actual 16x16 texels: restrained concrete grain, tiny pores and sparse aggregate.
 unsigned char pix[16*16*4];
 const int bases[3]={121,108,128};
 for(int y=0;y<16;y++)for(int x=0;x<16;x++){
  unsigned h=texHash(x,y,seed),h2=texHash(x+5,y+11,seed+43),h3=texHash(x+9,y+3,seed+97);
  int shade=bases[kind]+int(h%11u)-5;
  if((h2%37u)==0u)shade-=9;
  if((h3%53u)==0u)shade+=6;
  if((h%127u)==0u)shade-=17;
  shade=std::max(72,std::min(154,shade));
  int i=(y*16+x)*4,warm=kind==1?-2:(kind==2?1:0);
  pix[i]=(unsigned char)shade;
  pix[i+1]=(unsigned char)std::max(0,std::min(255,shade+1+warm));
  pix[i+2]=(unsigned char)std::max(0,std::min(255,shade-2+warm));
  pix[i+3]=255;
 }
 glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,pix);
}
static GLuint wallTex,floorTex,ceilTex;
static void quad(float ax,float ay,float az,float bx,float by,float bz,float cx,float cy,float cz,float dx,float dy,float dz,float nx,float ny,float nz,float u,float v){
 glNormal3f(nx,ny,nz);glTexCoord2f(0,0);glVertex3f(ax,ay,az);glTexCoord2f(u,0);glVertex3f(bx,by,bz);
 glTexCoord2f(u,v);glVertex3f(cx,cy,cz);glTexCoord2f(0,v);glVertex3f(dx,dy,dz);
}
static void box(float x,float y,float z,float sx,float sy,float sz){
 float x0=x-sx*.5f,x1=x+sx*.5f,y0=y-sy*.5f,y1=y+sy*.5f,z0=z-sz*.5f,z1=z+sz*.5f;
 glBegin(GL_QUADS);
 // Each cuboid face receives the complete 16x16 concrete tile.
 quad(x0,y0,z1,x1,y0,z1,x1,y1,z1,x0,y1,z1,0,0,1,1,1);
 quad(x1,y0,z0,x0,y0,z0,x0,y1,z0,x1,y1,z0,0,0,-1,1,1);
 quad(x0,y0,z0,x0,y0,z1,x0,y1,z1,x0,y1,z0,-1,0,0,1,1);
 quad(x1,y0,z1,x1,y0,z0,x1,y1,z0,x1,y1,z1,1,0,0,1,1);
 quad(x0,y1,z1,x1,y1,z1,x1,y1,z0,x0,y1,z0,0,1,0,1,1);
 quad(x0,y0,z0,x1,y0,z0,x1,y0,z1,x0,y0,z1,0,-1,0,1,1);
 glEnd();
}
static void plane(float x0,float z0,float x1,float z1,float y,GLuint tex,float tile,float ny=1.0f){
 glBindTexture(GL_TEXTURE_2D,tex);glBegin(GL_QUADS);
 quad(x0,y,z0,x1,y,z0,x1,y,z1,x0,y,z1,0,ny,0,(x1-x0)*tile,(z1-z0)*tile);glEnd();
}
static void walls(){
 glEnable(GL_TEXTURE_2D);
 // Base concrete/mortar remains visible through the narrow joints.
 glColor3f(.42f,.43f,.41f);
 plane(-6,-6,6,6,0,floorTex,1.0f);
 plane(-6,-6,6,6,4.2f,ceilTex,1.0f,-1.0f);
 glBindTexture(GL_TEXTURE_2D,wallTex);glBegin(GL_QUADS);
 quad(-6,0,-6,6,0,-6,6,4.2f,-6,-6,4.2f,-6,0,0,1,8,6);
 quad(6,0,6,-6,0,6,-6,4.2f,6,6,4.2f,6,0,0,-1,8,6);
 quad(-6,0,6,-6,0,-6,-6,4.2f,-6,-6,4.2f,6,1,0,0,8,6);
 quad(6,0,-6,6,0,6,6,4.2f,6,6,4.2f,-6,-1,0,0,8,6);
 glEnd();
 // Floor/ceiling slabs in a 2m grid.
 glBindTexture(GL_TEXTURE_2D,floorTex);glColor3f(.84f,.85f,.82f);
 for(int z=0;z<6;z++)for(int x=0;x<6;x++)box(-5.0f+x*2.0f,.045f,-5.0f+z*2.0f,1.96f,.07f,1.96f);
 glBindTexture(GL_TEXTURE_2D,ceilTex);glColor3f(.91f,.92f,.89f);
 for(int z=0;z<6;z++)for(int x=0;x<6;x++)box(-5.0f+x*2.0f,4.16f,-5.0f+z*2.0f,1.96f,.08f,1.96f);
 // Individual near-cubic concrete blocks, offset by half a block every other course.
 glBindTexture(GL_TEXTURE_2D,wallTex);
 for(int row=0;row<4;row++){
  float cy=.525f+row*1.05f,shift=(row&1)?.5f:0.0f;
  for(int col=-1;col<=12;col++){
   float center=-5.5f+col+shift;
   float left=std::max(-6.0f,center-.485f),right=std::min(6.0f,center+.485f);
   float width=right-left-.025f;if(width<.08f)continue;
   float tint=.84f+float((row*7+col*3+80)%5)*.018f;
   glColor3f(tint,tint,tint);float cx=(left+right)*.5f;
   box(cx,cy,-5.91f,width,1.02f,.18f);
   box(cx,cy, 5.91f,width,1.02f,.18f);
   box(-5.91f,cy,cx,.18f,1.02f,width);
   box( 5.91f,cy,cx,.18f,1.02f,width);
  }
 }
 glDisable(GL_TEXTURE_2D);
 // Keep the three original ceiling lights.
 for(int i=0;i<3;i++){
  float x=(i-1)*3.3f;glPushMatrix();glTranslatef(x,4.105f,-.5f);
  glDisable(GL_LIGHTING);glColor3f(.92f,.88f,.72f);
  glBegin(GL_QUADS);glVertex3f(-.48f,0,-.18f);glVertex3f(.48f,0,-.18f);glVertex3f(.48f,0,.18f);glVertex3f(-.48f,0,.18f);glEnd();
  glEnable(GL_LIGHTING);glPopMatrix();
 }
}
static void shadowDisc(float x,float z,float rx,float rz,float alpha){
 glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glColor4f(.015f,.018f,.018f,alpha);glBegin(GL_TRIANGLE_FAN);glVertex3f(x,.012f,z);
 for(int i=0;i<=32;i++){float a=2*PI*i/32;glVertex3f(x+std::cos(a)*rx,.012f,z+std::sin(a)*rz);}glEnd();
 glDisable(GL_BLEND);glEnable(GL_LIGHTING);
}
static void castBoxShadow(float x,float z,float sx,float topY,float sz,float lx,float ly,float lz){
 float t=ly/(ly-topY),x0=x-sx*.5f,x1=x+sx*.5f,z0=z-sz*.5f,z1=z+sz*.5f;
 float ox[4]={x0,x1,x1,x0},oz[4]={z0,z0,z1,z1},qx[4],qz[4],cx=0,cz=0;
 for(int i=0;i<4;i++){qx[i]=lx+(ox[i]-lx)*t;qz[i]=lz+(oz[i]-lz)*t;cx+=qx[i]*.25f;cz+=qz[i]*.25f;}
 // Several translucent silhouettes approximate a soft penumbra without a shadow-map dependency.
 for(int layer=5;layer>=0;--layer){
  float expand=1.0f+layer*.075f,alpha=.018f+(5-layer)*.006f;
  glColor4f(.008f,.010f,.011f,alpha);glBegin(GL_TRIANGLE_FAN);glVertex3f(cx,.082f,cz);
  for(int i=0;i<=4;i++){int k=i&3;glVertex3f(cx+(qx[k]-cx)*expand,.082f,cz+(qz[k]-cz)*expand);}glEnd();
 }
}
static void props(){
 glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,wallTex);glColor3f(.86f,.87f,.84f);
 box(-3.85f,1.04f,-2.0f,.35f,2.0f,1.3f);
 box( 3.85f,1.04f, 2.2f,.35f,2.0f,1.3f);
 glDisable(GL_TEXTURE_2D);
 // Compact elongated workbench: warm thick top, four dark legs and a stretcher.
 glDisable(GL_LIGHTING);glColor3f(.34f,.23f,.14f);
 box(0,.94f,-2.75f,2.0f,.14f,.88f);
 glColor3f(.16f,.18f,.18f);
 for(int sx=-1;sx<=1;sx+=2)for(int sz=-1;sz<=1;sz+=2)
  box(sx*.82f,.50f,-2.75f+sz*.32f,.11f,.86f,.11f);
 box(0,.40f,-2.75f,1.68f,.09f,.08f);
 glEnable(GL_LIGHTING);
 glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);
 glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
 for(int i=0;i<3;i++){
  float lx=(i-1)*3.3f;
  castBoxShadow(-3.85f,-2.0f,.35f,2.0f,1.3f,lx,3.8f,-.5f);
  castBoxShadow(3.85f,2.2f,.35f,2.0f,1.3f,lx,3.8f,-.5f);
  castBoxShadow(0,-2.75f,2.0f,1.0f,.88f,lx,3.8f,-.5f);
 }
 glDepthMask(GL_TRUE);glDisable(GL_BLEND);glEnable(GL_LIGHTING);
}
static void setupLights(){
 glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_LIGHT1);glEnable(GL_LIGHT2);
 GLfloat amb[]={.105f,.112f,.108f,1},dif[]={.92f,.90f,.82f,1},pos0[]={-3.3f,3.8f,-.5f,1};
 glLightModelfv(GL_LIGHT_MODEL_AMBIENT,amb);
 glLightfv(GL_LIGHT0,GL_POSITION,pos0);glLightfv(GL_LIGHT0,GL_DIFFUSE,dif);glLightf(GL_LIGHT0,GL_CONSTANT_ATTENUATION,.55f);glLightf(GL_LIGHT0,GL_LINEAR_ATTENUATION,.085f);
 GLfloat p1[]={0,3.8f,-.5f,1},p2[]={3.3f,3.8f,-.5f,1},warm[]={.78f,.82f,.72f,1};
 glLightfv(GL_LIGHT1,GL_POSITION,p1);glLightfv(GL_LIGHT1,GL_DIFFUSE,warm);glLightf(GL_LIGHT1,GL_LINEAR_ATTENUATION,.085f);
 glLightfv(GL_LIGHT2,GL_POSITION,p2);glLightfv(GL_LIGHT2,GL_DIFFUSE,dif);glLightf(GL_LIGHT2,GL_LINEAR_ATTENUATION,.085f);
 glEnable(GL_COLOR_MATERIAL);glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 glEnable(GL_NORMALIZE);glShadeModel(GL_SMOOTH);
}
static GLuint shader(GLenum type,const char*src){
 GLuint s=pCreateShader(type);pShaderSource(s,1,&src,nullptr);pCompileShader(s);GLint ok=0;pGetShaderiv(s,0x8B81,&ok);if(!ok){char log[1024]{};pGetShaderInfoLog(s,1023,nullptr,log);OutputDebugStringA(log);return 0;}return s;
}
static void initPost(){
 void*ptr;
#define LOAD(n) if(!loadGL(&ptr,"gl" #n))return;memcpy(&p##n,&ptr,sizeof(ptr));
 LOAD(GenFramebuffers) LOAD(BindFramebuffer) LOAD(FramebufferTexture2D) LOAD(CheckFramebufferStatus)
 LOAD(GenRenderbuffers) LOAD(BindRenderbuffer) LOAD(RenderbufferStorage) LOAD(FramebufferRenderbuffer)
 LOAD(CreateShader) LOAD(ShaderSource) LOAD(CompileShader) LOAD(GetShaderiv) LOAD(GetShaderInfoLog)
 LOAD(CreateProgram) LOAD(AttachShader) LOAD(LinkProgram) LOAD(GetProgramiv) LOAD(GetProgramInfoLog)
 LOAD(UseProgram) LOAD(GetUniformLocation) LOAD(Uniform1i) LOAD(Uniform1f) LOAD(Uniform2f) LOAD(ActiveTexture)
#undef LOAD
 const char*vs="#version 120\nvarying vec2 uv;void main(){uv=gl_MultiTexCoord0.xy;gl_Position=gl_Vertex;}";
 const char*fs="#version 120\nuniform sampler2D scene;uniform sampler2D history;uniform vec2 resolution;uniform float motion;uniform float time;\nuniform float pixelation;uniform float chroma;uniform float dither;uniform float colorDepth;uniform float vignette;uniform float lens;uniform float grain;uniform float saturation;uniform float motionBlur;\nvarying vec2 uv;\nfloat bayer4(vec2 p){float x=mod(floor(p.x),4.0);float y=mod(floor(p.y),4.0);float a=mod(x+2.0*y,4.0);float b=mod(2.0*x+y,4.0);return (a*4.0+b)/16.0;}\nvoid main(){vec2 p=uv-.5;float r=dot(p,p);float edge=smoothstep(.18,.70,r);vec2 q=.5+p*(1.0+lens*.0010*r);\nvec2 grid=resolution*mix(1.0,.38,pixelation);q=(floor(q*grid)+.5)/grid;vec2 dir=normalize(p+vec2(.0001));float ca=chroma*.000022*(.25+edge);\nvec3 c;c.r=texture2D(scene,q+dir*ca).r;c.g=texture2D(scene,q).g;c.b=texture2D(scene,q-dir*ca).b;vec2 px=1.0/resolution;\nvec3 blur=(texture2D(scene,q+vec2(px.x,0)).rgb+texture2D(scene,q-vec2(px.x,0)).rgb+texture2D(scene,q+vec2(0,px.y)).rgb+texture2D(scene,q-vec2(0,px.y)).rgb)*.25;c=mix(c,blur,edge*.10);\nvec3 old=texture2D(history,q).rgb;c=mix(c,old,motion*motionBlur*.22);float gray=dot(c,vec3(.299,.587,.114));c=mix(vec3(gray),c,saturation);\nfloat levels=exp2(mix(8.0,4.0,colorDepth))-1.0;float threshold=bayer4(gl_FragCoord.xy)-.5;c+=threshold*dither*.035;c=floor(clamp(c,0.0,1.0)*levels+.5)/levels;\nfloat vig=1.0-smoothstep(.20,.78,r)*vignette*.42;c*=vig;float n=fract(sin(dot(floor(gl_FragCoord.xy)+vec2(time,time),vec2(12.9898,78.233)))*43758.5453)-.5;c+=n*grain*.016;\nfloat scan=0.994+0.006*sin(gl_FragCoord.y*3.14159);c*=mix(1.0,scan,pixelation*.55);gl_FragColor=vec4(clamp(c,0.0,1.0),1.0);}";
 GLuint a=shader(0x8B31,vs),b=shader(0x8B30,fs);if(!a||!b)return;
 postProgram=pCreateProgram();pAttachShader(postProgram,a);pAttachShader(postProgram,b);pLinkProgram(postProgram);GLint ok=0;pGetProgramiv(postProgram,0x8B82,&ok);if(!ok)return;
 glGenTextures(1,&sceneTex);glBindTexture(GL_TEXTURE_2D,sceneTex);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,RW,RH,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
 glGenTextures(1,&oldTex);glBindTexture(GL_TEXTURE_2D,oldTex);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,RW,RH,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
 pGenFramebuffers(1,&fbo);pBindFramebuffer(FBO,fbo);pFramebufferTexture2D(FBO,COLOR0,GL_TEXTURE_2D,sceneTex,0);
 pGenRenderbuffers(1,&depthBuf);pBindRenderbuffer(RENDERBUFFER,depthBuf);pRenderbufferStorage(RENDERBUFFER,DEPTH24,RW,RH);pFramebufferRenderbuffer(FBO,DEPTH,RENDERBUFFER,depthBuf);
 postOK=pCheckFramebufferStatus(FBO)==0x8CD5;pBindFramebuffer(FBO,0);
}
static void perspective(float fov,float aspect,float n,float f){
 float top=n*std::tan(fov*PI/360.0f),right=top*aspect;glFrustum(-right,right,-top,top,n,f);
}
static void drawScene(float dt){
 if(postOK)pBindFramebuffer(FBO,fbo);else {}
 glViewport(0,0,postOK?RW:ww,postOK?RH:wh);glClearColor(.055f,.065f,.062f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();perspective(82.0f,float(postOK?RW:ww)/float(postOK?RH:wh),.05f,40);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 float dirX=std::sin(yaw),dirZ=-std::cos(yaw);
 glRotatef(roll*3.0f,0,0,1);glRotatef(-(pitch*57.29578f+headY),1,0,0);glRotatef(-(yaw*57.29578f+headX),0,1,0);
 glTranslatef(-px,-py,-pz);
 setupLights();walls();props();
 glDisable(GL_LIGHTING);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 // subtle illuminated floor pools under the three ceiling fixtures
 for(int i=0;i<3;i++){float x=(i-1)*3.3f;glBegin(GL_TRIANGLE_FAN);glColor4f(.72f,.70f,.59f,.07f);glVertex3f(x,.018f,-.5f);for(int k=0;k<=24;k++){float a=2*PI*k/24;glColor4f(.65f,.67f,.59f,0);glVertex3f(x+std::cos(a)*1.5f,.018f,-.5f+std::sin(a)*1.5f);}glEnd();}
 glDisable(GL_BLEND);glEnable(GL_LIGHTING);
 if(postOK)pBindFramebuffer(FBO,0);
}
static void postProcess(float dt){
 glViewport(0,0,ww,wh);glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 if(postOK){
  pUseProgram(postProgram);pActiveTexture(0x84C0);glBindTexture(GL_TEXTURE_2D,sceneTex);pUniform1i(pGetUniformLocation(postProgram,"scene"),0);
  pActiveTexture(0x84C1);glBindTexture(GL_TEXTURE_2D,oldTex);pUniform1i(pGetUniformLocation(postProgram,"history"),1);
  pActiveTexture(0x84C0);pUniform2f(pGetUniformLocation(postProgram,"resolution"),(float)RW,(float)RH);
  pUniform1f(pGetUniformLocation(postProgram,"motion"),clampf(std::fabs(velX)+std::fabs(velZ),0,1));
  pUniform1f(pGetUniformLocation(postProgram,"time"),clockSec);
  pUniform1f(pGetUniformLocation(postProgram,"pixelation"),fxValues[0]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"chroma"),fxValues[1]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"dither"),fxValues[2]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"colorDepth"),fxValues[3]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"vignette"),fxValues[4]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"lens"),fxValues[5]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"grain"),fxValues[6]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"saturation"),fxValues[7]*.01f);
  pUniform1f(pGetUniformLocation(postProgram,"motionBlur"),fxValues[8]*.01f);
  glBegin(GL_QUADS);glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);glEnd();
  pUseProgram(0);
  glBindTexture(GL_TEXTURE_2D,oldTex);glCopyTexImage2D(GL_TEXTURE_2D,0,GL_RGB,0,0,RW,RH,0);
  pActiveTexture(0x84C0);
 }
 glEnable(GL_DEPTH_TEST);glEnable(GL_LIGHTING);
}
static void update(float dt){
 clockSec+=dt;
 float mx=0,mz=0;if(keys['W'])mz+=1;if(keys['S'])mz-=1;if(keys['D'])mx+=1;if(keys['A'])mx-=1;
 float l=std::sqrt(mx*mx+mz*mz);if(l>0){mx/=l;mz/=l;}
 float speed=keys[VK_SHIFT]?5.4f:2.8f;
 float fx=-std::sin(yaw),fz=-std::cos(yaw),rx=std::cos(yaw),rz=-std::sin(yaw);
 float tx=(fx*mz+rx*mx)*speed,tz=(fz*mz+rz*mx)*speed;
 float accel=1.0f-std::exp(-dt*12.0f);velX+=(tx-velX)*accel;velZ+=(tz-velZ)*accel;
 float nx=px+velX*dt,nz=pz+velZ*dt;
 if(std::fabs(nx+3.85f)<.48f&&std::fabs(nz+2.0f)<.93f)nx=px;
 if(std::fabs(nx-3.85f)<.48f&&std::fabs(nz-2.2f)<.93f)nx=px;
 if(std::fabs(nz+2.0f)<.93f&&std::fabs(nx+3.85f)<.48f)nz=pz;
 if(std::fabs(nz-2.2f)<.93f&&std::fabs(nx-3.85f)<.48f)nz=pz;
 // Keep the player outside the workbench footprint.
 if(std::fabs(nx)<1.12f&&std::fabs(nz+2.75f)<.66f)nx=px;
 if(std::fabs(nz+2.75f)<.66f&&std::fabs(nx)<1.12f)nz=pz;
 if(std::fabs(nx)<5.55f)px=nx;else velX=0;
 if(std::fabs(nz)<5.55f)pz=nz;else velZ=0;
 float moving=clampf(std::sqrt(velX*velX+velZ*velZ)/speed,0,1);
 bob+=(moving*(keys[VK_SHIFT]?13.0f:9.0f))*dt;
 float bobTarget=moving*(keys[VK_SHIFT]?.045f:.022f)*std::sin(bob);
 py=1.68f+bobTarget;
 float turn=clampf((yaw-prevYaw)*18.0f,-1,1);roll+=(turn-roll)*clampf(dt*8,0,1);roll*=.995f;
 headX+=(yaw-prevYaw)*-1.2f;
 headX*=std::exp(-dt*7);headY=0.0f;
 prevYaw=yaw;prevPitch=pitch;
}
static void toggleMouse(){
 captured=!captured;firstMouse=true;
 if(captured){RECT r;GetClientRect(wnd,&r);POINT c{(r.right-r.left)/2,(r.bottom-r.top)/2};ClientToScreen(wnd,&c);SetCursorPos(c.x,c.y);ShowCursor(FALSE);}
 else ShowCursor(TRUE);
}
static void createFxPanel(){
 // Use an OpenGL overlay instead of child HWND controls: the scene swaps its own backbuffer every frame.
 HFONT font=CreateFontA(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FF_DONTCARE,"Consolas");
 HGDIOBJ old=SelectObject(dc,font);
 fxFontBase=glGenLists(256);
 if(fxFontBase)wglUseFontBitmapsA(dc,0,256,fxFontBase);
 SelectObject(dc,old);DeleteObject(font);
 RegisterHotKey(wnd,1,MOD_NOREPEAT,VK_F1);
}
static void toggleFxPanel(){
 fxOpen=!fxOpen;fxDragging=false;
 if(fxOpen&&captured)toggleMouse();
 InvalidateRect(wnd,nullptr,FALSE);
}
static void fxRect(float x,float y,float w,float h,float r,float g,float b,float a){
 glColor4f(r,g,b,a);glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
}
static void fxText(float x,float y,const char* text){
 if(!fxFontBase)return;glColor3f(.88f,.91f,.86f);glRasterPos2f(x,y);glListBase(fxFontBase);glCallLists((GLsizei)std::strlen(text),GL_UNSIGNED_BYTE,text);
}
static void drawFxPanel(){
 if(!fxOpen)return;
 glPushAttrib(GL_ALL_ATTRIB_BITS);glDisable(GL_DEPTH_TEST);glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,ww,wh,0,-1,1);
 glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
 fxRect(12,12,370,472,.035f,.043f,.047f,.94f);
 fxRect(12,12,370,34,.10f,.13f,.14f,.98f);
 fxText(26,34,"PSX IMAGE SETTINGS  [F1 / P]");
 for(int i=0;i<9;i++){
  float y=65.0f+i*43.0f;
  char label[96];std::snprintf(label,sizeof(label),"%s  %d%%",fxNames[i],fxValues[i]);
  fxText(27,y,label);
  fxRect(27,y+9,330,7,.13f,.16f,.16f,1.0f);
  fxRect(27,y+9,330.0f*fxValues[i]/fxMax[i],7,.43f,.57f,.51f,1.0f);
  float knob=27.0f+330.0f*fxValues[i]/fxMax[i];
  fxRect(knob-3,y+5,6,15,.88f,.90f,.82f,1.0f);
 }
 fxText(27,461,"Drag sliders to tune. Click outside panel to resume.");
 glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}
static void changeFxFromMouse(int x){
 if(fxDragIndex<0||fxDragIndex>=9)return;
 float t=clampf((float)(x-27)/330.0f,0.0f,1.0f);
 fxValues[fxDragIndex]=(int)(t*fxMax[fxDragIndex]+.5f);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CLOSE:alive=false;PostQuitMessage(0);return 0;
 case WM_SIZE:ww=std::max(1,(int)LOWORD(l));wh=std::max(1,(int)HIWORD(l));return 0;
 case WM_HOTKEY:if(w==1){toggleFxPanel();return 0;}break;
 case WM_KEYDOWN:
  if(w=='P'&&!(l&(1L<<30))){toggleFxPanel();return 0;}
  if(w<256)keys[w]=true;
  if(w==VK_ESCAPE){if(fxOpen)toggleFxPanel();else if(captured)toggleMouse();else alive=false;}
  if(w=='F'&&!captured&&!fxOpen)toggleMouse();
  return 0;
 case WM_KEYUP:if(w<256)keys[w]=false;return 0;
 case WM_LBUTTONDOWN:
  if(fxOpen){int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);if(x>=20&&x<=365&&y>=72&&y<72+9*43){fxDragIndex=std::min(8,std::max(0,(y-72)/43));fxDragging=true;mouseY=y;changeFxFromMouse(x);}else if(!(x>=12&&x<=382&&y>=12&&y<=484)){toggleFxPanel();toggleMouse();}return 0;}
  if(!captured)toggleMouse();return 0;
 case WM_LBUTTONUP:fxDragging=false;fxDragIndex=-1;return 0;
 case WM_MOUSEMOVE:
  if(fxOpen&&fxDragging){mouseY=GET_Y_LPARAM(l);changeFxFromMouse(GET_X_LPARAM(l));return 0;}
  if(captured){int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);if(firstMouse){mouseX=x;mouseY=y;firstMouse=false;}int dx=x-mouseX,dy=y-mouseY;mouseX=x;mouseY=y;yaw-=dx*.0022f;pitch=clampf(pitch+dy*.0020f,-1.35f,1.35f);RECT r;GetClientRect(wnd,&r);POINT c{(r.right-r.left)/2,(r.bottom-r.top)/2};ClientToScreen(wnd,&c);SetCursorPos(c.x,c.y);mouseX=(r.right-r.left)/2;mouseY=(r.bottom-r.top)/2;}return 0;
 }
 return DefWindowProcA(h,m,w,l);
}
static bool initWindow(HINSTANCE inst){
 WNDCLASSA wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName="TinyRoomWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassA(&wc);
 RECT r{0,0,1280,720};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
 wnd=CreateWindowA(wc.lpszClassName,"TINYROOM // WASD move | mouse look | SHIFT run | F capture | F1 PSX settings | ESC",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);if(!wnd)return false;
 dc=GetDC(wnd);PIXELFORMATDESCRIPTOR pfd{sizeof(pfd),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,24,0,0,0,0,0,0,0,0,0,0,0,0,24,8,0,PFD_MAIN_PLANE,0,0,0,0};
 int pf=ChoosePixelFormat(dc,&pfd);if(!pf||!SetPixelFormat(dc,pf,&pfd))return false;
 rc=wglCreateContext(dc);if(!rc||!wglMakeCurrent(dc,rc))return false;
 ShowWindow(wnd,SW_SHOW);createFxPanel();return true;
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
 if(!initWindow(inst))return 1;
 makeTexture(wallTex,13,0);makeTexture(floorTex,29,1);makeTexture(ceilTex,51,2);initPost();
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_CULL_FACE);glClearDepth(1);
 QueryPerformanceFrequency(&timerFreq);QueryPerformanceCounter(&lastTime);
 while(alive){
  MSG msg;while(PeekMessageA(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)alive=false;TranslateMessage(&msg);DispatchMessageA(&msg);}
  LARGE_INTEGER now;QueryPerformanceCounter(&now);float dt=clampf(float(now.QuadPart-lastTime.QuadPart)/float(timerFreq.QuadPart),0,.05f);lastTime=now;
  update(dt);drawScene(dt);postProcess(dt);drawFxPanel();SwapBuffers(dc);
 }
 if(captured)ShowCursor(TRUE);UnregisterHotKey(wnd,1);if(fxFontBase)glDeleteLists(fxFontBase,256);wglMakeCurrent(nullptr,nullptr);wglDeleteContext(rc);ReleaseDC(wnd,dc);return 0;
}
