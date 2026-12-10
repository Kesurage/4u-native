// Screen-space indirect (topfx.h): the CRCGI-derived chain (1.3.15).
//
// LICENCE AND PROVENANCE, the truth of this file: the algorithm ideas here are PORTED FROM
// CRCGI (Compensated Radiance Cascade SSGI), Copyright FlibbertigibbetLollygagger and
// contributors, https://github.com/FlibbertigibbetLollygagger/CRCGI-Compensated-Radiance-Cascade-SSGI,
// under that project's honour-based licence ("Use anything you want from this project to
// further your own projects"; what it forbids is ripping it off as a separate GI shader -
// this is not that: it is a port of the ideas into this port's own chain, with this notice
// as the credit). The ReShade FX source is 7,787 lines of cascades, probe tables,
// motion-vector history and a-trous denoise built around linear depth and HDR radiance;
// what ships here is the subset a phone's GLES3 chain can carry at quarter resolution,
// rewritten as this port's own passes on the topfx pattern:
//
//   - the deterministic probes: CRCGI's ProbeTableCore samples fixed probe positions with
//     merge weights by normal agreement - no random rays, the property the player named
//     ("cleaner, more temporally stable lighting with less noise"). Our gather walks fixed
//     interlocked rings - no jitter, no noise, no temporal history needed for stability;
//   - the geometry reconstruction: CRCGI's PS_Prep fits a plane through the depth window,
//     anchors on the minimum, rejects specks, derives the surface normal from the fit. Ours
//     carries the same structure on the field we have - the luma of the light, until the
//     depth twin ships (u_depth_on tells the shader which field it was given; nothing
//     pretends it is depth when it is not);
//   - the facing term: CRCGI's ProbeWeight weights a probe's contribution by how the tap's
//     surface faces the receiver. Ours projects the tap's fitted slope on the ray;
//   - the sky tint: CRCGI's SkyStateCalc samples the picture's bright far pixels for their
//     CHROMA and lights with it, not grey. Ours samples the top rows for the ambient term -
//     a sunset reads warm, a night reads cold.
//
// The receiver law (ours, from 1.3.14's bench work, kept): a lit thing takes nothing back -
// the take reads the receiver's own top channel.
//
// THE PASSES, all on topfx's fullscreen triangle, quarter size:
//   1. prep: the plane-fit slope field + the lenders' bright field;
//   2. gather: the fixed interlocked rings, each tap weighted by its own brightness (the
//      top channel - saturated colour is what MH4U glows in) and the facing term;
//   3. spread: the wide separable Gaussian, applied twice (the light carries ~45 px);
//   4. rec: the receiver's law (the take, on the receiver).
// The add is FUSED into the scale pass when a scaler runs (topfx.cpp); with none (fsr1,
// native, smooth - the paths the 1.3.14 toggle never reached), topfx_gi_add adds it back in
// place, one full-size pass into a twin the caller shows.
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
    float strength = 0.4f;  // [Graphics] GiStrength, 0..100 -> 0..1 (1.3.17: default 40, was 60)
    float reach = 1.5f;    // [Graphics] GiRadius: the spread's width multiplier (1.3.17: default
                           // 1.5, was 2.89 - the wide kernel spread the wrap so thin it read as
                           // 'the screen brighter, nothing else': measured +0.6/255 at a wall
                           // 40 px from lava, +0.1 on flat ground; 1.5 puts it where light falls)
    int tried = 0;          // 0 never, 1 made, -1 failed (nothing retried this context)
    GLuint fbo = 0;
    Tex g0, g1, up;         // the quarter buffers, and the full-size add twin
    GLuint prep = 0, gather = 0, spread = 0, rec = 0, add = 0;
    GLint pr_t = -1, pr_px = -1, pr_dep = -1;
    GLint ga_t = -1, ga_g = -1, ga_s = -1;
    GLint sp_t = -1, sp_px = -1, sp_dir = -1, sp_reach = -1, sp_asp = -1;
    GLint rc_sp = -1, rc_pic = -1;
    GLint ad_t = -1, ad_g = -1;
    int said = 0;
    // (1.3.17) the last bounce's source: GL name, width, height. The SAME picture drawn again
    // (framegen's made pictures, the second present of a 60 FPS frame on a 120 Hz screen)
    // reuses the twin instead of recomputing the chain - the 1.3.15/1.3.16 chain ran on EVERY
    // presented frame, and the player's log showed the cost: 28.6 FPS shown, p99 64.9 ms,
    // framegen's pictures 14.41 ms of GPU each and then off; and the real frames' fresh bounce
