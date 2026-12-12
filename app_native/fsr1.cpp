// The top screen's picture chain (fsr1.h). (2.4.0) FSR 1 IS GONE at the owner's word
// ("the fass or whatever barely does anything - remove it"): the EASU+RCAS passes never
// drew one pixel at the player's own settings (Upscale smooth, RenderScale 100 - the
// same dead-chain gate 2.3.0 found under the DoF and FXAA), so the row promised what
// never ran, and its shaders, its sharpness row and its bloom-add path are deleted, not
// parked. What this file draws now: the Sharp bilinear upscale kernel (the Upscale row)
// and FXAA - at any upscale setting, the 2.3.0 gate.
#include "fsr1.h"

#include "topfx.h"  // topfx_draw: the screen draw when FSR declines

#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "shared_screens.h"

#include "picture_fx.h"  // (2.2.0) the app's own chain; (2.3.0) the sharp-bilinear kernel + FXAA

namespace {

// AMD FidelityFX Super Resolution 1.0's ffx_fsr1.h (MIT), its 32-bit paths in GLSL ES 3.00, as the MHGU port's
// runtime/nvn/vulkan/shaders.c (fsr1_easu.frag, fsr1_rcas.frag) with the same numbers; the 12 taps read one by one
// (texelFetch: OpenGL ES 3.0 has no textureGather), clamped to the picture's edge.
constexpr const char* kVertex = R"(#version 300 es
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";
// (2.4.0) kEasu/kRcas (AMD's FSR 1 EASU+RCAS, MIT, the GLSL ES ports) REMOVED with
// the FSR 1 row: they never ran at the player's settings, and a scaler that never ran
// is not kept "just in case" - the owner's rule this round is "focus on what currently
// is available and can be better".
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
struct Tex {
    SDL_Texture* sdl = nullptr;
    GLuint name = 0;
    int w = 0, h = 0;
};
struct State {
    int tried = 0;  // 1 the chain's FBO is made, -1 it can't be (said once)
    GLuint fbo = 0;
    Tex up, mid, out;
    int filter = 0;   // (2.4.0) the Upscale filter row's kernel (0: smooth, 1: sharp bilinear; EASU is gone)
    unsigned drawn = 0;
} g;

bool Setup() {
    if (g.tried) return g.tried > 0;
    g.tried = -1;
    const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major = 0, minor = 0;
    if (ver == nullptr || std::sscanf(ver, "OpenGL ES %d.%d", &major, &minor) != 2 || major < 3) {
        std::fprintf(stderr, "[Info] App: the picture chain needs OpenGL ES 3.0 (this context: %s): the top screen is scaled as before\n",
                     ver ? ver : "?");
        return false;
    }
    // (2.4.0) the EASU/RCAS programs are gone with FSR 1; the kernel and FXAA programs
    // compile lazily in picture_fx.cpp when their rows ask for them. The FBO is ours.
    glGenFramebuffers(1, &g.fbo);
    g.tried = 1;
    std::fprintf(stderr, "[Info] App: the picture chain ready (%s)\n", ver);
    return true;
}
void Free(Tex& t) {
    if (t.sdl) SDL_DestroyTexture(t.sdl);
    t = Tex{};
}
// An SDL render target of w x h (its GL texture: the passes' input and output)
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
// One pass: `program` from `src` into `dst`, the whole of it
void Pass(GLuint program, GLint sampler, const Tex& src, const Tex& dst) {
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst.name, 0);
    glViewport(0, 0, dst.w, dst.h);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src.name);
    glUniform1i(sampler, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace

// (2.3.0) the app's own chain's settings, held for the draw: the kernel choice and
// FXAA. The DoF is gone at the owner's word ("it does nothing" - and it never could:
// the chain hung behind this file's FSR-1-only gate), and with it the HUD boxes it held.
float g_fxaa_on = false;
void fsr1_picture_chain(int filter, bool fxaa) {
    g_fxaa_on = fxaa;
    g.filter = filter == 1 ? 1 : 0;   // (the removed kernels read as 0: smooth)
}

void fsr1_set(bool on, float sharpness) {
    // (2.4.0) FSR 1 is gone; a no-op kept one version so any caller still reaching it
    // (an old start path) links and does nothing.
    (void)on, (void)sharpness;
}

bool fsr1_draw(SDL_Renderer* renderer, SharedScreenView& view, const SDL_FRect& dst, int win_w, int win_h) {
    // (2.3.0) THE GATE, FIXED: the chain used to run only with the FSR 1 row on (g.on),
    // so at the default Smooth - the player's own setting - the sharp-bilinear kernel and
    // FXAA never drew a pass, and the rows that fed them were dead ones. The chain runs
    // when ANY part of it is asked for now: the FSR 1 row (EASU+RCAS), the sharp-bilinear
    // kernel, or FXAA alone (which then works on the picture at its own size - the shown
    // size IS the picture's when no scaler runs).
    if (g.tried < 0 || (view.texture == nullptr && !view.target)) return false;
    const int pw = view.width, ph = view.height;
    if (pw <= 0 || ph <= 0) return false;
    int dw = static_cast<int>(std::lround(dst.w)), dh = static_cast<int>(std::lround(dst.h));
    // (2.2.0) THE PIXEL BREAK FIX: a shown size that is not a whole multiple of the
    // picture's puts every EASU/kernel sample on a fractional texel boundary - the
    // one-pixel wobble and shimmer at a lower 3D resolution. Snap to the nearest whole
    // multiple when one is within 2%: the mapping lands texel-centre to texel-centre,
    // the blocks stay blocks. (The window's rect is unchanged: this is the buffer the
    // picture is drawn INTO, then scaled to the window by the GPU's own filter.)
    if (pw > 0 && ph > 0) {
        const double rx = (double)dw / pw, ry = (double)dh / ph;
        const double sx = std::round(rx), sy = std::round(ry);
        if (std::abs(rx - sx) * pw <= std::max(2.0, pw * 0.02) && sx >= 1.0) dw = (int)lround(sx * pw);
        if (std::abs(ry - sy) * ph <= std::max(2.0, ph * 0.02) && sy >= 1.0) dh = (int)lround(sy * ph);
    }
    const bool scaled = dw > pw || dh > ph;   // (the picture shown larger than its own size)
    // (2.3.0) THE GATE, both halves of the bug fixed: the chain ran only with the FSR 1
    // row on AND only when the picture was shown larger - so at the Smooth default, or
    // at a 100 % 3D resolution, the sharp kernel and FXAA were dead rows whatever their
    // own switches said. Now: the FSR 1 row when there is a scale to do (EASU at the
    // picture's own size is a no-op), the sharp kernel the same, or FXAA at ANY setting
    // - at the picture's own size when no scaler runs, which is the one case the player
    // actually had (RenderScale 100: nothing ran, every row a dead one).
    if (!(g_fxaa_on || (g.filter != 0 && scaled))) return false;   // (2.4.0) FSR 1's own term is gone with it
    if (dw > 8192 || dh > 8192) return false;
    SDL_FlushRenderer(renderer);
    if (!Setup()) return false;
    if (!Sized(renderer, g.up, pw, ph) ||
        (scaled && (!Sized(renderer, g.mid, dw, dh) || !Sized(renderer, g.out, dw, dh)))) {
        std::fprintf(stderr, "[Warning] App: FSR 1's pictures (%dx%d to %dx%d) could not be made: scaled as before\n", pw, ph, dw, dh);
        Free(g.up), Free(g.mid), Free(g.out);
        g.tried = -1;
        return false;
    }
    // 0. the picture upright, at its own size (the window's own pass for it, into an SDL render target)
    SDL_Texture* before = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, g.up.sdl);
    shared_screens_draw_upright(view, pw, ph);
    SDL_SetRenderTarget(renderer, before);
    SDL_FlushRenderer(renderer);
    // (1.1.2) the bloom's half-size result, for EASU to add as it scales: the old path ran the whole chain back into the
    // upright picture first (a combine and a copy-back pass, both the picture's full size, on top of the quarter-res
    // chain - the fps the player lost turning the bloom on). Gain 0 or the bloom off: none made, nothing added.
    // (1.1.9) the tuned chain is gone: the bloom the picture carries is the game's own, drawn by the
    // engine inside the picture (mh4u.ini's bloom, the Engine bloom rows); EASU adds nothing.
    // (2.4.0) the bloom-add went with EASU (its only consumer); nothing here reads it
    // (2.4.0) the no-scale path lives in the kernel==0 branch below (one place, no dupe)
    // (the GL state SDL's renderer leaves, put back after the passes: SDL keeps its own copy of it)
    GLint fbo = 0, prog = 0, active = 0, vp[4] = {}, tex0 = 0, buf = 0, attr[3] = {};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buf);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    for (int i = 0; i < 3; ++i) glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &attr[i]);
    const GLboolean blend = glIsEnabled(GL_BLEND), scissor = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_BLEND), glDisable(GL_SCISSOR_TEST);
    for (int i = 0; i < 3; ++i) glDisableVertexAttribArray(i);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    GLuint fx_src = g.up.name;   // (2.3.0) the scale path's source: the upright copy
    // (2.3.0) the sharp-bilinear kernel (the Upscale row's own pass, one draw) - the only
    // kernel left; the five pixel-art ones are gone at the owner's word, and they were
    // dead by their own wiring anyway (the row that chose them set FSR 1 off, but this
    // whole path only ran with it on). RCAS skipped for it as for the others before.
    const GLuint kernel = picture_fx_filter_program(g.filter);
    if (kernel != 0) {
        glUseProgram(kernel);
        glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.out.name, 0);
        glViewport(0, 0, g.out.w, g.out.h);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, fx_src);
        glUniform1i(glGetUniformLocation(kernel, "t"), 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    if (kernel == 0) {
        // (2.4.0) no scaler runs (FSR 1 is gone; the row is Smooth or FXAA alone): the
        // shown picture is the upright copy itself - no mid, no out, no extra passes.
        SharedScreenView shown;
        shown.texture = g.up.sdl;
        shown.top = true;
        shown.source = SDL_FRect{0, 0, static_cast<float>(pw), static_cast<float>(ph)};
        shown.width = pw, shown.height = ph;
        if (g_fxaa_on && picture_fx_fxaa(renderer, g.up.name, pw, ph)) shown.texture = picture_fx_fxaa_texture();
        shared_screens_draw(shown, dst, win_w, win_h);
        if (g.drawn++ == 0)
            std::fprintf(stderr, "[Info] App: the picture chain: %dx%d shown at its own size (FXAA %s)\n",
                         pw, ph, g_fxaa_on ? "on" : "off");
        return true;
    }
    // (2.2.0; 2.4.0 the only scaler now) FXAA on the scaled result, into the chain's own
    // texture: the window's shown picture becomes that one. Off: the out texture.
    SDL_Texture* shown_tex = nullptr;
    if (g_fxaa_on && picture_fx_fxaa(renderer, g.out.name, dw, dh))
        shown_tex = picture_fx_fxaa_texture();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex0);
    glActiveTexture(active);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glUseProgram(prog);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    for (int i = 0; i < 3; ++i) attr[i] ? glEnableVertexAttribArray(i) : glDisableVertexAttribArray(i);
    blend ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
    scissor ? glEnable(GL_SCISSOR_TEST) : glDisable(GL_SCISSOR_TEST);
    // 3. drawn as a screen SDL would draw, at its size: the colour filter goes on it as on the game's own
    SharedScreenView shown;
    shown.texture = shown_tex ? shown_tex : g.out.sdl;   // (2.2.0) FXAA's texture when it ran
    shown.top = true;
    shown.source = SDL_FRect{0, 0, static_cast<float>(dw), static_cast<float>(dh)};
    shown.width = dw, shown.height = dh;
    shared_screens_draw(shown, dst, win_w, win_h);
    if (g.drawn++ == 0) std::fprintf(stderr, "[Info] App: the picture chain: the top screen %dx%d shown at %dx%d\n", pw, ph, dw, dh);
    return true;
}

void fsr1_reset() {
    g.up = g.mid = g.out = Tex{};  // (the textures went with the context: SDL makes its own again)
    g.fbo = 0;  // (2.4.0) the EASU/RCAS programs went with FSR 1
    g.tried = 0;
}
