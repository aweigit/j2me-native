#include "renderer.hpp"
#include "framebuffer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

using namespace soft3d;

namespace {
int displayToken, configToken;
EGLint eglError=EGL_SUCCESS;
EGLDisplay display() { return &displayToken; }
EGLConfig config() { return &configToken; }

EGLint attribute(const EGLint *list,EGLint key,EGLint fallback) {
    if (list)
        for (;*list!=EGL_NONE;list+=2)
            if (list[0]==key) return list[1];
    return fallback;
}

bool *capability(GLenum name) {
    if (!current) return nullptr;
    Context &c=*current;
    if (name>=GL_LIGHT0 && name<GL_LIGHT0+c.lights.size()) return &c.lights[name-GL_LIGHT0].enabled;
    switch (name) {
    case GL_SCISSOR_TEST: return &c.scissorEnabled;
    case GL_DEPTH_TEST: return &c.depthEnabled;
    case GL_BLEND: return &c.blend;
    case GL_CULL_FACE: return &c.cull;
    case GL_ALPHA_TEST: return &c.alphaTest;
    case GL_TEXTURE_2D: return &c.units[c.active].enabled;
    case GL_LIGHTING: return &c.lighting;
    case GL_NORMALIZE: case GL_RESCALE_NORMAL: return &c.normalize;
    case GL_COLOR_MATERIAL: return &c.colorMaterial;
    case GL_FOG: return &c.fog;
    case GL_POLYGON_OFFSET_FILL: return &c.offset;
    default: return nullptr;
    }
}

Array *clientArray(GLenum name) {
    if (!current) return nullptr;
    switch (name) {
    case GL_VERTEX_ARRAY: return &current->vertices;
    case GL_NORMAL_ARRAY: return &current->normals;
    case GL_COLOR_ARRAY: return &current->colors;
    case GL_TEXTURE_COORD_ARRAY: return &current->units[current->client].coords;
    default: return nullptr;
    }
}

size_t pixelSize(GLenum format,GLenum type) {
    if (type==GL_UNSIGNED_SHORT_5_6_5 || type==GL_UNSIGNED_SHORT_4_4_4_4 ||
        type==GL_UNSIGNED_SHORT_5_5_5_1) return 2;
    if (type!=GL_UNSIGNED_BYTE) return 0;
    switch (format) {
    case GL_RGB: return 3;
    case GL_RGBA: return 4;
    case GL_ALPHA: case GL_LUMINANCE: return 1;
    case GL_LUMINANCE_ALPHA: return 2;
    default: return 0;
    }
}

uint32_t decodePixel(const unsigned char *p,GLenum format,GLenum type) {
    if (type==GL_UNSIGNED_BYTE) {
        const uint32_t r=p[0];
        switch (format) {
        case GL_ALPHA: return 0x00ffffff|(r<<24);
        case GL_LUMINANCE: return 0xff000000|(r*0x010101);
        case GL_LUMINANCE_ALPHA: return (uint32_t(p[1])<<24)|(r*0x010101);
        case GL_RGB: return 0xff000000|r|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16);
        default: return r|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
        }
    }
    uint16_t v;
    std::memcpy(&v,p,2);
    if (type==GL_UNSIGNED_SHORT_5_6_5)
        return pack({(v>>11)/31.f,((v>>5)&63)/63.f,(v&31)/31.f,1});
    if (type==GL_UNSIGNED_SHORT_4_4_4_4)
        return pack({(v>>12)/15.f,((v>>8)&15)/15.f,((v>>4)&15)/15.f,(v&15)/15.f});
    return pack({(v>>11)/31.f,((v>>6)&31)/31.f,((v>>1)&31)/31.f,float(v&1)});
}

