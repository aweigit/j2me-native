#ifndef PM_EGL_H
#define PM_EGL_H
#include <EGL/egl.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Display shared by every context in one renderer helper. Flip uses GBM. */
EGLDisplay pm_egl_get_display(void);
void pm_egl_shutdown(void);
#ifdef __cplusplus
}
#endif
#endif
