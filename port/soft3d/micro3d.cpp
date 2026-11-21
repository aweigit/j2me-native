#include "renderer.hpp"
#include <algorithm>
#include <cstring>
#include <new>
#include <string>

using namespace soft3d;

namespace {
struct Location { const char *name; Variable variable; };

const Location attributes[]={
    {"aPosition",position},{"a_position",position},{"a_texcoord0",texcoord},
    {"aNormal",normal},{"aColorData",colorData},{"aMaterial",material}
};
const Location uniforms[]={
    {"uMatrix",matrix},{"uNormalMatrix",normalMatrix},{"uAmbIntensity",ambientIntensity},
    {"uDirIntensity",directionalIntensity},{"uLightDir",lightDir},{"uTexSize",texSize},
    {"uSphereSize",sphereSize},{"uToonThreshold",toonThreshold},{"uToonHigh",toonHigh},
    {"uToonLow",toonLow},{"sampler0",sampler},{"uTextureUnit",textureUnit},
    {"uSphereUnit",sphereUnit},{"uIsTransparency",isTransparency}
};
template<size_t N> GLint location(const Location (&list)[N],const char *name) {
    if (name) for (const Location &item:list)
        if (std::strcmp(item.name,name)==0) return item.variable;
    return -1;
}

Matrix *uniform(GLint index) {
    if (index<0 || index>=variableCount) return nullptr;
    auto it=current->shared->programs.find(current->program);
    return it==current->shared->programs.end() ? nullptr : &it->second.uniforms[index];
}

void logText(bool ok,GLsizei maxLength,GLsizei *length,char *out) {
    const char *message=ok ? "" : "phoneME CPU renderer expects built-in Micro3D programs";
    const size_t size=maxLength>0 ? std::min(std::strlen(message),size_t(maxLength-1)) : 0;
    if (out && maxLength>0) {
        std::memcpy(out,message,size);
        out[size]=0;
    }
    if (length) *length=size;
}
}

