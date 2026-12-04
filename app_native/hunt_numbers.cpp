// Damage numbers over the top screen (hunt_numbers.h).
#include "hunt_numbers.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include <string>

#include "app_settings.h"
#include "hunt_aids.h"
#include "imgui.h"

namespace {

// of the top screen's height, in whole pixels: one size for every number (Dear ImGui bakes the font at each size it is
// asked for, so a size that changed every frame would bake new glyphs every frame). The player picks one of three
// ([Graphics] DamageNumberSize: small, medium, large; medium the size they came with) and a colour
// ([Graphics] DamageNumberColour: white, yellow, red, blue, green), read again every half second, so a change in the
// menu shows at once without a file read each frame.
constexpr float kTextHeight = .075f;
constexpr float kSizes[] = {.04f, kTextHeight, .1f};  // (Small was 5.5 %: "still a bit big", the owner on a Galaxy)
constexpr ImU32 kColours[] = {IM_COL32(255, 255, 255, 0), IM_COL32(255, 214, 40, 0), IM_COL32(255, 80, 64, 0),
                              IM_COL32(110, 200, 255, 0), IM_COL32(110, 230, 110, 0)};
struct Style {
    float height = kTextHeight;
    ImU32 colour = kColours[0];
    int style = kStyleClassic;  // ([Graphics] DamageNumberStyle)
};

int key_index(const std::string& v, std::initializer_list<const char*> keys, int fallback) {
    int i = 0;
    for (const char* k : keys) {
        if (v == k) return i;
        ++i;
    }
    return fallback;
}

const Style& style(std::int64_t now_ns) {
    static Style s;
    static std::int64_t next_ns = 0;
    if (now_ns >= next_ns) {
        next_ns = now_ns + 500000000;
        s.height = kSizes[key_index(app_setting("Graphics", "DamageNumberSize", "medium"),
                                    {"small", "medium", "large"}, 1)];
        s.colour = kColours[key_index(app_setting("Graphics", "DamageNumberColour", "white"),
                                      {"white", "yellow", "red", "blue", "green"}, 0)];
        s.style = key_index(app_setting("Graphics", "DamageNumberStyle", "wilds"),
                            {"classic", "outline", "compact", "burst", "wilds"}, kStyleWilds);
    }
    return s;
}
constexpr float kRise = .08f;          // how far it rises while it lasts, of the screen's height
constexpr float kFade = .6f;           // it fades from 60% of its time on
constexpr float kJitter = .006f;       // numbers side by side: up to 4 steps of this (of the width) apart, by their id
constexpr double kCompactSeconds = .7;  // (Compact: its numbers last this long, and rise half as far)
constexpr std::int64_t kJumpNs = 120000000;  // (Outlined and Burst: a number larger for its first 0.12 s)
constexpr double kWildsSeconds = 1.2;  // (1.1.4, Wilds: its numbers last this long - a touch longer than the 1.0 the
                                       // other styles use, so the rise and the fade are plain to see at Small too)
constexpr std::int64_t kWildsPopNs = 160000000;  // (1.1.4, Wilds: the pop-in window, a full 0.16 s - 1.1's 0.10 was
                                                  // over in 6 frames at 60, half of them too small to see)

std::int64_t steady_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

}  // namespace

