#pragma once
#include <jni.h>
#include <stdlib.h>
/* The engine retains this pointer from bind until release. Never retain the
 * RPC array itself: the next command reuses that memory. Keep capacity cached. */
static std::vector<uint64_t> pm_target;
static bool pm_target_active;
static inline int AndroidBitmap_lockPixels(JNIEnv*,jobject a,void** pixels){
 if(!a||a->length<0)return -1;
 size_t n=(size_t)a->length*4;
 pm_target.resize((n+7)/8);if(n)memcpy(pm_target.data(),a->data(),n);
 *pixels=pm_target.data();pm_target_active=true;return 0;
}
static inline int AndroidBitmap_unlockPixels(JNIEnv*,jobject a){
 if(!a||a->length<0||!pm_target_active||((size_t)a->length*4+7)/8!=pm_target.size())return -1;
 if(a->length)memcpy(a->data(),pm_target.data(),(size_t)a->length*4);
 pm_target_active=false;return 0;
}
