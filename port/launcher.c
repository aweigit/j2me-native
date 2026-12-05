#define _XOPEN_SOURCE 700
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include "pm_library.h"
#include "pm_settings.h"
#include "pm_sdl_input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <signal.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

/* The launcher releases SDL before starting the runtime. Both own devices only
 * while active, which also works with TrimUI's single-window Mali driver. */
static SDL_Window *window;
static SDL_Renderer *renderer;
#ifdef PHONEME_MINI_INPUT
/* Keep the device renderer on the same single RGB565 texture path as the
 * runtime self-test. Composite text, icons and primitives in RAM. */
static SDL_Renderer *display_renderer;
static SDL_Texture *display_texture;
static SDL_Surface *canvas;
#endif
static TTF_Font *font,*small,*large,*tiny;
static PMLauncherSettings preferences;
#define T(zh,en) (preferences.english?(en):(zh))
#define UI_WIDTH 640
#define UI_HEIGHT 480
#define PAGE_ROWS 5
#define THUMBNAILS 21
typedef struct {int index,loaded;SDL_Texture *texture;char version[128],vendor[256];} Thumbnail;
static Thumbnail thumbnails[THUMBNAILS];
#define TEXT_ITEMS 128
typedef struct {
    SDL_Texture *texture;TTF_Font *font;SDL_Color color;int limit,width,height;
    unsigned long used;char value[1024];
} TextItem;
static TextItem texts[TEXT_ITEMS];
static unsigned long text_clock;
static SDL_GameController *pads[8];
static SDL_Joystick *sticks[8];
static volatile sig_atomic_t quitting;
static pid_t running=-1;
static char root[PATH_MAX],browse[PATH_MAX],base[PATH_MAX],message[512],detail_error[256],last_issue[512];
static PMEntry entries[PM_MAX_ENTRIES];
static PMGame game;
static PMConfig config,editing;
static int count,selected,mode,settingrow,resolutionrow,launch_after_settings,globalrow,globalreturn;
static Uint32 message_until,menu_guard_until;
typedef struct {
    uint32_t background, header, panel, detail, modal, line, shadow;
    uint32_t title, normal, muted, accent, selected, selected_text, status;
    uint32_t chip, icon, folder, error_background, error_text;
    int radius;
} LauncherPalette;

static const LauncherPalette palettes[PM_THEME_COUNT]={
    [PM_THEME_CLASSIC]={
        .background=0x0c121d,.header=0x101927,.panel=0x131d2c,.detail=0x162131,
        .modal=0x172233,.line=0x465b73,.shadow=0x050a12,
        .title=0xfafcff,.normal=0xfafcff,.muted=0xdae6f5,.accent=0x73ffd4,
        .selected=0x1f4a4d,.selected_text=0x73ffd4,.status=0xffe266,
        .chip=0x233245,.icon=0x1e4548,.folder=0xe8c174,.error_background=0x3e2b2b,.error_text=0xffd1b3,.radius=10,
    },
    [PM_THEME_POP]={
        .background=0xfff8e7,.header=0xffe4b5,.panel=0xfffdf6,.detail=0xffefd2,
        .modal=0xfff8e7,.line=0xdeb887,.shadow=0x9b5339,
        .title=0xb92e00,.normal=0x5d4037,.muted=0x6e5145,.accent=0xa33218,
        .selected=0xffd700,.selected_text=0x8b0000,.status=0x914100,
        .chip=0xffd7ab,.icon=0xf8ddad,.folder=0xbf581e,.error_background=0xffdacd,.error_text=0x8b0000,.radius=14,
    },
    [PM_THEME_RETRO]={
        .background=0x76c021,.header=0x8bd02d,.panel=0x91cd46,.detail=0x9dd552,
        .modal=0x99ce42,.line=0x5ca818,.shadow=0x000000,
        .title=0x0a4d0a,.normal=0x133512,.muted=0x214918,.accent=0x153d10,
        .selected=0xb4f05d,.selected_text=0x082b08,.status=0x623200,
        .chip=0xb2e95c,.icon=0x6cb822,.folder=0xf5a623,.error_background=0xffca63,.error_text=0x692300,.radius=0,
    },
    [PM_THEME_TERMINAL]={
        .background=0x000000,.header=0x081008,.panel=0x050a05,.detail=0x050d05,
        .modal=0x060d06,.line=0x1a331a,.shadow=0x000000,
        .title=0x33ff00,.normal=0xb0c4b0,.muted=0xa0b6a0,.accent=0x33ff00,
        .selected=0x32cd32,.selected_text=0x000000,.status=0xffd700,
        .chip=0x152615,.icon=0x163316,.folder=0x71ba53,.error_background=0x281410,.error_text=0xff5858,.radius=2,
    },
};
static const LauncherPalette *palette=&palettes[PM_THEME_CLASSIC];
static SDL_Color rgb(uint32_t color) {
    return (SDL_Color){(Uint8)(color>>16),(Uint8)(color>>8),(Uint8)color,255};
}
enum { BROWSE,SETTINGS,RESOLUTIONS,GLOBAL_SETTINGS };
enum { NONE,UP,DOWN,LEFT,RIGHT,ACCEPT,BACK,OPTIONS,SAVE,PAGEUP,PAGEDOWN,REFRESH,GLOBAL };
enum { GLOBAL_LANGUAGE,GLOBAL_THEME,GLOBAL_BACK,GLOBAL_ROWS };
static int runtime_error(const char *logfile,char *out,size_t cap);
static void signal_stop(int sig) { (void)sig;quitting=1;if(running>0)kill(running,SIGTERM); }
static int path(char *out,size_t cap,const char *a,const char *b) {size_t na=strlen(a),nb=strlen(b);if(na+nb+2>cap)return 0;memcpy(out,a,na);out[na]='/';memcpy(out+na+1,b,nb+1);return 1;}
static const char *localized_error(const char *error) {
    static const char *english[]={"JAD needs a local JAR next to it","Invalid JAR or missing MIDlet-1","Cannot read game configuration"};
    static const char *chinese[]={"请将 JAD 和对应的 JAR 放在同一目录。","JAR 文件无效，或未声明 MIDlet-1 入口。","无法读取此游戏的配置。"};
    if(!preferences.english)for(unsigned i=0;i<sizeof(english)/sizeof(english[0]);i++)if(!strcmp(error,english[i]))return chinese[i];
    return error;
}
static const char *friendly_issue(const char *error) {
    if(strstr(error,"com/mascotcapsule/micro3d"))return T("需要 Mascot Capsule 3D 接口","Requires Mascot Capsule 3D");
    if(strstr(error,"javax/microedition/m3g"))return T("需要 M3G 三维图形接口","Requires JSR-184 / M3G");
    if(strstr(error,"OutOfMemory"))return T("游戏运行内存不足","Game ran out of memory");
    if(strstr(error,"NoClassDefFound")||strstr(error,"ClassNotFound"))return T("游戏需要尚未支持的接口或类","A required class is unavailable");
    if(strstr(error,"NullPointer"))return T("游戏发生空指针异常","Game reported a null pointer");
    return T("游戏运行异常，请查看运行日志","Game error; see last-run.log");
}
static void notify(const char *value) {snprintf(message,sizeof(message),"%s",localized_error(value));message_until=SDL_GetTicks()+5000;}

