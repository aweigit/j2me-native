/* MMAPI audio RPC: ARM32 VM -> AArch64 SDL2 frontend. */
#include <kni.h>
#include <pm_audio_bridge.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
static PMAudioBridge *bridge;
static unsigned allocated;
static int connect_audio(void) {
    char path[512]; const char *dir=getenv("PHONEME_MEDIA_DIR"); int fd;struct stat st;
    if(bridge) return 1;
    if(!dir || snprintf(path,sizeof(path),"%s/control",dir)>=(int)sizeof(path))return 0;
    fd=open(path,O_RDWR);if(fd<0)return 0;
    if(fstat(fd,&st)||st.st_size!=sizeof(PMAudioBridge)){close(fd);return 0;}
    bridge=mmap(NULL,sizeof(*bridge),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);close(fd);
    if(bridge==MAP_FAILED){bridge=NULL;return 0;}
    return bridge->magic==PM_AUDIO_MAGIC;
}
static int command(int id,int op,int arg) {
    PMAudioSlot *s;unsigned seq;int i;
    if(!connect_audio()||id<1||id>PM_AUDIO_SLOTS||!(allocated&(1u<<(id-1))))return -1;
    s=&bridge->slots[id-1];
    if(op==PM_AUDIO_POSITION)return __atomic_load_n(&s->position,__ATOMIC_ACQUIRE);
    if(op==PM_AUDIO_STATUS)return __atomic_load_n(&s->status,__ATOMIC_ACQUIRE);
    if(op==PM_AUDIO_DURATION)return __atomic_load_n(&s->duration,__ATOMIC_ACQUIRE);
    if(__atomic_load_n(&s->request,__ATOMIC_ACQUIRE)!=__atomic_load_n(&s->ack,__ATOMIC_ACQUIRE))return -1;
    s->operation=op;s->argument=arg;seq=s->request+1;
    __atomic_store_n(&s->request,seq,__ATOMIC_RELEASE);
    for(i=0;i<5000;i++) {
        if(__atomic_load_n(&s->ack,__ATOMIC_ACQUIRE)==seq)return s->result;
        usleep(1000);
    }
    return -1;
}
KNIEXPORT KNI_RETURNTYPE_INT KNIDECL(javax_microedition_media_SDLPlayer_open0) {
    int id=-1,i,len,fd=-1,ok=1;char path[512];jbyte buf[4096];
    KNI_StartHandles(1);KNI_DeclareHandle(data);KNI_GetParameterAsObject(1,data);
    len=KNI_GetArrayLength(data);
    if(connect_audio()&&len>0&&len<=PM_AUDIO_MAX_BYTES) {
        for(i=0;i<PM_AUDIO_SLOTS;i++)if(!(allocated&(1u<<i))){id=i+1;allocated|=1u<<i;break;}
        if(id>0) {
            snprintf(path,sizeof(path),"%s/%d.media",getenv("PHONEME_MEDIA_DIR"),id);
            fd=open(path,O_WRONLY|O_CREAT|O_TRUNC,0600);
            if(fd<0)ok=0;
            for(i=0;ok&&i<len;) {
                int n=len-i>(int)sizeof(buf)?(int)sizeof(buf):len-i,done=0;
                KNI_GetRawArrayRegion(data,i,n,buf);
                while(done<n){int w=write(fd,buf+done,n-done);if(w<=0){ok=0;break;}done+=w;}i+=n;
            }
            if(fd>=0)close(fd);
            if(!ok||command(id,PM_AUDIO_LOAD,0)<0){allocated&=~(1u<<(id-1));id=-1;}
            unlink(path);
        }
    }
    KNI_EndHandles();KNI_ReturnInt(id);
}
KNIEXPORT KNI_RETURNTYPE_INT KNIDECL(javax_microedition_media_SDLPlayer_command0) {
    int id=KNI_GetParameterAsInt(1),op=KNI_GetParameterAsInt(2),arg=KNI_GetParameterAsInt(3);
    int result=command(id,op,arg);
    if(op==PM_AUDIO_CLOSE&&id>0&&id<=PM_AUDIO_SLOTS&&result>=0)allocated&=~(1u<<(id-1));
    KNI_ReturnInt(result);
}
