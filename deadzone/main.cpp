#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <gl/GL.h>
#include <cmath>
#include <cstdio>
#include <algorithm>

static HWND g_hwnd=nullptr;
static HDC g_dc=nullptr;
static HGLRC g_gl=nullptr;
static bool running=true;
static bool keys[256]{};
static int width=1280,height=720;
static float px=0.0f,pz=0.0f;
static float camX=0.0f,camZ=0.0f;
static GLuint floorTex=0,clothTex=0;
static float facing=0.0f;
static float walkTime=0.0f;
static float walkBlend=0.0f;
static LARGE_INTEGER freq,lastTick;

static constexpr float PI=3.1415926535f;

static void setColor(float r,float g,float b){ glColor3f(r,g,b); }

static void sphere(float x,float y,float z,float sx,float sy,float sz,
                   float r,float g,float b,int slices=12,int stacks=8){
 glPushMatrix();
 glTranslatef(x,y,z);
 glScalef(sx,sy,sz);
 setColor(r,g,b);
 for(int j=0;j<stacks;++j){
  float a0=-PI*0.5f+PI*float(j)/stacks;
  float a1=-PI*0.5f+PI*float(j+1)/stacks;
  glBegin(GL_QUAD_STRIP);
  for(int i=0;i<=slices;++i){
   float t=2.0f*PI*float(i)/slices;
   for(int k=0;k<2;++k){
    float a=k?a1:a0;
    float nx=std::cos(a)*std::cos(t);
    float ny=std::sin(a);
    float nz=std::cos(a)*std::sin(t);
    glNormal3f(nx,ny,nz);
    glTexCoord2f(float(i)/slices,float(j+k)/stacks);
    glVertex3f(nx,ny,nz);
   }
  }
  glEnd();
 }
 glPopMatrix();
}

static void cube(float x,float y,float z,float sx,float sy,float sz,
                 float r,float g,float b){
 float x0=x-sx*.5f,x1=x+sx*.5f;
 float y0=y-sy*.5f,y1=y+sy*.5f;
 float z0=z-sz*.5f,z1=z+sz*.5f;
 setColor(r,g,b);
 glBegin(GL_QUADS);
 glNormal3f(0,0,1); glVertex3f(x0,y0,z1);glVertex3f(x1,y0,z1);glVertex3f(x1,y1,z1);glVertex3f(x0,y1,z1);
 glNormal3f(0,0,-1);glVertex3f(x1,y0,z0);glVertex3f(x0,y0,z0);glVertex3f(x0,y1,z0);glVertex3f(x1,y1,z0);
 glNormal3f(-1,0,0);glVertex3f(x0,y0,z0);glVertex3f(x0,y0,z1);glVertex3f(x0,y1,z1);glVertex3f(x0,y1,z0);
 glNormal3f(1,0,0);glVertex3f(x1,y0,z1);glVertex3f(x1,y0,z0);glVertex3f(x1,y1,z0);glVertex3f(x1,y1,z1);
 glNormal3f(0,1,0);glVertex3f(x0,y1,z1);glVertex3f(x1,y1,z1);glVertex3f(x1,y1,z0);glVertex3f(x0,y1,z0);
 glNormal3f(0,-1,0);glVertex3f(x0,y0,z0);glVertex3f(x1,y0,z0);glVertex3f(x1,y0,z1);glVertex3f(x0,y0,z1);
 glEnd();
}

