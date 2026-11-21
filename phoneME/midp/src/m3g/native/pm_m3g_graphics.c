#include <kni.h>
#include <gxj_screen_buffer.h>
extern gxj_screen_buffer gxj_system_screen_buffer;
KNIEXPORT KNI_RETURNTYPE_VOID KNIDECL(javax_microedition_lcdui_Graphics_getM3GScreenPixels){
 int i,len; jint block[256];KNI_StartHandles(1);KNI_DeclareHandle(pixels);KNI_GetParameterAsObject(1,pixels);len=KNI_GetArrayLength(pixels);
 int count=gxj_system_screen_buffer.width*gxj_system_screen_buffer.height;
 if(len>=count && gxj_system_screen_buffer.pixelData)for(i=0;i<count;){
  int j,n=count-i>256?256:count-i;
  for(j=0;j<n;j++){
   unsigned c=gxj_system_screen_buffer.pixelData[i+j];unsigned r=(c>>11)&31,g=(c>>5)&63,b=c&31;
   block[j]=0xff000000|(((r<<3)|(r>>2))<<16)|(((g<<2)|(g>>4))<<8)|(b<<3)|(b>>2);
  }
  KNI_SetRawArrayRegion(pixels,i*4,n*4,(jbyte*)block);i+=n;
 }
 KNI_EndHandles();KNI_ReturnVoid();
}
