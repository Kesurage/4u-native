// ============================================================ The ReShade FX layer, for real this time
//
// 2.0.0's postmortem, from the player's log line by line:
//   line 19-24  "[Info] App: ReShade FX: dof.fx: DoF: PS_Down: not compiled:" (x4, EMPTY log)
//   -> every shader my 2.0.0 runtime emitted failed on the phone's driver, and my code
//      printed nothing after the colon (the log-length misuse below). Nothing could run:
//      "nothing changes".
//   the lag    -> my Run() did its full-size copy every frame EVEN WHEN the chain failed,
//      so the player paid for a broken feature. Gone: no technique runs, not one byte moves.
//   their word  -> "port the actual Reshade app into the app with all its settings ...
//      there's a reason I asked for a separate spot for it" - the ReShade APP, not a page:
//      its own top-level section with Home / Variables / Files (an IMPORT button) / Log.
//
// What this file IS: the front end - a preprocessor, a parser, and a GLSL emitter for the
// ReShade FX shader language, written clean-room from the public language reference
// (crosire/reshade-shaders REFERENCE.md; the ReShade compiler itself is BSD-3 and was read
// for grammar facts only - no shader code was copied, and none could be: the licences
// forbid it, the reason 1.3.14's help text already gives).
//
// The language surface this implements (the facts, from the reference):
//   - a full C-like preprocessor: #include ("file" and <file>, the fx folder + the app's own
//     headers), #define object- AND function-like with # and ##, #undef, #if/#ifdef/#ifndef/
//     #elif/#else/#endif, defined(), #error, #pragma once, and the ReShade-specific
//     exists() predicate; the predefined macros (__RESHADE__, __VENDOR__, BUFFER_WIDTH...)
//   - namespaces (ReShade::BackBuffer), structs, static/const qualifiers, arrays
//   - uniforms with the UI annotations (ui_type input/drag/slider/combo/radio/color/list/
//     button, ui_label, ui_category, ui_min/max/step, ui_items with \0, ui_text...) and the
//     source semantics ReShade feeds (timer, framecount, random, pingpong, mouse*, key,
//     overlay*, screenshot, bufready_depth)
//   - textures with Width/Height/MipLevels/Format honored (RGBA8 default; RGBA16F where
//     the format says), samplers with Texture/AddressU/V/MinFilter/MagFilter states
//   - techniques with passes: VertexShader/PixelShader, RenderTarget0..7,
//     ClearRenderTargets, GenerateMipMaps, the blend/stencil states parsed (the GL runtime
//     applies blend; stencil is parsed and ignored with one log line - the app's picture
//     has no depth buffer to stencil against)
//   - the HLSL-style intrinsics: tex2D/lod/fetch/grad/size/gather, lerp/saturate/frac/ddx/
//     ddy/mul/mad/rcp/any/all/...; the ReShade namespace helpers (GetLinearizedDepth) are
//     the SHIMS' to define (this port has no depth buffer: the shim says so, the panel
//     shows the shader as running without depth)
//
// What it emits: GLSL ES 3.20, the form the phone's Mali driver takes, checked by the real
// compiler (glslang, mh4n's vendored 16.6.0) in this port's own harness BEFORE anything
// ships - the check 2.0.0 lacked, and the reason all four of its shaders died silently.
//
// The depth buffer, said plainly once more: the renderer's own, on its side of the shared
// picture; the app layer cannot have it yet. A depth-semantic texture reads a stand-in (the
// game's own picture: shapes, not distance) - shaders that need true depth (RTGI-class)
// load, run, and say so in their status line; the ones that only shade colour (the
// majority: vibrance, curves, grain, tone maps) are unaffected.

#pragma once

#include <string>
#include <vector>

namespace reshade_fx {

// ---- the model the settings UI reads --------------------------------------------------------

struct Uniform {         // one slider/check/combo of a shader file
    std::string name;
    std::string label;        // ui_label or the name
    std::string category;    // ui_category ("" : the file's own)
    std::string ui;          // input/drag/slider/combo/radio/color/list/button
    std::string tooltip;      // ui_tooltip
    std::string text;         // ui_text (a heading the panel shows above the row)
    char type = 'f';          // f=float i=int b=bool
    int components = 1;       // 1..4 (the vector types)
    float f[4] = {0, 0, 0, 0};
    int i[4] = {0, 0, 0, 0};
    float minv = 0, maxv = 0, step = 0;   // 0/0/0: no range (the panel shows a plain input)
    std::vector<std::string> items;        // combo/radio (ui_items, \0-split)
    int technique = -1;       // the technique whose pass reads it (-1: the file's globals)
    int file = -1;            // the file it was declared in (the emitter's filter)
    bool hidden = false, noreset = false;
};
struct Technique {       // one technique of a file
    std::string name;
    std::string label;        // ui_label or the name
    int file = 0;
    int enabled = 0;           // the panel's toggle, live (0/1)
    int passes = 0;            // the built pass count (0: it never ran)
    std::string status;        // the Home page's line: "3 passes" / "no pixel shaders" / the error
};
struct File {
    std::string name;          // the file's own name
    std::string status;        // the Files page's line: "parsed, 2 techniques" / the error
    int techniques = 0;
};

// the whole loaded model, owned here (the panel reads copies)
struct Model {
    std::vector<File> files;
    std::vector<Technique> techniques;
    std::vector<Uniform> uniforms;
    std::vector<std::string> log;   // the Log page (the chain's own lines, capped)
    bool on = false;                // the master toggle - off as it comes
};

// ---- the API ---------------------------------------------------------------------------------

// Load every .fx under dir (the app's own headers found beside them). One line a file in
// the log, one a technique on the Home page, one a uniform on Variables. Call once at the
// start (the app's own GL thread) and after every import or rescan.
void Load(const char* dir);

// the model (empty before the first Load)
const Model& Get();

// the settings applied live (the ini's [ReShade]: On, Tech_<i>, Val_<i> in hundredths)
void ApplyFromSettings(const char* section);

// The chain on the game's own upright picture (its GL texture), once a game frame: every
// enabled technique's passes in the files' order, the result back (0: show as before - off,
// nothing loaded, or this picture already done). The gate is the CALLER's: fsr1/topfx call
// this on a NEW picture; a redraw of the same frame costs nothing.
unsigned int Enhance(unsigned int picture_name, int picture_w, int picture_h);

// A file imported (the Files page's picker): copied into the fx dir, then the model re-read.
// Returns the status line for the panel.
std::string Import(const char* source_path, const char* fx_dir);

// The log the panel shows (a copy; the chain keeps its own)
std::vector<std::string> Log();

inline constexpr const char* kSection = "ReShade";

}  // namespace reshade_fx
