#define PHONEME_MINI_INPUT
#define main launcher_entry_for_test
#include "../../port/launcher.c"
#undef main
#include <assert.h>

/* The device backend only needs a streaming RGB565 texture. All drawing and
 * alpha textures must stay on the memory renderer. */
int __real_SDL_RenderFillRect(SDL_Renderer *,const SDL_Rect *);
int __wrap_SDL_RenderFillRect(SDL_Renderer *r,const SDL_Rect *rect){assert(r!=display_renderer);return __real_SDL_RenderFillRect(r,rect);}
int __real_SDL_RenderDrawLine(SDL_Renderer *,int,int,int,int);
int __wrap_SDL_RenderDrawLine(SDL_Renderer *r,int x,int y,int x2,int y2){assert(r!=display_renderer);return __real_SDL_RenderDrawLine(r,x,y,x2,y2);}
SDL_Texture *__real_SDL_CreateTextureFromSurface(SDL_Renderer *,SDL_Surface *);
SDL_Texture *__wrap_SDL_CreateTextureFromSurface(SDL_Renderer *r,SDL_Surface *s){assert(r!=display_renderer);return __real_SDL_CreateTextureFromSurface(r,s);}
int main(int argc,char **argv){
 assert(argc==3);assert(realpath(argv[1],root));
 path(base,sizeof(base),root,"games");snprintf(browse,sizeof(browse),"%s",base);
 for(int cycle=0;cycle<2;cycle++){
  assert(open_ui());assert(renderer!=display_renderer);assert(canvas->format->format==SDL_PIXELFORMAT_RGB565);
  Uint32 fmt;int access,w,h;assert(!SDL_QueryTexture(display_texture,&fmt,&access,&w,&h));
  assert(fmt==SDL_PIXELFORMAT_RGB565&&access==SDL_TEXTUREACCESS_STREAMING&&w==640&&h==480);
  rescan();mode=BROWSE;render();assert(present_ui());
  int bright=0;for(int y=4;y<40;y++)for(int x=20;x<180;x++){
   Uint8 r,g,b;Uint16 pixel=*(Uint16*)((Uint8*)canvas->pixels+y*canvas->pitch+x*2);
   SDL_GetRGB(pixel,canvas->format,&r,&g,&b);if(r>230&&g>230&&b>230)bright++;
  }
  assert(bright>100);if(!cycle)screenshot(argv[2]);
  SDL_Surface *icon=SDL_CreateRGBSurfaceWithFormat(0,4,4,32,SDL_PIXELFORMAT_ARGB8888);assert(icon);
  SDL_FillRect(icon,NULL,SDL_MapRGBA(icon->format,255,0,0,255));
  SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer,icon);assert(texture);SDL_FreeSurface(icon);
  fit_icon(texture,0,0,16);assert(present_ui());SDL_DestroyTexture(texture);
  Uint8 red,green,blue;SDL_GetRGB(*(Uint16*)canvas->pixels,canvas->format,&red,&green,&blue);
  assert(red>240&&green<10&&blue<10);
  mode=GLOBAL_SETTINGS;render();assert(present_ui());
  mode=SETTINGS;editing.width=config.width=240;editing.height=config.height=320;
  memcpy(editing.keys,pm_default_keys,sizeof(editing.keys));render();assert(present_ui());
  mode=RESOLUTIONS;render();assert(present_ui());
  close_ui();assert(!renderer&&!display_renderer&&!display_texture&&!canvas);
 }
 puts("MINI_LAUNCHER_RENDER_OK RGB565 text icon help settings resolutions reopen");return 0;
}
