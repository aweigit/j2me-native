/* Native JSR-184 helper. EGL and all scene handles stay in this process. */
#include "pm_m3g_protocol.h"
#include <jni.h>
#include <unistd.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <cstdlib>
#include <exception>
#include <EGL/egl.h>
#include "pm_egl.h"
#include "m3g_android_java_api.cpp"
static unsigned char* pm_shared;
static uint64_t pm_empty;
static bool pm_profiling;
static bool pm_array(PM3GPacket& p,int i,unsigned size,unsigned direction,PMArray& a,unsigned char* payload){
 const PM3GArg& arg=p.args[i];
 if(arg.size!=size||arg.count < -1||arg.reserved!=direction)return false;
 size_t n=arg.count>0?(size_t)arg.count*size:0;
 if(n>PM_M3G_LIMIT||(arg.offset&7)||arg.offset>p.bytes||n>p.bytes-arg.offset)return false;
 a.length=arg.count;a.external=n?(void*)(payload+arg.offset):(void*)&pm_empty;return true;
}
static bool dispatch(PM3GPacket& p,unsigned char* payload){
 JNIEnv env={};PMArray arrays[PM_M3G_ARGS];
 switch(p.opcode){
#include "generated_dispatch.inc"
 default:return false;
 }
 memcpy(p.error,env.error,sizeof(p.error));return true;
}
static unsigned long long clock_us(){struct timeval t;gettimeofday(&t,NULL);return (unsigned long long)t.tv_sec*1000000+t.tv_usec;}
static void profile(unsigned op,unsigned long long elapsed){
 static unsigned long long since,counts[512],times[512];
 unsigned long long now=clock_us();if(!since)since=now;
 if(op<512){counts[op]++;times[op]+=elapsed;}
 if(now-since<5000000)return;
 fprintf(stderr,"M3G_ENGINE wall_ms=%llu",(now-since)/1000);
 for(unsigned i=0;i<512;i++)if(counts[i]){fprintf(stderr," op%u=%llu/%llums",i,counts[i],times[i]/1000);counts[i]=times[i]=0;}
 fprintf(stderr,"\n");since=now;
}
int main(int argc,char** argv){
 if(argc!=3)return 2;
 pid_t parent=getppid();prctl(PR_SET_PDEATHSIG,SIGKILL);if(parent==1||getppid()!=parent)return 0;
 int fd=atoi(argv[1]),shared_fd=atoi(argv[2]);PM3GPacket p;
 pm_profiling=getenv("PHONEME_M3G_PROFILE")!=NULL;
 if(shared_fd>=0){
  struct stat st;
  if(fstat(shared_fd,&st)||st.st_size!=PM_M3G_LIMIT)return 2;
  void* memory=mmap(NULL,PM_M3G_LIMIT,PROT_READ|PROT_WRITE,MAP_SHARED,shared_fd,0);close(shared_fd);
  if(memory==MAP_FAILED)return 2;
  pm_shared=(unsigned char*)memory;
 }
#ifdef PHONEME_SOFT3D
 fprintf(stderr,"M3G: CPU engine started shared=%d\n",pm_shared!=NULL);
#else
 fprintf(stderr,"M3G: native GLES 1.1 engine started shared=%d\n",pm_shared!=NULL);
#endif
 try{
  std::vector<unsigned char> fallback;
  while(pm3g_io(fd,&p,sizeof(p),0)){
   if(p.magic!=PM_M3G_MAGIC||p.bytes>PM_M3G_LIMIT||p.reserved!=(pm_shared?1U:0U))break;
   bool valid=true;
   for(unsigned i=0;i<PM_M3G_ARGS;i++){
    const PM3GArg& a=p.args[i];
    size_t n=a.count>0?(size_t)a.count*a.size:0;
    if(a.count < -1 || a.size>8 || (a.count>0&&!a.size) || a.reserved>3 || (a.offset&7) || a.offset>p.bytes || n>p.bytes-a.offset){valid=false;break;}
   }
   if(!valid)break;
   if(!pm_shared)fallback.resize(p.bytes);
   unsigned char* payload=pm_shared?pm_shared:fallback.data();
   if(!pm_shared)for(unsigned i=0;i<PM_M3G_ARGS;i++)if(p.args[i].count>0&&(p.args[i].reserved&1))
    if(!pm3g_io(fd,payload+p.args[i].offset,(size_t)p.args[i].count*p.args[i].size,0)){valid=false;break;}
   if(!valid)break;
   __sync_synchronize();
   unsigned long long begin=pm_profiling?clock_us():0;
   if(getenv("PHONEME_M3G_TRACE"))fprintf(stderr,"M3G_TRACE begin op=%u bytes=%u\n",p.opcode,p.bytes);
   if(!dispatch(p,payload))break;
   if(getenv("PHONEME_M3G_TRACE"))fprintf(stderr,"M3G_TRACE end op=%u error=%s\n",p.opcode,p.error);
   if(pm_profiling)profile(p.opcode,clock_us()-begin);
   static bool reported=false;
   if(!reported && eglGetCurrentContext()!=EGL_NO_CONTEXT){
    const char* renderer=(const char*)glGetString(GL_RENDERER);
    const char* version=(const char*)glGetString(GL_VERSION);
    fprintf(stderr,"M3G GLES renderer=%s version=%s\n",renderer?renderer:"?",version?version:"?");reported=true;
   }
   if(p.error[0])fprintf(stderr,"M3G exception op=%u: %s\n",p.opcode,p.error);
   __sync_synchronize();
   if(!pm3g_io(fd,&p,sizeof(p),1))break;
   if(!pm_shared)for(unsigned i=0;i<PM_M3G_ARGS;i++)if(p.args[i].count>0&&(p.args[i].reserved&2))
    if(!pm3g_io(fd,payload+p.args[i].offset,(size_t)p.args[i].count*p.args[i].size,1)){valid=false;break;}
   if(!valid)break;
  }
 }catch(const std::exception& e){fprintf(stderr,"M3G helper: %s\n",e.what());}
 if(pm_shared)munmap(pm_shared,PM_M3G_LIMIT);
 pm_egl_shutdown();close(fd);return 0;
}
