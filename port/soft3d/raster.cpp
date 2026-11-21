#include "renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace soft3d {

Context *current=nullptr;

void error(GLenum code) {
    if (current && current->error==GL_NO_ERROR) current->error=code;
}

Matrix identity() {
    return {{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
}

Matrix multiply(const Matrix &a, const Matrix &b) {
    Matrix result{};
    for (int col=0;col<4;++col)
        for (int row=0;row<4;++row)
            for (int k=0;k<4;++k) result[col*4+row]+=a[k*4+row]*b[col*4+k];
    return result;
}

Vec transform(const Matrix &m, Vec v) {
    return {
        m[0]*v.x+m[4]*v.y+m[8]*v.z+m[12]*v.w,
        m[1]*v.x+m[5]*v.y+m[9]*v.z+m[13]*v.w,
        m[2]*v.x+m[6]*v.y+m[10]*v.z+m[14]*v.w,
        m[3]*v.x+m[7]*v.y+m[11]*v.z+m[15]*v.w
    };
}

float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec normalized(Vec value) {
    float length=std::sqrt(dot(value,value));
    return length>0 ? value*(1.0f/length) : value;
}

float clamp(float v) { return !(v>0) ? 0 : std::min(v,1.0f); }
uint32_t pack(Vec v) {
    return uint32_t(clamp(v.x)*255+0.5f) |
           uint32_t(clamp(v.y)*255+0.5f)<<8 |
           uint32_t(clamp(v.z)*255+0.5f)<<16 |
           uint32_t(clamp(v.w)*255+0.5f)<<24;
}
Vec unpack(uint32_t v) {
    const float scale=1.0f/255;
    return {(v&255)*scale,((v>>8)&255)*scale,((v>>16)&255)*scale,(v>>24)*scale};
}

std::vector<Matrix>& Context::matrices() {
    if (matrixMode==GL_PROJECTION) return projection;
    if (matrixMode==GL_TEXTURE) return units[active].matrices;
    return modelview;
}

Rect clip(const Context &context, Rect rect) {
    int x0=std::max(rect.x,0), y0=std::max(rect.y,0);
    int64_t x1=std::min<int64_t>(int64_t(rect.x)+rect.w,context.surface->width);
    int64_t y1=std::min<int64_t>(int64_t(rect.y)+rect.h,context.surface->height);
    if (context.scissorEnabled) {
        x0=std::max(x0,context.scissor.x);
        y0=std::max(y0,context.scissor.y);
        x1=std::min(x1,int64_t(context.scissor.x)+context.scissor.w);
        y1=std::min(y1,int64_t(context.scissor.y)+context.scissor.h);
    }
    return {x0,y0,int(std::max<int64_t>(x1-x0,0)),int(std::max<int64_t>(y1-y0,0))};
}

bool compare(GLenum mode, float value, float reference) {
    switch (mode) {
    case GL_NEVER: return false;
    case GL_LESS: return value<reference;
    case GL_EQUAL: return value==reference;
    case GL_LEQUAL: return value<=reference;
    case GL_GREATER: return value>reference;
    case GL_NOTEQUAL: return value!=reference;
    case GL_GEQUAL: return value>=reference;
    default: return true;
    }
}

static size_t typeSize(GLenum type) {
    switch (type) {
    case GL_BYTE: case GL_UNSIGNED_BYTE: return 1;
    case GL_SHORT: case GL_UNSIGNED_SHORT: return 2;
    case GL_FLOAT: case GL_FIXED: return 4;
    default: return 0;
    }
}

void setArray(Array &array, int size, GLenum type, GLsizei stride,
              const void *address, bool normalize, GLuint buffer) {
    if (size<1 || size>4 || stride<0 || !typeSize(type)) {
        error(GL_INVALID_VALUE);
        return;
    }
    array.size=size;
    array.type=type;
    array.stride=stride ? size_t(stride) : typeSize(type)*size;
    array.address=address;
    array.normalize=normalize;
    array.buffer=buffer;
}

template<class T> static T load(const unsigned char *address) {
    T value;
    std::memcpy(&value,address,sizeof(value));
    return value;
}

static float element(GLenum type, bool normalize, const unsigned char *p) {
    switch (type) {
    case GL_FLOAT: return load<float>(p);
    case GL_FIXED: return load<int32_t>(p)*(1.f/65536);
    case GL_SHORT: return normalize ? std::max(-1.f,load<int16_t>(p)*(1.f/32767)) : load<int16_t>(p);
    case GL_UNSIGNED_SHORT: return normalize ? load<uint16_t>(p)*(1.f/65535) : load<uint16_t>(p);
    case GL_BYTE: return normalize ? std::max(-1.f,load<int8_t>(p)*(1.f/127)) : load<int8_t>(p);
    default: return normalize ? *p*(1.f/255) : *p;
    }
}

static Vec arrayValue(const Context &c, const Array &array, unsigned index) {
    if (!array.enabled) return array.value;
    const size_t size=typeSize(array.type);
    const auto *base=static_cast<const unsigned char*>(array.address);
    if (!array.stride || index>SIZE_MAX/array.stride) return array.value;
    const size_t offset=size_t(index)*array.stride;
    if (array.buffer) {
        auto it=c.shared->buffers.find(array.buffer);
        if (it==c.shared->buffers.end()) return array.value;
        const size_t pointer=reinterpret_cast<uintptr_t>(base);
        const auto &bytes=it->second;
        if (pointer>bytes.size() || offset>bytes.size()-pointer ||
            size*array.size>bytes.size()-pointer-offset) return array.value;
        base=bytes.data()+pointer;
    }
    if (!base) return array.value;
    base+=offset;
    float result[4]={0,0,0,1};
    for (int n=0;n<array.size;++n) result[n]=element(array.type,array.normalize,base+n*size);
    return {result[0],result[1],result[2],result[3]};
}

struct Vertex {
    Vec pos, color, uv, normal, extra;
};
static Vertex interpolate(const Vertex &a, const Vertex &b, float t) {
    return {
        a.pos+(b.pos-a.pos)*t, a.color+(b.color-a.color)*t,
        a.uv+(b.uv-a.uv)*t, a.normal+(b.normal-a.normal)*t,
        a.extra+(b.extra-a.extra)*t
    };
}

struct Sampler {
    const Image *image=nullptr;
    const Texture *texture=nullptr;
    GLenum s=GL_REPEAT, t=GL_REPEAT, mode=GL_MODULATE;
    bool linear=false;
    Vec env{0,0,0,0};
};

struct Pipeline {
    Context &c;
    const Program *program=nullptr;
    ShaderType type=fixed;
    Matrix mvp;
    Matrix normalMatrix;
    std::array<Sampler,textureUnits> samplers;
    Rect bounds;

    explicit Pipeline(Context &context):
        c(context),mvp(multiply(c.projection.back(),c.modelview.back())),
        normalMatrix(identity()),bounds(clip(c,c.viewport)) {
        auto it=c.shared->programs.find(c.program);
        if (it!=c.shared->programs.end() && it->second.linked) {
            program=&it->second;
            type=program->shader.type;
        }
        if (type==fixed && c.lighting) {
            const Matrix &m=c.modelview.back();
            const Vec x{m[0],m[1],m[2],0}, y{m[4],m[5],m[6],0}, z{m[8],m[9],m[10],0};
            const Vec crossYZ{y.y*z.z-y.z*z.y,y.z*z.x-y.x*z.z,y.x*z.y-y.y*z.x,0};
            const Vec crossZX{z.y*x.z-z.z*x.y,z.z*x.x-z.x*x.z,z.x*x.y-z.y*x.x,0};
            const Vec crossXY{x.y*y.z-x.z*y.y,x.z*y.x-x.x*y.z,x.x*y.y-x.y*y.x,0};
            const float det=dot(x,crossYZ);
            if (std::abs(det)>1e-20f) {
                const Vec a=crossYZ*(1/det), b=crossZX*(1/det), d=crossXY*(1/det);
                normalMatrix={{a.x,a.y,a.z,0,b.x,b.y,b.z,0,d.x,d.y,d.z,0,0,0,0,1}};
            }
        }
        for (int i=0;i<textureUnits;++i) {
            if (type==fixed && !c.units[i].enabled) continue;
            auto texture=c.shared->textures.find(c.units[i].binding);
            if (texture==c.shared->textures.end()) continue;
            auto image=texture->second.levels.find(0);
            if (image==texture->second.levels.end() || image->second.pixels.empty()) continue;
            auto &sampler=samplers[i];
            sampler.image=&image->second;
            sampler.texture=&texture->second;
            sampler.s=texture->second.wrapS;
            sampler.t=texture->second.wrapT;
            sampler.mode=c.units[i].mode;
            sampler.env=c.units[i].env;
            sampler.linear=texture->second.mag==GL_LINEAR;
        }
    }

    float uniform(Variable name, int index=0) const { return program->uniforms[name][index]; }
    const Sampler& sampler(Variable name) const {
        const int unit=int(uniform(name));
        return samplers[unit>=0 && unit<textureUnits ? unit : 0];
    }
};

static Vec litColor(const Pipeline &p, Vec eye, Vec normal, Vec vertexColor) {
    const Context &c=p.c;
    normal.w=0;
    normal=transform(p.normalMatrix,normal);
    if (c.normalize) normal=normalized(normal);
    const Vec ambient=c.colorMaterial ? vertexColor : c.materialAmbient;
    const Vec diffuse=c.colorMaterial ? vertexColor : c.materialDiffuse;
    Vec result=c.materialEmission+ambient*c.lightAmbient;
    for (const Light &light:c.lights) {
        if (!light.enabled) continue;
        const Vec delta=light.position-eye;
        const Vec direction=normalized(light.position.w==0 ? light.position : delta);
        const float lambda=std::max(dot(normal,direction),0.f);
        float factor=1;
        if (light.position.w!=0) {
            const float d2=dot(delta,delta);
            const float attenuation=light.constant+light.linear*std::sqrt(d2)+light.quadratic*d2;
            factor=attenuation>0 ? 1/attenuation : 1;
            if (light.cutoff!=180) {
                const float cone=-dot(direction,normalized(light.direction));
                if (cone<std::cos(light.cutoff*0.01745329252f)) factor=0;
                else factor*=std::pow(std::max(cone,0.f),light.exponent);
            }
        }
        Vec contribution=ambient*light.ambient+(diffuse*light.diffuse)*lambda;
        if (lambda>0 && (c.materialSpecular.x || c.materialSpecular.y || c.materialSpecular.z)) {
            const Vec half=normalized(direction+Vec{0,0,1,0});
            const float specular=std::pow(std::max(dot(normal,half),0.f),c.shininess);
            contribution=contribution+(c.materialSpecular*light.specular)*specular;
        }
        result=result+contribution*factor;
    }
    return {clamp(result.x),clamp(result.y),clamp(result.z),diffuse.w};
}

static Vertex vertex(const Pipeline &p,unsigned index) {
    const Context &c=p.c;
    Vertex v{};
    if (p.type==fixed) {
        const Vec pos=arrayValue(c,c.vertices,index);
        v.pos=transform(p.mvp,pos);
        v.color=c.colors.enabled ? arrayValue(c,c.colors,index) : c.currentColor;
        if (c.lighting || c.fog) {
            const Vec eye=transform(c.modelview.back(),pos);
            v.extra.x=std::abs(eye.z);
            if (c.lighting) {
                const Vec n=arrayValue(c,c.normals,index);
                if (c.twoSided) v.normal=litColor(p,eye,n*-1.f,v.color);
                v.color=litColor(p,eye,n,v.color);
            }
        }
        if (p.samplers[0].image) {
            const Vec st=transform(c.units[0].matrices.back(),arrayValue(c,c.units[0].coords,index));
            const float w=st.w ? st.w : 1;
            v.uv.x=st.x/w;
            v.uv.y=st.y/w;
        }
        if (p.samplers[1].image) {
            const Vec st=transform(c.units[1].matrices.back(),arrayValue(c,c.units[1].coords,index));
            const float w=st.w ? st.w : 1;
            v.uv.z=st.x/w;
            v.uv.w=st.y/w;
        }
        return v;
    }
    const Vec pos=arrayValue(c,c.attributes[position],index);
    if (p.type==background) {
        v.pos=pos;
        v.uv=arrayValue(c,c.attributes[texcoord],index);
        return v;
    }
    const Vec color=arrayValue(c,c.attributes[colorData],index);
    if (p.type==textured || p.type==sprite) {
        const float offset=p.program->shader.filtering ? 0.5f : 0;
        const float w=std::max(p.uniform(texSize),1.f), h=std::max(p.uniform(texSize,1),1.f);
        v.uv={(color.x+offset)/w,(color.y+offset)/h,0,0};
    }
    if (p.type==sprite) {
        v.pos=pos;
        v.extra.z=p.uniform(isTransparency);
        return v;
    }
    v.pos=transform(p.program->uniforms[matrix],pos);
    v.color={color.x,color.y,color.z,1};
    const Vec norm=arrayValue(c,c.attributes[normal],index);
    const Matrix &m=p.program->uniforms[normalMatrix];
    v.normal={m[0]*norm.x+m[3]*norm.y+m[6]*norm.z,
              m[1]*norm.x+m[4]*norm.y+m[7]*norm.z,
              m[2]*norm.x+m[5]*norm.y+m[8]*norm.z,0};
    const Vec mat=arrayValue(c,c.attributes[material],index);
    v.extra={mat.x>0.5f ? p.uniform(ambientIntensity) : -1.0f,mat.y,mat.z,0};
    return v;
}

static float wrapCoord(float value, GLenum mode) {
    if (!std::isfinite(value)) return 0;
    if (mode==GL_REPEAT) return value-std::floor(value);
    if (mode==GL_MIRRORED_REPEAT) {
        value-=2*std::floor(value*0.5f);
        return value<=1 ? value : 2-value;
    }
    return clamp(value);
}

static int wrapTexel(int index, int size, GLenum mode) {
    if (mode==GL_REPEAT) {
        if (index<0) return size-1;
        if (index>=size) return 0;
        return index;
    }
    return std::max(0,std::min(index,size-1));
}

static Vec sample(const Sampler &s,float u,float v) {
    if (!s.image) return {0,0,0,1};
    const Image &image=*s.image;
    const float x=wrapCoord(u,s.s)*image.width, y=wrapCoord(v,s.t)*image.height;
    if (!s.linear) {
        const int ix=std::min(int(x),image.width-1), iy=std::min(int(y),image.height-1);
        return unpack(image.pixels[size_t(iy)*image.width+ix]);
    }
    const int fromX=int(std::floor(x-0.5f)), fromY=int(std::floor(y-0.5f));
    const int x0=wrapTexel(fromX,image.width,s.s), x1=wrapTexel(fromX+1,image.width,s.s);
    const int y0=wrapTexel(fromY,image.height,s.t), y1=wrapTexel(fromY+1,image.height,s.t);
    const float fx=x-0.5f-fromX, fy=y-0.5f-fromY;
    const auto pixel=[&](int xx,int yy) { return unpack(image.pixels[size_t(yy)*image.width+xx]); };
    const Vec top=pixel(x0,y0)*(1-fx)+pixel(x1,y0)*fx;
    const Vec bottom=pixel(x0,y1)*(1-fx)+pixel(x1,y1)*fx;
    return top*(1-fy)+bottom*fy;
}

static Vec textureCombine(const Sampler &s, Vec color, float u, float v) {
    if (!s.image) return color;
    const Vec texel=sample(s,u,v);
    const GLenum format=s.image->format;
    const bool alpha=format==GL_RGBA || format==GL_LUMINANCE_ALPHA || format==GL_ALPHA;
    if (format==GL_ALPHA) {
        if (s.mode==GL_REPLACE) color.w=texel.w;
        else if (s.mode!=GL_DECAL) color.w*=texel.w;
        return color;
    }
    switch (s.mode) {
    case GL_REPLACE:
        return {texel.x,texel.y,texel.z,alpha ? texel.w : color.w};
    case GL_DECAL:
        if (!alpha) return {texel.x,texel.y,texel.z,color.w};
        return {color.x*(1-texel.w)+texel.x*texel.w,
                color.y*(1-texel.w)+texel.y*texel.w,
                color.z*(1-texel.w)+texel.z*texel.w,color.w};
    case GL_ADD:
        return {clamp(color.x+texel.x),clamp(color.y+texel.y),clamp(color.z+texel.z),color.w*texel.w};
    case GL_BLEND:
        return {color.x*(1-texel.x)+s.env.x*texel.x,
                color.y*(1-texel.y)+s.env.y*texel.y,
                color.z*(1-texel.z)+s.env.z*texel.z,color.w*texel.w};
    default:
        return color*texel;
    }
}

static bool shade(const Pipeline &p,const Vertex &v,Vec &color,
                  const std::array<Sampler,textureUnits> *triangleSamplers=nullptr) {
    const Context &c=p.c;
    if (p.type==fixed) {
        const auto &samplers=triangleSamplers ? *triangleSamplers : p.samplers;
        color=textureCombine(samplers[0],v.color,v.uv.x,v.uv.y);
        color=textureCombine(samplers[1],color,v.uv.z,v.uv.w);
        if (c.alphaTest && !compare(c.alphaFunc,color.w,c.alphaRef)) return false;
        if (c.fog) {
            float factor;
            const float distance=v.extra.x;
            if (c.fogMode==GL_LINEAR) {
                factor=clamp((c.fogEnd-distance)/(c.fogEnd-c.fogStart));
            } else {
                float density=c.fogDensity*distance;
                if (c.fogMode==GL_EXP2) density*=density;
                factor=clamp(std::exp(-density));
            }
            color={color.x*factor+c.fogColor.x*(1-factor),color.y*factor+c.fogColor.y*(1-factor),
                   color.z*factor+c.fogColor.z*(1-factor),color.w};
        }
        return true;
    }
    if (p.type==background) {
        color=sample(p.sampler(sampler),v.uv.x,v.uv.y);
        return true;
    }
    color=p.type==colored ? v.color : sample(p.sampler(textureUnit),v.uv.x,v.uv.y);
    if (v.extra.z>0.5f && color.w<0.5f && p.type!=colored) return false;
    if (p.type!=sprite && v.extra.x>-0.5f) {
        const Vec dir{p.uniform(lightDir),p.uniform(lightDir,1),p.uniform(lightDir,2),0};
        float intensity=std::min(v.extra.x+p.uniform(directionalIntensity)*
                                 std::max(dot(normalized(v.normal),dir),0.f),1.f);
        if (p.uniform(toonThreshold)>-0.5f)
            intensity=intensity<p.uniform(toonThreshold) ? p.uniform(toonLow) : p.uniform(toonHigh);
        color=color*intensity;
        if (p.uniform(sphereSize)>0 && p.uniform(sphereSize,1)>0 && v.extra.y>0.5f) {
            color=color+sample(p.sampler(sphereUnit),(v.normal.x/128+32)/p.uniform(sphereSize),
                               (v.normal.y/128+32)/p.uniform(sphereSize,1));
        }
    }
    color.w=1;
    return true;
}

static Vec blendFactor(GLenum mode, Vec src, Vec dst, Vec constant) {
    const Vec ones{1,1,1,1};
    switch (mode) {
    case GL_ZERO: return {0,0,0,0};
    case GL_SRC_COLOR: return src;
    case GL_ONE_MINUS_SRC_COLOR: return ones-src;
    case GL_DST_COLOR: return dst;
    case GL_ONE_MINUS_DST_COLOR: return ones-dst;
    case GL_SRC_ALPHA: return ones*src.w;
    case GL_ONE_MINUS_SRC_ALPHA: return ones*(1-src.w);
    case GL_DST_ALPHA: return ones*dst.w;
    case GL_ONE_MINUS_DST_ALPHA: return ones*(1-dst.w);
    case GL_CONSTANT_COLOR: return constant;
    case GL_ONE_MINUS_CONSTANT_COLOR: return ones-constant;
    case GL_CONSTANT_ALPHA: return ones*constant.w;
    case GL_ONE_MINUS_CONSTANT_ALPHA: return ones*(1-constant.w);
    case GL_SRC_ALPHA_SATURATE: {
        const float v=std::min(src.w,1-dst.w);
        return {v,v,v,1};
    }
    default: return ones;
    }
}

static Vec blendedColor(const Context &c,Vec src,Vec dst) {
    Vec srcPart=src*blendFactor(c.srcBlend,src,dst,c.blendColor);
    Vec dstPart=dst*blendFactor(c.dstBlend,src,dst,c.blendColor);
    srcPart.w=src.w*blendFactor(c.srcAlpha,src,dst,c.blendColor).w;
    dstPart.w=dst.w*blendFactor(c.dstAlpha,src,dst,c.blendColor).w;
    if (c.blendEquation==GL_FUNC_REVERSE_SUBTRACT) return dstPart-srcPart;
    if (c.blendEquation==GL_FUNC_SUBTRACT) return srcPart-dstPart;
    return srcPart+dstPart;
}

static void storePacked(const Context &c,size_t offset,float depth,uint32_t color) {
    uint32_t &pixel=c.surface->color[offset];
    pixel=(pixel&~c.colorMask)|(color&c.colorMask);
    if (c.depthEnabled && c.depthWrite) c.surface->depth[offset]=depth;
}

static void store(const Context &c,size_t offset,float depth,Vec color) {
    if (c.blend) color=blendedColor(c,color,unpack(c.surface->color[offset]));
    storePacked(c,offset,depth,pack(color));
}

static bool usesDestinationAlpha(GLenum factor) {
    return factor==GL_DST_ALPHA || factor==GL_ONE_MINUS_DST_ALPHA ||
           factor==GL_SRC_ALPHA_SATURATE;
}

static bool culled(const Context &c,bool counterClockwise) {
    const bool front=counterClockwise==(c.front==GL_CCW);
    return c.cull && (c.face==GL_FRONT_AND_BACK || front==(c.face==GL_FRONT));
}

/* Micro3D's backdrop program draws a one-to-one, axis-aligned copy. */
static bool copyBackdrop(const Pipeline &p,GLenum mode,GLint first,GLsizei count) {
    if (p.type!=background || mode!=GL_TRIANGLE_STRIP || count!=4 ||
        p.c.depthEnabled || p.c.colorMask!=0xffffffffu) return false;
    const auto *image=p.sampler(sampler).image;
    const Rect &viewport=p.c.viewport;
    if (!image || image->width!=viewport.w || image->height!=viewport.h) return false;
    for (int i=0;i<4;++i) {
        const Vertex v=vertex(p,unsigned(first)+i);
        const float u=i%2, t=i/2;
        if (v.pos.x!=2*u-1 || v.pos.y!=2*t-1 || v.pos.w!=1 ||
            std::abs(v.pos.z)>1 || v.uv.x!=u || v.uv.y!=t) return false;
    }
    // The two triangles in this strip are both counterclockwise.
    if (culled(p.c,true)) return true;
    const Rect &r=p.bounds;
    const bool alphaOverlay=p.c.blend && p.c.blendEquation==GL_FUNC_ADD &&
        p.c.srcBlend==GL_SRC_ALPHA && p.c.dstBlend==GL_ONE_MINUS_SRC_ALPHA &&
        p.c.srcAlpha==GL_SRC_ALPHA && p.c.dstAlpha==GL_ONE_MINUS_SRC_ALPHA;
    for (int y=r.y;y<r.y+r.h;++y) {
        const size_t offset=size_t(y)*p.c.surface->width+r.x;
        auto *dst=p.c.surface->color.data()+offset;
        const auto *src=image->pixels.data()+size_t(y-viewport.y)*image->width+r.x-viewport.x;
        if (!p.c.blend) {
            std::memcpy(dst,src,size_t(r.w)*4);
        } else {
            for (int x=0;x<r.w;++x) {
                if (alphaOverlay) {
                    const unsigned alpha=src[x]>>24;
                    if (alpha==255) { dst[x]=src[x]; continue; }
                    if (!alpha) continue;
                }
                store(p.c,offset+x,0,unpack(src[x]));
            }
        }
    }
    return true;
}

struct Projected {
    Vertex value;
    int x, y;
    float invW, depth;
};

static Projected project(const Pipeline &p,const Vertex &v) {
    const float invW=1/v.pos.w;
    const Rect &r=p.c.viewport;
    const float x=r.x+(v.pos.x*invW*0.5f+0.5f)*r.w;
    const float y=r.y+(v.pos.y*invW*0.5f+0.5f)*r.h;
    return {v,int(std::floor(x*16+0.5f)),int(std::floor(y*16+0.5f)),invW,
            p.c.depthNear+(v.pos.z*invW*0.5f+0.5f)*(p.c.depthFar-p.c.depthNear)};
}
static int64_t edge(const Projected &a,const Projected &b,int x,int y) {
    return int64_t(b.x-a.x)*(y-a.y)-int64_t(b.y-a.y)*(x-a.x);
}
static bool topLeft(const Projected &a,const Projected &b) {
    return b.y>a.y || (b.y==a.y && b.x<a.x);
}

static void minify(Sampler &s,const Projected &a,const Projected &b,const Projected &c,int unit) {
    if (!s.image) return;
    const int u=unit*2, v=u+1;
    const auto ratio=[&](const Projected &from,const Projected &to) {
        const float pixels=std::max(std::abs(from.x-to.x),std::abs(from.y-to.y))*(1.f/16);
        if (pixels<1e-6f) return 0.f;
        return std::max(std::abs(from.value.uv[u]-to.value.uv[u])*s.image->width,
                        std::abs(from.value.uv[v]-to.value.uv[v])*s.image->height)/pixels;
    };
    const float footprint=std::max({ratio(a,b),ratio(b,c),ratio(c,a)});
    if (!(footprint>1)) return;
    const GLenum filter=s.texture->min;
    s.linear=filter==GL_LINEAR || filter==GL_LINEAR_MIPMAP_NEAREST || filter==GL_LINEAR_MIPMAP_LINEAR;
    if (filter==GL_LINEAR || filter==GL_NEAREST || s.texture->levels.size()<2) return;
    const float lod=std::log2(footprint);
    int level=int(std::min(lod+0.5f,12.f));
    for (;level>0;--level) {
        auto it=s.texture->levels.find(level);
        if (it!=s.texture->levels.end() && !it->second.pixels.empty()) {
            s.image=&it->second;
            return;
        }
    }
}

struct PackedTexture {
    const Image *image;
    bool colorKey;
};

static PackedTexture packedMicro3DTexture(const Pipeline &p,const Vertex &a,
                                          const Vertex &b,const Vertex &c) {
    if (p.type!=textured || p.c.blend || p.c.colorMask!=0xffffffffu ||
        a.extra.x!=-1.f || b.extra.x!=-1.f || c.extra.x!=-1.f) {
        return {nullptr,false};
    }
    const Sampler &s=p.sampler(textureUnit);
    if (!s.image || s.linear || s.s!=GL_CLAMP_TO_EDGE || s.t!=GL_CLAMP_TO_EDGE) {
        return {nullptr,false};
    }
    /* Use the packed path only when interpolation cannot change the key test. */
    const bool colorKey=a.extra.z>=1.f && b.extra.z>=1.f && c.extra.z>=1.f;
    const bool opaque=a.extra.z<=0.f && b.extra.z<=0.f && c.extra.z<=0.f;
    return {colorKey || opaque ? s.image : nullptr,colorKey};
}

static uint32_t packedNearestPixel(const Image &image,float u,float v) {
    const int x=std::min(int(wrapCoord(u,GL_CLAMP_TO_EDGE)*image.width),image.width-1);
    const int y=std::min(int(wrapCoord(v,GL_CLAMP_TO_EDGE)*image.height),image.height-1);
    return image.pixels[size_t(y)*image.width+x];
}

static bool vertexColorOnly(const Pipeline &p) {
    return p.type==fixed && !p.samplers[0].image && !p.samplers[1].image &&
           !p.c.fog && !p.c.blend && !p.c.alphaTest && p.c.colorMask==0xffffffffu;
}

template<class Edge,bool ColorOnly=false>
static void rasterTriangle(const Pipeline &p,const Projected &a,const Projected &b,
                           const Projected &c,const Rect &r,int64_t area,float offset) {
    const float invArea=1.f/float(area);
    const int biasA=topLeft(b,c)?0:-1, biasB=topLeft(c,a)?0:-1, biasC=topLeft(a,b)?0:-1;
    const Edge dxA=Edge(b.y-c.y)*16, dxB=Edge(c.y-a.y)*16, dxC=Edge(a.y-b.y)*16;
    const bool sameW=a.invW==b.invW && a.invW==c.invW;
    const bool sameColor=a.value.color==b.value.color && a.value.color==c.value.color;
    const bool needNormal=p.type==colored || p.type==textured;
    const bool needUv=p.type==textured || p.type==background || p.type==sprite ||
                      (p.type==fixed && (p.samplers[0].image || p.samplers[1].image));
    const bool flatMicro3D=!ColorOnly && p.type==colored && sameColor &&
                           a.value.extra.x==-1.f && b.value.extra.x==-1.f && c.value.extra.x==-1.f;
    const Vec flatColor{a.value.color.x,a.value.color.y,a.value.color.z,1.f};
    const bool useBlendTable=flatMicro3D && p.c.blend && area>=4096*512 &&
                             int64_t(r.w)*r.h>=4096 &&
                             !usesDestinationAlpha(p.c.srcBlend) && !usesDestinationAlpha(p.c.dstBlend);
    std::array<uint32_t,256> blendTable;
    if (useBlendTable) {
        // With a constant source and independent destination channels, use the
        // same rounding as store() for each of the 256 possible channel values.
        for (uint32_t i=0;i<blendTable.size();++i) {
            const Vec dst=unpack(i*0x01010101u);
            blendTable[i]=pack(blendedColor(p.c,flatColor,dst));
        }
    }
    const bool solid=sameColor && (ColorOnly || vertexColorOnly(p));
    const uint32_t solidPixel=pack(a.value.color);
    const PackedTexture packed=ColorOnly ? PackedTexture{nullptr,false} :
                               packedMicro3DTexture(p,a.value,b.value,c.value);
    auto triangleSamplers=p.samplers;
    if (!ColorOnly && p.type==fixed && needUv) {
        minify(triangleSamplers[0],a,b,c,0);
        minify(triangleSamplers[1],a,b,c,1);
    }
    for (int y=r.y;y<r.y+r.h;++y) {
        const int px=r.x*16+8, py=y*16+8;
        Edge ea=Edge(edge(b,c,px,py)), eb=Edge(edge(c,a,px,py)), ec=Edge(edge(a,b,px,py));
        size_t index=size_t(y)*p.c.surface->width+r.x;
        for (int x=r.x;x<r.x+r.w;++x,++index,ea+=dxA,eb+=dxB,ec+=dxC) {
            if (((ea+biasA) | (eb+biasB) | (ec+biasC))<0) continue;
            float wa=float(ea)*invArea, wb=float(eb)*invArea, wc=float(ec)*invArea;
            const float depth=clamp(wa*a.depth+wb*b.depth+wc*c.depth+offset);
            if (p.c.depthEnabled && !compare(p.c.depthFunc,depth,p.c.surface->depth[index])) continue;
            if (solid) {
                p.c.surface->color[index]=solidPixel;
                if (p.c.depthEnabled && p.c.depthWrite) p.c.surface->depth[index]=depth;
                continue;
            }
            if (flatMicro3D) {
                if (useBlendTable) {
                    const uint32_t dst=p.c.surface->color[index];
                    const uint32_t result=(blendTable[dst&255u]&0xffu) |
                                          (blendTable[(dst>>8)&255u]&0xff00u) |
                                          (blendTable[(dst>>16)&255u]&0xff0000u) |
                                          (blendTable[dst>>24]&0xff000000u);
                    storePacked(p.c,index,depth,result);
                } else {
                    store(p.c,index,depth,flatColor);
                }
                continue;
            }
            if (!sameW) {
                wa*=a.invW; wb*=b.invW; wc*=c.invW;
                const float scale=1/(wa+wb+wc);
                wa*=scale; wb*=scale; wc*=scale;
            }
            if (ColorOnly) {
                const Vec color=a.value.color*wa+b.value.color*wb+c.value.color*wc;
                p.c.surface->color[index]=pack(color);
                if (p.c.depthEnabled && p.c.depthWrite) p.c.surface->depth[index]=depth;
                continue;
            }
            if (packed.image) {
                const float u=a.value.uv.x*wa+b.value.uv.x*wb+c.value.uv.x*wc;
                const float v=a.value.uv.y*wa+b.value.uv.y*wb+c.value.uv.y*wc;
                const uint32_t texel=packedNearestPixel(*packed.image,u,v);
                if (!packed.colorKey || texel>=0x80000000u) {
                    p.c.surface->color[index]=texel|0xff000000u;
                    if (p.c.depthEnabled && p.c.depthWrite) p.c.surface->depth[index]=depth;
                }
                continue;
            }
            Vertex f{};
            f.color=sameColor ? a.value.color : a.value.color*wa+b.value.color*wb+c.value.color*wc;
            if (needUv) f.uv=a.value.uv*wa+b.value.uv*wb+c.value.uv*wc;
            if (needNormal) f.normal=a.value.normal*wa+b.value.normal*wb+c.value.normal*wc;
            if (p.type!=fixed || p.c.fog) f.extra=a.value.extra*wa+b.value.extra*wb+c.value.extra*wc;
            Vec out;
            if (shade(p,f,out,&triangleSamplers)) store(p.c,index,depth,out);
        }
    }
}

static void triangle(const Pipeline &p,Vertex va,Vertex vb,Vertex vc) {
    if (va.pos.w<1e-8f || vb.pos.w<1e-8f || vc.pos.w<1e-8f) return;
    Projected a=project(p,va),b=project(p,vb),c=project(p,vc);
    int64_t area=edge(a,b,c.x,c.y);
    if (!area) return;
    const bool front=(area>0)==(p.c.front==GL_CCW);
    if (culled(p.c,area>0)) return;
    if (p.type==fixed) {
        if (p.c.lighting && p.c.twoSided && !front) {
            a.value.color=a.value.normal;
            b.value.color=b.value.normal;
            c.value.color=c.value.normal;
        }
        if (p.c.shade==GL_FLAT) a.value.color=b.value.color=c.value.color;
    }
    if (area<0) {
        std::swap(b,c);
        area=-area;
    }
    const Rect &r=p.bounds;
    const int minX=std::min({a.x,b.x,c.x}), maxX=std::max({a.x,b.x,c.x});
    const int minY=std::min({a.y,b.y,c.y}), maxY=std::max({a.y,b.y,c.y});
    const int x0=std::max(r.x,minX>>4), x1=std::min(r.x+r.w,(maxX+15)>>4);
    const int y0=std::max(r.y,minY>>4), y1=std::min(r.y+r.h,(maxY+15)>>4);
    if (x0>=x1 || y0>=y1) return;
    const float invArea=1.f/float(area);
    float offset=0;
    if (p.c.offset) {
        const int64_t dxA=int64_t(b.y-c.y)*16, dxB=int64_t(c.y-a.y)*16, dxC=int64_t(a.y-b.y)*16;
        const float dzdx=(dxA*a.depth+dxB*b.depth+dxC*c.depth)*invArea;
        const float dzdy=((c.x-b.x)*a.depth+(a.x-c.x)*b.depth+(b.x-a.x)*c.depth)*16*invArea;
        offset=p.c.offsetFactor*std::max(std::abs(dzdx),std::abs(dzdy))+p.c.offsetUnits/65536.f;
    }
    const Rect bounds{x0,y0,x1-x0,y1-y0};
    // The edge equation is the difference of two products in 1/16-pixel units.
    // Leave room for sample centers and the final horizontal increment.
    const int edgeLimit=30000-32;
    const bool narrowEdges=int64_t(maxX)-minX<=edgeLimit && int64_t(maxY)-minY<=edgeLimit;
    if (narrowEdges && vertexColorOnly(p)) {
        rasterTriangle<int32_t,true>(p,a,b,c,bounds,area,offset);
    } else if (narrowEdges) {
        rasterTriangle<int32_t>(p,a,b,c,bounds,area,offset);
    } else {
        rasterTriangle<int64_t>(p,a,b,c,bounds,area,offset);
    }
}

static float plane(Vec pos,int n) {
    return pos.w+(n&1 ? -pos[n/2] : pos[n/2]);
}
static unsigned outcode(Vec pos) {
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z) ||
        !std::isfinite(pos.w)) return 64;
    unsigned code=0;
    for (int i=0;i<6;++i) if (plane(pos,i)<0) code|=1U<<i;
    return code;
}

