/* Synchronous JSR-184 RPC: shared array storage, directional transfers and a
 * reusable socket fallback. Exceptions still reach Java at the original call. */
#include <kni.h>
#include "pm_m3g_protocol.h"
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <signal.h>
#include <sys/time.h>
static int pm3g_fd=-1,pm3g_broken;
static pid_t pm3g_child=-1;
static unsigned char *pm3g_shared,*pm3g_arena;
static size_t pm3g_capacity;
static int pm3g_profile_enabled;
static int pm3g_connect(void){
 int pair[2],shared_fd=-1;pid_t child;char path[1024],fdstr[24],sharedstr[24];ssize_t len;
 if(pm3g_broken)return 0;
 if(pm3g_fd>=0)return 1;
 pm3g_profile_enabled=getenv("PHONEME_M3G_PROFILE")!=NULL;
 len=readlink("/proc/self/exe",path,sizeof(path)-32);if(len<=0)return 0;path[len]=0;
 char* slash=strrchr(path,'/');if(!slash)return 0;strcpy(slash+1,"phoneme-m3g");
 if(socketpair(AF_UNIX,SOCK_STREAM,0,pair))return 0;
 if(!getenv("PHONEME_M3G_NO_SHM")){
  char temp[]="/tmp/phoneme-m3g-XXXXXX";shared_fd=mkstemp(temp);
  if(shared_fd>=0){
   unlink(temp);
   if(!ftruncate(shared_fd,PM_M3G_LIMIT)){
    void* memory=mmap(NULL,PM_M3G_LIMIT,PROT_READ|PROT_WRITE,MAP_SHARED,shared_fd,0);
    if(memory!=MAP_FAILED)pm3g_shared=memory;
   }
   if(!pm3g_shared){close(shared_fd);shared_fd=-1;}
  }
 }
 child=fork();if(child<0){close(pair[0]);close(pair[1]);if(shared_fd>=0)close(shared_fd);if(pm3g_shared)munmap(pm3g_shared,PM_M3G_LIMIT);pm3g_shared=NULL;return 0;}
 if(child==0){
  close(pair[0]);snprintf(fdstr,sizeof(fdstr),"%d",pair[1]);snprintf(sharedstr,sizeof(sharedstr),"%d",shared_fd);
  long maxfd=sysconf(_SC_OPEN_MAX);if(maxfd<0||maxfd>65536)maxfd=65536;
  for(int f=3;f<maxfd;f++)if(f!=pair[1]&&f!=shared_fd)close(f);
  execl(path,path,fdstr,sharedstr,(char*)0);perror("phoneme-m3g");_exit(127);
 }
 close(pair[1]);if(shared_fd>=0)close(shared_fd);pm3g_fd=pair[0];pm3g_child=child;
 struct timeval timeout={30,0};setsockopt(pm3g_fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(pm3g_fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));return 1;
}
static int pm3g_prepare(PM3GPacket* p,void** data){
 unsigned bytes=0;int i;
 for(i=0;i<PM_M3G_ARGS;i++){
  PM3GArg* a=&p->args[i];bytes=(bytes+7)&~7U;a->offset=bytes;
  if(a->count>0){
   if(!a->size || a->size>8 || (unsigned)a->count>(PM_M3G_LIMIT-bytes)/a->size)return 0;
   bytes+=a->count*a->size;
  }
 }
 if(!pm3g_connect())return 0;
 if(!pm3g_shared && bytes>pm3g_capacity){
  void* next=realloc(pm3g_arena,bytes);if(!next)return 0;pm3g_arena=next;pm3g_capacity=bytes;
 }
 for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0)
  data[i]=(pm3g_shared?pm3g_shared:pm3g_arena)+p->args[i].offset;
 p->magic=PM_M3G_MAGIC;p->bytes=bytes;p->reserved=pm3g_shared?1:0;return 1;
}
static unsigned long long pm3g_clock(void){struct timeval t;gettimeofday(&t,NULL);return (unsigned long long)t.tv_sec*1000000+t.tv_usec;}
static void pm3g_profile(PM3GPacket* p,unsigned long long elapsed){
 static unsigned long long since,calls,time_us,in_bytes,out_bytes;
 unsigned long long now=pm3g_clock();if(!since)since=now;
 calls++;time_us+=elapsed;
 for(int i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0){
  unsigned n=p->args[i].count*p->args[i].size;
  if(p->args[i].reserved&1)in_bytes+=n;
  if(p->args[i].reserved&2)out_bytes+=n;
 }
 if(now-since>=5000000){
  fprintf(stderr,"M3G_RPC wall_ms=%llu calls=%llu wait_ms=%llu in_kB=%llu out_kB=%llu shared=%d\n",(now-since)/1000,calls,time_us/1000,in_bytes/1024,out_bytes/1024,pm3g_shared!=NULL);
  since=now;calls=time_us=in_bytes=out_bytes=0;
 }
}
static int pm3g_call(PM3GPacket* p,void** data){
 unsigned long long begin=pm3g_profile_enabled?pm3g_clock():0;int i;
 __sync_synchronize();
 if(!pm3g_io(pm3g_fd,p,sizeof(*p),1))goto fail;
 if(!pm3g_shared)for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0&&(p->args[i].reserved&1))
  if(!pm3g_io(pm3g_fd,data[i],p->args[i].count*p->args[i].size,1))goto fail;
 PM3GPacket reply;
 if(!pm3g_io(pm3g_fd,&reply,sizeof(reply),0)||reply.magic!=PM_M3G_MAGIC||reply.opcode!=p->opcode||reply.bytes!=p->bytes||reply.reserved!=p->reserved)goto fail;
 for(i=0;i<PM_M3G_ARGS;i++)if(memcmp(&reply.args[i],&p->args[i],sizeof(PM3GArg)))goto fail;
 if(!pm3g_shared)for(i=0;i<PM_M3G_ARGS;i++)if(p->args[i].count>0&&(p->args[i].reserved&2))
  if(!pm3g_io(pm3g_fd,data[i],p->args[i].count*p->args[i].size,0))goto fail;
 __sync_synchronize();
 p->result=reply.result;memcpy(p->error,reply.error,sizeof(p->error));p->error[127]=0;
 if(pm3g_profile_enabled)pm3g_profile(p,pm3g_clock()-begin);
 return 1;
 fail:if(pm3g_fd>=0)close(pm3g_fd);pm3g_fd=-1;pm3g_broken=1;if(pm3g_child>0){kill(pm3g_child,SIGKILL);waitpid(pm3g_child,NULL,0);pm3g_child=-1;}return 0;
}
