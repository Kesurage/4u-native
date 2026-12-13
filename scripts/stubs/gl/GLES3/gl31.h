#pragma once
#include "gl3.h"

// (2.5.0) the ES 3.1 entry points frame_gen.cpp looks up at run time - the ANDROID build
// has them from the NDK's own GLES3/gl31.h; this stub (the sandbox's syntax-check stand-in)
// needs the typedefs so the file parses here too. Signatures as Khronos' gl31.h has them.
// PFNGLTEXSTORAGE2DPROC already comes from gl3.h (the stub's own spelling); frame_gen
// looks it up under the same name, and the gl3.h one's signature parses for the check.
typedef void (*PFNGLGENSAMPLERSPROC)(int, unsigned*);
typedef void (*PFNGLBINDSAMPLERPROC)(unsigned, unsigned);
typedef void (*PFNGLSAMPLERPARAMETERIPROC)(unsigned, unsigned, int);
typedef void (*PFNGLDELETESAMPLERSPROC)(int, const unsigned*);
typedef void (*PFNGLGENQUERIESPROC)(int, unsigned*);
typedef void (*PFNGLBEGINQUERYPROC)(unsigned, unsigned);
typedef void (*PFNGLENDQUERYPROC)(unsigned);
typedef void (*PFNGLGETQUERYOBJECTUIVPROC)(unsigned, unsigned, unsigned*);
typedef void (*PFNGLGETQUERYOBJECTUI64VEXTPROC)(unsigned, unsigned, unsigned long long*);

#define GL_EXTENSIONS 0x1F03
#define GL_NEAREST 0x2600
#define GL_TEXTURE0 0x84C0
extern "C" void* eglGetProcAddress(const char*);

#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_DEPTH_TEST 0x0B71
#define GL_CULL_FACE 0x0B44
extern "C" unsigned glCheckFramebufferStatus(unsigned);

typedef unsigned long long GLuint64;
#define GL_QUERY_RESULT_AVAILABLE 0x8865
#define GL_QUERY_RESULT 0x8866
#define GL_PIXEL_PACK_BUFFER 0x88EB

#define GL_PACK_ALIGNMENT 0x0D05
#define GL_PACK_ROW_LENGTH 0x0D02
#define GL_PACK_SKIP_ROWS 0x0D03
#define GL_PACK_SKIP_PIXELS 0x0D04
extern "C" void glPixelStorei(unsigned, int);

#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_UNPACK_SKIP_ROWS 0x0CF3
#define GL_UNPACK_SKIP_PIXELS 0x0CF4

extern "C" void glTexSubImage2D(unsigned, int, int, int, int, int, unsigned, unsigned, const void*);
