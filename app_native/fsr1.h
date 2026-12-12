// The top screen's picture chain (1.0.2, S6; 2.4.0 the FSR 1 passes are gone). What
// remains here, drawn when its rows ask for it, at any upscale setting (the 2.3.0 gate):
// the Sharp bilinear upscale kernel (the Upscale filter row's own pass: the blend snapped
// to the picture's texel grid, the pixel-break fix) and FXAA (the Smooth edges row: at
// the picture's own size when no scaler runs, on the scaled result when one does).
// The picture is drawn upright into a render target of its own size
// (shared_screens_draw_upright), the kernel runs picture -> shown when a scale is asked
// for, FXAA last; the result is drawn as a screen SDL would draw (shared_screens_draw:
// the colour filter goes on it as on the game's own). The game draws its HUD and its
// text into the same picture, so they are scaled with it. Never with PS1 style (its
// pixels are meant to be blocks) nor on a context without OpenGL ES 3.0 (the log says
// so). Off, or the picture shown at its size or smaller with no kernel: nothing here
// runs and the screens are drawn as before. Main thread only (SDL's renderer's).
#pragma once

#include <SDL3/SDL.h>

struct SharedScreenView;

// (2.4.0) FSR 1's setter is a no-op kept one version for any caller still reaching it;
// the sharpness row and the row that set it are gone.
void fsr1_set(bool on, float sharpness);
// The chain's settings (the panel's draft while it is open, the saved ones otherwise):
// the kernel (0 smooth, 1 sharp bilinear) and FXAA.
void fsr1_picture_chain(int filter, bool fxaa);
// Draws `view` into `dst` of the window with the chain and true, or false (nothing
// drawn: draw it as before)
bool fsr1_draw(SDL_Renderer* renderer, SharedScreenView& view, const SDL_FRect& dst, int win_w, int win_h);
// The GL context was lost (SDL_EVENT_RENDER_DEVICE_RESET): every program and picture made again when needed
void fsr1_reset();
