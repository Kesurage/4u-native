// The app's own picture chain (2.2.0): the depth of field, the upscale filter kernels,
// and FXAA - the passes that replaced the ReShade FX runtime at the owner's word
// ("Remove the Reshade entirely, let's just use this instead"). picture_fx.h holds the
// shaders (each judged under the real compiler); this file drives them.
//
// WHERE IT RUNS (fsr1.cpp's own path, extended):
//   the picture upright at its own size -> [DoF: down, H, V at half, apply at full] ->
//   [the kernel OR EASU+RCAS: the picture up to the size it is shown at] -> [FXAA, on
//   the scaled result] -> drawn as a screen SDL would draw.
// The chain keys on the picture's GL name + size, as frame generation's does: the same
// picture presented twice costs nothing the second time.
//
// THE SETTINGS (mh4u-app.ini [Graphics]; the panel's Picture page):
//   DofStrength = 0..100 (0 off), DofFocus = -100..100, UpscaleFilter = smooth|sharp|
//   nearest|catmull|mmpx|xbrz|anime4k|fsr1 (the row's order), Fxaa = on|off.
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
    float dof_strength = 0.0f;     // 0..1 (0: the chain's dof draws nothing)
    float dof_focus = 0.0f;        // -1..1
    int filter = 0;                // 0 smooth, 1 sharp, 2 nearest, 3 catmull, 4 mmpx, 5 xbrz, 6 anime4k (fsr1 stays fsr1.cpp's own row)
    bool fxaa = false;
};
struct Chain {
    Settings set;
    int tried = 0;   // 1 made, -1 refused (said once)
    GLuint prog_dof_down = 0, prog_dof_h = 0, prog_dof_v = 0, prog_dof_apply = 0;
    GLuint prog_fxaa = 0;
    GLuint prog_filter = 0;        // the chosen kernel (0: smooth - the plain draw)
    GLuint fbo = 0;
    GLint u_dp = -1, u_dz = -1, u_box = -1, u_fxaa_none = -1;
    Tex dof_half, dof_blur, dst;    // the half pair + the fxaa/filter output
    unsigned drawn = 0;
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

bool Setup() {
    if (g.tried) return g.tried > 0;
    g.tried = -1;
    const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major = 0, minor = 0;
    if (ver == nullptr || std::sscanf(ver, "OpenGL ES %d.%d", &major, &minor) != 2 || major < 3) {
        std::fprintf(stderr, "[Info] App: the picture chain needs OpenGL ES 3.0 (this context: %s)\n", ver ? ver : "?");
        return false;
    }
    // the DoF passes (made when strength > 0, but compiled once here either way: 4 programs)
    g.prog_dof_down = Link(kDofDown);
    g.prog_dof_h = Link(kDofBlur);
    g.prog_dof_v = Link(kDofBlur);
    g.prog_dof_apply = Link(kDofApply);
    g.prog_fxaa = Link(kFxaa);
    if (!g.prog_dof_down || !g.prog_dof_h || !g.prog_dof_v || !g.prog_dof_apply || !g.prog_fxaa) {
        std::fprintf(stderr, "[Info] App: the picture chain's programs could not be made\n");
        return false;
    }
    GLint t;
    t = glGetUniformLocation(g.prog_dof_h, "t"); (void)t;
    g.u_dp = glGetUniformLocation(g.prog_dof_h, "u_dp");
    g.u_dz = glGetUniformLocation(g.prog_dof_apply, "u_dz");
    g.u_box = glGetUniformLocation(g.prog_dof_apply, "u_box");
    glGenFramebuffers(1, &g.fbo);
    g.tried = 1;
    std::fprintf(stderr, "[Info] App: the picture chain ready (%s)\n", ver);
    return true;
}

// the filter kernels, one program per choice, made on demand
GLuint* filter_cache() {
    static GLuint made[7] = {};
    return made;
}
GLuint FilterProgram(int choice) {
    GLuint* made = filter_cache();
    if (choice < 1 || choice > 6) return 0;
    if (made[choice]) return made[choice];
    const char* src = nullptr;
    switch (choice) {
        case 1: src = kFSharpBilinear; break;
        case 2: src = kFNearest; break;
        case 3: src = kFCatmullRom; break;
        case 4: src = kFMmpx; break;
        case 5: src = kFXbrz; break;
        case 6: src = kFAnime4k; break;
    }
    GLuint p = src ? Link(src) : 0;
    if (p) made[choice] = p;
    else std::fprintf(stderr, "[Warning] App: the upscale filter %d's program could not be made: the screen is drawn smooth\n", choice);
    return p;
}

// the DoF chain: the picture blurred at half size and mixed back. src_name: the picture's
// GL texture (the upright one); out_name: the texture holding the result (g.dof_blur's
// target swapped: the apply draws INTO the picture-size output `out`).
bool DofPass(SDL_Renderer* renderer, GLuint src_name, GLuint dst_name, int pw, int ph,
             const float* boxes, int nboxes) {
    if (g.set.dof_strength <= 0.001f) return false;
    if (!Sized(renderer, g.dof_half, std::max(1, pw / 2), std::max(1, ph / 2)) ||
        !Sized(renderer, g.dof_blur, std::max(1, pw / 2), std::max(1, ph / 2)))
        return false;
    const int hw = g.dof_half.w, hh = g.dof_half.h;
    // 1. down
    glUseProgram(g.prog_dof_down);
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.dof_half.name, 0);
    glViewport(0, 0, hw, hh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src_name);
    glUniform1i(glGetUniformLocation(g.prog_dof_down, "t"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    // 2. horizontal then vertical (the same source, the axis uniform flipped)
    for (int axis = 0; axis < 2; ++axis) {
        glUseProgram(g.prog_dof_h);
        glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                               axis == 0 ? g.dof_blur.name : g.dof_half.name, 0);
        glViewport(0, 0, hw, hh);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, axis == 0 ? g.dof_half.name : g.dof_blur.name);
        glUniform1i(glGetUniformLocation(g.prog_dof_h, "t"), 0);
        glUniform4f(g.u_dp, axis == 0 ? 1.0f : 0.0f, 2.0f, 0.0f, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    // 3. the apply, at the picture's own size, into the caller's destination
    glUseProgram(g.prog_dof_apply);
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst_name, 0);
    glViewport(0, 0, pw, ph);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src_name);
    glUniform1i(glGetUniformLocation(g.prog_dof_apply, "t"), 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g.dof_blur.name);
    glUniform1i(glGetUniformLocation(g.prog_dof_apply, "t_blur"), 1);
    glActiveTexture(GL_TEXTURE0);
    glUniform4f(g.u_dz, g.set.dof_strength, g.set.dof_focus, (float)nboxes, 0.0f);
    if (g.u_box >= 0)
        for (int i = 0; i < nboxes && i < 7; ++i) glUniform4fv(g.u_box + i, 1, boxes + i * 4);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    return true;
}

}  // namespace