static void box(int x,int y,int w,int h,uint32_t color) {
    SDL_Color c=rgb(color);
    SDL_Rect rect={x,y,w,h};
    SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,c.a);
    SDL_RenderFillRect(renderer,&rect);
}
static void clear_texts(void) {
    for(int i=0;i<TEXT_ITEMS;i++){if(texts[i].texture)SDL_DestroyTexture(texts[i].texture);memset(&texts[i],0,sizeof(texts[i]));}
    text_clock=0;
}
static void text(TTF_Font *f,const char *value,int x,int y,SDL_Color color,int width) {
    if(!value||!*value)return;
    TextItem *item=NULL;unsigned long oldest=~0UL;
    for(int i=0;i<TEXT_ITEMS;i++){
        TextItem *candidate=&texts[i];
        if(candidate->texture&&candidate->font==f&&candidate->limit==width&&
           !memcmp(&candidate->color,&color,sizeof(color))&&!strcmp(candidate->value,value)){
            item=candidate;break;
        }
        if(candidate->used<oldest){oldest=candidate->used;item=candidate;}
    }
    if(!item)return;
    if(!item->texture||item->font!=f||item->limit!=width||memcmp(&item->color,&color,sizeof(color))||strcmp(item->value,value)){
        char label[1024];size_t bytes=strlen(value);
        if(bytes>sizeof(label)-5){bytes=sizeof(label)-5;while(bytes&&((unsigned char)value[bytes]&0xc0)==0x80)bytes--;}
        memcpy(label,value,bytes);label[bytes]=0;
        int measured=0,height;TTF_SizeUTF8(f,label,&measured,&height);
        if(width>0&&measured>width){
            size_t n=strlen(label);
            while(n){
                do{n--;}while(n&&((unsigned char)label[n]&0xc0)==0x80);
                memcpy(label+n,"…",4);TTF_SizeUTF8(f,label,&measured,&height);
                if(measured<=width)break;
            }
        }
        SDL_Surface *surface=TTF_RenderUTF8_Blended(f,label,color);if(!surface)return;
        if(item->texture)SDL_DestroyTexture(item->texture);
        item->texture=SDL_CreateTextureFromSurface(renderer,surface);
        item->width=surface->w;item->height=surface->h;item->font=f;item->color=color;item->limit=width;
        snprintf(item->value,sizeof(item->value),"%s",value);SDL_FreeSurface(surface);
    }
    if(item->texture){
        item->used=++text_clock;SDL_Rect src={0,0,item->width,item->height},dst={x,y,item->width,item->height};
        if(width>0&&src.w>width)src.w=dst.w=width;
        SDL_RenderCopy(renderer,item->texture,&src,&dst);
    }
}
static void open_pad(int index) {
    SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(index);
    for(int i=0;i<8;i++)if((pads[i]&&SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i]))==id)||(sticks[i]&&SDL_JoystickInstanceID(sticks[i])==id))return;
    for(int i=0;i<8;i++)if(!pads[i]&&!sticks[i]){if(SDL_IsGameController(index))pads[i]=SDL_GameControllerOpen(index);else sticks[i]=SDL_JoystickOpen(index);break;}
}
static void close_pad(SDL_JoystickID id) {
    for(int i=0;i<8;i++){
        if(pads[i]&&SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i]))==id){SDL_GameControllerClose(pads[i]);pads[i]=NULL;}
        if(sticks[i]&&SDL_JoystickInstanceID(sticks[i])==id){SDL_JoystickClose(sticks[i]);sticks[i]=NULL;}
    }
}
static void clear_thumbnails(void) {
    for(int i=0;i<THUMBNAILS;i++){if(thumbnails[i].texture)SDL_DestroyTexture(thumbnails[i].texture);memset(&thumbnails[i],0,sizeof(thumbnails[i]));}
}
static void close_ui(void) {
    clear_thumbnails();clear_texts();
    for(int i=0;i<8;i++){if(pads[i])SDL_GameControllerClose(pads[i]);if(sticks[i])SDL_JoystickClose(sticks[i]);pads[i]=NULL;sticks[i]=NULL;}
    if(font)TTF_CloseFont(font);
    if(small)TTF_CloseFont(small);
    if(large)TTF_CloseFont(large);
    if(tiny)TTF_CloseFont(tiny);
    font=small=large=tiny=NULL;
    if(renderer)SDL_DestroyRenderer(renderer);
#ifdef PHONEME_MINI_INPUT
    if(display_texture)SDL_DestroyTexture(display_texture);
    if(display_renderer)SDL_DestroyRenderer(display_renderer);
    if(canvas)SDL_FreeSurface(canvas);
    display_texture=NULL;display_renderer=NULL;canvas=NULL;
#endif
    if(window)SDL_DestroyWindow(window);
    renderer=NULL;window=NULL;
    TTF_Quit();IMG_Quit();SDL_Quit();
}
static int open_ui(void) {
    char fontpath[PATH_MAX];
    if(SDL_Init(SDL_INIT_VIDEO|pm_sdl_input_flags())||TTF_Init())goto fail;
    pm_sdl_init_optional_controllers();
    IMG_Init(IMG_INIT_PNG);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
    int window_width=UI_WIDTH,window_height=UI_HEIGHT;
#ifdef PHONEME_MINI_INPUT
    Uint32 window_flags=SDL_WINDOW_SHOWN;
#else
    Uint32 window_flags=SDL_WINDOW_FULLSCREEN_DESKTOP;
    /* Optional desktop preview; normal handheld use always follows its display. */
    const char *preview=getenv("PHONEME_UI_WINDOW_SIZE");
    if(preview){
        char extra;
        if(sscanf(preview,"%dx%d%c",&window_width,&window_height,&extra)!=2 ||
           window_width<320||window_height<240||window_width>4096||window_height>4096){
            fprintf(stderr,"Invalid PHONEME_UI_WINDOW_SIZE: %s\n",preview);goto fail;
        }
        window_flags=SDL_WINDOW_RESIZABLE;
    }
#endif
    window=SDL_CreateWindow(T("phoneME 游戏库","phoneME Library"),SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,window_width,window_height,window_flags);
    if(!window)goto fail;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer)goto fail;
#ifdef PHONEME_MINI_INPUT
    display_renderer=renderer;renderer=NULL;
    canvas=SDL_CreateRGBSurfaceWithFormat(0,UI_WIDTH,UI_HEIGHT,16,SDL_PIXELFORMAT_RGB565);
    if(!canvas)goto fail;
    renderer=SDL_CreateSoftwareRenderer(canvas);
    if(!renderer)goto fail;
    display_texture=SDL_CreateTexture(display_renderer,SDL_PIXELFORMAT_RGB565,SDL_TEXTUREACCESS_STREAMING,UI_WIDTH,UI_HEIGHT);
    if(!display_texture)goto fail;
    fprintf(stderr,"LAUNCHER_RENDER software canvas=640x480 presentation=RGB565\n");