static void spike(float bx,float by,float bz,float dx,float dy,float dz,float length,float radius){
 float dlen=std::sqrt(dx*dx+dy*dy+dz*dz);
 dx/=dlen;dy/=dlen;dz/=dlen;
 float ux=dy,uy=-dx,uz=0;
 float ulen=std::sqrt(ux*ux+uy*uy+uz*uz);
 if(ulen<.001f){ux=1;uy=0;uz=0;ulen=1;}
 ux/=ulen;uy/=ulen;uz/=ulen;
 float vx=dy*uz-dz*uy,vy=dz*ux-dx*uz,vz=dx*uy-dy*ux;
 float tx=bx+dx*length,ty=by+dy*length,tz=bz+dz*length;
 float ax=bx+ux*radius,ay=by+uy*radius,az=bz+uz*radius;
 float cx=bx-ux*radius,cy=by-uy*radius,cz=bz-uz*radius;
 float ex=bx+vx*radius,ey=by+vy*radius,ez=bz+vz*radius;
 float fx=bx-vx*radius,fy=by-vy*radius,fz=bz-vz*radius;
 setColor(.075f,.070f,.085f);
 glBegin(GL_TRIANGLES);
 glVertex3f(ax,ay,az);glVertex3f(ex,ey,ez);glVertex3f(tx,ty,tz);
 glVertex3f(ex,ey,ez);glVertex3f(cx,cy,cz);glVertex3f(tx,ty,tz);
 glVertex3f(cx,cy,cz);glVertex3f(fx,fy,fz);glVertex3f(tx,ty,tz);
 glVertex3f(fx,fy,fz);glVertex3f(ax,ay,az);glVertex3f(tx,ty,tz);
 glEnd();
}