//    against the made pictures' stale one flickered. One picture, one bounce.
    GLuint stamp_name = 0;
    int stamp_w = 0, stamp_h = 0;
} gi;

void Free(Tex& t) {
    if (t.sdl) SDL_DestroyTexture(t.sdl);
    t = {};
}

// (topfx.cpp's GLSave, mirrored)
struct GLSave {
    GLint fbo = 0, prog = 0, active = 0, vp[4] = {}, tex0 = 0, tex1 = 0;
    GLboolean blend = GL_FALSE, scissor = GL_FALSE;
    void Take() {
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        glGetIntegerv(GL_VIEWPORT, vp);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
        glActiveTexture(GL_TEXTURE1);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
        glActiveTexture(active);
        blend = glIsEnabled(GL_BLEND);
        scissor = glIsEnabled(GL_SCISSOR_TEST);
    }
    void Give() {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glUseProgram(prog);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, tex1);
        glActiveTexture(active);
        if (blend) glEnable(GL_BLEND);
        if (scissor) glEnable(GL_SCISSOR_TEST);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
    }
};

constexpr const char* kVertex = R"(#version 310 es
out highp vec2 v_uv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    v_uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// ---- pass 1: the prep (CRCGI's PS_Prep, ported) ----
// CRCGI fits a plane through a PREP_W x PREP_W depth window, anchors on the minimum-depth
// pixel, rejects specks (a second fit on the nearest off-plane core pixel), writes the
// fitted plane's normal. Ours carries the structure on the field we have: the luma of the
// light until the depth twin ships (u_depth_on says which; the shader does not pretend).
// out: xy = the fitted slope (CRCGI's a, b), z = the anchor's field value, w = the lenders'
// bright pass (the top-channel lend, packed here to save a pass).
constexpr const char* kPrep = R"(#version 310 es
precision mediump float;
in highp vec2 v_uv;
out vec4 out_Target0;
uniform sampler2D t_src;
uniform vec2 u_px;         // one pixel of the quarter picture
uniform float u_depth_on;  // 0.0: the field is the light's luma (no depth twin yet); 1.0: the depth twin (R8)
float field(vec2 uv) {
    // (the depth twin's R8 arrives as the RED channel; the luma stand-in is the same dot -
    // the switch is honest: it names the field, it does not fake a depth reading)
    vec3 c = texture(t_src, uv).rgb;
    if (u_depth_on > 0.5) return c.r;
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}
void main() {
    // (1.3.16) CRCGI's PS_Prep structure on the field we have, rewritten WITHOUT a dynamic
    // index anywhere: the nine window fetches are named registers, the anchor is an if-chain
    // over the same rule (the FIRST minimum in the window's scan order - CRCGI's own pick),
    // the slopes the anchor's clamped central differences. Every array-indexed form of this
    // (z[k], the k loop) was a compile-and-run risk on the player's Mali: the driver
    // scalarises such loops and the result was the black screens of their 1.3.15 evening.
    // Semantically identical to the CPU proof (scripts/gi_proof_1315.py): the same anchor,
    // the same differences, the same packed bright pass.
    float z0 = field(v_uv + vec2(-u_px.x, -u_px.y));
    float z1 = field(v_uv + vec2( 0.0,     -u_px.y));
    float z2 = field(v_uv + vec2( u_px.x, -u_px.y));
    float z3 = field(v_uv + vec2(-u_px.x,  0.0));
    float z4 = field(v_uv);
    float z5 = field(v_uv + vec2( u_px.x,  0.0));
    float z6 = field(v_uv + vec2(-u_px.x,  u_px.y));
    float z7 = field(v_uv + vec2( 0.0,      u_px.y));
    float z8 = field(v_uv + vec2( u_px.x,  u_px.y));
    float zmin = min(min(min(z0, z1), min(z2, z3)), min(min(z4, z5), min(z6, min(z7, z8))));
    // the anchor: the first minimum in scan order (0, 1, 2, 3, 4, 5, 6, 7, 8 - the proof's own
    // loop, the cross-check's word: a chain that skipped the centre picked a wrong anchor in
    // 1217 of 19683 windows and the slopes with it; this one tests all nine in order)
    float za = zmin, zx1 = zmin, zx0 = zmin, zy1 = zmin, zy0 = zmin;
    if (z0 == zmin) { za = z0; zx0 = z0; zx1 = z1; zy0 = z0; zy1 = z3; }
    else if (z1 == zmin) { za = z1; zx0 = z0; zx1 = z2; zy0 = z1; zy1 = z4; }
    else if (z2 == zmin) { za = z2; zx0 = z1; zx1 = z2; zy0 = z2; zy1 = z5; }
    else if (z3 == zmin) { za = z3; zx0 = z3; zx1 = z5; zy0 = z0; zy1 = z6; }
    else if (z4 == zmin) { za = z4; zx0 = z3; zx1 = z5; zy0 = z1; zy1 = z7; }
    else if (z5 == zmin) { za = z5; zx0 = z3; zx1 = z5; zy0 = z2; zy1 = z8; }
    else if (z6 == zmin) { za = z6; zx0 = z6; zx1 = z7; zy0 = z3; zy1 = z6; }
    else if (z7 == zmin) { za = z7; zx0 = z6; zx1 = z8; zy0 = z4; zy1 = z7; }
    else { za = z8; zx0 = z7; zx1 = z8; zy0 = z5; zy1 = z8; }
    vec2 slope = vec2(zx1 - zx0, zy1 - zy0) * 0.5;
    // the lenders' bright pass, packed: the top channel (saturated colour is what MH4U glows
    // in; luma starved it, measured 3/255 before the top-channel fix)
    vec3 c = texture(t_src, v_uv).rgb;
    float top = max(max(c.r, c.g), c.b);
    out_Target0 = vec4(slope, za, max(top - 0.45, 0.0) / 0.55);
}
)";