#endif
#ifndef PHONEME_MINI_INPUT
    if(SDL_RenderSetLogicalSize(renderer,UI_WIDTH,UI_HEIGHT))goto fail;
#endif
    int w,h;SDL_GetRendererOutputSize(renderer,&w,&h);
    fprintf(stderr,"LAUNCHER_DISPLAY output=%dx%d logical=%dx%d\n",w,h,UI_WIDTH,UI_HEIGHT);
    const char *custom=getenv("PHONEME_UI_FONT");
    if(custom)snprintf(fontpath,sizeof(fontpath),"%s",custom);else path(fontpath,sizeof(fontpath),root,"lib/ui.ttf");
    font=TTF_OpenFont(fontpath,22);small=TTF_OpenFont(fontpath,20);large=TTF_OpenFont(fontpath,30);tiny=TTF_OpenFont(fontpath,18);
    if(!font||!small||!large||!tiny){fprintf(stderr,"Font unavailable: %s (%s)\n",fontpath,TTF_GetError());goto fail;}
    fprintf(stderr,"LAUNCHER_FONTS_READY %s\n",fontpath);
    for(int i=0;i<pm_joystick_count();i++)open_pad(i);
    /* Do not reopen settings with the Guide press that just ended a game. */
    menu_guard_until=SDL_GetTicks()+300;
    return 1;