static void clippedTriangle(const Pipeline &p,const Vertex &a,const Vertex &b,const Vertex &c) {
    const unsigned ca=outcode(a.pos), cb=outcode(b.pos), cc=outcode(c.pos);
    if ((ca & cb & cc) || ((ca | cb | cc)&64)) return;
    if (!(ca | cb | cc)) {
        triangle(p,a,b,c);
        return;
    }
    std::array<Vertex,12> input{{a,b,c}}, output;
    int count=3;
    for (int side=0;side<6 && count;++side) {
        int kept=0;
        for (int i=0;i<count;++i) {
            const Vertex &start=input[i], &end=input[(i+1)%count];
            const float from=plane(start.pos,side), to=plane(end.pos,side);
            if (from>=0) output[kept++]=start;
            if ((from<0)!=(to<0)) output[kept++]=interpolate(start,end,from/(from-to));
        }
        std::copy_n(output.begin(),kept,input.begin());
        count=kept;
    }
    for (int i=1;i+1<count;++i) triangle(p,input[0],input[i],input[i+1]);
}

static void point(const Pipeline &p,const Vertex &v) {
    if (outcode(v.pos) || v.pos.w<1e-8f) return;
    const Projected q=project(p,v);
    const int x=q.x>>4,y=q.y>>4;
    const Rect &r=p.bounds;
    if (x<r.x || y<r.y || x>=r.x+r.w || y>=r.y+r.h) return;
    const size_t index=size_t(y)*p.c.surface->width+x;
    const float depth=clamp(q.depth);
    if (p.c.depthEnabled && !compare(p.c.depthFunc,depth,p.c.surface->depth[index])) return;
    Vec color;
    if (shade(p,v,color)) store(p.c,index,depth,color);
}

