#ifndef PM_SOFT3D_RENDERER_HPP
#define PM_SOFT3D_RENDERER_HPP

/* Private offscreen renderer for the two bundled engines. The SDK declarations
 * keep their existing call sites intact. Pixel rendering stays inside the helper. */
#include <GLES/gl.h>
#include <GLES2/gl2.h>
#include <EGL/egl.h>
#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace soft3d {

constexpr int textureUnits = 3;
constexpr int maxDimension = 4096;

struct Vec {
    float x, y, z, w;
    float operator[](int index) const {
        switch (index) {
        case 0: return x;
        case 1: return y;
        case 2: return z;
        default: return w;
        }
    }
};
inline Vec operator+(Vec a, Vec b) { return {a.x+b.x,a.y+b.y,a.z+b.z,a.w+b.w}; }
inline Vec operator-(Vec a, Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z,a.w-b.w}; }
inline Vec operator*(Vec a, float scale) { return {a.x*scale,a.y*scale,a.z*scale,a.w*scale}; }
inline Vec operator*(Vec a, Vec b) { return {a.x*b.x,a.y*b.y,a.z*b.z,a.w*b.w}; }
inline bool operator==(Vec a, Vec b) { return a.x==b.x && a.y==b.y && a.z==b.z && a.w==b.w; }

using Matrix = std::array<float,16>;
Matrix identity();
Matrix multiply(const Matrix &a, const Matrix &b);
Vec transform(const Matrix &matrix, Vec value);
Vec normalized(Vec value);
float dot(Vec a, Vec b);
float clamp(float value);
uint32_t pack(Vec value);
Vec unpack(uint32_t pixel);

struct Rect { int x, y, w, h; };
struct Surface {
    int width, height;
    std::vector<uint32_t> color;
    std::vector<float> depth;
    Surface(int w, int h):
        width(w), height(h), color(size_t(w)*h), depth(size_t(w)*h,1.0f) {}
};

struct Image {
    int width=0, height=0;
    GLenum format=GL_RGBA;
    std::vector<uint32_t> pixels;
};
struct Texture {
    std::unordered_map<int,Image> levels;
    GLenum wrapS=GL_REPEAT, wrapT=GL_REPEAT;
    GLenum mag=GL_LINEAR, min=GL_NEAREST_MIPMAP_LINEAR;
};
struct Array {
    int size=4;
    GLenum type=GL_FLOAT;
    size_t stride=0;
    bool enabled=false, normalize=false;
    const void *address=nullptr;
    GLuint buffer=0;
    Vec value{0,0,0,1};
};
struct TextureUnit {
    GLuint binding=0;
    bool enabled=false;
    GLenum mode=GL_MODULATE;
    Vec env{0,0,0,0};
    Array coords;
    std::vector<Matrix> matrices{identity()};
};

struct Light {
    bool enabled=false;
    Vec position{0,0,1,0}, ambient{0,0,0,1}, diffuse{0,0,0,1}, specular{0,0,0,1};
    Vec direction{0,0,-1,0};
    float constant=1, linear=0, quadratic=0, cutoff=180, exponent=0;
};

enum ShaderType { fixed, background, colored, textured, sprite };
enum Variable {
    position, texcoord, normal, colorData, material,
    matrix, normalMatrix, ambientIntensity, directionalIntensity, lightDir,
    texSize, sphereSize, toonThreshold, toonHigh, toonLow,
    sampler, textureUnit, sphereUnit, isTransparency, variableCount
};
struct Shader {
    ShaderType type=fixed;
    bool filtering=false, vertex=false, recognized=false;
};
struct Program {
    Shader shader;
    bool linked=false, hasFragment=false;
    std::array<Matrix,variableCount> uniforms{};
};

struct Shared {
    GLuint next=1;
    std::unordered_map<GLuint, Texture> textures;
    std::unordered_map<GLuint, std::vector<unsigned char>> buffers;
    std::unordered_map<GLuint, Shader> shaders;
    std::unordered_map<GLuint, Program> programs;
};
struct Context {
    std::shared_ptr<Shared> shared;
    Surface *surface=nullptr;
    Rect viewport{0,0,0,0}, scissor{0,0,0,0};
    GLenum error=GL_NO_ERROR;
    bool scissorEnabled=false, depthEnabled=false, depthWrite=true, blend=false, cull=false;
    bool lighting=false, normalize=false, colorMaterial=false, alphaTest=false, fog=false, offset=false;
    bool twoSided=false;
    GLenum face=GL_BACK, front=GL_CCW, shade=GL_SMOOTH;
    GLenum depthFunc=GL_LESS, alphaFunc=GL_ALWAYS, srcBlend=GL_ONE, dstBlend=GL_ZERO;
    GLenum srcAlpha=GL_ONE, dstAlpha=GL_ZERO, blendEquation=GL_FUNC_ADD;
    float alphaRef=0, depthNear=0, depthFar=1, clearDepth=1, offsetFactor=0, offsetUnits=0;
    uint32_t colorMask=0xffffffff;
    Vec clearColor{0,0,0,0}, blendColor{0,0,0,0};
    Vec currentColor{1,1,1,1};
    int unpackAlign=4, packAlign=4;
    GLenum fogMode=GL_EXP;
    Vec fogColor{0,0,0,0};
    float fogStart=0, fogEnd=1, fogDensity=1;
    Vec lightAmbient{0.2f,0.2f,0.2f,1};
    Vec materialAmbient{0.2f,0.2f,0.2f,1}, materialDiffuse{0.8f,0.8f,0.8f,1};
    Vec materialSpecular{0,0,0,1}, materialEmission{0,0,0,1};
    float shininess=0;
    std::array<Light,8> lights;
    unsigned active=0, client=0;
    std::array<TextureUnit,textureUnits> units;
    GLenum matrixMode=GL_MODELVIEW;
    std::vector<Matrix> projection{identity()}, modelview{identity()};
    Array vertices, colors, normals;
    std::array<Array,5> attributes;
    GLuint arrayBuffer=0, program=0;

    explicit Context(const std::shared_ptr<Shared> &objects):shared(objects) {}
    std::vector<Matrix>& matrices();
};

extern Context *current;
void error(GLenum code);
Rect clip(const Context &context, Rect rect);
bool compare(GLenum mode, float value, float reference);
void draw(GLenum mode, GLint first, GLsizei count, GLenum indexType, const void *indices);
void setArray(Array &array, int size, GLenum type, GLsizei stride, const void *address,
              bool normalize=false, GLuint buffer=0);

}  // namespace soft3d
#endif