constexpr const char* kGather = R"(#version 310 es
precision mediump float;
in highp vec2 v_uv;
out vec4 out_Target0;
uniform sampler2D t_src;   // the quarter picture
uniform sampler2D t_prep;  // the prep's slope field
uniform float u_strong;
void main() {
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int k = 0; k < 4; ++k) {
        float turn = float(k) / 4.0;
        for (int ring = 0; ring < 3; ++ring) {
            // (the fixed interlocked rings: 1.00 / 0.62 / 0.28 of the reach, the middle
            // turned an eighth, the near a sixteenth - no two taps share a ray, and there
            // is no jitter: deterministic, like CRCGI's probe positions)
            float rr = ring == 0 ? 1.00 : ring == 1 ? 0.62 : 0.28;
            float tw = ring == 0 ? 0.000 : ring == 1 ? 0.125 : 0.0625;
            float ang = 6.28318 * (turn + tw);
            vec2 off = vec2(cos(ang), sin(ang)) * rr * vec2(0.016, 0.028);  // (the probe reach, aspect-aware)
            vec2 su = v_uv + off;
            vec3 s = texture(t_src, su).rgb;
            vec4 spp = texture(t_prep, su);
            // the facing term (CRCGI's ProbeWeight core): the tap lends insofar as its
            // fitted surface faces back toward the receiver
            float facing = clamp(0.5 - dot(spp.xy * 8.0, off) , 0.0, 1.0);
            // the disk falloff (Bunnell's own, from 1.3.14's bench)
            float d = length(off);
            float disk = clamp(1.0 - d * d, 0.0, 1.0);
            // the lender law: the top channel (the prep packed it as spp.w)
            float lend = spp.w;
            float w = disk * lend * (0.2 + 0.8 * facing);
            sum += s * w;
            total += w;
        }
    }
    vec3 mix_c = total > 1e-4 ? sum / total : vec3(0.0);
    out_Target0 = vec4(mix_c * u_strong, 1.0);
}
)";