static float terrainHeight(float x,float z){
 auto mound=[](float x0,float z0,float radius,float height,float x,float z){
  float dx=x-x0,dz=z-z0;
  return height*std::exp(-(dx*dx+dz*dz)/(radius*radius));
 };
 float h=0.34f*std::sin(x*0.105f+0.4f)*std::cos(z*0.092f-0.7f)
        +0.22f*std::sin((x+z)*0.065f)
        +0.13f*std::cos(x*0.19f-z*0.14f);
 h+=mound(-8,-5,5.8f,1.05f,x,z);
 h+=mound(7,4,7.0f,1.35f,x,z);
 h+=mound(-17,13,8.0f,1.1f,x,z);
 h+=mound(19,-15,9.0f,1.45f,x,z);
 h+=mound(1,21,6.0f,0.9f,x,z);
 return h;
}
static void drawSnowTerrain(){
 const int cells=96;
 const float extent=60.0f;
 const float step=(extent*2.0f)/cells;
 float heights[97][97];
 for(int iz=0;iz<=cells;++iz)for(int ix=0;ix<=cells;++ix){
  float x=-extent+ix*step,z=-extent+iz*step;
  heights[iz][ix]=terrainHeight(x,z);
 }
 glColor3f(1,1,1);
 glBegin(GL_TRIANGLES);
 for(int iz=0;iz<cells;++iz)for(int ix=0;ix<cells;++ix){
  int vx[6]={ix,ix+1,ix+1,ix,ix+1,ix};
  int vz[6]={iz,iz,iz+1,iz,iz+1,iz+1};
  for(int k=0;k<6;++k){
   int gx=vx[k],gz=vz[k];
   int xm=std::max(0,gx-1),xp=std::min(cells,gx+1);
   int zm=std::max(0,gz-1),zp=std::min(cells,gz+1);
   float nx=-(heights[gz][xp]-heights[gz][xm])/((xp-xm)*step);
   float nz=-(heights[zp][gx]-heights[zm][gx])/((zp-zm)*step);
   float nl=std::sqrt(nx*nx+1.0f+nz*nz);
   float x=-extent+gx*step,z=-extent+gz*step;
   glNormal3f(nx/nl,1.0f/nl,nz/nl);
   glTexCoord2f(x*.22f,z*.22f);
   glVertex3f(x,heights[gz][gx],z);
  }
 }
 glEnd();
}
static void drawCharacter(){
 glPushMatrix();
 glTranslatef(px,terrainHeight(px,pz)-.02f,pz);
 glRotatef(facing*180.0f/PI,0,1,0);
 float stride=std::sin(walkTime)*walkBlend;
 float bob=std::abs(std::sin(walkTime*2.0f))*.035f*walkBlend;
 // Four legs are animated independently so their paws remain close to the snow.
 // Compact warm-grey cat with an intentionally chunky PSX silhouette.
 sphere(0,.70f,.015f,.37f,.43f,.52f,.57f,.56f,.52f,10,7);
 sphere(0,.63f,-.405f,.23f,.25f,.055f,.78f,.73f,.64f,8,6);
 for(int side=-1;side<=1;side+=2)for(int front=0;front<=1;++front){
  float lx=side*.235f,lz=front?-.29f:.31f;
  float phase=stride*(front?1.0f:-1.0f)*(side==1?1.0f:-1.0f);
  glPushMatrix();glTranslatef(lx,.38f,lz);glRotatef(phase*24.0f,1,0,0);
  sphere(0,-.12f,0,.125f,.23f,.14f,.48f,.47f,.44f,8,6);
  sphere(0,-.285f,-.045f,.16f,.105f,.205f,.70f,.66f,.59f,8,5);
  glPopMatrix();
 }
 glPushMatrix();glTranslatef(0,bob,0);
 // Curled tail behind the body.
 sphere(0,.82f,.48f,.16f,.17f,.25f,.53f,.51f,.47f,8,5);
 sphere(0,1.02f,.68f,.145f,.19f,.17f,.58f,.56f,.51f,8,5);
 sphere(0,1.22f,.77f,.13f,.18f,.14f,.63f,.60f,.55f,8,5);
 // Head, pointed ears and pink inner ears.
 sphere(0,1.36f,-.20f,.52f,.48f,.43f,.68f,.66f,.61f,10,7);
 spike(-.34f,1.66f,-.17f,-.38f,1.0f,0,.48f,.20f);
 spike(.34f,1.66f,-.17f,.38f,1.0f,0,.48f,.20f);
 sphere(-.39f,1.76f,-.245f,.09f,.16f,.055f,.78f,.48f,.47f,6,4);
 sphere(.39f,1.76f,-.245f,.09f,.16f,.055f,.78f,.48f,.47f,6,4);
 // Muzzle, nose, eyes and highlights.
 sphere(-.16f,1.26f,-.585f,.16f,.12f,.09f,.88f,.83f,.75f,8,5);
 sphere(.16f,1.26f,-.585f,.16f,.12f,.09f,.88f,.83f,.75f,8,5);
 sphere(0,1.30f,-.676f,.055f,.045f,.035f,.25f,.19f,.19f,6,4);
 sphere(-.205f,1.43f,-.565f,.065f,.095f,.045f,.12f,.11f,.12f,7,5);
 sphere(.205f,1.43f,-.565f,.065f,.095f,.045f,.12f,.11f,.12f,7,5);
 sphere(-.225f,1.465f,-.602f,.018f,.025f,.012f,.96f,.93f,.84f,5,4);
 sphere(.185f,1.465f,-.602f,.018f,.025f,.012f,.96f,.93f,.84f,5,4);
 for(int i=0;i<7;++i){
  float t=PI*float(i)/6.0f;
  sphere(std::sin(t)*.27f,1.00f,-.12f-std::cos(t)*.30f,
         .045f,.05f,.045f,.36f,.34f,.31f,6,4);
 }
 sphere(0,.91f,-.45f,.065f,.07f,.05f,.82f,.66f,.35f,6,4);
 glPopMatrix();
}

static void makeTexture(GLuint &id,int size,bool snow){
 unsigned char *p=new unsigned char[size*size*3];
 unsigned int seed=snow?0x1234567u:0x7654321u;
 for(int y=0;y<size;++y)for(int x=0;x<size;++x){
  seed=seed*1664525u+1013904223u; int n=int((seed>>24)&31)-15;
  int i=(y*size+x)*3;
  if(snow){int v=n+(((x/8+y/8)&1)?-4:3);p[i]=(unsigned char)std::clamp(218+v,0,255);p[i+1]=(unsigned char)std::clamp(226+v,0,255);p[i+2]=(unsigned char)std::clamp(232+v,0,255);}
  else{int v=n+(((x%4==0)||(y%4==0))?-9:0);p[i]=(unsigned char)std::clamp(48+v,0,255);p[i+1]=(unsigned char)std::clamp(43+v,0,255);p[i+2]=(unsigned char)std::clamp(55+v,0,255);}
 }
 glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,size,size,0,GL_RGB,GL_UNSIGNED_BYTE,p);
 delete[] p;
}


