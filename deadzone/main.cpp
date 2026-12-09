#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <gl/GL.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include "dz_resource_store.h"
#include "dz_material.h"

static HWND g_hwnd=nullptr; static HDC g_dc=nullptr; static HGLRC g_gl=nullptr;
static bool running=true,focused=false,mouseLocked=false;
static bool keys[256]{};
static float px=0,py=1.65f,pz=0,yaw=0,pitch=0,vy=0;
static int width=1280,height=720;
static LARGE_INTEGER freq,lastTick;
static std::vector<std::string> mapRows;
static std::string status="Loading compressed level...";
static GLuint worldList=0, materialTexture=0;

static void lockMouse(bool on){
 if(on&&focused&&!mouseLocked){
  RECT r;GetClientRect(g_hwnd,&r);POINT a{r.left,r.top},b{r.right,r.bottom};
  ClientToScreen(g_hwnd,&a);ClientToScreen(g_hwnd,&b);RECT s{a.x,a.y,b.x,b.y};
  ClipCursor(&s);ShowCursor(FALSE);mouseLocked=true;
 }else if((!on||!focused)&&mouseLocked){ClipCursor(nullptr);ShowCursor(TRUE);mouseLocked=false;}
}
static void drawCube(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b){
 float x0=x-sx/2,x1=x+sx/2,y0=y-sy/2,y1=y+sy/2,z0=z-sz/2,z1=z+sz/2;
 glColor3f(r,g,b);
 glBegin(GL_QUADS);
 glTexCoord2f(0,0);glVertex3f(x0,y0,z1);glTexCoord2f(1,0);glVertex3f(x1,y0,z1);glTexCoord2f(1,1);glVertex3f(x1,y1,z1);glTexCoord2f(0,1);glVertex3f(x0,y1,z1);
 glTexCoord2f(0,0);glVertex3f(x1,y0,z0);glTexCoord2f(1,0);glVertex3f(x0,y0,z0);glTexCoord2f(1,1);glVertex3f(x0,y1,z0);glTexCoord2f(0,1);glVertex3f(x1,y1,z0);
 glTexCoord2f(0,0);glVertex3f(x0,y0,z0);glTexCoord2f(1,0);glVertex3f(x0,y0,z1);glTexCoord2f(1,1);glVertex3f(x0,y1,z1);glTexCoord2f(0,1);glVertex3f(x0,y1,z0);
 glTexCoord2f(0,0);glVertex3f(x1,y0,z1);glTexCoord2f(1,0);glVertex3f(x1,y0,z0);glTexCoord2f(1,1);glVertex3f(x1,y1,z0);glTexCoord2f(0,1);glVertex3f(x1,y1,z1);
 glTexCoord2f(0,0);glVertex3f(x0,y1,z1);glTexCoord2f(1,0);glVertex3f(x1,y1,z1);glTexCoord2f(1,1);glVertex3f(x1,y1,z0);glTexCoord2f(0,1);glVertex3f(x0,y1,z0);
 glTexCoord2f(0,0);glVertex3f(x0,y0,z0);glTexCoord2f(1,0);glVertex3f(x1,y0,z0);glTexCoord2f(1,1);glVertex3f(x1,y0,z1);glTexCoord2f(0,1);glVertex3f(x0,y0,z1);
 glEnd();
}

// All static level geometry is compiled once into an OpenGL display list.
// This removes thousands of per-frame begin/end and draw calls.
static void initMaterial(){
 DZMaterial m=dzLoadMaterial("assets/default.dzmat");
 auto pixels=dzGenerateTexture(m,256,256);
 glGenTextures(1,&materialTexture); glBindTexture(GL_TEXTURE_2D,materialTexture);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,256,256,0,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
 glEnable(GL_TEXTURE_2D); glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
}

