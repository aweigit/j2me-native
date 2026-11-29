#define _POSIX_C_SOURCE 200809L
#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "trimui_bridge.h"
#include "pm_audio.h"
#include "pm_keys.h"
#include "pm_sdl_input.h"
#include "pm_settings.h"

int pm_jar_main_class(const char *path,char *output,size_t capacity);
static volatile sig_atomic_t stopping;
static void stop_handler(int sig) { (void)sig; stopping=1; }
static void send_key(int fd, int key, int pressed) {
    PMKey e={key,pressed};
    if(key && write(fd,&e,sizeof(e))!=sizeof(e) && errno!=EPIPE) perror("input pipe");
}
/* END is handled by phoneME's AMS, which calls destroyApp(true). Keep the
 * frontend alive until it finishes: closing MMAPI players needs audio ACKs. */
static int shutdown_vm(pid_t child,int input_fd,int sound_fd,int *status) {
    uint32_t begin=SDL_GetTicks();
    PMKey end={-11,1};
    int sent=0,forced=0;
    fprintf(stderr,"SDL_EXIT_REQUEST MIDlet destroyApp(true)\n");
    for(;;) {
        pid_t result=waitpid(child,status,WNOHANG);
        if(result==child) {
            fprintf(stderr,"SDL_EXIT_COMPLETE elapsed=%ums forced=%d\n",SDL_GetTicks()-begin,forced);
            return 1;
        }
        if(result<0 && errno!=EINTR) { perror("exit waitpid"); return 0; }
        uint32_t elapsed=SDL_GetTicks()-begin;
        if(!sent && !forced) {
            ssize_t n=write(input_fd,&end,sizeof(end));
            if(n==sizeof(end)) sent=1;
            else if(n<0 && errno!=EAGAIN && errno!=EINTR) sent=1;
        }
        if(!forced && elapsed>=8000) {
            fprintf(stderr,"SDL_EXIT_TIMEOUT forcing VM termination\n");
            kill(child,SIGTERM);forced=1;
        }
        if(forced==1 && elapsed>=9000) {
            kill(child,SIGKILL);forced=2;
        }
        PMTone tone;
        while(read(sound_fd,&tone,sizeof(tone))==sizeof(tone)) pm_audio_tone(&tone);
        pm_audio_poll();
        /* Drain duplicate raw/controller Guide events without another request. */
        SDL_Event event;
        while(SDL_PollEvent(&event)) {}
        SDL_Delay(10);
    }
}
static int button_key(unsigned b) {
    switch(pm_controller_button(b)) {
    case SDL_CONTROLLER_BUTTON_A: return pm_keys[4];
    case SDL_CONTROLLER_BUTTON_B: return pm_keys[5];
    case SDL_CONTROLLER_BUTTON_X: return pm_keys[6];
    case SDL_CONTROLLER_BUTTON_Y: return pm_keys[7];
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return pm_keys[8];
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return pm_keys[9];
    case SDL_CONTROLLER_BUTTON_BACK: return pm_keys[10];
    case SDL_CONTROLLER_BUTTON_START: return pm_keys[11];
#ifndef PHONEME_MINI_INPUT
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return pm_keys[PM_ACTION_L3];
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return pm_keys[PM_ACTION_R3];
#endif
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return pm_keys[0];
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return pm_keys[1];
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return pm_keys[2];
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return pm_keys[3];
    default: return 0;
    }
}
static int keyboard_key(SDL_Keycode k) {
#ifdef PHONEME_MINI_INPUT
    int index=pm_mini_key_index(k);
    if(index>=0)return pm_keys[index];
#endif
    switch(k) {
    case SDLK_UP: return pm_keys[0]; case SDLK_DOWN: return pm_keys[1];
    case SDLK_LEFT: return pm_keys[2]; case SDLK_RIGHT: return pm_keys[3];
    case SDLK_RETURN: case SDLK_SPACE: return pm_keys[4];
    case SDLK_LCTRL: case SDLK_F1: return pm_keys[8];
    case SDLK_LALT: case SDLK_F2: case SDLK_BACKSPACE: return pm_keys[9];
    case SDLK_ESCAPE: return -11;
    default: return (k>='0' && k<='9') || k=='*' || k=='#' ? k : 0;
    }
}
static SDL_GameController *controllers[8];
static SDL_Joystick *joysticks[8];
static void open_joystick(int index) {
    int i;
    SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(index);
    for(i=0;i<8;i++) {
        if(controllers[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controllers[i]))==id) return;
        if(joysticks[i] && SDL_JoystickInstanceID(joysticks[i])==id) return;
    }
    for(i=0;i<8;i++) if(!controllers[i]&&!joysticks[i]) {
        if(SDL_IsGameController(index)) controllers[i]=SDL_GameControllerOpen(index);
        else joysticks[i]=SDL_JoystickOpen(index);
        return;
    }
}
static void close_joystick(SDL_JoystickID id) {
    int i;
    for(i=0;i<8;i++) {
        if(controllers[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controllers[i]))==id) {
            SDL_GameControllerClose(controllers[i]); controllers[i]=NULL;
        }
        if(joysticks[i] && SDL_JoystickInstanceID(joysticks[i])==id) {
            SDL_JoystickClose(joysticks[i]); joysticks[i]=NULL;
        }
    }
}
int main(int argc,char **argv) {
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;
    SDL_AudioDeviceID audio=0;
    SDL_Event event;
    char framepath[]="/tmp/phoneme-sdl-XXXXXX",vm[PATH_MAX],own[PATH_MAX],fdstr[32];
    char **vmargs=NULL;
    char auto_class[512]={0};
    int input[2]={-1,-1},sound[2]={-1,-1},framefd=-1;
    int rc=1,status=0,tw=0,th=0,back=0,start=0,selftest=argc>1&&!strcmp(argv[1],"--self-test");
    unsigned lastseq=~0u,frames=0,hat=0;
    int injected=0, captured=0, exit_injected=0, trigger_state[2]={0,0};
    int redraw=1;
    const char *screenshot=getenv("PHONEME_SCREENSHOT");
    const char *screenshot_delay=getenv("PHONEME_SCREENSHOT_DELAY");
    uint32_t begin;
    size_t test_key_index=0;
    int test_key_down=-1;uint32_t test_key_up_at=0;
    uint16_t *snapshot=NULL;
    PMFrame *frame=MAP_FAILED;
    pid_t child=-1;
    if(argc==2 && strlen(argv[1])>4 && !strcasecmp(argv[1]+strlen(argv[1])-4,".jar")) {
        if(!pm_jar_main_class(argv[1],auto_class,sizeof(auto_class))) {
            fprintf(stderr,"Cannot read MIDlet-1 from JAR manifest; provide the MIDlet class as the second argument.\n");
            return 1;
        }
        fprintf(stderr,"MIDlet class: %s\n",auto_class);
    }
    /* Keep global properties independent of the per-game MIDP_HOME. */
    {
        char appdir[PATH_MAX];ssize_t n=readlink("/proc/self/exe",appdir,sizeof(appdir)-1);
        if(n>0){appdir[n]=0;char *slash=strrchr(appdir,'/');if(slash){*slash=0;slash=strrchr(appdir,'/');if(slash){
            PMLauncherSettings settings;char fps[16];
            *slash=0;setenv("PHONEME_APP_DIR",appdir,1);
            pm_settings_load(appdir,&settings);
            snprintf(fps,sizeof(fps),"%d",settings.frame_limit);
            setenv("PHONEME_FPS",fps,0);
        }}}
    }
    pm_load_keys();
    signal(SIGINT,stop_handler); signal(SIGTERM,stop_handler); signal(SIGPIPE,SIG_IGN);
    if(SDL_Init(SDL_INIT_VIDEO|pm_sdl_input_flags())) {
        fprintf(stderr,"SDL init: %s\n",SDL_GetError()); goto done;
    }
    pm_sdl_init_optional_controllers();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
#ifdef PHONEME_MINI_INPUT
    window=SDL_CreateWindow("phoneME",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        640,480,SDL_WINDOW_SHOWN);
#else
    window=SDL_CreateWindow("phoneME · TrimUI Brick",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        1024,768,SDL_WINDOW_FULLSCREEN_DESKTOP);
#endif
    if(!window) { fprintf(stderr,"SDL window: %s\n",SDL_GetError()); goto done; }
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    if(!renderer) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer) { fprintf(stderr,"SDL renderer: %s\n",SDL_GetError()); goto done; }
    audio=pm_audio_init();
    if(!audio) fprintf(stderr,"SDL audio unavailable: %s\n",SDL_GetError());
    fprintf(stderr,"SDL2 video=%s audio=%s device=%u joysticks=%d\n",SDL_GetCurrentVideoDriver(),
        SDL_GetCurrentAudioDriver()?SDL_GetCurrentAudioDriver():"none",audio,pm_joystick_count());
    for(int i=0;i<pm_joystick_count();i++) open_joystick(i);
    framefd=mkstemp(framepath);
    if(framefd<0 || ftruncate(framefd,sizeof(PMFrame))) { perror("frame file"); goto done; }
    frame=mmap(NULL,sizeof(PMFrame),PROT_READ|PROT_WRITE,MAP_SHARED,framefd,0);
    close(framefd); framefd=-1;
    if(frame==MAP_FAILED) { perror("mmap"); goto done; }
    memset(frame,0,sizeof(*frame)); frame->magic=PM_MAGIC;
    snapshot=malloc(sizeof(frame->pixels));
    if(!snapshot || pipe(input) || pipe(sound)) { perror("bridge setup"); goto done; }
    fcntl(sound[0],F_SETFL,O_NONBLOCK);
    fcntl(input[1],F_SETFL,O_NONBLOCK);
    fcntl(input[0],F_SETFL,O_NONBLOCK);
    if(selftest) {
        PMTone tone={880,300,45};
        frame->width=240; frame->height=320;
        for(unsigned y=0;y<320;y++) for(unsigned x=0;x<240;x++)
            frame->pixels[y*240+x]=(uint16_t)(((x*31/240)<<11)|((y*63/320)<<5)|((x/20+y/20)%2?31:0));
        frame->sequence=2;
        pm_audio_tone(&tone);
        /* Exercise SDL's event path and the fixed-width ARM32 input protocol. */
        if(getenv("PHONEME_TEST_BUTTONS")){
#ifdef PHONEME_MINI_INPUT
            const SDL_Keycode keys[]={SDLK_LALT,SDLK_SPACE,SDLK_LSHIFT,SDLK_LCTRL,SDLK_e,SDLK_t,SDLK_RCTRL,SDLK_RETURN,SDLK_TAB,SDLK_BACKSPACE};
            for(unsigned i=0;i<sizeof(keys)/sizeof(keys[0]);i++){
                SDL_zero(event);event.type=SDL_KEYDOWN;event.key.keysym.sym=keys[i];SDL_PushEvent(&event);
                event.type=SDL_KEYUP;SDL_PushEvent(&event);
            }
            const unsigned sticks[]={SDL_CONTROLLER_BUTTON_LEFTSTICK,SDL_CONTROLLER_BUTTON_RIGHTSTICK};
            for(unsigned i=0;i<sizeof(sticks)/sizeof(sticks[0]);i++){
                SDL_zero(event);event.type=SDL_CONTROLLERBUTTONDOWN;event.cbutton.button=sticks[i];SDL_PushEvent(&event);
                event.type=SDL_CONTROLLERBUTTONUP;SDL_PushEvent(&event);
            }
#else
            /* Inject SDL codes for Brick silk-screen Y, A, X, B. */
            const unsigned buttons[]={SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_Y,SDL_CONTROLLER_BUTTON_A,
                SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_START,
                SDL_CONTROLLER_BUTTON_LEFTSTICK,SDL_CONTROLLER_BUTTON_RIGHTSTICK};
            for(unsigned i=0;i<sizeof(buttons)/sizeof(buttons[0]);i++){
                SDL_zero(event);event.type=SDL_CONTROLLERBUTTONDOWN;event.cbutton.button=buttons[i];SDL_PushEvent(&event);
                event.type=SDL_CONTROLLERBUTTONUP;SDL_PushEvent(&event);
            }
            for(int i=0;i<2;i++){
                SDL_zero(event);event.type=SDL_CONTROLLERAXISMOTION;
                event.caxis.axis=i?SDL_CONTROLLER_AXIS_TRIGGERRIGHT:SDL_CONTROLLER_AXIS_TRIGGERLEFT;
                event.caxis.value=20000;SDL_PushEvent(&event);event.caxis.value=0;SDL_PushEvent(&event);
            }
#endif
        }else{SDL_zero(event);event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_UP;SDL_PushEvent(&event);}
    } else {
        ssize_t n=readlink("/proc/self/exe",own,sizeof(own)-1);
        if(n<=0) { perror("executable path"); goto done; }
        own[n]=0; char *slash=strrchr(own,'/'); if(!slash) goto done; *slash=0;
        if(snprintf(vm,sizeof(vm),"%s/runMidlet",own)>=(int)sizeof(vm)) goto done;
        vmargs=calloc(argc+4,sizeof(char*)); if(!vmargs) goto done;
        vmargs[0]=vm;
        if(argc==1) { vmargs[1]="-1"; vmargs[2]="com.sun.midp.appmanager.Manager"; }
        else {
            for(int i=1;i<argc;i++) vmargs[i]=argv[i];
            if(auto_class[0]) { vmargs[argc]=auto_class;vmargs[argc+1]=argv[1]; }
            else if(argc==3) vmargs[argc]=argv[1];
        }
        child=fork();
        if(child<0) { perror("fork"); goto done; }
        if(!child) {
            close(input[1]); close(sound[0]);
            setenv("PHONEME_FRAME_FILE",framepath,1);
            snprintf(fdstr,sizeof(fdstr),"%d",input[0]); setenv("PHONEME_INPUT_FD",fdstr,1);
            snprintf(fdstr,sizeof(fdstr),"%d",sound[1]); setenv("PHONEME_AUDIO_FD",fdstr,1);
            execv(vm,vmargs); perror("runMidlet"); _exit(127);
        }
        close(input[0]); input[0]=-1; close(sound[1]); sound[1]=-1;
    }
    begin=SDL_GetTicks();
    while(!stopping) {
        while(!stopping && SDL_PollEvent(&event)) {
            int pressed;
            switch(event.type) {
            case SDL_QUIT: stopping=1; break;
            case SDL_WINDOWEVENT:
                switch(event.window.event) {
                case SDL_WINDOWEVENT_SHOWN:
                case SDL_WINDOWEVENT_EXPOSED:
                case SDL_WINDOWEVENT_SIZE_CHANGED:
                case SDL_WINDOWEVENT_RESTORED:
                    redraw=1;
                    break;
                }
                break;
            case SDL_RENDER_DEVICE_RESET:
                if(texture) SDL_DestroyTexture(texture);
                texture=NULL;
                tw=th=0;
                /* Upload the current frame again even if the VM is idle. */
                lastseq=~0u;
                redraw=1;
                break;
            case SDL_RENDER_TARGETS_RESET:
                redraw=1;
                break;
            case SDL_KEYDOWN: case SDL_KEYUP:
                if(event.type==SDL_KEYDOWN&&pm_menu_keyboard(event.key.keysym.sym)){
                    fprintf(stderr,"SDL_EXIT keyboard menu\n");stopping=1;break;
                }
#ifdef PHONEME_MINI_INPUT
                if(event.key.keysym.sym==SDLK_RCTRL)back=event.type==SDL_KEYDOWN;
                if(event.key.keysym.sym==SDLK_RETURN)start=event.type==SDL_KEYDOWN;
#endif
                if(!event.key.repeat) send_key(input[1],keyboard_key(event.key.keysym.sym),event.type==SDL_KEYDOWN);
                break;
            case SDL_JOYDEVICEADDED: open_joystick(event.jdevice.which); break;
            case SDL_JOYDEVICEREMOVED: close_joystick(event.jdevice.which); break;
            case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP:
                pressed=event.type==SDL_CONTROLLERBUTTONDOWN;
                if(event.cbutton.button==SDL_CONTROLLER_BUTTON_GUIDE){
                    if(pressed){fprintf(stderr,"SDL_EXIT controller guide\n");stopping=1;}
                    break;
                }
                if(event.cbutton.button==SDL_CONTROLLER_BUTTON_BACK) back=pressed;
                if(event.cbutton.button==SDL_CONTROLLER_BUTTON_START) start=pressed;
                send_key(input[1],button_key(event.cbutton.button),pressed);
                break;
            case SDL_CONTROLLERAXISMOTION:
                if(event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT || event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
                    int i=event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT?0:1;
                    int down=event.caxis.value>16000;
                    if(down!=trigger_state[i]){send_key(input[1],pm_keys[12+i],down);trigger_state[i]=down;}
                }
                break;
            case SDL_JOYBUTTONDOWN: case SDL_JOYBUTTONUP:
                if(pm_menu_raw_button(event.jbutton.which,event.jbutton.button)){
                    if(event.type==SDL_JOYBUTTONDOWN){fprintf(stderr,"SDL_EXIT joystick menu\n");stopping=1;}
                    break;
                }
                /* Controller events above cover mapped devices. */
                if(SDL_GameControllerFromInstanceID(event.jbutton.which)) break;
                pressed=event.type==SDL_JOYBUTTONDOWN;
                { static const int raw[]={4,5,6,7,8,9,12,13,10,11};
                  if(event.jbutton.button<sizeof(raw)/sizeof(raw[0])) send_key(input[1],pm_keys[raw[event.jbutton.button]],pressed);
                  if(event.jbutton.button==8) back=pressed;
                  if(event.jbutton.button==9) start=pressed;
                }
                break;
            case SDL_JOYHATMOTION:
                if(SDL_GameControllerFromInstanceID(event.jhat.which)) break;
                { static const unsigned bits[]={SDL_HAT_UP,SDL_HAT_DOWN,SDL_HAT_LEFT,SDL_HAT_RIGHT};
                  for(unsigned i=0;i<4;i++) if((hat^event.jhat.value)&bits[i]) send_key(input[1],pm_keys[i],!!(event.jhat.value&bits[i]));
                  hat=event.jhat.value;
                }
                break;
            }
        }
        if(stopping)break;
        if(!selftest && !exit_injected && getenv("PHONEME_TEST_EXIT_MS") &&
            SDL_GetTicks()-begin>(unsigned)atoi(getenv("PHONEME_TEST_EXIT_MS"))) {
            SDL_zero(event);event.type=SDL_CONTROLLERBUTTONDOWN;
            const char *test_exit=getenv("PHONEME_TEST_EXIT_KEY");
            if(test_exit&&!strcmp(test_exit,"keyboard")){
                event.type=SDL_KEYDOWN;
#ifdef PHONEME_MINI_INPUT
                event.key.keysym.sym=SDLK_HOME;
#else
                event.key.keysym.sym=SDLK_F10;
#endif
                SDL_PushEvent(&event);
            }else if(test_exit&&!strcmp(test_exit,"guide")){
                event.cbutton.button=SDL_CONTROLLER_BUTTON_GUIDE;SDL_PushEvent(&event);
            }else if(test_exit&&!strcmp(test_exit,"raw")){
                event.type=SDL_JOYBUTTONDOWN;
                for(int i=0;i<8;i++)if(controllers[i]){
                    SDL_GameControllerButtonBind bind=SDL_GameControllerGetBindForButton(controllers[i],SDL_CONTROLLER_BUTTON_GUIDE);
                    if(bind.bindType==SDL_CONTROLLER_BINDTYPE_BUTTON){event.jbutton.which=SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controllers[i]));event.jbutton.button=bind.value.button;break;}
                }
                SDL_PushEvent(&event);
            }else{
                event.cbutton.button=SDL_CONTROLLER_BUTTON_BACK;SDL_PushEvent(&event);
                event.cbutton.button=SDL_CONTROLLER_BUTTON_START;SDL_PushEvent(&event);
            }
            exit_injected=1;fprintf(stderr,"SDL_TEST_EXIT %s\n",test_exit?test_exit:"combo");
        }
        if(back&&start) stopping=1;
        if(!selftest && !injected && texture && getenv("PHONEME_TEST_INPUT") && SDL_GetTicks()-begin>1000) {
            SDL_zero(event); event.type=SDL_KEYDOWN; event.key.keysym.sym=SDLK_UP; SDL_PushEvent(&event);
            event.type=SDL_KEYUP; SDL_PushEvent(&event); injected=1;
        }
        if(test_key_down>=0 && SDL_GetTicks()-begin>=test_key_up_at){
            SDL_zero(event);
#ifdef PHONEME_MINI_INPUT
            event.type=SDL_KEYUP;event.key.keysym.sym=test_key_down;
#else
            event.type=SDL_CONTROLLERBUTTONUP;event.cbutton.button=test_key_down;
#endif
            SDL_PushEvent(&event);test_key_down=-1;
        }
        const char *test_keys=getenv("PHONEME_TEST_KEYS");
        if(!selftest && test_keys && test_keys[test_key_index] && SDL_GetTicks()-begin>2000+test_key_index*700) {
            const char *symbols="abxyudlrst";
            /* Script letters refer to the Brick face-button labels. */
            const unsigned buttons[]={SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_Y,SDL_CONTROLLER_BUTTON_X,
                SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
                SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_START};
            const char *key=strchr(symbols,test_keys[test_key_index++]);
            if(key){
                SDL_zero(event);
#ifdef PHONEME_MINI_INPUT
                const SDL_Keycode keys[]={SDLK_SPACE,SDLK_LCTRL,SDLK_LSHIFT,SDLK_LALT,SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,SDLK_RCTRL,SDLK_RETURN};
                (void)buttons;event.type=SDL_KEYDOWN;event.key.keysym.sym=keys[key-symbols];test_key_down=event.key.keysym.sym;
#else
                event.type=SDL_CONTROLLERBUTTONDOWN;event.cbutton.button=buttons[key-symbols];test_key_down=event.cbutton.button;
#endif
                SDL_PushEvent(&event);test_key_up_at=SDL_GetTicks()-begin+180;fprintf(stderr,"SDL_TEST_KEY %c\n",*key);
            }
        }
        if(selftest) {
            if(SDL_GetTicks()-begin>1200) {
                PMKey testkey;
                if(getenv("PHONEME_TEST_BUTTONS")){
#ifdef PHONEME_MINI_INPUT
                    const int expected[]={-6,-7,-5,'5','*','#','0','2','1','3'};
                    const char *extra="Select=0 Start=2 L2=1 R2=3 L3/R3=ignored";
#else
                    const int expected[]={-6,-7,-5,'5','*','#','0','2','7','9','1','3'};
                    const char *extra="Select=0 Start=2 L2=1 R2=3 L3=7 R3=9";
#endif
                    for(unsigned i=0;i<sizeof(expected)/sizeof(expected[0]);i++)for(int down=1;down>=0;down--){
                        if(read(input[0],&testkey,sizeof(testkey))!=sizeof(testkey)||testkey.key!=expected[i]||testkey.pressed!=down){
                            fprintf(stderr,"SDL_KEYMAP_SELF_TEST_FAILED button=%u pressed=%d\n",i,down);goto done;
                        }
                    }
#ifdef PHONEME_MINI_INPUT
                    if(read(input[0],&testkey,sizeof(testkey))>0){
                        fprintf(stderr,"SDL_KEYMAP_SELF_TEST_FAILED unexpected stick input\n");goto done;
                    }
#endif
                    fprintf(stderr,"SDL_KEYMAP_SELF_TEST_OK Y=SOFT1 A=SOFT2 X=FIRE B=5 L1=* R1=# %s\n",extra);
                }else if(read(input[0],&testkey,sizeof(testkey))!=sizeof(testkey)||testkey.key!=-1||!testkey.pressed){
                    fprintf(stderr,"SDL_SELF_TEST_FAILED input\n");goto done;
                }
                if(!audio||!frames){fprintf(stderr,"SDL_SELF_TEST_FAILED output\n");goto done;}
                fprintf(stderr,"SDL_SELF_TEST_OK frames=%u input=%s audio=%dHz/S16/%dch samples=%d\n",frames,getenv("PHONEME_TEST_BUTTONS")?"BUTTONS":"UP",PM_AUDIO_RATE,PM_AUDIO_CHANNELS,PM_AUDIO_SAMPLES);
                rc=0; break;
            }
        } else {
            pid_t result=waitpid(child,&status,WNOHANG);
            if(result==child) { child=-1; rc=WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status); break; }
            PMTone tone;
            while(read(sound[0],&tone,sizeof(tone))==sizeof(tone)) pm_audio_tone(&tone);
        }
        pm_audio_poll();
        unsigned seq=__atomic_load_n(&frame->sequence,__ATOMIC_ACQUIRE);
        if(seq!=lastseq && !(seq&1) && frame->width && frame->height) {
            unsigned w=frame->width,h=frame->height;
            if(w>PM_MAX_WIDTH||h>PM_MAX_HEIGHT) { fprintf(stderr,"Invalid frame size\n"); goto done; }
            memcpy(snapshot,frame->pixels,w*h*sizeof(uint16_t));
            __atomic_thread_fence(__ATOMIC_ACQUIRE);
            if(seq==__atomic_load_n(&frame->sequence,__ATOMIC_ACQUIRE)) {
                if(tw!=(int)w||th!=(int)h) {
                    if(texture) SDL_DestroyTexture(texture);
                    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB565,SDL_TEXTUREACCESS_STREAMING,w,h);
                    if(!texture) { fprintf(stderr,"SDL texture: %s\n",SDL_GetError()); goto done; }
                    tw=w; th=h;
                    fprintf(stderr,"SDL_FRAME %ux%u RGB565\n",w,h);
                }
                if(SDL_UpdateTexture(texture,NULL,snapshot,w*2)) goto done;
                lastseq=seq;
                redraw=1;
            }
        }
        int capture_due=!captured && texture && screenshot &&
            SDL_GetTicks()-begin>(screenshot_delay ? (unsigned)atoi(screenshot_delay) : 1500u);
        /* An unchanged frame is already on screen. Avoid waiting for vsync
         * here so the next VM frame can be consumed as soon as it arrives. */
        if(!redraw && !capture_due) {
            SDL_Delay(1);
            continue;
        }
        SDL_SetRenderDrawColor(renderer,0,0,0,255); SDL_RenderClear(renderer);
        if(texture) {
            int rw,rh;
            SDL_Rect destination;
            SDL_GetRendererOutputSize(renderer,&rw,&rh);
            double scale=(double)rw/tw;
            if((double)rh/th<scale) scale=(double)rh/th;
            destination.w=(int)(tw*scale); destination.h=(int)(th*scale);
            destination.x=(rw-destination.w)/2; destination.y=(rh-destination.h)/2;
            SDL_RenderCopy(renderer,texture,NULL,&destination);
        }
        if(capture_due) {
            int rw,rh; SDL_GetRendererOutputSize(renderer,&rw,&rh);
            SDL_Surface *shot=SDL_CreateRGBSurfaceWithFormat(0,rw,rh,32,SDL_PIXELFORMAT_ARGB8888);
            if(shot && !SDL_RenderReadPixels(renderer,NULL,shot->format->format,shot->pixels,shot->pitch))
                SDL_SaveBMP(shot,screenshot);
            if(shot) SDL_FreeSurface(shot);
            captured=1;
        }
        SDL_RenderPresent(renderer); frames++;
        redraw=0;
        SDL_Delay(4);
    }
    if(stopping) rc=0;
done:
    if(child>0) {
        if(shutdown_vm(child,input[1],sound[0],&status) && stopping)
            rc=WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);
    }
    for(int i=0;i<8;i++) { if(controllers[i]) SDL_GameControllerClose(controllers[i]); if(joysticks[i]) SDL_JoystickClose(joysticks[i]); }
    pm_audio_close();
    if(texture) SDL_DestroyTexture(texture);
    if(renderer) SDL_DestroyRenderer(renderer);
    if(window) SDL_DestroyWindow(window);
    SDL_Quit();
    if(frame!=MAP_FAILED) munmap(frame,sizeof(PMFrame));
    if(framefd>=0) close(framefd);
    unlink(framepath); free(snapshot); free(vmargs);
    for(int i=0;i<2;i++) { if(input[i]>=0) close(input[i]); if(sound[i]>=0) close(sound[i]); }
    return rc;
}
