/* SDL2 owns the sole audio device. Java players are mixed here, never in the VM. */
#define _POSIX_C_SOURCE 200809L
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "pm_audio.h"
#include "pm_audio_bridge.h"
#define TSF_IMPLEMENTATION
#include "../third_party/audio/tsf.h"
#define TML_IMPLEMENTATION
#include "../third_party/audio/tml.h"
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "../third_party/audio/minimp3_ex.h"
#define STB_VORBIS_HEADER_ONLY
#include "../third_party/audio/stb_vorbis.c"
#define RATE PM_AUDIO_RATE
#define PCM_LIMIT (32u*1024*1024)
#define TOTAL_LIMIT (64u*1024*1024)
#define MIDI_SOURCE_LIMIT (256u*1024)
typedef struct {
    int16_t *pcm; uint32_t frames,position; int playing,loops,volume;uint32_t peak;int reported;
    tsf *synth; tml_message *midi,*event;
    unsigned char *midi_source;
    size_t midi_source_size;
} Voice;
/* Preserve the most recently closed track for games that recreate their
 * MIDI player on pause/resume. Only the frontend thread owns this entry. */
static struct {
    int16_t *pcm;
    uint32_t frames;
    unsigned char *source;
    size_t source_size;
} idle_midi;
static Voice voices[PM_AUDIO_SLOTS];
static SDL_AudioDeviceID device;
static PMAudioBridge *bridge;
static char directory[512];
static tsf *font;
static size_t pcm_bytes;
static unsigned tone_left,tone_length,tone_phase,tone_frequency,tone_volume;
static void midi_event(tsf *f,tml_message *m) {
    switch(m->type) {
    case TML_PROGRAM_CHANGE:tsf_channel_set_presetnumber(f,m->channel,m->program,m->channel==9);break;
    case TML_NOTE_ON:tsf_channel_note_on(f,m->channel,m->key,m->velocity/127.0f);break;
    case TML_NOTE_OFF:tsf_channel_note_off(f,m->channel,m->key);break;
    case TML_PITCH_BEND:tsf_channel_set_pitchwheel(f,m->channel,m->pitch_bend);break;
    case TML_CONTROL_CHANGE:tsf_channel_midi_control(f,m->channel,m->control,m->control_value);break;
    }
}
static void rewind_voice(Voice *v,uint32_t pos) {
    v->position=pos;
    if(v->synth){
        tsf_reset(v->synth);
        for(int ch=0;ch<16;ch++)tsf_channel_set_presetnumber(v->synth,ch,0,ch==9);
        v->event=v->midi;
        while(v->event&&(uint64_t)v->event->time*RATE/1000<pos){midi_event(v->synth,v->event);v->event=v->event->next;}
    }
}
static void audio_callback(void *unused,Uint8 *stream,int length) {
    int16_t *out=(int16_t*)stream;int frames=length/(2*PM_AUDIO_CHANNELS);(void)unused;
    memset(stream,0,length);
    for(int offset=0;offset<frames;offset+=64) {
        int n=frames-offset<64?frames-offset:64;float sum[64]={0},tmp[64];
        for(int id=0;id<PM_AUDIO_SLOTS;id++) {
            Voice *v=&voices[id];int filled=0;
            while(v->playing&&filled<n) {
                if(v->position>=v->frames) {
                    if(v->loops==-1||v->loops>1){if(v->loops>1)v->loops--;rewind_voice(v,0);}
                    else{v->playing=0;__atomic_store_n(&bridge->slots[id].status,2,__ATOMIC_RELEASE);break;}
                }
                int count=n-filled;if((uint32_t)count>v->frames-v->position)count=v->frames-v->position;
                if(v->synth) {
                    while(v->event&&(uint64_t)v->event->time*RATE/1000<=v->position){midi_event(v->synth,v->event);v->event=v->event->next;}
                    if(v->event){uint32_t next=(uint64_t)v->event->time*RATE/1000;if(next>v->position&&next-v->position<(uint32_t)count)count=next-v->position;}
                    tsf_render_float(v->synth,tmp,count,0);
                    for(int j=0;j<count;j++){float val=tmp[j]*v->volume/100.0f;sum[filled+j]+=val;unsigned peak=fabsf(val)*32767;if(peak>v->peak)v->peak=peak;}
                }else for(int j=0;j<count;j++){float val=v->pcm[v->position+j]*(v->volume/(100.0f*32768));sum[filled+j]+=val;unsigned peak=fabsf(val)*32767;if(peak>v->peak)v->peak=peak;}
                v->position+=count;filled+=count;
            }
            __atomic_store_n(&bridge->slots[id].position,(int32_t)((uint64_t)v->position*1000/RATE),__ATOMIC_RELEASE);
        }
        for(int j=0;j<n;j++) {
            if(tone_left){float envelope=fminf(1,fminf((tone_length-tone_left)/240.0f,tone_left/240.0f));sum[j]+=sinf(6.28318530718f*tone_frequency*tone_phase++/RATE)*.36f*tone_volume/100*envelope;tone_left--;}
            float sample=sum[j]*32767;
            int16_t value=(int16_t)(sample>32767?32767:sample< -32768?-32768:sample);
            /* Mix once per frame; duplicate the mono mix for a stereo device. */
            for(int ch=0;ch<PM_AUDIO_CHANNELS;ch++)out[(offset+j)*PM_AUDIO_CHANNELS+ch]=value;
        }
    }
}
static void free_voice(Voice *v) {
    if(v->pcm){pcm_bytes-=v->frames*2u;free(v->pcm);}
    if(v->synth)tsf_close(v->synth);
    if(v->midi)tml_free(v->midi);
    free(v->midi_source);
    memset(v,0,sizeof(*v));
}
static void discard_idle_midi(void) {
    if(idle_midi.pcm)pcm_bytes-=idle_midi.frames*2u;
    free(idle_midi.pcm);
    free(idle_midi.source);
    memset(&idle_midi,0,sizeof(idle_midi));
}
static void close_voice(Voice *v) {
    if(v->pcm&&v->midi_source){
        discard_idle_midi();
        idle_midi.pcm=v->pcm;
        idle_midi.frames=v->frames;
        idle_midi.source=v->midi_source;
        idle_midi.source_size=v->midi_source_size;
        v->pcm=NULL;
        v->midi_source=NULL;
    }
    free_voice(v);
}
static int convert_pcm(Voice *v,const void *src,uint32_t bytes,SDL_AudioFormat format,int channels,int rate) {
    SDL_AudioCVT cvt;uint64_t needed;
    if(channels<1||channels>2||rate<4000||rate>192000||!bytes)return 0;
    if(SDL_BuildAudioCVT(&cvt,format,channels,rate,AUDIO_S16SYS,1,RATE)<0)return 0;
    needed=(uint64_t)bytes*(cvt.len_mult?cvt.len_mult:1);
    if(needed>PCM_LIMIT)return 0;
    if(pcm_bytes+needed>TOTAL_LIMIT)discard_idle_midi();
    if(pcm_bytes+needed>TOTAL_LIMIT)return 0;
    cvt.buf=malloc(needed);if(!cvt.buf)return 0;cvt.len=bytes;memcpy(cvt.buf,src,bytes);
    if(SDL_ConvertAudio(&cvt)<0){free(cvt.buf);return 0;}
    v->pcm=(int16_t*)cvt.buf;v->frames=(cvt.needed?(uint32_t)cvt.len_cvt:bytes)/2;pcm_bytes+=v->frames*2u;return v->frames>0;
}
/* Keep expensive MIDI synthesis and channel resets out of the audio callback.
 * Bound the cache to leave room for the VM, display and 3D engines. */
