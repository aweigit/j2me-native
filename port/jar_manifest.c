/* Bounded ZIP reader: stored/deflate entries, CRC verification, no extraction paths. */
#include "pm_library.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>
static unsigned u16(const unsigned char *p) { return p[0]|(unsigned)p[1]<<8; }
static uint32_t u32(const unsigned char *p) { return u16(p)|(uint32_t)u16(p+2)<<16; }
int pm_zip_read(const char *path,const char *entry,unsigned char **output,size_t *length,size_t limit) {
    *output=NULL; *length=0;
    FILE *f=fopen(path,"rb");
    unsigned char *tail=NULL,*packed=NULL,*plain=NULL,header[46];
    long size,tail_size,end=-1;
    unsigned entries,method=0,packed_size=0,plain_size=0,crc=0,local=0;
    int result=0,found=0;
    if(!f) return 0;
    if(fseek(f,0,SEEK_END)||(size=ftell(f))<22) goto done;
    tail_size=size>65557?65557:size;
    tail=malloc(tail_size);
    if(!tail||fseek(f,size-tail_size,SEEK_SET)||fread(tail,1,tail_size,f)!=(size_t)tail_size) goto done;
    for(long i=tail_size-22;i>=0;i--) if(u32(tail+i)==0x06054b50u && i+22+u16(tail+i+20)==tail_size) { end=i; break; }
    if(end<0||u16(tail+end+4)||u16(tail+end+6)) goto done;
    entries=u16(tail+end+10);
    if(entries>10000||fseek(f,u32(tail+end+16),SEEK_SET)) goto done;
    for(unsigned i=0;i<entries;i++) {
        char name[256];
        if(fread(header,1,46,f)!=46||u32(header)!=0x02014b50u) goto done;
        unsigned nl=u16(header+28),extra=u16(header+30)+u16(header+32);
        if(nl>=sizeof(name)) { if(fseek(f,nl+extra,SEEK_CUR)) goto done; continue; }
        if(fread(name,1,nl,f)!=nl) goto done;
        name[nl]=0;
        if(!strcmp(name,entry) || (!strcasecmp(entry,"META-INF/MANIFEST.MF") && !strcasecmp(name,entry))) {
            if(u16(header+8)&1) goto done;
            method=u16(header+10);crc=u32(header+16);packed_size=u32(header+20);
            plain_size=u32(header+24);local=u32(header+42);found=1;break;
        }
        if(fseek(f,extra,SEEK_CUR)) goto done;
    }
    if(!found||!plain_size||plain_size>limit||packed_size>limit+65536) goto done;
    if(fseek(f,local,SEEK_SET)||fread(header,1,30,f)!=30||u32(header)!=0x04034b50u) goto done;
    if(fseek(f,u16(header+26)+u16(header+28),SEEK_CUR)) goto done;
    packed=malloc(packed_size?packed_size:1);plain=malloc(plain_size+1);
    if(!packed||!plain||fread(packed,1,packed_size,f)!=packed_size) goto done;
    if(method==0) { if(packed_size!=plain_size) goto done;memcpy(plain,packed,plain_size); }
    else if(method==8) {
        z_stream z;memset(&z,0,sizeof(z));z.next_in=packed;z.avail_in=packed_size;z.next_out=plain;z.avail_out=plain_size;
        if(inflateInit2(&z,-MAX_WBITS)!=Z_OK) goto done;
        int zr=inflate(&z,Z_FINISH);inflateEnd(&z);
        if(zr!=Z_STREAM_END||z.total_out!=plain_size) goto done;
    } else goto done;
    if((uint32_t)crc32(0,plain,plain_size)!=crc) goto done;
    plain[plain_size]=0;
    *output=plain; *length=plain_size; plain=NULL; result=1;
done:
    fclose(f);free(tail);free(packed);free(plain);return result;
}

/* Unfold JAR/JAD lines without modifying the input buffer. */
int pm_property(const char *text,const char *key,char *out,size_t capacity) {
    size_t keylen=strlen(key);
    const char *p=text;
    if(!capacity) return 0;
    out[0]=0;
    while(*p) {
        const char *end=strchr(p,'\n'); if(!end) end=p+strlen(p);
        int match=(size_t)(end-p)>keylen && !strncasecmp(p,key,keylen) && p[keylen]==':';
        const char *value=match?p+keylen+1:p;
        if(match) while(value<end && (*value==' '||*value=='\t')) value++;
        size_t used=0;
        for(;;) {
            const char *last=end; if(last>value && last[-1]=='\r') last--;
            if(match) {
                size_t n=last>value?(size_t)(last-value):0;
                if(n>=capacity-used) return 0;
                memcpy(out+used,value,n); used+=n;
            }
            p=*end?end+1:end;
            if(*p!=' ') break;
            value=p+1;end=strchr(value,'\n');if(!end) end=value+strlen(value);
        }
        if(match) { while(used && (out[used-1]==' '||out[used-1]=='\t')) used--;out[used]=0;return used>0; }
    }
    return 0;
}
int pm_jar_main_class(const char *path,char *output,size_t capacity) {
    unsigned char *manifest;size_t size;char value[2048];int ok=0;
    if(!pm_zip_read(path,"META-INF/MANIFEST.MF",&manifest,&size,65536)) return 0;
    if(pm_property((char*)manifest,"MIDlet-1",value,sizeof(value))) {
        char *p=strchr(value,',');if(p) p=strchr(p+1,',');
        if(p) { p++;while(*p==' '||*p=='\t') p++;if(*p && strlen(p)<capacity) { strcpy(output,p);ok=1; } }
    }
    free(manifest);return ok;
}
