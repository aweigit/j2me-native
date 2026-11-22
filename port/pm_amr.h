#ifndef PM_AMR_H
#define PM_AMR_H
#include <stdint.h>
/* Decode a single-channel AMR-NB storage file to 8000 Hz signed PCM.
 * The caller owns *pcm on success. Reject empty/truncated/reserved frames. */
int pm_amr_decode(const char *path,int16_t **pcm,uint32_t *samples,uint32_t max_samples);
#endif