extern "C" {

void glGenBuffers(GLsizei count,GLuint *out) {
    for (int i=0;i<count;++i) out[i]=current->shared->next++;
}
void glBindBuffer(GLenum target,GLuint id) {
    if (target!=GL_ARRAY_BUFFER) { error(GL_INVALID_ENUM); return; }
    current->arrayBuffer=id;
    if (id) current->shared->buffers.emplace(id,std::vector<unsigned char>{});
}
void glBufferData(GLenum target,GLsizeiptr size,const void *data,GLenum) {
    if (target!=GL_ARRAY_BUFFER || !current->arrayBuffer || size<0 || size>16*1024*1024) {
        error(GL_INVALID_VALUE);
        return;
    }
    try {
        auto &buffer=current->shared->buffers[current->arrayBuffer];
        buffer.resize(size);
        if (data && size) std::memcpy(buffer.data(),data,size);
    } catch (const std::bad_alloc &) {
        error(GL_OUT_OF_MEMORY);
    }
}
void glVertexAttribPointer(GLuint index,GLint size,GLenum type,GLboolean normalize,
                           GLsizei stride,const void *address) {
    if (index>=current->attributes.size()) { error(GL_INVALID_VALUE); return; }
    setArray(current->attributes[index],size,type,stride,address,normalize,current->arrayBuffer);
}
void glEnableVertexAttribArray(GLuint index) {
    if (index<current->attributes.size()) current->attributes[index].enabled=true;
}
void glDisableVertexAttribArray(GLuint index) {
    if (index<current->attributes.size()) current->attributes[index].enabled=false;
}
void glVertexAttrib2f(GLuint index,GLfloat x,GLfloat y) { glVertexAttrib3f(index,x,y,0); }
void glVertexAttrib3f(GLuint index,GLfloat x,GLfloat y,GLfloat z) {
    if (index<current->attributes.size()) current->attributes[index].value={x,y,z,1};
}
GLuint glCreateShader(GLenum type) {
    const GLuint id=current->shared->next++;
    auto &shader=current->shared->shaders[id];
    shader.vertex=type==GL_VERTEX_SHADER;
    return id;
}
void glShaderSource(GLuint id,GLsizei count,const GLchar *const *source,const GLint *lengths) {
    auto it=current->shared->shaders.find(id);
    if (it==current->shared->shaders.end() || !source || count<=0) return;
    std::string text;
    for (int i=0;i<count;++i) {
        if (!source[i]) continue;
        if (lengths && lengths[i]>=0) text.append(source[i],size_t(lengths[i]));
        else text.append(source[i]);
    }
    Shader &shader=it->second;
    shader.filtering=text.find("#define FILTER")!=std::string::npos;
    if (!shader.vertex) {
        shader.recognized=text.find("gl_FragColor")!=std::string::npos;
        return;
    }
    const bool matrix=text.find("uMatrix")!=std::string::npos;
    const bool texture=text.find("uTexSize")!=std::string::npos;
    if (text.find("a_texcoord0")!=std::string::npos) shader.type=background;
    else if (matrix) shader.type=texture?textured:colored;
    else if (texture) shader.type=sprite;
    shader.recognized=shader.type!=fixed;
}
void glCompileShader(GLuint) {}
void glDeleteShader(GLuint id) { current->shared->shaders.erase(id); }
void glReleaseShaderCompiler() {}
void glGetShaderiv(GLuint id,GLenum name,GLint *value) {
    if (!value) return;
    auto it=current->shared->shaders.find(id);
    const bool ok=it!=current->shared->shaders.end() && it->second.recognized;
    *value=name==GL_COMPILE_STATUS && ok;
}
void glGetShaderInfoLog(GLuint id,GLsizei size,GLsizei *length,GLchar *out) {
    GLint status=0;
    glGetShaderiv(id,GL_COMPILE_STATUS,&status);
    logText(status,size,length,out);
}
GLuint glCreateProgram() {
    const GLuint id=current->shared->next++;
    current->shared->programs.emplace(id,Program{});
    return id;
}
void glAttachShader(GLuint id,GLuint shaderId) {
    auto it=current->shared->programs.find(id);
    auto shader=current->shared->shaders.find(shaderId);
    if (it==current->shared->programs.end() || shader==current->shared->shaders.end()) return;
    if (shader->second.vertex) it->second.shader=shader->second;
    else it->second.hasFragment=shader->second.recognized;
}
void glLinkProgram(GLuint id) {
    auto it=current->shared->programs.find(id);
    if (it!=current->shared->programs.end())
        it->second.linked=it->second.shader.recognized && it->second.hasFragment;
}
void glDeleteProgram(GLuint id) {
    if (current->program==id) current->program=0;
    current->shared->programs.erase(id);
}
void glGetProgramiv(GLuint id,GLenum name,GLint *value) {
    if (!value) return;
    auto it=current->shared->programs.find(id);
    *value=name==GL_LINK_STATUS && it!=current->shared->programs.end() && it->second.linked;
}
void glGetProgramInfoLog(GLuint id,GLsizei size,GLsizei *length,GLchar *out) {
    GLint status=0;
    glGetProgramiv(id,GL_LINK_STATUS,&status);
    logText(status,size,length,out);
}
void glUseProgram(GLuint id) {
    auto it=current->shared->programs.find(id);
    if (id && (it==current->shared->programs.end() || !it->second.linked)) {
        error(GL_INVALID_OPERATION);
        return;
    }
    current->program=id;
}
GLint glGetAttribLocation(GLuint id,const GLchar *name) {
    return current->shared->programs.count(id)?location(attributes,name):-1;
}
GLint glGetUniformLocation(GLuint id,const GLchar *name) {
    return current->shared->programs.count(id)?location(uniforms,name):-1;
}
void glUniform1f(GLint index,GLfloat value) { if (auto *u=uniform(index)) (*u)[0]=value; }
void glUniform1i(GLint index,GLint value) { glUniform1f(index,value); }
void glUniform2f(GLint index,GLfloat x,GLfloat y) {
    if (auto *u=uniform(index)) { (*u)[0]=x; (*u)[1]=y; }
}
void glUniform3f(GLint index,GLfloat x,GLfloat y,GLfloat z) {
    if (auto *u=uniform(index)) { (*u)[0]=x; (*u)[1]=y; (*u)[2]=z; }
}
void glUniformMatrix3fv(GLint index,GLsizei count,GLboolean transpose,const GLfloat *values) {
    if (count!=1 || transpose || !values) { error(GL_INVALID_VALUE); return; }
    if (auto *u=uniform(index)) std::copy_n(values,9,u->begin());
}
void glUniformMatrix4fv(GLint index,GLsizei count,GLboolean transpose,const GLfloat *values) {
    if (count!=1 || transpose || !values) { error(GL_INVALID_VALUE); return; }
    if (auto *u=uniform(index)) std::copy_n(values,16,u->begin());
}

} // extern "C"
