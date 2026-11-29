#define _XOPEN_SOURCE 700
#include "pm_library.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
const int pm_default_keys[PM_ACTIONS]=PM_DEFAULT_KEYS;
const char *pm_action_names[PM_ACTIONS]={
    "Up","Down","Left","Right","A","B","X","Y","L1","R1","Select","Start","L2","R2","L3","R3"
};
const PMResolution pm_resolutions[]={
    {128,128},{128,160},{132,176},{176,208},{176,220},{208,208},{240,320},
    {320,240},{240,400},{320,480},{352,416},{360,640},{480,640},{640,360}
};
const int pm_resolution_count=sizeof(pm_resolutions)/sizeof(pm_resolutions[0]);
int pm_resolution_nearest(int width,int height) {
    int best=0;long distance=LONG_MAX;
    for(int i=0;i<pm_resolution_count;i++){
        long dx=(long)width-pm_resolutions[i].width,dy=(long)height-pm_resolutions[i].height;
        long score=labs(dx)+labs(dy);
        if(score<distance){distance=score;best=i;}
    }
    return best;
}
static int join(char *out,size_t cap,const char *a,const char *b) {
    int n=snprintf(out,cap,"%s/%s",a,b);return n>=0&&(size_t)n<cap;
}
static int directory(const char *path) {
    struct stat s;
    if(!mkdir(path,0755)) return 1;
    return errno==EEXIST && !lstat(path,&s) && S_ISDIR(s.st_mode);
}
static int regular(const char *path) { struct stat s;return !lstat(path,&s)&&S_ISREG(s.st_mode); }
static int inside(const char *root,const char *path) {
    char r[PATH_MAX],p[PATH_MAX];
    if(!realpath(root,r)||!realpath(path,p)) return 0;
    size_t n=strlen(r);return !strncmp(r,p,n) && (p[n]=='/'||!p[n]);
}
static int suffix(const char *s,const char *ext) { size_t n=strlen(s),m=strlen(ext);return n>=m&&!strcasecmp(s+n-m,ext); }
static char *read_text(const char *path) {
    FILE *f=fopen(path,"rb");if(!f)return NULL;
    char *s=malloc(65537);if(!s){fclose(f);return NULL;}
    size_t n=fread(s,1,65537,f);int bad=ferror(f);fclose(f);
    if(n>65536||bad||memchr(s,0,n)){free(s);return NULL;}s[n]=0;return s;
}
static char *trim(char *s) { while(*s==' '||*s=='\t')s++;size_t n=strlen(s);while(n&&(s[n-1]==' '||s[n-1]=='\t'))s[--n]=0;return s; }
static int fingerprint(const char *path,char id[17]) {
    FILE *f=fopen(path,"rb");if(!f)return 0;
    uint64_t h=UINT64_C(14695981039346656037);unsigned char b[16384];size_t n;
    while((n=fread(b,1,sizeof(b),f))) for(size_t i=0;i<n;i++){h^=b[i];h*=UINT64_C(1099511628211);}
    int ok=!ferror(f);fclose(f);snprintf(id,17,"%016llx",(unsigned long long)h);return ok;
}
static int sibling(const char *jar,const char *ext,char *out,size_t cap) {
    const char *slash=strrchr(jar,'/');char dir[PATH_MAX],base[PATH_MAX];
    if(!slash)return 0;
    size_t n=slash-jar;if(n>=sizeof(dir))return 0;memcpy(dir,jar,n);dir[n]=0;
    snprintf(base,sizeof(base),"%s",slash+1);char *dot=strrchr(base,'.');if(!dot)return 0;*dot=0;
    DIR *d=opendir(dir);if(!d)return 0;struct dirent *e;int found=0;
    while((e=readdir(d))) {size_t l=strlen(e->d_name);if(l==strlen(base)+strlen(ext)&&!strncasecmp(e->d_name,base,strlen(base))&&suffix(e->d_name,ext)) {found=join(out,cap,dir,e->d_name)&&regular(out);if(found)break;}}
    closedir(d);if(!found)out[0]=0;return found;
}
static void metadata(const char *text,PMGame *g) {
    char value[2048];
    pm_property(text,"MIDlet-Name",g->name,sizeof(g->name));
    pm_property(text,"MIDlet-Version",g->version,sizeof(g->version));
    pm_property(text,"MIDlet-Vendor",g->vendor,sizeof(g->vendor));
    pm_property(text,"MIDlet-Icon",g->icon,sizeof(g->icon));
    if(pm_property(text,"MIDlet-1",value,sizeof(value))) {
        char *a=strchr(value,','),*b=a?strchr(a+1,','):NULL;
        if(a&&b) {*a=0;*b=0;const char *entry_name=trim(value);
            if(!g->name[0])snprintf(g->name,sizeof(g->name),"%s",entry_name);
            if(!g->icon[0])snprintf(g->icon,sizeof(g->icon),"%s",trim(a+1));
            snprintf(g->main_class,sizeof(g->main_class),"%s",trim(b+1));}
    }
    const char *keys[]={"Nokia-MIDlet-Original-Display-Size","MIDlet-Screen-Size","MicroEmulator-Screen-Size"};
    for(unsigned i=0;i<sizeof(keys)/sizeof(keys[0]);i++) if(pm_property(text,keys[i],value,sizeof(value))) {
        int w,h;if((sscanf(value,"%d , %d",&w,&h)==2||sscanf(value,"%dx%d",&w,&h)==2)&&w>=64&&w<=640&&h>=64&&h<=640){g->suggested_w=w;g->suggested_h=h;break;}
    }
}
/* JAD only resolves local files next to it: no network download or path traversal. */
static int jad_jar(const char *path,char *jar,size_t cap) {
    char *text=read_text(path),url[1024],dir[PATH_MAX];int ok=0;
    if(!text)return 0;
    if(pm_property(text,"MIDlet-Jar-URL",url,sizeof(url))&&!strchr(url,'/')&&!strchr(url,'\\')&&!strchr(url,':')&&suffix(url,".jar")) {
        snprintf(dir,sizeof(dir),"%s",path);char *p=strrchr(dir,'/');if(p){*p=0;ok=join(jar,cap,dir,url)&&regular(jar);}
    }
    if(!ok)ok=sibling(path,".jar",jar,cap);
    free(text);return ok;
}
static void find_jad(const char *jar,char *jad,size_t capacity) {
    if(sibling(jar,".jad",jad,capacity))return;
    char dir[PATH_MAX];snprintf(dir,sizeof(dir),"%s",jar);
    char *slash=strrchr(dir,'/');if(!slash)return;*slash=0;
    DIR *d=opendir(dir);if(!d)return;struct dirent *e;
    while((e=readdir(d)))if(suffix(e->d_name,".jad")) {
        char candidate[PATH_MAX],resolved[PATH_MAX];
        if(join(candidate,sizeof(candidate),dir,e->d_name)&&regular(candidate)&&jad_jar(candidate,resolved,sizeof(resolved))&&!strcmp(resolved,jar)) {
            snprintf(jad,capacity,"%s",candidate);break;
        }
    }
    closedir(d);
}
static int read_game(const char *path,PMGame *g,char *error,size_t cap,int hash) {
    unsigned char *manifest=NULL;size_t n;char resolved[PATH_MAX];memset(g,0,sizeof(*g));
    if(!realpath(path,resolved)||!regular(resolved))goto invalid;
    if(suffix(resolved,".jad")) {
        snprintf(g->jad,sizeof(g->jad),"%s",resolved);
        if(!jad_jar(resolved,g->path,sizeof(g->path))) {snprintf(error,cap,"JAD needs a local JAR next to it");return 0;}
    } else {
        snprintf(g->path,sizeof(g->path),"%s",resolved);
        find_jad(resolved,g->jad,sizeof(g->jad));
    }
    if(!pm_zip_read(g->path,"META-INF/MANIFEST.MF",&manifest,&n,65536))goto invalid;
    metadata((char*)manifest,g);free(manifest);manifest=NULL;
    if(g->jad[0]) {
        char *jad=read_text(g->jad);if(jad){PMGame overlay;memset(&overlay,0,sizeof(overlay));metadata(jad,&overlay);free(jad);
#define OVER(field) if(overlay.field[0])snprintf(g->field,sizeof(g->field),"%s",overlay.field)
            OVER(name);OVER(version);OVER(vendor);OVER(icon);OVER(main_class);
#undef OVER
            if(overlay.suggested_w){g->suggested_w=overlay.suggested_w;g->suggested_h=overlay.suggested_h;}
        }
    }
    if(!g->name[0])snprintf(g->name,sizeof(g->name),"%s",strrchr(g->path,'/')+1);
    if(!g->main_class[0]||strchr(g->main_class,'/')||strchr(g->main_class,' '))goto invalid;
    if(hash&&!fingerprint(g->path,g->id))goto invalid;
    g->valid=1;return 1;
invalid:
    free(manifest);snprintf(error,cap,"Invalid JAR or missing MIDlet-1");return 0;
}
int pm_game_preview(const char *path,PMGame *g,char *error,size_t cap) {
    return read_game(path,g,error,cap,0);
}
int pm_game_read(const char *path,PMGame *g,char *error,size_t cap) {
    return read_game(path,g,error,cap,1);
}
static int compare(const void *a,const void *b) { const PMEntry *x=a,*y=b;if(x->directory!=y->directory)return y->directory-x->directory;return strcasecmp(x->name,y->name); }
int pm_scan(const char *root,const char *path,PMEntry *entries,int capacity) {
    if(!inside(root,path)){errno=EPERM;return -1;}
    DIR *dir=opendir(path);if(!dir)return -1;
    struct dirent *e;int count=0,overflow=0;
    while((e=readdir(dir))) {
        if(e->d_name[0]=='.')continue;
        PMEntry row;struct stat st;memset(&row,0,sizeof(row));
        if(!join(row.path,sizeof(row.path),path,e->d_name)||lstat(row.path,&st))continue;
        row.directory=S_ISDIR(st.st_mode);
        if(!row.directory && (!S_ISREG(st.st_mode)||(!suffix(e->d_name,".jar")&&!suffix(e->d_name,".jad"))))continue;
        /* A sidecar JAD is represented by its JAR, never as a duplicate game. */
        if(suffix(e->d_name,".jad")) {char jar[PATH_MAX];if(jad_jar(row.path,jar,sizeof(jar)))continue;}
        if(count==capacity){overflow=1;continue;}
        snprintf(row.name,sizeof(row.name),"%s",e->d_name);
        if(!row.directory) {PMGame g;char err[128];if(pm_game_preview(row.path,&g,err,sizeof(err)))snprintf(row.name,sizeof(row.name),"%s",g.name);}
        entries[count++]=row;
    }
    closedir(dir);if(overflow){errno=EOVERFLOW;return -1;}qsort(entries,count,sizeof(*entries),compare);return count;
}
int pm_make_directories(const char *root) {
    const char *names[]={"games","userdata"};char p[PATH_MAX];
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(!join(p,sizeof(p),root,names[i])||!directory(p))return 0;
    return 1;
}
static int game_id(const char *id) {
    return strlen(id)==16 && strspn(id,"0123456789abcdef")==16;
}