void upload(Image &image,int x,int y,int w,int h,GLenum format,GLenum type,const void *src) {
    if (!src) return;
    const size_t size=pixelSize(format,type);
    const size_t align=current->unpackAlign;
    const size_t stride=(size*w+align-1)&~(align-1);
    for (int row=0;row<h;++row) {
        auto *out=image.pixels.data()+size_t(row+y)*image.width+x;
        const auto *from=static_cast<const unsigned char*>(src)+stride*row;
        if (size==4 && format==GL_RGBA && type==GL_UNSIGNED_BYTE) {
            std::memcpy(out,from,size_t(w)*4);
            continue;
        }
        for (int col=0;col<w;++col) out[col]=decodePixel(from+size_t(col)*size,format,type);
    }
}

bool textureDimensions(int w,int h) {
    return w>=0 && h>=0 && w<=maxDimension && h<=maxDimension;
}

float fixedValue(GLfixed value) { return value*(1.f/65536); }
Vec four(const GLfloat *v) { return {v[0],v[1],v[2],v[3]}; }

bool bitmapRegion(int x,int y,int w,int h,int stride) {
    const auto *surface=current ? current->surface : nullptr;
    return surface && x>=0 && y>=0 && w>0 && h>0 && w<=surface->width-x &&
           h<=surface->height-y && stride>=w*4;
}

void swapRedBlue(unsigned char *dst,const unsigned char *src,int width) {
    for (int x=0;x<width;++x) {
        uint32_t pixel;
        std::memcpy(&pixel,src+4*x,4);
        pixel=(pixel&0xff00ff00u)|((pixel&0xffu)<<16)|((pixel>>16)&0xffu);
        std::memcpy(dst+4*x,&pixel,4);
    }
}
}

