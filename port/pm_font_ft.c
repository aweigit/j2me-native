/* ARM32 MIDP font rasterizer. Pixels are presented by the SDL2 frontend.
 * SPDX-License-Identifier: GPL-2.0-only */
#include <kni.h>
#include <gxj_screen_buffer.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#define CACHE_SIZE 512
#define FONT_BOLD 1
#define FONT_ITALIC 2
#define FONT_UNDERLINED 4
#define FONT_MONOSPACE 32

typedef struct {
    uint32_t code;
    int size,style,face,valid,advance,left,top,width,height;
    unsigned char *coverage;
} PMGlyph;
static FT_Library library;
static FT_Face font_face;
static int initialized;
static PMGlyph cache[CACHE_SIZE];
/* The graphics API has already converted Java SIZE_* to OEM pixel sizes. */
static int pixel_height(int size) { return size<6?6:size>96?96:size; }
static int open_font(void) {
    char fallback[PATH_MAX];const char *config,*chosen=getenv("PHONEME_FONT");
    if(initialized)return font_face!=NULL;
    initialized=1;
    if(FT_Init_FreeType(&library))return 0;
    if(chosen&&*chosen&&!FT_New_Face(library,chosen,0,&font_face))goto ready;
    chosen="MiSans-Normal.ttf";
    if(!FT_New_Face(library,chosen,0,&font_face))goto ready;
    config=getenv("MIDP_CONFIG_DIR");
    if(!config)config="lib";
    if(snprintf(fallback,sizeof(fallback),"%s/ui.ttf",config)>=(int)sizeof(fallback))return 0;
    chosen=fallback;
    if(FT_New_Face(library,chosen,0,&font_face)){fprintf(stderr,"MIDP_FONT unavailable, using bitmap fallback\n");return 0;}
ready:
    if(FT_Select_Charmap(font_face,FT_ENCODING_UNICODE)){FT_Done_Face(font_face);font_face=NULL;return 0;}
    fprintf(stderr,"MIDP_FONT %s family=%s\n",chosen,font_face->family_name?font_face->family_name:"unknown");
    return 1;
}
static int select_size(int size) { return open_font()&&(font_face->size->metrics.y_ppem==pixel_height(size)||!FT_Set_Pixel_Sizes(font_face,0,pixel_height(size))); }
static uint32_t next_code(const jchar *chars,int n,int *index) {
    uint32_t c=chars[(*index)++];
    if(c>=0xd800&&c<=0xdbff&&*index<n&&chars[*index]>=0xdc00&&chars[*index]<=0xdfff)
        c=0x10000+((c-0xd800)<<10)+(chars[(*index)++]-0xdc00);
    else if(c>=0xd800&&c<=0xdfff)c=0xfffd;
    return c;
}
static PMGlyph *glyph(uint32_t code,int face,int style,int size) {
    unsigned index=(code*2654435761u+(unsigned)size*97+(unsigned)style*31+(unsigned)face)%CACHE_SIZE;
    PMGlyph *g=&cache[index];FT_GlyphSlot slot;unsigned row,col;int advance;
    style&=FONT_BOLD|FONT_ITALIC;
    if(g->valid&&g->code==code&&g->face==face&&g->style==style&&g->size==size)return g;
    if(!select_size(size)||FT_Load_Char(font_face,code,FT_LOAD_DEFAULT))return NULL;
    slot=font_face->glyph;
    if(style&FONT_BOLD)FT_GlyphSlot_Embolden(slot);
    if(style&FONT_ITALIC)FT_GlyphSlot_Oblique(slot);
    advance=(int)((slot->advance.x+32)>>6);
    if(face==FONT_MONOSPACE)advance=pixel_height(size);
    if(FT_Render_Glyph(slot,FT_RENDER_MODE_NORMAL))return NULL;
    if(slot->bitmap.width>128||slot->bitmap.rows>128)return NULL;
    free(g->coverage);memset(g,0,sizeof(*g));
    g->width=slot->bitmap.width;g->height=slot->bitmap.rows;
    if(g->width&&g->height){
        g->coverage=malloc(g->width*g->height);if(!g->coverage)return NULL;
        for(row=0;row<(unsigned)g->height;row++){
            int pitch=slot->bitmap.pitch;
            unsigned char *source=slot->bitmap.buffer+(pitch>=0?(int)row:(g->height-1-(int)row))*(pitch>=0?pitch:-pitch);
            for(col=0;col<(unsigned)g->width;col++){
                unsigned char a;
                if(slot->bitmap.pixel_mode==FT_PIXEL_MODE_GRAY)a=source[col];
                else if(slot->bitmap.pixel_mode==FT_PIXEL_MODE_MONO)a=(source[col/8]&(0x80>>(col%8)))?255:0;
                else a=0;
                g->coverage[row*g->width+col]=a;
            }
        }
    }
    g->advance=advance;g->left=slot->bitmap_left;g->top=slot->bitmap_top;
    if(face==FONT_MONOSPACE)g->left+=(advance-(int)((slot->advance.x+32)>>6))/2;
    g->code=code;g->face=face;g->style=style;g->size=size;g->valid=1;return g;
}
int gxjport_get_font_info(int face,int style,int size,int *ascent,int *descent,int *leading) {
    int height;(void)face;(void)style;
    if(!select_size(size))return KNI_FALSE;
    *ascent=(int)((font_face->size->metrics.ascender+63)>>6);
    *descent=(int)((-font_face->size->metrics.descender+63)>>6);
    height=(int)((font_face->size->metrics.height+63)>>6);
    *leading=height>*ascent+*descent?height-*ascent-*descent:0;
    return KNI_TRUE;
}
int gxjport_get_chars_width(int face,int style,int size,const jchar *chars,int n) {
    int i=0,width=0;
    if(!open_font())return -1;
    while(i<n){PMGlyph *g=glyph(next_code(chars,n,&i),face,style,size);if(!g)return -1;if(width>INT_MAX-g->advance)return INT_MAX;width+=g->advance;}
    return width;
}
/* Compose coverage into opaque screens and mutable image buffers with alpha. */
static void blend(gxj_screen_buffer *dst,int x,int y,unsigned color,unsigned alpha) {
    unsigned pos=(unsigned)y*dst->width+x,old=dst->pixelData[pos];
    unsigned old_alpha=dst->alphaData?dst->alphaData[pos]:255;
    if(alpha==255){dst->pixelData[pos]=(gxj_pixel_type)color;if(dst->alphaData)dst->alphaData[pos]=255;return;}
    unsigned old_weight=(old_alpha*(255-alpha)+127)/255;
    unsigned combined=alpha+old_weight;
    unsigned red=((color>>11)&31)*alpha+((old>>11)&31)*old_weight;
    unsigned green=((color>>5)&63)*alpha+((old>>5)&63)*old_weight;
    unsigned blue=(color&31)*alpha+(old&31)*old_weight;
    if(combined){red=(red+combined/2)/combined;green=(green+combined/2)/combined;blue=(blue+combined/2)/combined;}
    dst->pixelData[pos]=(gxj_pixel_type)((red<<11)|(green<<5)|blue);
    if(dst->alphaData)dst->alphaData[pos]=(gxj_alpha_type)combined;
}

