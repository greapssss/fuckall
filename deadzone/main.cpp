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

static void drawCharacter(){
 glPushMatrix();
 glTranslatef(px,0.0f,pz);
 glRotatef(facing*180.0f/PI,0,1,0);

 float swing=std::sin(walkTime)*.22f*walkBlend;
 // Oversized dark hoodie/body.
 sphere(0,.91f,0,.39f,.48f,.31f,.085f,.078f,.095f);
 // Short legs and chunky boots.
 glPushMatrix();glTranslatef(-.19f,.43f,0);glRotatef(swing*45.0f,1,0,0);
 sphere(0,.12f,0,.15f,.23f,.16f,.055f,.052f,.065f);
 sphere(0,-.015f,-.075f,.22f,.13f,.29f,.045f,.043f,.052f);
 glPopMatrix();
 glPushMatrix();glTranslatef(.19f,.43f,0);glRotatef(-swing*45.0f,1,0,0);
 sphere(0,.12f,0,.15f,.23f,.16f,.055f,.052f,.065f);
 sphere(0,-.015f,-.075f,.22f,.13f,.29f,.045f,.043f,.052f);
 glPopMatrix();
 // Stubby sleeves / hands.
 glPushMatrix();glTranslatef(-.39f,1.02f,0);glRotatef(-swing*35.0f,1,0,0);
 sphere(0,0,0,.20f,.30f,.22f,.075f,.068f,.083f);
 glPopMatrix();
 glPushMatrix();glTranslatef(.39f,1.02f,0);glRotatef(swing*35.0f,1,0,0);
 sphere(0,0,0,.20f,.30f,.22f,.075f,.068f,.083f);
 glPopMatrix();

 // Large spiky hood/head.
 sphere(0,1.82f,0,.68f,.65f,.59f,.085f,.078f,.095f,14,10);
 // Silhouette spikes around the hood.
 spike(-.42f,2.18f,0,-.9f,.45f,0,.39f,.19f);
 spike(.42f,2.18f,0,.9f,.45f,0,.39f,.19f);
 spike(-.58f,1.92f,0,-1,0,0,.36f,.18f);
 spike(.58f,1.92f,0,1,0,0,.36f,.18f);
 spike(-.43f,1.53f,0,-.8f,-.65f,0,.34f,.17f);
 spike(.43f,1.53f,0,.8f,-.65f,0,.34f,.17f);
 spike(-.18f,2.38f,0,-.45f,.9f,0,.28f,.15f);
 spike(.18f,2.38f,0,.45f,.9f,0,.28f,.15f);
 spike(0,1.82f,.48f,0,.05f,1,.28f,.16f);
 // Face: two simple white vertical eyes and dark pupils, facing -Z.
 sphere(-.245f,1.79f,-.525f,.145f,.235f,.055f,.91f,.90f,.84f);
 sphere(.245f,1.79f,-.525f,.145f,.235f,.055f,.91f,.90f,.84f);
 sphere(-.235f,1.78f,-.575f,.065f,.16f,.035f,.025f,.023f,.03f);
 sphere(.255f,1.78f,-.575f,.065f,.16f,.035f,.025f,.023f,.03f);
 // Studded collar.
 for(int i=0;i<7;++i){
  float a=PI*float(i)/6.0f;
  sphere(std::sin(a)*.32f,1.30f,std::cos(a)*.27f,
         .075f,.075f,.075f,.52f,.52f,.50f,7,5);
 }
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

static void render(){
 glViewport(0,0,width,height);
 glClearColor(.35f,.48f,.62f,1.0f);
 glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glMatrixMode(GL_PROJECTION);
 glLoadIdentity();
 float aspect=float(width)/float(height);
 float viewH=16.0f;
 glOrtho(-viewH*aspect*.5f,viewH*aspect*.5f,-viewH*.5f,viewH*.5f,-80,80);

 glMatrixMode(GL_MODELVIEW);
 glLoadIdentity();
 // Fixed Animal Crossing-like elevated camera, following the player.
 glRotatef(43.0f,1,0,0);
 glTranslatef(-camX,-11.2f,-camZ-12.0f);

 // One uninterrupted, flat ground plane.
 glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,floorTex); glColor3f(1,1,1);
 glBegin(GL_QUADS);
 glNormal3f(0,1,0);
 glTexCoord2f(0,0);glVertex3f(-100,0,-100);glTexCoord2f(32,0);glVertex3f(100,0,-100);
 glTexCoord2f(32,32);glVertex3f(100,0,100);glTexCoord2f(0,32);glVertex3f(-100,0,100);
 glEnd(); glDisable(GL_TEXTURE_2D);

 glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,clothTex);
 drawCharacter(); glDisable(GL_TEXTURE_2D);
 // Layered translucent oval contact shadow.
 glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 for(int q=0;q<5;++q){ float r=.42f+q*.13f; glColor4f(.035f,.045f,.065f,.13f); glBegin(GL_TRIANGLE_FAN); glVertex3f(px+.30f,.014f+q*.0005f,pz+.38f); for(int i=0;i<=40;++i){float a=2*PI*i/40;glVertex3f(px+.30f+std::cos(a)*r,.014f+q*.0005f,pz+.38f+std::sin(a)*r*.48f);} glEnd(); }
 glDisable(GL_BLEND); glEnable(GL_LIGHTING);
 SwapBuffers(g_dc);
}

static void update(float dt){
 float mx=0,mz=0;
 if(keys['W']||keys[VK_UP])mz-=1;
 if(keys['S']||keys[VK_DOWN])mz+=1;
 if(keys['A']||keys[VK_LEFT])mx-=1;
 if(keys['D']||keys[VK_RIGHT])mx+=1;
 float len=std::sqrt(mx*mx+mz*mz);
 float target=len>0?1.0f:0.0f;
 walkBlend+=(target-walkBlend)*std::min(1.0f,dt*12.0f);
 if(len>0){
  mx/=len;mz/=len;
  float speed=(keys[VK_SHIFT]?5.0f:2.8f);
  px+=mx*speed*dt;
  pz+=mz*speed*dt;
  facing=std::atan2(-mx,-mz);
  walkTime+=dt*10.0f;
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