/* Keep complete UTF-8 characters and replace invalid filename bytes. */
static size_t utf8_char_bytes(const unsigned char *p,size_t remaining) {
    unsigned lead=p[0];
    if(lead<0x80)return 1;
    size_t n=lead>=0xc2&&lead<=0xdf?2:lead>=0xe0&&lead<=0xef?3:lead>=0xf0&&lead<=0xf4?4:0;
    if(!n||remaining<n)return 0;
    for(size_t i=1;i<n;i++)if((p[i]&0xc0)!=0x80)return 0;
    if((lead==0xe0&&p[1]<0xa0)||(lead==0xed&&p[1]>=0xa0)||
       (lead==0xf0&&p[1]<0x90)||(lead==0xf4&&p[1]>=0x90))return 0;
    return n;
}

static void home_name(const PMGame *g,char name[140]) {
    const unsigned char *p=(const unsigned char *)g->name;
    while(*p=='.'||*p==' ')p++;
    size_t remaining=strlen((const char *)p),used=0;
    while(remaining&&used<120) {
        size_t n=utf8_char_bytes(p,remaining);
        if(!n||*p<32||*p==127||(*p<128&&strchr("<>:\"/\\|?*",*p))) {
            name[used++]='_';
            n=1;
        } else {
            if(n>120-used)break;
            memcpy(name+used,p,n);
            used+=n;
        }
        p+=n;
        remaining-=n;
    }
    while(used&&(name[used-1]==' '||name[used-1]=='.'))used--;
    if(!used){memcpy(name,"game",4);used=4;}
    snprintf(name+used,140-used," [%s]",g->id);
}

