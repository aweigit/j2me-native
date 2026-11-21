#include <SDL.h>
#include <stdio.h>
int main(void){
 for(int i=0;i<SDL_GetNumVideoDrivers();i++)printf("SDL_VIDEO_DRIVER %s\n",SDL_GetVideoDriver(i));
 for(int i=0;i<SDL_GetNumAudioDrivers();i++)printf("SDL_AUDIO_DRIVER %s\n",SDL_GetAudioDriver(i));
 for(int i=0;i<SDL_GetNumRenderDrivers();i++){SDL_RendererInfo info;if(!SDL_GetRenderDriverInfo(i,&info))printf("SDL_RENDER_DRIVER %s flags=%u\n",info.name,info.flags);}
 return 0;
}
