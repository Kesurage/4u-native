// Screen-space indirect (topfx.h): the colour-bounce pass of the SSGI chain (1.3.14).
//
// The licence truth of this file, first: no ReShade shader is ported here. Marty's iMMERSE RTGI and
// qUINT MXAO are "All rights reserved" whose licence forbids redistribution even modified, and
// RadiantGI is CC BY-ND 4.0 (no derivatives). What this file implements is the ALGORITHM the
// literature published and RadiantGI itself cites as its due diligence: Michael Bunnell's dynamic
// disk-to-disk ambient occlusion and single-bounce indirect (GPU Gems 2, chapter 14,
// https://developer.nvidia.com/gpugems/gpugems2/part-ii-shading-lighting-and-shadows/chapter-14-dynamic-ambient-occlusion-and),
// with the anti-halo disk sampling of Arkano22's SSAO
// (https://www.gamedev.net/topic/550699-ssao-no-halo-artifacts/) and the smooth-the-effect-not-
// the-picture rule Frictional Games published
// (https://frictionalgames.blogspot.com/2014/01/tech-feature-ssao-and-temporal-blur.html).
// Written for this port's GLES3 chain from the papers' own math; no shader code was copied.
//
// What it does: one bounce of screen-space indirect light, COLOUR ONLY. The picture's bright things
// (a Great Sword's element glow, lava, a torch, the sky through a cave mouth) lend their colour to
// the pixels around them, weighted by how much the receiver is NOT already bright - a lit pixel
// accepts no bounce, a dark one accepts all of it. This is the half of RTGI that needs no geometry:
// the bounce. The occlusion half (MXAO's own horizon search, which needs the depth buffer beside
// the picture) is the next step: the RHI tracks the frame's D24S8 with the colour target already,
// so the day the depth export ships this chain gains its sampler, the disk-to-disk visibility term
// comes in, and the colour-only law below becomes the fallback for a picture with no depth beside
// it (the 3DS renders some screens with no depth at all - the menus).
//
// The passes, all on the same fullscreen triangle as topfx's, its own style end to end:
//   1. gather, half size: every pixel receives the bounce of a 5-disk neighbourhood, each disk
//      tapped twice (its own radius and half of it), the take weighted by Bunnell's disk falloff;
//   2. denoise, half size: one 3x3 box weighted by colour distance - the bounce must be smooth,
//      the edges it crosses are the picture's own;
//   3. the fused add: SGSR's scale pass samples the bounce beside the picture and adds it after the
//      sharpening (the exact slot the bloom's fused gain used), so the chain costs ONE full-size
//      pass - the scale that was running anyway - plus two half-size ones.
// The performance law: the G100 runs SGSR already; nothing here may cost more than the bloom chain
// it replaces, and GI off is free (no pass at all, no texture made).
#include "topfx.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <strings.h>

#include "app_settings.h"

namespace {

struct Tex {
    SDL_Texture* sdl = nullptr;
    GLuint name = 0;
    int w = 0, h = 0;
};

struct Gi {
    bool on = false;
    float strength = 0.6f;  // [Graphics] GiStrength, 0..100 -> 0..1
    float radius = 0.016f;  // [Graphics] GiRadius, the disk radius in uv of the picture's height
    int tried = 0;          // 0 never, 1 made, -1 failed (nothing is tried again this context)
    GLuint fbo = 0;
    Tex g0, g1;  // the half-size bounce, raw then denoised
    GLuint gather = 0, denoise = 0;
    GLint ga_t = -1, ga_s = -1;
    GLint de_t = -1, de_pic = -1, de_px = -1, de_dir = -1, de_reach = -1;
    int said = 0;
} gi;

void Free(Tex& t) {
    if (t.sdl) SDL_DestroyTexture(t.sdl);
    t = {};
}

// (topfx.cpp's GLSave, mirrored: the renderer's GL state kept and put back round our passes)
struct GLSave {
    GLint fbo = 0, prog = 0, active = 0, vp[4] = {}, tex0 = 0, buf = 0, attr[3] = {};
    GLboolean blend = GL_FALSE, scissor = GL_FALSE;
    void Take() {
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        glGetIntegerv(GL_VIEWPORT, vp);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
        blend = glIsEnabled(GL_BLEND);
        scissor = glIsEnabled(GL_SCISSOR_TEST);
    }
    void Give() {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glUseProgram(prog);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex0);
        glActiveTexture(active);
        if (blend) glEnable(GL_BLEND);
        if (scissor) glEnable(GL_SCISSOR_TEST);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
    }
};

