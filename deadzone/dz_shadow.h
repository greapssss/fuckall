#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <gl/GL.h>
#include <cstdio>
#include <cstring>

// OpenGL 2.1-era entry points and EXT framebuffer objects.
// Kept local: no external loader/library is required.
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_FRAMEBUFFER_EXT 0x8D40
#define GL_DEPTH_ATTACHMENT_EXT 0x8D00
#define GL_FRAMEBUFFER_COMPLETE_EXT 0x8CD5
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_TEXTURE_COMPARE_MODE 0x884C
#define GL_COMPARE_R_TO_TEXTURE 0x884E
#define GL_TEXTURE_COMPARE_FUNC 0x884D
#define GL_CLAMP_TO_BORDER 0x812D
#define GL_TEXTURE_BORDER_COLOR 0x1004
#define GL_NONE 0
#endif

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef GLuint (APIENTRY *PFNGLCREATESHADERPROC)(GLenum);
typedef void (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint,GLsizei,const GLchar* const*,const GLint*);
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
typedef void (APIENTRY *PFNGLUNIFORM1FPROC)(GLint,GLfloat);
typedef void (APIENTRY *PFNGLUNIFORMMATRIX4FVPROC)(GLint,GLsizei,GLboolean,const GLfloat*);
typedef void (APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint);
typedef void (APIENTRY *PFNGLDELETESHADERPROC)(GLuint);
typedef void (APIENTRY *PFNGLGENFRAMEBUFFERSEXTPROC)(GLsizei,GLuint*);
typedef void (APIENTRY *PFNGLBINDFRAMEBUFFEREXTPROC)(GLenum,GLuint);
typedef GLenum (APIENTRY *PFNGLCHECKFRAMEBUFFERSTATUSEXTPROC)(GLenum);
typedef void (APIENTRY *PFNGLFRAMEBUFFERTEXTURE2DEXTPROC)(GLenum,GLenum,GLenum,GLuint,GLint);
typedef void (APIENTRY *PFNGLDELETEFRAMEBUFFERSEXTPROC)(GLsizei,const GLuint*);
typedef void (APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);

struct DZShadowSystem {
 GLuint depthTexture=0, framebuffer=0, program=0;
 int resolution=1024;
 bool ready=false;
 PFNGLCREATESHADERPROC CreateShader=nullptr;
 PFNGLSHADERSOURCEPROC ShaderSource=nullptr;
 PFNGLCOMPILESHADERPROC CompileShader=nullptr;
 PFNGLGETSHADERIVPROC GetShaderiv=nullptr;
 PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog=nullptr;
 PFNGLCREATEPROGRAMPROC CreateProgram=nullptr;
 PFNGLATTACHSHADERPROC AttachShader=nullptr;
 PFNGLLINKPROGRAMPROC LinkProgram=nullptr;
 PFNGLGETPROGRAMIVPROC GetProgramiv=nullptr;
 PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog=nullptr;
 PFNGLUSEPROGRAMPROC UseProgram=nullptr;
 PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation=nullptr;
 PFNGLUNIFORM1IPROC Uniform1i=nullptr;
 PFNGLUNIFORM1FPROC Uniform1f=nullptr;
 PFNGLUNIFORMMATRIX4FVPROC UniformMatrix4fv=nullptr;
 PFNGLDELETEPROGRAMPROC DeleteProgram=nullptr;
 PFNGLDELETESHADERPROC DeleteShader=nullptr;
 PFNGLGENFRAMEBUFFERSEXTPROC GenFramebuffers=nullptr;
 PFNGLBINDFRAMEBUFFEREXTPROC BindFramebuffer=nullptr;
 PFNGLCHECKFRAMEBUFFERSTATUSEXTPROC CheckFramebufferStatus=nullptr;
 PFNGLFRAMEBUFFERTEXTURE2DEXTPROC FramebufferTexture2D=nullptr;
 PFNGLDELETEFRAMEBUFFERSEXTPROC DeleteFramebuffers=nullptr;
 PFNGLACTIVETEXTUREPROC ActiveTexture=nullptr;

