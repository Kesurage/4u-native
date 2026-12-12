// The app's own picture effects (2.2.0; 2.3.0 halved it at the owner's word): the
// sharp-bilinear upscale fix and FXAA. picture_fx.h holds the shaders (each judged
// under the real compiler); this file drives them.
//
// (2.3.0) THE REMOVALS, and why they had to go: the DoF (four passes) and the five
// pixel-art kernels never worked for the player - the whole chain hung behind fsr1_draw,
// which declined unless the FSR 1 row was on (the default is Smooth), and the kernel
// rows were dead by their own wiring (choosing one set FSR 1 OFF, but the path they fed
// only ran with it ON). Removed rather than repaired, at the owner's word; what stays
// runs at any upscale setting (fsr1.cpp).
//
// THE SETTINGS (mh4u-app.ini [Graphics]; the panel's Picture page):
//   UpscaleFilter = smooth|sharp|fsr1 (the row's order), Fxaa = on|off.
//
// Main thread only (SDL's renderer's).
#include "picture_fx.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "shared_screens.h"

namespace {

GLuint Compile(GLenum kind, const char* text) {
    GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &text, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        std::fprintf(stderr, "[Warning] App: the picture chain's shader: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
constexpr const char* kVertex = R"(#version 300 es
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";
GLuint Link(const char* fragment) {
    const GLuint vs = Compile(GL_VERTEX_SHADER, kVertex), fs = Compile(GL_FRAGMENT_SHADER, fragment);
    GLuint p = 0;
    if (vs && fs) {
        p = glCreateProgram();
        glAttachShader(p, vs);
        glAttachShader(p, fs);
        glLinkProgram(p);
        GLint ok = 0;
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024] = {};
            glGetProgramInfoLog(p, sizeof log, nullptr, log);
            std::fprintf(stderr, "[Warning] App: the picture chain's program: %s\n", log);
            glDeleteProgram(p);
            p = 0;
        }
    }
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return p;
}

// the chain's textures (SDL render targets: the passes read them as GL_TEXTURE_2D)
struct Tex {
    SDL_Texture* sdl = nullptr;
    GLuint name = 0;
    int w = 0, h = 0;
};
void Free(Tex& t) {
    if (t.sdl) SDL_DestroyTexture(t.sdl);
    t = Tex{};
}
bool Sized(SDL_Renderer* r, Tex& t, int w, int h) {
    if (t.sdl && t.w == w && t.h == h) return true;
    Free(t);
    t.sdl = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
    if (!t.sdl) return false;
    SDL_SetTextureScaleMode(t.sdl, SDL_SCALEMODE_LINEAR);
    t.name = static_cast<GLuint>(SDL_GetNumberProperty(SDL_GetTextureProperties(t.sdl), SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER, 0));
    t.w = w, t.h = h;
    return t.name != 0;
}

// the settings, applied by picture_fx_set (the panel and the startup)
struct Settings {
    int filter = 0;   // 0 smooth, 1 sharp bilinear (the removed kernels read as 0)
    bool fxaa = false;
};
struct Chain {
    Settings set;
    int tried_fx = 0;   // 1 FXAA's program made, -1 refused (said once)
    int tried_sharp = 0;  // 1 the sharp-bilinear's program made, -1 refused
    GLuint prog_fxaa = 0, prog_sharp = 0;
    GLuint fbo = 0;
    Tex dst;   // the FXAA output
} g;

void Pass(GLuint program, GLint sampler, GLuint src, GLuint dst, int w, int h) {
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst, 0);
    glViewport(0, 0, w, h);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src);
    glUniform1i(sampler, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

// FXAA's program, made once (the pass runs at any upscale setting in 2.3.0)
GLuint FxaaProgram() {
    if (g.tried_fx) return g.tried_fx > 0 ? g.prog_fxaa : 0;
    g.tried_fx = -1;
    const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major = 0, minor = 0;
    if (ver == nullptr || std::sscanf(ver, "OpenGL ES %d.%d", &major, &minor) != 2 || major < 3) {
        std::fprintf(stderr, "[Info] App: FXAA needs OpenGL ES 3.0 (this context: %s)\n", ver ? ver : "?");
        return 0;
    }
    g.prog_fxaa = Link(kFxaa);
    if (!g.prog_fxaa) {
        std::fprintf(stderr, "[Info] App: FXAA's program could not be made\n");
        return 0;
    }
    if (!g.fbo) glGenFramebuffers(1, &g.fbo);
    g.tried_fx = 1;
    std::fprintf(stderr, "[Info] App: FXAA ready (%s)\n", ver);
    return g.prog_fxaa;
}

// the sharp-bilinear program (the one kernel kept; made when the row asks for it)
GLuint SharpProgram() {
    if (g.tried_sharp) return g.tried_sharp > 0 ? g.prog_sharp : 0;
    g.tried_sharp = -1;
    g.prog_sharp = Link(kFSharpBilinear);
    if (!g.prog_sharp) {
        std::fprintf(stderr, "[Warning] App: the sharp-bilinear program could not be made: the screen is drawn smooth\n");
        return 0;
    }
    if (!g.fbo) glGenFramebuffers(1, &g.fbo);
    g.tried_sharp = 1;
    return g.prog_sharp;
}

}  // namespace

void picture_fx_set(int filter, bool fxaa) {
    Settings want{filter == 1 ? 1 : 0, fxaa};
    if (want.filter != g.set.filter || want.fxaa != g.set.fxaa) {
        static bool said = false;
        if (!said) {
            std::fprintf(stderr, "[Info] App: the picture chain set: filter %d, fxaa %s\n",
                         want.filter, want.fxaa ? "on" : "off");
            said = true;
        }
    }
    g.set = want;
}

// FXAA on the scaled result (fsr1.cpp's `out`), into the chain's own texture.
bool picture_fx_fxaa(SDL_Renderer* renderer, GLuint src_name, int w, int h) {
    if (!g.set.fxaa) return false;
    const GLuint p = FxaaProgram();
    if (!p) return false;
    if (!Sized(renderer, g.dst, w, h)) return false;
    Pass(p, glGetUniformLocation(p, "t"), src_name, g.dst.name, w, h);
    return true;   // (the caller draws g.dst's texture: picture_fx_fxaa_texture())
}

SDL_Texture* picture_fx_fxaa_texture() { return g.dst.sdl; }

// the chosen kernel program (0: smooth - the caller draws as before)
GLuint picture_fx_filter_program(int choice) {
    if (choice != 1) return 0;
    return SharpProgram();
}

void picture_fx_reset() {
    Free(g.dst);
    if (g.fbo) glDeleteFramebuffers(1, &g.fbo);
    g = Chain{};
}
