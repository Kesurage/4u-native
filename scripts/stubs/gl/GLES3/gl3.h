// The offline build's GLES3 stub (the harness + whole-tree syntax check): the exact
// surface reshade_fx.cpp and the app's renderers reference. The real build compiles
// against the device's GLES3 headers (mh4n's rhi); this header only needs to DECLARE
// the same names so the sandbox can link the offline checks.
#ifndef _FXSTUB_GL3
#define _FXSTUB_GL3
#include <cstdint>
#include <cstddef>
typedef unsigned int GLenum;
typedef int GLint;
typedef unsigned int GLuint;
typedef int GLsizei;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef unsigned char GLubyte;
typedef unsigned short GLushort;
typedef void GLvoid;
typedef intptr_t GLsizeiptr;
typedef char GLchar;
typedef unsigned int GLbitfield;

// the enums reshade_fx.cpp + the renderers reference
#define GL_FALSE 0
#define GL_TRUE 1
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_ARRAY_BUFFER 0x8892
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_BLEND 0x0BE2
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_ATTACHMENT1 0x8CE1
#define GL_COLOR_ATTACHMENT2 0x8CE2
#define GL_COLOR_ATTACHMENT3 0x8CE3
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_COMPILE_STATUS 0x8B81
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_FRAMEBUFFER 0x8D40
#define GL_HYBRID_MODE 0x3362
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_LINEAR 0x2601
#define GL_LINK_STATUS 0x8B82
#define GL_R16F 0x8222
#define GL_R32F 0x8233
#define GL_R8 0x8229
#define GL_RG16F 0x822F
#define GL_RG32F 0x8237
#define GL_RG8 0x822B
#define GL_RGBA 0x1908
#define GL_RGBA16F 0x881A
#define GL_RGBA16UI 0x8D76
#define GL_RGBA32F 0x8814
#define GL_RGBA8 0x8058
#define GL_SCISSOR_TEST 0x0C11
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_TRIANGLES 0x0004
#define GL_UNSIGNED_BYTE 0x1401
#define GL_VERTEX_SHADER 0x8B31
#define GL_VIEWPORT 0x0BA2
// the whole-tree check's extra sites (fsr1/topfx/settings_panel touch these)
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_VENDOR 0x1F00
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_MAX_TEXTURE_SIZE 0x0D33
#define GL_MAX_VIEWPORT_DIMS 0x0D3A
#define GL_VERTEX_ATTRIB_ARRAY_ENABLED 0x8622

extern "C" {
// shader/program
GLuint glCreateShader(GLenum);
void glShaderSource(GLuint, GLsizei, const GLchar* const*, const GLint*);
void glCompileShader(GLuint);
GLuint glCreateProgram(void);
void glAttachShader(GLuint, GLuint);
void glLinkProgram(GLuint);
void glDeleteShader(GLuint);
void glDeleteProgram(GLuint);
void glGetShaderiv(GLuint, GLenum, GLint*);
void glGetShaderInfoLog(GLuint, GLsizei, GLsizei*, GLchar*);
void glGetProgramiv(GLuint, GLenum, GLint*);
void glGetProgramInfoLog(GLuint, GLsizei, GLsizei*, GLchar*);
GLint glGetUniformLocation(GLuint, const GLchar*);
void glUseProgram(GLuint);
// state
void glEnable(GLenum);
void glDisable(GLenum);
GLboolean glIsEnabled(GLenum);
void glGetIntegerv(GLenum, GLint*);
const GLubyte* glGetString(GLenum);
// textures
void glGenTextures(GLsizei, GLuint*);
void glDeleteTextures(GLsizei, const GLuint*);
void glBindTexture(GLenum, GLuint);
void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid*);
void glTexParameteri(GLenum, GLenum, GLint);
void glActiveTexture(GLenum);
// framebuffers
void glGenFramebuffers(GLsizei, GLuint*);
void glDeleteFramebuffers(GLsizei, const GLuint*);
void glBindFramebuffer(GLenum, GLuint);
void glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint);
void glDrawBuffers(GLsizei, const GLenum*);
// uniforms
void glUniform1i(GLint, GLint);
void glUniform1f(GLint, GLfloat);
void glUniform2f(GLint, GLfloat, GLfloat);
void glUniform3f(GLint, GLfloat, GLfloat, GLfloat);
void glUniform4f(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
void glGetVertexAttribiv(GLuint, GLenum, GLint*);
void glEnableVertexAttribArray(GLuint);
void glDisableVertexAttribArray(GLuint);
void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const GLvoid*);
void glGenVertexArrays(GLsizei, GLuint*);
void glBindVertexArray(GLuint);
void glDrawElements(GLenum, GLsizei, GLenum, const GLvoid*);
void glBufferData(GLenum, GLsizeiptr, const GLvoid*, GLenum);
void glReadPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, GLvoid*);
void glUniform1fv(GLint, GLsizei, const GLfloat*);
void glUniform4fv(GLint, GLsizei, const GLfloat*);
// draw + misc
void glDrawArrays(GLenum, GLint, GLsizei);
void glViewport(GLint, GLint, GLsizei, GLsizei);
void glClear(GLbitfield);
void glClearColor(GLfloat, GLfloat, GLfloat, GLfloat);
void glBindBuffer(GLenum, GLuint);
void glFinish(void);
}
#endif
#pragma once
typedef void (*PFNGLTEXSTORAGE2DPROC)(unsigned, int, int, int, int);
#define GL_TEXTURE_2D 0x0DE1
