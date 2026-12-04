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
    // (the sizes: a few fixed steps of the player's, never one that changes every frame: each is baked once.
    // 1.1.6, Wilds: .85 of the base - the player's "a bit smaller, not too small but sharp enough" - with
    // the pixel snap at the draw, which is what reads sharp: a whole number of pixels, no half-blurred edges)
    const float base = std::max(8.f, std::floor(text_height * top.h + .5f));
    auto step = [&](float k) { return std::max(8.f, std::floor(base * k + .5f)); };
    const float size = style == kStyleCompact ? step(.72f)
                       : style == kStyleBurst  ? step(1.1f)
                       : style == kStyleWilds  ? step(.85f)  // (1.1.6: a touch smaller, the sharpness carries it)
                                                : base;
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
        // (1.1.6) the rise, EASED OUT: it travels its road in the first third and settles after (cubic
        // ease-out: fast off the hit, gliding to rest) - the "fluid" the flat linear rise of before was not
        const float rise = kRise * rise_k * top.h * (1 - (1 - age) * (1 - age));
        const float jitter = style == kStyleBurst ? 0.f : (float)((int)(n.id * 37u % 9u) - 4) * kJitter * top.w;
        // (Wilds) the number's first sixth of a second (1.1.4: 0.16 s, 1.1's 0.10 was over in six frames at 60 and
        // read as "plain with no animations"): it pops in from 45 % of its size with a quarter more alpha (a fade-up,
        // not an appearance out of nowhere, the punch of the hit), and the crit's star sweeps in from a quarter size.
        // (1.1.6-1.1.7) the pop is a GENTLE OVERSHOOT SPRING: the number comes up past its size a touch
        // and settles back - the punch of a hit that lands, one smooth motion (1.1.6's overshoot was 1.1 and
        // its wobble aliased at 60 FPS: both gone).
        const bool pop = style == kStyleWilds && now_ns - since < kWildsPopNs;
        const float pk = pop ? (float)((double)(now_ns - since) / (double)kWildsPopNs) : 1.f;  // 0..1 of the pop
        // (1.1.7) a gentler easeOutBack (overshoot 1.06, not 1.1 - the player's "animations are not fluid
        // and glitchy": the 1.1.6 overshoot read as a stutter, a number that jumped) and the WOBBLE GONE
        // (a 18 Hz sine over 160 ms aliases against a 60 Hz frame - three frames of it at its swing, three
        // skipped: the glitch the player saw). The pop is a smooth spring now: one motion, no sideways.
        const float spring = 1.f + 1.89f * pk * pk * pk - 1.29f * pk * pk;  // (easeOutBack, c1=0.7: 1.06 max)
        HuntNumberDrawn d;
        d.x = top.x + n.x * top.w + jitter;
        d.y = top.y + n.y * top.h - rise;
        d.size = pop ? size * (.45f + .55f * spring) : size;
        if (style == kStyleWilds && n.crit > 0) d.size = crit_size;  // (a critical hit's own, bigger)
        if (style == kStyleWilds && n.crit > 0 && now_ns - since < kJumpNs) d.size = crit_size * 1.12f;
        if ((style == kStyleOutlined || style == kStyleBurst) && now_ns - since < kJumpNs) d.size = big;
        // (Wilds, 1.1.5) the size by the damage itself, ABSOLUTE (hunt_aids.cpp: n.scale is 0.9..1.9 over
        // 5..400 damage, the same ladder for every monster and every weapon - 1.1.2-1.1.4 scaled each hit
        // against its own monster's run, and every number of one run came the same size): 25 damage 0.95, 100
        // 1.35, 250 1.65, 400 and over 1.9. The crit's star and jump still ride on top of it.
        if (style == kStyleWilds) d.size = std::max(8.f, d.size * std::clamp(n.scale, 0.9f, 1.9f));
        // (1.1.8) the fade EASED IN at its start: the linear fade's first frame at 60 FPS dropped the
        // alpha a visible step (1.00 -> 0.91 in one frame at life 1.2), a flicker at the moment the
        // number should just start to leave. The quad ease (1 - f^2) leaves soft and gathers as it goes.
        const float f = t < kFade ? 0.f : (t - kFade) / (1 - kFade);
        d.alpha = 1.f - f * f;
        // (1.1.8) the pop's extra alpha, a RAMP not a step: 1.25 clamped at full for most of the pop
        // window (255 caps it), so the punch read as a flat clip. It rises toward 1.25 over the pop's
        // first half and comes back - a flash that breathes, one motion.
        if (pop) d.alpha *= 1.f + .25f * std::sin(3.14159f * std::min(1.f, pk));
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
        // (1.1.6, Wilds) the player's glyph asks, each hit-kind's own mark: fixed damage reads [25] (the
        // square brackets of a fixed, unconditional number - Wilds' own way with them), a hard part wears
        // the null sign (a slashed O: a part that takes nothing), a negative crit gets a minus line under it,
        // a positive one keeps the star. Plain text for the rest - the mark is the kind, one look at it.
        const bool brackets = look.style == kStyleWilds && d.kind == Port::HuntAids::kHitFixed;
        std::snprintf(text, sizeof text, "%d", d.value);
        const ImVec2 size = font->CalcTextSizeA(d.size, 1e9f, 0, text);
        // (1.1.7) the pixel snap, AT REST ONLY: while the number moves (its pop, its rise - a moving thing
        // subpixel-smooth, the floor() of a flying glyph makes it step a pixel at a time, the "glitchy" the
        // player saw), it keeps its subpixel place; once settled (the pop over, the rise near its rest, the
        // wobble gone with 1.1.7), the glyphs land on whole pixels - the edges crisp at .85 of the size,
        // where half-pixel offsets blur, and a number at rest reads sharp.
        ImVec2 at(d.x - (size.x + (brackets ? d.size * .84f : 0)) * .5f, d.y - size.y * .5f);
        const double life_s = look.style == kStyleCompact ? kCompactSeconds
                              : look.style == kStyleWilds ? kWildsSeconds
                                                           : Port::HuntAids::kNumberSeconds;
        const bool flying = look.style == kStyleWilds &&
                            (now - d.born_ns < kWildsPopNs + 40000000 ||
                             (double)(now - d.born_ns) / 1e9 / life_s > .92);
        if (look.style == kStyleWilds && !flying) {
            at.x = std::floor(at.x), at.y = std::floor(at.y);  // (at rest: whole pixels, sharp)
        }
        const int a = (int)(255 * std::clamp(d.alpha, 0.f, 1.f));
        // (Wilds) the colour by what the hit was: a soft part yellow, a hard one white, fixed damage red; the player's
        // colour does not apply here
        ImU32 colour = look.colour;
        // (1.1.1) the Wilds colours by the damage against the run: yellow much over it (a soft part), grey-white
        // much under (a hard one), white in between - red stays for fixed damage when the game tells it
        if (look.style == kStyleWilds)
            colour = d.kind == Port::HuntAids::kHitWeak   ? IM_COL32(255, 208, 42, 0)
                     : d.kind == Port::HuntAids::kHitHard  ? IM_COL32(168, 178, 198, 0)  // (1.1.8: cooler, away from the sky)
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
        // (1.1.6, Wilds) the glyphs, drawn as shapes (crisper than any font's bracket at this size):
        // [25] for fixed damage - two bracket strokes either side, the number inside them, red as it is;
        // a hard part wears the null sign, a ring with a slash (a part that takes nothing); a negative
        // crit gets a short minus line under the number's left (the game's own -25 % roll); a positive
        // one keeps the star above. The shapes follow the number's own colour and outline.
        if (look.style == kStyleWilds) {
            const ImU32 gcol = colour | IM_COL32(0, 0, 0, a);
            const ImU32 gout = IM_COL32(0, 0, 0, a * 3 / 4);
            const float h = size.y, w2 = std::max(2.f, d.size * .09f);  // (a stroke's width)
            if (brackets) {  // [25]: a vertical stroke each side of the number, a short arm at its top
                const float arm = h * .28f, gap = d.size * .16f;
                const float sides[2] = {at.x - w2 - gap, at.x + size.x + gap};  // (left, right)
                for (const float x : sides) {
                    const bool left = x < at.x;
                    for (int k = 0; k < 8; ++k)  // (the outline ring, then the strokes)
                        dl->AddRectFilled(ImVec2(x + DX[k] - .5f, at.y + DY[k] - .5f),
                                          ImVec2(x + w2 + DX[k] + .5f, at.y + h + DY[k] + .5f), gout);
                    dl->AddRectFilled(ImVec2(x, at.y), ImVec2(x + w2, at.y + h), gcol);          // the stroke
                    dl->AddRectFilled(ImVec2(left ? x - arm : x + w2, at.y),                     // the top arm
                                      ImVec2(left ? x + w2 : x + w2 + arm, at.y + w2), gcol);
                }
            }
            if (d.kind == Port::HuntAids::kHitHard) {  // the null sign: a ring, slashed
                const float r = h * .34f;
                const float ox = at.x - r * 2.2f, oy2 = at.y + h * .5f;  // (left of the number)
                for (int k = 0; k < 8; ++k) {
                    const float dx2 = DX[k] * w2, dy2 = DY[k] * w2;
                    dl->AddCircle(ImVec2(ox + dx2, oy2 + dy2), r, gout, 16, w2 + 1.f);
                }
                dl->AddCircle(ImVec2(ox, oy2), r, gcol, 16, w2);
                const float s = r * .7071f;  // (the slash, corner to corner)
                dl->AddLine(ImVec2(ox - s, oy2 + s), ImVec2(ox + s, oy2 - s), gout, w2 + 1.f);
                dl->AddLine(ImVec2(ox - s, oy2 + s), ImVec2(ox + s, oy2 - s), gcol, w2);
            }
            if (d.crit < 0) {  // a negative roll: the minus line, under the number's left
                const float lw = h * .42f, x0 = at.x + size.x * .08f, y0 = at.y + h + h * .22f;
                for (int k = 0; k < 8; ++k)
                    dl->AddLine(ImVec2(x0 + DX[k], y0 + DY[k]), ImVec2(x0 + lw + DX[k], y0 + DY[k]), gout, w2 + 1.f);
                dl->AddLine(ImVec2(x0, y0), ImVec2(x0 + lw, y0), gcol, w2);
            }
        }
        // (Wilds, 1.1.5) the hit's own flash, over the number's first quarter second, fading out as the
        // number settles - the punch Wilds' own numbers carry that a bare AddText never will (the player:
        // "the visuals and sprites of the numbers are plain"). (1.1.8) it is a RING now, not a filled
        // disc: a filled blob at the number's place reads as a smudge; a ring with a crisp edge marks
        // the exact spot the hit landed - defined feedback, and nothing but the one stroke.
        if (look.style == kStyleWilds) {
            const float age_s = (float)std::clamp((double)(now - d.born_ns) / 250000000.0, 0.0, 1.0);
            if (age_s < 1.0f) {
                const float r = d.size * (1.1f + 1.6f * age_s), fa = (1.0f - age_s) * (1.0f - age_s);
                const ImU32 flash = (colour & ~IM_COL32(0, 0, 0, 255)) |  // (its own colour, our alpha: A is the
                                    IM_COL32(0, 0, 0, (int)(170 * std::clamp(d.alpha, 0.f, 1.f) * fa));
                dl->AddCircle(ImVec2(d.x, d.y), r * .55f, flash, 16, std::max(1.5f, d.size * .08f));
            }
        }
        if (look.style == kStyleWilds && d.crit > 0) {
            // (Wilds) the crit's marker: a four-point STAR over the number on a positive crit (pink, its
            // own sweep-in over the first tenth of a second); a negative one keeps the minus line (drawn
            // above, blue) - the star and the line, one glance says which roll the hit took
            const float pop = (float)std::clamp((double)(now - d.born_ns) / 100000000.0, 0.25, 1.0);
            const float s = std::max(3.f, d.size * .16f * pop);
            const float cy = at.y - s * 1.3f;
            const ImU32 mark = IM_COL32(255, 90, 130, a);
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
