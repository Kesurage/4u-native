// Damage numbers over the top screen (hunt_numbers.h).
#include "hunt_numbers.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include <string>

#include "app_settings.h"
#include "hunt_aids.h"
#include "imgui.h"
#include "ui.h"

namespace {

// of the top screen's height, in whole pixels: one size for every number (Dear ImGui bakes the font at each size it is
// asked for, so a size that changed every frame would bake new glyphs every frame). The player picks one of three
// ([Graphics] DamageNumberSize: small, medium, large; medium the size they came with) and a colour
// ([Graphics] DamageNumberColour: white, yellow, red, blue, green), read again every half second, so a change in the
// menu shows at once without a file read each frame.
constexpr float kTextHeight = .075f;
constexpr float kSizes[] = {.04f, kTextHeight, .1f};  // (Small was 5.5 %: "still a bit big", the owner on a Galaxy)
// (1.2.6, Wilds) the mod's own sizes, the curated digit_height of 11.25 layout units of the 240-unit top screen
// (11.25/240 = 4.6875 % of it) at the mod's size 1x: small 0.8x, medium 1x, large 1.3x - the mod's own size
// option's steps. 1.1.6's .85 of the app's 7.5 % base was still 6.4 %: "still too big". The other styles keep
// the sizes above.
constexpr float kWildsSizes[] = {11.25f / 240.f * .8f, 11.25f / 240.f, 11.25f / 240.f * 1.3f};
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
        const int size_i = key_index(app_setting("Graphics", "DamageNumberSize", "medium"),
                                     {"small", "medium", "large"}, 1);
        const int style_i = key_index(app_setting("Graphics", "DamageNumberStyle", "wilds"),
                                      {"classic", "outline", "compact", "burst", "wilds"}, kStyleWilds);
        // (1.2.6) Wilds uses the mod's own sizes (the curated 4.7 % at medium); the other styles keep theirs
        s.height = style_i == kStyleWilds ? kWildsSizes[size_i] : kSizes[size_i];
        s.colour = kColours[key_index(app_setting("Graphics", "DamageNumberColour", "white"),
                                      {"white", "yellow", "red", "blue", "green"}, 0)];
        s.style = style_i;
    }
    return s;
}
constexpr float kRise = .08f;          // how far it rises while it lasts, of the screen's height
constexpr float kFade = .6f;           // it fades from 60% of its time on
constexpr float kJitter = .006f;       // numbers side by side: up to 4 steps of this (of the width) apart, by their id
constexpr double kCompactSeconds = .7;  // (Compact: its numbers last this long, and rise half as far)
constexpr std::int64_t kJumpNs = 120000000;  // (Outlined and Burst: a number larger for its first 0.12 s)
constexpr double kWildsSeconds = .9;  // (1.2.5, Wilds: the mod's own lifetime, 0.9 s - the faithful tuning's default;
                                      // 1.1.4-1.2.4 had 1.2 s)
constexpr std::int64_t kWildsPopNs = 100000000;  // (1.3.2, reactivity: 0.10 s - was 0.12, the player's "make it
                                                 // more reactive"; the pop is over before the eye finishes its
                                                 // saccade to the number, which is what reads as snap)

// (1.2.6) the faithful tuning's numbers, as m4-mods' curated damage_numbers.json ships them (the values the mod's
// builders iterated on in game): a digit's cell is 11.25 layout units of the 400x240 top screen (4.7 % of its
// height) at the mod's size 1x; the pop starts at 1.45 of the size and settles over 0.12 s; a number rises 16
// layout units over its life (eased out, the mod's smooth()); it fades over its last 30 %; a number that lands
// within 14 layout units of one younger than 0.35 s goes 1.05 digit cells higher for each such neighbour, at
// most four. Here the fractions are of the screen's own height, so the look is the mod's at every size.
// (1.3.2) the reactivity pass, the player's "the numbers animations are still low": the pop bigger (1.6, was
// 1.45) and quicker (0.10 s, was 0.12), the settle CUBIC ease-out now (was quadratic - most of the travel in
// the first half, the last of it gliding), the fade tail squared so the number holds full to 78 % and is gone
// sharp rather than seeping away, the crit brackets close in the same 0.12 s with the same cubic curve. The
// rise, the stack and the size stay the mod's own.
constexpr float kWildsRise = 16.0f / 240.0f;            // the rise, of the screen's height
constexpr float kWildsFadeFrom = .78f;                  // (1.3.2: was .70) full a moment longer, then out sharp
constexpr float kWildsPopScale = 1.6f;                  // (1.3.2: was 1.45) a bigger pop, the settle reads as snap
constexpr float kWildsStackStep = 1.05f * 11.25f / 240.0f;  // a stack step: 1.05 digit cells (11.25 units each)
constexpr float kWildsStackRadiusUnits = 14.0f;         // the stack radius, in the 400x240 layout's own units
constexpr double kWildsStackSeconds = .35;              // a number this young still counts as nearby
constexpr int kWildsStackMax = 4;                       // at most this many steps up
constexpr std::int64_t kCritMarkNs = 120000000;         // (1.3.2) the crit brackets' close, 0.12 s - one beat
                                                         // with the pop, the pair lands as a single event

