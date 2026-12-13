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
typedef struct SDL_Surface { int w, h; void* pixels; int pitch; unsigned int format; } SDL_Surface;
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
typedef uint64_t SDL_FingerID;
typedef uint64_t SDL_TouchID;
typedef uint32_t SDL_PropertiesID;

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

typedef enum SDL_GamepadButton { SDL_GAMEPAD_BUTTON_INVALID = -1, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_GUIDE, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT } SDL_GamepadButton;
typedef union SDL_Event {
    uint32_t type;
    struct { uint32_t type; uint32_t timestamp; } common;
    struct { uint32_t type; uint32_t timestamp; float x, y; float xrel, yrel; } motion;
    struct { uint32_t type; uint32_t timestamp; int32_t x, y; uint8_t button; uint8_t clicks; uint8_t state; } button;
    struct { uint32_t type; uint32_t timestamp; float x, y; float dx, dy; } wheel;
    struct { uint32_t type; int32_t data1, data2; int32_t w, h; float scale; uint32_t windowID; uint32_t timestamp; } window;
    struct { uint32_t type; uint32_t timestamp; int32_t code; int32_t scancode; uint16_t mod; uint8_t down; uint8_t repeat; uint32_t windowID; } key;
    struct { uint32_t type; uint32_t timestamp; float x, y; float dx, dy; float pressure; uint64_t fingerID; uint32_t windowID; } tfinger;
    struct { uint32_t type; int32_t which; } device;
    struct { uint32_t type; uint64_t timestamp; SDL_JoystickID which; uint8_t button; uint8_t down; uint8_t state; uint32_t windowID; } gbutton;
    struct { uint32_t type; uint64_t timestamp; SDL_JoystickID which; uint8_t axis; int16_t value; uint32_t windowID; } gaxis;
    struct { uint32_t type; uint64_t timestamp; SDL_JoystickID which; uint8_t hat; uint8_t value; uint32_t windowID; } jhat;
    struct { uint32_t type; uint64_t timestamp; SDL_JoystickID which; uint8_t axis; int16_t value; } jaxis;
    struct { uint32_t type; uint64_t timestamp; SDL_JoystickID which; uint8_t button; uint8_t state; } jbutton;
    struct { uint32_t type; uint64_t timestamp; uint32_t windowID; const char* text; } text;
    struct { uint32_t type; uint64_t timestamp; SDL_GamepadButton button; bool down; float value; } gpadd;
    uint8_t padding[64];
} SDL_Event;
// (the tree names the touch member tfinger - the real SDL3 uses the same layout)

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
int SDL_AddEventWatch(bool (*)(void*, SDL_Event*), void*);
void SDL_RemoveEventWatch(bool (*)(void*, SDL_Event*), void*);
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
int SDL_SetRenderScale(SDL_Renderer*, float, float);
void SDL_GetRenderScale(SDL_Renderer*, float*, float*);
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
int SDL_StartTextInputWithProperties(SDL_Window*, SDL_PropertiesID);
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
enum { SDL_CAPITALIZE_NONE = 0, SDL_CAPITALIZE_LETTERS = 1, SDL_CAPITALIZE_WORDS = 2, SDL_CAPITALIZE_SENTENCES = 3 };
enum { SDL_TEXTINPUT_TYPE_TEXT = 0, SDL_TEXTINPUT_TYPE_TEXT_NAME = 1, SDL_TEXTINPUT_TYPE_TEXT_EMAIL = 2, SDL_TEXTINPUT_TYPE_TEXT_PASSWORD = 3, SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_VISIBLE = 4, SDL_TEXTINPUT_TYPE_TEXT_USERNAME = 5, SDL_TEXTINPUT_TYPE_TEXT_EMAIL_VISIBLE = 6, SDL_TEXTINPUT_TYPE_NUMBER = 7, SDL_TEXTINPUT_TYPE_NUMBER_PASSWORD_VISIBLE = 8 };
#define SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN "SDL.textinput.autocorrect"
#define SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER "SDL.textinput.capitalization"
#define SDL_PROP_TEXTINPUT_TYPE_NUMBER "SDL.textinput.type.number"
extern "C" {
SDL_PropertiesID SDL_CreateProperties(void);
void SDL_DestroyProperties(SDL_PropertiesID);
int SDL_SetNumberProperty(SDL_PropertiesID, const char*, long long);
int SDL_SetStringProperty(SDL_PropertiesID, const char*, const char*);
const SDL_DisplayMode* SDL_GetDesktopDisplayMode(SDL_DisplayID);
const SDL_DisplayMode* SDL_GetCurrentDisplayMode(SDL_DisplayID);
int SDL_GetDesktopDisplayModeForID(SDL_DisplayID, SDL_DisplayMode*);
}
#define SDL_EVENT_JOYSTICK_AXIS_MOTION 0x601
#define SDL_EVENT_JOYSTICK_HAT_MOTION 0x602
#define SDL_EVENT_JOYSTICK_BUTTON_DOWN 0x603
#define SDL_EVENT_JOYSTICK_BUTTON_UP 0x604
#define SDL_EVENT_JOYSTICK_ADDED 0x605
#define SDL_EVENT_JOYSTICK_REMOVED 0x606
#define SDL_EVENT_GAMEPAD_AXIS_MOTION 0x650
#define SDL_EVENT_GAMEPAD_BUTTON_DOWN 0x651
#define SDL_EVENT_GAMEPAD_BUTTON_UP 0x652
#define SDL_EVENT_GAMEPAD_REMAPPED 0x653
#define SDL_EVENT_GAMEPAD_ADDED 0x654
#define SDL_EVENT_GAMEPAD_REMOVED 0x655
#define SDL_EVENT_KEYBOARD_ADDED 0x308
#define SDL_EVENT_KEYBOARD_REMOVED 0x309
#define SDL_EVENT_FINGER_CANCELED 0x703
#define SDL_MOUSE_TOUCHID 0xFFFFFFFFFFFFFFFFull

