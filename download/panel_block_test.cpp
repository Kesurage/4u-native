
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
#include "reshade_fx.h"
// the panel's pieces my block needs, copied minimally (the CI's errors were all in-block)
struct Draft {
    static constexpr int kFxTechniquesMax = 16, kFxValuesMax = 32;
    bool fx_on = false;
    bool fx_tech[kFxTechniquesMax] = {};
    int fx_val[kFxValuesMax] = {};
    bool fx_check[kFxValuesMax] = {};
};
Draft draft, defs;
const char* en_es(const char* en, const char* es) { return es; }
struct Row { const char* id; const char* title; std::string key; std::string value; bool number = false;
             std::string help; void* p = nullptr; };
void add_bool(std::vector<Row>& rows, const char* id, const char* name, bool* value, const char* key = nullptr) {
    Row r; r.id = id, r.title = name, r.key = key ? key : ""; rows.push_back(std::move(r)); (void)value;
}
void add_number(std::vector<Row>& rows, const char* id, const char* name, int* p, int low, int high, int step,
                const char* format, const char* key = nullptr) {
    Row r; r.id = id, r.title = name; rows.push_back(std::move(r)); (void)p;(void)low;(void)high;(void)step;(void)format;
}
int main() {
    std::vector<Row> r;
    Draft& c = draft;
    add_bool(r, "fx", en_es("ReShade FX", "ReShade FX"), &c.fx_on);
    const auto& techs = reshade_fx::Techniques();
    const auto& unis = reshade_fx::Uniforms();
    int val_i = 0;
    for (std::size_t ti = 0; ti < techs.size() && ti < Draft::kFxTechniquesMax; ++ti) {
        add_bool(r, ("fx_tech_" + std::to_string(ti)).c_str(),
                 en_es(techs[ti].label.empty() ? techs[ti].name.c_str() : techs[ti].label.c_str(),
                       techs[ti].label.empty() ? techs[ti].name.c_str() : techs[ti].label.c_str()),
                 &c.fx_tech[ti]);
        for (const auto& u : unis) {
            if (u.technique != static_cast<int>(ti)) continue;
            if (u.ui == "slider" && val_i < Draft::kFxValuesMax) {
                add_number(r, ("fx_val_" + std::to_string(val_i)).c_str(),
                           en_es(u.label.empty() ? u.name.c_str() : u.label.c_str(),
                                 u.label.empty() ? u.name.c_str() : u.label.c_str()),
                           &c.fx_val[val_i], static_cast<int>(u.minv * 100),
                           static_cast<int>(u.maxv * 100),
                           std::max(1, static_cast<int>(u.step * 100)), "%.2f");
            } else if (u.ui == "check" && val_i < Draft::kFxValuesMax) {
                add_bool(r, ("fx_val_" + std::to_string(val_i)).c_str(),
                         en_es(u.label.empty() ? u.name.c_str() : u.label.c_str(),
                               u.label.empty() ? u.name.c_str() : u.label.c_str()),
                         &c.fx_check[val_i]);
            }
            ++val_i;
        }
    }
    for (int i = 0; i < Draft::kFxTechniquesMax; ++i) c.fx_tech[i] = defs.fx_tech[i];
    for (int i = 0; i < Draft::kFxValuesMax; ++i) { c.fx_val[i] = defs.fx_val[i]; c.fx_check[i] = defs.fx_check[i]; }
    std::printf("BLOCK COMPILES AND RUNS: %d rows\n", (int)r.size());
    return 0;
}
