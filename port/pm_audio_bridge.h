#ifndef PM_AUDIO_BRIDGE_H
#define PM_AUDIO_BRIDGE_H
#include <stdint.h>
#define PM_AUDIO_SLOTS 16
#define PM_AUDIO_MAX_BYTES (8*1024*1024)
#define PM_AUDIO_MAGIC 0x504d4155u
/* All shared values are 32-bit and accessed with acquire/release atomics. */
enum { PM_AUDIO_LOAD=1, PM_AUDIO_START, PM_AUDIO_STOP, PM_AUDIO_SEEK,
       PM_AUDIO_VOLUME, PM_AUDIO_CLOSE, PM_AUDIO_POSITION, PM_AUDIO_STATUS,
       PM_AUDIO_DURATION };
typedef struct {
    uint32_t request,ack;
    int32_t operation,argument,result,status,position,duration;
} PMAudioSlot;
typedef struct { uint32_t magic; PMAudioSlot slots[PM_AUDIO_SLOTS]; } PMAudioBridge;
#endif
