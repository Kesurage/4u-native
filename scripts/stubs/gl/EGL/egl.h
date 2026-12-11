// The offline checks' EGL stub: the one entry the runtime's own code needs
// (eglGetProcAddress, for the ES3-core symbols Android's libGLESv2 does not export).
#ifndef _FXSTUB_EGL
#define _FXSTUB_EGL
#include <cstdint>
typedef void* EGLDisplay;
typedef void* EGLConfig;
typedef void* EGLSurface;
typedef void* EGLContext;
typedef void (*EGLProc)(void);
extern "C" {
EGLProc eglGetProcAddress(const char* procname);
}
#endif
