// fx_panel_api_check.cpp - the panel's ReShade-row code against the new API, with the
// real reshade_fx.h and the panel's own row-helper SHAPES (add_bool/add_number from
// settings_panel.cpp) - the check the whole-app build would run, minus imgui/SDL which
// the sandbox lacks (fetched by the real build; the API shape is what matters here).
#include <string>
#include <vector>
#include <cstdio>
#include "reshade_fx.h"

// the panel's Draft fields (settings_panel.cpp's own)
static constexpr int kFxTechniquesMax = 16, kFxValuesMax = 32;
struct Draft {
    bool fx_on = false;
    bool fx_tech[kFxTechniquesMax] = {};
    int fx_val[kFxValuesMax] = {};
    bool fx_check[kFxValuesMax] = {};
};

// the panel's row helpers' exact signatures (settings_panel.cpp:1627, 1665)
struct Row { std::string id, name; };
static void add_bool(std::vector<Row>& r, const char* id, const char* name, bool* value) {
    (void)value; r.push_back({id, name});
}
static void add_number(std::vector<Row>& r, const char* id, const char* name, int* p,
                       int low, int high, int step, const char* fmt) {
    (void)p; (void)low; (void)high; (void)step; (void)fmt; r.push_back({id, name});
}
static const char* en_es(const char* en, const char* es) { return (void)es, en; }

// THE PANEL'S OWN ROW LOOP (the real one from settings_panel.cpp rows_graphics_reshade_10,
// against the 2.1.0 API): techniques + their uniforms, the model's own order
static std::vector<Row> rows(Draft& c) {
    std::vector<Row> r;
    const auto& techs = reshade_fx::Get().techniques;
    const auto& unis = reshade_fx::Get().uniforms;
    int val_i = 0;
    for (std::size_t ti = 0; ti < techs.size() && ti < (std::size_t)kFxTechniquesMax; ++ti) {
        add_bool(r, ("fx_tech_" + std::to_string(ti)).c_str(),
                 en_es(techs[ti].label.empty() ? techs[ti].name.c_str() : techs[ti].label.c_str(),
                       techs[ti].label.empty() ? techs[ti].name.c_str() : techs[ti].label.c_str()),
                 &c.fx_tech[ti]);
        for (const auto& u : unis) {
            if (u.technique != static_cast<int>(ti)) continue;
            if (u.ui == "slider" && val_i < kFxValuesMax) {
                add_number(r, ("fx_val_" + std::to_string(val_i)).c_str(),
                           en_es(u.label.empty() ? u.name.c_str() : u.label.c_str(),
                                 u.label.empty() ? u.name.c_str() : u.label.c_str()),
                           &c.fx_val[val_i], static_cast<int>(u.minv * 100),
                           static_cast<int>(u.maxv * 100),
                           std::max(1, static_cast<int>(u.step * 100)), "%.2f");
            } else if (u.ui == "check" && val_i < kFxValuesMax) {
                add_bool(r, ("fx_val_" + std::to_string(val_i)).c_str(),
                         en_es(u.label.empty() ? u.name.c_str() : u.label.c_str(),
                               u.label.empty() ? u.name.c_str() : u.label.c_str()),
                         &c.fx_check[val_i]);
            }
            ++val_i;
        }
    }
    return r;
}

int main() {
    Draft d;
    reshade_fx::Load("/tmp/fxtest");   // (the real corpus, the real model)
    const auto r = rows(d);
    std::printf("%zu rows from %zu techniques, %zu uniforms\n",
                r.size(), reshade_fx::Get().techniques.size(), reshade_fx::Get().uniforms.size());
    return 0;
}

void glDrawBuffers(int, const unsigned int*) {}
void glClear(unsigned int) {}

// the app settings stubs (the harness runs no panel)
bool app_setting_bool(const char* s, const char* k, bool d) { (void)s; (void)k; return d; }
int app_setting_int(const char* s, const char* k, int d) { (void)s; (void)k; return d; }
