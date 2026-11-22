/* Exercise decoders/mixer without ALSA or a JVM; run with ASan/UBSan. */
#include <assert.h>
#include "../port/pm_audio.c"
static int rpc(int id,int operation,int argument){PMAudioSlot *s=&bridge->slots[id];s->operation=operation;s->argument=argument;__atomic_add_fetch(&s->request,1,__ATOMIC_RELEASE);pm_audio_poll();return s->result;}
int main(int argc,char **argv){
    assert(SDL_Init(0)==0);assert(pm_audio_init());SDL_PauseAudioDevice(device,1);
    const char *files[]={"tone.wav","tone.mp3","tone.mid","tone.ogg","tone.amr"};
    const int count=sizeof(files)/sizeof(files[0]);
    for(int i=0;i<count;i++){
        char path[512];Voice loaded={0};snprintf(path,sizeof(path),"tests/audio/%s",files[i]);assert(load_voice(&loaded,path));assert(loaded.frames>0);loaded.volume=100;loaded.loops=1;loaded.playing=1;voices[i]=loaded;
    }
    assert(voices[4].frames==RATE);
    MidiJob *job=voices[2].job;assert(job);
    uint32_t deadline=SDL_GetTicks()+5000;
    while(__atomic_load_n(&job->ready,__ATOMIC_ACQUIRE)<job->frames &&
          !SDL_TICKS_PASSED(SDL_GetTicks(),deadline))SDL_Delay(1);
    assert(__atomic_load_n(&job->ready,__ATOMIC_ACQUIRE)==job->frames);
    int16_t samples[1024];for(int j=0;j<30;j++)audio_callback(NULL,(Uint8*)samples,sizeof(samples));
    for(int i=0;i<count;i++)assert(voices[i].peak>0);
    for(int i=0;i<count;i++){
        assert(rpc(i,PM_AUDIO_STOP,0)==0);unsigned pos=voices[i].position;audio_callback(NULL,(Uint8*)samples,sizeof(samples));assert(voices[i].position==pos);
        assert(rpc(i,PM_AUDIO_SEEK,300)==300);assert(rpc(i,PM_AUDIO_START,2)==0);
    }
    for(int i=0;i<1000;i++)audio_callback(NULL,(Uint8*)samples,sizeof(samples));
    for(int i=0;i<count;i++){assert(bridge->slots[i].status==2);assert(rpc(i,PM_AUDIO_CLOSE,0)==0);}
    for(int f=1;f<argc;f++) {
        Voice *v=&voices[0];assert(load_voice(v,argv[f]));
        v->volume=100;v->loops=1;v->playing=1;
        while(v->playing)audio_callback(NULL,(Uint8*)samples,sizeof(samples));
        assert(v->peak>0);assert(v->position==v->frames);
        printf("AMR_MIXER_OK %s frames=%u peak=%u\n",argv[f],v->frames,v->peak);
        assert(rpc(0,PM_AUDIO_CLOSE,0)==0);
    }
    pm_audio_close();assert(pcm_bytes==0);
    SDL_Quit();puts("AUDIO_BACKEND_OK");return 0;
}
