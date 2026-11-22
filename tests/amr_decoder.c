#define _POSIX_C_SOURCE 200809L
#include "../port/pm_amr.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void malformed(const unsigned char *data,size_t bytes,uint32_t limit,int expected) {
    char path[]="/tmp/phoneme-amr-test-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);
    assert(write(fd,data,bytes)==(ssize_t)bytes);close(fd);
    int16_t *pcm=NULL;uint32_t samples=0;
    assert(pm_amr_decode(path,&pcm,&samples,limit)==expected);
    if(expected)assert(pcm&&samples>0);else assert(!pcm&&!samples);
    free(pcm);unlink(path);
}
int main(int argc,char **argv) {
    int16_t *pcm=NULL;uint32_t samples=0;
    assert(pm_amr_decode("tests/audio/tone.amr",&pcm,&samples,8000));
    assert(samples==8000);int peak=0;
    for(uint32_t i=0;i<samples;i++)if(abs(pcm[i])>peak)peak=abs(pcm[i]);
    assert(peak>100);free(pcm);
    assert(!pm_amr_decode("tests/audio/tone.amr",&pcm,&samples,7999));
    malformed((const unsigned char *)"#!AMR\n",6,8000,0);
    malformed((const unsigned char *)"#!AMR-WB\n",9,8000,0);
    malformed((const unsigned char *)"#!AMR\n\x1c\0",8,8000,0); /* Truncated speech */
    malformed((const unsigned char *)"#!AMR\n\x4c",7,8000,0); /* Reserved mode */
    malformed((const unsigned char *)"#!AMR\n\xfc",7,8000,0); /* Invalid padding */
    malformed((const unsigned char *)"#!AMR\n\x7c\x7c",8,160,0); /* Expansion limit */
    malformed((const unsigned char *)"#!AMR\n\x7c\x78",8,320,1); /* NO_DATA, good/bad quality */
    malformed((const unsigned char *)"#!AMR\n\x44\0\0\0\0\0",12,160,1); /* SID */
    for(int f=1;f<argc;f++) {
        assert(pm_amr_decode(argv[f],&pcm,&samples,8000*60));
        peak=0;for(uint32_t i=0;i<samples;i++)if(abs(pcm[i])>peak)peak=abs(pcm[i]);
        assert(peak>0);printf("AMR_RESOURCE_OK %s samples=%u peak=%d\n",argv[f],samples,peak);free(pcm);
    }
    puts("AMR_DECODER_OK all-modes malformed bounds SID NO_DATA");return 0;
}
