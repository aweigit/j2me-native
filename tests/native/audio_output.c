#include "../../port/pm_audio.c"
#include <assert.h>
int main(void){
 assert(pm_audio_init());SDL_PauseAudioDevice(device,1);
 Voice *v=&voices[0];
 v->pcm=malloc(6);v->pcm[0]=1000;v->pcm[1]=2000;v->pcm[2]=3000;
 v->frames=3;v->position=1;v->volume=100;v->playing=1;v->loops=2;pcm_bytes=6;
 int16_t output[8*PM_AUDIO_CHANNELS+2];output[0]=12345;output[8*PM_AUDIO_CHANNELS+1]=12345;
 audio_callback(NULL,(Uint8*)(output+1),8*PM_AUDIO_CHANNELS*2);
 int expected[]={2000,3000,1000,2000,3000,0,0,0};
 for(int i=0;i<8;i++)for(int ch=0;ch<PM_AUDIO_CHANNELS;ch++)assert(abs(output[1+i*PM_AUDIO_CHANNELS+ch]-expected[i])<=1);
 assert(output[0]==12345&&output[8*PM_AUDIO_CHANNELS+1]==12345);
 assert(!v->playing&&bridge->slots[0].status==2);free_voice(v);
 assert(load_voice(v,"tests/audio/tone.wav"));assert(v->frames==RATE);
 PMAudioSlot *s=&bridge->slots[0];s->operation=PM_AUDIO_SEEK;s->argument=500;s->request=1;pm_audio_poll();
 assert(v->position==RATE/2&&s->result==500);free_voice(v);
 tml_message *fixture=tml_load_filename("tests/audio/tone.mid");assert(fixture);
 unsigned duration=0;tml_get_info(fixture,NULL,NULL,NULL,NULL,&duration);tml_free(fixture);
 assert(load_voice(v,"tests/audio/tone.mid"));
 assert(v->pcm&&v->job&&!v->synth&&!v->midi);
 assert(v->frames==(uint64_t)(duration+300)*RATE/1000);
 uint32_t deadline=SDL_GetTicks()+5000;
 while(__atomic_load_n(&v->job->ready,__ATOMIC_ACQUIRE)<v->frames &&
       !SDL_TICKS_PASSED(SDL_GetTicks(),deadline))SDL_Delay(1);
 assert(__atomic_load_n(&v->job->ready,__ATOMIC_ACQUIRE)==v->frames);
 v->position=v->frames-10;v->volume=100;v->playing=1;v->loops=2;
 int16_t midi[4096*PM_AUDIO_CHANNELS];audio_callback(NULL,(Uint8*)midi,sizeof(midi));
 assert(v->loops==1&&v->position==4086&&v->playing);
 int16_t *samples=v->pcm;
 size_t used=pcm_bytes;
 s->operation=PM_AUDIO_CLOSE;s->request=2;pm_audio_poll();
 assert(!v->pcm&&idle_midi.pcm==samples&&pcm_bytes==used);
 assert(load_voice(v,"tests/audio/tone.mid"));
 assert(v->pcm==samples&&!idle_midi.pcm&&!v->playing&&v->position==0&&pcm_bytes==used);
 free_voice(v);
 assert(load_voice(v,"tests/audio/tone.mid"));
 free_voice(v);
 assert(!v->job&&pcm_bytes==0);

 /* An incomplete seek must leave the cursor in place and emit silence. */
 MidiJob pending={0};int16_t prefix[16]={1000};
 v->pcm=prefix;v->frames=16;v->job=&pending;v->playing=1;v->volume=100;
 rewind_voice(v,8);
 memset(midi,0xff,sizeof(midi));
 audio_callback(NULL,(Uint8*)midi,8*PM_AUDIO_CHANNELS*2);
 assert(v->position==8&&v->playing);
 for(int i=0;i<8*PM_AUDIO_CHANNELS;i++)assert(midi[i]==0);
 memset(v,0,sizeof(*v));
 pm_audio_close();printf("AUDIO_OUTPUT_OK rate=%d channels=%d samples=%d PCM/MIDI loop/seek/guards\n",RATE,PM_AUDIO_CHANNELS,PM_AUDIO_SAMPLES);return 0;
}
