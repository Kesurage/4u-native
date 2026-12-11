// The offline checks' no-op GL definitions: every function the gl3.h stub DECLARES gets a
// body here, so fx_pipeline_test / fx_panel_api_check link without a real GL driver.
// (The real build links the device's GLESv3; this file is the sandbox's link floor.)
#include <GLES3/gl3.h>

GLuint glCreateShader(GLenum) { return 1; }
void glShaderSource(GLuint, GLsizei, const GLchar* const*, const GLint*) {}
void glCompileShader(GLuint) {}
GLuint glCreateProgram(void) { return 1; }
void glAttachShader(GLuint, GLuint) {}
void glLinkProgram(GLuint) {}
void glDeleteShader(GLuint) {}
void glDeleteProgram(GLuint) {}
void glGetShaderiv(GLuint, GLenum, GLint* out) { if (out) *out = 1; }
void glGetShaderInfoLog(GLuint, GLsizei, GLsizei*, GLchar*) {}
void glGetProgramiv(GLuint, GLenum, GLint* out) { if (out) *out = 1; }
void glGetProgramInfoLog(GLuint, GLsizei, GLsizei*, GLchar*) {}
GLint glGetUniformLocation(GLuint, const GLchar*) { return 0; }
void glUseProgram(GLuint) {}
void glEnable(GLenum) {}
void glDisable(GLenum) {}
GLboolean glIsEnabled(GLenum) { return 0; }
void glGetIntegerv(GLenum, GLint* out) { if (out) *out = 0; }
const GLubyte* glGetString(GLenum) { return 0; }
void glGenTextures(GLsizei, GLuint* out) { if (out) *out = 1; }
void glDeleteTextures(GLsizei, const GLuint*) {}
void glBindTexture(GLenum, GLuint) {}
void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid*) {}
void glTexParameteri(GLenum, GLenum, GLint) {}
void glActiveTexture(GLenum) {}
void glGenFramebuffers(GLsizei, GLuint* out) { if (out) *out = 1; }
void glDeleteFramebuffers(GLsizei, const GLuint*) {}
void glBindFramebuffer(GLenum, GLuint) {}
void glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint) {}
void glDrawBuffers(GLsizei, const GLenum*) {}
void glUniform1i(GLint, GLint) {}
void glUniform1f(GLint, GLfloat) {}
void glUniform2f(GLint, GLfloat, GLfloat) {}
void glUniform3f(GLint, GLfloat, GLfloat, GLfloat) {}
void glUniform4f(GLint, GLfloat, GLfloat, GLfloat, GLfloat) {}
void glDrawArrays(GLenum, GLint, GLsizei) {}
void glViewport(GLint, GLint, GLsizei, GLsizei) {}
void glClear(GLbitfield) {}
void glClearColor(GLfloat, GLfloat, GLfloat, GLfloat) {}
void glBindBuffer(GLenum, GLuint) {}
void glFinish(void) {}
extern "C" unsigned long long SDL_GetTicks(void) { return 12345; }
#include <EGL/egl.h>
EGLProc eglGetProcAddress(const char*) { return nullptr; }