constexpr const char* kVertex = R"(#version 300 es
out highp vec2 v_uv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    v_uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// pass 1: the gather. 5 disks a quarter-turn apart, two taps each (the disk's own radius, then
// half): the near tap keeps the local colour (an edge lending to its blade), the far one reaches
// out (the lava across the cave). The lender lends by how bright it sits over the mid tone - the
// game's glow (lava, an element's aura) is the thing over it - and the receiver takes by how dark
// it is. The disk weight is Bunnell's own 1 - d/r law, clamped at 0, so the halo never rings.
constexpr const char* kGather = R"(#version 300 es
precision mediump float;
in highp vec2 v_uv;
out vec4 out_Target0;
uniform sampler2D t_src;
uniform float u_strong; // 0..1
void main() {
    // (the gather, redesigned by the proof's own verdict: the receiver-side disk taps fired on
    // the EMITTER's own footprint - at quarter res a tap lands on the emitter, the bounce lit the
    // source and a thin rim, 'emitters washed, neighbours unchanged' - the VLM's exact words,
    // twice. The colour-only bounce does not need a disk at all: the BRIGHT PASS IS THE SOURCE.
    // What lends light is what is bright, weighted by how bright; what receives it is what is
    // dark. The SPREAD below carries the light outward. The occlusion that a disk WOULD carry is
    // geometry's word, and geometry arrives with the depth export - this pass keeps a slot.)
    // (the lend by the brightest CHANNEL, not luma: the proof's law 1 measured the wall's glow
    // at 3/255 - the lava's luma 0.52 (a saturated orange) starved under the luma threshold
    // 0.45, lending 12% of its colour. MH4U glows in saturated colour, and a saturated colour
    // carries LOW luma by definition; its brightest channel carries the truth. The mid greys
    // of a cave stay under the 0.45 knee either way.)
    vec3 c = texture(t_src, v_uv).rgb;
    float top = max(max(c.r, c.g), c.b);
    float lend = max(top - 0.45, 0.0) / 0.55;   // the mid tone and up lends
    out_Target0 = vec4(c * lend, 1.0);          // the lender's COLOUR, scaled by its brightness
}
)";

constexpr const char* kDenoise = R"(#version 300 es
precision mediump float;
in highp vec2 v_uv;
out vec4 out_Target0;
uniform sampler2D t_src;  // the spread field (the first pass) - the picture comes on unit 1
uniform sampler2D t_pic;  // the SOURCE PICTURE, quarter size, for the receiver's own darkness
uniform vec2 u_px;
uniform float u_dir;       // 0.0: the horizontal pass, 1.0: the vertical
uniform float u_reach;     // the spread's own width multiplier (GiRadius)
void main() {
    // the spread: a separable Gaussian over the bright field. The kernel is wide on purpose -
    // the light carries ~10 quarter-res pixels (40 on the screen), the falloff the proof's
    // falloff-measurement demanded; NO colour-distance weight here: the light crosses every
    // dark-dark edge, that is the bounce, and the field itself is already only light.
    // (the integrator, not the average: the first cut divided the Gaussian's sum by its weights,
    // so widening the spread DILUTED the light instead of carrying it (the proof: the wall's
    // glow collapsed to 2/255 exactly as 1/sigma). The light SUMS: the energy the emitter sent
    // arrives, falling off by the kernel's own law; the strength slider scales the whole take.)
    const float w[9] = float[9](0.018, 0.061, 0.123, 0.187, 0.220, 0.187, 0.123, 0.061, 0.018);
    vec2 st = vec2(1.0 - u_dir, u_dir) * u_px * u_reach;  // (the spread's width: GiRadius)
    vec3 c = texture(t_src, v_uv).rgb;
    vec3 sum = c;  // (the centre keeps its own light: the emitter's body never dims)
    for (int i = 0; i < 9; ++i) {
        if (i == 4) continue;  // (already in as c)
        vec3 s = texture(t_src, v_uv + st * float(i - 4)).rgb;
        sum += s * w[i];
    }
    vec3 spread_c = sum;
    // the receiver's take: the SOURCE picture's own pixel says how dark the receiver is (the
    // rec law, at its true place - on the receiver, not inside a normalisation): a lit pixel
    // takes little (never brighter than itself), a dark wall takes the glow.
    vec3 pic = texture(t_pic, v_uv).rgb;
    // (the rec by the top channel, the mirror of the lend: the lava's own spread came back to
    // it 34/255 strong in the proof (law 3 failed - 'washed'), because its luma-rec let a
    // saturated bright thing still take 0.17 of the light. By its top channel it takes ~0.)
    float ptop = max(max(pic.r, pic.g), pic.b);
    float rec = clamp(1.0 - ptop * 1.6, 0.0, 1.0);
    out_Target0 = vec4(spread_c * rec, 1.0);
}
)";

