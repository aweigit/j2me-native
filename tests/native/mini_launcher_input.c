#define PHONEME_MINI_INPUT
#define main launcher_entry_for_test
#include "../../port/launcher.c"
#undef main
#include <assert.h>
/* Link with -Wl,--wrap=SDL_InitSubSystem to exercise firmware without pads. */
static Uint32 unavailable_subsystems;
int __real_SDL_InitSubSystem(Uint32 flags);
int __wrap_SDL_InitSubSystem(Uint32 flags){
 if(flags&unavailable_subsystems)return SDL_SetError("test: optional input unavailable");
 return __real_SDL_InitSubSystem(flags);
}
static int press(SDL_Keycode key,int repeat){SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.keysym.sym=key;e.key.repeat=repeat;return event_action(&e);}
static int button(Uint32 type,int b){SDL_Event e;SDL_zero(e);e.type=type;e.cbutton.button=b;return event_action(&e);}
#if SDL_VERSION_ATLEAST(2,0,14)
static int drain_events(int expected){
 SDL_Event e;int seen=0;
 while(SDL_PollEvent(&e))if(event_action(&e)==expected)seen++;
 return seen;
}
static void hotplug_test(void){
 int before=pm_joystick_count();
 mode=BROWSE;
 int index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN,0,10,1);assert(index>=0);
 SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(index);
 drain_events(NONE);assert(pm_joystick_count()==before+1);
 SDL_Joystick *stick=SDL_JoystickFromInstanceID(id);assert(stick);
 assert(!SDL_GameControllerFromInstanceID(id));
 assert(!SDL_JoystickSetVirtualButton(stick,0,1));assert(drain_events(ACCEPT)==1);
 assert(!SDL_JoystickSetVirtualButton(stick,0,0));drain_events(NONE);
 assert(!SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_RIGHT));assert(drain_events(RIGHT)==1);
 assert(!SDL_JoystickDetachVirtual(index));drain_events(NONE);
 for(int i=0;i<8;i++)assert(!sticks[i]||SDL_JoystickInstanceID(sticks[i])!=id);
 assert(pm_joystick_count()==before);assert(press(SDLK_SPACE,0)==ACCEPT);

 index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,2,SDL_CONTROLLER_BUTTON_MAX,0);assert(index>=0);
 char guid[33],mapping[512];
 SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(index),guid,sizeof(guid));
 snprintf(mapping,sizeof(mapping),"%s,Mini test pad,a:b0,b:b1,x:b2,y:b3,back:b4,guide:b5,start:b6,leftshoulder:b7,rightshoulder:b8,dpup:b9,dpdown:b10,dpleft:b11,dpright:b12,lefttrigger:a0,righttrigger:a1,",guid);
 assert(SDL_GameControllerAddMapping(mapping)>=0);
 id=SDL_JoystickGetDeviceInstanceID(index);drain_events(NONE);
 assert(SDL_GameControllerFromInstanceID(id));stick=SDL_JoystickFromInstanceID(id);assert(stick);
 assert(!SDL_JoystickSetVirtualButton(stick,1,1));assert(drain_events(ACCEPT)==1);
 assert(!SDL_JoystickSetVirtualButton(stick,1,0));drain_events(NONE);
 mode=SETTINGS;
 assert(!SDL_JoystickSetVirtualButton(stick,6,1));assert(drain_events(SAVE)==1);
 assert(!SDL_JoystickSetVirtualButton(stick,6,0));drain_events(NONE);
 assert(!SDL_JoystickDetachVirtual(index));drain_events(NONE);
 for(int i=0;i<8;i++)assert(!pads[i]||SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i]))!=id);
 assert(pm_joystick_count()==before);assert(press(SDLK_RETURN,0)==SAVE);
 puts("MINI_HOTPLUG_OK GameController Joystick keyboard-fallback");
}
#endif
int main(void){
 assert(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS)==0);
 unavailable_subsystems=SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK;
 pm_sdl_init_optional_controllers();
 assert(!SDL_WasInit(SDL_INIT_JOYSTICK));assert(pm_joystick_count()==0);
 assert(press(SDLK_SPACE,0)==ACCEPT);assert(SDL_WasInit(SDL_INIT_EVENTS));
 unavailable_subsystems=SDL_INIT_GAMECONTROLLER;
 pm_sdl_init_optional_controllers();assert(SDL_WasInit(SDL_INIT_JOYSTICK));
 SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
 unavailable_subsystems=0;
 pm_sdl_init_optional_controllers();assert(SDL_WasInit(SDL_INIT_GAMECONTROLLER));
 assert(pm_joystick_count()==SDL_NumJoysticks());
 mode=BROWSE;menu_guard_until=0;
 assert(pm_menu_keyboard(SDLK_HOME));assert(!pm_menu_keyboard(SDLK_ESCAPE));
 assert(press(SDLK_SPACE,0)==ACCEPT);assert(press(SDLK_LCTRL,0)==BACK);
 assert(press(SDLK_LSHIFT,0)==OPTIONS);assert(press(SDLK_LALT,0)==NONE);
 assert(press(SDLK_RETURN,0)==ACCEPT);assert(press(SDLK_RCTRL,0)==REFRESH);
 assert(press(SDLK_e,0)==PAGEUP);assert(press(SDLK_t,0)==PAGEDOWN);
 assert(press(SDLK_TAB,0)==NONE);assert(press(SDLK_BACKSPACE,0)==NONE);
 assert(press(SDLK_HOME,0)==GLOBAL);assert(press(SDLK_HOME,1)==NONE);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_B)==ACCEPT);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_A)==BACK);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_Y)==OPTIONS);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_DPAD_UP)==UP);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_LEFTSHOULDER)==PAGEUP);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_BACK)==REFRESH);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_START)==ACCEPT);
 SDL_Event raw;SDL_zero(raw);raw.type=SDL_JOYBUTTONDOWN;raw.jbutton.which=-1;
 raw.jbutton.button=0;assert(event_action(&raw)==ACCEPT);
 raw.jbutton.button=1;assert(event_action(&raw)==BACK);
 raw.type=SDL_JOYHATMOTION;raw.jhat.value=SDL_HAT_RIGHT;assert(event_action(&raw)==RIGHT);
 mode=SETTINGS;assert(press(SDLK_RETURN,0)==SAVE);
 assert(button(SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_START)==SAVE);
 mode=RESOLUTIONS;assert(press(SDLK_RETURN,0)==SAVE);
 assert(press(SDLK_DOWN,0)==DOWN);assert(press(SDLK_DOWN,1)==NONE);
#if SDL_VERSION_ATLEAST(2,0,14)
 hotplug_test();
#endif
 SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK);
 assert(pm_joystick_count()==0);assert(press(SDLK_SPACE,0)==ACCEPT);
 SDL_Quit();puts("MINI_LAUNCHER_INPUT_OK");return 0;
}
