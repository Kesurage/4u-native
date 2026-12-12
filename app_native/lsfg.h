// The frame generation ADD-IN SLOT (2.2.0; 2.3.0 made it real). The app's own Simple
// frame generation stays (frame_gen.cpp, x2, no library needed); this slot lets a player
// add a frame-generation library of their own on top: a liblsfg.so in the game's USER
// FOLDER (the one with the saves and mh4u.ini - the folder a phone's file manager
// shows), copied into the app's internal storage by the app itself (Android runs no code
// from shared storage - the game's own code library is loaded the same way), opened
// with dlopen, asked for frames through THE DOCUMENTED ABI BELOW.
//
// (2.3.0) THE THREE 2.2.0 BUGS THIS FIXES: (1) the load path read a MH4U_USER variable
// that nothing in the app ever set, so no file could ever be found - the owner's "I
// can't add the dll"; (2) lsfg_frame was never called anywhere, so a library that
// loaded would have changed nothing; (3) the row never said where the file goes or
// that a Windows .dll cannot load on Android (the file must be an ARM64 liblsfg.so -
// a build of an open-source frame-generation project wired to the ABI below).
//
// THE ABI (C, stable, a library implements it to be driven by this app):
//   extern "C" int  lsfg_abi();                 // returns 1 (this ABI)
//   extern "C" int  lsfg_init(int w, int h, int mult);
//                                              // the picture's size and the wanted
//                                              // multiplier (2); 0 on success,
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

// (2.3.0) the game's user folder, told once at the start (the folder launch.txt's
// user= names: saves, mh4u.ini) - the library is read from there.
void lsfg_set_user_folder(const char* folder);
// The one case the app drives the library for: loaded and x2 asked (frame_gen.cpp's
// compose is replaced by the library's made frame; x3/x4 are refused with words on the
// row until the present loop can show two made frames between a pair).
bool lsfg_x2();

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
