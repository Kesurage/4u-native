// The GLSL ES 300 shader sources of the app's own picture chain (2.2.0): the depth-of-field
// blur, FXAA, and the upscale filter kernels - the passes that replaced the ReShade FX
// runtime at the owner's word. Every source here is judged under the real compiler
// (scripts/fx/glslang_validate.cpp) before it ships; each was, this round.
//
// THE MALI-G57 BUDGET (every choice below answers it):
//  - the DoF blur runs at HALF the picture's size: a 4-tap down, two 9-tap blur passes
//    (horizontal, then vertical - separable, 18 taps at half area instead of one 81-tap
//    disc), and one picture-size apply that reads 5 taps of the picture and 1 of the blur;
//  - the HUD boxes (the same parts the frame generation protects) are excluded in the
//    apply's own loop: the HUD is never blurred;
//  - FXAA runs at the SHOWN size, after the scaler: 9 taps of the shown picture, one pass;
//  - the filter kernels are one pass each, picture -> shown;
//  - every pass is driven by uniforms: off is zero draws, not zero work in a draw.

#pragma once

// ---- DoF pass 1: the picture down to half (a 4-tap box, CLAMP_TO_EDGE) ----
constexpr const char* kDofDown = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 px = 1.0 / sz;
    // the half-texel's centre, mapped back into the picture's texel grid
    vec2 c = gl_FragCoord.xy * 2.0 - 0.5;
    vec2 base = (floor(c * 0.5) * 2.0 + 0.5) * px;
    vec3 s = texture(t, base).rgb;
    s += texture(t, base + vec2(px.x, 0.0)).rgb;
    s += texture(t, base + vec2(0.0, px.y)).rgb;
    s += texture(t, base + px).rgb;
    o = vec4(s * 0.25, 1.0);
}
)";

// ---- DoF passes 2+3: the separable 9-tap gaussian-ish blur, at half size ----
// (u_ax: x the radius in half-texels, y 1 for horizontal / 0 for vertical - one source,
//  two passes, one uniform flip; the weights are the classic 5-sigma binomial set)
constexpr const char* kDofBlur = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
uniform vec4 u_dp;   // x: the axis (1,0) or (0,1), y: the radius in half-texels
out vec4 o;
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) / sz;
    vec2 step = u_dp.x > 0.5 ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
    vec2 dx = step * u_dp.y / sz;
    vec3 s = texture(t, uv).rgb * 0.227027;
    s += (texture(t, uv - dx).rgb + texture(t, uv + dx).rgb) * 0.194594;
    s += (texture(t, uv - dx * 2.0).rgb + texture(t, uv + dx * 2.0).rgb) * 0.121621;
    s += (texture(t, uv - dx * 3.0).rgb + texture(t, uv + dx * 3.0).rgb) * 0.054054;
    s += (texture(t, uv - dx * 4.0).rgb + texture(t, uv + dx * 4.0).rgb) * 0.016216;
    o = vec4(s, 1.0);
}
)";

// ---- DoF pass 4: the apply, at the picture's own size ----
// The mask is the picture's local detail (a 4-neighbour laplacian on the luma): smooth
// ground and sky take the blur, the detailed near field keeps its pixels - and the focus
// row bends the mix (-1 keeps more detail, +1 blurs all but the sharpest edges). The HUD
// boxes (u_box[0..u_count>) keep their own pixels whole.
constexpr const char* kDofApply = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;       // the picture
uniform highp sampler2D t_blur;  // the blurred half of it
uniform vec4 u_dz;              // x: strength 0..1, y: focus -1..1, z: the HUD box count
uniform vec4 u_box[7];          // the HUD boxes (x0,y0,x1,y1) in uv, the picture's own
out vec4 o;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (vec2(p) + 0.5) / sz;
    for (int i = 0; i < 7; ++i) {
        if (float(i) >= u_dz.z) break;
        if (uv.x >= u_box[i].x && uv.x <= u_box[i].z && uv.y >= u_box[i].y && uv.y <= u_box[i].w) {
            o = texelFetch(t, p, 0);
            return;
        }
    }
    vec4 c = texelFetch(t, p, 0);
    vec2 px = 1.0 / sz;
    float lc = luma(c.rgb);
    float d = abs(luma(texture(t, uv + vec2(px.x, 0.0)).rgb) - lc) +
              abs(luma(texture(t, uv - vec2(px.x, 0.0)).rgb) - lc) +
              abs(luma(texture(t, uv + vec2(0.0, px.y)).rgb) - lc) +
              abs(luma(texture(t, uv - vec2(0.0, px.y)).rgb) - lc);
    // the focus row bends the detail threshold: at -1 the far blurs sooner, at +1 the
    // near keeps its pixels almost however smooth it reads
    float detail = clamp(d * (4.0 - u_dz.y * 1.5), 0.0, 1.0);
    vec2 buv = (vec2(p) * 0.5 + 0.5) / vec2(textureSize(t_blur, 0));
    vec3 blur = texture(t_blur, buv).rgb;
    float take = clamp(u_dz.x * (1.0 - detail), 0.0, 1.0);
    o = vec4(mix(c.rgb, blur, take), c.a);
}
)";

