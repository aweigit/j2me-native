#ifndef PM_SOFT3D_FRAMEBUFFER_H
#define PM_SOFT3D_FRAMEBUFFER_H

#ifdef __cplusplus
extern "C" {
#endif

/* The MIDP image rows are top-down BGRA. The raster target is bottom-up RGBA. */
int pm_soft3d_upload_bgra(int x,int y,int width,int height,const void *pixels,int stride);
int pm_soft3d_read_bgra(int x,int y,int width,int height,void *pixels,int stride);

#ifdef __cplusplus
}
#endif

#endif
