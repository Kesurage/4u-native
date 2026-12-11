# Continuing the 2.1.0 work - for the next session

Everything is saved. The repo is at commit b55edf7 (local; the last push failed - the token
may be expired, re-supply one to push). This file is the map.

## Where things are
- /home/z/my-project/download/2.1.0_STATE.md - the full state: what the player's log proved,
  what is fixed, what remains, in order, with the exact reasons.
- /home/z/my-project/download/*.fx, *.fxh - the legal test corpus:
  NGLighting.fx + NGLighting-Shader.fxh + NGLightingUI.fxh + NGLighting-Configs.fxh (CC0,
  the RTGI-class shader - the parse proof), Vibrance/Curves/CAS/LumaSharpen/Levels/
  FilmGrain.fx (SweetFX, MIT), Deband.fx + UIMask.fx (MIT), ReShade.fxh + ReShadeUI.fxh (CC0,
  kept as reference; the port writes its own clean-room shims).
- /home/z/my-project/scripts/fx/glslang_validate.cpp - THE tool: the real GLSL compiler
  (glslang 16.6.0, vendored in mh4n/native/third_party/glslang, built to
  scripts/glslang_build/libglslang.a). Rebuild the CLI:
    g++ -std=c++17 -I mh4n/native/third_party/glslang -I mh4n/native/third_party/glslang/glslang \
        scripts/fx/glslang_validate.cpp scripts/glslang_build/libglslang.a \
        -o /tmp/glslang_validate -lpthread
  It validates pure GLSL (no SPIR-V client), version-aware: '#version 320 es' -> ES 3.20,
  no #version -> ES 1.00. This is what 2.0.0 lacked: every emitted shader must pass this.
- /home/z/my-project/scripts/glslang_build/ - the built lib (6MB, 32 objs) + build script.
- /home/z/my-project/scripts/fx/reshade_fx_harness.c, panel_block_test.cpp - the older tools.
- /home/z/my-project/app_native/reshade_fx.h + reshade_fx.cpp - the rewrite in progress:
  part 1 (the full preprocessor) COMPILES CLEAN; the parser and emitter are part 2 and 3.
- /tmp may be gone between sessions: the stubs are regenerable (see 2.1.0_STATE.md), the
  validator rebuild line is above, 2.0.0's emissions are re-derivable from git (dea9fbd).

## The next steps, in order (the detail in 2.1.0_STATE.md)
1. PART 2: the parser over the preprocessed stream (namespaces, structs, arrays, static/
   const, the ui_* annotations with ui_items \0, textures Width/Height/MipLevels/Format,
   samplers, functions, techniques with the pass-state table).
2. PART 3: the GLSL ES 3.20 emitter - NO space between a type word and '(' (the 2.0.0 bug
   the validator caught: 'float (k)'), helpers before callers, semantics wired, intrinsics
   translated, uniforms fed per pass.
3. The GL runtime: no copy when idle (their lag), GLSave wrap, serial gate, REAL info logs
   (the empty-log bug: read INFO_LOG_LENGTH, use length-1, NUL-terminate).
4. The clean-room shims (the port's own ReShade.fxh/ReShadeUI.fxh).
5. The ReShade APP UI: a top-level ReShade section - Home / Variables / Files (IMPORT via
   the Android file picker) / Log. The "separate spot" the player named.
6. The corpus through parser + validator (NGLighting must parse; SweetFX must emit+pass).
7. SHIP 2.1.0-g100 versionCode 62, release g100-69, changelog owning 2.0.0 line by line.

## The player's answers to carry into the next round
- "Doesn't work" - true: all four shaders died on the driver (log lines 19-24), the colour
  filter too (S0022, since the Dec 9 driver update - fixed in 36b21ed).
- "Lag" - my per-frame copy of a dead chain; fixed by design in the new reshade_fx.h.
- "No import button" - the Files page's picker is part 5, not built yet.
- "Port the actual Reshade app... separate spot" - the top-level ReShade section, part 5.
- "Like RTGI or any shader" - NGLighting (CC0) is the legal RTGI-class proof target;
  RTGI itself is all-rights-reserved and must never be bundled.