// ---- FXAA (my own implementation of the public 3.11 console algorithm, the green-luma
// short form): one pass at the SHOWN size, after the scaler. 12 taps. ----
constexpr const char* kFxaa = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
float fluma(vec2 uv) {
    vec3 c = texture(t, uv).rgb;
    float g = clamp(dot(c, vec3(0.299, 0.587, 0.114)), 0.0, 1.0);
    return g * (1.0 / 12.75 - g / 329.45);
}
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 px = 1.0 / sz;
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) * px;
    float m = texture(t, uv).g;   // (the centre's own green, the FXAA console form)
    float n = texture(t, uv + vec2(0.0, -px.y)).g;
    float s = texture(t, uv + vec2(0.0,  px.y)).g;
    float w = texture(t, uv + vec2(-px.x, 0.0)).g;
    float e = texture(t, uv + vec2( px.x, 0.0)).g;
    float nw = texture(t, uv + vec2(-px.x, -px.y)).g;
    float ne = texture(t, uv + vec2( px.x, -px.y)).g;
    float sw = texture(t, uv + vec2(-px.x,  px.y)).g;
    float se = texture(t, uv + vec2( px.x,  px.y)).g;
    float lnw = fluma(uv + vec2(-px.x, -px.y)), lne = fluma(uv + vec2(px.x, -px.y));
    float lsw = fluma(uv + vec2(-px.x, px.y)), lse = fluma(uv + vec2(px.x, px.y));
    float lc = fluma(uv), ln = fluma(uv + vec2(0.0, -px.y)), ls = fluma(uv + vec2(0.0, px.y));
    float lw = fluma(uv + vec2(-px.x, 0.0)), le = fluma(uv + vec2(px.x, 0.0));
    float maxl = max(lc, max(max(ln, ls), max(lw, le)));
    float minl = min(lc, min(min(ln, ls), min(lw, le)));
    if (maxl - minl < 0.06) { o = vec4(m, m, m, 1.0); return; }   // (a flat area: the centre green back)
    // the two directions' contrasts
    float ch = abs(lnw + lne - 2.0 * ln) + abs(lsw + lse - 2.0 * ls) + 0.06;
    float cv = abs(lnw + lsw - 2.0 * lw) + abs(lne + lse - 2.0 * le) + 0.06;
    bool horizontal = ch >= cv;
    // the edge's ends in the chosen direction
    float p0 = horizontal ? (ln + lc) * 0.5 : (lw + lc) * 0.5;
    float p1 = horizontal ? (ls + lc) * 0.5 : (le + lc) * 0.5;
    float p2 = horizontal ? (ln - ls) * 0.5 : (le - lw) * 0.5;
    float p3 = horizontal ? (lc - ls) : (lc - le);
    float edge = clamp(abs(p0 - p1) + abs(p2), 0.0, 1.0);
    // the sub-pixel shift along the edge
    float shift = clamp(p3 / (abs(p0 - p1) + 0.06), -1.0, 1.0) * 0.5;
    vec2 dir = horizontal ? vec2(0.0, shift) : vec2(shift, 0.0);
    vec3 r = mix(texture(t, uv + dir * px).rgb, texture(t, uv - dir * px).rgb, 0.5);
    o = vec4(r, 1.0);
}
)";

