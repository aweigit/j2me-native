/* phoneME native client. Renderer is lazy-started and dies with this VM. */
#include <kni.h>
#include "../../m3g/native/pm_m3g_protocol.h"
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <signal.h>
#include <sys/time.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <fcntl.h>
static int pm3g_fd=-1,pm3g_broken;
static pid_t pm3g_child=-1;
static unsigned char* pm_shared;
static int pm_result_array(unsigned op,unsigned index){
 if(op==200)return index==1;
 if(op==201)return index==2||index==4;
 return index==1&&(op==101||op==102||(op>=106&&op<=109)||op==114);
}
static int pm3g_connect(void){
 int pair[2],shared_fd=-1;pid_t child;char path[1024],fdstr[24],shared_str[24];ssize_t len;
 if(pm3g_broken)return 0;
 if(pm3g_fd>=0)return 1;
 len=readlink("/proc/self/exe",path,sizeof(path)-32);if(len<=0)return 0;path[len]=0;
 char* slash=strrchr(path,'/');if(!slash)return 0;strcpy(slash+1,"phoneme-micro3d");
 if(socketpair(AF_UNIX,SOCK_STREAM,0,pair))return 0;
 #ifdef SYS_memfd_create
 shared_fd=syscall(SYS_memfd_create,"phoneme-micro3d",0);
 #endif
 if(shared_fd<0){char temp[]="/tmp/phoneme-micro3d-XXXXXX";shared_fd=mkstemp(temp);if(shared_fd>=0)unlink(temp);}
 if(shared_fd>=0){
  if(ftruncate(shared_fd,PM_M3G_LIMIT)==0){void* memory=mmap(NULL,PM_M3G_LIMIT,PROT_READ|PROT_WRITE,MAP_SHARED,shared_fd,0);if(memory!=MAP_FAILED)pm_shared=memory;}
  if(!pm_shared){close(shared_fd);shared_fd=-1;}
 }
 child=fork();if(child<0){close(pair[0]);close(pair[1]);return 0;}
 if(child==0){
  close(pair[0]);snprintf(fdstr,sizeof(fdstr),"%d",pair[1]);snprintf(shared_str,sizeof(shared_str),"%d",shared_fd);
  /* Drop inherited input/audio fds; only the RPC socket belongs to this helper. */
  long maxfd=sysconf(_SC_OPEN_MAX);if(maxfd<0||maxfd>65536)maxfd=65536;
  for(int f=3;f<maxfd;f++)if(f!=pair[1]&&f!=shared_fd)close(f);
  execl(path,path,fdstr,shared_str,(char*)0);perror("phoneme-micro3d");_exit(127);
 }
 close(pair[1]);if(shared_fd>=0)close(shared_fd);pm3g_fd=pair[0];pm3g_child=child;
 struct timeval timeout={30,0};setsockopt(pm3g_fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(pm3g_fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));return 1;
}
static uint64_t pm_perf_now(void){struct timeval t;gettimeofday(&t,NULL);return (uint64_t)t.tv_sec*1000000+t.tv_usec;}
static unsigned perf_calls[256];static uint64_t perf_time[256],perf_bytes[256],perf_begin;static int perf_enabled=-1,perf_frames;
static int pm3g_exchange(PM3GPacket* p,void** data){
 uint64_t perf_start=0;if(perf_enabled<0)perf_enabled=getenv("PHONEME_MICRO3D_PROFILE")!=NULL;
 if(perf_enabled){perf_start=pm_perf_now();if(!perf_begin)perf_begin=perf_start;}

 unsigned bytes=0;int i;
 for(i=0;i<PM_M3G_ARGS;i++){p->args[i].offset=bytes;if(p->args[i].count>0)bytes+=p->args[i].count*p->args[i].size;}
 p->magic=PM_M3G_MAGIC;p->bytes=bytes;
 if(!pm3g_connect())goto fail;
 p->reserved=pm_shared?1:0;
 if(pm_shared){
  for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0){
   int output_only=p->opcode==114&&i==1&&((int*)data[0])[6]==0&&p->args[i].count==((int*)data[0])[2]*((int*)data[0])[3]*4;
   if(!output_only)memcpy(pm_shared+p->args[i].offset,data[i],p->args[i].count*p->args[i].size);
  }
  __sync_synchronize();
 }
 if(!pm3g_io(pm3g_fd,p,sizeof(*p),1))goto fail;
 if(!pm_shared)for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0&&!pm3g_io(pm3g_fd,data[i],p->args[i].count*p->args[i].size,1))goto fail;
 PM3GPacket reply;
 if(!pm3g_io(pm3g_fd,&reply,sizeof(reply),0)||reply.magic!=PM_M3G_MAGIC||reply.opcode!=p->opcode||reply.bytes!=(p->opcode==250?0:bytes))goto fail;
 for(i=0;i<PM_M3G_ARGS;i++)if(memcmp(&reply.args[i],&p->args[i],sizeof(PM3GArg)))goto fail;
 if(pm_shared){__sync_synchronize();for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0&&pm_result_array(p->opcode,i))memcpy(data[i],pm_shared+p->args[i].offset,p->args[i].count*p->args[i].size);}
 else if(p->opcode!=250)for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0&&!pm3g_io(pm3g_fd,data[i],p->args[i].count*p->args[i].size,0))goto fail;
 p->result=reply.result;memcpy(p->error,reply.error,sizeof(p->error));p->error[127]=0;
 if(perf_enabled){unsigned op=p->opcode;if(op<256){perf_calls[op]++;perf_time[op]+=pm_perf_now()-perf_start;perf_bytes[op]+=bytes;}if(op==100)perf_frames++;
 if(pm_perf_now()-perf_begin>=5000000){
  fprintf(stderr,"MICRO3D_PERF wall_ms=%llu binds=%d",(unsigned long long)((pm_perf_now()-perf_begin)/1000),perf_frames);
  for(unsigned i=0;i<256;i++)if(perf_calls[i])fprintf(stderr," op%u=%u/%llums/%llukB",i,perf_calls[i],(unsigned long long)(perf_time[i]/1000),(unsigned long long)(perf_bytes[i]/1024));
  fprintf(stderr,"\n");memset(perf_calls,0,sizeof(perf_calls));memset(perf_time,0,sizeof(perf_time));memset(perf_bytes,0,sizeof(perf_bytes));perf_frames=0;perf_begin=pm_perf_now();
 }}return 1;
 fail:if(pm3g_fd>=0)close(pm3g_fd);pm3g_fd=-1;pm3g_broken=1;if(pm3g_child>0){kill(pm3g_child,SIGKILL);waitpid(pm3g_child,NULL,0);pm3g_child=-1;}return 0;
}