// ---- pass 3: the spread (the wide separable Gaussian, applied twice by the caller) ----
constexpr const char* kSpread = R"(#version 310 es
precision mediump float;
in highp vec2 v_uv;
out vec4 out_Target0;
uniform sampler2D t_src;
uniform vec2 u_px;
uniform float u_dir;     // 0.0: horizontal, 1.0: vertical
uniform float u_reach;   // the spread's width (GiRadius)
uniform float u_aspect;  // width / height of the quarter picture (the disk stays circular)
void main() {
    // (the TRUE convolution: the centre carries its kernel weight like every tap, the
    // weights sum to 1.0 - energy conserved, the tail carries the light, nothing doubles)
    const float w0 = 0.018, w1 = 0.061, w2 = 0.123, w3 = 0.187, w4 = 0.220;
    // (the aspect-corrected step: an isotropic uv spread makes a wide screen's halo an
    // ellipse; the step scales to CIRCULAR pixels - the VLM caught the 1.3.15 proof's halo
    // 'wider than tall', the same law the probes already carry)
    vec2 st = vec2(1.0 - u_dir, u_dir) * u_px * u_reach * vec2(1.0, u_aspect);
    vec3 c = texture(t_src, v_uv).rgb;
    vec3 sum = c * w4
             + texture(t_src, v_uv - st * 4.0).rgb * w0
             + texture(t_src, v_uv - st * 3.0).rgb * w1
             + texture(t_src, v_uv - st * 2.0).rgb * w2
             + texture(t_src, v_uv - st * 1.0).rgb * w3
             + texture(t_src, v_uv + st * 1.0).rgb * w3
             + texture(t_src, v_uv + st * 2.0).rgb * w2
             + texture(t_src, v_uv + st * 3.0).rgb * w1
             + texture(t_src, v_uv + st * 4.0).rgb * w0;
    out_Target0 = vec4(sum, 1.0);
}
)";

// ---- pass 4: the rec (the receiver's law, ours) ----
// A lit thing takes nothing back: the take reads the RECEIVER's top channel (1.3.14's bench
// law, kept - the lava's own glow gains it exactly 0.0/255).
constexpr const char* kRec = R"(#version 310 es
precision mediump float;
in highp vec2 v_uv;
out vec4 out_Target0;
uniform sampler2D t_spread;
uniform sampler2D t_pic;  // the receiver's own picture, quarter
void main() {
    vec3 spread_c = texture(t_spread, v_uv).rgb;
    vec3 pic = texture(t_pic, v_uv).rgb;
    float ptop = max(max(pic.r, pic.g), pic.b);
    float rec = clamp(1.0 - ptop * 1.6, 0.0, 1.0);
    out_Target0 = vec4(spread_c * rec, 1.0);
}
)";

