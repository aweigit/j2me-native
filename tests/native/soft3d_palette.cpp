#include "../../port/soft3d/renderer.hpp"
#include <cassert>
#include <cstdio>

static void render() {
    const GLfloat vertices[]={-1,-1,1,-1,-1,1,1,1};
    const GLfloat uv[]={0,0,1,0,0,1,1,1};
    glVertexPointer(2,GL_FLOAT,0,vertices);
    glTexCoordPointer(2,GL_FLOAT,0,uv);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    assert(glGetError()==GL_NO_ERROR);
}

int main() {
    soft3d::Surface surface(8,8);
    soft3d::Context context(std::make_shared<soft3d::Shared>());
    context.surface=&surface;context.viewport={0,0,8,8};soft3d::current=&context;
    glBindTexture(GL_TEXTURE_2D,1);glEnable(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    // Width two must stay tightly packed, independent of unpack alignment.
    unsigned char rgb[256*3+4]={};
    rgb[0]=255;rgb[4]=255;rgb[8]=255;rgb[255*3]=rgb[255*3+1]=255;
    rgb[768]=0;rgb[769]=1;rgb[770]=2;rgb[771]=255;
    glCompressedTexImage2D(GL_TEXTURE_2D,0,GL_PALETTE8_RGB8_OES,2,2,0,sizeof(rgb),rgb);
    assert(glGetError()==GL_NO_ERROR);render();
    const uint32_t colors[]={0xff0000ff,0xff00ff00,0xffff0000,0xff00ffff};
    for(int y=0;y<8;y++)for(int x=0;x<8;x++)assert(surface.color[y*8+x]==colors[(y/4)*2+x/4]);

    unsigned char rgba[256*4+4]={};
    rgba[0]=255;rgba[5]=rgba[7]=255;rgba[10]=255;rgba[11]=128;
    for(int i=0;i<4;i++)rgba[255*4+i]=255;
    rgba[1024]=0;rgba[1025]=1;rgba[1026]=2;rgba[1027]=255;
    glCompressedTexImage2D(GL_TEXTURE_2D,0,GL_PALETTE8_RGBA8_OES,2,2,0,sizeof(rgba),rgba);
    assert(glGetError()==GL_NO_ERROR);
    glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,0.5f);render();
    const uint32_t alphaColors[]={0xff000000,0xff00ff00,0x80ff0000,0xffffffff};
    for(int y=0;y<8;y++)for(int x=0;x<8;x++)assert(surface.color[y*8+x]==alphaColors[(y/4)*2+x/4]);

    glCompressedTexImage2D(GL_TEXTURE_2D,0,GL_PALETTE8_RGBA8_OES,2,2,0,sizeof(rgba)-1,rgba);
    assert(glGetError()==GL_INVALID_VALUE);
    glCompressedTexImage2D(GL_TEXTURE_2D,0,GL_RGB,2,2,0,sizeof(rgb),rgb);
    assert(glGetError()==GL_INVALID_ENUM);
    glCompressedTexImage2D(GL_TEXTURE_2D,1,GL_PALETTE8_RGBA8_OES,2,2,0,sizeof(rgba),rgba);
    assert(glGetError()==GL_INVALID_VALUE);
    glCompressedTexImage2D(GL_TEXTURE_2D,0,GL_PALETTE8_RGBA8_OES,2,2,0,sizeof(rgba),nullptr);
    assert(glGetError()==GL_INVALID_VALUE);
    // Rejected uploads must preserve the texture that was already installed.
    render();assert(surface.color[0]==0xff000000&&surface.color[63]==0xffffffff);
    soft3d::current=nullptr;
    puts("SOFT3D_PALETTE_OK RGB RGBA alpha index255 bounds preserve");return 0;
}
