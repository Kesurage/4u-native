// Top-screen effects ([Graphics] Bloom, and [Graphics] Upscale = sgsr1): the app-side post pipeline that shares the
// FSR 1 seam (android_main.cpp's fsr1_draw call sites) without touching FSR itself.
//
// Snapdragon Game Super Resolution 1 (Qualcomm Innovation Center, sgsr/v1 of
// github.com/SnapdragonGameStudios/snapdragon-gsr, BSD-3-Clause: THIRD_PARTY_NOTICES), its mobile edge-direction
// fragment shader as it ships, one pass: a 12-tap Lanczos-like scale-and-sharpen that votes on an edge's direction
// (their UseEdgeDirection, "a minimal cost increase"). It needs OpenGL ES 3.1 (textureGather): a Mali-G57 has 3.2.
// The name stands for Snapdragon Game Super Resolution per its licence; the setting says sgsr1.
//
// Bloom ([Graphics] Bloom, BloomStrength 0..100, BloomThreshold 0..100): the dual-filter (Kawase) chain, the mobile
// one (Arm's Nordeus case study had it 14x under a naive Gaussian at 1080p): a bright-pass downsample to half the
// picture, two more downs and two ups back, a combine onto the picture (base + bloom x strength). Every tap but the
// last works at half size or less, so the whole chain is a fraction of a full-res pass.
//
// Where: the top screen, when it is shown larger than its picture, in the draws that would put it into the window
// (android_main.cpp, where FSR 1 sits). With [Graphics] Upscale = sgsr1 the picture goes through SGSR; with Bloom on
// (any Upscale) it goes through the bloom chain first, and FSR 1's own draw calls topfx_bloom on its upright picture
// (fsr1.cpp) so the two work together. The colour filter and the colour grade ([Graphics] ColourGrade) go on the
// result as on any screen (shared_screens.cpp's Filter). Never with PS1 style (its pixels are meant to be blocks).
// Off everywhere: nothing here runs and the screens are drawn as before.
// Main thread only (SDL's renderer's).
#pragma once

#include <SDL3/SDL.h>

struct SharedScreenView;

// The settings (read again when the settings panel closes, as ApplyFsr1 does)
void topfx_set();
// The same, from values (the settings' panel, live from its draft while it is open: sgsr = Upscale = sgsr1, bloom, the
// strength 0..1 and the threshold 0..1, ps1 as ApplyFsr1's)
void topfx_set_values(bool sgsr, bool bloom, float gain, float thr, bool ps1);
// Draws `view` into `dst` of the window with SGSR 1 and/or bloom, and true; false (nothing drawn: draw it as before).
// Handles [Graphics] Upscale = sgsr1, and bloom alone (any Upscale): upright picture, bloom chain, then SGSR or the
// plain (bilinear) scale.
bool topfx_draw(SDL_Renderer* renderer, SharedScreenView& view, const SDL_FRect& dst, int win_w, int win_h);
// The dual-Kawase bloom on a picture of its own (in place: a copy pass puts it back), as fsr1.cpp calls it after its
// upright draw. No-op with Bloom off.
bool topfx_bloom(SDL_Renderer* renderer, SDL_Texture* picture, int w, int h);
// (1.1.2) the bloom's half-size result alone (the chain's b0), for a scaler to add as it scales - fsr1's EASU binds it
// as a second sampler, which saves the combine and the copy-back passes of the in-place chain (both the picture's full
// size: the pair the player's fps felt). The texture is topfx's own, valid until the next frame's call. Gain 0 or the
// bloom off: false, none made. GLuint (not GL's own type): the header stays free of GL includes.
bool topfx_bloom_result(SDL_Renderer* renderer, SDL_Texture* picture, int w, int h, unsigned int* out_name, int* out_w,
                        int* out_h, float* out_gain);
// The GL context was lost (SDL_EVENT_RENDER_DEVICE_RESET): every program and picture made again when needed
void topfx_reset();

// ---- Screen-space indirect (1.3.14, topfx_gi.cpp) ----
// One bounce of screen-space indirect light, colour only: the picture's bright things (a weapon's
// element glow, lava, a torch) lend their colour to the dark pixels around them. Bunnell's disk
// law (GPU Gems 2 ch.14) written for this port's GLES3 chain from the published math - no ReShade
// shader is ported (iMMERSE/qUINT forbid redistribution, RadiantGI is BY-ND: topfx_gi.cpp's own
// header comment says why). [Graphics] IndirectLight (on/off), GiStrength (0..100), GiRadius
// (0..100). Read again with the settings, as topfx_set is.
void topfx_gi_set();
// The context was lost: the chain's programs and pictures again when needed
void topfx_gi_reset();
// (1.3.15) the chain's switch, for topfx_draw's own path test: true when the settings say on
bool topfx_gi_on();
// (1.3.17) called once per presented frame (android_main): the bounce is computed once a
// picture and reused within the same present (framegen's made picture, a 120 Hz double-show)
void topfx_gi_new_picture();
// (1.3.15) the bounce added back INTO the picture in place (its quarter-res texture, one
// full-size pass), for the paths with no scaler to fuse it (fsr1, native, smooth) - the
// 'does not work' bug's fix: the toggle now does something whatever the upscale mode is.
bool topfx_gi_add(unsigned int picture_name, int picture_w, int picture_h, SDL_Renderer* renderer,
                  unsigned int bounce_made = 0);  // (1.3.16) the bounce already computed this frame, or 0
// The twin topfx_gi_add wrote (null: no add ran this frame), for the caller to show in the
// place of the picture
SDL_Texture* topfx_gi_added();
// (1.3.16) The native-res path's one-call form (no scaler runs, both draw functions
// decline): the VIEW drawn upright into topfx's own picture, its bounce added in place, the
// enhanced twin returned for a plain-texture draw - or null (draw the view as before).
SDL_Texture* topfx_gi_enhance(SDL_Renderer* renderer, SharedScreenView& view);
// The bounce of the upright picture, half size, denoised - for the SGSR scale pass to add beside
// the bloom's gain (topfx_draw's fuse). Takes the picture's GL name, its size, and the renderer
// (the bounce's own textures are SDL ones, made through it). Run inside the caller's taken
// GLSave. 0 (add nothing) if off, uncompiled, or the size refused.
unsigned int topfx_gi_bounce(unsigned int picture_name, int picture_w, int picture_h, SDL_Renderer* renderer);