/* Commands without return values are copied into an ordered batch. Queries and
 * readbacks flush the batch before observing results; buffers can be freed as
 * soon as this function returns. This preserves GL ordering across KNI calls. */
static unsigned char* pm_queue;static size_t pm_queue_size,pm_queue_capacity;
static int pm_deferred(unsigned op){
 if(op>=1&&op<=37)return op!=12&&op!=13&&op!=24&&op!=25;
 return op==103||(op>=110&&op<=113)||op==115||op==116||op==117;
}
static int pm_flush_queue(void){
 PM3GPacket p;void* data[PM_M3G_ARGS]={0};int ok;
 if(!pm_queue_size)return 1;
 memset(&p,0,sizeof(p));p.opcode=250;p.args[0].count=pm_queue_size;p.args[0].size=1;data[0]=pm_queue;
 ok=pm3g_exchange(&p,data);pm_queue_size=0;return ok&&!p.error[0];
}
static int pm3g_call(PM3GPacket* p,void** data){
 size_t bytes=0,needed;unsigned i;
 if(!pm_deferred(p->opcode)){if(!pm_flush_queue())return 0;return pm3g_exchange(p,data);}
 for(i=0;i<PM_M3G_ARGS;i++){p->args[i].offset=bytes;if(p->args[i].count>0)bytes+=(size_t)p->args[i].count*p->args[i].size;}
 needed=4+sizeof(*p)+bytes;
 if(needed>PM_M3G_LIMIT){if(!pm_flush_queue())return 0;return pm3g_exchange(p,data);}
 if(pm_queue_size+needed>2*1024*1024 && !pm_flush_queue())return 0;
 if(pm_queue_size+needed>pm_queue_capacity){
  size_t cap=pm_queue_capacity?pm_queue_capacity:65536;void* next;
  while(cap<pm_queue_size+needed)cap*=2;
  next=realloc(pm_queue,cap);
  if(!next){if(!pm_flush_queue())return 0;return pm3g_exchange(p,data);}
  pm_queue=next;pm_queue_capacity=cap;
 }
 p->magic=PM_M3G_MAGIC;p->bytes=bytes;
 uint32_t length=sizeof(*p)+bytes;memcpy(pm_queue+pm_queue_size,&length,4);pm_queue_size+=4;
 memcpy(pm_queue+pm_queue_size,p,sizeof(*p));pm_queue_size+=sizeof(*p);
 for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0){size_t n=(size_t)p->args[i].count*p->args[i].size;memcpy(pm_queue+pm_queue_size,data[i],n);pm_queue_size+=n;}
 p->result=0;return 2;
}