void picture_fx_set(float dof_strength, float dof_focus, int filter, bool fxaa) {
    Settings want{std::clamp(dof_strength, 0.0f, 1.0f), std::clamp(dof_focus, -1.0f, 1.0f),
                  std::clamp(filter, 0, 6), fxaa};
    if (want.dof_strength != g.set.dof_strength || want.filter != g.set.filter ||
        want.fxaa != g.set.fxaa || want.dof_focus != g.set.dof_focus) {
        static bool said = false;
        if (!said) {
            std::fprintf(stderr, "[Info] App: the picture chain set: dof %.0f%% (focus %+.0f), filter %d, fxaa %s\n",
                         want.dof_strength * 100.0f, want.dof_focus * 100.0f, want.filter, want.fxaa ? "on" : "off");
            said = true;
        }
    }
    g.set = want;
    g.prog_filter = FilterProgram(g.set.filter);
}

// THE DEPTH OF FIELD, drawn into `view`'s own upright picture before the scale: the
// picture is drawn upright by the caller (fsr1.cpp) into its texture; this reads that
// texture and writes the blurred result into out (a picture-size texture of the caller's).
GLuint picture_fx_dof(SDL_Renderer* renderer, GLuint src_name, GLuint dst_name, int pw, int ph,
                      const float* boxes, int nboxes) {
    if (g.set.dof_strength <= 0.001f || !Setup()) return 0;
    return DofPass(renderer, src_name, dst_name, pw, ph, boxes, nboxes) ? dst_name : 0;
}

// FXAA on the scaled result (fsr1.cpp's `out`), in place into `dst_name`.
bool picture_fx_fxaa(SDL_Renderer* renderer, GLuint src_name, GLuint dst_name, int w, int h) {
    if (!g.set.fxaa || !Setup()) return false;
    if (!Sized(renderer, g.dst, w, h)) return false;
    glUseProgram(g.prog_fxaa);
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.dst.name, 0);
    glViewport(0, 0, w, h);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src_name);
    glUniform1i(glGetUniformLocation(g.prog_fxaa, "t"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    return true;   // (the caller draws g.dst's texture: picture_fx_fxaa_texture())
}

SDL_Texture* picture_fx_fxaa_texture() { return g.dst.sdl; }

// the chosen kernel program (0: smooth - the caller draws as before)
GLuint picture_fx_filter_program(int choice) {
    if (choice <= 0 || !Setup()) return 0;
    return FilterProgram(choice);
}

void picture_fx_reset() {
    Free(g.dof_half), Free(g.dof_blur), Free(g.dst);
    if (g.fbo) glDeleteFramebuffers(1, &g.fbo);
    g = Chain{};
    // (the kernel programs' static cache too: the context went with them)
    for (int i = 1; i <= 6; ++i) filter_cache()[i] = 0;
}
