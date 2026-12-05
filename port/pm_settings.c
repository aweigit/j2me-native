#define _POSIX_C_SOURCE 200809L
#include "pm_settings.h"
#include "pm_frame_pacer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <limits.h>
#include <errno.h>
#include <unistd.h>
#include <ctype.h>
static char *trim(char *s) {
    while(isspace((unsigned char)*s))s++;
    size_t n=strlen(s);while(n&&isspace((unsigned char)s[n-1]))s[--n]=0;return s;
}
const char *pm_settings_locale(const PMLauncherSettings *settings) {return settings->english?"en-US":"zh-CN";}
static const char *const themes[PM_THEME_COUNT]={"classic","warm-pop","retro-green","terminal"};
const char *pm_settings_theme_name(PMTheme theme) {
    return (unsigned)theme<PM_THEME_COUNT ? themes[theme] : themes[PM_THEME_CLASSIC];
}
int pm_settings_load(const char *root,PMLauncherSettings *settings) {
    char filename[PATH_MAX],line[512];int has_language=0,locale_english=0;
    memset(settings,0,sizeof(*settings));settings->menu_button=-1;
    settings->frame_limit=PM_DEFAULT_FRAME_LIMIT;
    strcpy(settings->platform,PM_DEFAULT_PLATFORM);strcpy(settings->profiles,PM_DEFAULT_PROFILES);
    strcpy(settings->configuration,PM_DEFAULT_CONFIGURATION);strcpy(settings->encoding,PM_DEFAULT_ENCODING);
    if(snprintf(filename,sizeof(filename),"%s/launcher.ini",root)>=(int)sizeof(filename))return 0;
    FILE *f=fopen(filename,"r");if(!f)return errno==ENOENT;
    while(fgets(line,sizeof(line),f)){
        char *key=trim(line);if(*key=='#'||*key==';'||*key=='[')continue;
        char *value=strchr(key,'=');if(!value)continue;*value++=0;key=trim(key);value=trim(value);
        if(!strcmp(key,"language")){has_language=1;settings->english=!strcasecmp(value,"en")||!strcasecmp(value,"en_US");}
        else if(!strcmp(key,"theme")){
            settings->theme=PM_THEME_CLASSIC;
            for(int i=0;i<PM_THEME_COUNT;i++)if(!strcasecmp(value,themes[i])){settings->theme=i;break;}
        }
        else if(!strcmp(key,"frame_limit"))settings->frame_limit=pm_frame_limit_parse(value);
        else if(!strcmp(key,"menu_button")){
            char *end;errno=0;long n=strtol(value,&end,10);
            if(end!=value&&!*end&&!errno&&n>=-1&&n<=255)settings->menu_button=(int)n;
        }else if(!strcmp(key,"microedition.locale"))locale_english=!strcasecmp(value,"en-US");
        else {
            char *field=NULL;
            if(!strcmp(key,"microedition.platform"))field=settings->platform;
            else if(!strcmp(key,"microedition.profiles"))field=settings->profiles;
            else if(!strcmp(key,"microedition.configuration"))field=settings->configuration;
            else if(!strcmp(key,"microedition.encoding"))field=settings->encoding;
            if(field&&*value&&strlen(value)<PM_PROPERTY_CAP)strcpy(field,value);
        }
    }
    int ok=!ferror(f);fclose(f);if(!has_language)settings->english=locale_english;return ok;
}
int pm_settings_save(const char *root,const PMLauncherSettings *settings) {
    char filename[PATH_MAX],temporary[PATH_MAX];
    if(settings->menu_button<-1||settings->menu_button>255)return 0;
    if(settings->frame_limit<0||settings->frame_limit>PM_MAX_FRAME_LIMIT)return 0;
    if((unsigned)settings->theme>=PM_THEME_COUNT)return 0;
    if(snprintf(filename,sizeof(filename),"%s/launcher.ini",root)>=(int)sizeof(filename)||
       snprintf(temporary,sizeof(temporary),"%s/.launcher-XXXXXX",root)>=(int)sizeof(temporary))return 0;
    const char *values[]={settings->platform,settings->profiles,settings->configuration,settings->encoding};
    for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);i++)
        if(strnlen(values[i],PM_PROPERTY_CAP)==PM_PROPERTY_CAP||strpbrk(values[i],"\r\n"))return 0;
    char contents[1024],previous[1024];
    int length=snprintf(contents,sizeof(contents),
        "# phoneME global configuration / 全局配置\nlanguage=%s\ntheme=%s\n"
        "# -1: automatic SDL Guide mapping / 自动识别\nmenu_button=%d\n"
        "# VM screen submissions per second; 0 disables pacing / 0 关闭限帧\nframe_limit=%d\n"
        "microedition.platform=%s\nmicroedition.profiles=%s\n"
        "microedition.configuration=%s\nmicroedition.locale=%s\nmicroedition.encoding=%s\n",
        settings->english?"en":"zh_CN",pm_settings_theme_name(settings->theme),settings->menu_button,settings->frame_limit,
        *settings->platform?settings->platform:PM_DEFAULT_PLATFORM,
        *settings->profiles?settings->profiles:PM_DEFAULT_PROFILES,
        *settings->configuration?settings->configuration:PM_DEFAULT_CONFIGURATION,
        pm_settings_locale(settings),*settings->encoding?settings->encoding:PM_DEFAULT_ENCODING);
    if(length<0||length>=(int)sizeof(contents))return 0;
    /* Avoid rewriting the SD card on every launch when already synchronized. */
    FILE *old=fopen(filename,"rb");
    if(old){size_t n=fread(previous,1,sizeof(previous),old);int same=!ferror(old)&&n==(size_t)length&&!memcmp(previous,contents,n);fclose(old);if(same)return 1;}
    int fd=mkstemp(temporary);if(fd<0)return 0;
    FILE *f=fdopen(fd,"w");if(!f){close(fd);unlink(temporary);return 0;}
    int ok=fwrite(contents,1,length,f)==(size_t)length;
    if(fflush(f)||fsync(fileno(f)))ok=0;
    if(fclose(f))ok=0;
    if(ok&&!rename(temporary,filename))return 1;
    unlink(temporary);return 0;
}
