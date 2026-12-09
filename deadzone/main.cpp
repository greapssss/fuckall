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
static float trailX[512]{},trailZ[512]{},trailA[512]{};
static float cameraViewH=16.0f;
static int trailCount=0,trailHead=0;
static float trailDistance=0.0f;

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
 const float x0=x-sx*.5f,x1=x+sx*.5f,y0=y-sy*.5f,y1=y+sy*.5f,z0=z-sz*.5f,z1=z+sz*.5f;
 const float v[6][4][3]={
  {{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}},
  {{x1,y0,z0},{x0,y0,z0},{x0,y1,z0},{x1,y1,z0}},
  {{x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{x0,y1,z0}},
  {{x1,y0,z1},{x1,y0,z0},{x1,y1,z0},{x1,y1,z1}},
  {{x0,y1,z1},{x1,y1,z1},{x1,y1,z0},{x0,y1,z0}},
  {{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1}}
 };
 const float n[6][3]={{0,0,1},{0,0,-1},{-1,0,0},{1,0,0},{0,1,0},{0,-1,0}};
 const float uv[4][2]={{0,0},{1,0},{1,1},{0,1}};
 setColor(r,g,b);
 glBegin(GL_QUADS);
 for(int face=0;face<6;++face){
  glNormal3fv(n[face]);
  for(int k=0;k<4;++k){glTexCoord2f(uv[k][0],uv[k][1]);glVertex3fv(v[face][k]);}
 }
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
 float h=0.42f*std::sin(x*0.105f+0.4f)*std::cos(z*0.092f-0.7f)
        +0.27f*std::sin((x+z)*0.065f)
        +0.17f*std::cos(x*0.19f-z*0.14f);
 h+=mound(-5,-4,4.8f,1.75f,x,z);
 h+=mound(6,5,5.8f,1.95f,x,z);
 h+=mound(-17,13,7.0f,1.45f,x,z);
 h+=mound(19,-15,8.0f,1.8f,x,z);
 h+=mound(1,21,5.5f,1.25f,x,z);
 return h;
}
static float snowDepth(float x,float z){
 float broad=0.36f+0.075f*std::sin(x*.24f+std::sin(z*.16f))*std::cos(z*.21f-x*.09f);
 float ripples=0.022f*std::sin(x*.51f+z*.29f)*std::cos(z*.43f-x*.21f);
 float noise=0.012f*std::sin(x*1.07f+z*1.31f)*std::sin(z*.97f-x*1.11f);
 return std::max(0.055f,broad+ripples+noise);
}
static float snowSurface(float x,float z){return terrainHeight(x,z)+snowDepth(x,z);}
static void drawSnowTerrain(){
 const int cells=96;
 const float extent=60.0f;
 const float step=(extent*2.0f)/cells;
 float heights[97][97];
 for(int iz=0;iz<=cells;++iz)for(int ix=0;ix<=cells;++ix){
  float x=-extent+ix*step,z=-extent+iz*step;
  heights[iz][ix]=snowSurface(x,z);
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

static void facetedBall(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
 // Icosahedral low-poly form: triangular facets, but a softer silhouette than a cube or octahedron.
 const float t=1.61803398875f;
 const float raw[12][3]={{-1,t,0},{1,t,0},{-1,-t,0},{1,-t,0},{0,-1,t},{0,1,t},{0,-1,-t},{0,1,-t},{t,0,-1},{t,0,1},{-t,0,-1},{-t,0,1}};
 const int faces[20][3]={{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};
 float v[12][3];
 for(int i=0;i<12;++i){float n=std::sqrt(raw[i][0]*raw[i][0]+raw[i][1]*raw[i][1]+raw[i][2]*raw[i][2]);v[i][0]=raw[i][0]/n;v[i][1]=raw[i][1]/n;v[i][2]=raw[i][2]/n;}
 glBegin(GL_TRIANGLES);
 for(int i=0;i<20;++i){
  float shade=1.0f+((i*7%7)-3)*.035f;glColor3f(r*shade,g*shade,b*shade);
  float q[3][3];
  for(int k=0;k<3;++k){int id=faces[i][k];q[k][0]=v[id][0]*sx;q[k][1]=v[id][1]*sy;q[k][2]=v[id][2]*sz;}
  float ax=q[0][0],ay=q[0][1],az=q[0][2],bx=q[1][0],by=q[1][1],bz=q[1][2],cx=q[2][0],cy=q[2][1],cz=q[2][2];
  float nx=(by-ay)*(cz-az)-(bz-az)*(cy-ay),ny=(bz-az)*(cx-ax)-(bx-ax)*(cz-az),nz=(bx-ax)*(cy-ay)-(by-ay)*(cx-ax);
  float nl=std::sqrt(nx*nx+ny*ny+nz*nz);if(nl<.0001f)nl=1;glNormal3f(nx/nl,ny/nl,nz/nl);
  for(int k=0;k<3;++k){glTexCoord2f(.5f+q[k][0]/(2*sx),.5f+q[k][1]/(2*sy));glVertex3f(x+q[k][0],y+q[k][1],z+q[k][2]);}
 }
 glEnd();
}
// Shared articulated character rig. Species only supplies proportions, colors and head details.
enum CharacterSpecies { SPECIES_CAT=0, SPECIES_BEAR=1, SPECIES_BUNNY=2 };
static int playerSpecies=SPECIES_CAT; // Cat is the default playable character.
static float moveVX=0.0f,moveVZ=0.0f;
static float animationPhase=0.0f;
static float animationWeight=0.0f;
static void rigLimb(float x,float y,float z,float upper,float lower,float swing,
                    float r,float g,float b,bool arm){
 glPushMatrix();
 glTranslatef(x,y,z);
 glRotatef(swing*57.29578f,1,0,0);
 facetedBall(0,-upper*.43f,0,arm?.105f:.125f,upper*.59f,arm?.115f:.135f,r,g,b);
 glTranslatef(0,-upper*.88f,0);
 glRotatef(-swing*.20f*57.29578f,1,0,0);
 facetedBall(0,-lower*.40f,arm?-.012f:-.035f,arm?.095f:.13f,lower*.48f,arm?.105f:.15f,r*.98f,g*.98f,b*.98f);
 glTranslatef(0,-lower*.78f,arm?-.015f:-.075f);
 facetedBall(0,0,0,arm?.105f:.15f,arm?.095f:.10f,arm?.11f:.19f,r*1.08f,g*1.07f,b*1.05f);
 glPopMatrix();
}
static void drawRigCharacter(int species,float x,float z,float yaw,float phase,float amount){
 const bool bear=species==SPECIES_BEAR;
 const bool bunny=species==SPECIES_BUNNY;
 const float furR=bear?.49f:(bunny?.78f:.68f);
 const float furG=bear?.34f:(bunny?.70f:.60f);
 const float furB=bear?.25f:(bunny?.60f:.51f);
 const float headR=bear?.53f:(bunny?.82f:.76f);
 const float headG=bear?.38f:(bunny?.75f:.69f);
 const float headB=bear?.28f:(bunny?.66f:.60f);
 const float stride=std::sin(phase)*amount;
  const float bounce=(.5f-.5f*std::cos(phase*2.0f))*0.035f*amount;
 const float torsoScale=bear?1.12f:(bunny?.91f:1.0f);
 glPushMatrix();
 glTranslatef(x,terrainHeight(x,z)+.065f,z);
 glRotatef(yaw*180.0f/PI,0,1,0);
 // Root and torso are the rig's pelvis/spine chain. The head counter-rotates subtly.
 glPushMatrix();
 glTranslatef(0,bounce,0);
 glRotatef(-stride*.035f*57.29578f,1,0,0);
 facetedBall(0,.94f,.025f,.385f*torsoScale,.55f*torsoScale,.29f*torsoScale,furR,furG,furB);
 facetedBall(0,1.30f,-.015f,.245f,.245f,.235f,furR*1.04f,furG*1.04f,furB*1.04f);
 glPushMatrix();
 glTranslatef(0,1.64f,-.045f);
 glRotatef(std::sin(phase*.5f)*.025f*amount*57.29578f,0,0,1);
 facetedBall(0,0,0,bear?.43f:(bunny?.36f:.405f),bear?.37f:(bunny?.34f:.365f),bear?.35f:(bunny?.30f:.325f),headR,headG,headB);
 if(bear){
  // Small round ears and a broad muzzle.
  facetedBall(-.30f,.285f,-.005f,.145f,.15f,.12f,furR*.92f,furG*.92f,furB*.92f);
  facetedBall(.30f,.285f,-.005f,.145f,.15f,.12f,furR*.92f,furG*.92f,furB*.92f);
  facetedBall(0,-.13f,-.292f,.19f,.125f,.105f,.76f,.63f,.51f);
  facetedBall(0,-.075f,-.384f,.052f,.04f,.028f,.19f,.13f,.12f);
 }else{
  if(bunny){
   // Long ears are articulated from the skull and lag gently behind motion.
   for(int side=-1;side<=1;side+=2){
    glPushMatrix();glTranslatef(side*.19f,.27f,.005f);
    glRotatef(float(side)*(-9.0f+stride*9.0f)*57.29578f,0,0,1);
    facetedBall(0,.22f,0,.105f,.31f,.09f,.78f,.69f,.60f);
    facetedBall(0,.23f,-.071f,.045f,.22f,.018f,.87f,.49f,.52f);
    glPopMatrix();
   }
   facetedBall(0,-.13f,-.275f,.16f,.105f,.08f,.88f,.78f,.69f);
  }else{
   // Cat ears.
   spike(-.245f,.20f,-.015f,-.42f,1.0f,0,.34f,.145f);
   spike(.245f,.20f,-.015f,.42f,1.0f,0,.34f,.145f);
   facetedBall(-.065f,-.18f,-.305f,.085f,.058f,.045f,.84f,.77f,.68f);
   facetedBall(.065f,-.18f,-.305f,.085f,.058f,.045f,.84f,.77f,.68f);
  }
 }
 // Eyes share the same rig-space anchors; spacing adapts to the head width.
 const float eyeX=bear?.145f:.125f;
 const float eyeY=bear?-.015f:.025f;
 const float eyeZ=bear?-.315f:-.292f;
 for(int side=-1;side<=1;side+=2){
  facetedBall(side*eyeX,eyeY,eyeZ,.047f,.064f,.032f,.105f,.085f,.08f);
  facetedBall(side*eyeX-.012f,eyeY+.018f,eyeZ-.029f,.013f,.018f,.01f,.96f,.91f,.80f);
 }
 if(!bear)facetedBall(0,-.105f,-.345f,.04f,.028f,.025f,bunny?.84f:.35f,bunny?.48f:.22f,bunny?.52f:.22f);
 glPopMatrix();
 // Shoulder joints and arms counter-swing against the legs; elbows have a small delayed follow-through.
 for(int side=-1;side<=1;side+=2){
  float armSwing=-stride*side*.48f;
  rigLimb(side*.29f,1.13f,0,.27f,.20f,armSwing, float(side),furR,furG,furB,true);
 }
 // Hip joints. Feet remain close to the snow plane while the knees lift in a soft arc.
 for(int side=-1;side<=1;side+=2){
  float legSwing=stride*side*.40f;
  rigLimb(side*.135f,.52f,.025f,.28f,.22f,legSwing,furR*.96f,furG*.96f,furB*.96f,false);
 }
 // Tail is a species-specific continuation of the pelvis.
 if(bear){
  facetedBall(0,.82f,.31f,.13f,.13f,.13f,.57f,.42f,.32f);
 }else if(bunny){
  facetedBall(0,.82f,.32f,.13f,.13f,.13f,.91f,.85f,.77f);
 }else{
  facetedBall(0,.78f,.30f,.095f,.12f,.22f,furR,furG,furB);
  facetedBall(0,.93f,.46f,.09f,.18f,.17f,furR*1.05f,furG*1.05f,furB*1.05f);
 }
 glPopMatrix();
 glPopMatrix();
}
static void drawCharacters(){
 // The selected species occupies the player slot; the other two remain as neighbours.
 drawRigCharacter(playerSpecies,px,pz,facing,animationPhase,animationWeight);
 if(playerSpecies!=SPECIES_CAT)
  drawRigCharacter(SPECIES_CAT,-5.1f,-3.3f,0.25f,1.7f,.10f);
 if(playerSpecies!=SPECIES_BEAR)
  drawRigCharacter(SPECIES_BEAR,-3.8f,-2.4f,0.65f,1.1f,.12f);
 if(playerSpecies!=SPECIES_BUNNY)
  drawRigCharacter(SPECIES_BUNNY,3.7f,-4.1f,-0.45f,2.4f,.08f);
}
static void drawCharacter(){ drawCharacters(); }

static void makeTexture(GLuint &id,int size,bool snow){
 unsigned char *p=new unsigned char[size*size*3];
 unsigned int seed=snow?0x1234567u:0x7654321u;
 for(int y=0;y<size;++y)for(int x=0;x<size;++x){
  seed=seed*1664525u+1013904223u; int n=int((seed>>24)&15)-7;
  int i=(y*size+x)*3;
  if(snow){int block=((x/8+y/8)&1)?-3:2;int fleck=((x*13+y*7)%37==0)?-7:0;int v=n+block+fleck;p[i]=(unsigned char)std::clamp(215+v,0,255);p[i+1]=(unsigned char)std::clamp(225+v,0,255);p[i+2]=(unsigned char)std::clamp(235+v,0,255);}
  else{int v=n+(((x%4==0)||(y%4==0))?-12:0);p[i]=(unsigned char)std::clamp(178+v,0,255);p[i+1]=(unsigned char)std::clamp(166+v,0,255);p[i+2]=(unsigned char)std::clamp(151+v,0,255);}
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
 const char* lfs="#version 120\nuniform sampler2D uShadow; uniform sampler2D uAlbedo; uniform int uUseAlbedo; uniform vec3 uLightDir; varying vec4 vShadow; varying vec3 vNormal; varying vec2 vUV; varying vec4 vColor; void main(){ vec3 n=normalize(vNormal); vec3 l=normalize(uLightDir); float diff=max(dot(n,l),0.0); vec3 q=vShadow.xyz/vShadow.w*0.5+0.5; float shade=1.0; if(q.x>0.0&&q.x<1.0&&q.y>0.0&&q.y<1.0&&q.z>0.0&&q.z<1.0){ float bias=max(0.0025*(1.0-dot(n,l)),0.0012); float sum=0.0; vec2 texel=1.0/vec2(1024.0); for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y){ float d=texture2D(uShadow,q.xy+vec2(float(x),float(y))*texel).r; sum+=(q.z-bias<=d)?1.0:0.0; } shade=0.52+0.48*(sum/9.0); } vec4 tex=texture2D(uAlbedo,vUV); vec3 base=(uUseAlbedo==1)?(tex.rgb*vColor.rgb*1.35):vColor.rgb; float light=0.43+0.27*diff; gl_FragColor=vec4(base*light*shade, vColor.a); }";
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

static void addTrailPoint(float x,float z,float angle){
 trailX[trailHead]=x;trailZ[trailHead]=z;trailA[trailHead]=angle;trailHead=(trailHead+1)%512;if(trailCount<512)++trailCount;
}
static void drawSnowTrail(){
 if(trailCount<1)return;
 glDisable(GL_TEXTURE_2D);
 glBegin(GL_TRIANGLES);
 for(int i=0;i<trailCount;++i){
  int idx=(trailHead-trailCount+i+512)%512;
  float x=trailX[idx],z=trailZ[idx],a=trailA[idx];
  float fx=-std::sin(a),fz=-std::cos(a),rx=std::cos(a),rz=-std::sin(a);
  for(int side=-1;side<=1;side+=2){
   float cx=x+rx*side*.105f,cz=z+rz*side*.105f;
   float y=snowSurface(cx,cz)+.004f;
   glColor3f(.57f,.63f,.69f);glNormal3f(0,1,0);
   const int seg=8;
   for(int k=0;k<seg;++k){
    float t0=2.0f*PI*k/seg,t1=2.0f*PI*(k+1)/seg;
    glVertex3f(cx,y,cz);
    glVertex3f(cx+fx*std::cos(t0)*.105f+rx*std::sin(t0)*.052f,y,cz+fz*std::cos(t0)*.105f+rz*std::sin(t0)*.052f);
    glVertex3f(cx+fx*std::cos(t1)*.105f+rx*std::sin(t1)*.052f,y,cz+fz*std::cos(t1)*.105f+rz*std::sin(t1)*.052f);
   }
  }
 }
 glEnd();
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
 glViewport(0,0,width,height);glClearColor(.19f,.25f,.34f,1.0f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();
 float aspect=float(width)/float(height),viewH=cameraViewH;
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
 drawSnowTrail();
 glDisable(GL_TEXTURE_2D);if(shadowsReady)pUniform1i(useAlbedoLoc,0);drawCharacter();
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
 if(len>0){mx/=len;mz/=len;}
 const float speed=keys[VK_SHIFT]?4.2f:2.55f;
 float targetVX=mx*speed,targetVZ=mz*speed;
 // Acceleration and braking are critically damped-looking rather than instantly snapping to input.
 float response=(len>0)?7.0f:9.5f;
 float blend=1.0f-std::exp(-response*dt);
 moveVX+=(targetVX-moveVX)*blend;
 moveVZ+=(targetVZ-moveVZ)*blend;
 float oldX=px,oldZ=pz;
 px+=moveVX*dt;pz+=moveVZ*dt;
 px=std::clamp(px,-45.0f,45.0f);pz=std::clamp(pz,-45.0f,45.0f);
 float vx=px-oldX,vz=pz-oldZ;
 float moved=std::sqrt(vx*vx+vz*vz);
 trailDistance+=moved;
 while(trailDistance>=.28f){
  float back=trailDistance-.28f;
  float d=moved>.00001f?back/moved:0.0f;
  addTrailPoint(px-vx*d,pz-vz*d,std::atan2(-moveVX,-moveVZ));
  trailDistance-=.28f;
 }
 float velocity=std::sqrt(moveVX*moveVX+moveVZ*moveVZ);
 float targetWeight=std::clamp(velocity/2.0f,0.0f,1.0f);
 animationWeight+=(targetWeight-animationWeight)*(1.0f-std::exp(-dt*8.0f));
 if(velocity>.035f){
  float targetFacing=std::atan2(-moveVX,-moveVZ);
  float angleDelta=std::atan2(std::sin(targetFacing-facing),std::cos(targetFacing-facing));
  facing+=angleDelta*(1.0f-std::exp(-dt*7.5f));
  // Phase follows distance travelled, keeping footfalls coherent at every frame rate and speed.
  animationPhase+=moved*(keys[VK_SHIFT]?3.9f:2.8f);
 }
 walkTime=animationPhase;
 float follow=1.0f-std::exp(-dt*4.8f);
 camX+=(px-camX)*follow;camZ+=(pz-camZ)*follow;
}

static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_MOUSEWHEEL:
  cameraViewH*= (GET_WHEEL_DELTA_WPARAM(w)>0)?0.88f:1.13636f;
  cameraViewH=std::clamp(cameraViewH,7.0f,30.0f);
  return 0;
 case WM_SIZE:
  width=LOWORD(l);height=HIWORD(l);
  if(width<1)width=1;if(height<1)height=1;
  return 0;
 case WM_KEYDOWN:
  if(w<256)keys[w]=true;
  if(w=='1')playerSpecies=SPECIES_CAT;
  if(w=='2')playerSpecies=SPECIES_BEAR;
  if(w=='3')playerSpecies=SPECIES_BUNNY;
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
 GLfloat globalAmbient[]={.20f,.21f,.25f,1.0f}; glLightModelfv(GL_LIGHT_MODEL_AMBIENT,globalAmbient);
 GLfloat lightPos[]={-0.4f,1.0f,0.5f,0.0f};
 GLfloat ambient[]={.24f,.25f,.29f,1.0f};
 GLfloat diffuse[]={.42f,.43f,.46f,1.0f};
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