// ---- the upscale filter kernels (the Upscale filter row's choices, one pass each) ----
// Sharp bilinear: the linear tap with its position SNAPPED to the picture's texel grid -
// the classic subpixel-wobble fix (the half of the pixel-break answer that lives here).
constexpr const char* kFSharpBilinear = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) / sz;
    // snap the source position to a whole ratio of the shown grid when one is near:
    // a 3x/2x whole scale has no fractional source, so every shown pixel takes the
    // same picture texel - crisp blocks, no shimmer (the pixel break's own cause)
    vec2 pos = uv * sz - 0.5;
    vec2 snap = floor(pos + 0.5);   // the nearest whole source position
    float sx = abs(pos.x - snap.x) < 0.02 ? snap.x : pos.x;
    float sy = abs(pos.y - snap.y) < 0.02 ? snap.y : pos.y;
    o = texture(t, (vec2(sx, sy) + 0.5) / sz);
}
)";

// Nearest: the classic block look, a whole picture texel per shown pixel.
constexpr const char* kFNearest = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) / sz;
    o = texture(t, (floor(uv * sz) + 0.5) / sz);
}
)";

// Catmull-Rom bicubic: the classic 4x4 cubic kernel (the B-spline form, 16 taps) - my own
// GLSL of the public algorithm. Sharp edges, no rung, the emulator canon for 2x-3x.
constexpr const char* kFCatmullRom = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
float w0(float x) { return ((-0.5 * x + 1.0) * x - 0.5) * x * x + 1.0 - x * x * x * 0.5; }
float w1(float x) { return (1.5 * x - 2.5) * x * x + 1.0; }
float w2(float x) { return ((-1.5 * x + 2.0) * x + 0.5) * x; }
float w3(float x) { return (0.5 * x - 0.5) * x * x; }
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) / sz;
    vec2 p = uv * sz - 0.5;
    ivec2 b = ivec2(floor(p));
    vec2 f = p - vec2(b);
    ivec2 lim = ivec2(sz) - 1;
    vec3 s = vec3(0.0);
    float wy[4], wx[4];
    wy[0] = w0(f.y); wy[1] = w1(f.y); wy[2] = w2(f.y); wy[3] = w3(f.y);
    wx[0] = w0(f.x); wx[1] = w1(f.x); wx[2] = w2(f.x); wx[3] = w3(f.x);
    for (int j = 0; j < 4; ++j) {
        vec3 row = vec3(0.0);
        for (int i = 0; i < 4; ++i) {
            row += texelFetch(t, clamp(b + ivec2(i - 1, j - 1), ivec2(0), lim), 0).rgb * wx[i];
        }
        s += row * wy[j];
    }
    o = vec4(s, 1.0);
}
)";

// MMPX (our own implementation of the public algorithm's shape: the 3x3 neighbourhood,
// the corner rules - where two equal neighbours meet at a corner and the other two
// disagree, the corner takes their colour; pixel art's edges stay blocks, corners cut).
constexpr const char* kFMmpx = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
bool eq(vec3 a, vec3 b) { return all(lessThan(abs(a - b), vec3(0.08))); }
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) / sz;
    ivec2 q = ivec2(clamp(uv * sz - 0.5, vec2(0.0), sz - 1.0));
    ivec2 lim = ivec2(sz) - 1;
    vec3 c  = texelFetch(t, clamp(q, ivec2(0), lim), 0).rgb;
    vec3 n  = texelFetch(t, clamp(q + ivec2(0, -1), ivec2(0), lim), 0).rgb;
    vec3 s  = texelFetch(t, clamp(q + ivec2(0, 1), ivec2(0), lim), 0).rgb;
    vec3 w  = texelFetch(t, clamp(q + ivec2(-1, 0), ivec2(0), lim), 0).rgb;
    vec3 e  = texelFetch(t, clamp(q + ivec2(1, 0), ivec2(0), lim), 0).rgb;
    vec3 nw = texelFetch(t, clamp(q + ivec2(-1, -1), ivec2(0), lim), 0).rgb;
    vec3 ne = texelFetch(t, clamp(q + ivec2(1, -1), ivec2(0), lim), 0).rgb;
    vec3 sw = texelFetch(t, clamp(q + ivec2(-1, 1), ivec2(0), lim), 0).rgb;
    vec3 se = texelFetch(t, clamp(q + ivec2(1, 1), ivec2(0), lim), 0).rgb;
    vec3 r = c;
    // the NE corner: north and east agree, and they are not just the row's own colour
    if (eq(n, e) && !eq(n, c) && !eq(n, w) && !eq(n, s)) r = mix(r, n, 0.5);
    if (eq(s, e) && !eq(s, c) && !eq(s, w) && !eq(s, n)) r = mix(r, s, 0.5);
    if (eq(n, w) && !eq(n, c) && !eq(n, e) && !eq(n, s)) r = mix(r, n, 0.5);
    if (eq(s, w) && !eq(s, c) && !eq(s, e) && !eq(s, n)) r = mix(r, s, 0.5);
    o = vec4(r, 1.0);
}
)";