// (1.2.5) the Wilds colours, the mod's curated ones: white for a normal hit, gold (255, 196, 64) for a weak spot
// (the hitzone 45 and up), grey (150, 150, 150) for a bounce and a poison tick, and fixed damage white too - Wilds'
// own rule, the gunlance's shells and the bombs among them. The kinds the hook reports (hunt_aids.cpp) map onto
// them; a hard part is the grey of an armoured zone rather than 1.1's grey-white, the bounce's own look.
// (1.3.1) RETIRED with the sprite atlas: the Wilds digits draw in the app's own scalable font now, and the
// colours are the player's spec, their words: Physical the game's own white, Fixed purple, Proc blue. The
// crit marks carry their own colours - gold brackets that close in around the number on a positive roll, an
// amber-red minus line under it on a negative one. The mark is the roll; the body's colour is the kind of
// damage it was. Nothing else is drawn over the number: no star, no null sign, no spike - the player called
// the layered marks "not good to look at", and a look you cannot verify is a look you cannot trust.
constexpr ImU32 kSpecPhysical = IM_COL32(252, 252, 252, 0);   // (a hunter's hit: the game's own white)
constexpr ImU32 kSpecFixed = IM_COL32(186, 122, 255, 0);      // (fixed damage: a shell, a bomb - purple)
constexpr ImU32 kSpecProc = IM_COL32(96, 168, 255, 0);        // (the game's own step: poison, blast, the mount - blue)
constexpr ImU32 kSpecCritMark = IM_COL32(255, 202, 64, 0);    // (a positive crit: gold brackets close in)
constexpr ImU32 kSpecCritMinus = IM_COL32(255, 106, 64, 0);   // (a negative crit: an amber-red minus line)

// (1.3.1) The sprite atlas (1.2.5's PNG digits, star and core) is RETIRED: the numbers draw in the app's
// own scalable font (ui_number_font), sharp at every size, no texture built at run time, no include of the
// 250x64 atlas' bytes. What the player asked for instead, their words: plain glyphs, fluid animation, the
// kind in the colour and the roll in the mark. The shapes below are drawn with ImDrawList's own lines and
// rectangles - nothing rasterised, nothing to blur.

// (1.3.1) The bracket pair of a positive crit, closing in around the number: two vertical strokes with a
// short arm at the top and the bottom, one each side. `close` is how far in they sit: 1 the settled place
// (flush with the number, a small gap), 0 the wide open place (outside, where the pop's first frame puts
// them). The strokes are w wide and h tall, the arms a quarter of h.
struct CritBrackets {
    float x_left, x_right;  // the inner edge of each stroke (left, right)
    float y;
    float w, h, arm;
};

