#ifndef PM_SDL_INPUT_H
#define PM_SDL_INPUT_H
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
static inline Uint32 pm_sdl_input_flags(void) {
#ifdef PHONEME_MINI_INPUT
    return SDL_INIT_EVENTS;
#else
    return SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK|SDL_INIT_EVENTS;
#endif
}
static inline int pm_joystick_count(void) {
    return SDL_WasInit(SDL_INIT_JOYSTICK) ? SDL_NumJoysticks() : 0;
}
static inline void pm_sdl_init_optional_controllers(void) {
#ifdef PHONEME_MINI_INPUT
    /* Mini firmware may omit joystick support. Keep video and keyboard usable
     * if either optional subsystem is unavailable on its SDL backend. */
    if(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)<0) {
        fprintf(stderr,"SDL_INPUT GameController unavailable: %s\n",SDL_GetError());
        if(!SDL_WasInit(SDL_INIT_JOYSTICK) && SDL_InitSubSystem(SDL_INIT_JOYSTICK)<0)
            fprintf(stderr,"SDL_INPUT Joystick unavailable: %s\n",SDL_GetError());
        SDL_ClearError();
    }
    fprintf(stderr,"SDL_INPUT joysticks=%d fallback=mini-keyboard\n",pm_joystick_count());
#endif
}
/* Brick face-button labels are opposite to SDL's Xbox-style names.
 * Normalize before applying launcher actions or per-game key mappings. */
static inline int pm_controller_button(int button) {
    switch(button) {
    case SDL_CONTROLLER_BUTTON_A:return SDL_CONTROLLER_BUTTON_B;
    case SDL_CONTROLLER_BUTTON_B:return SDL_CONTROLLER_BUTTON_A;
    case SDL_CONTROLLER_BUTTON_X:return SDL_CONTROLLER_BUTTON_Y;
    case SDL_CONTROLLER_BUTTON_Y:return SDL_CONTROLLER_BUTTON_X;
    default:return button;
    }
}
/* Also inspect SDL's raw event: some SDL backends suppress Guide controller
 * events while still emitting joystick events for the mapped physical button. */
static inline int pm_menu_raw_button(SDL_JoystickID instance,unsigned button) {
    SDL_GameController *controller=SDL_GameControllerFromInstanceID(instance);
    if(controller){
        SDL_GameControllerButtonBind bind=SDL_GameControllerGetBindForButton(controller,SDL_CONTROLLER_BUTTON_GUIDE);
        if(bind.bindType==SDL_CONTROLLER_BINDTYPE_BUTTON&&(unsigned)bind.value.button==button)return 1;
    }
    const char *override=getenv("PHONEME_MENU_BUTTON");
    if(override&&*override){char *end;long value=strtol(override,&end,10);if(end!=override&&!*end&&value>=0&&value<=255&&(unsigned)value==button)return 1;}
    return 0;
}
#ifdef PHONEME_MINI_INPUT
/* Canonical physical action indices, independent of controller A/B swaps. */
static inline int pm_mini_key_index(SDL_Keycode key) {
    switch(key) {
    case SDLK_UP:return 0;case SDLK_DOWN:return 1;
    case SDLK_LEFT:return 2;case SDLK_RIGHT:return 3;
    case SDLK_SPACE:return 4;case SDLK_LCTRL:return 5;
    case SDLK_LSHIFT:return 6;case SDLK_LALT:return 7;
    case SDLK_e:return 8;case SDLK_t:return 9;
    case SDLK_RCTRL:return 10;case SDLK_RETURN:return 11;
    case SDLK_TAB:return 12;case SDLK_BACKSPACE:return 13;
    default:return -1;
    }
}
#endif
static inline int pm_menu_keyboard(SDL_Keycode key) {
#ifdef PHONEME_MINI_INPUT
    if(key==SDLK_HOME)return 1;
#endif
    return key==SDLK_MENU||key==SDLK_F10||key==SDLK_AC_HOME;
}
#endif