#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE_COMPARE_MODE 0x884C
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#endif
typedef char GLchar;
typedef GLuint (APIENTRY *PFNGLCREATESHADERPROC)(GLenum);
typedef void (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint,GLsizei,const GLchar**,const GLint*);
typedef void (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint);
typedef void (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint,GLenum,GLint*);
typedef void (APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint,GLsizei,GLsizei*,GLchar*);
typedef GLuint (APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint,GLuint);
typedef void (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint);
typedef void (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint,GLenum,GLint*);
typedef void (APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint,GLsizei,GLsizei*,GLchar*);
typedef void (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint);
typedef GLint (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint,const GLchar*);
typedef void (APIENTRY *PFNGLUNIFORM1IPROC)(GLint,GLint);
typedef void (APIENTRY *PFNGLUNIFORM3FPROC)(GLint,GLfloat,GLfloat,GLfloat);
typedef void (APIENTRY *PFNGLUNIFORMMATRIX4FVPROC)(GLint,GLsizei,GLboolean,const GLfloat*);
typedef void (APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);
typedef void (APIENTRY *PFNGLGENFRAMEBUFFERSPROC)(GLsizei,GLuint*);
typedef void (APIENTRY *PFNGLBINDFRAMEBUFFERPROC)(GLenum,GLuint);
typedef void (APIENTRY *PFNGLFRAMEBUFFERTEXTURE2DPROC)(GLenum,GLenum,GLenum,GLuint,GLint);
typedef GLenum (APIENTRY *PFNGLCHECKFRAMEBUFFERSTATUSPROC)(GLenum);
typedef void (APIENTRY *PFNGLDELETEFRAMEBUFFERSPROC)(GLsizei,const GLuint*);
static PFNGLCREATESHADERPROC pCreateShader;
static PFNGLSHADERSOURCEPROC pShaderSource;
static PFNGLCOMPILESHADERPROC pCompileShader;
static PFNGLGETSHADERIVPROC pGetShaderiv;
static PFNGLGETSHADERINFOLOGPROC pGetShaderInfoLog;
static PFNGLCREATEPROGRAMPROC pCreateProgram;
static PFNGLATTACHSHADERPROC pAttachShader;
static PFNGLLINKPROGRAMPROC pLinkProgram;
static PFNGLGETPROGRAMIVPROC pGetProgramiv;
static PFNGLGETPROGRAMINFOLOGPROC pGetProgramInfoLog;
static PFNGLUSEPROGRAMPROC pUseProgram;
static PFNGLGETUNIFORMLOCATIONPROC pGetUniformLocation;
static PFNGLUNIFORM1IPROC pUniform1i;
static PFNGLUNIFORM3FPROC pUniform3f;
static PFNGLUNIFORMMATRIX4FVPROC pUniformMatrix4fv;
static PFNGLACTIVETEXTUREPROC pActiveTexture;
static PFNGLGENFRAMEBUFFERSPROC pGenFramebuffers;
static PFNGLBINDFRAMEBUFFERPROC pBindFramebuffer;
static PFNGLFRAMEBUFFERTEXTURE2DPROC pFramebufferTexture2D;
static PFNGLCHECKFRAMEBUFFERSTATUSPROC pCheckFramebufferStatus;
static PFNGLDELETEFRAMEBUFFERSPROC pDeleteFramebuffers;
static GLuint shadowFbo=0,shadowTex=0,lightingProgram=0,depthProgram=0;
static GLint lightMatrixLoc=-1,shadowSamplerLoc=-1,albedoSamplerLoc=-1;
static bool shadowsReady=false;
static GLfloat lightViewMatrix[16]{};
static GLint lightDirLoc=-1;
static GLint useAlbedoLoc=-1;
static float worldLightX=.42f,worldLightY=.82f,worldLightZ=.38f;
static constexpr int SHADOW_SIZE=1024;
static bool loadGLProc(void** out,const char* name){
 *out=(void*)wglGetProcAddress(name);
 if(!*out || *out==(void*)1 || *out==(void*)2 || *out==(void*)3 || *out==(void*)-1)
  *out=(void*)GetProcAddress(GetModuleHandleA("opengl32.dll"),name);
 return *out!=nullptr;
}
static GLuint compileShader(GLenum type,const char* src){
 GLuint sh=pCreateShader(type); pShaderSource(sh,1,&src,nullptr); pCompileShader(sh);
 GLint ok=0;pGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
 if(!ok){char log[2048]{};GLsizei n=0;pGetShaderInfoLog(sh,2047,&n,log);OutputDebugStringA(log);return 0;}
 return sh;
}
static GLuint makeProgram(const char* vs,const char* fs){
 GLuint a=compileShader(GL_VERTEX_SHADER,vs),b=compileShader(GL_FRAGMENT_SHADER,fs);
 if(!a||!b)return 0;
 GLuint p=pCreateProgram();pAttachShader(p,a);pAttachShader(p,b);pLinkProgram(p);
 GLint ok=0;pGetProgramiv(p,GL_LINK_STATUS,&ok);
 if(!ok){char log[2048]{};GLsizei n=0;pGetProgramInfoLog(p,2047,&n,log);OutputDebugStringA(log);return 0;}
 return p;
}
static void multiplyMatrix(const GLfloat* a,const GLfloat* b,GLfloat* r){
 for(int c=0;c<4;++c)for(int row=0;row<4;++row){
  r[c*4+row]=0;
  for(int k=0;k<4;++k)r[c*4+row]+=a[k*4+row]*b[c*4+k];
 }
}
static void buildLightMatrix(GLfloat* out){
 GLfloat proj[16],view[16];
 float eyeX=px+worldLightX*22.0f,eyeY=worldLightY*22.0f,eyeZ=pz+worldLightZ*22.0f;
 glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(-15,15,-15,15,1,55);glGetFloatv(GL_PROJECTION_MATRIX,proj);glPopMatrix();
 float dx=worldLightX,dy=worldLightY,dz=worldLightZ;
 float dl=std::sqrt(dx*dx+dy*dy+dz*dz);dx/=dl;dy/=dl;dz/=dl;
 float fx=-dx,fy=-dy,fz=-dz;
 float fl=std::sqrt(fx*fx+fy*fy+fz*fz);fx/=fl;fy/=fl;fz/=fl;
 float sx=fz,sy=0,sz=-fx;float sl=std::sqrt(sx*sx+sz*sz);sx/=sl;sz/=sl;
 float ux=sy*fz-sz*fy,uy=sz*fx-sx*fz,uz=sx*fy-sy*fx;
 view[0]=sx;view[4]=sy;view[8]=sz;view[12]=-(sx*eyeX+sy*eyeY+sz*eyeZ);
 view[1]=ux;view[5]=uy;view[9]=uz;view[13]=-(ux*eyeX+uy*eyeY+uz*eyeZ);
 view[2]=-fx;view[6]=-fy;view[10]=-fz;view[14]=(fx*eyeX+fy*eyeY+fz*eyeZ);
 view[3]=0;view[7]=0;view[11]=0;view[15]=1;
 for(int i=0;i<16;++i)lightViewMatrix[i]=view[i];
 multiplyMatrix(proj,view,out);
}
static void initShadowSystem(){
#define LOADPROC(v,n) if(!loadGLProc((void**)&v,n))return
 LOADPROC(pCreateShader,"glCreateShader");LOADPROC(pShaderSource,"glShaderSource");
 LOADPROC(pCompileShader,"glCompileShader");LOADPROC(pGetShaderiv,"glGetShaderiv");
 LOADPROC(pGetShaderInfoLog,"glGetShaderInfoLog");LOADPROC(pCreateProgram,"glCreateProgram");
 LOADPROC(pAttachShader,"glAttachShader");LOADPROC(pLinkProgram,"glLinkProgram");
 LOADPROC(pGetProgramiv,"glGetProgramiv");LOADPROC(pGetProgramInfoLog,"glGetProgramInfoLog");
 LOADPROC(pUseProgram,"glUseProgram");LOADPROC(pGetUniformLocation,"glGetUniformLocation");
 LOADPROC(pUniform1i,"glUniform1i");LOADPROC(pUniform3f,"glUniform3f");LOADPROC(pUniformMatrix4fv,"glUniformMatrix4fv");
 LOADPROC(pActiveTexture,"glActiveTexture");LOADPROC(pGenFramebuffers,"glGenFramebuffers");
 LOADPROC(pBindFramebuffer,"glBindFramebuffer");LOADPROC(pFramebufferTexture2D,"glFramebufferTexture2D");
 LOADPROC(pCheckFramebufferStatus,"glCheckFramebufferStatus");LOADPROC(pDeleteFramebuffers,"glDeleteFramebuffers");
#undef LOADPROC
 const char* dvs="#version 120\nuniform mat4 uLight; void main(){ gl_Position=uLight*gl_ModelViewMatrix*gl_Vertex; }";
 const char* dfs="#version 120\nvoid main(){ }";
 const char* lvs="#version 120\nuniform mat4 uLight; varying vec4 vShadow; varying vec3 vNormal; varying vec2 vUV; varying vec4 vColor; void main(){ gl_Position=ftransform(); vShadow=uLight*gl_ModelViewMatrix*gl_Vertex; vNormal=normalize(gl_NormalMatrix*gl_Normal); vUV=gl_MultiTexCoord0.xy; vColor=gl_Color; }";
 const char* lfs="#version 120\nuniform sampler2D uShadow; uniform sampler2D uAlbedo; uniform int uUseAlbedo; uniform vec3 uLightDir; varying vec4 vShadow; varying vec3 vNormal; varying vec2 vUV; varying vec4 vColor; void main(){ vec3 n=normalize(vNormal); vec3 l=normalize(uLightDir); float diff=max(dot(n,l),0.0); vec3 q=vShadow.xyz/vShadow.w*0.5+0.5; float shade=1.0; if(q.x>0.0&&q.x<1.0&&q.y>0.0&&q.y<1.0&&q.z>0.0&&q.z<1.0){ float bias=max(0.0025*(1.0-dot(n,l)),0.0012); float sum=0.0; vec2 texel=1.0/vec2(1024.0); for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y){ float d=texture2D(uShadow,q.xy+vec2(float(x),float(y))*texel).r; sum+=(q.z-bias<=d)?1.0:0.0; } shade=0.62+0.38*(sum/9.0); } vec4 tex=texture2D(uAlbedo,vUV); vec3 base=(uUseAlbedo==1)?tex.rgb:vColor.rgb; float light=0.72+0.28*diff; gl_FragColor=vec4(base*light*shade, vColor.a); }";
 depthProgram=makeProgram(dvs,dfs);lightingProgram=makeProgram(lvs,lfs);
 if(!depthProgram||!lightingProgram)return;
 lightMatrixLoc=pGetUniformLocation(depthProgram,"uLight");
 lightDirLoc=pGetUniformLocation(lightingProgram,"uLightDir");
 GLint lm=pGetUniformLocation(lightingProgram,"uLight");
 shadowSamplerLoc=pGetUniformLocation(lightingProgram,"uShadow");
 albedoSamplerLoc=pGetUniformLocation(lightingProgram,"uAlbedo");
 useAlbedoLoc=pGetUniformLocation(lightingProgram,"uUseAlbedo");
 pGenFramebuffers(1,&shadowFbo);
 glGenTextures(1,&shadowTex);glBindTexture(GL_TEXTURE_2D,shadowTex);
 glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,SHADOW_SIZE,SHADOW_SIZE,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_NONE);
 pBindFramebuffer(GL_FRAMEBUFFER,shadowFbo);glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);pFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadowTex,0);
 GLenum status=pCheckFramebufferStatus(GL_FRAMEBUFFER);pBindFramebuffer(GL_FRAMEBUFFER,0);
 shadowsReady=status==GL_FRAMEBUFFER_COMPLETE;
 if(shadowsReady){pUseProgram(lightingProgram);pUniform1i(shadowSamplerLoc,1);pUniform1i(albedoSamplerLoc,0);pUseProgram(0);}
 (void)lm;
}

