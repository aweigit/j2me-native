/* Independent count of frames committed by the VM, not SDL presentation ticks. */
#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <glob.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include "trimui_bridge.h"
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(void){
 PMFrame* frame=NULL;int tries;
 for(tries=0;tries<500&&!frame;tries++){
  glob_t paths={0};if(!glob("/tmp/phoneme-sdl-??????",0,NULL,&paths))for(size_t i=0;i<paths.gl_pathc;i++){
   int fd=open(paths.gl_pathv[i],O_RDONLY);if(fd<0)continue;struct stat st;if(fstat(fd,&st)||st.st_size<16){close(fd);continue;}
   PMFrame* p=mmap(NULL,16,PROT_READ,MAP_SHARED,fd,0);close(fd);
   if(p!=MAP_FAILED){if(p->magic==PM_MAGIC){frame=p;break;}munmap(p,16);}
  }
  globfree(&paths);if(!frame)usleep(10000);
 }
 if(!frame)return 1;
 uint32_t before=__atomic_load_n(&frame->sequence,__ATOMIC_ACQUIRE)&~1u;double prev=now();
 printf("VM_FRAME_SAMPLE t=%.3f seq=%u size=%ux%u\n",prev,before,frame->width,frame->height);fflush(stdout);
 for(int n=0;n<5;n++){
  sleep(5);uint32_t seq=__atomic_load_n(&frame->sequence,__ATOMIC_ACQUIRE)&~1u;double t=now();
  printf("VM_FRAME_SAMPLE t=%.3f seq=%u fps=%.2f\n",t,seq,((seq-before)/2)/(t-prev));fflush(stdout);before=seq;prev=t;
 }
 munmap(frame,16);return 0;
}
