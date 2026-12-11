// The offline whole-tree syntax check's SDL3 stub: the types + functions the app_native
// tree references. The real build uses the vendored SDL 3.4.18 (scripts/build_sdl3.sh);
// this header only needs to declare the same names so the sandbox can type-check.
#ifndef _FXSTUB_SDL3
#define _FXSTUB_SDL3
#include <cstdint>
#include <cstddef>
#include <cstdarg>
#include <cstdio>
#include <cfloat>

typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;
typedef struct SDL_mutex SDL_Mutex;
typedef struct SDL_Thread SDL_Thread;
typedef struct SDL_Cursor SDL_Cursor;
typedef struct SDL_AudioSpec SDL_AudioSpec;
typedef struct SDL_Gamepad SDL_Gamepad;
typedef struct SDL_Joystick SDL_Joystick;
typedef struct SDL_Sensor SDL_Sensor;
typedef struct SDL_Haptic SDL_Haptic;
typedef uint32_t SDL_EventType;
typedef uint32_t SDL_DisplayID;
typedef uint64_t SDL_WindowFlags;
typedef uint32_t SDL_JoystickID;
typedef uint8_t Uint8; typedef uint16_t Uint16; typedef uint32_t Uint32; typedef uint64_t Uint64;
typedef int8_t Sint8; typedef int16_t Sint16; typedef int32_t Sint32; typedef int64_t Sint64;

struct SDL_FPoint { float x, y; };
struct SDL_FRect { float x, y, w, h; };
struct SDL_Rect { int x, y, w, h; };
struct SDL_Point { int x, y; };
struct SDL_DisplayMode { int w, h; float refresh; unsigned int id; };
struct SDL_Locale { const char* language; const char* country; };

typedef union SDL_Event {
    uint32_t type;
    struct { uint32_t type; uint32_t timestamp; } common;
    struct { uint32_t type; uint32_t timestamp; float x, y; float xrel, yrel; } motion;
    struct { uint32_t type; uint32_t timestamp; int32_t x, y; uint8_t button; uint8_t clicks; uint8_t state; } button;
    struct { uint32_t type; uint32_t timestamp; float x, y; float dx, dy; } wheel;
    struct { uint32_t type; int32_t data1, data2; int32_t w, h; float scale; uint32_t windowID; uint32_t timestamp; } window;
    struct { uint32_t type; uint32_t timestamp; int32_t code; int32_t scancode; uint16_t mod; uint8_t down; uint8_t repeat; uint32_t windowID; } key;
    struct { uint32_t type; uint32_t timestamp; float x, y; float dx, dy; float pressure; uint64_t fingerID; uint32_t windowID; } finger;
    struct { uint32_t type; int32_t which; } device;
    uint8_t padding[64];
} SDL_Event;

