/* GLES2 helper for the ARM32 CLDC Micro3D API. */
#include "../m3g/pm_m3g_protocol.h"
#include <jni.h>
#include <GLES2/gl2.h>
#include <EGL/egl.h>
#include "pm_egl.h"
#include <unistd.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <cstdlib>
#include <exception>
#include <algorithm>
#include "utils.cpp"
static EGLDisplay display=EGL_NO_DISPLAY;
static EGLContext context=EGL_NO_CONTEXT;
static EGLSurface surface=EGL_NO_SURFACE;
static int screen_w,screen_h;
static std::vector<uint64_t> attribute_data[32];
static bool ensure_context(int w,int h){
 if(w<1||h<1||w>4096||h>4096)return false;
 if(display==EGL_NO_DISPLAY){
  display=pm_egl_get_display();if(display==EGL_NO_DISPLAY||!eglInitialize(display,NULL,NULL))return false;
  eglBindAPI(EGL_OPENGL_ES_API);
  const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
  EGLConfig config;EGLint n=0;if(!eglChooseConfig(display,attrs,&config,1,&n)||n<1)return false;
  const EGLint ctxattrs[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctxattrs);if(context==EGL_NO_CONTEXT)return false;
 }
 if(w!=screen_w||h!=screen_h){
  EGLint config_id=0;eglQueryContext(display,context,EGL_CONFIG_ID,&config_id);
  const EGLint ca[]={EGL_CONFIG_ID,config_id,EGL_NONE};EGLConfig config;EGLint n;eglChooseConfig(display,ca,&config,1,&n);
  eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
  if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
  const EGLint attrs[]={EGL_WIDTH,w,EGL_HEIGHT,h,EGL_NONE};surface=eglCreatePbufferSurface(display,config,attrs);if(surface==EGL_NO_SURFACE)return false;
  screen_w=w;screen_h=h;
 }
 if(!eglMakeCurrent(display,surface,surface,context))return false;
 static bool logged=false;if(!logged){fprintf(stderr,"MICRO3D GLES renderer=%s version=%s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));logged=true;}
 return true;
}
static float as_float(int bits){float value;memcpy(&value,&bits,4);return value;}
struct PMBytes {
 unsigned char* pointer;size_t length;
 unsigned char* data(){return pointer;}size_t size(){return length;}
};
static bool dispatch(PM3GPacket& p,PMBytes& payload){
 PMArray arrays[7];JNIEnv env={};bool math=p.opcode==200||p.opcode==201;
 for(int i=0;i<7;i++){
  const PM3GArg& a=p.args[i];size_t bytes=a.count>0?(size_t)a.count*a.size:0;
  if(a.count < -1||a.size!=(i==0?4:1)||bytes>PM_M3G_LIMIT||a.offset>payload.size()||bytes>payload.size()-a.offset)return false;
  if(math){arrays[i].length=bytes;arrays[i].storage.resize(std::max((size_t)1,(bytes+7)/8));if(bytes)memcpy(arrays[i].data(),payload.data()+a.offset,bytes);}
 }
 if(p.args[0].count>32)return false;
 int args[32]={};if(p.args[0].count>0)memcpy(args,payload.data()+p.args[0].offset,p.args[0].count*4);
 #define I(n) args[n]
 #define F(n) as_float(args[n])
 #define D(n) (p.args[(n)+1].count<0?NULL:(math?(char*)arrays[(n)+1].data():(char*)payload.data()+p.args[(n)+1].offset))
 #define A(n) (p.args[(n)+1].count<0?NULL:&arrays[(n)+1])
 int result=0;
 switch(p.opcode){
 #include "generated-gl.inc"
 case 100:if(!ensure_context(I(0),I(1)))snprintf(env.error,sizeof(env.error),"java/lang/IllegalStateException");break;
 case 101:glGenTextures(I(0),(GLuint*)(D(0)+I(1)));break;
 case 102:glGenBuffers(I(0),(GLuint*)(D(0)+I(1)));break;
 case 103:{const GLchar* src=D(0);glShaderSource(I(0),1,&src,NULL);break;}
 case 104:result=glGetAttribLocation(I(0),D(0));break;
 case 105:result=glGetUniformLocation(I(0),D(0));break;
 case 106:glGetProgramiv(I(0),I(1),(GLint*)D(0));break;
 case 107:glGetShaderiv(I(0),I(1),(GLint*)D(0));break;
 case 108:glGetProgramInfoLog(I(0),p.args[1].count,NULL,D(0));break;
 case 109:glGetShaderInfoLog(I(0),p.args[1].count,NULL,D(0));break;
 case 110:glUniformMatrix4fv(I(0),I(1),I(2),(GLfloat*)D(0));break;
 case 111:glUniformMatrix3fv(I(0),I(1),I(2),(GLfloat*)D(0));break;
 case 112:glBufferData(I(0),I(1),D(0)?D(0)+I(3):NULL,I(2));break;
 case 113:glTexImage2D(I(0),I(1),I(2),I(3),I(4),I(5),I(6),I(7),D(0)?D(0)+I(8):NULL);break;
 case 114:glReadPixels(I(0),I(1),I(2),I(3),I(4),I(5),D(0)+I(6));break;
 case 115:glVertexAttribPointer(I(0),I(1),I(2),I(3),I(4),(const void*)(uintptr_t)(unsigned)I(5));break;
 case 116:{
  if(I(0)<0||I(0)>=32||I(5)<0||I(5)>p.args[1].count)return false;
  attribute_data[I(0)].resize(std::max((size_t)1,((size_t)p.args[1].count+7)/8));
  if(p.args[1].count>0)memcpy(attribute_data[I(0)].data(),D(0),p.args[1].count);
  glVertexAttribPointer(I(0),I(1),I(2),I(3),I(4),(char*)attribute_data[I(0)].data()+I(5));break;
 }
 case 117:{GLuint id=I(0);glDeleteTextures(1,&id);break;}
 case 200:{
  arrays[3].length/=4;
  Java_ru_woesss_j2me_micro3d_Utils_fillBuffer(&env,NULL,A(0),A(1),A(2));break;
 }
 case 201:{
  arrays[6].length/=4;
  Java_ru_woesss_j2me_micro3d_Utils_transform(&env,NULL,A(0),A(1),A(2),A(3),A(4),A(5));break;
 }
 default:return false;
 }
 if(math)for(int i=0;i<7;i++)if(p.args[i].count>0)memcpy(payload.data()+p.args[i].offset,arrays[i].data(),(size_t)p.args[i].count*p.args[i].size);
 p.result=result;memcpy(p.error,env.error,sizeof(p.error));return true;
 #undef I
 #undef F
 #undef D
 #undef A
}
int main(int argc,char** argv){
 if(argc!=2&&argc!=3)return 2;
 pid_t parent=getppid();prctl(PR_SET_PDEATHSIG,SIGKILL);if(parent==1||getppid()!=parent)return 0;
 int fd=atoi(argv[1]);PM3GPacket p;unsigned char* shared=NULL;
 if(argc==3&&atoi(argv[2])>=0){int memory_fd=atoi(argv[2]);struct stat st;
  if(fstat(memory_fd,&st)||st.st_size!=PM_M3G_LIMIT)return 2;
  void* memory=mmap(NULL,PM_M3G_LIMIT,PROT_READ|PROT_WRITE,MAP_SHARED,memory_fd,0);close(memory_fd);
  if(memory==MAP_FAILED)return 2;shared=(unsigned char*)memory;
 }
#ifdef PHONEME_SOFT3D
 fprintf(stderr,"MICRO3D: CPU engine started\n");
 fprintf(stderr,"MICRO3D: packed nearest-texture path available\n");
#else
 fprintf(stderr,"MICRO3D: native GLES2 engine started\n");
#endif
 try{while(pm3g_io(fd,&p,sizeof(p),0)){
  if(p.magic!=PM_M3G_MAGIC||p.bytes>PM_M3G_LIMIT)break;
  std::vector<unsigned char> socket_bytes;
  if(p.reserved==1&&!shared)break;
  bool memory=p.reserved==1;
  if(!memory)socket_bytes.resize(p.bytes);
  PMBytes payload={memory?shared:socket_bytes.data(),p.bytes};
  if(!memory&&p.bytes&&!pm3g_io(fd,payload.data(),p.bytes,0))break;
  __sync_synchronize();
  if(p.opcode==250){
   size_t pos=0;bool valid=true;unsigned commands=0;
   while(pos<payload.size()){
    uint32_t n;PM3GPacket command;
    if(payload.size()-pos<4){valid=false;break;}memcpy(&n,payload.data()+pos,4);pos+=4;
    if(n<sizeof(command)||n>payload.size()-pos){valid=false;break;}
    memcpy(&command,payload.data()+pos,sizeof(command));
    if(command.magic!=PM_M3G_MAGIC||command.bytes!=n-sizeof(command)){valid=false;break;}
    PMBytes bytes={payload.data()+pos+sizeof(command),n-sizeof(command)};
    if(!dispatch(command,bytes)||command.error[0]){valid=false;break;}
    pos+=n;commands++;
   }
   if(!valid)break;
   p.result=commands;p.bytes=0;
  }else if(!dispatch(p,payload))break;
  if(p.error[0])fprintf(stderr,"MICRO3D exception op=%u: %s\n",p.opcode,p.error);
  __sync_synchronize();
  if(!pm3g_io(fd,&p,sizeof(p),1)||(!memory&&p.bytes&&!pm3g_io(fd,payload.data(),p.bytes,1)))break;
 }}catch(const std::exception& e){fprintf(stderr,"MICRO3D: %s\n",e.what());}
 if(shared)munmap(shared,PM_M3G_LIMIT);close(fd);if(display!=EGL_NO_DISPLAY){eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);pm_egl_shutdown();}return 0;
}