static void line(const Pipeline &p,Vertex a,Vertex b) {
    if ((outcode(a.pos)|outcode(b.pos))&64) return;
    for (int side=0;side<6;++side) {
        const float from=plane(a.pos,side), to=plane(b.pos,side);
        if (from<0 && to<0) return;
        if (from<0) a=interpolate(a,b,from/(from-to));
        else if (to<0) b=interpolate(a,b,from/(from-to));
    }
    if (a.pos.w<1e-8f || b.pos.w<1e-8f) return;
    const Projected aa=project(p,a),bb=project(p,b);
    const int count=std::max(std::abs(aa.x-bb.x),std::abs(aa.y-bb.y))/16;
    for (int i=0;i<=count;++i) {
        const float t=count ? float(i)/count : 0;
        const float wa=(1-t)*aa.invW, wb=t*bb.invW;
        point(p,interpolate(a,b,wb/(wa+wb)));
    }
}

void draw(GLenum mode, GLint first, GLsizei count, GLenum indexType,const void *indices) {
    if (!current || !current->surface || first<0 || count<=0) return;
    const Pipeline p(*current);
    if (!p.bounds.w || !p.bounds.h) return;
    if (!indices && copyBackdrop(p,mode,first,count)) return;
    const auto *bytes=static_cast<const unsigned char*>(indices);
    const auto at=[&](int i) {
        if (!bytes) return vertex(p,unsigned(first)+unsigned(i));
        const unsigned index=indexType==GL_UNSIGNED_SHORT ? load<uint16_t>(bytes+size_t(i)*2) : bytes[i];
        return vertex(p,index);
    };
    switch (mode) {
    case GL_TRIANGLES:
        for (int i=0;i+2<count;i+=3) clippedTriangle(p,at(i),at(i+1),at(i+2));
        break;
    case GL_TRIANGLE_STRIP: case GL_TRIANGLE_FAN:
        if (count>=3) {
            const Vertex firstVertex=at(0);
            Vertex a=firstVertex,b=at(1);
            for (int i=2;i<count;++i) {
                const Vertex c=at(i);
                if (mode==GL_TRIANGLE_FAN) clippedTriangle(p,firstVertex,b,c);
                else if (i&1) clippedTriangle(p,b,a,c);
                else clippedTriangle(p,a,b,c);
                a=b;
                b=c;
            }
        }
        break;
    case GL_LINES:
        for (int i=0;i+1<count;i+=2) line(p,at(i),at(i+1));
        break;
    case GL_LINE_STRIP: case GL_LINE_LOOP:
        for (int i=1;i<count;++i) line(p,at(i-1),at(i));
        if (mode==GL_LINE_LOOP && count>1) line(p,at(count-1),at(0));
        break;
    case GL_POINTS:
        for (int i=0;i<count;++i) point(p,at(i));
        break;
    default: error(GL_INVALID_ENUM); break;
    }
}

} // namespace soft3d