// the hints + init + event constants the tree names
#define SDL_INIT_VIDEO 0x1u
#define SDL_INIT_AUDIO 0x10u
#define SDL_INIT_GAMEPAD 0x20u
#define SDL_INIT_JOYSTICK 0x200u
#define SDL_INIT_EVENTS 0x4000u
#define SDL_INIT_SENSOR 0x8000u
#define SDL_INIT_HAPTIC 0x1000u
#define SDL_EVENT_QUIT 0x100
#define SDL_EVENT_TERMINATING 0x2101
#define SDL_EVENT_LOW_MEMORY 0x2102
#define SDL_EVENT_DID_ENTER_BACKGROUND 0x220
#define SDL_EVENT_WILL_ENTER_FOREGROUND 0x221
#define SDL_EVENT_DID_ENTER_FOREGROUND 0x222
#define SDL_EVENT_KEY_DOWN 0x300
#define SDL_EVENT_KEY_UP 0x301
#define SDL_EVENT_KEYMAP_CHANGED 0x304
#define SDL_EVENT_TEXT_EDITING 0x302
#define SDL_EVENT_TEXT_INPUT 0x303
#define SDL_EVENT_MOUSE_MOTION 0x400
#define SDL_EVENT_MOUSE_BUTTON_DOWN 0x401
#define SDL_EVENT_MOUSE_BUTTON_UP 0x402
#define SDL_EVENT_MOUSE_WHEEL 0x403
#define SDL_EVENT_MOUSE_ADDED 0x404
#define SDL_EVENT_MOUSE_REMOVED 0x405
#define SDL_EVENT_FINGER_DOWN 0x700
#define SDL_EVENT_FINGER_UP 0x701
#define SDL_EVENT_FINGER_MOTION 0x702
#define SDL_EVENT_WINDOW_SHOWN 0x202
#define SDL_EVENT_WINDOW_HIDDEN 0x203
#define SDL_EVENT_WINDOW_EXPOSED 0x204
#define SDL_EVENT_WINDOW_MOVED 0x205
#define SDL_EVENT_WINDOW_RESIZED 0x206
#define SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED 0x207
#define SDL_EVENT_WINDOW_MINIMIZED 0x208
#define SDL_EVENT_WINDOW_MAXIMIZED 0x20A
#define SDL_EVENT_WINDOW_RESTORED 0x20D
#define SDL_EVENT_WINDOW_MOUSE_ENTER 0x20E
#define SDL_EVENT_WINDOW_MOUSE_LEAVE 0x20F
#define SDL_EVENT_WINDOW_FOCUS_GAINED 0x20C
#define SDL_EVENT_WINDOW_FOCUS_LOST 0x20B
#define SDL_EVENT_WINDOW_CLOSE_REQUESTED 0x209
#define SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED 0x216
#define SDL_EVENT_WINDOW_SAFE_AREA_CHANGED 0x217
#define SDL_EVENT_RENDER_DEVICE_RESET 0x2100
#define SDL_EVENT_RENDER_TARGETS_RESET 0x2101
#define SDL_WINDOW_FULLSCREEN 0x1ull
#define SDL_WINDOW_HIGH_PIXEL_DENSITY 0x2ull
#define SDL_WINDOW_BORDERLESS 0x4ull
#define SDL_WINDOW_RESIZABLE 0x8ull
#define SDL_WINDOW_HIDDEN 0x10ull
#define SDL_WINDOW_ALWAYS_ON_TOP 0x20ull
#define SDL_WINDOW_UTILITY 0x40ull
#define SDL_TEXTUREACCESS_TARGET 2
#define SDL_TEXTUREACCESS_STREAMING 1
#define SDL_SCALEMODE_LINEAR 1
#define SDL_SCALEMODE_NEAREST 0
#define SDL_PIXELFORMAT_RGBA32 0x33634152u
#define SDL_BLENDMODE_BLEND 1
#define SDL_BLENDMODE_NONE 4
#define SDL_LOGICAL_PRESENTATION_DISABLED 0
#define SDL_FLIP_NONE 0
#define SDLCALL
#define SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER "SDL.texture.opengles2.texture"
#define SDL_HINT_ORIENTATIONS "SDL_HINT_ORIENTATIONS"
#define SDL_HINT_ANDROID_TRAP_BACK_BUTTON "SDL_HINT_ANDROID_TRAP_BACK_BUTTON"
#define SDL_HINT_ANDROID_BLOCK_ON_PAUSE "SDL_HINT_ANDROID_BLOCK_ON_PAUSE"
#define SDL_HINT_RETURN_KEY_HIDES_IME "SDL_HINT_RETURN_KEY_HIDES_IME"
#define SDL_HINT_ANDROID_LOW_LATENCY_AUDIO "SDL_HINT_ANDROID_LOW_LATENCY_AUDIO"
#define SDL_HINT_ENABLE_SCREEN_KEYBOARD "SDL_HINT_ENABLE_SCREEN_KEYBOARD"
#define SDL_HINT_MOUSE_RELATIVE_MODE "SDL_HINT_MOUSE_RELATIVE_MODE"
#define SDL_HINT_APP_NAME "SDL_HINT_APP_NAME"
#define SDL_HINT_RENDER_VSYNC "SDL_HINT_RENDER_VSYNC"
#define SDL_HINT_VIDEO_ALLOW_SCREENSAVER "SDL_HINT_VIDEO_ALLOW_SCREENSAVER"

