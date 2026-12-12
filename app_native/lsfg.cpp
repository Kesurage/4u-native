// The frame generation add-in slot's driver (lsfg.h - the ABI doc lives there).
#include "lsfg.h"

#include <GLES3/gl3.h>
#include <SDL3/SDL.h>
#include <dlfcn.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

namespace {

void* g_lib = nullptr;
int (*g_abi)() = nullptr;
int (*g_init)(int, int, int) = nullptr;
int (*g_frame)(unsigned, unsigned*, int) = nullptr;
void (*g_shutdown)() = nullptr;
int g_mult = 0;
int g_state = 0;    // 0 untried or the file not there yet (retried), 1 loaded, -1 refused (latched)
char g_status[192] = "not loaded";
int g_inited_w = 0, g_inited_h = 0;
std::string g_user_folder;   // (2.3.0) the game's user folder, set before the first try

}  // namespace

// (2.3.0) the user folder, told once at the start (android_main.cpp: the same folder
// launch.txt's user= names - saves, mh4u.ini, the folder a phone's file manager shows).
void lsfg_set_user_folder(const char* folder) {
    g_user_folder = folder != nullptr ? folder : "";
}

int lsfg_try_load() {
    if (g_state) return g_state;
    g_state = -1;
    std::snprintf(g_status, sizeof g_status, "not loaded");
    // (2.3.0) THE LOAD, made possible at last: the 2.2.0 slot read a MH4U_USER variable
    // that NOTHING in the app ever set, so no file could be found anywhere - the
    // owner's "I can't add the dll" was the slot's own truth. The library now comes from
    // the game's USER FOLDER, and is COPIED into the app's internal storage before
    // dlopen, exactly as the game's own code library is (android_main's own rule:
    // "Android runs no code from shared storage").
    if (g_user_folder.empty()) {
        std::snprintf(g_status, sizeof g_status, "not loaded (the user folder is not known)");
        return g_state = 0;
    }
    const std::string from = g_user_folder + "/liblsfg.so";
    std::ifstream in(from, std::ios::binary | std::ios::ate);
    if (!in) {   // (not there yet: retried while the row is open - drop the file in, it loads)
        std::snprintf(g_status, sizeof g_status, "not loaded (no liblsfg.so in the user folder)");
        return g_state = 0;
    }
    const std::streamsize size = in.tellg();
    in.seekg(0);
    const char* internal = SDL_GetAndroidInternalStoragePath();
    if (internal == nullptr || *internal == '\0') {
        std::snprintf(g_status, sizeof g_status, "not loaded (no internal storage to copy into)");
        return g_state;
    }
    std::string buffer(size, '\0');
    if (size > 0 && !in.read(buffer.data(), size)) {
        std::snprintf(g_status, sizeof g_status, "not loaded (liblsfg.so could not be read)");
        return g_state = 0;
    }
    const std::string to = std::string(internal) + "/liblsfg.so";
    {   // (copy when changed, the game code library's own pattern: CopyIfChanged)
        std::ifstream existing(to, std::ios::binary | std::ios::ate);
        if (!existing || existing.tellg() != size) {
            std::ofstream out(to, std::ios::binary | std::ios::trunc);
            if (!out || (size > 0 && !out.write(buffer.data(), size))) {
                std::snprintf(g_status, sizeof g_status, "not loaded (the copy into internal storage failed)");
                return g_state = 0;
            }
        }
    }
    g_lib = dlopen(to.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (g_lib == nullptr) {
        // (a .dll or a wrong-architecture .so lands here: the row's help says it plainly)
        std::snprintf(g_status, sizeof g_status, "refused: %s", dlerror() != nullptr ? dlerror() : "dlopen failed");
        std::fprintf(stderr, "[Info] App: frame generation add-in: %s\n", g_status);
        return g_state = 0;
    }
    g_abi = (int (*)())dlsym(g_lib, "lsfg_abi");
    g_init = (int (*)(int, int, int))dlsym(g_lib, "lsfg_init");
    g_frame = (int (*)(unsigned, unsigned*, int))dlsym(g_lib, "lsfg_frame");
    g_shutdown = (void (*)())dlsym(g_lib, "lsfg_shutdown");
    if (!g_abi || !g_init || !g_frame || !g_shutdown) {
        std::snprintf(g_status, sizeof g_status, "%s: the library does not speak the ABI (lsfg.h)", to.c_str());
        std::fprintf(stderr, "[Info] App: frame generation add-in: %s\n", g_status);
        dlclose(g_lib), g_lib = nullptr;
        return g_state;
    }
    const int abi = g_abi();
    if (abi != 1) {
        std::snprintf(g_status, sizeof g_status, "%s: ABI %d (this app speaks 1)", to.c_str(), abi);
        std::fprintf(stderr, "[Info] App: frame generation add-in: %s\n", g_status);
        dlclose(g_lib), g_lib = nullptr;
        return g_state;
    }
    g_state = 1;
    std::snprintf(g_status, sizeof g_status, "loaded");
    std::fprintf(stderr, "[Info] App: frame generation add-in loaded: %s (%d bytes, from %s)\n",
                 to.c_str(), (int)size, from.c_str());
    return g_state;
}

const char* lsfg_status() { return g_status; }

int lsfg_multiplier() { return g_state == 1 ? g_mult : 0; }
void lsfg_set_multiplier(int mult) { g_mult = mult > 1 ? mult : 0; }

// (2.3.0) the one case the app drives the library for: loaded and x2 asked - the made
// frame between each two of the game's comes from the library instead of the built-in
// Simple's own compose (frame_gen.cpp step 5). The rest of the built-in - the cadence,
// the vote, the pauses, the HUD hold-out, the history - runs around it unchanged.
bool lsfg_x2() { return g_state == 1 && g_mult == 2; }

bool lsfg_frame(unsigned src, unsigned* dst, int count, int w, int h) {
    if (g_state != 1 || !g_frame) return false;
    if (g_inited_w != w || g_inited_h != h) {
        if (g_init(w, h, g_mult) != 0) {
            std::snprintf(g_status, sizeof g_status, "the library refused the size %dx%d", w, h);
            return false;
        }
        g_inited_w = w, g_inited_h = h;
    }
    return g_frame(src, dst, count) == 0;
}

void lsfg_unload() {
    if (g_shutdown) g_shutdown();
    if (g_lib) dlclose(g_lib);
    g_lib = nullptr, g_abi = nullptr, g_init = nullptr, g_frame = nullptr, g_shutdown = nullptr;
    g_mult = 0, g_state = 0, g_inited_w = 0, g_inited_h = 0;
    std::snprintf(g_status, sizeof g_status, "not loaded");
}