static void render(){
 GLfloat lightVP[16]{},cameraInverse[16]{},shadowTransform[16]{};
 if(shadowsReady){
  buildLightMatrix(lightVP);
  pBindFramebuffer(GL_FRAMEBUFFER,shadowFbo);
  glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);glDrawBuffer(GL_NONE);glClear(GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST);glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
  glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
  glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
  pUseProgram(depthProgram);pUniformMatrix4fv(lightMatrixLoc,1,GL_FALSE,lightVP);
  drawCharacter();pUseProgram(0);
  glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
  glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);pBindFramebuffer(GL_FRAMEBUFFER,0);
 }
 glViewport(0,0,width,height);glClearColor(.35f,.48f,.62f,1.0f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();
 float aspect=float(width)/float(height),viewH=16.0f;
 glOrtho(-viewH*aspect*.5f,viewH*aspect*.5f,-viewH*.5f,viewH*.5f,-80,80);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();glRotatef(43.0f,1,0,0);glTranslatef(-camX,-9.38f,-camZ-8.78f);
 if(shadowsReady){
  glPushMatrix();glLoadIdentity();glTranslatef(camX,9.38f,camZ+8.78f);glRotatef(-43.0f,1,0,0);
  glGetFloatv(GL_MODELVIEW_MATRIX,cameraInverse);glPopMatrix();
  multiplyMatrix(lightVP,cameraInverse,shadowTransform);
  pUseProgram(lightingProgram);pUniformMatrix4fv(pGetUniformLocation(lightingProgram,"uLight"),1,GL_FALSE,shadowTransform);
  float a=43.0f*PI/180.0f;
  float ly=std::cos(a)*worldLightY-std::sin(a)*worldLightZ;
  float lz=std::sin(a)*worldLightY+std::cos(a)*worldLightZ;
  pUniform3f(lightDirLoc,worldLightX,ly,lz);
  pActiveTexture(GL_TEXTURE1);glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,shadowTex);pActiveTexture(GL_TEXTURE0);
 }else{glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_COLOR_MATERIAL);}
 glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,floorTex);glColor3f(1,1,1);
 if(shadowsReady)pUniform1i(useAlbedoLoc,1);
 drawSnowTerrain();
 if(shadowsReady)pUniform1i(useAlbedoLoc,0);
 glDisable(GL_TEXTURE_2D);drawCharacter();
 if(shadowsReady){pUseProgram(0);pActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,0);glDisable(GL_TEXTURE_2D);pActiveTexture(GL_TEXTURE0);}
 SwapBuffers(g_dc);
}
static void update(float dt){
 float mx=0,mz=0;
 if(keys['W']||keys[VK_UP])mz-=1;
 if(keys['S']||keys[VK_DOWN])mz+=1;
 if(keys['A']||keys[VK_LEFT])mx-=1;
 if(keys['D']||keys[VK_RIGHT])mx+=1;
 float len=std::sqrt(mx*mx+mz*mz);
 float targetWalk=len>0?1.0f:0.0f;
 walkBlend+=(targetWalk-walkBlend)*(1.0f-std::exp(-dt*9.0f));
 if(len>0){
  mx/=len;mz/=len;
  float speed=(keys[VK_SHIFT]?5.0f:2.8f);
  px+=mx*speed*dt;
  pz+=mz*speed*dt;
  float targetFacing=std::atan2(-mx,-mz);
  float angleDelta=std::atan2(std::sin(targetFacing-facing),std::cos(targetFacing-facing));
  facing+=angleDelta*(1.0f-std::exp(-dt*8.0f));
  walkTime+=dt*(keys[VK_SHIFT]?13.0f:10.0f);
 }
 // Smooth camera follow.
 float follow=1.0f-std::exp(-dt*5.5f); camX+=(px-camX)*follow; camZ+=(pz-camZ)*follow;
 // Keep the prototype on a generous, open plateau.
 px=std::clamp(px,-45.0f,45.0f);
 pz=std::clamp(pz,-45.0f,45.0f);
}

