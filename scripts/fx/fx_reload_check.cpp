// The double-reload test: Load() twice over the same folder - the 2.1.2 idempotence
// proof (no duplicate techniques, no duplicate built programs, the passes still set).
#include <cstdio>
extern "C" unsigned long long SDL_GetTicks(void) { return 12345; }
#include "reshade_fx.h"

// the same setting stubs the api-check uses
std::string app_setting(const char* s, const char* k, const char* d) { (void)s; (void)k; return d; }
bool app_setting_bool(const char* s, const char* k, bool d) {
    if (k[0] == 'T' || k[0] == 'O') return true;
    (void)s; return d;
}
int app_setting_int(const char* s, const char* k, int d) { (void)s; (void)k; return d; }

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <fxdir>\n", argv[0]); return 2; }
    reshade_fx::Load(argv[1]);
    const auto& m1 = reshade_fx::Get();
    const size_t techs1 = m1.techniques.size();
    int built1 = 0;
    for (const auto& t : m1.techniques) if (t.passes > 0) ++built1;
    // the SECOND load: the live-reload path (an import or a Remove calls this)
    reshade_fx::Load(argv[1]);
    const auto& m2 = reshade_fx::Get();
    const size_t techs2 = m2.techniques.size();
    int built2 = 0;
    for (const auto& t : m2.techniques) if (t.passes > 0) ++built2;
    printf("load1: %zu techniques, %d built | load2: %zu techniques, %d built -> %s\n",
           techs1, built1, techs2, built2,
           (techs1 == techs2 && built1 == built2 && built1 > 0) ? "IDEMPOTENT" : "BROKEN");
    return techs1 == techs2 && built1 == built2 && built1 > 0 ? 0 : 1;
}
