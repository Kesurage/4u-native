// ReShade FX runtime (reshade_fx.h)
//
// (2.0.0) The player's ask: "port Reshade itself - post processing shaders, ReShadeFX, all
// format supported, Mali supported, a separate option". This is the port: a clean-room
// reader of the ReShade FX shader format (the .fx files ReShade loads) that turns a
// technique's passes into GLSL ES 3.2 programs and runs them on the game's own picture.
//
// What the format is (learned from ReShade's published documentation and the countless
// public .fx files; no ReShade code and no ReShade shader is copied - the licences of the
// popular packs forbid it, as this port has said since 1.3.14):
//   - `#define NAME value` prelude macros (text substitution on the token stream);
//   - `uniform <type> <name> : SEMANTIC { annotations } = value;` - a setting. The
//     annotations this runtime reads: ui_type ("slider", "combo", "check"), ui_label,
//     ui_category, ui_min/max/step, ui_items ("A,B,C"), ui_text (the combo/help text);
//   - `texture <name> { Width; Height; Format; } ;` - a render target, RGBA8 by default;
//   - `sampler2D <name> { Texture = <texture>; };` - a sampler over a texture
//     (ReShadeFX samplers carry their own state; the runtime maps them to GL textures);
//   - `struct`ures, functions, `void PS_<name>(... in/out ...) { ... }` pixel shaders;
//   - `technique <name> { pass { VertexShader = ...; PixelShader = ...; RenderTarget = ...; } }`
//     - a chain of passes, the technique the user toggles.
//
// What it emits: #version 320 es, precision highp float, the uniforms as a uniform block
// (GLSL ES 3.2 has no binding-less samplers issues on Mali: one sampler per texture, unit
// numbers fixed at compile time), the pixel shader as a function, a fullscreen triangle
// vertex shader of our own (ReShadeFX's VSShared/VSPost: the runtime's own vertex stage,
// the same trick fsr1/topfx use - three vertices, no vertex buffer).
//
// Mali safety (the G100's Mali-G57, the driver r32p1 that struck three times):
//   - no dynamic sampler indexing (the GLSL ES 3.2 spec allows it; Mali's oldest compilers
//     miscompiled it - the runtime rewrites array-of-sampler taps into switch/if chains
//     where a shader needs them, and the bundled shaders simply do not use them);
//   - mediump never (highp everywhere: the banding the G100 showed at half precision);
//   - no integer/textures of formats Mali-G57 lacks (RGBA8/RGBA16F only; a texture whose
//     Format annotation names anything else falls back to RGBA8 with a warning);
//   - no geometry/compute stages (Mali-G57 has compute, but the runtime keeps every pass a
//     plain fragment pass - one less thing to differ between driver builds).
//
// The runtime is fail-safe by construction: a parse or compile error in any .fx leaves the
// picture untouched and says one line in the log; a technique whose pass count is zero
// (or whose shaders failed to link) is skipped, not half-run; the whole feature is off by
// default (its own settings section) and costs nothing when off.

#pragma once

#include <string>
#include <vector>

namespace reshade_fx {

// One loaded shader file's technique, with the uniforms the settings panel shows.
struct Uniform {
    std::string name;         // the fx's own name (BackBufferWidth...)
    std::string label;        // ui_label, or the name
    std::string category;     // ui_category ("" : the technique's own)
    std::string semantic;     // what the runtime feeds it (ReShade's source semantics)
    std::string type;         // bool/int/float/float2/float3/float4
    std::string ui;           // slider/combo/check/"" (a plain uniform: hidden)
    float f[4] = {0, 0, 0, 0};
    int   i[4] = {0, 0, 0, 0};
    float minv = 0, maxv = 1, step = 0.01f;  // the slider's range
    int   components = 1;                    // 1..4
    std::vector<std::string> items;          // the combo's choices
    int   technique = 0;                     // which technique it belongs to
};
struct Technique {
    std::string name;         // the fx's technique name (the file's entry)
    std::string label;        // the technique's ui_label or name
    int enabled = 0;          // the settings' toggle, live
    int passes = 0;           // the compiled pass count (0: it never ran)
    int file = 0;             // which file it came from
};
struct File {
    std::string name;         // the file's name, settings' sake
    std::string text;         // the source, kept for the settings panel
};

// The settings the panel reads/writes (mh4u-app.ini's [ReShade] section).
struct Settings {
    bool on = false;          // the master toggle - off as it comes
    std::vector<int> technique;  // per-technique: 0/1 (the loaded files' order)
    std::vector<float> value;    // per-uniform: the slider's value (uniform order)
};

// Load every .fx under <files>/fx (the app's own dir in the user's files: the player can
// drop any ReShade-format file in and it is read at the next start). Says one line a file
// (loaded, or the parse error with the line number). The loaded model STAYS in the runtime:
// the accessors below hand the settings panel its copy. Call once at the start.
int Load(const char* fx_dir);

// the loaded model (the panel's copy comes from these; empty before the first Load)
const std::vector<Technique>& Techniques();
const std::vector<Uniform>& Uniforms();
const std::vector<File>& Files();

// the settings applied by name: 'On' the master toggle, 'Tech_<i>' a technique's, 'Val_<i>'
// a uniform's value (the slider). Read live by Apply-from-settings; the panel calls it when
// its draft changes.
void ApplyFromSettings(const char* section);

// Apply the settings (the panel's draft, applied live as with the scalers).
void Apply(const Settings& s);

// The chain, on the game's own upright picture (its GL texture name and size): each enabled
// technique's passes in the file's order, the last pass writing back to a texture the
// caller then shows. Returns the GL name of the picture to show (the input unchanged when
// no technique ran), 0 when the runtime is off or failed. The caller's GL state is kept
// (the same GLSave fsr1/topfx take). Runs once a new game picture: the per-present recompute
// the 1.3.15/16/17 chain died of is not repeated here.
unsigned int Run(unsigned int picture_name, int picture_w, int picture_h);

// The hook the scalers call (fsr1.cpp, topfx.cpp): the upright picture's GL texture made,
// the enhanced texture back (0: draw as before - the feature off, no shaders loaded, a
// shader that failed, or THIS picture already enhanced). The gate is inside: the picture's
// own pointer-stamp, so the second draw of the same picture (the 120 Hz double-show, the
// framegen present between the game's) takes the already-computed texture and costs
// nothing - the 1.3.15/16/17 chain died of running per PRESENTED frame; this runs per
// GAME picture.
unsigned int Enhance(unsigned int picture_name, int picture_w, int picture_h);

// The settings' own section name (the panel's [ReShade]).
inline constexpr const char* kSection = "ReShade";

}  // namespace reshade_fx
