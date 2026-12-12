// FSR 1 for the top screen (fsr1.h).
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
constexpr const char* kEasu = R"(#version 300 es
precision highp float;
precision highp int;
uniform highp sampler2D t;
uniform highp sampler2D t_bloom;  // (1.1.2) the bloom's half-size result, or none (u_gain 0)
uniform float u_gain;             // (1.1.2) the bloom's strength, 0: the sampler not read
uniform vec4 u_con0;  // FsrEasuCon's first: the picture's size over the target's, and half of it less a half
out vec4 o;
float rcp_lo(float a) { return uintBitsToFloat(0x7ef07ebbu - floatBitsToUint(a)); }
float rsq_lo(float a) { return uintBitsToFloat(0x5f347d74u - (floatBitsToUint(a) >> 1u)); }
ivec2 hi;
vec3 at(ivec2 p) { return texelFetch(t, clamp(p, ivec2(0), hi), 0).rgb; }
vec3 bloom(ivec2 p) {  // (1.1.2) the bloom at this texel, sampled from its half-size picture (a bilinear tap: the
    // chain's taps were; the bloom is a soft halo, a half-size copy of it loses nothing the eye sees).
    // (1.1.3) the half-size mapping: source pixel p is bloom texel p/2, uv (p/2 + a half) over the bloom's size.
    // (1.1.2 had (p + 0.5) over the bloom's own size: every tap twice as far as it should be, the halo off toward
    // the corner - the picture's top left would glow, the wrong place)
    vec2 uv = (vec2(p) * 0.5 + 0.5) / vec2(textureSize(t_bloom, 0));
    return texture(t_bloom, uv).rgb * u_gain;
}
float luma(vec3 c) { return c.b * 0.5 + (c.r * 0.5 + c.g); }
void tap(inout vec3 ac, inout float aw, vec2 off, vec2 dir, vec2 len, float lob, float clp, vec3 c) {
    vec2 v = vec2(off.x * dir.x + off.y * dir.y, off.x * -dir.y + off.y * dir.x) * len;
    float d2 = min(v.x * v.x + v.y * v.y, clp);
    float wb = 2.0 / 5.0 * d2 - 1.0, wa = lob * d2 - 1.0;
    wb *= wb;
    wa *= wa;
    wb = 25.0 / 16.0 * wb - (25.0 / 16.0 - 1.0);
    float w = wb * wa;
    ac += c * w;
    aw += w;
}
void set(inout vec2 dir, inout float len, float w, float la, float lb, float lc, float ld, float le) {
    float dc = ld - lc, cb = lc - lb;
    float lenx = rcp_lo(max(abs(dc), abs(cb)));
    float dirx = ld - lb;
    dir.x += dirx * w;
    lenx = clamp(abs(dirx) * lenx, 0.0, 1.0);
    lenx *= lenx;
    len += lenx * w;
    float ec = le - lc, ca = lc - la;
    float leny = rcp_lo(max(abs(ec), abs(ca)));
    float diry = le - la;
    dir.y += diry * w;
    leny = clamp(abs(diry) * leny, 0.0, 1.0);
    leny *= leny;
    len += leny * w;
}
void main() {
    hi = textureSize(t, 0) - 1;
    vec2 pp = floor(gl_FragCoord.xy) * u_con0.xy + u_con0.zw;
    vec2 fp = floor(pp);
    pp -= fp;
    ivec2 f0 = ivec2(fp);
    //    b c
    //  e f g h
    //  i j k l
    //    n o
    vec3 b = at(f0 + ivec2(0, -1)), c = at(f0 + ivec2(1, -1));
    vec3 e = at(f0 + ivec2(-1, 0)), f = at(f0), g = at(f0 + ivec2(1, 0)), h = at(f0 + ivec2(2, 0));
    vec3 i = at(f0 + ivec2(-1, 1)), j = at(f0 + ivec2(0, 1)), k = at(f0 + ivec2(1, 1)), l = at(f0 + ivec2(2, 1));
    vec3 n = at(f0 + ivec2(0, 2)), q = at(f0 + ivec2(1, 2));
    float bL = luma(b), cL = luma(c), eL = luma(e), fL = luma(f), gL = luma(g), hL = luma(h);
    float iL = luma(i), jL = luma(j), kL = luma(k), lL = luma(l), nL = luma(n), oL = luma(q);
    vec2 dir = vec2(0.0);
    float len = 0.0;
    set(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);
    set(dir, len, pp.x * (1.0 - pp.y), cL, fL, gL, hL, kL);
    set(dir, len, (1.0 - pp.x) * pp.y, fL, iL, jL, kL, nL);
    set(dir, len, pp.x * pp.y, gL, jL, kL, lL, oL);
    vec2 dir2 = dir * dir;
    float dirr = dir2.x + dir2.y;
    bool zro = dirr < 1.0 / 32768.0;
    dirr = rsq_lo(dirr);
    dirr = zro ? 1.0 : dirr;
    dir.x = zro ? 1.0 : dir.x;
    dir *= vec2(dirr);
    len = len * 0.5;
    len *= len;
    float stretch = (dir.x * dir.x + dir.y * dir.y) * rcp_lo(max(abs(dir.x), abs(dir.y)));
    vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
    float clp = rcp_lo(lob);
    vec3 min4 = min(min(f, g), min(j, k));
    vec3 max4 = max(max(f, g), max(j, k));
    vec3 ac = vec3(0.0);
    float aw = 0.0;
    tap(ac, aw, vec2(0.0, -1.0) - pp, dir, len2, lob, clp, b);
    tap(ac, aw, vec2(1.0, -1.0) - pp, dir, len2, lob, clp, c);
    tap(ac, aw, vec2(-1.0, 1.0) - pp, dir, len2, lob, clp, i);
    tap(ac, aw, vec2(0.0, 1.0) - pp, dir, len2, lob, clp, j);
    tap(ac, aw, vec2(0.0, 0.0) - pp, dir, len2, lob, clp, f);
    tap(ac, aw, vec2(-1.0, 0.0) - pp, dir, len2, lob, clp, e);
    tap(ac, aw, vec2(1.0, 1.0) - pp, dir, len2, lob, clp, k);
    tap(ac, aw, vec2(2.0, 1.0) - pp, dir, len2, lob, clp, l);
    tap(ac, aw, vec2(2.0, 0.0) - pp, dir, len2, lob, clp, h);
    tap(ac, aw, vec2(1.0, 0.0) - pp, dir, len2, lob, clp, g);
    tap(ac, aw, vec2(1.0, 2.0) - pp, dir, len2, lob, clp, q);
    tap(ac, aw, vec2(0.0, 2.0) - pp, dir, len2, lob, clp, n);
    vec3 res = min(max4, max(min4, ac * (1.0 / aw)));
    // (1.1.2) the bloom added as the picture is scaled (the old chain's combine and copy-back passes, both the picture's
    // full size, gone; a tap into the half-size bloom picture is a fraction of one of them). Added after EASU's clamp:
    // the glow is meant to lay over the sharpened picture, not be sharpened or clipped by it. The source texel is pp
    // (floor of it above), the same place the 12 taps read; the bloom is sampled from its half-size copy of the same
    // picture, so the halo lands where its bright part is.
    if (u_gain > 0.0) res = min(res + bloom(ivec2(fp)), vec3(1.0));
    o = vec4(res, 1.0);
}
)";
constexpr const char* kRcas = R"(#version 300 es
precision highp float;
precision highp int;
uniform highp sampler2D t;
uniform float u_sharp;  // FsrRcasCon's: exp2(-stops)
out vec4 o;
#define FSR_RCAS_LIMIT (0.25 - (1.0 / 16.0))
float rcp_med(float a) { float b = uintBitsToFloat(0x7ef19fffu - floatBitsToUint(a)); return b * (-b * a + 2.0); }
void main() {
    ivec2 sp = ivec2(gl_FragCoord.xy), hi = textureSize(t, 0) - 1;
    vec3 b = texelFetch(t, clamp(sp + ivec2(0, -1), ivec2(0), hi), 0).rgb;
    vec3 d = texelFetch(t, clamp(sp + ivec2(-1, 0), ivec2(0), hi), 0).rgb;
    vec3 e = texelFetch(t, sp, 0).rgb;
    vec3 f = texelFetch(t, clamp(sp + ivec2(1, 0), ivec2(0), hi), 0).rgb;
    vec3 h = texelFetch(t, clamp(sp + ivec2(0, 1), ivec2(0), hi), 0).rgb;
    vec3 mn4 = min(min(min(b, d), f), h);
    vec3 mx4 = max(max(max(b, d), f), h);
    vec3 hitmin = min(mn4, e) / max(4.0 * mx4, vec3(1e-6));
    vec3 hitmax = (1.0 - max(mx4, e)) / min(4.0 * mn4 - 4.0, vec3(-1e-6));
    vec3 lobe3 = max(-hitmin, hitmax);
    float lobe = max(-FSR_RCAS_LIMIT, min(max(max(lobe3.r, lobe3.g), lobe3.b), 0.0)) * u_sharp;
    float rcpl = rcp_med(4.0 * lobe + 1.0);
    o = vec4((lobe * b + lobe * d + lobe * h + lobe * f + e) * rcpl, 1.0);
}
)";