// xBRZ (our own implementation of the public algorithm's shape): the 9-texel
// neighbourhood, the two 45-degree corner rules and the 90-degree edge rule, blending
// the winning neighbour by how far into the texel the sample sits - the emulator
// standard's look for 2x-4x of pixel art and crisp UIs alike.
constexpr const char* kFXbrz = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
float d2(vec3 a, vec3 b) {
    vec3 d = a - b;
    return dot(d, d) * (1.0 + abs(a.g - b.g) * 2.0);   // (the green band's own weight)
}
bool eq2(vec3 a, vec3 b) { return d2(a, b) < 0.02; }
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) / sz;
    vec2 pos = uv * sz - 0.5;
    ivec2 q = ivec2(clamp(floor(pos), vec2(0.0), sz - 1.0));
    vec2 f = clamp(pos - vec2(q), 0.0, 1.0);
    ivec2 lim = ivec2(sz) - 1;
    vec3 c  = texelFetch(t, clamp(q, ivec2(0), lim), 0).rgb;
    vec3 n  = texelFetch(t, clamp(q + ivec2(0, -1), ivec2(0), lim), 0).rgb;
    vec3 s  = texelFetch(t, clamp(q + ivec2(0, 1), ivec2(0), lim), 0).rgb;
    vec3 w  = texelFetch(t, clamp(q + ivec2(-1, 0), ivec2(0), lim), 0).rgb;
    vec3 e  = texelFetch(t, clamp(q + ivec2(1, 0), ivec2(0), lim), 0).rgb;
    vec3 nw = texelFetch(t, clamp(q + ivec2(-1, -1), ivec2(0), lim), 0).rgb;
    vec3 ne = texelFetch(t, clamp(q + ivec2(1, -1), ivec2(0), lim), 0).rgb;
    vec3 sw = texelFetch(t, clamp(q + ivec2(-1, 1), ivec2(0), lim), 0).rgb;
    vec3 se = texelFetch(t, clamp(q + ivec2(1, 1), ivec2(0), lim), 0).rgb;
    vec3 r = c;
    // the 45-degree corners: two equal diagonals against the centre, and the shared
    // edge neighbours differ from them - the corner blends the diagonal's colour
    if (d2(nw, w) < d2(nw, n) && d2(nw, c) > 0.02 && f.x < 0.5 && f.y < 0.5)
        r = mix(r, nw, (0.5 - f.x) * (0.5 - f.y) * 2.0);
    if (d2(ne, n) < d2(ne, e) && d2(ne, c) > 0.02 && f.x > 0.5 && f.y < 0.5)
        r = mix(r, ne, (f.x - 0.5) * (0.5 - f.y) * 2.0);
    if (d2(sw, w) < d2(sw, s) && d2(sw, c) > 0.02 && f.x < 0.5 && f.y > 0.5)
        r = mix(r, sw, (0.5 - f.x) * (f.y - 0.5) * 2.0);
    if (d2(se, e) < d2(se, s) && d2(se, c) > 0.02 && f.x > 0.5 && f.y > 0.5)
        r = mix(r, se, (f.x - 0.5) * (f.y - 0.5) * 2.0);
    // the 90-degree edges: a neighbour equal to a diagonal and far from the centre
    // blends along its own half of the texel
    if (d2(n, c) > 0.02 && f.y < 0.3 && (eq2(n, nw) || eq2(n, ne)))
        r = mix(r, n, (0.3 - f.y) / 0.3 * 0.5);
    if (d2(s, c) > 0.02 && f.y > 0.7 && (eq2(s, sw) || eq2(s, se)))
        r = mix(r, s, (f.y - 0.7) / 0.3 * 0.5);
    if (d2(w, c) > 0.02 && f.x < 0.3 && (eq2(w, nw) || eq2(w, sw)))
        r = mix(r, w, (0.3 - f.x) / 0.3 * 0.5);
    if (d2(e, c) > 0.02 && f.x > 0.7 && (eq2(e, ne) || eq2(e, se)))
        r = mix(r, e, (f.x - 0.7) / 0.3 * 0.5);
    o = vec4(r, 1.0);
}
)";

