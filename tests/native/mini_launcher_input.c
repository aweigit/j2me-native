#define PHONEME_MINI_INPUT
#define main launcher_entry_for_test
#include "../../port/launcher.c"
#undef main
#include <assert.h>
static int press(SDL_Keycode key,int repeat){SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.keysym.sym=key;e.key.repeat=repeat;return event_action(&e);}
int main(void){
 assert(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS)==0);
 mode=BROWSE;menu_guard_until=0;
 assert(pm_menu_keyboard(SDLK_HOME));assert(!pm_menu_keyboard(SDLK_ESCAPE));
 assert(press(SDLK_SPACE,0)==ACCEPT);assert(press(SDLK_LCTRL,0)==BACK);
 assert(press(SDLK_LSHIFT,0)==OPTIONS);assert(press(SDLK_LALT,0)==NONE);
 assert(press(SDLK_RETURN,0)==ACCEPT);assert(press(SDLK_RCTRL,0)==REFRESH);
 assert(press(SDLK_e,0)==PAGEUP);assert(press(SDLK_t,0)==PAGEDOWN);
 assert(press(SDLK_TAB,0)==NONE);assert(press(SDLK_BACKSPACE,0)==NONE);
 assert(press(SDLK_HOME,0)==GLOBAL);assert(press(SDLK_HOME,1)==NONE);
 mode=SETTINGS;assert(press(SDLK_RETURN,0)==SAVE);
 mode=RESOLUTIONS;assert(press(SDLK_RETURN,0)==SAVE);
 assert(press(SDLK_DOWN,0)==DOWN);assert(press(SDLK_DOWN,1)==NONE);
 SDL_Quit();puts("MINI_LAUNCHER_INPUT_OK");return 0;
}