std::vector<HuntNumberDrawn> hunt_numbers_layout(const SDL_FRect& top, std::int64_t now_ns, float text_height, int style) {
    std::vector<HuntNumberDrawn> out;
    if (top.w <= 0 || top.h <= 0) return out;
    // (the sizes: a few fixed steps of the player's, never one that changes every frame: each is baked once)
    const float base = std::max(8.f, std::floor(text_height * top.h + .5f));
    auto step = [&](float k) { return std::max(8.f, std::floor(base * k + .5f)); };
    const float size = style == kStyleCompact ? step(.72f) : style == kStyleBurst ? step(1.1f) : base;
    const float big = step(style == kStyleBurst ? 1.3f : 1.25f);
    const float crit_size = step(1.45f);  // (Wilds: a critical hit's number comes in bigger than a plain hit's)
    const double life = style == kStyleCompact ? kCompactSeconds
                        : style == kStyleWilds ? kWildsSeconds
                                               : Port::HuntAids::kNumberSeconds;
    const float rise_k = style == kStyleCompact ? .5f : style == kStyleOutlined ? .8f : style == kStyleBurst ? .15f
                        : style == kStyleWilds ? 2.0f   // (1.1.4: was .9 - with kRise .08, a tenth of the screen;
                                                      // doubled: a fifth, a plain rise even at Small)
                                               : 1.f;
    // (1.1.2, the player's testing: "Damage numbers are either not working or not working as intended") the hook's kind
    // had never said anything but plain - kHitPlain was the only value ever written, so the Wilds colour and size branches
    // below were dead code from the first day and the numbers never changed colour or size. The hook classifies each hit
    // now (hunt_aids.cpp): against its own monster's run of recent hits, a soft part's hit kHitWeak, a hard part's
    // kHitHard, fixed damage kHitFixed, the rest kHitNormal; the number's `scale` (the hit against the same run,
    // continuous) sizes it - much over the run bigger, much under smaller, no steps.
    for (const Port::HuntAids::Number& n : Port::HuntAids::Numbers()) {
        if (!n.shown) continue;
        const std::int64_t since = style == kStyleBurst ? n.last_ns : n.born_ns;  // (a run lasts from its last hit)
        float t = (float)((double)(now_ns - since) / 1e9 / life);
        if (t > 1) continue;
        t = std::max(t, 0.f);
        const float age = std::clamp((float)((double)(now_ns - n.born_ns) / 1e9 / life), 0.f, 1.f);
        const float rise = kRise * rise_k * top.h * (1 - (1 - age) * (1 - age));  // (eased: fast at first)
        const float jitter = style == kStyleBurst ? 0.f : (float)((int)(n.id * 37u % 9u) - 4) * kJitter * top.w;
        // (Wilds) the number's first sixth of a second (1.1.4: 0.16 s, 1.1's 0.10 was over in six frames at 60 and
        // read as "plain with no animations"): it pops in from 45 % of its size with a quarter more alpha (a fade-up,
        // not an appearance out of nowhere, the punch of the hit), and the crit's star sweeps in from a quarter size
        const bool pop = style == kStyleWilds && now_ns - since < kWildsPopNs;
        HuntNumberDrawn d;
        d.x = top.x + n.x * top.w + jitter;
        d.y = top.y + n.y * top.h - rise;
        d.size = pop ? size * (.45f + .55f * (float)((double)(now_ns - since) / (double)kWildsPopNs)) : size;
        if (style == kStyleWilds && n.crit > 0) d.size = crit_size;  // (a critical hit's own, bigger)
        if (style == kStyleWilds && n.crit > 0 && now_ns - since < kJumpNs) d.size = crit_size * 1.12f;
        if ((style == kStyleOutlined || style == kStyleBurst) && now_ns - since < kJumpNs) d.size = big;
        // (Wilds, 1.1.5) the size by the damage itself, ABSOLUTE (hunt_aids.cpp: n.scale is 0.9..1.9 over
        // 5..400 damage, the same ladder for every monster and every weapon - 1.1.2-1.1.4 scaled each hit
        // against its own monster's run, and every number of one run came the same size): 25 damage 0.95, 100
        // 1.35, 250 1.65, 400 and over 1.9. The crit's star and jump still ride on top of it.
        if (style == kStyleWilds) d.size = std::max(8.f, d.size * std::clamp(n.scale, 0.9f, 1.9f));
        d.alpha = t < kFade ? 1 : 1 - (t - kFade) / (1 - kFade);
        if (pop) d.alpha *= 1.25f;  // (a touch more than full as it pops: the punch of the hit)
        d.value = n.value;
        d.hits = n.hits;
        d.kind = n.kind;    // (the hook's own word on the hit, not overwritten: 1.1.1's bug, see above)
        d.scale = n.scale;
        d.crit = n.crit;
        d.born_ns = n.born_ns;
        out.push_back(d);
    }
    return out;
}

