#ifndef PM_MICRO3D_JNI_H
#define PM_MICRO3D_JNI_H
#include <stdint.h>
#include <cstring>
#include <vector>
#include <cstdio>
typedef int8_t jbyte; typedef uint8_t jboolean; typedef int16_t jshort;
typedef int32_t jint; typedef int64_t jlong; typedef float jfloat; typedef double jdouble; typedef jint jsize;
struct PMArray { int length; std::vector<uint64_t> storage; void* data(){return storage.data();} };
typedef PMArray* jobject; typedef PMArray* jarray;
typedef PMArray* jbyteArray; typedef PMArray* jshortArray; typedef PMArray* jintArray; typedef PMArray* jlongArray; typedef PMArray* jfloatArray;
typedef const char* jclass;
#define JNIEXPORT
#define JNICALL
#define JNI_ABORT 2
#define JNI_COMMIT 1
#define JNI_TRUE 1
#define JNI_FALSE 0
struct JNIEnv {
 char error[128];
 jclass FindClass(const char* name){return name;}
 int ThrowNew(jclass name,const char*){snprintf(error,sizeof(error),"%s",name);return 0;}
 void* GetDirectBufferAddress(jobject a){return a?a->data():NULL;}
 int64_t GetDirectBufferCapacity(jobject a){return a?a->length:0;}
 int GetArrayLength(jarray a){return a?a->length:0;}
 void GetByteArrayRegion(jbyteArray a,int start,int len,jbyte* out){memcpy(out,(char*)a->data()+start,len);}
#define PM_ARRAY(T,N) T* Get##N##ArrayElements(jarray a,jboolean*){return a?(T*)a->data():NULL;} void Release##N##ArrayElements(jarray,T*,int){}
 PM_ARRAY(jbyte,Byte) PM_ARRAY(jshort,Short) PM_ARRAY(jint,Int) PM_ARRAY(jlong,Long) PM_ARRAY(jfloat,Float)
#undef PM_ARRAY
};
#endif
