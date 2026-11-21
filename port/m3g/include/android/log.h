#pragma once
#include <stdio.h>
#include <stdarg.h>
#define ANDROID_LOG_WARN 5
#define ANDROID_LOG_ERROR 6
static inline int __android_log_vprint(int level,const char* tag,const char* fmt,va_list ap){(void)level;fprintf(stderr,"%s: ",tag);return vfprintf(stderr,fmt,ap);}
static inline int __android_log_print(int level,const char* tag,const char* fmt,...){va_list ap;va_start(ap,fmt);int n=__android_log_vprint(level,tag,fmt,ap);va_end(ap);return n;}