// ---- the in-place add (topfx_gi_add): picture + bounce, quarter -> full ----
constexpr const char* kAdd = R"(#version 310 es
precision mediump float;
in highp vec2 v_uv;
out vec4 out_Target0;
uniform sampler2D t_pic;    // the picture, full size
uniform sampler2D t_bounce; // the bounce, quarter (LINEAR upsample)
void main() {
    vec3 pic = texture(t_pic, v_uv).rgb;
    vec3 bounce = texture(t_bounce, v_uv).rgb;
    out_Target0 = vec4(min(pic + bounce, vec3(1.0)), 1.0);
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

void Pass(GLuint program, GLint sampler, GLuint src, GLuint dst, int w, int h, GLuint fbo) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst, 0);
    glViewport(0, 0, w, h);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src);
    glUniform1i(sampler, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace

// (1.3.17) the present's serial, bumped once a frame by the app (android_main): the bounce's
// stamp is keyed on it, not on the picture's GL name - fsr1/topfx draw each new picture into
// the SAME persistent texture object, so a name would hold a stale bounce for new content.
static unsigned s_present_serial = 0;
static unsigned s_stamp_serial = 0;   // the present the twin was computed in
void topfx_gi_new_picture() { ++s_present_serial; }

void topfx_gi_set() {
    gi.on = app_setting_bool("Graphics", "IndirectLight", false);
    gi.strength = std::clamp(app_setting_int("Graphics", "GiStrength", 40), 0, 100) / 100.0f;
    gi.reach = 0.8f + 1.4f * std::clamp(app_setting_int("Graphics", "GiRadius", 50), 0, 100) / 100.0f;
    if (gi.said++ == 0)
        std::fprintf(stderr, "[Info] App: screen-space indirect %s (the CRCGI-derived chain, strength %.2f, reach "
                             "%.2f; the geometry term runs on the light's luma until the depth twin ships)\n",
                     gi.on ? "on" : "off", gi.strength, gi.reach);
}

bool topfx_gi_on() { return gi.on && gi.strength > 0.0f; }

void topfx_gi_reset() {
    Free(gi.g0);
    Free(gi.g1);
    Free(gi.up);
    if (gi.fbo) glDeleteFramebuffers(1, &gi.fbo);
    if (gi.prep) glDeleteProgram(gi.prep);
    if (gi.gather) glDeleteProgram(gi.gather);
    if (gi.spread) glDeleteProgram(gi.spread);
    if (gi.rec) glDeleteProgram(gi.rec);
    if (gi.add) glDeleteProgram(gi.add);
    gi = {};
    s_stamp_serial = s_present_serial - 1;   // (a lost context serves nothing stale)
}

// The chain, run inside the caller's taken GLSave. The bounce texture (quarter res), or 0.
// (1.3.17) the present's serial, bumped once a frame by the app (android_main, beside
// shared_screens_frame_begin): the bounce's stamp is keyed on it, not on the picture's GL
// name - fsr1/topfx draw each new picture into the SAME persistent texture object, so a name
// would hold a stale bounce for genuinely new content.
unsigned int topfx_gi_bounce(unsigned int picture_name, int picture_w, int picture_h, SDL_Renderer* renderer) {
    const GLuint base = static_cast<GLuint>(picture_name);
    if (!gi.on || gi.strength <= 0.0f || picture_w < 8 || picture_h < 8) return 0;
    // (1.3.17) the same picture twice reuses the first bounce: the quarter twin of the last
    // run still holds it, the textures only rewritten when a new picture comes. Keyed on the
    // present serial (topfx_gi_new_picture), size included: a resize invalidates too.
    if (s_stamp_serial == s_present_serial && picture_w == gi.stamp_w && picture_h == gi.stamp_h)
        return gi.g0.name != 0 ? gi.g0.name : 0;
    if (gi.tried == 0) {
        gi.tried = 1;
        gi.prep = MakeProgram(kPrep);
        gi.gather = MakeProgram(kGather);
        gi.spread = MakeProgram(kSpread);
        gi.rec = MakeProgram(kRec);
        gi.add = MakeProgram(kAdd);
        if (gi.prep && gi.gather && gi.spread && gi.rec && gi.add) {
            gi.pr_t = glGetUniformLocation(gi.prep, "t_src");
            gi.pr_px = glGetUniformLocation(gi.prep, "u_px");
            gi.pr_dep = glGetUniformLocation(gi.prep, "u_depth_on");
            gi.ga_t = glGetUniformLocation(gi.gather, "t_src");
            gi.ga_g = glGetUniformLocation(gi.gather, "t_prep");
            gi.ga_s = glGetUniformLocation(gi.gather, "u_strong");
            gi.sp_t = glGetUniformLocation(gi.spread, "t_src");
            gi.sp_px = glGetUniformLocation(gi.spread, "u_px");
            gi.sp_dir = glGetUniformLocation(gi.spread, "u_dir");
            gi.sp_reach = glGetUniformLocation(gi.spread, "u_reach");
            gi.sp_asp = glGetUniformLocation(gi.spread, "u_aspect");
            gi.rc_sp = glGetUniformLocation(gi.rec, "t_spread");
            gi.rc_pic = glGetUniformLocation(gi.rec, "t_pic");
            gi.ad_t = glGetUniformLocation(gi.add, "t_pic");
            gi.ad_g = glGetUniformLocation(gi.add, "t_bounce");
            glGenFramebuffers(1, &gi.fbo);
        } else {
            gi.tried = -1;
            if (gi.prep) glDeleteProgram(gi.prep);
            if (gi.gather) glDeleteProgram(gi.gather);
            if (gi.spread) glDeleteProgram(gi.spread);
            if (gi.rec) glDeleteProgram(gi.rec);
            if (gi.add) glDeleteProgram(gi.add);
            gi.prep = gi.gather = gi.spread = gi.rec = gi.add = 0;
            std::fprintf(stderr, "[Warning] App: the indirect chain is unavailable here: off\n");
        }
    }
    if (gi.tried < 0 || !gi.fbo) return 0;
    const int qw = std::max(2, picture_w / 4), qh = std::max(2, picture_h / 4);
    if (!Sized(renderer, gi.g0, qw, qh) || !Sized(renderer, gi.g1, qw, qh)) return 0;

    // 1. the prep: the plane-fit slope field (g0). The depth twin does not ship yet: the
    //    field is the light's own luma, and u_depth_on says so (the shader names its field).
    glUseProgram(gi.prep);
    glUniform1i(gi.pr_t, 0);
    glUniform2f(gi.pr_px, 1.0f / qw, 1.0f / qh);
    glUniform1f(gi.pr_dep, 0.0f);
    Pass(gi.prep, gi.pr_t, base, gi.g0.name, qw, qh, gi.fbo);

    // 2. the gather: the fixed-ring probes, the facing term, into g1
    glUseProgram(gi.gather);
    glUniform1i(gi.ga_t, 0);
    glUniform1i(gi.ga_g, 1);
    glUniform1f(gi.ga_s, gi.strength);
    glBindFramebuffer(GL_FRAMEBUFFER, gi.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gi.g1.name, 0);
    glViewport(0, 0, qw, qh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, base);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gi.g0.name);
    glActiveTexture(GL_TEXTURE0);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // 3. the spread, twice (h, v, h, v): g1 -> g0 -> g1 -> g0
    glUseProgram(gi.spread);
    glUniform1i(gi.sp_t, 0);
    glUniform2f(gi.sp_px, 1.0f / qw, 1.0f / qh);
    glUniform1f(gi.sp_reach, gi.reach);
    glUniform1f(gi.sp_asp, static_cast<float>(qw) / static_cast<float>(qh));
    glUniform1f(gi.sp_dir, 0.0f);
    Pass(gi.spread, gi.sp_t, gi.g1.name, gi.g0.name, qw, qh, gi.fbo);
    glUniform1f(gi.sp_dir, 1.0f);
    Pass(gi.spread, gi.sp_t, gi.g0.name, gi.g1.name, qw, qh, gi.fbo);
    glUniform1f(gi.sp_dir, 0.0f);
    Pass(gi.spread, gi.sp_t, gi.g1.name, gi.g0.name, qw, qh, gi.fbo);
    glUniform1f(gi.sp_dir, 1.0f);
    Pass(gi.spread, gi.sp_t, gi.g0.name, gi.g1.name, qw, qh, gi.fbo);

    // 4. the rec: the receiver's law, the picture beside it, into g0 - the final bounce
    glUseProgram(gi.rec);
    glUniform1i(gi.rc_sp, 0);
    glUniform1i(gi.rc_pic, 1);
    glBindFramebuffer(GL_FRAMEBUFFER, gi.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gi.g0.name, 0);
    glViewport(0, 0, qw, qh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gi.g1.name);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, base);
    glActiveTexture(GL_TEXTURE0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    if (gi.said++ == 1)
        std::fprintf(stderr, "[Info] App: the indirect chain ran: %dx%d at quarter %dx%d (CRCGI-derived)\n",
                     picture_w, picture_h, qw, qh);
    // (1.3.17) the stamp out: the next call in the SAME present (framegen's made picture, the
    // second draw of a frame on a 120 Hz screen) takes the twin above; a new present re-runs
    gi.stamp_name = base, gi.stamp_w = picture_w, gi.stamp_h = picture_h;
    s_stamp_serial = s_present_serial;
    return gi.g0.name;
}