 template<class T> bool load(T &p,const char *name) {
   p=reinterpret_cast<T>(wglGetProcAddress(name));
   return p && p!=reinterpret_cast<T>(1) && p!=reinterpret_cast<T>(2) &&
          p!=reinterpret_cast<T>(3) && p!=reinterpret_cast<T>(-1);
 }
 bool initialize(int size=1024) {
   resolution=size;
#define DZ_LOAD(member,name) if(!load(member,name)){std::fprintf(stderr,"OpenGL missing: %s\\n",name);return false;}
   DZ_LOAD(CreateShader,"glCreateShader") DZ_LOAD(ShaderSource,"glShaderSource")
   DZ_LOAD(CompileShader,"glCompileShader") DZ_LOAD(GetShaderiv,"glGetShaderiv")
   DZ_LOAD(GetShaderInfoLog,"glGetShaderInfoLog") DZ_LOAD(CreateProgram,"glCreateProgram")
   DZ_LOAD(AttachShader,"glAttachShader") DZ_LOAD(LinkProgram,"glLinkProgram")
   DZ_LOAD(GetProgramiv,"glGetProgramiv") DZ_LOAD(GetProgramInfoLog,"glGetProgramInfoLog")
   DZ_LOAD(UseProgram,"glUseProgram") DZ_LOAD(GetUniformLocation,"glGetUniformLocation")
   DZ_LOAD(Uniform1i,"glUniform1i") DZ_LOAD(Uniform1f,"glUniform1f")
   DZ_LOAD(UniformMatrix4fv,"glUniformMatrix4fv") DZ_LOAD(DeleteProgram,"glDeleteProgram")
   DZ_LOAD(DeleteShader,"glDeleteShader") DZ_LOAD(GenFramebuffers,"glGenFramebuffersEXT")
   DZ_LOAD(BindFramebuffer,"glBindFramebufferEXT") DZ_LOAD(CheckFramebufferStatus,"glCheckFramebufferStatusEXT")
   DZ_LOAD(FramebufferTexture2D,"glFramebufferTexture2DEXT") DZ_LOAD(DeleteFramebuffers,"glDeleteFramebuffersEXT")
   load(ActiveTexture,"glActiveTexture");
#undef DZ_LOAD
   const char *vs =
     "#version 120\\n"
     "void main(){ gl_Position=gl_ModelViewProjectionMatrix*gl_Vertex; }";
   const char *fs =
     "#version 120\\n"
     "void main(){ }";
   GLuint v=shader(GL_VERTEX_SHADER,vs), f=shader(GL_FRAGMENT_SHADER,fs);
   if(!v||!f) return false;
   program=CreateProgram(); AttachShader(program,v); AttachShader(program,f); LinkProgram(program);
   GLint ok=0; GetProgramiv(program,GL_LINK_STATUS,&ok);
   if(!ok){char log[2048]{};GetProgramInfoLog(program,sizeof(log),nullptr,log);std::fprintf(stderr,"Shadow shader link: %s\\n",log);return false;}
   DeleteShader(v);DeleteShader(f);
   glGenTextures(1,&depthTexture); glBindTexture(GL_TEXTURE_2D,depthTexture);
   glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,resolution,resolution,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_BORDER);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_BORDER);
   const GLfloat border[]={1,1,1,1}; glTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_BORDER_COLOR,border);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_R_TO_TEXTURE);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
   GenFramebuffers(1,&framebuffer); BindFramebuffer(GL_FRAMEBUFFER_EXT,framebuffer);
   FramebufferTexture2D(GL_FRAMEBUFFER_EXT,GL_DEPTH_ATTACHMENT_EXT,GL_TEXTURE_2D,depthTexture,0);
   glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
   GLenum status=CheckFramebufferStatus(GL_FRAMEBUFFER_EXT);
   BindFramebuffer(GL_FRAMEBUFFER_EXT,0);
   if(status!=GL_FRAMEBUFFER_COMPLETE_EXT){std::fprintf(stderr,"Shadow framebuffer incomplete: 0x%x\\n",status);return false;}
   ready=true; return true;
 }
 GLuint shader(GLenum type,const char *source) {
   GLuint sh=CreateShader(type); ShaderSource(sh,1,&source,nullptr); CompileShader(sh);
   GLint ok=0; GetShaderiv(sh,GL_COMPILE_STATUS,&ok);
   if(!ok){char log[2048]{};GetShaderInfoLog(sh,sizeof(log),nullptr,log);std::fprintf(stderr,"Shadow shader compile: %s\\n",log);DeleteShader(sh);return 0;}
   return sh;
 }
 void beginDepthPass() {
   if(!ready)return;
   BindFramebuffer(GL_FRAMEBUFFER_EXT,framebuffer);
   glViewport(0,0,resolution,resolution);
   glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
   glClear(GL_DEPTH_BUFFER_BIT);
 }
 void endDepthPass(int w,int h) {
   if(!ready)return;
   BindFramebuffer(GL_FRAMEBUFFER_EXT,0);
   glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
   glViewport(0,0,w,h);
 }
 void shutdown() {
   if(program&&DeleteProgram)DeleteProgram(program);
   if(framebuffer&&DeleteFramebuffers)DeleteFramebuffers(1,&framebuffer);
   if(depthTexture)glDeleteTextures(1,&depthTexture);
   ready=false;
 }
};