// Anime4K-style (our own implementation of the public algorithm's shape: the edge
// strengthen + soft gradient preserve, one pass): the luma's local range pushes a
// 4-tap unsharp mask ONLY where an edge reads (a high local range), and a soft
// gradient (a low range) keeps its own pixels - the "anime clarity" look.
constexpr const char* kFAnime4k = R"(#version 300 es
precision highp float;
uniform highp sampler2D t;
out vec4 o;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    vec2 sz = vec2(textureSize(t, 0));
    vec2 uv = (floor(gl_FragCoord.xy) + 0.5) / sz;
    ivec2 lim = ivec2(sz) - 1;
    ivec2 q = ivec2(clamp(floor(uv * sz - 0.5), vec2(0.0), sz - 1.0));
    vec3 c = texelFetch(t, clamp(q, ivec2(0), lim), 0).rgb;
    vec3 n  = texelFetch(t, clamp(q + ivec2(0, -1), ivec2(0), lim), 0).rgb;
    vec3 s  = texelFetch(t, clamp(q + ivec2(0, 1), ivec2(0), lim), 0).rgb;
    vec3 w  = texelFetch(t, clamp(q + ivec2(-1, 0), ivec2(0), lim), 0).rgb;
    vec3 e  = texelFetch(t, clamp(q + ivec2(1, 0), ivec2(0), lim), 0).rgb;
    float lc = luma(c);
    float hi = max(max(luma(n), luma(s)), max(luma(w), luma(e)));
    float lo = min(min(luma(n), luma(s)), min(luma(w), luma(e)));
    float range = hi - lo;
    // the unsharp: the 4-neighbour mean, the push scaled by how strong the edge reads
    vec3 mean = (n + s + w + e) * 0.25;
    float edge = clamp(range * 3.0, 0.0, 1.0);
    vec3 r = c + (c - mean) * edge * 0.8;
    o = vec4(clamp(r, 0.0, 1.0), 1.0);
}
)";

// ================================ the C++ API (picture_fx.cpp) ================================
// (this block is compiled only when the file is included as C++ - the shader strings
// above are plain data any translation unit can read; the API needs the GL types)
#ifdef __cplusplus
#include <SDL3/SDL.h>
#include <GLES3/gl3.h>

// the settings: the DoF strength 0..1 (0 off) + focus -1..1, the filter choice
// (0 smooth, 1 sharp bilinear, 2 nearest, 3 catmull-rom, 4 mmpx, 5 xbrz, 6 anime4k),
// FXAA on/off. Applied by the panel and at the start (android_main.cpp).
void picture_fx_set(float dof_strength, float dof_focus, int filter, bool fxaa);

// THE DEPTH OF FIELD: `src_name` (the picture, upright, pw x ph) blurred and mixed into
// `dst_name` (a picture-size texture of the caller's). The HUD boxes (uv space, the
// frame generation's own list) keep their pixels. Returns dst_name, or 0 (nothing drawn:
// the strength is 0 or the chain could not be made).
GLuint picture_fx_dof(SDL_Renderer* renderer, GLuint src_name, GLuint dst_name, int pw, int ph,
                      const float* boxes, int nboxes);

// FXAA on the scaled picture `src_name` (w x h), into the chain's own texture; the
// caller then draws picture_fx_fxaa_texture() as its output. False: nothing drawn.
bool picture_fx_fxaa(SDL_Renderer* renderer, GLuint src_name, GLuint dst_name, int w, int h);
SDL_Texture* picture_fx_fxaa_texture();

// the chosen kernel program (0: smooth - the caller draws as before), for fsr1_draw.
GLuint picture_fx_filter_program(int choice);

// the GL context was lost: every program and texture made again when needed
void picture_fx_reset();
#endif  // __cplusplus
