#ifndef PM_AUDIO_H
#define PM_AUDIO_H
#include "trimui_bridge.h"
#define PM_AUDIO_RATE 48000
#define PM_AUDIO_CHANNELS 1
#define PM_AUDIO_SAMPLES 1024
#define PM_AUDIO_FORMAT AUDIO_S16SYS
int pm_audio_init(void);
void pm_audio_poll(void);
void pm_audio_tone(const PMTone *tone);
void pm_audio_close(void);
#endif
