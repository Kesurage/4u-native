#ifndef _FXSTUB_ANDROID_LOG
#define _FXSTUB_ANDROID_LOG
#include <stdarg.h>
enum { ANDROID_LOG_VERBOSE = 2, ANDROID_LOG_DEBUG = 3, ANDROID_LOG_INFO = 4, ANDROID_LOG_WARN = 5, ANDROID_LOG_ERROR = 6 };
int __android_log_print(int, const char*, const char*, ...);
int __android_log_vprint(int, const char*, const char*, va_list);
#endif