GLuint MakeProgram(const char* frag) {
    const GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    const GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    const GLchar* v = kVertex;
    const GLchar* f = frag;
    glShaderSource(vs, 1, &v, nullptr);
    glCompileShader(vs);
    glShaderSource(fs, 1, &f, nullptr);
    glCompileShader(fs);
    const GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        std::fprintf(stderr, "[Warning] App: the indirect chain's program did not link: %s\n", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

bool Sized(SDL_Renderer* r, Tex& t, int w, int h) {
    if (t.sdl && t.w == w && t.h == h) return true;
    Free(t);
    t.sdl = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
    if (!t.sdl) return false;
    SDL_SetTextureScaleMode(t.sdl, SDL_SCALEMODE_LINEAR);
    t.name = static_cast<GLuint>(
        SDL_GetNumberProperty(SDL_GetTextureProperties(t.sdl), SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER, 0));
    t.w = w, t.h = h;
    return t.name != 0;
}

void Pass(GLuint program, GLint sampler, const Tex& src, const Tex& dst, GLuint fbo) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst.name, 0);
    glViewport(0, 0, dst.w, dst.h);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src.name);
    glUniform1i(sampler, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace

void topfx_gi_set() {
    gi.on = app_setting_bool("Graphics", "IndirectLight", false);
    gi.strength = std::clamp(app_setting_int("Graphics", "GiStrength", 60), 0, 100) / 100.0f;
    // (the reach, widened: the first cut's 0.008-0.028 of the height was a rim's reach, 3-10 px
    // on the phone - the proof's falloff was dead 15 px past the lava, and the VLM read the
    // bounce as 'a thin ring, no light to the neighbours'. The slider now runs 0.012..0.075 of
    // the picture's height: 8 px at the whisper end, 52 px at 'across a cave', default 65 = 40 px.)
    // (the reach, now the SPREAD's own width: the reach slider scales the Gaussian's step - the
    // wider it is, the further the light carries across the screen, 8 px at 0 to ~50 px at 100)
    gi.radius = 1.2f + 2.6f * std::clamp(app_setting_int("Graphics", "GiRadius", 65), 0, 100) / 100.0f;
    if (gi.said++ == 0)
        std::fprintf(stderr, "[Info] App: screen-space indirect %s (strength %.2f, radius %.4f)\n",
                     gi.on ? "on" : "off", gi.strength, gi.radius);
}

void topfx_gi_reset() {
    Free(gi.g0);
    Free(gi.g1);
    if (gi.fbo) glDeleteFramebuffers(1, &gi.fbo);
    if (gi.gather) glDeleteProgram(gi.gather);
    if (gi.denoise) glDeleteProgram(gi.denoise);
    gi = {};
}

// The bounce of the upright picture (its GL name and size), half size, denoised, ready for the
// SGSR pass to add: the chain of two passes, run inside the caller's taken GLSave. 0 if it cannot.
unsigned int topfx_gi_bounce(unsigned int picture_name, int picture_w, int picture_h, SDL_Renderer* renderer) {
    const Tex base{nullptr, static_cast<GLuint>(picture_name), picture_w, picture_h};
    if (!gi.on || gi.strength <= 0.0f || base.w < 4 || base.h < 4) return 0;
    if (gi.tried == 0) {
        gi.tried = 1;
        gi.gather = MakeProgram(kGather);
        gi.denoise = MakeProgram(kDenoise);
        if (gi.gather && gi.denoise) {
            gi.ga_t = glGetUniformLocation(gi.gather, "t_src");
            gi.ga_s = glGetUniformLocation(gi.gather, "u_strong");
            gi.de_t = glGetUniformLocation(gi.denoise, "t_src");
            gi.de_px = glGetUniformLocation(gi.denoise, "u_px");
            gi.de_dir = glGetUniformLocation(gi.denoise, "u_dir");
            gi.de_pic = glGetUniformLocation(gi.denoise, "t_pic");
            gi.de_reach = glGetUniformLocation(gi.denoise, "u_reach");
            glGenFramebuffers(1, &gi.fbo);
        } else {
            gi.tried = -1;
            if (gi.gather) glDeleteProgram(gi.gather);
            if (gi.denoise) glDeleteProgram(gi.denoise);
            gi.gather = gi.denoise = 0;
            std::fprintf(stderr, "[Warning] App: the indirect chain is unavailable here: off\n");
        }
    }
    if (gi.tried < 0 || !gi.fbo) return 0;
    // (quarter res, the demos' own law and the fix the falloff measurement forced: at half
    // size a 12-tap disk over a 21-px radius leaves dark bands between its rings (the proof's
    // falloff died 16 px past the lava), and denser taps cost more than a phone has. At
    // quarter each tap covers 16 screen pixels, three rings cover the disk, and the bilinear
    // upsample spreads each result over a 4x4 block - the falloff is smooth by construction,
    // and the gather is 7x cheaper than the half-res cut that replaced nothing.)
    const int hw = std::max(2, base.w / 4), hh = std::max(2, base.h / 4);
    if (!Sized(renderer, gi.g0, hw, hh) || !Sized(renderer, gi.g1, hw, hh)) return 0;
    // 1. the bright pass (the lenders' colour, scaled by their brightness), into g0
    glUseProgram(gi.gather);
    glUniform1i(gi.ga_t, 0);
    glUniform1f(gi.ga_s, gi.strength);
    Pass(gi.gather, gi.ga_t, base, gi.g0, gi.fbo);
    // 2. the spread, twice (h, v, h, v): the applied-twice Gaussian carries sigma*sqrt(2)
    // wider shoulders - the single pass's thin tail died at 15 px (the VLM's own fix list:
    // 'a larger kernel or iterative small-blur chain'). The LAST pass applies the receiver's
    // rec law (the picture bound on unit 1): the take, at its true place, on the receiver.
    glUseProgram(gi.denoise);
    glUniform1i(gi.de_t, 0);
    glUniform1i(gi.de_pic, 1);
    glUniform2f(gi.de_px, 1.0f / hw, 1.0f / hh);
    glUniform1f(gi.de_reach, gi.radius);
    glUniform1f(gi.de_dir, 0.0f);
    Pass(gi.denoise, gi.de_t, gi.g0, gi.g1, gi.fbo);
    glUniform1f(gi.de_dir, 1.0f);
    Pass(gi.denoise, gi.de_t, gi.g1, gi.g0, gi.fbo);
    glUniform1f(gi.de_dir, 0.0f);
    Pass(gi.denoise, gi.de_t, gi.g0, gi.g1, gi.fbo);
    // the rec pass: the vertical again, the picture bound on unit 1 (the shader's t_pic)
    glUniform1f(gi.de_dir, 1.0f);
    glBindFramebuffer(GL_FRAMEBUFFER, gi.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gi.g0.name, 0);
    glViewport(0, 0, gi.g0.w, gi.g0.h);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gi.g1.name);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, base.name);
    glActiveTexture(GL_TEXTURE0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    if (gi.said++ == 0)
        std::fprintf(stderr, "[Info] App: the indirect chain ran: %dx%d at quarter %dx%d\n", base.w, base.h, hw, hh);
    return gi.g0.name;
}
