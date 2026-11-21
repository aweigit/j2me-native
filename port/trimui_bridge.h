#ifndef TRIMUI_BRIDGE_H
#define TRIMUI_BRIDGE_H
#include <stdint.h>
#define PM_MAGIC 0x504d5344u
#define PM_MAX_WIDTH 640
#define PM_MAX_HEIGHT 640
/* Fixed-width fields keep the layout identical in ARM32 and AArch64. */
typedef struct {
    uint32_t magic, sequence, width, height;
    uint16_t pixels[PM_MAX_WIDTH * PM_MAX_HEIGHT];
} PMFrame;
typedef struct { int32_t key, pressed; } PMKey;
typedef struct { uint32_t frequency, duration_ms, volume; } PMTone;
/* Shared helpers implemented in the ARM32 display port. */
int trimui_sdl_tone(int frequency, int duration_ms, int volume);
#endif