static void buildWorld(){
 worldList=glGenLists(1);
 glNewList(worldList,GL_COMPILE);
 glBegin(GL_QUADS);
 for(int z=-18;z<=18;++z)for(int x=-18;x<=18;++x){
  float shade=((x+z)&1)?0.105f:0.13f;
  glColor3f(shade,shade*1.08f,shade*1.12f);
  glTexCoord2f(0,0);glVertex3f((float)x,0,(float)z);glTexCoord2f(1,0);glVertex3f((float)x+1,0,(float)z);
  glTexCoord2f(1,1);glVertex3f((float)x+1,0,(float)z+1);glTexCoord2f(0,1);glVertex3f((float)x,0,(float)z+1);
 }
 glEnd();

 drawCube(0,2.0f,-18.5f,38,4,1,.19f,.21f,.22f);
 drawCube(0,2.0f,18.5f,38,4,1,.16f,.18f,.19f);
 drawCube(-18.5f,2.0f,0,1,4,38,.17f,.19f,.20f);
 drawCube(18.5f,2.0f,0,1,4,38,.17f,.19f,.20f);

 for(int z=-14;z<=14;z+=7)for(int x=-14;x<=14;x+=7){
  if(std::abs(x)<4&&std::abs(z)<4)continue;
  drawCube((float)x,1.6f,(float)z,1.0f,3.2f,1.0f,.22f,.24f,.25f);
  drawCube((float)x,3.25f,(float)z,1.25f,.18f,1.25f,.34f,.25f,.13f);
 }
 for(int z=-12;z<=12;z+=8){
  drawCube(-5,0.65f,(float)z,2.2f,1.3f,1.5f,.24f,.20f,.14f);
  drawCube(5,0.65f,(float)(z+3),2.2f,1.3f,1.5f,.20f,.22f,.23f);
 }
 for(int z=-15;z<=15;z+=5)drawCube(0,3.65f,(float)z,35,.16f,.16f,.29f,.30f,.29f);
 glEndList();
}

static void render(){
 glViewport(0,0,width,height);
 glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();
 double aspect=double(width)/double(height);
 double nearP=.08,farP=180,top=nearP*std::tan(70.0*3.14159265/360.0);
 glFrustum(-top*aspect,top*aspect,-top,top,nearP,farP);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 glRotatef(-pitch*57.29578f,1,0,0);
 glRotatef(-yaw*57.29578f,0,1,0);
 glTranslatef(-px,-py,-pz);
 if(worldList)glCallList(worldList);
 SwapBuffers(g_dc);
}

static void update(float dt){
 const float speed=keys[VK_SHIFT]?8.0f:4.5f;
 // Camera faces -Z at yaw=0. Keep movement basis identical to camera basis.
 const float fx=-std::sin(yaw),fz=-std::cos(yaw);
 const float rx=std::cos(yaw),rz=-std::sin(yaw);
 float mx=0,mz=0;
 if(keys['W']){mx+=fx;mz+=fz;}
 if(keys['S']){mx-=fx;mz-=fz;}
 if(keys['D']){mx+=rx;mz+=rz;}
 if(keys['A']){mx-=rx;mz-=rz;}
 const float len=std::sqrt(mx*mx+mz*mz);
 if(len>0){px+=mx/len*speed*dt;pz+=mz/len*speed*dt;}

 if(keys[VK_SPACE]&&py<=1.651f&&vy<=0)vy=6.0f;
 vy-=17.0f*dt;py+=vy*dt;
 if(py<1.65f){py=1.65f;vy=0;}
}