struct Tex {
    SDL_Texture* sdl = nullptr;
    GLuint name = 0;
    int w = 0, h = 0;
};
struct State {
    bool on = false;
    float sharpness = 0.8f;
    int tried = 0;  // 1 the programs are made, -1 they can't be (said once)
    GLuint easu = 0, rcas = 0, fbo = 0;
    GLint easu_con0 = -1, easu_t = -1, rcas_sharp = -1, rcas_t = -1;
    // (1.1.2) the bloom's add fused into EASU: the half-size bloom result (topfx's chain, topfx_bloom_only) and its
    // gain, so the combine and the copy-back passes of the old chain (two full-size passes, the bloom's cost the
    // player felt: "turning on bloom from the main side just tanks fps") are gone - EASU adds the bloom as it scales.
    GLint easu_bloom = -1, easu_gain = -1;
    Tex bloom;  // (null: none - the bloom off, or its chain could not be made)
    Tex up, mid, out;
    int filter = 0;   // (2.3.0) the Upscale filter row's kernel (0: EASU as before; 1: sharp bilinear - the others removed)
    unsigned drawn = 0;
} g;

GLuint Compile(GLenum kind, const char* text) {
    GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &text, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        std::fprintf(stderr, "[Warning] App: FSR 1's shader: %s\n", log);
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
            std::fprintf(stderr, "[Warning] App: FSR 1's program: %s\n", log);
            glDeleteProgram(p);
            p = 0;
        }
    }
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return p;
}
bool Setup() {
    if (g.tried) return g.tried > 0;
    g.tried = -1;
    const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major = 0, minor = 0;
    if (ver == nullptr || std::sscanf(ver, "OpenGL ES %d.%d", &major, &minor) != 2 || major < 3) {
        std::fprintf(stderr, "[Info] App: FSR 1 needs OpenGL ES 3.0 (this context: %s): the top screen is scaled as before\n",
                     ver ? ver : "?");
        return false;
    }
    g.easu = Link(kEasu);
    g.rcas = Link(kRcas);
    if (!g.easu || !g.rcas) {
        std::fprintf(stderr, "[Info] App: FSR 1's shaders could not be made: the top screen is scaled as before\n");
        return false;
    }
    g.easu_con0 = glGetUniformLocation(g.easu, "u_con0"), g.easu_t = glGetUniformLocation(g.easu, "t");
    g.easu_bloom = glGetUniformLocation(g.easu, "t_bloom"), g.easu_gain = glGetUniformLocation(g.easu, "u_gain");
    g.rcas_sharp = glGetUniformLocation(g.rcas, "u_sharp"), g.rcas_t = glGetUniformLocation(g.rcas, "t");
    glGenFramebuffers(1, &g.fbo);
    g.tried = 1;
    std::fprintf(stderr, "[Info] App: FSR 1 ready (%s)\n", ver);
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
    if (on != g.on) std::fprintf(stderr, "[Info] App: FSR 1 %s\n", on ? "on (the top screen, when it is shown larger than its picture)" : "off");
    g.on = on;
    g.sharpness = std::clamp(sharpness, 0.0f, 1.0f);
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
    if (!(g.on || g_fxaa_on || (g.filter != 0 && scaled))) return false;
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
    GLuint bloom_tex = 0;
    float bloom_gain = 0.0f;
    if (!scaled) {  // (2.3.0) the no-scale path: FXAA alone, at the picture's own size.
        SDL_Texture* out_tex = g.up.sdl;
        if (g_fxaa_on && picture_fx_fxaa(renderer, g.up.name, pw, ph)) out_tex = picture_fx_fxaa_texture();
        SharedScreenView shown;
        shown.texture = out_tex;
        shown.top = true;
        shown.source = SDL_FRect{0, 0, static_cast<float>(pw), static_cast<float>(ph)};
        shown.width = pw, shown.height = ph;
        shared_screens_draw(shown, dst, win_w, win_h);
        if (g.drawn++ == 0)
            std::fprintf(stderr, "[Info] App: the picture chain: the top screen %dx%d shown at its own size (FXAA %s)\n",
                         pw, ph, g_fxaa_on ? "on" : "off");
        return true;
    }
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
    glUseProgram(g.easu);
    glUniform4f(g.easu_con0, static_cast<float>(pw) / dw, static_cast<float>(ph) / dh, 0.5f * pw / dw - 0.5f,
                0.5f * ph / dh - 0.5f);
    glUniform1i(g.easu_t, 0);
    glUniform1f(g.easu_gain, bloom_tex != 0 ? bloom_gain : 0.0f);
    if (bloom_tex != 0) glUniform1i(g.easu_bloom, 1);  // (unit 1: bound below; unit 0 in Pass)
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.mid.name, 0);
    glViewport(0, 0, g.mid.w, g.mid.h);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fx_src);   // (2.0.0) the FX-enhanced picture when the chain ran
    if (bloom_tex != 0) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, bloom_tex);
        glActiveTexture(GL_TEXTURE0);
    }
    glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    if (kernel == 0) {
    glUseProgram(g.rcas);
    glUniform1f(g.rcas_sharp, std::exp2(-(2.0f - 2.0f * g.sharpness)));
    Pass(g.rcas, g.rcas_t, g.mid, g.out);
    }
    // (2.2.0) FXAA on the scaled result, into the chain's own texture: the window's
    // shown picture becomes that one. Off: the out texture as before.
    SDL_Texture* shown_tex = nullptr;
    if (g_fxaa_on && picture_fx_fxaa(renderer, g.out.name, dw, dh))
        shown_tex = picture_fx_fxaa_texture();
    if (bloom_tex != 0) {  // (1.1.2: the bloom's sampler off unit 1 - the state back as it was)
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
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
    if (g.drawn++ == 0) std::fprintf(stderr, "[Info] App: FSR 1: the top screen %dx%d shown at %dx%d\n", pw, ph, dw, dh);
    return true;
}

void fsr1_reset() {
    g.up = g.mid = g.out = Tex{};  // (the textures went with the context: SDL makes its own again)
    g.easu = g.rcas = g.fbo = 0;
    g.tried = 0;
}