extern "C" {
// time
unsigned long long SDL_GetTicks(void);
unsigned long long SDL_GetTicksNS(void);
unsigned long long SDL_GetPerformanceCounter(void);
unsigned long long SDL_GetPerformanceFrequency(void);
void SDL_Delay(unsigned int);
// init
int SDL_Init(unsigned int);
int SDL_InitSubSystem(unsigned int);
void SDL_QuitSubSystem(unsigned int);
void SDL_Quit(void);
void SDL_SetMainReady(void);
int SDL_EnterAppMainCallback(int, char**, int (*)(void*, int, void*), void*);
int SDL_InitAudio(int, void*);
// errors + platform
const char* SDL_GetError(void);
void SDL_ClearError(void);
const char* SDL_GetPlatform(void);
const char* SDL_GetAndroidInternalStoragePath(void);
const char* SDL_GetAndroidExternalStoragePath(void);
void* SDL_GetAndroidJNIEnv(void);
void* SDL_GetAndroidActivity(void);
char* SDL_GetBasePath(void);
char* SDL_GetPrefPath(const char*, const char*);
// events
int SDL_PollEvent(SDL_Event*);
int SDL_WaitEventTimeout(SDL_Event*, int);
int SDL_PushEvent(SDL_Event*);
void SDL_PumpEvents(void);
void SDL_SetEventEnabled(uint32_t, bool);
int SDL_AddEventWatch(int (*)(void*, SDL_Event*), void*);
void SDL_RemoveEventWatch(int (*)(void*, SDL_Event*), void*);
SDL_Window* SDL_GetKeyboardFocus(void);
SDL_Window** SDL_GetWindows(int*);
SDL_DisplayID* SDL_GetDisplays(int*);
int SDL_GetDisplayForWindow(SDL_Window*);
// windows
SDL_Window* SDL_CreateWindow(const char*, int, int, SDL_WindowFlags);
void SDL_DestroyWindow(SDL_Window*);
unsigned long long SDL_GetWindowFlags(SDL_Window*);
void SDL_SetWindowTitle(SDL_Window*, const char*);
void SDL_SetWindowSize(SDL_Window*, int, int);
void SDL_GetWindowSizeInPixels(SDL_Window*, int*, int*);
void SDL_SetWindowFullscreen(SDL_Window*, bool);
void SDL_SetWindowPosition(SDL_Window*, int, int);
float SDL_GetWindowDisplayScale(SDL_Window*);
float SDL_GetWindowPixelDensity(SDL_Window*);
int SDL_GetWindowSafeArea(SDL_Window*, int*, int*, int*, int*);
void SDL_MinimizeWindow(SDL_Window*);
void SDL_MaximizeWindow(SDL_Window*);
void SDL_RestoreWindow(SDL_Window*);
void SDL_RaiseWindow(SDL_Window*);
void SDL_ShowWindow(SDL_Window*);
void SDL_HideWindow(SDL_Window*);
// renderers
SDL_Renderer* SDL_CreateRenderer(SDL_Window*, const char*);
void SDL_DestroyRenderer(SDL_Renderer*);
int SDL_GetNumRenderDrivers(void);
const char* SDL_GetRenderDriverName(int);
const char* SDL_GetRendererName(SDL_Renderer*);
const char* SDL_GetCurrentVideoDriver(void);
int SDL_GetCurrentRenderOutputSize(SDL_Renderer*, int*, int*);
int SDL_GetRenderOutputSize(SDL_Renderer*, int*, int*);
int SDL_RenderClear(SDL_Renderer*);
void SDL_RenderPresent(SDL_Renderer*);
void SDL_FlushRenderer(SDL_Renderer*);
int SDL_SetRenderVSync(SDL_Renderer*, int);
int SDL_GetRenderVSync(SDL_Renderer*, int*);
int SDL_SetRenderDrawBlendMode(SDL_Renderer*, int);
int SDL_SetRenderDrawColor(SDL_Renderer*, unsigned char, unsigned char, unsigned char, unsigned char);
int SDL_SetRenderLogicalPresentation(SDL_Renderer*, int, int, int);
int SDL_GetRenderLogicalPresentation(SDL_Renderer*, int*, int*, int*);
int SDL_SetRenderScale(SDL_Renderer*, float, float, float, float);
void SDL_GetRenderScale(SDL_Renderer*, float*, float*, float*, float*);
SDL_Texture* SDL_CreateTexture(SDL_Renderer*, unsigned int, int, int, int);
void SDL_DestroyTexture(SDL_Texture*);
void SDL_SetTextureScaleMode(SDL_Texture*, int);
void SDL_SetTextureBlendMode(SDL_Texture*, int);
void* SDL_GetTextureProperties(SDL_Texture*);
long long SDL_GetNumberProperty(void*, const char*, long long);
SDL_Texture* SDL_GetRenderTarget(SDL_Renderer*);
int SDL_SetRenderTarget(SDL_Renderer*, SDL_Texture*);
int SDL_UpdateTexture(SDL_Texture*, const SDL_FRect*, const void*, int);
int SDL_LockTexture(SDL_Texture*, const SDL_FRect*, void**, int*);
void SDL_UnlockTexture(SDL_Texture*);
int SDL_RenderCopy(SDL_Renderer*, SDL_Texture*, const SDL_FRect*, const SDL_FRect*);
void SDL_RenderGeometry(SDL_Renderer*, SDL_Texture*, const void*, int, const void*, int, int);
// GL
void* SDL_GL_CreateContext(SDL_Window*);
int SDL_GL_MakeCurrent(SDL_Window*, void*);
int SDL_GL_SetSwapInterval(int);
void SDL_GL_SwapWindow(SDL_Window*);
void* SDL_GL_GetProcAddress(const char*);
int SDL_GL_SetAttribute(int, int);
int SDL_GL_GetAttribute(int, int*);
// text input + locale
void SDL_StartTextInput(SDL_Window*);
void SDL_StopTextInput(SDL_Window*);
void SDL_SetTextInputArea(SDL_Window*, const SDL_Rect*, int);
SDL_Locale** SDL_GetPreferredLocales(int*);
int SDL_OpenURL(const char*);
void SDL_ShowSimpleMessageBox(unsigned int, const char*, const char*, SDL_Window*);
// memory + strings
void SDL_free(void*);
int SDL_strncasecmp(const char*, const char*, size_t);
int SDL_SetHint(const char*, const char*);
const char* SDL_GetHint(const char*);
void* SDL_LoadFile(const char*, size_t*);
int SDL_HideCursor(void);
int SDL_ShowCursor(void);
int SDL_CaptureMouse(SDL_Window*);
int SDL_GetDesktopMousePosition(float*, float*);
// joysticks + gamepads
int SDL_NumJoysticks(void);
SDL_JoystickID* SDL_GetJoysticks(int*);
const char* SDL_GetJoystickName(SDL_Joystick*);
SDL_JoystickID SDL_GetJoystickInstanceID(SDL_Joystick*);
void SDL_CloseJoystick(SDL_Joystick*);
int SDL_NumSensors(void);
}
#endif