// The brackets of a number of height `h` at `at`, width `size_x`, at `close` (1 settled, 0 open), drawn in
// `col` with the dark ring of the number's own outline. Two strokes, four arms - eight rectangles.
void crit_brackets(ImDrawList* dl, float at_x, float at_y, float size_x, float h, float close, ImU32 col, int a) {
    const float w = std::max(2.f, h * .09f), arm = h * .25f;
    const float gap = h * .16f;                                  // (the settled gap between stroke and digit)
    const float open_extra = h * 1.1f;                           // (how far out the wide open place is)
    const float settled_left = at_x - gap - w;                   // (the inner edge, settled: flush with the digits)
    const float settled_right = at_x + size_x + gap;
    const float e = close;                                       // (cubic ease-out is the caller's job)
    const float lx = settled_left - open_extra * (1.f - e);      // (0: open_extra out; 1: settled)
    const float rx = settled_right + open_extra * (1.f - e);
    const float alpha_col = col | IM_COL32(0, 0, 0, a);
    const ImU32 ring = IM_COL32(0, 0, 0, a * 3 / 4);
    for (int side = 0; side < 2; ++side) {
        const float x = side == 0 ? lx : rx;                     // (the stroke's inner edge x)
        const float xe = side == 0 ? x + w : x + w;              // (the stroke runs w right of its inner edge)
        for (int k = 0; k < 8; ++k) {                            // (the outline ring, as the number's own)
            static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
            dl->AddRectFilled(ImVec2(x + DX[k] - .5f, at_y + DY[k] - .5f), ImVec2(xe + DX[k] + .5f, at_y + h + DY[k] + .5f),
                              ring);
        }
        dl->AddRectFilled(ImVec2(x, at_y), ImVec2(xe, at_y + h), alpha_col);                    // the stroke
        const float ax0 = side == 0 ? x - arm : xe;              // (the arms reach OUT, away from the digits)
        const float ax1 = side == 0 ? x : xe + arm;
        dl->AddRectFilled(ImVec2(ax0, at_y), ImVec2(ax1, at_y + w), alpha_col);                 // the top arm
        dl->AddRectFilled(ImVec2(ax0, at_y + h - w), ImVec2(ax1, at_y + h), alpha_col);         // the bottom arm
    }
}

