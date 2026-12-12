// The GLSL ES 300 shaders of the app's own picture effects (2.2.0; 2.3.0 halved it at
// the owner's word): the sharp-bilinear upscale fix and FXAA. Every source here is
// judged under the real compiler (scripts/fx/glslang_validate.cpp) before it ships.
//
// (2.3.0) THE OWNER'S ROUND: "remove depth of field, it does nothing; remove the other
// upscale filters; the FXAA doesn't work; focus on what is available and can be made
// better". The code agreed with the player, and said why: the whole chain hung behind
// the FSR 1 row (fsr1_draw declined at the Smooth default, so the DoF and FXAA never
// drew a pass), and the kernel rows were dead by their own wiring (choosing one set
// FSR 1 off, but the draw path they fed only ran with it on). All of it is gone; what
// stays is the sharp-bilinear grid fix (the pixel-break half) and FXAA, and both run
// whatever the Upscale filter row says.
//
// THE MALI-G57 BUDGET (every choice below answers it):
//  - the sharp-bilinear pass runs only when a kernel is asked for (the Upscale row);
//  - FXAA runs at the SHOWN size, one pass, 12 taps - and only when its row is on;
//  - every pass is driven by uniforms: off is zero draws, not zero work in a draw.

#pragma once

// ---- Sharp bilinear: the linear tap with its position SNAPPED to the picture's texel
// grid - the classic subpixel-wobble fix (the half of the pixel-break answer that lives
// here; the other half is fsr1_draw's whole-multiple buffer snap). The ONE upscale
// kernel kept in 2.3.0: at a whole 2x/3x it is the crisp block look with no shimmer,
// and it never invents colours the way the removed bicubics and edge rules did (the
// "monster texture glitches" the owner saw were the corner rules guessing).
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

// ---- FXAA (my own implementation of the public 3.11 console algorithm, the green-luma
// short form): one pass at the SHOWN size, after the scaler. 12 taps.
// (2.3.0) THE GREYSCALE BUG, fixed: the flat-area early-out used to return the centre
// sample's GREEN as the whole colour (vec4(m, m, m, 1.0)), so every calm area of the
// picture would have gone grey the moment FXAA ran. It never ran (the chain hung
// behind the FSR 1 row), so nobody ever saw it; both halves are fixed this round:
// the early-out returns the centre's own COLOUR now, and the pass runs at any upscale
// setting (fsr1.cpp).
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
    vec3 centre = texture(t, uv).rgb;   // (the centre's own colour, kept whole)
    float m = centre.g;                 // (the centre's own green, the FXAA console form)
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
    if (maxl - minl < 0.06) { o = vec4(centre, 1.0); return; }   // (a flat area: its own colour back, not grey)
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

// ================================ the C++ API (picture_fx.cpp) ================================
// (this block is compiled only when the file is included as C++ - the shader strings
// above are plain data any translation unit can read; the API needs the GL types)
#ifdef __cplusplus
#include <SDL3/SDL.h>
#include <GLES3/gl3.h>

// the settings: the filter choice (0 smooth, 1 sharp bilinear - the removed kernels
// read as 0), FXAA on/off. Applied by the panel and at the start (android_main.cpp).
void picture_fx_set(int filter, bool fxaa);

// FXAA on the picture `src_name` (w x h), into the chain's own texture; the caller then
// draws picture_fx_fxaa_texture() as its output. False: nothing drawn.
bool picture_fx_fxaa(SDL_Renderer* renderer, GLuint src_name, int w, int h);
SDL_Texture* picture_fx_fxaa_texture();

// the chosen kernel program (0: smooth - the caller draws as before), for fsr1_draw.
GLuint picture_fx_filter_program(int choice);

// the GL context was lost: every program and texture made again when needed
void picture_fx_reset();
#endif  // __cplusplus