static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_SIZE:
  width=LOWORD(l);height=HIWORD(l);if(width<1)width=1;if(height<1)height=1;return 0;
 case WM_ACTIVATE:
  focused=LOWORD(w)!=WA_INACTIVE;lockMouse(focused);return 0;
 case WM_INPUT:{
  if(mouseLocked){
   RAWINPUT ri;UINT sz=sizeof(ri);
   if(GetRawInputData((HRAWINPUT)l,RID_INPUT,&ri,&sz,sizeof(RAWINPUTHEADER))==sz&&ri.header.dwType==RIM_TYPEMOUSE){
    yaw-=ri.data.mouse.lLastX*.0025f;
    // Raw mouse deltas are subtracted because the view matrix uses inverse camera rotation.
    pitch-=ri.data.mouse.lLastY*.0025f;
    if(pitch>1.45f)pitch=1.45f;
    if(pitch< -1.45f)pitch=-1.45f;
   }
  }
  return 0;
 }
 case WM_KEYDOWN:
  if(w<256)keys[w]=true;
  if(w==VK_ESCAPE){lockMouse(false);running=false;}
  return 0;
 case WM_KEYUP:if(w<256)keys[w]=false;return 0;
 case WM_LBUTTONDOWN:lockMouse(true);return 0;
 case WM_DESTROY:running=false;PostQuitMessage(0);return 0;
 }
 return DefWindowProc(h,m,w,l);
}

int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
 WNDCLASSA wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=WndProc;wc.hInstance=inst;
 wc.lpszClassName="DEADZONE_WINDOW";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 RegisterClassA(&wc);
 g_hwnd=CreateWindowA(wc.lpszClassName,"DEADZONE",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
  CW_USEDEFAULT,CW_USEDEFAULT,1280,720,nullptr,nullptr,inst,nullptr);
 if(!g_hwnd)return 1;
 g_dc=GetDC(g_hwnd);
 PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof(pfd);pfd.nVersion=1;
 pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
 pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=24;pfd.cDepthBits=24;pfd.iLayerType=PFD_MAIN_PLANE;
 int pf=ChoosePixelFormat(g_dc,&pfd);
 if(!pf||!SetPixelFormat(g_dc,pf,&pfd))return 2;
 g_gl=wglCreateContext(g_dc);
 if(!g_gl||!wglMakeCurrent(g_dc,g_gl))return 3;
 glEnable(GL_DEPTH_TEST);
 glDisable(GL_DITHER);
 initMaterial();
 buildWorld();

 RAWINPUTDEVICE rid{};rid.usUsagePage=1;rid.usUsage=2;rid.dwFlags=0;rid.hwndTarget=g_hwnd;
 RegisterRawInputDevices(&rid,1,sizeof(rid));

 DZResourceStore resources;std::string err;
 auto level=resources.loadPacked("assets/arena.txt.dzp",&err);
 if(level){
  std::string s(level->begin(),level->end());std::istringstream in(s);
  std::string line;while(std::getline(in,line))mapRows.push_back(line);
  status="DZP level loaded: "+std::to_string(level->size())+" bytes";
 }else status="DZP level missing: "+err;

 QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&lastTick);
 ShowWindow(g_hwnd,SW_SHOW);UpdateWindow(g_hwnd);focused=GetForegroundWindow()==g_hwnd;lockMouse(true);

 MSG msg{};LARGE_INTEGER fpsStart;QueryPerformanceCounter(&fpsStart);
 unsigned frames=0;char title[128];
 while(running){
  while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessage(&msg);}
  LARGE_INTEGER now;QueryPerformanceCounter(&now);
  float dt=float(double(now.QuadPart-lastTick.QuadPart)/double(freq.QuadPart));
  lastTick=now;
  if(dt>.05f)dt=.05f;
  if(dt<0.0f)dt=0.0f;
  update(dt);render();
  ++frames;
  const double elapsed=double(now.QuadPart-fpsStart.QuadPart)/double(freq.QuadPart);
  if(elapsed>=1.0){
   std::snprintf(title,sizeof(title),"DEADZONE | %u FPS | %.2f ms",unsigned(frames/elapsed),1000.0*elapsed/frames);
   SetWindowTextA(g_hwnd,title);frames=0;fpsStart=now;
  }
 }
 lockMouse(false);
 if(worldList)glDeleteLists(worldList,1);
 if(materialTexture)glDeleteTextures(1,&materialTexture);
 wglMakeCurrent(nullptr,nullptr);wglDeleteContext(g_gl);ReleaseDC(g_hwnd,g_dc);
 return 0;
}