static int named_home(DIR *dir,const char *data,const char *id,char *out,size_t cap) {
    char tail[20];
    snprintf(tail,sizeof(tail)," [%s]",id);
    for(;;) {
        errno=0;
        struct dirent *e=readdir(dir);
        if(!e)return errno?-1:0;
        size_t length=strlen(e->d_name),suffix_length=strlen(tail);
        if(length<=suffix_length||strcmp(e->d_name+length-suffix_length,tail))continue;
        char candidate[PATH_MAX];
        struct stat st;
        if(!join(candidate,sizeof(candidate),data,e->d_name))return -1;
        if(!lstat(candidate,&st)&&S_ISDIR(st.st_mode)) {
            return join(out,cap,data,e->d_name)?1:-1;
        }
    }
}

int pm_game_home(const char *root,const PMGame *g,char *out,size_t cap) {
    char data[PATH_MAX],name[140];
    if(!g->valid||!game_id(g->id)||!join(data,sizeof(data),root,"userdata")||
       !directory(data))return 0;
    DIR *dir=opendir(data);
    if(!dir)return 0;
    int ok=0;
    if(flock(dirfd(dir),LOCK_EX)==0) {
        int found=named_home(dir,data,g->id,out,cap);
        ok=found>0;
        if(found==0) {
            home_name(g,name);
            ok=join(out,cap,data,name)&&directory(out);
        }
    }
    closedir(dir);
    return ok;
}