typedef enum SDL_GamepadAxis { SDL_GAMEPAD_AXIS_INVALID = -1, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER } SDL_GamepadAxis;
typedef enum SDL_JoystickHat { SDL_HAT_CENTERED, SDL_HAT_UP, SDL_HAT_RIGHT, SDL_HAT_DOWN, SDL_HAT_LEFT } SDL_JoystickHat;
typedef enum SDL_Scancode_ { SDL_SCANCODE_UNKNOWN = 0, SDL_SCANCODE_A = 4, SDL_SCANCODE_Z = 29, SDL_SCANCODE_0 = 39, SDL_SCANCODE_9 = 48, SDL_SCANCODE_RETURN = 40, SDL_SCANCODE_ESCAPE = 41, SDL_SCANCODE_BACKSPACE = 42, SDL_SCANCODE_TAB = 43, SDL_SCANCODE_SPACE = 44, SDL_SCANCODE_RIGHT = 79, SDL_SCANCODE_LEFT = 80, SDL_SCANCODE_DOWN = 81, SDL_SCANCODE_UP = 82, SDL_SCANCODE_GRAVE = 53, SDL_SCANCODE_MINUS = 45, SDL_SCANCODE_EQUALS = 46, SDL_SCANCODE_LCTRL = 224, SDL_SCANCODE_LSHIFT = 225, SDL_SCANCODE_LALT = 226, SDL_SCANCODE_F1 = 58, SDL_SCANCODE_F12 = 69, SDL_SCANCODE_AC_HOME = 74, SDL_SCANCODE_AC_BACK = 76, SDL_SCANCODE_O = 18, SDL_SCANCODE_P = 19, SDL_SCANCODE_I = 12, SDL_SCANCODE_U = 24, SDL_SCANCODE_Y = 28, SDL_SCANCODE_T = 23, SDL_SCANCODE_R = 21, SDL_SCANCODE_E = 8, SDL_SCANCODE_W = 26, SDL_SCANCODE_Q = 20, SDL_SCANCODE_M = 16, SDL_SCANCODE_N = 17, SDL_SCANCODE_B = 5, SDL_SCANCODE_V = 25, SDL_SCANCODE_C = 6, SDL_SCANCODE_X = 27, SDL_SCANCODE_D = 7, SDL_SCANCODE_F = 9, SDL_SCANCODE_G = 10, SDL_SCANCODE_H = 11, SDL_SCANCODE_J = 13, SDL_SCANCODE_K = 14, SDL_SCANCODE_L = 15, SDL_SCANCODE_SEMICOLON = 51, SDL_SCANCODE_APOSTROPHE = 52, SDL_SCANCODE_LEFTBRACKET = 47, SDL_SCANCODE_RIGHTBRACKET = 48, SDL_SCANCODE_BACKSLASH = 49, SDL_SCANCODE_COMMA = 54, SDL_SCANCODE_PERIOD = 55, SDL_SCANCODE_SLASH = 56, SDL_SCANCODE_1 = 30, SDL_SCANCODE_2 = 31, SDL_SCANCODE_3 = 32, SDL_SCANCODE_4 = 33, SDL_SCANCODE_5 = 34, SDL_SCANCODE_6 = 35, SDL_SCANCODE_7 = 36, SDL_SCANCODE_8 = 37, SDL_SCANCODE_KP_0 = 90, SDL_SCANCODE_KP_1 = 89, SDL_SCANCODE_KP_2 = 91, SDL_SCANCODE_KP_3 = 92, SDL_SCANCODE_KP_4 = 93, SDL_SCANCODE_KP_5 = 94, SDL_SCANCODE_KP_6 = 95, SDL_SCANCODE_KP_7 = 96, SDL_SCANCODE_KP_8 = 97, SDL_SCANCODE_KP_9 = 98, SDL_SCANCODE_KP_PLUS = 87, SDL_SCANCODE_KP_MINUS = 86, SDL_SCANCODE_KP_MULTIPLY = 85, SDL_SCANCODE_KP_DIVIDE = 84, SDL_SCANCODE_KP_PERIOD = 99, SDL_SCANCODE_KP_ENTER = 88, SDL_SCANCODE_F2 = 59, SDL_SCANCODE_F3 = 60, SDL_SCANCODE_F4 = 61, SDL_SCANCODE_F5 = 62, SDL_SCANCODE_F6 = 63, SDL_SCANCODE_F7 = 64, SDL_SCANCODE_F8 = 65, SDL_SCANCODE_F9 = 66, SDL_SCANCODE_F10 = 67, SDL_SCANCODE_F11 = 68, SDL_SCANCODE_DELETE = 76, SDL_SCANCODE_INSERT = 73, SDL_SCANCODE_HOME = 74, SDL_SCANCODE_END = 77, SDL_SCANCODE_PAGEUP = 75, SDL_SCANCODE_PAGEDOWN = 78, SDL_SCANCODE_NUMLOCKCLEAR = 82, SDL_SCANCODE_CAPSLOCK = 57, SDL_SCANCODE_PAUSE = 72, SDL_SCANCODE_SLASH_ = 56, SDL_SCANCODE_NONUSHASH = 50, SDL_SCANCODE_APPLICATION = 101, SDL_SCANCODE_POWER = 102, SDL_SCANCODE_EXECUTE = 116, SDL_SCANCODE_HELP = 117, SDL_SCANCODE_MENU = 118, SDL_SCANCODE_SELECT = 119, SDL_SCANCODE_STOP = 120, SDL_SCANCODE_AGAIN = 121, SDL_SCANCODE_UNDO = 122, SDL_SCANCODE_CUT = 123, SDL_SCANCODE_COPY = 124, SDL_SCANCODE_PASTE = 125, SDL_SCANCODE_FIND = 126, SDL_SCANCODE_MUTE = 127, SDL_SCANCODE_VOLUMEUP = 128, SDL_SCANCODE_VOLUMEDOWN = 129, SDL_SCANCODE_LOCKINGCAPSLOCK = 130, SDL_SCANCODE_LOCKINGNUMLOCK = 131, SDL_SCANCODE_LOCKINGSCROLLLOCK = 132, SDL_SCANCODE_KP_COMMA = 133, SDL_SCANCODE_KP_EQUALSIGN = 134, SDL_SCANCODE_RSHIFT = 229, SDL_SCANCODE_RCTRL = 228, SDL_SCANCODE_RALT = 230, SDL_SCANCODE_LGUI_ = 227, SDL_SCANCODE_GRAVE_ALT = 53, SDL_SCANCODE_LGUI = 227, SDL_SCANCODE_RGUI = 231 } SDL_Scancode_e;
typedef SDL_Scancode_e SDL_Scancode;
typedef enum SDL_Keycode_ { SDLK_UNKNOWN = 0, SDLK_RETURN = 13, SDLK_ESCAPE = 27, SDLK_BACKSPACE = 8, SDLK_TAB = 9, SDLK_SPACE = 32, SDLK_LEFT = 1073741904, SDLK_RIGHT = 1073741903, SDLK_UP = 1073741906, SDLK_DOWN = 1073741905, SDLK_a = 97, SDLK_z = 122 } SDL_Keycode;
typedef uint32_t SDL_KeyboardID;