fail:fprintf(stderr,"Launcher SDL: %s\n",SDL_GetError());close_ui();return 0;
}
static int present_ui(void) {
    SDL_RenderPresent(renderer);
#ifdef PHONEME_MINI_INPUT
    if(SDL_UpdateTexture(display_texture,NULL,canvas->pixels,canvas->pitch) ||
       SDL_RenderCopy(display_renderer,display_texture,NULL,NULL)){
        fprintf(stderr,"LAUNCHER_PRESENT_FAILED %s\n",SDL_GetError());return 0;
    }
    SDL_RenderPresent(display_renderer);
#endif
    return 1;
}
static SDL_Texture *game_icon(const PMGame *g) {
    if(!g->valid||!g->icon[0])return NULL;
    SDL_Texture *result=NULL;unsigned char *data;size_t length;
    const char *name=g->icon;while(*name=='/')name++;
    if(!pm_zip_read(g->path,name,&data,&length,2*1024*1024))return NULL;
    if(length>=24&&!memcmp(data,"\x89PNG\r\n\x1a\n",8)) {
        unsigned w=(unsigned)data[16]<<24|(unsigned)data[17]<<16|(unsigned)data[18]<<8|data[19];
        unsigned h=(unsigned)data[20]<<24|(unsigned)data[21]<<16|(unsigned)data[22]<<8|data[23];
        if(w&&h&&w<=512&&h<=512){SDL_RWops *rw=SDL_RWFromConstMem(data,(int)length);if(rw)result=IMG_LoadTexture_RW(renderer,rw,1);}
    }
    free(data);return result;
}
static Thumbnail *thumbnail(int index) {
    Thumbnail *t=&thumbnails[index%THUMBNAILS];
    if(t->loaded&&t->index==index)return t;
    if(t->texture)SDL_DestroyTexture(t->texture);
    memset(t,0,sizeof(*t));t->loaded=1;t->index=index;
    if(!entries[index].directory){
        PMGame preview;char error[128];
        if(pm_game_preview(entries[index].path,&preview,error,sizeof(error))){
            t->texture=game_icon(&preview);
            snprintf(t->version,sizeof(t->version),"%s",preview.version);
            snprintf(t->vendor,sizeof(t->vendor),"%s",preview.vendor);
        }
    }
    return t;
}
static void select_detail(void) {
    memset(&game,0,sizeof(game));memset(&config,0,sizeof(config));detail_error[0]=0;last_issue[0]=0;
    if(count&&selected<count&&!entries[selected].directory) {
        if(pm_game_read(entries[selected].path,&game,detail_error,sizeof(detail_error))) {
            if(!pm_config_load(root,&game,&config))snprintf(detail_error,sizeof(detail_error),"Cannot read game configuration");
            char home[PATH_MAX],logfile[PATH_MAX];
            if(pm_game_home(root,&game,home,sizeof(home))&&path(logfile,sizeof(logfile),home,"last-run.log")) {
                runtime_error(logfile,last_issue,sizeof(last_issue));

            }
        }
    }
}
static void rescan(void) {
    clear_thumbnails();
    count=pm_scan(base,browse,entries,PM_MAX_ENTRIES);
    if(count<0){count=0;notify(errno==EOVERFLOW?T("项目超过 1024 个，请分成多个子目录。","More than 1024 entries: split this folder"):T("无法读取此目录。","Cannot read this folder"));}
    if(selected>=count)selected=count?count-1:0;
    select_detail();
}
static void parent_directory(void) {
    char child[PATH_MAX];
    snprintf(child,sizeof(child),"%s",browse);
    char *slash=strrchr(browse,'/');
    if(!slash)return;
    *slash=0;selected=0;rescan();
    /* Resolve the row again after sorting, including when folders changed. */
    for(int i=0;i<count;i++)if(entries[i].directory&&!strcmp(entries[i].path,child)) {
        selected=i;select_detail();break;
    }
}
static const char *key_name(int key,char *buffer,size_t cap) {
    switch(key){
    case 0:return T("禁用","Disabled");case -1:return T("上","UP");case -2:return T("下","DOWN");
    case -3:return T("左","LEFT");case -4:return T("右","RIGHT");case -5:return T("确认 / 动作","FIRE / OK");
    case -6:return T("左软键","Left softkey");case -7:return T("右软键","Right softkey");
    case -8:return T("清除","CLEAR");case -10:return T("呼叫","SEND");case -11:return T("挂断","END");
    default:if(key>0){snprintf(buffer,cap,preferences.english?"Key %c":(key>='0'&&key<='9'?"数字键 %c":"%c 键"),key);return buffer;}
    snprintf(buffer,cap,"%d",key);return buffer;}
}
static const char *action_name(int action) {
    static const char *chinese[PM_ACTIONS]={
        "方向键：上","方向键：下","方向键：左","方向键：右","A 键","B 键","X 键","Y 键",
        "L1 肩键","R1 肩键","Select 键","Start 键","L2 肩键","R2 肩键",
        "L3 摇杆按下","R3 摇杆按下",
    };
    return preferences.english?pm_action_names[action]:chinese[action];
}
static int settings_changed(void) {
    return editing.width!=config.width || editing.height!=config.height ||
        memcmp(editing.keys,config.keys,sizeof(editing.keys))!=0;
}
static void rounded(int x,int y,int w,int h,int radius,uint32_t color) {
    if(radius>w/2)radius=w/2;
    if(radius>h/2)radius=h/2;
    SDL_Color c=rgb(color);
    box(x,y+radius,w,h-2*radius,color);
    SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,c.a);
    for(int dy=0;dy<radius;dy++){
        int dx=radius;while(dx*dx+(radius-dy)*(radius-dy)>radius*radius)dx--;
        SDL_RenderDrawLine(renderer,x+radius-dx,y+dy,x+w-radius+dx-1,y+dy);
        SDL_RenderDrawLine(renderer,x+radius-dx,y+h-1-dy,x+w-radius+dx-1,y+h-1-dy);
    }
}
static void folder_icon(int x,int y,int size) {
    rounded(x,y+size/4,size,size*3/5,5,palette->line);
    rounded(x+2,y+size/8,size/2,size/3,4,palette->folder);
    rounded(x,y+size/3,size,size/2,5,palette->folder);
}
static void fit_icon(SDL_Texture *texture,int x,int y,int size) {
    int w,h;SDL_QueryTexture(texture,NULL,NULL,&w,&h);
    if(w<=0||h<=0)return;
    double scale=(double)size/(w>h?w:h);
    SDL_Rect dst={x+(size-(int)(w*scale))/2,y+(size-(int)(h*scale))/2,(int)(w*scale),(int)(h*scale)};
    SDL_RenderCopy(renderer,texture,NULL,&dst);
}
static void placeholder_icon(int x,int y,int size) {
    rounded(x,y,size,size,size/5,palette->icon);
    text(size>80?large:font,"J",x+size/3,y+size/6,rgb(palette->accent),size/2);
}
static void two_lines(TTF_Font *f,const char *value,int x,int y,SDL_Color color,int width) {
    char first[1024];size_t at=0,last=0;int w=0,h;
    while(value[at]&&at<sizeof(first)-5){
        unsigned c=(unsigned char)value[at];size_t n=c<0x80?1:c<0xe0?2:c<0xf0?3:4;
        if(strlen(value+at)<n)break;
        memcpy(first+at,value+at,n);first[at+n]=0;TTF_SizeUTF8(f,first,&w,&h);
        if(w>width)break;
        at+=n;last=at;
    }
    if(!value[at]){text(f,value,x,y,color,width);return;}
    if(!last){text(f,value,x,y,color,width);return;}
    first[last]=0;text(f,first,x,y,color,width);
    text(f,value+last,x,y+TTF_FontLineSkip(f),color,width);
}
static int key_hint(int x,int y,const char *button,const char *label) {
    int w,h;TTF_SizeUTF8(tiny,button,&w,&h);int keyw=w+12;
    rounded(x,y,keyw,28,palette->radius,palette->chip);text(tiny,button,x+6,y+2,rgb(palette->accent),keyw-8);
    text(tiny,label,x+keyw+6,y+2,rgb(palette->normal),150);TTF_SizeUTF8(tiny,label,&w,&h);
    return x+keyw+6+w+16;
}
static void backdrop(int x,int y,int w,int h) {
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer,3,8,16,195);SDL_Rect all={0,0,UI_WIDTH,UI_HEIGHT};SDL_RenderFillRect(renderer,&all);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_NONE);
    rounded(x+3,y+4,w,h,palette->radius,palette->shadow);
    rounded(x,y,w,h,palette->radius,palette->line);
    rounded(x+1,y+1,w-2,h-2,palette->radius,palette->modal);
    box(x+16,y+78,w-32,1,palette->line);
}
static const char *theme_label(void) {
    static const char *const zh[]={"经典深色","暖色波普艺术","复古荧光绿","黑客终端"};
    static const char *const en[]={"Classic dark","Warm pop art","Retro neon green","Hacker terminal"};
    return preferences.english?en[preferences.theme]:zh[preferences.theme];
}
static void global_setting_row(int row,int y,const char *label,const char *value) {
    int active=globalrow==row;
    if(active)rounded(40,y,560,35,palette->radius,palette->selected);
    text(font,label,56,y+3,rgb(active?palette->selected_text:palette->normal),270);
    if(value)text(font,value,329,y+3,rgb(active?palette->selected_text:palette->accent),256);
}
static void render(void) {
    char line[1024];
    /* RenderClear also clears the letterbox outside the logical viewport. */
    SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
    box(0,0,UI_WIDTH,UI_HEIGHT,palette->background);box(0,0,UI_WIDTH,80,palette->header);
    text(large,"phoneME",20,4,rgb(palette->title),170);text(tiny,T("掌机 Java 游戏库","Handheld Java library"),198,20,rgb(palette->muted),230);
    rounded(438,13,84,34,palette->radius,palette->selected);
    text(small,T("游戏库","Library"),450,16,rgb(palette->selected_text),70);
    rounded(534,13,92,34,palette->radius,palette->chip);text(small,T("帮助","Help"),550,16,rgb(palette->normal),70);
    const char *relative=strlen(browse)>strlen(base)?browse+strlen(base)+1:"";
    snprintf(line,sizeof(line),"%s%s%s",T("游戏库","Library"),*relative?" / ":"",relative);
    folder_icon(20,56,20);text(small,line,48,51,rgb(palette->muted),470);
    snprintf(line,sizeof(line),T("%d 项",count==1?"%d item":"%d items"),count);text(tiny,line,532,54,rgb(palette->muted),96);
    if(preferences.theme==PM_THEME_RETRO){
        box(16,94,376,328,palette->shadow);
        box(404,94,224,328,palette->shadow);
    }
    rounded(14,92,376,328,palette->radius,palette->line);
    rounded(402,92,224,328,palette->radius,palette->line);
    rounded(15,93,374,326,palette->radius,palette->panel);
    rounded(403,93,222,326,palette->radius,palette->detail);
    if(preferences.theme!=PM_THEME_CLASSIC){
        box(14,82,612,2,palette->line);
        box(28,125,348,1,palette->line);
    }
    text(tiny,T("选择游戏或文件夹","Games & folders"),27,103,rgb(palette->muted),345);
    int first=(selected/PAGE_ROWS)*PAGE_ROWS;
    if(!count){
        folder_icon(170,177,64);
        text(font,T("游戏库还是空的","Your library is empty"),87,258,rgb(palette->normal),285);
        text(small,T("请将 JAR 游戏放入 games/","Copy JAR games into games/"),45,292,rgb(palette->muted),330);
        text(tiny,T("支持子目录 · Select 刷新","Subfolders / Select to refresh"),40,326,rgb(palette->muted),335);
    }
    for(int i=first;i<count&&i<first+PAGE_ROWS;i++){
        int y=133+(i-first)*54;Thumbnail *thumb=thumbnail(i);
        if(i==selected){rounded(22,y,360,52,palette->radius,palette->selected);box(24,y+10,3,32,palette->selected_text);}
        rounded(30,y+6,40,40,palette->radius,palette->icon);
        if(entries[i].directory)folder_icon(35,y+12,30);
        else if(thumb->texture)fit_icon(thumb->texture,33,y+9,34);
        else placeholder_icon(30,y+6,40);
        text(font,entries[i].name,82,y,i==selected?rgb(palette->selected_text):rgb(palette->normal),286);
        if(entries[i].directory)snprintf(line,sizeof(line),"%s",T("文件夹 · A 打开","Folder / A to open"));
        else if(thumb->version[0])snprintf(line,sizeof(line),T("版本 %s%s%s","v%s%s%s"),thumb->version,thumb->vendor[0]?" · ":"",thumb->vendor);
        else snprintf(line,sizeof(line),"%s",T("Java 游戏","Java game"));
        text(tiny,line,82,y+29,rgb(i==selected&&preferences.theme!=PM_THEME_CLASSIC?palette->selected_text:palette->muted),286);
    }
    text(tiny,T("游戏详情","Game details"),418,103,rgb(palette->muted),192);
    if(game.valid){
        const char *slash=strrchr(game.path,'/');
        two_lines(font,slash?slash+1:game.path,418,142,rgb(palette->normal),192);
        text(tiny,game.vendor[0]?game.vendor:T("开发者信息未提供","Developer not specified"),418,214,rgb(palette->muted),192);
        box(418,248,192,1,palette->line);
        text(tiny,T("版本","Version"),418,261,rgb(palette->muted),68);
        text(small,game.version[0]?game.version:"--",490,259,rgb(palette->normal),120);
        text(tiny,T("分辨率","Screen"),418,297,rgb(palette->muted),68);
        snprintf(line,sizeof(line),"%d × %d",config.width,config.height);text(small,line,490,295,rgb(palette->accent),124);
        if(last_issue[0]){
            rounded(412,333,204,61,palette->radius,palette->error_background);
            two_lines(tiny,friendly_issue(last_issue),419,337,rgb(palette->error_text),190);
        }else{
            text(tiny,config.configured?T("存档与按键独立保存","Separate saves & keys"):T("首次启动配置","First launch setup"),418,337,rgb(palette->muted),192);
            text(tiny,game.jad[0]?T("JAR + JAD 信息","JAR + JAD metadata"):T("JAR 游戏信息","JAR metadata"),418,370,rgb(palette->muted),192);
        }
    }else{
        text(font,detail_error[0]?T("无法读取游戏","Cannot read game"):T("浏览游戏目录","Browse your library"),418,148,rgb(palette->normal),192);
        if(detail_error[0])two_lines(small,localized_error(detail_error),418,196,rgb(palette->muted),192);
        else{
            text(small,T("A 打开文件夹","A Open folder"),418,207,rgb(palette->muted),192);
            text(small,T("B 返回上级","B Parent folder"),418,247,rgb(palette->muted),192);
            text(tiny,T("存档与配置独立保存","Separate game data"),418,317,rgb(palette->muted),192);
            text(tiny,T("MENU 查看帮助","MENU Help"),418,359,rgb(palette->accent),192);
        }
    }
    int hint=20;
    hint=key_hint(hint,426,"A",T("打开 / 开始","Open / Play"));
    hint=key_hint(hint,426,"B",T("返回","Back"));hint=key_hint(hint,426,"X",T("游戏配置","Game config"));
    key_hint(hint,426,"MENU",T("帮助","Help"));
    text(tiny,T("L/R 翻页 · Select 刷新 · 游戏内 Guide 退出","L/R Page · Select Refresh · Guide exits game"),20,455,rgb(palette->muted),508);
    snprintf(line,sizeof(line),T("%d / %d 页","%d / %d"),count?selected/PAGE_ROWS+1:1,count?(count+PAGE_ROWS-1)/PAGE_ROWS:1);
    text(tiny,line,534,455,rgb(palette->muted),94);
    if(message[0]&&!SDL_TICKS_PASSED(SDL_GetTicks(),message_until)){
        rounded(34,380,572,40,palette->radius,palette->detail);text(small,message,48,386,rgb(palette->normal),544);
    }
    if(mode==SETTINGS){
        backdrop(28,16,584,448);text(large,launch_after_settings?T("首次启动配置","First launch setup"):T("游戏配置","Game configuration"),48,24,rgb(palette->normal),544);
        text(tiny,T("↑↓ 选择 · ←→ 调整 · B 取消","Up/Down select · Left/Right change · B cancel"),48,65,rgb(palette->muted),544);
        int total=PM_ACTIONS+3,top=settingrow>=8?settingrow-7:0;
        for(int i=top;i<total&&i<top+9;i++){
            int y=100+(i-top)*34;char key[64],value[128];const char *label;
            value[0]=0;
            if(i==0){label=T("分辨率","Resolution");snprintf(value,sizeof(value),"< %d × %d >",editing.width,editing.height);}
            else if(i<PM_ACTIONS+1){label=action_name(i-1);snprintf(value,sizeof(value),"%s",key_name(editing.keys[i-1],key,sizeof(key)));}
            else label=i==PM_ACTIONS+1?T("恢复默认按键","Restore default buttons"):T("保存配置","Save configuration");
            if(i==settingrow)rounded(40,y,560,32,palette->radius,palette->selected);
            text(font,label,56,y+2,i==settingrow?rgb(palette->selected_text):rgb(palette->normal),270);text(font,value,350,y+2,i==settingrow?rgb(palette->selected_text):rgb(palette->normal),238);
        }
        text(tiny,T("A 打开分辨率列表","A Resolution list"),48,426,rgb(palette->muted),265);
        text(tiny,launch_after_settings?T("Start 保存并启动","Start Save and launch"):T("Start 保存并退出","Start Save and exit"),
            330,426,launch_after_settings||settings_changed()?rgb(palette->status):rgb(palette->muted),270);
    }else if(mode==RESOLUTIONS){
        backdrop(28,16,584,448);text(large,T("选择分辨率","Choose resolution"),48,24,rgb(palette->normal),544);
        text(tiny,T("方向键选择 · A 确认 · B 取消","Arrows Select · A Confirm · B Cancel"),48,65,rgb(palette->muted),544);
        for(int i=0;i<pm_resolution_count;i++){
            int x=44+(i%2)*280,y=108+(i/2)*42;
            if(i==resolutionrow)rounded(x,y,264,38,palette->radius,palette->selected);
            snprintf(line,sizeof(line),"%d × %d",pm_resolutions[i].width,pm_resolutions[i].height);
            text(font,line,x+18,y+4,i==resolutionrow?rgb(palette->selected_text):rgb(palette->normal),232);
        }
        text(tiny,T("选中后按 Start 保存配置。","Save the configuration with Start."),48,426,rgb(palette->muted),544);
    }else if(mode==GLOBAL_SETTINGS){
        backdrop(28,16,584,448);text(large,T("全局设置","Global settings"),48,24,rgb(palette->title),544);
        text(tiny,T("↑↓ 选择 · ←→ 或 A 切换 · B 返回","Up/Down select · Left/Right or A change · B back"),48,65,rgb(palette->muted),544);
        global_setting_row(GLOBAL_LANGUAGE,103,T("界面语言","Language"),preferences.english?"< English >":"< 简体中文 >");
        snprintf(line,sizeof(line),"< %s >",theme_label());
        global_setting_row(GLOBAL_THEME,144,T("界面主题","Theme"),line);
        text(font,T("操作说明","Controls and help"),48,200,rgb(palette->normal),544);
        const char *help[]={
            T("A 打开或开始 · B 返回 · X 游戏配置","A Open/Play · B Back · X Game config"),
            T("L/R 翻页 · Select 刷新 · Menu/Guide 打开帮助","L/R Page · Select Refresh · Menu/Guide Help"),
            T("游戏内 Menu/Guide 正常退出，超时后强制返回。","In game: Menu/Guide requests exit; forces exit on timeout."),
            T("将 JAR 放入 games/，有 JAD 时放在同一目录。","Put JAR files in games/ with any companion JAD."),
            T("游戏的存档与配置分别保存在 userdata/ 下。","Game saves and controls are stored in userdata/."),
#ifdef PHONEME_MINI_INPUT
            T("Start 保存配置，游戏内按菜单键退出。","Start saves setup; Menu exits the game.")};
#else
            T("键盘：F3 打开帮助，F10 退出游戏。","Keyboard: F3 Help, F10 Exit game.")};
#endif
        for(int i=0;i<6;i++)text(tiny,help[i],48,234+i*24,rgb(palette->muted),544);
        if(message[0]&&!SDL_TICKS_PASSED(SDL_GetTicks(),message_until))
            text(tiny,message,48,384,rgb(palette->status),544);
        global_setting_row(GLOBAL_BACK,410,T("返回上级","Back"),NULL);
    }
}
static int menu_action(void) {
    static Uint32 last;static int seen;Uint32 now=SDL_GetTicks();
    if(!SDL_TICKS_PASSED(now,menu_guard_until))return NONE;
    if(seen&&now-last<180)return NONE;
    seen=1;last=now;return GLOBAL;
}
static int keyboard(SDL_Keycode key) {
#ifdef PHONEME_MINI_INPUT
    switch(key){
    case SDLK_SPACE:return ACCEPT;case SDLK_LCTRL:return BACK;
    case SDLK_LSHIFT:return OPTIONS;case SDLK_LALT:return NONE;
    case SDLK_RCTRL:return REFRESH;
    case SDLK_RETURN:return (mode==SETTINGS||mode==RESOLUTIONS)?SAVE:ACCEPT;
    case SDLK_e:return PAGEUP;case SDLK_t:return PAGEDOWN;
    case SDLK_TAB:case SDLK_BACKSPACE:return NONE;
    case SDLK_HOME:return menu_action();
    default:break;
    }
#endif
    switch(key){case SDLK_UP:return UP;case SDLK_DOWN:return DOWN;case SDLK_LEFT:return LEFT;case SDLK_RIGHT:return RIGHT;case SDLK_RETURN:case SDLK_SPACE:return ACCEPT;case SDLK_ESCAPE:case SDLK_BACKSPACE:return BACK;case SDLK_x:case SDLK_F2:return OPTIONS;case SDLK_TAB:return SAVE;case SDLK_PAGEUP:return PAGEUP;case SDLK_PAGEDOWN:return PAGEDOWN;case SDLK_F5:return REFRESH;case SDLK_F3:case SDLK_MENU:return menu_action();default:return NONE;}
}
static int pad_button(int b) {
    switch(pm_controller_button(b)){case SDL_CONTROLLER_BUTTON_GUIDE:return menu_action();case SDL_CONTROLLER_BUTTON_A:return ACCEPT;case SDL_CONTROLLER_BUTTON_B:return BACK;case SDL_CONTROLLER_BUTTON_X:return OPTIONS;case SDL_CONTROLLER_BUTTON_DPAD_UP:return UP;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:return DOWN;case SDL_CONTROLLER_BUTTON_DPAD_LEFT:return LEFT;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:return RIGHT;case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:return PAGEUP;case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:return PAGEDOWN;case SDL_CONTROLLER_BUTTON_BACK:return REFRESH;case SDL_CONTROLLER_BUTTON_START:return (mode==SETTINGS||mode==RESOLUTIONS)?SAVE:ACCEPT;default:return NONE;}
}
static int event_action(SDL_Event *e) {
    switch(e->type){
    case SDL_QUIT:fprintf(stderr,"LAUNCHER_QUIT SDL_QUIT\n");quitting=1;break;
    case SDL_KEYDOWN:
#ifdef PHONEME_MINI_INPUT
        if(e->key.repeat)return NONE;
#endif
        if(e->key.repeat&&(e->key.keysym.sym==SDLK_F3||pm_menu_keyboard(e->key.keysym.sym)))return NONE;
        return keyboard(e->key.keysym.sym);
    case SDL_JOYDEVICEADDED:open_pad(e->jdevice.which);break;
    case SDL_JOYDEVICEREMOVED:close_pad(e->jdevice.which);break;
    case SDL_CONTROLLERBUTTONDOWN:return pad_button(e->cbutton.button);
    case SDL_JOYBUTTONDOWN:
        if(pm_menu_raw_button(e->jbutton.which,e->jbutton.button))return menu_action();
        if(!SDL_GameControllerFromInstanceID(e->jbutton.which)){static const int raw[]={ACCEPT,BACK,OPTIONS,NONE,PAGEUP,PAGEDOWN,NONE,NONE,REFRESH,ACCEPT};if(e->jbutton.button==9&&(mode==SETTINGS||mode==RESOLUTIONS))return SAVE;if(e->jbutton.button<10)return raw[e->jbutton.button];}break;
    case SDL_JOYHATMOTION:
        if(!SDL_GameControllerFromInstanceID(e->jhat.which)){if(e->jhat.value&SDL_HAT_UP)return UP;if(e->jhat.value&SDL_HAT_DOWN)return DOWN;if(e->jhat.value&SDL_HAT_LEFT)return LEFT;if(e->jhat.value&SDL_HAT_RIGHT)return RIGHT;}break;
    }
    return NONE;
}
static void apply_resolution(int index) {
    resolutionrow=index;editing.width=pm_resolutions[index].width;editing.height=pm_resolutions[index].height;
}
static void start_settings(int launch) {
    editing=config;apply_resolution(pm_resolution_nearest(config.width,config.height));
    launch_after_settings=launch;settingrow=0;mode=SETTINGS;
}
static int runtime_error(const char *logfile,char *out,size_t cap) {
    FILE *f=fopen(logfile,"r");char line[2048];int found=0;
    if(!f)return 0;
    while(fgets(line,sizeof(line),f)) {
        const char *p=strstr(line,"PHONEME_EXCEPTION ");
        if(p){p+=18;size_t n=strcspn(p,"\r\n");if(n>=cap)n=cap-1;memcpy(out,p,n);out[n]=0;found=1;break;}
    }
    fclose(f);return found;
}
static int play_game(void) {
    char home[PATH_MAX],exe[PATH_MAX],logfile[PATH_MAX],configdir[PATH_MAX],w[16],h[16],keymap[256];
    const char *runtime_home="/proc/self/cwd";
    const char *cachedjar="/proc/self/cwd/game.jar",*cachedjad="/proc/self/cwd/game.jad";
    if(!path(configdir,sizeof(configdir),root,"lib")||!pm_prepare_home(root,&game,home,sizeof(home))||!path(exe,sizeof(exe),root,"bin/phoneme-sdl")||!path(logfile,sizeof(logfile),home,"last-run.log")){notify(T("无法准备游戏存档目录。","Cannot prepare game save directory"));return 0;}
    snprintf(w,sizeof(w),"%d",config.width);snprintf(h,sizeof(h),"%d",config.height);keymap[0]=0;
    for(int i=0;i<PM_ACTIONS;i++){char k[16];snprintf(k,sizeof(k),"%s%d",i?",":"",config.keys[i]);strcat(keymap,k);}
    fprintf(stderr,"LAUNCH_GAME id=%s screen=%sx%s home=%s\n",game.id,w,h,home);
    close_ui();
    running=fork();
    int status=0;
    if(!running){
        signal(SIGINT,SIG_DFL);signal(SIGTERM,SIG_DFL);
        int fd=open(logfile,O_WRONLY|O_CREAT|O_TRUNC,0644);if(fd>=0){dup2(fd,1);dup2(fd,2);if(fd>2)close(fd);}
        /* CLDC can reach Unicode directories through this ASCII path. */
        if(chdir(home)){perror("phoneME game directory");_exit(127);}
        setenv("PHONEME_LANGUAGE",preferences.english?"en":"zh_CN",1);setenv("PHONEME_APP_DIR",root,1);setenv("MIDP_HOME",runtime_home,1);setenv("MIDP_CONFIG_DIR",configdir,1);setenv("PHONEME_WIDTH",w,1);setenv("PHONEME_HEIGHT",h,1);setenv("PHONEME_KEYMAP",keymap,1);
        if(game.jad[0])execl(exe,exe,cachedjar,game.main_class,cachedjar,cachedjad,(char*)NULL);
        else execl(exe,exe,cachedjar,game.main_class,cachedjar,(char*)NULL);
        perror("phoneME runtime");_exit(127);
    }
    if(running<0)status=127<<8;
    else while(waitpid(running,&status,0)<0){if(errno!=EINTR){status=127<<8;break;}}
    running=-1;
    if(quitting)return 0;
    if(!open_ui()){quitting=1;return 0;}
    mode=BROWSE;rescan();
    char failure[512];
    if(runtime_error(logfile,failure,sizeof(failure)))notify(friendly_issue(failure));
    else if(WIFEXITED(status)&&WEXITSTATUS(status)==0)notify(T("已返回游戏库，独立存档目录已保留。","Game closed. Independent save directory kept."));
    else notify(T("游戏异常退出，请查看该游戏的 last-run.log。","Game exited with an error. See last-run.log in its save folder."));
    fprintf(stderr,"LAUNCHER_RETURN status=%d\n",status);return 1;
}
static void save_settings(void) {
    if(!pm_config_save(root,&game,&editing)){notify(T("配置保存失败，请检查存储空间。","Cannot save configuration"));return;}
    config=editing;config.configured=1;mode=BROWSE;
    fprintf(stderr,"SETTINGS_SAVED id=%s %dx%d up=%d\n",game.id,config.width,config.height,config.keys[0]);
    if(launch_after_settings)play_game();else notify(T("游戏配置已保存。","Game configuration saved"));
}
static void open_global(void) {
    if(mode==GLOBAL_SETTINGS){mode=globalreturn;return;}
    globalreturn=mode;globalrow=GLOBAL_LANGUAGE;mode=GLOBAL_SETTINGS;
}
static void switch_language(void) {
    preferences.english=!preferences.english;
    if(!pm_settings_save(root,&preferences)){
        preferences.english=!preferences.english;notify(T("语言设置保存失败。","Cannot save language setting."));return;
    }
    SDL_SetWindowTitle(window,T("phoneME 游戏库","phoneME Library"));
    fprintf(stderr,"LAUNCHER_LANGUAGE %s\n",preferences.english?"en":"zh_CN");
    clear_texts();notify(T("界面语言已保存：简体中文","Language saved: English"));
}
static void switch_theme(int direction) {
    PMTheme before=preferences.theme;
    preferences.theme=((int)before+direction+PM_THEME_COUNT)%PM_THEME_COUNT;
    if(!pm_settings_save(root,&preferences)){
        preferences.theme=before;
        notify(T("主题设置保存失败。","Cannot save theme setting."));
        return;
    }
    palette=&palettes[preferences.theme];
    clear_texts();
    notify(T("界面主题已保存。","Theme saved."));
    fprintf(stderr,"LAUNCHER_THEME %s\n",pm_settings_theme_name(preferences.theme));
}
static void action(int a) {
    if(!a)return;
    if(a==GLOBAL){open_global();return;}
    if(mode==GLOBAL_SETTINGS){
        if(a==UP||a==DOWN)globalrow=(globalrow+(a==UP?-1:1)+GLOBAL_ROWS)%GLOBAL_ROWS;
        if(a==BACK||(a==ACCEPT&&globalrow==GLOBAL_BACK)){mode=globalreturn;return;}
        if(a==LEFT||a==RIGHT||a==ACCEPT){
            if(globalrow==GLOBAL_LANGUAGE)switch_language();
            if(globalrow==GLOBAL_THEME)switch_theme(a==LEFT?-1:1);
        }
        return;
    }
    if(mode==RESOLUTIONS){
        if(a==BACK){mode=SETTINGS;return;}
        if(a==UP)resolutionrow=(resolutionrow+pm_resolution_count-2)%pm_resolution_count;
        if(a==DOWN)resolutionrow=(resolutionrow+2)%pm_resolution_count;
        if(a==LEFT||a==RIGHT)resolutionrow^=1;
        if(a==ACCEPT||a==SAVE){apply_resolution(resolutionrow);mode=SETTINGS;if(a==SAVE)save_settings();}
        return;
    }
    if(mode==SETTINGS){
        int total=PM_ACTIONS+3;
        if(a==BACK){mode=BROWSE;return;}if(a==UP)settingrow=(settingrow+total-1)%total;if(a==DOWN)settingrow=(settingrow+1)%total;
        if(a==SAVE){save_settings();return;}
        if(settingrow==0&&(a==PAGEUP||a==PAGEDOWN))apply_resolution((pm_resolution_nearest(editing.width,editing.height)+(a==PAGEUP?pm_resolution_count-1:1))%pm_resolution_count);
        if(a==LEFT||a==RIGHT){int delta=a==LEFT?-1:1;
            if(settingrow==0)apply_resolution((pm_resolution_nearest(editing.width,editing.height)+delta+pm_resolution_count)%pm_resolution_count);
            else if(settingrow<PM_ACTIONS+1){static const int keys[]={0,-1,-2,-3,-4,-5,-6,-7,-8,-10,-11,'0','1','2','3','4','5','6','7','8','9','*','#'};int i=0;for(unsigned j=0;j<sizeof(keys)/sizeof(keys[0]);j++)if(keys[j]==editing.keys[settingrow-1])i=j;i=(i+delta+23)%23;editing.keys[settingrow-1]=keys[i];}
        }
        if(a==ACCEPT&&settingrow==0){resolutionrow=pm_resolution_nearest(editing.width,editing.height);mode=RESOLUTIONS;}
        if(a==ACCEPT&&settingrow==PM_ACTIONS+1)memcpy(editing.keys,pm_default_keys,sizeof(editing.keys));
        if(a==ACCEPT&&settingrow==PM_ACTIONS+2)save_settings();
        return;
    }
    if(a==REFRESH){rescan();notify(T("目录已刷新。","Folder refreshed"));return;}
    if(a==BACK){if(strcmp(browse,base))parent_directory();else {fprintf(stderr,"LAUNCHER_QUIT back at root\n");quitting=1;}return;}
    if(count&&(a==UP||a==DOWN||a==PAGEUP||a==PAGEDOWN)){int step=a==UP?-1:a==DOWN?1:a==PAGEUP?-PAGE_ROWS:PAGE_ROWS;selected+=step;if(a==PAGEUP||a==PAGEDOWN){if(selected<0)selected=0;if(selected>=count)selected=count-1;}else selected=(selected+count)%count;select_detail();}
    if(!count)return;
    if(a==ACCEPT){
        if(entries[selected].directory){snprintf(browse,sizeof(browse),"%s",entries[selected].path);selected=0;rescan();return;}
        if(!game.valid){notify(detail_error);return;}
        if(config.configured)play_game();else start_settings(1);
    }
    if(a==OPTIONS&&game.valid)start_settings(0);
    else if(a==OPTIONS)open_global();
}
static void screenshot(const char *filename) {
    int w,h;SDL_GetRendererOutputSize(renderer,&w,&h);
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
    if(!s)return;
#ifndef PHONEME_MINI_INPUT
    /* Read the full output, including centered letterbox margins. SDL's NULL
     * read rectangle otherwise follows the current logical viewport. */
    SDL_RenderSetLogicalSize(renderer,0,0);
#endif
    if(!SDL_RenderReadPixels(renderer,NULL,s->format->format,s->pixels,s->pitch))SDL_SaveBMP(s,filename);
#ifndef PHONEME_MINI_INPUT
    SDL_RenderSetLogicalSize(renderer,UI_WIDTH,UI_HEIGHT);
#endif
    SDL_FreeSurface(s);
}
int main(int argc,char **argv) {
    setvbuf(stderr,NULL,_IONBF,0);
    char own[PATH_MAX];ssize_t n=readlink("/proc/self/exe",own,sizeof(own)-1);if(n<=0)return 1;own[n]=0;
    char *slash=strrchr(own,'/');if(!slash)return 1;*slash=0;slash=strrchr(own,'/');if(!slash)return 1;*slash=0;
    if(!realpath(own,root)||!pm_make_directories(root)){perror("Library directories");return 1;}
    if(!pm_settings_load(root,&preferences))fprintf(stderr,"Cannot read launcher.ini; using defaults\n");
    palette=&palettes[preferences.theme];
    fprintf(stderr,"LAUNCHER_THEME %s\n",pm_settings_theme_name(preferences.theme));
    if(!pm_settings_save(root,&preferences))fprintf(stderr,"Cannot synchronize global launcher.ini properties\n");
    const char *language=getenv("PHONEME_LANGUAGE");
    if(language)preferences.english=!strcasecmp(language,"en")||!strcasecmp(language,"en_US");
    if(preferences.menu_button>=0&&!getenv("PHONEME_MENU_BUTTON")){
        char button[16];snprintf(button,sizeof(button),"%d",preferences.menu_button);setenv("PHONEME_MENU_BUTTON",button,1);
    }
    fprintf(stderr,"LAUNCHER_LANGUAGE %s\n",preferences.english?"en":"zh_CN");
    signal(SIGTERM,signal_stop);signal(SIGINT,signal_stop);
    if(!open_ui())return 1;
    path(base,sizeof(base),root,"games");snprintf(browse,sizeof(browse),"%s",base);rescan();
    fprintf(stderr,"LAUNCHER_LIBRARY_READY entries=%d\n",count);
    /* Optional explicit JAR entry uses the same isolation and first-run setup. */
    if(argc==2||argc==3){if(pm_game_read(argv[1],&game,detail_error,sizeof(detail_error))&&pm_config_load(root,&game,&config)){if(argc==3&&strlen(argv[2])<sizeof(game.main_class))snprintf(game.main_class,sizeof(game.main_class),"%s",argv[2]);if(config.configured)play_game();else start_settings(1);}else notify(detail_error);}
    const char *script=getenv("PHONEME_UI_SCRIPT");size_t script_index=0;Uint32 next_step=SDL_GetTicks()+400;int shot=0;
    int held=NONE,first_frame=1,result=0;Uint32 repeat_at=0;
    while(!quitting){
        SDL_Event e;while(SDL_PollEvent(&e)){
            int a=event_action(&e);
#ifdef PHONEME_MINI_INPUT
            if(e.type==SDL_KEYUP&&pm_mini_key_index(e.key.keysym.sym)>=0&&pm_mini_key_index(e.key.keysym.sym)<4)held=NONE;
            if(e.type==SDL_KEYDOWN&&!e.key.repeat&&a>=UP&&a<=RIGHT){held=a;repeat_at=SDL_GetTicks()+350;}
#endif
            if(e.type==SDL_CONTROLLERBUTTONUP||e.type==SDL_JOYBUTTONUP||(e.type==SDL_JOYHATMOTION&&!e.jhat.value))held=NONE;
            if((e.type==SDL_CONTROLLERBUTTONDOWN||e.type==SDL_JOYBUTTONDOWN||e.type==SDL_JOYHATMOTION)&&a>=UP&&a<=RIGHT){held=a;repeat_at=SDL_GetTicks()+350;}
            action(a);if(quitting)break;
        }
        if(held&&SDL_TICKS_PASSED(SDL_GetTicks(),repeat_at)){action(held);repeat_at=SDL_GetTicks()+110;}
        /* Deterministic UI testing uses the same action dispatch as SDL events. */
        if(script&&script[script_index]&&SDL_TICKS_PASSED(SDL_GetTicks(),next_step)){
            char c=script[script_index++];int a=c=='u'?UP:c=='d'?DOWN:c=='l'?LEFT:c=='r'?RIGHT:c=='a'?ACCEPT:c=='b'?BACK:c=='x'?OPTIONS:c=='s'?SAVE:c=='L'?PAGEUP:c=='R'?PAGEDOWN:c=='m'?GLOBAL:NONE;
            if(c=='q')quitting=1;else action(a);next_step=SDL_GetTicks()+400;
        }
        if(quitting)break;
        render();
        const char *capture=getenv("PHONEME_LAUNCHER_SCREENSHOT");
        if(capture&&!shot&&(!script||!script[script_index])){screenshot(capture);shot=1;}
        if(!present_ui()){result=1;break;}
        if(first_frame){fprintf(stderr,"LAUNCHER_FIRST_FRAME_OK\n");first_frame=0;}
        SDL_Delay(10);
    }
    close_ui();fprintf(stderr,"LAUNCHER_EXIT status=%d\n",result);return result;
}
