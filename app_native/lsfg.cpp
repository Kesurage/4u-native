// The frame generation add-in slot's driver (lsfg.h - the ABI doc lives there).
#include "lsfg.h"

#include <GLES3/gl3.h>
#include <dlfcn.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

void* g_lib = nullptr;
int (*g_abi)() = nullptr;
int (*g_init)(int, int, int) = nullptr;
int (*g_frame)(unsigned, unsigned*, int) = nullptr;
void (*g_shutdown)() = nullptr;
int g_mult = 0;
int g_state = 0;    // 0 untried, 1 loaded, -1 refused
char g_status[128] = "not loaded";
int g_inited_w = 0, g_inited_h = 0;

}  // namespace

int lsfg_try_load() {
    if (g_state) return g_state;
    g_state = -1;
    std::snprintf(g_status, sizeof g_status, "not loaded");
    const char* paths[2] = {nullptr, nullptr};
    // the app's files folder (the user drops liblsfg.so beside the game's user folder)
    const char* user = std::getenv("MH4U_USER");
    static std::string p1;
    if (user && *user) { p1 = std::string(user) + "/liblsfg.so"; paths[0] = p1.c_str(); }
    for (const char* path : paths) {
        if (!path) continue;
        g_lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (g_lib == nullptr) continue;
        g_abi = (int (*)())dlsym(g_lib, "lsfg_abi");
        g_init = (int (*)(int, int, int))dlsym(g_lib, "lsfg_init");
        g_frame = (int (*)(unsigned, unsigned*, int))dlsym(g_lib, "lsfg_frame");
        g_shutdown = (void (*)())dlsym(g_lib, "lsfg_shutdown");
        if (!g_abi || !g_init || !g_frame || !g_shutdown) {
            std::snprintf(g_status, sizeof g_status, "%s: the library does not speak the ABI (lsfg.h)", path);
            std::fprintf(stderr, "[Info] App: frame generation add-in: %s\n", g_status);
            dlclose(g_lib), g_lib = nullptr;
            return g_state;
        }
        const int abi = g_abi();
        if (abi != 1) {
            std::snprintf(g_status, sizeof g_status, "%s: ABI %d (this app speaks 1)", path, abi);
            std::fprintf(stderr, "[Info] App: frame generation add-in: %s\n", g_status);
            dlclose(g_lib), g_lib = nullptr;
            return g_state;
        }
        g_state = 1;
        std::snprintf(g_status, sizeof g_status, "loaded");
        std::fprintf(stderr, "[Info] App: frame generation add-in loaded: %s\n", path);
        return g_state;
    }
    return g_state;
}

const char* lsfg_status() { return g_status; }

int lsfg_multiplier() { return g_state == 1 ? g_mult : 0; }
void lsfg_set_multiplier(int mult) { g_mult = mult > 1 ? mult : 0; }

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