extern "C" {

int pm_soft3d_upload_bgra(int x,int y,int w,int h,const void *pixels,int stride) {
    if (!pixels || !bitmapRegion(x,y,w,h,stride)) return 0;
    auto &surface=*current->surface;
    const auto *src=static_cast<const unsigned char*>(pixels);
    for (int row=0;row<h;++row) {
        auto *dst=reinterpret_cast<unsigned char*>(surface.color.data()+size_t(y+h-1-row)*surface.width+x);
        swapRedBlue(dst,src+size_t(row)*stride,w);
    }
    return 1;
}

int pm_soft3d_read_bgra(int x,int y,int w,int h,void *pixels,int stride) {
    if (!pixels || !bitmapRegion(x,y,w,h,stride)) return 0;
    const auto &surface=*current->surface;
    auto *dst=static_cast<unsigned char*>(pixels);
    for (int row=0;row<h;++row) {
        const auto *src=reinterpret_cast<const unsigned char*>(surface.color.data()+size_t(y+h-1-row)*surface.width+x);
        swapRedBlue(dst+size_t(row)*stride,src,w);
    }
    return 1;
}

EGLDisplay eglGetDisplay(EGLNativeDisplayType) { return display(); }
EGLDisplay eglGetCurrentDisplay() { return current ? display() : EGL_NO_DISPLAY; }
EGLContext eglGetCurrentContext() { return current; }
EGLBoolean eglInitialize(EGLDisplay d,EGLint *major,EGLint *minor) {
    if (d!=display()) return EGL_FALSE;
    if (major) *major=1;
    if (minor) *minor=4;
    return EGL_TRUE;
}
EGLBoolean eglTerminate(EGLDisplay d) { return d==display(); }
EGLBoolean eglBindAPI(EGLenum api) { return api==EGL_OPENGL_ES_API; }
const char *eglQueryString(EGLDisplay d,EGLint name) {
    if (d!=display()) return nullptr;
    switch (name) {
    case EGL_VERSION: return "1.4 phoneME offscreen";
    case EGL_VENDOR: return "phoneME";
    case EGL_CLIENT_APIS: return "OpenGL_ES";
    case EGL_EXTENSIONS: return "";
    default: return nullptr;
    }
}
EGLint eglGetError() {
    const EGLint result=eglError;
    eglError=EGL_SUCCESS;
    return result;
}
EGLBoolean eglGetConfigs(EGLDisplay d,EGLConfig *out,EGLint size,EGLint *count) {
    if (d!=display() || !count) return EGL_FALSE;
    *count=1;
    if (out && size>0) *out=config();
    return EGL_TRUE;
}
EGLBoolean eglChooseConfig(EGLDisplay d,const EGLint *params,EGLConfig *out,EGLint size,EGLint *count) {
    if (d!=display() || !count) return EGL_FALSE;
    if (attribute(params,EGL_SAMPLES,0)>0 || attribute(params,EGL_SAMPLE_BUFFERS,0)>0 ||
        (attribute(params,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT)&~EGL_PBUFFER_BIT)) {
        *count=0;
        return EGL_TRUE;
    }
    return eglGetConfigs(d,out,size,count);
}
EGLBoolean eglGetConfigAttrib(EGLDisplay d,EGLConfig cfg,EGLint name,EGLint *out) {
    if (d!=display() || cfg!=config() || !out) return EGL_FALSE;
    switch (name) {
    case EGL_CONFIG_ID: *out=1; break;
    case EGL_RED_SIZE: case EGL_GREEN_SIZE: case EGL_BLUE_SIZE: case EGL_ALPHA_SIZE: *out=8; break;
    case EGL_BUFFER_SIZE: *out=32; break;
    case EGL_DEPTH_SIZE: *out=24; break;
    case EGL_SURFACE_TYPE: *out=EGL_PBUFFER_BIT; break;
    case EGL_RENDERABLE_TYPE: *out=EGL_OPENGL_ES_BIT|EGL_OPENGL_ES2_BIT; break;
    case EGL_MAX_PBUFFER_WIDTH: case EGL_MAX_PBUFFER_HEIGHT: *out=maxDimension; break;
    case EGL_MAX_PBUFFER_PIXELS: *out=maxDimension*maxDimension; break;
    default: *out=0; break;
    }
    return EGL_TRUE;
}
EGLContext eglCreateContext(EGLDisplay d,EGLConfig cfg,EGLContext sharing,const EGLint *) {
    if (d!=display() || cfg!=config()) return EGL_NO_CONTEXT;
    try {
        const auto objects=sharing ? static_cast<Context*>(sharing)->shared : std::make_shared<Shared>();
        return new Context(objects);
    } catch (const std::bad_alloc &) {
        eglError=EGL_BAD_ALLOC;
        return EGL_NO_CONTEXT;
    }
}
EGLBoolean eglDestroyContext(EGLDisplay,EGLContext handle) {
    if (current==handle) current=nullptr;
    delete static_cast<Context*>(handle);
    return EGL_TRUE;
}
EGLSurface eglCreatePbufferSurface(EGLDisplay d,EGLConfig cfg,const EGLint *params) {
    const int w=attribute(params,EGL_WIDTH,0), h=attribute(params,EGL_HEIGHT,0);
    if (d!=display() || cfg!=config() || !textureDimensions(w,h) || !w || !h) {
        eglError=EGL_BAD_PARAMETER;
        return EGL_NO_SURFACE;
    }
    try {
        return new Surface(w,h);
    } catch (const std::bad_alloc &) {
        eglError=EGL_BAD_ALLOC;
        return EGL_NO_SURFACE;
    }
}
EGLSurface eglCreateWindowSurface(EGLDisplay,EGLConfig,EGLNativeWindowType,const EGLint *) {
    eglError=EGL_BAD_MATCH;
    return EGL_NO_SURFACE;
}
EGLSurface eglCreatePixmapSurface(EGLDisplay,EGLConfig,EGLNativePixmapType,const EGLint *) {
    eglError=EGL_BAD_MATCH;
    return EGL_NO_SURFACE;
}
EGLBoolean eglDestroySurface(EGLDisplay,EGLSurface handle) {
    if (current && current->surface==handle) current->surface=nullptr;
    delete static_cast<Surface*>(handle);
    return EGL_TRUE;
}
EGLBoolean eglMakeCurrent(EGLDisplay d,EGLSurface drawSurface,EGLSurface readSurface,EGLContext handle) {
    if (d!=display() || drawSurface!=readSurface || bool(drawSurface)!=bool(handle)) return EGL_FALSE;
    current=static_cast<Context*>(handle);
    if (current) {
        current->surface=static_cast<Surface*>(drawSurface);
        if (!current->viewport.w && !current->viewport.h) {
            const Rect full{0,0,current->surface->width,current->surface->height};
            current->scissor=full;
            current->viewport=full;
        }
    }
    return EGL_TRUE;
}
EGLBoolean eglQuerySurface(EGLDisplay d,EGLSurface handle,EGLint name,EGLint *out) {
    if (d!=display() || !handle || !out) return EGL_FALSE;
    auto *surface=static_cast<Surface*>(handle);
    switch (name) {
    case EGL_WIDTH: *out=surface->width; break;
    case EGL_HEIGHT: *out=surface->height; break;
    case EGL_CONFIG_ID: *out=1; break;
    default: return EGL_FALSE;
    }
    return EGL_TRUE;
}
EGLBoolean eglQueryContext(EGLDisplay d,EGLContext handle,EGLint name,EGLint *out) {
    if (d!=display() || !handle || !out || name!=EGL_CONFIG_ID) return EGL_FALSE;
    *out=1;
    return EGL_TRUE;
}
EGLBoolean eglSwapBuffers(EGLDisplay d,EGLSurface surface) { return d==display() && surface; }
EGLBoolean eglCopyBuffers(EGLDisplay,EGLSurface,EGLNativePixmapType) { return EGL_FALSE; }

const GLubyte *glGetString(GLenum name) {
    const char *text="";
    if (name==GL_VENDOR) text="phoneME";
    else if (name==GL_RENDERER) text="phoneME CPU rasterizer";
    else if (name==GL_VERSION) text="phoneME 3D offscreen";
    return reinterpret_cast<const GLubyte*>(text);
}
GLenum glGetError() {
    if (!current) return GL_NO_ERROR;
    const GLenum result=current->error;
    current->error=GL_NO_ERROR;
    return result;
}
void glGetIntegerv(GLenum name,GLint *out) {
    if (!out || !current) return;
    switch (name) {
    case GL_MAX_TEXTURE_SIZE: *out=maxDimension; break;
    case GL_MAX_TEXTURE_UNITS: *out=textureUnits; break;
    case GL_MAX_VIEWPORT_DIMS: out[0]=out[1]=maxDimension; break;
    case GL_ACTIVE_TEXTURE: *out=GL_TEXTURE0+current->active; break;
    case GL_TEXTURE_BINDING_2D: *out=current->units[current->active].binding; break;
    default: *out=0; break;
    }
}
void glEnable(GLenum name) { if (auto *state=capability(name)) *state=true; }
void glDisable(GLenum name) { if (auto *state=capability(name)) *state=false; }
void glEnableClientState(GLenum name) { if (auto *array=clientArray(name)) array->enabled=true; }
void glDisableClientState(GLenum name) { if (auto *array=clientArray(name)) array->enabled=false; }
void glViewport(GLint x,GLint y,GLsizei w,GLsizei h) {
    if (w<0 || h<0) { error(GL_INVALID_VALUE); return; }
    current->viewport={x,y,std::min(w,maxDimension),std::min(h,maxDimension)};
}
void glScissor(GLint x,GLint y,GLsizei w,GLsizei h) {
    if (w<0 || h<0) { error(GL_INVALID_VALUE); return; }
    current->scissor={x,y,w,h};
}
void glClearColor(GLfloat r,GLfloat g,GLfloat b,GLfloat a) { current->clearColor={r,g,b,a}; }
void glClearColorx(GLfixed r,GLfixed g,GLfixed b,GLfixed a) {
    glClearColor(fixedValue(r),fixedValue(g),fixedValue(b),fixedValue(a));
}
void glClearDepthx(GLfixed depth) { current->clearDepth=clamp(fixedValue(depth)); }
void glClear(GLbitfield mask) {
    Context &c=*current;
    if (!c.surface) return;
    const Rect r=clip(c,{0,0,c.surface->width,c.surface->height});
    if (!r.w || !r.h) return;
    const uint32_t color=pack(c.clearColor), channels=c.colorMask;
    const bool clearColor=mask&GL_COLOR_BUFFER_BIT;
    const bool clearDepth=(mask&GL_DEPTH_BUFFER_BIT) && c.depthWrite;
    for (int y=r.y;y<r.y+r.h;++y) {
        const size_t start=size_t(y)*c.surface->width+r.x;
        if (clearColor) {
            auto *dst=c.surface->color.data()+start;
            if (channels==0xffffffff) std::fill_n(dst,r.w,color);
            else for (int x=0;x<r.w;++x) dst[x]=(dst[x]&~channels)|(color&channels);
        }
        if (clearDepth) std::fill_n(c.surface->depth.data()+start,r.w,c.clearDepth);
    }
}
void glColor4f(GLfloat r,GLfloat g,GLfloat b,GLfloat a) { current->currentColor={r,g,b,a}; }
void glColor4x(GLfixed r,GLfixed g,GLfixed b,GLfixed a) {
    glColor4f(fixedValue(r),fixedValue(g),fixedValue(b),fixedValue(a));
}
void glColorMask(GLboolean r,GLboolean g,GLboolean b,GLboolean a) {
    current->colorMask=(r?0xffu:0)|(g?0xff00u:0)|(b?0xff0000u:0)|(a?0xff000000u:0);
}
void glDepthMask(GLboolean enabled) { current->depthWrite=enabled; }
void glDepthFunc(GLenum func) { current->depthFunc=func; }
void glDepthRangef(GLfloat nearValue,GLfloat farValue) {
    current->depthNear=clamp(nearValue);
    current->depthFar=clamp(farValue);
}
void glCullFace(GLenum face) { current->face=face; }
void glFrontFace(GLenum face) { current->front=face; }
void glShadeModel(GLenum model) { current->shade=model; }
void glAlphaFunc(GLenum func,GLfloat ref) { current->alphaFunc=func; current->alphaRef=clamp(ref); }
void glBlendColor(GLfloat r,GLfloat g,GLfloat b,GLfloat a) { current->blendColor={r,g,b,a}; }
void glBlendEquation(GLenum mode) { current->blendEquation=mode; }
void glBlendFuncSeparate(GLenum src,GLenum dst,GLenum srcA,GLenum dstA) {
    current->srcBlend=src; current->dstBlend=dst; current->srcAlpha=srcA; current->dstAlpha=dstA;
}
void glBlendFunc(GLenum src,GLenum dst) { glBlendFuncSeparate(src,dst,src,dst); }
void glPolygonOffset(GLfloat factor,GLfloat units) {
    current->offsetFactor=factor;
    current->offsetUnits=units;
}
void glHint(GLenum,GLenum) {}
void glFinish() {}
void glFlush() {}

void glActiveTexture(GLenum unit) {
    if (unit<GL_TEXTURE0 || unit>=GL_TEXTURE0+textureUnits) error(GL_INVALID_ENUM);
    else current->active=unit-GL_TEXTURE0;
}
void glClientActiveTexture(GLenum unit) {
    if (unit<GL_TEXTURE0 || unit>=GL_TEXTURE0+textureUnits) error(GL_INVALID_ENUM);
    else current->client=unit-GL_TEXTURE0;
}
void glGenTextures(GLsizei count,GLuint *out) {
    for (int i=0;i<count;++i) out[i]=current->shared->next++;
}
void glBindTexture(GLenum target,GLuint id) {
    if (target!=GL_TEXTURE_2D) { error(GL_INVALID_ENUM); return; }
    (void)current->shared->textures[id];
    current->units[current->active].binding=id;
}
GLboolean glIsTexture(GLuint id) { return id && current->shared->textures.count(id); }
void glDeleteTextures(GLsizei n,const GLuint *ids) {
    for (int i=0;i<n;++i) {
        if (!ids[i]) continue;
        current->shared->textures.erase(ids[i]);
        for (auto &unit:current->units) if (unit.binding==ids[i]) unit.binding=0;
    }
}
void glTexParameteri(GLenum target,GLenum name,GLint value) {
    if (target!=GL_TEXTURE_2D) { error(GL_INVALID_ENUM); return; }
    auto &texture=current->shared->textures[current->units[current->active].binding];
    switch (name) {
    case GL_TEXTURE_WRAP_S: texture.wrapS=value; break;
    case GL_TEXTURE_WRAP_T: texture.wrapT=value; break;
    case GL_TEXTURE_MIN_FILTER: texture.min=value; break;
    case GL_TEXTURE_MAG_FILTER: texture.mag=value; break;
    }
}
void glTexParameterx(GLenum target,GLenum name,GLfixed value) { glTexParameteri(target,name,value); }
void glTexEnvi(GLenum,GLenum name,GLint value) {
    if (name==GL_TEXTURE_ENV_MODE) current->units[current->active].mode=value;
}
void glTexEnvx(GLenum target,GLenum name,GLfixed value) { glTexEnvi(target,name,value); }
void glTexEnvfv(GLenum,GLenum name,const GLfloat *values) {
    if (name==GL_TEXTURE_ENV_COLOR) current->units[current->active].env=four(values);
}
void glPixelStorei(GLenum name,GLint value) {
    if (value!=1 && value!=2 && value!=4 && value!=8) { error(GL_INVALID_VALUE); return; }
    if (name==GL_UNPACK_ALIGNMENT) current->unpackAlign=value;
    else if (name==GL_PACK_ALIGNMENT) current->packAlign=value;
}
void glTexImage2D(GLenum target,GLint level,GLint internalFormat,GLsizei w,GLsizei h,GLint border,
                  GLenum format,GLenum type,const void *src) {
    if (target!=GL_TEXTURE_2D || !pixelSize(format,type) || !textureDimensions(w,h) || border || level<0) {
        error(GL_INVALID_VALUE);
        return;
    }
    try {
        auto &image=current->shared->textures[current->units[current->active].binding].levels[level];
        image.pixels.resize(size_t(w)*h);
        image.width=w;
        image.height=h;
        image.format=internalFormat;
        upload(image,0,0,w,h,format,type,src);
    } catch (const std::bad_alloc &) {
        error(GL_OUT_OF_MEMORY);
    }
}
void glTexSubImage2D(GLenum target,GLint level,GLint x,GLint y,GLsizei w,GLsizei h,
                     GLenum format,GLenum type,const void *src) {
    auto &levels=current->shared->textures[current->units[current->active].binding].levels;
    const auto it=levels.find(level);
    if (target!=GL_TEXTURE_2D || it==levels.end() || x<0 || y<0 || !textureDimensions(w,h) ||
        !pixelSize(format,type) || x>it->second.width-w || y>it->second.height-h) {
        error(GL_INVALID_VALUE);
        return;
    }
    upload(it->second,x,y,w,h,format,type,src);
}
void glCompressedTexImage2D(GLenum target,GLint level,GLenum format,GLsizei w,GLsizei h,
                            GLint border,GLsizei bytes,const void *data) {
    if (target!=GL_TEXTURE_2D ||
        (format!=GL_PALETTE8_RGB8_OES && format!=GL_PALETTE8_RGBA8_OES)) {
        error(GL_INVALID_ENUM);
        return;
    }
    // M3G uploads a 256-entry RGB/RGBA palette followed by tightly packed
    // one-byte indices. Expand once, outside the triangle and pixel loops.
    const unsigned channels=format==GL_PALETTE8_RGB8_OES ? 3 : 4;
    const size_t count=textureDimensions(w,h) ? size_t(w)*h : 0;
    if (level!=0 || border || w<=0 || h<=0 || !count || !data || bytes<0 ||
        size_t(bytes)!=256*channels+count) {
        error(GL_INVALID_VALUE);
        return;
    }
    try {
        Image image;
        image.width=w;image.height=h;
        image.format=channels==3 ? GL_RGB : GL_RGBA;
        image.pixels.resize(count);
        uint32_t palette[256];
        const auto *src=static_cast<const unsigned char*>(data);
        for (unsigned i=0;i<256;++i)
            palette[i]=decodePixel(src+i*channels,image.format,GL_UNSIGNED_BYTE);
        const auto *indices=src+256*channels;
        for (size_t i=0;i<count;++i) image.pixels[i]=palette[indices[i]];
        current->shared->textures[current->units[current->active].binding].levels[0]=std::move(image);
    } catch (const std::bad_alloc &) {
        error(GL_OUT_OF_MEMORY);
    }
}
void glCopyTexImage2D(GLenum target,GLint level,GLenum format,GLint x,GLint y,GLsizei w,GLsizei h,GLint border) {
    glTexImage2D(target,level,format,w,h,border,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    if (!current->surface || current->error!=GL_NO_ERROR) return;
    auto &image=current->shared->textures[current->units[current->active].binding].levels[level];
    const auto &src=*current->surface;
    for (int row=0;row<h;++row)
        for (int col=0;col<w;++col)
            if (x+col>=0 && x+col<src.width && y+row>=0 && y+row<src.height)
                image.pixels[size_t(row)*w+col]=src.color[size_t(y+row)*src.width+x+col];
}
void glReadPixels(GLint x,GLint y,GLsizei w,GLsizei h,GLenum format,GLenum type,void *dest) {
    const auto *s=current->surface;
    if (!s || !dest || x<0 || y<0 || !textureDimensions(w,h) || x>s->width-w || y>s->height-h ||
        type!=GL_UNSIGNED_BYTE || (format!=GL_RGBA && format!=GL_RGB)) {
        error(GL_INVALID_VALUE);
        return;
    }
    const size_t pixelBytes=format==GL_RGBA?4:3;
    const size_t align=current->packAlign, stride=(size_t(w)*pixelBytes+align-1)&~(align-1);
    for (int row=0;row<h;++row) {
        auto *out=static_cast<unsigned char*>(dest)+size_t(row)*stride;
        const auto *in=s->color.data()+size_t(y+row)*s->width+x;
        if (pixelBytes==4) std::memcpy(out,in,size_t(w)*4);
        else for (int col=0;col<w;++col) {
            out[3*col]=in[col];
            out[3*col+1]=in[col]>>8;
            out[3*col+2]=in[col]>>16;
        }
    }
}

void glMatrixMode(GLenum mode) { current->matrixMode=mode; }
void glLoadIdentity() { current->matrices().back()=identity(); }
void glLoadMatrixf(const GLfloat *values) { std::copy_n(values,16,current->matrices().back().begin()); }
void glMultMatrixf(const GLfloat *values) {
    Matrix matrix;
    std::copy_n(values,16,matrix.begin());
    auto &top=current->matrices().back();
    top=multiply(top,matrix);
}
void glPushMatrix() { auto &stack=current->matrices(); stack.push_back(stack.back()); }
void glPopMatrix() { auto &stack=current->matrices(); if (stack.size()>1) stack.pop_back(); }
void glTranslatef(GLfloat x,GLfloat y,GLfloat z) {
    Matrix matrix=identity();
    matrix[12]=x; matrix[13]=y; matrix[14]=z;
    glMultMatrixf(matrix.data());
}
void glScalef(GLfloat x,GLfloat y,GLfloat z) {
    Matrix matrix=identity();
    matrix[0]=x; matrix[5]=y; matrix[10]=z;
    glMultMatrixf(matrix.data());
}
void glOrthox(GLfixed l,GLfixed r,GLfixed b,GLfixed t,GLfixed n,GLfixed f) {
    if (l==r || b==t || n==f) return;
    const float left=fixedValue(l), right=fixedValue(r), bottom=fixedValue(b), top=fixedValue(t);
    const float nearValue=fixedValue(n),farValue=fixedValue(f);
    const Matrix matrix{{2/(right-left),0,0,0, 0,2/(top-bottom),0,0, 0,0,-2/(farValue-nearValue),0,
        -(right+left)/(right-left),-(top+bottom)/(top-bottom),-(farValue+nearValue)/(farValue-nearValue),1}};
    glMultMatrixf(matrix.data());
}
void glVertexPointer(GLint size,GLenum type,GLsizei stride,const void *address) {
    setArray(current->vertices,size,type,stride,address);
}
void glColorPointer(GLint size,GLenum type,GLsizei stride,const void *address) {
    setArray(current->colors,size,type,stride,address,true);
}
void glNormalPointer(GLenum type,GLsizei stride,const void *address) {
    setArray(current->normals,3,type,stride,address,true);
}
void glTexCoordPointer(GLint size,GLenum type,GLsizei stride,const void *address) {
    setArray(current->units[current->client].coords,size,type,stride,address);
}
void glDrawArrays(GLenum mode,GLint first,GLsizei count) { draw(mode,first,count,0,nullptr); }
void glDrawElements(GLenum mode,GLsizei count,GLenum type,const void *indices) {
    if (!indices || (type!=GL_UNSIGNED_SHORT && type!=GL_UNSIGNED_BYTE)) { error(GL_INVALID_VALUE); return; }
    draw(mode,0,count,type,indices);
}

void glLightModelf(GLenum name,GLfloat value) {
    if (name==GL_LIGHT_MODEL_TWO_SIDE) current->twoSided=value!=0;
}
void glLightModelfv(GLenum name,const GLfloat *value) {
    if (name==GL_LIGHT_MODEL_AMBIENT) current->lightAmbient=four(value);
    else glLightModelf(name,*value);
}
void glLightf(GLenum id,GLenum name,GLfloat value) {
    if (id<GL_LIGHT0 || id>=GL_LIGHT0+current->lights.size()) return;
    auto &light=current->lights[id-GL_LIGHT0];
    switch (name) {
    case GL_CONSTANT_ATTENUATION: light.constant=value; break;
    case GL_LINEAR_ATTENUATION: light.linear=value; break;
    case GL_QUADRATIC_ATTENUATION: light.quadratic=value; break;
    case GL_SPOT_CUTOFF: light.cutoff=value; break;
    case GL_SPOT_EXPONENT: light.exponent=value; break;
    }
}
void glLightfv(GLenum id,GLenum name,const GLfloat *value) {
    if (id<GL_LIGHT0 || id>=GL_LIGHT0+current->lights.size()) return;
    auto &light=current->lights[id-GL_LIGHT0];
    switch (name) {
    case GL_POSITION: light.position=transform(current->modelview.back(),four(value)); break;
    case GL_AMBIENT: light.ambient=four(value); break;
    case GL_DIFFUSE: light.diffuse=four(value); break;
    case GL_SPECULAR: light.specular=four(value); break;
    case GL_SPOT_DIRECTION:
        light.direction=transform(current->modelview.back(),{value[0],value[1],value[2],0}); break;
    default: glLightf(id,name,*value); break;
    }
}
void glMaterialf(GLenum,GLenum name,GLfloat value) {
    if (name==GL_SHININESS) current->shininess=value;
}
void glMaterialfv(GLenum face,GLenum name,const GLfloat *value) {
    switch (name) {
    case GL_AMBIENT_AND_DIFFUSE:
        current->materialAmbient=current->materialDiffuse=four(value); break;
    case GL_AMBIENT: current->materialAmbient=four(value); break;
    case GL_DIFFUSE: current->materialDiffuse=four(value); break;
    case GL_SPECULAR: current->materialSpecular=four(value); break;
    case GL_EMISSION: current->materialEmission=four(value); break;
    default: glMaterialf(face,name,*value); break;
    }
}
void glFogf(GLenum name,GLfloat value) {
    switch (name) {
    case GL_FOG_MODE: current->fogMode=GLenum(value); break;
    case GL_FOG_DENSITY: current->fogDensity=value; break;
    case GL_FOG_START: current->fogStart=value; break;
    case GL_FOG_END: current->fogEnd=value; break;
    }
}
void glFogxv(GLenum name,const GLfixed *value) {
    if (name==GL_FOG_COLOR)
        current->fogColor={fixedValue(value[0]),fixedValue(value[1]),fixedValue(value[2]),fixedValue(value[3])};
    else glFogf(name,name==GL_FOG_MODE ? float(*value) : fixedValue(*value));
}

} // extern "C"