static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_SIZE:
  width=LOWORD(l);height=HIWORD(l);
  if(width<1)width=1;if(height<1)height=1;
  return 0;
 case WM_KEYDOWN:
  if(w<256)keys[w]=true;
  if(w==VK_ESCAPE){running=false;}
  return 0;
 case WM_KEYUP:
  if(w<256)keys[w]=false;
  return 0;
 case WM_DESTROY:
  running=false;PostQuitMessage(0);return 0;
 }
 return DefWindowProc(h,m,w,l);
}

int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
 WNDCLASSA wc{};
 wc.style=CS_OWNDC;
 wc.lpfnWndProc=WndProc;
 wc.hInstance=inst;
 wc.lpszClassName="DEADZONE_WINDOW";
 wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 RegisterClassA(&wc);
 g_hwnd=CreateWindowA(wc.lpszClassName,"LITTLE TOWN - prototype",
  WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,
  1280,720,nullptr,nullptr,inst,nullptr);
 if(!g_hwnd)return 1;
 g_dc=GetDC(g_hwnd);
 PIXELFORMATDESCRIPTOR pfd{};
 pfd.nSize=sizeof(pfd);pfd.nVersion=1;
 pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
 pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=24;pfd.cDepthBits=24;
 pfd.iLayerType=PFD_MAIN_PLANE;
 int pf=ChoosePixelFormat(g_dc,&pfd);
 if(!pf||!SetPixelFormat(g_dc,pf,&pfd))return 2;
 g_gl=wglCreateContext(g_dc);
 if(!g_gl||!wglMakeCurrent(g_dc,g_gl))return 3;
 glEnable(GL_DEPTH_TEST);
 glDisable(GL_CULL_FACE);
 glShadeModel(GL_SMOOTH);
 glEnable(GL_LIGHTING);
 glEnable(GL_LIGHT0);
 glEnable(GL_COLOR_MATERIAL); glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
 GLfloat globalAmbient[]={.42f,.42f,.46f,1.0f}; glLightModelfv(GL_LIGHT_MODEL_AMBIENT,globalAmbient);
 GLfloat lightPos[]={-0.4f,1.0f,0.5f,0.0f};
 GLfloat ambient[]={.55f,.55f,.58f,1.0f};
 GLfloat diffuse[]={.75f,.75f,.72f,1.0f};
 glLightfv(GL_LIGHT0,GL_POSITION,lightPos);
 glEnable(GL_NORMALIZE);
 glLightfv(GL_LIGHT0,GL_AMBIENT,ambient);
 glLightfv(GL_LIGHT0,GL_DIFFUSE,diffuse);
 glEnable(GL_COLOR_MATERIAL);
 glEnable(GL_NORMALIZE);
 glDisable(GL_DITHER);
 initShadowSystem();
 makeTexture(floorTex,64,true); makeTexture(clothTex,32,false);

 QueryPerformanceFrequency(&freq);
 QueryPerformanceCounter(&lastTick);
 ShowWindow(g_hwnd,SW_SHOW);
 UpdateWindow(g_hwnd);

 MSG msg{};
 while(running){
  while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
   TranslateMessage(&msg);
   DispatchMessage(&msg);
  }
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  float dt=float(double(now.QuadPart-lastTick.QuadPart)/double(freq.QuadPart));
  lastTick=now;
  if(dt>.05f)dt=.05f;
  if(dt<0.0f)dt=0.0f;
  update(dt);
  render();
 }
 wglMakeCurrent(nullptr,nullptr);
 wglDeleteContext(g_gl);
 ReleaseDC(g_hwnd,g_dc);
 return 0;
}
