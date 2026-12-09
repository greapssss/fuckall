// Headless preview: renders N frames of the game with OSMesa and writes PPM files.
#define DZ_HEADLESS
#include <GL/osmesa.h>
#include "main.cpp"
#include <cstdlib>
static void save(const char*fn,const unsigned char*buf,int w,int h){
 FILE*f=fopen(fn,"wb");fprintf(f,"P6\n%d %d\n255\n",w,h);
 for(int y=h-1;y>=0;--y)for(int x=0;x<w;++x){fwrite(buf+(y*w+x)*4,1,3,f);} fclose(f);
}
int main(int argc,char**argv){
 width=argc>1?atoi(argv[1]):1280;height=argc>2?atoi(argv[2]):720;
 OSMesaContext ctx=OSMesaCreateContextExt(OSMESA_RGBA,24,0,0,nullptr);
 std::vector<unsigned char> buf(width*height*4);
 OSMesaMakeCurrent(ctx,buf.data(),GL_UNSIGNED_BYTE,width,height);
 initRenderer();
 fprintf(stderr,"fancy=%d lit=%u depth=%u sky=%u post=%u\n",(int)fancy,progLit,progDepth,progSky,progPost);
 struct Shot{const char*name;float x,z,yaw;int frames;bool walk;float zoom;};
 Shot shots[]={{"a_spawn",0,2,0,40,false,16},{"b_plaza",0,-5,0,60,true,16},{"c_depot",3,-14,0.5f,60,true,14},{"d_yaw",-6,-2,2.4f,60,true,16}};
 for(auto&s:shots){
  px=camX=s.x;pz=camZ=s.z;camYawT=camYaw=s.yaw;cameraViewH=s.zoom;
  for(int i=0;i<s.frames;++i){
   if(s.walk){keys['W']=i<s.frames-8;}
   update(1.0f/30);render();
  }
  keys['W']=false;glFinish();
  char fn[64];snprintf(fn,64,"/home/claude/prev/%s.ppm",s.name);save(fn,buf.data(),width,height);
 }
 return 0;
}
