#include "pm_egl.h"
#ifdef TEST_GLES2
#include <GLES2/gl2.h>
#else
#include <GLES/gl.h>
#endif
#include <stdio.h>
int main(void){
#ifdef TEST_GLES2
 const int version=2,bit=EGL_OPENGL_ES2_BIT;
#else
 const int version=1,bit=EGL_OPENGL_ES_BIT;
#endif
 EGLDisplay display=pm_egl_get_display();if(display==EGL_NO_DISPLAY)return 1;
 if(!eglInitialize(display,0,0)||!eglBindAPI(EGL_OPENGL_ES_API))return 2;
 const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,bit,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
 EGLConfig config;EGLint count=0;if(!eglChooseConfig(display,attrs,&config,1,&count)||!count)return 3;
 const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,version,EGL_NONE};
 EGLContext context=eglCreateContext(display,config,EGL_NO_CONTEXT,ca);if(context==EGL_NO_CONTEXT)return 4;
 const EGLint sa[]={EGL_WIDTH,4,EGL_HEIGHT,4,EGL_NONE};
 EGLSurface surface=eglCreatePbufferSurface(display,config,sa);
 if(surface==EGL_NO_SURFACE||!eglMakeCurrent(display,surface,surface,context))return 5;
 unsigned char pixel[4]={0};glClearColor(0.25f,0.5f,0.75f,1);glClear(GL_COLOR_BUFFER_BIT);glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
 printf("MINI_SOFTWARE_GLES%d renderer=%s version=%s pixel=%u,%u,%u,%u\n",version,glGetString(GL_RENDERER),glGetString(GL_VERSION),pixel[0],pixel[1],pixel[2],pixel[3]);
 int ok=glGetError()==GL_NO_ERROR&&pixel[0]>=62&&pixel[0]<=66&&pixel[1]>=126&&pixel[1]<=130&&pixel[2]>=189&&pixel[2]<=193&&pixel[3]==255;
 eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);eglDestroySurface(display,surface);eglDestroyContext(display,context);pm_egl_shutdown();
 if(ok)printf("MINI_SOFTWARE_GLES%d_OK\n",version);
 return ok?0:6;
}
