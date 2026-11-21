#!/usr/bin/env python3
from pathlib import Path
import shutil
import os
import re
root=Path(__file__).resolve().parents[2]
src=root/'third_party/m3g-upstream/app/src/main/cpp/m3g'
dst=Path(os.environ.get('PHONEME_M3G_VENDOR',str(root/'build/m3g/vendor')))
shutil.copytree(src,dst,dirs_exist_ok=True)
# Keep the pinned vendor tree intact; adapt Android bitmaps to ARGB RPC buffers.
p=dst/'jni/graphics3d.inl'
s=p.read_text().replace('#include <android/bitmap.h>','#include "pm_bitmap.h"')
s=s.replace('M3G_RGB8_32, (M3Guint)(aWidth * 4)','M3G_BGRA8, (M3Guint)(aWidth * 4)')
p.write_text(s)
# BGRA memory targets must be converted before uploading to GL_RGBA.
p=dst/'src/m3g_rendercontext.inl'
s=p.read_text().replace('internalFormat == M3G_BGR8_32 || internalFormat == M3G_ARGB8','internalFormat == M3G_BGRA8 || internalFormat == M3G_BGR8_32 || internalFormat == M3G_ARGB8')
s=s.replace('        m3gBlitFrameBufferPixels(\n            ctx,',
 '''#ifdef PHONEME_SOFT3D
        if (ctx->target.type != SURFACE_MEMORY || ctx->target.format != M3G_BGRA8 ||
            !pm_soft3d_upload_bgra(ctx->clip.x0, ctx->clip.y0, clipWidth, clipHeight,
                                  src + srcOffset, stride))
#endif
        m3gBlitFrameBufferPixels(
            ctx,''', 1)
# Read directly into the MIDP memory target before the generic glReadPixels path.
s=s.replace('            stride = ctx->target.stride;\n        }\n                \n        /* OK, got the pointer;',
 '''            stride = ctx->target.stride;
#ifdef PHONEME_SOFT3D
            if (format == M3G_BGRA8 && dst && width > 0 && height > 0 &&
                pm_soft3d_read_bgra(xOffset, yOffset, width, height,
                    dst + (ctx->target.height - (yOffset + height)) * stride + xOffset * 4,
                    stride)) {
                return;
            }
#endif
        }

        /* OK, got the pointer;''', 1)
p.write_text(s)

# The CPU renderer currently supports a single sample per pixel.
p=dst/'src/m3g_interface.c'
s=p.read_text().replace('#ifdef M3G_TARGET_ANDROID\n    m3g->supportAntialiasing = M3G_TRUE;',
 '''#if defined(PHONEME_SOFT3D)
    m3g->supportAntialiasing = M3G_FALSE;
#elif defined(M3G_TARGET_ANDROID)
    m3g->supportAntialiasing = M3G_TRUE;''', 1)
p.write_text(s)

# One readback per small target instead of ~16KB chunks. Keep a bounded chunk
# for large targets so the engine does not need an unbounded scratch buffer.
p=dst/'src/m3g_rendercontext.inl'
s=p.read_text().replace('M3Gint bufSize = (width * 4 > READPIXELS_BUFFER_SIZE ? width * 4 : READPIXELS_BUFFER_SIZE);',
 'M3Gint bufSize = width * height * 4;\n            if (bufSize > 4*1024*1024) bufSize = 4*1024*1024;\n            if (bufSize < width*4) bufSize = width*4;')
p.write_text(s)

# glReadPixels synchronizes the memory target itself. Keep the original finish
# for image/native targets that take a different update path.
p=dst/'src/m3g_rendercontext.c'
s=p.read_text().replace('    glFinish();',
 '    if (!(ctx->target.type == SURFACE_MEMORY && ctx->target.buffered && ctx->backBuffer.contentsValid)) {\n        glFinish();\n    }')
s=s.replace('    GLContextRecord glContext[M3G_MAX_GL_CONTEXTS];',
 '''    GLContextRecord glContext[M3G_MAX_GL_CONTEXTS];
#ifdef PHONEME_M3G_SWIFTSHADER
    GLuint swiftshaderWhiteTexture;
    M3Gbool swiftshaderColorChecked;
    M3Gbool swiftshaderColorWorkaround;
#endif''')
s=s.replace('    /* Delete references to GLES texture objects',
 '''#ifdef PHONEME_M3G_SWIFTSHADER
    ctx->swiftshaderWhiteTexture = 0;
#endif

    /* Delete references to GLES texture objects''')
s=s.replace('#include "m3g_rendercontext.inl"',
 '''#ifdef PHONEME_SOFT3D
#include "soft3d/framebuffer.h"
#endif
#include "m3g_rendercontext.inl"
#ifdef PHONEME_M3G_SWIFTSHADER
#include "m3g/swiftshader_color.inl"
#endif''', 1)
s=s.replace('    m3gSendIndexBuffer(ib);\n    m3gReleaseVertexBuffer(vb);',
 '''#ifdef PHONEME_M3G_SWIFTSHADER
    GLint activeTexture;
    M3Gbool whiteTexture = m3gBindSwiftShaderWhiteTexture(ctx, app, &activeTexture);
#endif
    m3gSendIndexBuffer(ib);
#ifdef PHONEME_M3G_SWIFTSHADER
    if (whiteTexture) {
        glDisable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(activeTexture);
    }
#endif
    m3gReleaseVertexBuffer(vb);''', 1)
p.write_text(s)

# Route all engine and JNI display accesses through one platform display.
# The original uses both EGL_DEFAULT_DISPLAY and literal 0, including startup
# capability queries before the first Graphics3D instance exists.
for p in dst.rglob('*'):
 if p.suffix in ('.c','.cpp','.h','.inl'):
  s=p.read_text()
  adapted=re.sub(r'eglGetDisplay\(\s*(?:EGL_DEFAULT_DISPLAY|0)\s*\)', 'pm_egl_get_display()',s)
  if adapted!=s:p.write_text(adapted)
for name in ('src/m3g_core.c','m3g_android_java_api.cpp'):
 p=dst/name
 p.write_text('#include "pm_egl.h"\n'+p.read_text())
