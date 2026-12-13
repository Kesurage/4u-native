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

// (2.6.0) FXAA, REMOVED at the owner's word ("remove fssa or whatever it's not
// working"): the pass was real and ran (2.5.0 put it on every path), but its look
// never convinced the one player whose word counts. The kFxaa shader, the program,
// the pass and its rows are gone; a saved ini's Fxaa key reads as off.

// ================================ the C++ API (picture_fx.cpp) ================================
// (this block is compiled only when the file is included as C++ - the shader strings
// above are plain data any translation unit can read; the API needs the GL types)
#ifdef __cplusplus
#include <SDL3/SDL.h>
#include <GLES3/gl3.h>

// the settings: the filter choice (0 smooth, 1 sharp bilinear - the removed kernels
// read as 0). Applied by the panel and at the start (android_main.cpp).
void picture_fx_set(int filter);  // (2.6.0: the fxaa term gone with its row)


// the chosen kernel program (0: smooth - the caller draws as before), for fsr1_draw.
GLuint picture_fx_filter_program(int choice);

// the GL context was lost: every program and texture made again when needed
void picture_fx_reset();
#endif  // __cplusplus