int pm_key_allowed(int k) {return k==0||(k>=-11&&k<=-1)||(k>='0'&&k<='9')||k=='*'||k=='#';}
int pm_config_load(const char *root,const PMGame *g,PMConfig *c) {
    char home[PATH_MAX],path[PATH_MAX],line[128];
    memset(c,0,sizeof(*c));c->width=g->suggested_w?g->suggested_w:240;c->height=g->suggested_h?g->suggested_h:320;
    memcpy(c->keys,pm_default_keys,sizeof(c->keys));
    if(!pm_game_home(root,g,home,sizeof(home))||!join(path,sizeof(path),home,"config.ini"))return 0;
    FILE *f=fopen(path,"r");if(!f)return errno==ENOENT;
    int w=0,h=0;
    while(fgets(line,sizeof(line),f)) {int index,key;
        if(sscanf(line,"width=%d",&w)==1)continue;
        if(sscanf(line,"height=%d",&h)==1)continue;
        if(sscanf(line,"key%d=%d",&index,&key)==2&&index>=0&&index<PM_ACTIONS&&pm_key_allowed(key))c->keys[index]=key;
    }
    fclose(f);if(w>=64&&w<=640&&h>=64&&h<=640){c->width=w;c->height=h;c->configured=1;}return 1;
}
int pm_config_save(const char *root,const PMGame *g,const PMConfig *c) {
    char home[PATH_MAX],path[PATH_MAX],temp[PATH_MAX];
    if(c->width<64||c->width>640||c->height<64||c->height>640)return 0;
    for(int i=0;i<PM_ACTIONS;i++)if(!pm_key_allowed(c->keys[i]))return 0;
    if(!pm_game_home(root,g,home,sizeof(home))||!join(path,sizeof(path),home,"config.ini")||!join(temp,sizeof(temp),home,"config.tmp"))return 0;
    FILE *f=fopen(temp,"w");if(!f)return 0;
    int ok=fprintf(f,"width=%d\nheight=%d\n",c->width,c->height)>0;
    for(int i=0;i<PM_ACTIONS;i++)if(fprintf(f,"key%d=%d\n",i,c->keys[i])<0)ok=0;
    if(fflush(f)||fsync(fileno(f)))ok=0;
    if(fclose(f))ok=0;
    if(ok&&!rename(temp,path))return 1;
    unlink(temp);return 0;
}
static int copy_file(const char *src,const char *dst) {
    int in=open(src,O_RDONLY|O_NOFOLLOW),out=-1,ok=0;char b[16384];ssize_t n;
    if(in<0)return 0;
    out=open(dst,O_WRONLY|O_CREAT|O_EXCL,0644);if(out<0){close(in);return 0;}
    while((n=read(in,b,sizeof(b)))>0) {ssize_t offset=0;while(offset<n){ssize_t w=write(out,b+offset,n-offset);if(w<=0)goto done;offset+=w;}}
    if(n<0||fsync(out))goto done;
    ok=1;
done: close(in);if(close(out))ok=0;if(!ok)unlink(dst);return ok;
}
int pm_prepare_home(const char *root,const PMGame *g,char *home,size_t cap) {
    char appdb[PATH_MAX],seed[PATH_MAX];
    if(!pm_game_home(root,g,home,cap)||!join(appdb,sizeof(appdb),home,"appdb")||!directory(appdb))return 0;
    if(!join(seed,sizeof(seed),root,"appdb"))return 0;
    DIR *dir=opendir(seed);if(!dir)return 0;struct dirent *e;int ok=1;
    while((e=readdir(dir))) {
        if(!suffix(e->d_name,".raw")&&strcmp(e->d_name,"_main.ks"))continue;
        char src[PATH_MAX],dst[PATH_MAX];
        if(!join(src,sizeof(src),seed,e->d_name)||!join(dst,sizeof(dst),appdb,e->d_name)){ok=0;break;}
        if(access(dst,F_OK)&&!copy_file(src,dst)){ok=0;break;}
    }
    closedir(dir);
    if(ok) {
        /* Copy the archive atomically under its fixed runtime basename. */
        char cached[PATH_MAX],temp[PATH_MAX],id[17];
        if(!join(cached,sizeof(cached),home,"game.jar")||!join(temp,sizeof(temp),home,"game.tmp"))return 0;
        if(!regular(cached)||!fingerprint(cached,id)||strcmp(id,g->id)) {
            if(regular(temp))unlink(temp);
            if(!copy_file(g->path,temp))return 0;
            if(rename(temp,cached)){unlink(temp);return 0;}
        }
    }
    if(ok && g->jad[0]) {
        char cached[PATH_MAX],temp[PATH_MAX];
        if(!join(cached,sizeof(cached),home,"game.jad")||!join(temp,sizeof(temp),home,"jad.tmp"))return 0;
        if(regular(temp))unlink(temp);
        if(!copy_file(g->jad,temp))return 0;
        if(rename(temp,cached)){unlink(temp);return 0;}
    }
    return ok;
}