// (1.3.1) The minus line of a negative crit, under the number's left: a stroke `w` wide, slid in from the
// left over the same `close` as the brackets would (a pair of brackets never shows with it: a roll is one
// or the other). Drawn in its own colour - the player's "the negative or cross signs have their own colour".
void crit_minus(ImDrawList* dl, float at_x, float at_y, float size_x, float h, float close, ImU32 col, int a) {
    const float w = std::max(2.f, h * .09f);
    const float lw = h * .55f;                                   // (the line's length, a short dash)
    const float settled_x = at_x + size_x * .06f;                // (under the number's left, settled)
    const float travel = h * .8f;                                // (it slides in from the left)
    const float x0 = settled_x - travel * (1.f - close);
    const float y0 = at_y + h + h * .18f;
    const ImU32 ring = IM_COL32(0, 0, 0, a * 3 / 4);
    static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    for (int k = 0; k < 8; ++k)
        dl->AddLine(ImVec2(x0 + DX[k], y0 + DY[k]), ImVec2(x0 + lw + DX[k], y0 + DY[k]), ring, w + 1.f);
    dl->AddLine(ImVec2(x0, y0), ImVec2(x0 + lw, y0), col | IM_COL32(0, 0, 0, a), w);
}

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
    // (1.2.6, Wilds) the mod's own size at the player's step - the curated 11.25-of-240 (4.7 %) digit cell at
    // medium - and NOTHING ELSE sizes a number: no ladder by the damage (the mod has none; 1.1.5-1.2.5's made
    // every number a different size, "odd, inaccurate, unreliable"), no crit's own size (the star marks it),
    // no jitter. One number, one size, exactly as the mod draws it.
    const float size = style == kStyleCompact ? step(.72f)
                       : style == kStyleBurst  ? step(1.1f)
                       : style == kStyleWilds  ? base
                                                : base;
    const float big = step(style == kStyleBurst ? 1.3f : 1.25f);
    const double life = style == kStyleCompact ? kCompactSeconds
                        : style == kStyleWilds ? kWildsSeconds
                                               : Port::HuntAids::kNumberSeconds;
    const float rise_k = style == kStyleCompact ? .5f : style == kStyleOutlined ? .8f : style == kStyleBurst ? .15f
                        : style == kStyleWilds ? kWildsRise / kRise  // (1.2.5: the mod's own rise, 16 of 240)
                                               : 1.f;
    // (1.2.6) the Wilds numbers of this frame, for the stack: a number's lift by how many younger ones sit
    // within the mod's stack radius of its place (spawn's own rule, at most kWildsStackMax of them).
    const std::vector<Port::HuntAids::Number> all = Port::HuntAids::Numbers();
    struct Placed { float x, y; std::int64_t born_ns; };
    std::vector<Placed> placed;
    if (style == kStyleWilds) {
        for (const Port::HuntAids::Number& n : all) {
            if (n.shown) placed.push_back(Placed{n.x, n.y, n.born_ns});
        }
    }
    // (1.1.2, the player's testing: "Damage numbers are either not working or not working as intended") the hook's kind
    // had never said anything but plain - kHitPlain was the only value ever written, so the Wilds colour and size branches
    // below were dead code from the first day and the numbers never changed colour or size. The hook classifies each hit
    // now (hunt_aids.cpp): against its own monster's run of recent hits, a soft part's hit kHitWeak, a hard part's
    // kHitHard, fixed damage kHitFixed, the rest kHitNormal; the number's `scale` (the hit against the same run,
    // continuous) sizes it - much over the run bigger, much under smaller, no steps.
    for (const Port::HuntAids::Number& n : all) {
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
        // (1.3.2, reactivity) the pop: the number starts at 1.6 of its size and settles over 0.10 s with a
        // CUBIC ease-out (was 1.45 over 0.12 s, quadratic) - most of the shrink in the first half of the
        // window, the rest gliding home. The spring overshoot of 1.1.6 stays gone; what changed is how
        // much of the pop is over at once. The eye reads the first 40 ms; the bigger start and the faster
        // curve put the motion inside them.
        const bool pop = style == kStyleWilds && now_ns - since < kWildsPopNs;
        const float pk = pop ? (float)((double)(now_ns - since) / (double)kWildsPopNs) : 1.f;  // 0..1 of the pop
        const float settle = 1.f - (1.f - pk) * (1.f - pk) * (1.f - pk);  // (cubic ease-out: front-loaded)
        HuntNumberDrawn d;
        d.x = top.x + n.x * top.w + (style == kStyleWilds ? 0.f : jitter);  // (1.2.6: Wilds sits where it landed)
        d.y = top.y + n.y * top.h - rise;
        d.size = pop ? size * (kWildsPopScale + (1.f - kWildsPopScale) * settle) : size;
        if ((style == kStyleOutlined || style == kStyleBurst) && now_ns - since < kJumpNs) d.size = big;
        // (1.2.6, Wilds) the STACK, the mod's spawn rule: a number that lands within 14 layout units (of the
        // 400-wide screen) of one younger than 0.35 s goes 1.05 digit cells higher for each, at most four. The
        // numbers the hook shows sit where they were dealt; a combo on one part reads as a rising column, as in
        // the mod. (1.2.5 declared the step and never drew it - this is the first build that stacks.)
        if (style == kStyleWilds) {
            // the mod's own distance: both places in the 400x240 layout's units (x a 400th of the width,
            // y a 240th of the height), the radius 14 of them - whatever size the screen is drawn at
            int near = 0;
            for (const Placed& p : placed) {
                if (p.born_ns < n.born_ns && n.born_ns - p.born_ns <= (std::int64_t)(kWildsStackSeconds * 1e9)) {
                    const float dx = (p.x - n.x) * 400.f, dy = (p.y - n.y) * 240.f;
                    if (dx * dx + dy * dy <= kWildsStackRadiusUnits * kWildsStackRadiusUnits) ++near;
                }
            }
            d.y -= std::min(near, kWildsStackMax) * kWildsStackStep * top.h;
        }
        // (1.3.2, reactivity) the fade: full to 78 % of its life, then out with a SQUARED tail (was linear
        // from 70 %) - the number holds its full self a moment longer and leaves sharp instead of seeping
        // away, which reads as crisper from the first hit to the last.
        d.alpha = style == kStyleWilds
                      ? (t <= kWildsFadeFrom ? 1.f
                                             : [&, tt = (t - kWildsFadeFrom) / (1.f - kWildsFadeFrom)] {
                                                   const float g = 1.f - tt;
                                                   return g * g;  // (squared: sharp out, no seep)
                                               }())
                      : (t < kFade ? 1 : 1 - (t - kFade) / (1.f - kFade));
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
    ImDrawList* dl = ImGui::GetBackgroundDrawList();  // (under the touch controls and the menus, as the FPS counter)
    dl->PushClipRect(ImVec2(top.x, top.y), ImVec2(top.x + top.w, top.y + top.h), true);

    // (1.3.1) ONE DRAW for every style: the app's own scalable font, the player's own colour spec, and the
    // roll in the mark. The sprite atlas, the star, the null sign, the spike and the pink quad are RETIRED -
    // the player's word on all of it: "the visual png of some of them are not good to look at ... can't tell
    // same with the colors or anything at all". A number you cannot read at a glance is worse than no number.
    // The kinds (hunt_aids.cpp): kHitFixed is fixed damage (a shell, a bomb, a Wyvern's Fire), kHitStatus is
    // the game's own step (poison, blast, the mount's finish), every other kind is a hunter's hit - physical.
    // There is NO element kind: the game books each hit as one combined number in its per-region counters
    // (raw + element, the same single number every damage-number mod in MH4U reads); an element split exists
    // only inside the hit calculation, at an address this project does not know (1.2.9/1.2.10's lesson), so
    // no red is claimed that nothing can prove. Plain about it, in the changelog and here.
    ImFont* font = ui_number_font() != nullptr ? ui_number_font() : ImGui::GetFont();
    for (const HuntNumberDrawn& d : numbers) {
        char text[16];
        std::snprintf(text, sizeof text, "%d", d.value);
        const ImVec2 size = font->CalcTextSizeA(d.size, 1e9f, 0, text);
        // (1.1.6) the pixel snap - "sharp enough": the glyphs drawn at whole pixels (the text's top left at
        // an integer), so the font's own edges stay crisp
        ImVec2 at(d.x - size.x * .5f, d.y - size.y * .5f);
        at.x = std::floor(at.x), at.y = std::floor(at.y);  // (the snap: whole pixels, sharp)
        const int a = (int)(255 * std::clamp(d.alpha, 0.f, 1.f));
        // (1.3.1) the player's spec, their words: "Physical: Default game color, Fixed: Purple, Proc: Blue -
        // and there's other color that goes to the negative or cross signs etc, those are different": the
        // kind in the body's colour, the roll in the mark's own colour. The player's own colour row stays for
        // the classic styles (their pick); the Wilds numbers follow the spec.
        ImU32 colour = look.style == kStyleWilds
                           ? (d.kind == Port::HuntAids::kHitFixed ? kSpecFixed
                              : d.kind == Port::HuntAids::kHitStatus ? kSpecProc
                                                                     : kSpecPhysical)
                           : look.colour;  // (the classic styles: the player's row, as before)
        // the outline, as the game's own white numbers on dark (a thicker ring reads at these sizes)
        const float o = std::max(1.f, d.size * (look.style == kStyleOutlined ? .13f
                                              : look.style == kStyleCompact ? .06f : .11f));
        static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
        if (look.style == kStyleOutlined)
            for (int k = 0; k < 8; ++k)
                dl->AddText(font, d.size, ImVec2(at.x + o * .5f + DX[k] * o, at.y + o * .5f + DY[k] * o),
                            IM_COL32(0, 0, 0, a * 3 / 8), text);
        for (int k = 0; k < 8; ++k) {
            dl->AddText(font, d.size, ImVec2(at.x + DX[k] * o, at.y + DY[k] * o), IM_COL32(0, 0, 0, a * 3 / 4), text);
        }
        dl->AddText(font, d.size, at, colour | IM_COL32(0, 0, 0, a), text);
        // (1.3.1) the roll's marks, the player's own design: "use [ ] when red pops up two [0] close up
        // highlights etc" - on a POSITIVE crit two gold brackets close in around the number over ~0.15 s
        // (cubic ease-out, the settle of an iPhone's sheet: fast in, gliding home); on a NEGATIVE crit an
        // amber-red minus line slides in under the number's left. The mark is the crit and nothing else;
        // a roll is one or the other, never both; a number with no roll carries no mark at all.
        if (d.crit > 0) {
            const float open_t =
                (float)std::clamp((double)(now - d.born_ns) / (double)kCritMarkNs, 0.0, 1.0);  // (one beat with the pop)
            const float close = 1.f - (1.f - open_t) * (1.f - open_t) * (1.f - open_t);  // (cubic ease-out)
            crit_brackets(dl, at.x, at.y, size.x, size.y, close, kSpecCritMark, a);
        } else if (d.crit < 0) {
            const float open_t = (float)std::clamp((double)(now - d.born_ns) / (double)kCritMarkNs, 0.0, 1.0);
            const float close = 1.f - (1.f - open_t) * (1.f - open_t) * (1.f - open_t);
            crit_minus(dl, at.x, at.y, size.x, size.y, close, kSpecCritMinus, a);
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