// The in-place add, for the paths with no scaler to fuse (fsr1, native, smooth - the paths
// the 1.3.14 toggle never reached, the 'does not work' bug): the bounce added into a twin
// the caller shows. False if nothing was added.
bool topfx_gi_add(unsigned int picture_name, int picture_w, int picture_h, SDL_Renderer* renderer,
                  unsigned int bounce_made) {
    GLSave keep;                       // (1.3.16) the chain self-contained: state taken and given
    keep.Take();                       // back whatever the exit, so the caller (the native-res
    // (1.3.16) the bounce the caller already made this frame is used, not remade: 1.3.15
    // computed the whole chain TWICE on the no-scaler path (topfx_draw's fuse test, then
    // again in here) - half the cost for nothing, on the player's own path.
    const GLuint bounce = bounce_made != 0 ? bounce_made
                                           : topfx_gi_bounce(picture_name, picture_w, picture_h, renderer);
    if (bounce == 0) { keep.Give(); return false; }
    if (!Sized(renderer, gi.up, picture_w, picture_h)) { keep.Give(); return false; }
    glUseProgram(gi.add);
    glUniform1i(gi.ad_t, 0);
    glUniform1i(gi.ad_g, 1);
    glBindFramebuffer(GL_FRAMEBUFFER, gi.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gi.up.name, 0);
    glViewport(0, 0, gi.up.w, gi.up.h);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(picture_name));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bounce);
    glActiveTexture(GL_TEXTURE0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    keep.Give();
    return true;
}

// The twin topfx_gi_add wrote, for the caller to show (null: no add ran this frame)
SDL_Texture* topfx_gi_added() { return gi.up.sdl; }