static void cache_midi(Voice *v) {
    uint64_t bytes=(uint64_t)v->frames*2;
    if(bytes<=8u*1024*1024 && pcm_bytes+bytes>24u*1024*1024)discard_idle_midi();
    if(bytes>8u*1024*1024 || pcm_bytes+bytes>24u*1024*1024){
        fprintf(stderr,"SDL_MIDI_CACHE fallback=streaming bytes=%llu\n",(unsigned long long)bytes);return;
    }
    int16_t *pcm=malloc((size_t)bytes);
    if(!pcm){fprintf(stderr,"SDL_MIDI_CACHE fallback=allocation\n");return;}
    uint32_t pos=0;
    while(pos<v->frames){
        while(v->event&&(uint64_t)v->event->time*RATE/1000<=pos){midi_event(v->synth,v->event);v->event=v->event->next;}
        uint32_t count=v->frames-pos;if(count>64)count=64;
        if(v->event){uint32_t next=(uint64_t)v->event->time*RATE/1000;if(next>pos&&next-pos<count)count=next-pos;}
        tsf_render_short(v->synth,pcm+pos,count,0);pos+=count;
    }
    tsf_close(v->synth);v->synth=NULL;tml_free(v->midi);v->midi=v->event=NULL;
    v->pcm=pcm;pcm_bytes+=(size_t)bytes;v->position=0;
    fprintf(stderr,"SDL_MIDI_CACHE ready frames=%u bytes=%llu\n",v->frames,(unsigned long long)bytes);
}
static void read_midi_source(Voice *v,const char *path) {
    FILE *file=fopen(path,"rb");
    if(!file)return;
    if(fseek(file,0,SEEK_END)==0){
        long size=ftell(file);
        if(size>0 && (unsigned long)size<=MIDI_SOURCE_LIMIT && fseek(file,0,SEEK_SET)==0){
            unsigned char *data=malloc((size_t)size);
            if(data && fread(data,1,(size_t)size,file)==(size_t)size){
                v->midi_source=data;
                v->midi_source_size=(size_t)size;
            }else free(data);
        }
    }
    fclose(file);
}
static int load_voice(Voice *v,const char *path) {
    unsigned char magic[12];FILE *f=fopen(path,"rb");size_t n;if(!f)return 0;n=fread(magic,1,sizeof(magic),f);fclose(f);if(n<4)return 0;
    if(!memcmp(magic,"MThd",4)) {
        read_midi_source(v,path);
        if(v->midi_source && idle_midi.pcm && v->midi_source_size==idle_midi.source_size &&
                !memcmp(v->midi_source,idle_midi.source,v->midi_source_size)){
            free(v->midi_source);
            v->midi_source=idle_midi.source;
            v->pcm=idle_midi.pcm;
            v->frames=idle_midi.frames;
            memset(&idle_midi,0,sizeof(idle_midi));
            fprintf(stderr,"SDL_MIDI_CACHE reuse frames=%u\n",v->frames);
            return 1;
        }
        if(!font){char sf[1024];const char *app=getenv("PHONEME_APP_DIR");snprintf(sf,sizeof(sf),"%s/lib/TimGM6mb.sf2",app?app:".");font=tsf_load_filename(sf);if(font)tsf_set_output(font,TSF_MONO,RATE,-8);}
        if(!font)return 0;
        v->midi=v->midi_source ? tml_load_memory(v->midi_source,(int)v->midi_source_size) : tml_load_filename(path);
        if(!v->midi||!(v->synth=tsf_copy(font)))return 0;
        unsigned duration=0;tml_get_info(v->midi,NULL,NULL,NULL,NULL,&duration);
        if(duration>3600000)return 0;
        v->frames=(uint64_t)(duration+300)*RATE/1000;tsf_set_max_voices(v->synth,64);rewind_voice(v,0);
        fprintf(stderr,"SDL_MEDIA_FORMAT MIDI %ums\n",duration);
        cache_midi(v);
        if(!v->pcm){free(v->midi_source);v->midi_source=NULL;v->midi_source_size=0;}
        return 1;
    }
    if(!memcmp(magic,"RIFF",4)||!memcmp(magic,"FORM",4)) {
        SDL_AudioSpec spec;Uint8 *buf=NULL;Uint32 len=0;
        if(!SDL_LoadWAV(path,&spec,&buf,&len))return 0;
        int ok=convert_pcm(v,buf,len,spec.format,spec.channels,spec.freq);SDL_FreeWAV(buf);
        fprintf(stderr,"SDL_MEDIA_FORMAT WAV rate=%d channels=%d\n",spec.freq,spec.channels);return ok;
    }
    if(!memcmp(magic,"OggS",4)) {
        int err;stb_vorbis *ogg=stb_vorbis_open_filename(path,&err,NULL);if(!ogg)return 0;
        stb_vorbis_info info=stb_vorbis_get_info(ogg);unsigned frames=stb_vorbis_stream_length_in_samples(ogg);int ok=0;
        uint64_t bytes=(uint64_t)frames*info.channels*2;
        if(bytes&&bytes<=PCM_LIMIT){short *buf=malloc(bytes);if(buf){int got=stb_vorbis_get_samples_short_interleaved(ogg,info.channels,buf,bytes/2);ok=convert_pcm(v,buf,got*info.channels*2,AUDIO_S16SYS,info.channels,info.sample_rate);free(buf);}}
        stb_vorbis_close(ogg);fprintf(stderr,"SDL_MEDIA_FORMAT OGG\n");return ok;
    }
    mp3dec_ex_t mp3;int ok=0;
    if(mp3dec_ex_open(&mp3,path,MP3D_SEEK_TO_SAMPLE))return 0;
    if(mp3.samples&&mp3.samples<=PCM_LIMIT/2){short *buf=malloc(mp3.samples*2);if(buf){size_t got=mp3dec_ex_read(&mp3,buf,mp3.samples);ok=convert_pcm(v,buf,got*2,AUDIO_S16SYS,mp3.info.channels,mp3.info.hz);free(buf);}}
    mp3dec_ex_close(&mp3);fprintf(stderr,"SDL_MEDIA_FORMAT MP3\n");return ok;
}
int pm_audio_init(void) {
    char temp[]="/tmp/phoneme-media-XXXXXX",path[600];int fd;
    if(!mkdtemp(temp))return 0;
    snprintf(directory,sizeof(directory),"%s",temp);
    snprintf(path,sizeof(path),"%s/control",directory);fd=open(path,O_CREAT|O_EXCL|O_RDWR,0600);
    if(fd<0||ftruncate(fd,sizeof(PMAudioBridge))){if(fd>=0)close(fd);return 0;}
    bridge=mmap(NULL,sizeof(*bridge),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);close(fd);
    if(bridge==MAP_FAILED){bridge=NULL;return 0;}memset(bridge,0,sizeof(*bridge));bridge->magic=PM_AUDIO_MAGIC;
    setenv("PHONEME_MEDIA_DIR",directory,1);
    SDL_AudioSpec want;SDL_zero(want);want.freq=RATE;want.format=PM_AUDIO_FORMAT;want.channels=PM_AUDIO_CHANNELS;want.samples=PM_AUDIO_SAMPLES;want.callback=audio_callback;
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)==0)device=SDL_OpenAudioDevice(NULL,0,&want,NULL,0);
    if(device){
        fprintf(stderr,"SDL_AUDIO_OUTPUT rate=%d format=0x%x channels=%d samples=%d\n",RATE,PM_AUDIO_FORMAT,PM_AUDIO_CHANNELS,PM_AUDIO_SAMPLES);
        SDL_PauseAudioDevice(device,0);
    }
    return device!=0;
}
void pm_audio_poll(void) {
    if(!bridge)return;
    for(int id=0;id<PM_AUDIO_SLOTS;id++) {
        PMAudioSlot *s=&bridge->slots[id];uint32_t seq=__atomic_load_n(&s->request,__ATOMIC_ACQUIRE);
        if(device){SDL_LockAudioDevice(device);Voice *voice=&voices[id];unsigned peak=voice->peak;int report=peak&&!voice->reported;if(report)voice->reported=1;if(device)SDL_UnlockAudioDevice(device);if(report)fprintf(stderr,"SDL_MEDIA_SAMPLES id=%d peak=%u\n",id+1,peak);}
        if(seq==__atomic_load_n(&s->ack,__ATOMIC_ACQUIRE))continue;
        Voice *v=&voices[id];int result=-1;
        if(s->operation==PM_AUDIO_LOAD) {
            Voice loaded={0};char path[600];snprintf(path,sizeof(path),"%s/%d.media",directory,id+1);
            int ok=device&&load_voice(&loaded,path);unlink(path);
            if(device)SDL_LockAudioDevice(device);
            if(ok){free_voice(v);*v=loaded;v->volume=100;s->duration=(uint64_t)v->frames*1000/RATE;s->position=0;s->status=0;result=0;fprintf(stderr,"SDL_MEDIA_LOADED id=%d duration=%dms\n",id+1,s->duration);}
            else{free_voice(&loaded);fprintf(stderr,"SDL_MEDIA_ERROR id=%d unsupported or invalid media\n",id+1);}
            if(device)SDL_UnlockAudioDevice(device);
        } else {
            if(device)SDL_LockAudioDevice(device);
            if(v->frames||s->operation==PM_AUDIO_CLOSE) {
                result=0;
                switch(s->operation) {
                case PM_AUDIO_START:if(v->position>=v->frames)rewind_voice(v,0);v->loops=s->argument;v->playing=1;__atomic_store_n(&s->status,1,__ATOMIC_RELEASE);break;
                case PM_AUDIO_STOP:v->playing=0;__atomic_store_n(&s->status,0,__ATOMIC_RELEASE);break;
                case PM_AUDIO_SEEK:{uint64_t pos=s->argument<0?0:(uint64_t)s->argument*RATE/1000;if(pos>v->frames)pos=v->frames;rewind_voice(v,(uint32_t)pos);s->position=pos*1000/RATE;result=s->position;break;}
                case PM_AUDIO_VOLUME:v->volume=s->argument<0?0:s->argument>100?100:s->argument;break;
                case PM_AUDIO_CLOSE:close_voice(v);s->status=0;s->position=0;s->duration=0;break;
                default:result=-1;
                }
            }
            if(device)SDL_UnlockAudioDevice(device);
        }
        s->result=result;__atomic_store_n(&s->ack,seq,__ATOMIC_RELEASE);
    }
}
void pm_audio_tone(const PMTone *t) {
    if(!device||!t->frequency||t->frequency>20000)return;
    SDL_LockAudioDevice(device);
    tone_length=tone_left=(uint64_t)RATE*(t->duration_ms>10000?10000:t->duration_ms)/1000;tone_phase=0;tone_frequency=t->frequency;tone_volume=t->volume>100?100:t->volume;
    SDL_UnlockAudioDevice(device);
    fprintf(stderr,"SDL_TONE %uHz %ums volume=%u\n",t->frequency,t->duration_ms,t->volume);
}
void pm_audio_close(void) {
    if(device)SDL_CloseAudioDevice(device);
    device=0;
    for(int i=0;i<PM_AUDIO_SLOTS;i++){free_voice(&voices[i]);if(directory[0]){char p[600];snprintf(p,sizeof(p),"%s/%d.media",directory,i+1);unlink(p);}}
    discard_idle_midi();
    if(font)tsf_close(font);
    font=NULL;
    if(bridge)munmap(bridge,sizeof(*bridge));
    bridge=NULL;
    if(directory[0]){char p[600];snprintf(p,sizeof(p),"%s/control",directory);unlink(p);rmdir(directory);directory[0]=0;}
}
