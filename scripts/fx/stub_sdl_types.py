#!/usr/bin/env python3
# The stub SDL3 grows the types the panel's syntax check needs (a closed set - the goal is
# the reshade_fx API compile-check against the REAL settings_panel.cpp, not SDL itself).
p = '/tmp/glstub/SDL3/SDL.h'
s = open(p).read()
add = '''
// (the panel's syntax-check set - the types reshade_fx's callers use)
typedef Uint32 SDL_DisplayID;
typedef Uint64 SDL_WindowFlags;
typedef struct SDL_Surface SDL_Surface;
typedef Uint32 SDL_JoystickID;
typedef Uint64 SDL_TextureID;
typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;
struct SDL_Surface { int w, h; int pitch; void* pixels; Uint32 format; };
'''
if 'SDL_DisplayID' not in s:
    s += add
    open(p, 'w').write(s)
    print('SDL types added')
else:
    print('already there')