/* An opaque target stays opaque. Its blend denominator is always 255,
 * allowing the compiler to replace division with constant arithmetic. */
static inline void blend_opaque(gxj_pixel_type *dst,unsigned color,unsigned a) {
    if(a==255){*dst=(gxj_pixel_type)color;return;}
    unsigned old=*dst, inverse=255-a;
    unsigned r=((color>>11)*a+(old>>11)*inverse+127)/255;
    unsigned g=(((color>>5)&63)*a+((old>>5)&63)*inverse+127)/255;
    unsigned b=((color&31)*a+(old&31)*inverse+127)/255;
    *dst=(gxj_pixel_type)((r<<11)|(g<<5)|b);
}
int gxjport_draw_chars(int pixel,const jshort *clip,void *destination,int dotted,
                      int face,int style,int size,int x,int y,int anchor,const jchar *chars,int n) {
    gxj_screen_buffer *dst=destination;int ascent,descent,leading,i=0,pen=x;
    unsigned color=GXJ_RGB24TORGB16(pixel);
    int left=clip[0]>0?clip[0]:0,top=clip[1]>0?clip[1]:0,right,bottom;
    (void)dotted;(void)anchor;
    if(!dst||!dst->pixelData||!gxjport_get_font_info(face,style,size,&ascent,&descent,&leading))return KNI_FALSE;
    right=clip[2]<dst->width?clip[2]:dst->width;bottom=clip[3]<dst->height?clip[3]:dst->height;
    if(left>=right||top>=bottom)return KNI_TRUE;
    /* gxj_text already resolved RIGHT/HCENTER/BOTTOM/BASELINE anchors. */
    while(i<n){
        PMGlyph *g=glyph(next_code(chars,n,&i),face,style,size);
        if(!g)return KNI_FALSE;
        int gx=pen+g->left,gy=y+ascent-g->top;
        int x0=gx>left?gx:left,y0=gy>top?gy:top;
        int x1=gx+g->width<right?gx+g->width:right;
        int y1=gy+g->height<bottom?gy+g->height:bottom;
        if(x0<x1&&y0<y1){
            for(int dy=y0;dy<y1;dy++){
                const unsigned char *coverage=g->coverage+(dy-gy)*g->width+(x0-gx);
                if(!dst->alphaData){
                    gxj_pixel_type *out=dst->pixelData+dy*dst->width+x0;
                    for(int x=x0;x<x1;x++,out++,coverage++)
                        if(*coverage)blend_opaque(out,color,*coverage);
                }else{
                    for(int x=x0;x<x1;x++,coverage++)
                        if(*coverage)blend(dst,x,dy,color,*coverage);
                }
            }
        }
        pen+=g->advance;
    }
    if(style&FONT_UNDERLINED){int underline=y+ascent+1;if(underline>=top&&underline<bottom)for(i=x>left?x:left;i<pen&&i<right;i++)blend(dst,i,underline,color,255);}
    return KNI_TRUE;
}