extern "C" {
int SDL_GetTextureSize(SDL_Texture*, float*, float*);
int SDL_GetRenderQuality(SDL_Renderer*);
}
extern "C" {
int SDL_SetBooleanProperty(SDL_PropertiesID, const char*, bool);
bool SDL_GetBooleanProperty(SDL_PropertiesID, const char*, bool);
int SDL_RenderFillRect(SDL_Renderer*, const SDL_FRect*);
int SDL_RenderPoint(SDL_Renderer*, float, float);
int SDL_RenderLine(SDL_Renderer*, float, float, float, float);
int SDL_RenderRect(SDL_Renderer*, const SDL_FRect*);
}
extern "C" {
char* SDL_GetClipboardText(void);
int SDL_SetClipboardText(const char*);
bool SDL_HasClipboardText(void);
int SDL_RenderDebugText(SDL_Renderer*, float, float, const char*);
void SDL_CleanupEvent(void);
SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode);
SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode);
const char* SDL_GetScancodeName(SDL_Scancode);
}
extern "C" {
bool SDL_ScreenKeyboardShown(SDL_Window*);
bool SDL_HasScreenKeyboardSupport(void);
}
extern "C" {
int SDL_toupper(int);
int SDL_tolower(int);
int SDL_strcmp(const char*, const char*);
int SDL_strncmp(const char*, const char*, size_t);
size_t SDL_strlen(const char*);
int SDL_sscanf(const char*, const char*, ...);
int SDL_snprintf(char*, size_t, const char*, ...);
double SDL_atof(const char*);
int SDL_atoi(const char*);
void* SDL_memcpy(void*, const void*, size_t);
void* SDL_memset(void*, int, size_t);
}
#endif

// (2.5.0) frame_gen's debug-dump surface trio (the NDK's real SDL3 has them)
extern "C" SDL_Surface* SDL_CreateSurface(int, int, unsigned);
extern "C" int SDL_SaveBMP(SDL_Surface*, const char*);
extern "C" void SDL_DestroySurface(SDL_Surface*);

extern "C" SDL_Surface* SDL_LoadBMP(const char*);
extern "C" SDL_Surface* SDL_ConvertSurface(SDL_Surface*, unsigned);  // (SDL3: pixel format)
