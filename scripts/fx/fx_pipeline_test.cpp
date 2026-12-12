// fx_pipeline_test.cpp - THE proof harness: a real shader file through the whole port's
// pipeline (the preprocessor, the parser, the emitter) with the GL calls stubbed out, the
// emitted GLSL printed to stdout for the REAL compiler (glslang_validate) to judge.
//
// The stubs: every GL function the runtime calls is a no-op or a marker; the harness prints
// each pass's emitted fragment shader between markers so the checker can split them.
//
// Build: g++ -std=c++17 -I <repo>/app_native -I /tmp/glstub -I <repo>/scripts/stubs \
//            -I <repo> scripts/fx/fx_pipeline_test.cpp <repo>/app_native/reshade_fx.cpp \
//            /tmp/gldefs.o -o /tmp/fx_pipeline  (plus the settings stub)
// Usage: fx_pipeline <fxdir> <file.fx>
//   stdout: '=== <technique>:<pass> ===' then the GLSL, one block a pass
//   stderr: the log lines (the parse errors, the include misses)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "reshade_fx.h"

// ---- the GL/SDL/app stubs (the offline harness; the real runtime runs them)
#include <GLES3/gl3.h>

GLuint fx_test_current_shader = 0;
std::vector<std::string>* fx_test_emissions = nullptr;   // the harness's capture
std::string fx_test_last_src;

extern "C" unsigned long long SDL_GetTicks(void) { return 12345; }

// GL: compile "succeeds" but the harness captures the SOURCE (the emission is what the
// real compiler judges, not this stub's verdict)
GLuint glCreateShader(GLenum) { return 777; }
void glShaderSource(GLuint, GLsizei, const GLchar* const* s, const GLint*) {
    if (s && *s) {
        fx_test_last_src = *s;
        // the emission dump: every fragment shader the runtime builds, marked for the splitter
        const std::string src(*s);
        if (src.find("#version 320 es") != std::string::npos &&
            src.find("void main()") != std::string::npos)
            std::printf("=== PASS ===\n%s=== END ===\n", src.c_str());
    }
}
void glCompileShader(GLuint) {}
GLuint glCreateProgram(void) { return 888; }
void glAttachShader(GLuint, GLuint) {}
void glLinkProgram(GLuint) {}
void glGetProgramiv(GLuint, GLenum, GLint* v) { *v = 1; }
void glGetProgramInfoLog(GLuint, GLsizei, GLsizei*, GLchar*) {}
void glGetShaderiv(GLuint, GLenum, GLint* v) { *v = 1; }
void glGetShaderInfoLog(GLuint, GLsizei, GLsizei*, GLchar*) {}
void glDeleteShader(GLuint) {}
void glDeleteProgram(GLuint) {}
void glGetIntegerv(GLenum, GLint*) {}
GLint glGetUniformLocation(GLuint, const GLchar*) { return -1; }
void glUniform1i(GLint, GLint) {}
void glUniform1f(GLint, GLfloat) {}
void glUniform2f(GLint, GLfloat, GLfloat) {}
void glUniform3f(GLint, GLfloat, GLfloat, GLfloat) {}
void glUniform1fv(GLint, GLsizei, const GLfloat*) {}
void glActiveTexture(GLenum) {}
void glDrawArrays(GLenum, GLint, GLsizei) {}
void glViewport(GLint, GLint, GLsizei, GLsizei) {}
void glDisable(GLenum) {}
void glEnable(GLenum) {}
GLboolean glIsEnabled(GLenum) { return 0; }
void glGenTextures(GLsizei, GLuint*) {}
void glDeleteTextures(GLsizei, const GLuint*) {}
void glBindTexture(GLenum, GLuint) {}
void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) {}
void glTexParameteri(GLenum, GLenum, GLint) {}
void glGenFramebuffers(GLsizei, GLuint*) {}
void glDeleteFramebuffers(GLsizei, const GLuint*) {}
void glBindFramebuffer(GLenum, GLuint) {}
void glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint) {}
void glUseProgram(GLuint) {}
void glGetVertexAttribiv(GLuint, GLenum, GLint*) {}
void glGenBuffers(GLsizei, GLuint*) {}
void glBindBuffer(GLenum, GLuint) {}
void glBufferData(GLenum, GLsizei, const void*, GLenum) {}
void glDisableVertexAttribArray(GLuint) {}
void glEnableVertexAttribArray(GLuint) {}
void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) {}
void glFinish(void) {}
void glDrawBuffers(GLsizei, const GLenum*) {}
// (EGL's resolver, the ES3-core rule - reshade_fx resolves glDrawBuffers through it)
typedef void (*EGLProc_stub)(void);
extern "C" EGLProc_stub eglGetProcAddress(const char*);
EGLProc_stub eglGetProcAddress(const char*) { return nullptr; }
void glClear(GLbitfield) {}


// the app settings: the defaults (the harness runs no panel)
std::string app_setting(const char* s, const char* k, const char* d) { (void)s; (void)k; return d; }
bool app_setting_bool(const char* s, const char* k, bool d) {
    // (the judge wants EVERY technique emitted: the Tech_* keys read on. The master's On
    //  too - Load builds only the enabled, 2.1.1's on-demand)
    if (k[0] == 'T' || k[0] == 'O') return true;
    (void)s; return d;
}
int app_setting_int(const char* s, const char* k, int d) { (void)s; (void)k; return d; }

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: %s <fxdir> <file.fx>\n", argv[0]); return 2; }
    reshade_fx::Load(argv[1]);
    const auto& model = reshade_fx::Get();
    for (const auto& line : model.log) std::fprintf(stderr, "[log] %s\n", line.c_str());
    std::fprintf(stderr, "== %zu file(s), %zu technique(s), %zu uniform(s)\n",
                 model.files.size(), model.techniques.size(), model.uniforms.size());
    for (std::size_t i = 0; i < model.techniques.size(); ++i) {
        const auto& t = model.techniques[i];
        std::printf("TECH %s | %s\n", t.name.c_str(), t.status.c_str());
    }
    return 0;
}
