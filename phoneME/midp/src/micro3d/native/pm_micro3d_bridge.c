/* Fixed-width RPC for GLES2 and model skinning; no native pointers cross ABIs. */
#include "pm_micro3d_client.h"
KNIEXPORT KNI_RETURNTYPE_INT KNIDECL(pm_micro3d_GLES20_call0) {
 PM3GPacket p;void* data[PM_M3G_ARGS]={0};int i,ok=1,total=0;
 memset(&p,0,sizeof(p));p.opcode=KNI_GetParameterAsInt(1);
 KNI_StartHandles(7);
 KNI_DeclareHandle(a0);KNI_DeclareHandle(a1);KNI_DeclareHandle(a2);KNI_DeclareHandle(a3);KNI_DeclareHandle(a4);KNI_DeclareHandle(a5);KNI_DeclareHandle(a6);
 KNI_GetParameterAsObject(2,a0);KNI_GetParameterAsObject(3,a1);KNI_GetParameterAsObject(4,a2);KNI_GetParameterAsObject(5,a3);KNI_GetParameterAsObject(6,a4);KNI_GetParameterAsObject(7,a5);KNI_GetParameterAsObject(8,a6);
 #define LOAD(N,S) p.args[N].count=KNI_IsNullHandle(a##N)?-1:KNI_GetArrayLength(a##N);p.args[N].size=S; \
 if(p.args[N].count>0){size_t len=(size_t)p.args[N].count*S;if(len>PM_M3G_LIMIT||total>PM_M3G_LIMIT-len)ok=0;else{data[N]=malloc(len);if(!data[N])ok=0;else KNI_GetRawArrayRegion(a##N,0,len,data[N]);total+=len;}}
 LOAD(0,4);LOAD(1,1);LOAD(2,1);LOAD(3,1);LOAD(4,1);LOAD(5,1);LOAD(6,1);
 #undef LOAD
 if(ok)ok=pm3g_call(&p,data);
 #define SAVE(N) if(ok==1&&pm_result_array(p.opcode,N)&&p.args[N].count>0)KNI_SetRawArrayRegion(a##N,0,p.args[N].count*p.args[N].size,data[N]);
 SAVE(0);SAVE(1);SAVE(2);SAVE(3);SAVE(4);SAVE(5);SAVE(6);
 #undef SAVE
 for(i=0;i<7;i++)free(data[i]);
 if(!ok)KNI_ThrowNew("java/lang/IllegalStateException","Micro3D renderer connection failed");else if(p.error[0])KNI_ThrowNew(p.error,"Micro3D renderer");
 KNI_EndHandles();KNI_ReturnInt((jint)p.result);
}
/* Pixel conversion runs in C so the CLDC interpreter does not visit each byte. */
KNIEXPORT KNI_RETURNTYPE_BOOLEAN KNIDECL(pm_micro3d_GLES20_image0) {
 int op=KNI_GetParameterAsInt(1),dims[2],params[9],i,ok=0,count=0,changed=0;unsigned bytes=0;
 uint32_t *pixels=NULL,*base=NULL;PM3GPacket p;void* data[PM_M3G_ARGS]={0};
 KNI_StartHandles(3);KNI_DeclareHandle(dimensions);KNI_DeclareHandle(array);KNI_DeclareHandle(backdrop);
 KNI_GetParameterAsObject(2,dimensions);KNI_GetParameterAsObject(3,array);KNI_GetParameterAsObject(4,backdrop);
 if(KNI_IsNullHandle(dimensions)||KNI_IsNullHandle(array)||KNI_GetArrayLength(dimensions)!=2)goto done;
 KNI_GetRawArrayRegion(dimensions,0,8,(jbyte*)dims);
 if(dims[0]<1||dims[1]<1||dims[0]>4096||dims[1]>4096)goto done;
 count=dims[0]*dims[1];bytes=(unsigned)count*4;
 if(bytes>PM_M3G_LIMIT-64||KNI_GetArrayLength(array)<count)goto done;
 pixels=malloc(bytes);if(!pixels)goto done;
 if(op!=2){
  KNI_GetRawArrayRegion(array,0,bytes,(jbyte*)pixels);
  if(op==1&&!KNI_IsNullHandle(backdrop)){
   if(KNI_GetArrayLength(backdrop)<count)goto done;base=malloc(bytes);if(!base)goto done;
   KNI_GetRawArrayRegion(backdrop,0,bytes,(jbyte*)base);
  }
  for(i=0;i<count;i++){uint32_t c=pixels[i],a=base&&base[i]==c?0:0xff000000;if(a)changed=1;pixels[i]=a|((c&255)<<16)|(c&0xff00)|((c>>16)&255);}
  if(op==1&&!changed){ok=1;goto done;}
  params[0]=0x0de1;params[1]=0;params[2]=0x1908;params[3]=dims[0];params[4]=dims[1];params[5]=0;params[6]=0x1908;params[7]=0x1401;params[8]=0;
 }else{
  params[0]=params[1]=0;params[2]=dims[0];params[3]=dims[1];params[4]=0x1908;params[5]=0x1401;params[6]=0;
 }
 memset(&p,0,sizeof(p));p.opcode=op==2?114:113;
 p.args[0].count=op==2?7:9;p.args[0].size=4;data[0]=params;
 p.args[1].count=bytes;p.args[1].size=1;data[1]=pixels;
 for(i=2;i<7;i++){p.args[i].count=-1;p.args[i].size=1;}
 if(!pm3g_call(&p,data)||p.error[0])goto done;
 if(op==2){
  for(i=0;i<count;i++){uint32_t c=pixels[i];pixels[i]=0xff000000|((c&255)<<16)|(c&0xff00)|((c>>16)&255);}
  KNI_SetRawArrayRegion(array,0,bytes,(jbyte*)pixels);
 }
 ok=1;
 done:free(pixels);free(base);if(!ok)KNI_ThrowNew("java/lang/IllegalStateException","Micro3D pixel transfer failed");KNI_EndHandles();KNI_ReturnBoolean(ok&&(op!=1||changed));
}
/* ARM32 and AArch64 both use little-endian IEEE-754 arrays. Bulk transfer avoids
 * interpreting four byte stores and loop bookkeeping for every index/float. */
static void pm_pack_array(void){
 int offset=KNI_GetParameterAsInt(2),count=KNI_GetParameterAsInt(3),at=0;unsigned char chunk[1024];
 KNI_StartHandles(2);KNI_DeclareHandle(src);KNI_DeclareHandle(dst);KNI_GetParameterAsObject(1,src);KNI_GetParameterAsObject(4,dst);
 if(KNI_IsNullHandle(src)||KNI_IsNullHandle(dst))KNI_ThrowNew("java/lang/NullPointerException",NULL);
 else if(offset<0||count<0||count>PM_M3G_LIMIT/4||offset>KNI_GetArrayLength(src)-count||KNI_GetArrayLength(dst)<count*4)KNI_ThrowNew("java/lang/IndexOutOfBoundsException",NULL);
 else while(at<count*4){int n=count*4-at;if(n>sizeof(chunk))n=sizeof(chunk);KNI_GetRawArrayRegion(src,offset*4+at,n,(jbyte*)chunk);KNI_SetRawArrayRegion(dst,at,n,(jbyte*)chunk);at+=n;}
 KNI_EndHandles();
}
KNIEXPORT KNI_RETURNTYPE_VOID KNIDECL(pm_micro3d_GLES20_packInts0){pm_pack_array();KNI_ReturnVoid();}
KNIEXPORT KNI_RETURNTYPE_VOID KNIDECL(pm_micro3d_GLES20_packFloats0){pm_pack_array();KNI_ReturnVoid();}
