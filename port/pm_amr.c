#include "pm_amr.h"
#include "../third_party/audio/opencore-amr-0.1.6/amrnb/interf_dec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_frame(FILE *file,unsigned char frame[32]) {
    static const unsigned char sizes[16]={13,14,16,18,20,21,27,32,6,0,0,0,0,0,0,1};
    int header=fgetc(file);
    if(header==EOF)return ferror(file)?-1:0;
    unsigned size=sizes[(header>>3)&15];
    if((header&0x83)||!size)return -1;
    memset(frame,0,32);frame[0]=(unsigned char)header;
    return fread(frame+1,1,size-1,file)==size-1?1:-1;
}

int pm_amr_decode(const char *path,int16_t **pcm,uint32_t *samples,uint32_t max_samples) {
    FILE *file=fopen(path,"rb");
    unsigned char magic[6],frame[32];
    uint32_t frames=0;int result=0,read;
    int16_t *output=NULL;void *decoder=NULL;
    *pcm=NULL;*samples=0;
    if(!file)return 0;
#if SIZE_MAX <= UINT32_MAX
    if(max_samples>SIZE_MAX/sizeof(*output))max_samples=SIZE_MAX/sizeof(*output);
#endif
    if(fread(magic,1,6,file)!=6||memcmp(magic,"#!AMR\n",6))goto done;
    /* Validate and count before allocating. Even one-byte NO_DATA frames
     * expand to 160 samples, so compressed size alone is not a safe bound. */
    while((read=read_frame(file,frame))>0) {
        if(frames>=max_samples/160)goto done;
        frames++;
    }
    if(read<0||!frames||fseek(file,6,SEEK_SET))goto done;
    output=malloc((size_t)frames*160*sizeof(*output));
    decoder=Decoder_Interface_init();
    if(!output||!decoder)goto done;
    for(uint32_t i=0;i<frames;i++) {
        if(read_frame(file,frame)!=1)goto done;
        Decoder_Interface_Decode(decoder,frame,output+(size_t)i*160,!(frame[0]&4));
    }
    *pcm=output;*samples=frames*160;output=NULL;result=1;
done:
    if(decoder)Decoder_Interface_exit(decoder);
    free(output);fclose(file);return result;
}
