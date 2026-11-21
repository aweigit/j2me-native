#include <SDL.h>
#include <stdio.h>
int main(void) {
    if(SDL_Init(SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK|SDL_INIT_EVENTS)){fprintf(stderr,"%s\n",SDL_GetError());return 1;}
    for(int i=0;i<SDL_NumJoysticks();i++){
        SDL_Joystick *j=SDL_JoystickOpen(i);SDL_GameController *c=NULL;
        printf("DEVICE %d %s buttons=%d controller=%d\n",i,SDL_JoystickName(j),SDL_JoystickNumButtons(j),SDL_IsGameController(i));
        if(SDL_IsGameController(i)){
            c=SDL_GameControllerOpen(i);char *mapping=SDL_GameControllerMapping(c);printf("MAPPING %s\n",mapping?mapping:"none");SDL_free(mapping);
            SDL_GameControllerButtonBind bind=SDL_GameControllerGetBindForButton(c,SDL_CONTROLLER_BUTTON_GUIDE);
            printf("GUIDE bind=%d raw_button=%d\n",bind.bindType,bind.value.button);SDL_GameControllerClose(c);
        }
        SDL_JoystickClose(j);
    }
    SDL_Quit();return 0;
}
