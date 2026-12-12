// The frame generation ADD-IN SLOT (2.2.0, the owner's ask: "add lossless scaling frame
// generation that I need to add the dll (look at some open source case) alongside the
// already frame generation"). The app's own Simple frame generation stays (frame_gen.cpp,
// x2, no library needed); this slot lets a player add a frame-generation library of their
// own on top: a liblsfg.so in the app's files folder, opened with dlopen when Frame
// generation is on, asked for frames through THE DOCUMENTED ABI BELOW. Nothing is
// faked: with no library the app's own runs exactly as before; with one that does not
// speak the ABI the row and log say so in the library's own words.
//
// THE ABI (C, stable, a library implements it to be driven by this app):
//   extern "C" int  lsfg_abi();                 // returns 1 (this ABI)
//   extern "C" int  lsfg_init(int w, int h, int mult);
//                                              // the picture's size and the wanted
//                                              // multiplier (2, 3, 4); 0 on success,
//                                              // a nonzero error code otherwise
//   extern "C" int  lsfg_frame(unsigned src, unsigned* dst, int count);
//                                              // one game frame in `src` (a GL texture
//                                              // name, RGBA8, w x h); the library draws
//                                              // `count` made frames into the textures
//                                              // in `dst` (its own handles are fine:
//                                              // pass them back as GL textures); 0 ok
//   extern "C" void lsfg_shutdown();
// A library built from the public LSFG cases (the open-source framegen projects) against
// these four calls works: the app holds the GL context, the library draws with it.
#pragma once

// The state of the add-in: 0 never tried, 1 loaded and speaking the ABI, -1 tried and
// refused (the honest word in lsfg_status()).
int lsfg_try_load();
// The library's own words for its state (shown on the row): "not loaded" / "loaded,
// xN" / the refusal.
const char* lsfg_status();
int lsfg_multiplier();
// The wanted multiplier (2/3/4), set from the settings before the load.
void lsfg_set_multiplier(int mult);
// One frame through the library: src (GL texture, the game's upright picture) -> count
// made frames drawn into dst[]. False: the library could not (the caller falls back).
bool lsfg_frame(unsigned src, unsigned* dst, int count, int w, int h);
// The context was lost / the library is done.
void lsfg_unload();