void hunt_numbers_draw(const SDL_FRect& top) {
    if (!Port::HuntAids::DamageNumbersOn()) return;
    const std::int64_t now = steady_ns();
    const Style& look = style(now);
    const std::vector<HuntNumberDrawn> numbers = hunt_numbers_layout(top, now, look.height, look.style);
    if (numbers.empty()) return;
    ImFont* font = ImGui::GetFont();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();  // (under the touch controls and the menus, as the FPS counter)
    dl->PushClipRect(ImVec2(top.x, top.y), ImVec2(top.x + top.w, top.y + top.h), true);
    for (const HuntNumberDrawn& d : numbers) {
        char text[16];
        std::snprintf(text, sizeof text, "%d", d.value);
        const ImVec2 size = font->CalcTextSizeA(d.size, 1e9f, 0, text);
        const ImVec2 at(d.x - size.x * .5f, d.y - size.y * .5f);
        const int a = (int)(255 * std::clamp(d.alpha, 0.f, 1.f));
        // (Wilds) the colour by what the hit was: a soft part yellow, a hard one white, fixed damage red; the player's
        // colour does not apply here
        ImU32 colour = look.colour;
        // (1.1.1) the Wilds colours by the damage against the run: yellow much over it (a soft part), grey-white
        // much under (a hard one), white in between - red stays for fixed damage when the game tells it
        if (look.style == kStyleWilds)
            colour = d.kind == Port::HuntAids::kHitWeak   ? IM_COL32(255, 208, 42, 0)
                     : d.kind == Port::HuntAids::kHitHard  ? IM_COL32(190, 196, 210, 0)
                     : d.kind == Port::HuntAids::kHitFixed ? IM_COL32(235, 72, 58, 0)
                                                           : IM_COL32(252, 252, 252, 0);
        // the outline, as the game's own white numbers on dark (Outlined and Wilds: thicker, Outlined with a second ring of shadow)
        const float o = std::max(1.f, d.size * (look.style == kStyleOutlined ? .13f
                                              : look.style == kStyleCompact   ? .06f
                                              : look.style == kStyleWilds     ? .12f   // (1.1.5: was .10; the
                                                                              // player's "plain" - a
                                                                              // thicker ring reads)
                                                                              : .07f));
        static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
        if (look.style == kStyleOutlined)
            for (int k = 0; k < 8; ++k)
                dl->AddText(font, d.size, ImVec2(at.x + o * .5f + DX[k] * o, at.y + o * .5f + DY[k] * o),
                            IM_COL32(0, 0, 0, a * 3 / 8), text);
        for (int k = 0; k < 8; ++k) {
            dl->AddText(font, d.size, ImVec2(at.x + DX[k] * o, at.y + DY[k] * o), IM_COL32(0, 0, 0, a * 3 / 4), text);
        }
        dl->AddText(font, d.size, at, colour | IM_COL32(0, 0, 0, a), text);
        // (Wilds, 1.1.5) the hit's own flash: a soft ring where it landed, over the number's first quarter second,
        // fading out as the number settles - the punch Wilds' own numbers carry that a bare AddText never will
        // (the player: "the visuals and sprites of the numbers are plain"). Nothing but the one quad, no sprites.
        if (look.style == kStyleWilds) {
            const float age_s = (float)std::clamp((double)(now - d.born_ns) / 250000000.0, 0.0, 1.0);
            if (age_s < 1.0f) {
                const float r = d.size * (1.1f + 1.6f * age_s), fa = (1.0f - age_s) * (1.0f - age_s);
                const ImU32 flash = (colour & ~IM_COL32(0, 0, 0, 255)) |  // (its own colour, our alpha: A is the
                                    IM_COL32(0, 0, 0, (int)(150 * std::clamp(d.alpha, 0.f, 1.f) * fa));
                dl->AddCircleFilled(ImVec2(d.x, d.y), r * .35f, flash, 12);
            }
        }
        if (look.style == kStyleWilds && d.crit != 0) {
            // (Wilds) the crit's marker: a four-point star over the number on a positive crit (pink), under it on a
            // negative one (blue), sweeping in over the number's first tenth of a second (a quarter of its size up)
            const float pop = (float)std::clamp((double)(now - d.born_ns) / 100000000.0, 0.25, 1.0);
            const float s = std::max(3.f, d.size * .16f * pop);
            const float cy = d.crit > 0 ? at.y - s * 1.3f : at.y + size.y + s * 1.3f;
            const ImU32 mark = d.crit > 0 ? IM_COL32(255, 90, 130, a) : IM_COL32(100, 170, 255, a);
            dl->AddQuadFilled(ImVec2(d.x, cy - s), ImVec2(d.x + s, cy), ImVec2(d.x, cy + s), ImVec2(d.x - s, cy), mark);
        }
        if (look.style == kStyleBurst && d.hits > 1) {  // how many hits the run holds
            char k[16];
            std::snprintf(k, sizeof k, "x%d", d.hits);
            const float ks = std::max(8.f, std::floor(d.size * .42f + .5f)), ko = std::max(1.f, ks * .08f);
            const ImVec2 kat(at.x + size.x + ks * .25f, at.y + size.y - ks * 1.05f);
            for (int j = 0; j < 8; ++j)
                dl->AddText(font, ks, ImVec2(kat.x + DX[j] * ko, kat.y + DY[j] * ko), IM_COL32(0, 0, 0, a * 3 / 4), k);
            dl->AddText(font, ks, kat, IM_COL32(244, 232, 200, a), k);
        }
    }
    dl->PopClipRect();
}
