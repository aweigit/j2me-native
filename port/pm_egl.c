#include "pm_egl.h"
#include <stdio.h>
#ifdef PHONEME_EGL_GBM
#include <EGL/eglext.h>
#include <gbm.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#ifndef EGL_PLATFORM_GBM_KHR
#define EGL_PLATFORM_GBM_KHR 0x31D7
#endif
static struct gbm_device* pm_gbm;
static int pm_drm_fd=-1;
#endif
static EGLDisplay pm_display=EGL_NO_DISPLAY;
static int pm_attempted;
EGLDisplay pm_egl_get_display(void) {
    if(pm_attempted)return pm_display;
    pm_attempted=1;
#ifdef PHONEME_EGL_GBM
    PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform_display=
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    if(!get_platform_display){fprintf(stderr,"EGL_GBM: eglGetPlatformDisplayEXT unavailable\n");return EGL_NO_DISPLAY;}
    const char* override=getenv("PHONEME_DRM_DEVICE");
    const char* nodes[]={"/dev/dri/card0","/dev/dri/renderD128"};
    int count=override&&*override?1:2;
    for(int i=0;i<count;i++){
        const char* node=override&&*override?override:nodes[i];
        int fd=open(node,O_RDWR|O_CLOEXEC);
        if(fd<0){fprintf(stderr,"EGL_GBM: open %s: %s\n",node,strerror(errno));continue;}
        struct gbm_device* device=gbm_create_device(fd);
        if(!device){fprintf(stderr,"EGL_GBM: gbm_create_device %s failed\n",node);close(fd);continue;}
        EGLDisplay display=get_platform_display(EGL_PLATFORM_GBM_KHR,device,NULL);
        EGLint major,minor;
        if(display!=EGL_NO_DISPLAY && eglInitialize(display,&major,&minor)){
            pm_drm_fd=fd;pm_gbm=device;pm_display=display;
            eglBindAPI(EGL_OPENGL_ES_API);
            fprintf(stderr,"EGL_GBM: device=%s EGL=%d.%d vendor=%s\n",node,major,minor,eglQueryString(display,EGL_VENDOR));
            return pm_display;
        }
        fprintf(stderr,"EGL_GBM: initialize %s failed error=0x%x\n",node,eglGetError());
        gbm_device_destroy(device);close(fd);
    }
#else
    pm_display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
#endif
    return pm_display;
}
void pm_egl_shutdown(void) {
    if(pm_display!=EGL_NO_DISPLAY){
        eglMakeCurrent(pm_display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        eglTerminate(pm_display);pm_display=EGL_NO_DISPLAY;
    }
#ifdef PHONEME_EGL_GBM
    if(pm_gbm){gbm_device_destroy(pm_gbm);pm_gbm=NULL;}
    if(pm_drm_fd>=0){close(pm_drm_fd);pm_drm_fd=-1;}
#endif
    pm_attempted=0;
}
