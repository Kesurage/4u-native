// Damage numbers over the top screen (hunt_numbers.h).
#include "hunt_numbers.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <cstring>

#include <string>

#include "app_settings.h"
#include "hunt_aids.h"
#include "imgui.h"
#include "ui.h"

namespace {

// of the top screen's height, in whole pixels: one size for every number. The player picks one of three
// ([Graphics] DamageNumberSize: small, medium, large; medium the size they came with) and a colour
// ([Graphics] DamageNumberColour: white, yellow, red, blue, green), read again every half second, so a change in the
// menu shows at once without a file read each frame.
constexpr float kTextHeight = .075f;
constexpr float kSizes[] = {.04f, kTextHeight, .1f};  // (Small was 5.5 %: "still a bit big", the owner on a Galaxy)
// (1.3.5) the sizes, LEARNED FROM THE RENDER: the top screen's height is the scale (540 px on the player's
// phone, 2460-tall), so the fraction is what reaches the glass. 1.3.4 divided a "24-27 px at 1080p" number
// by 1080 and scaled by 540 - half the number it should have been: digits 10 px tall on the glass, marks
// too small to read ("super tiny, where's the graphics"). The 1.3.5 ladder puts the MEDIUM back at the
// size the player was happy with in 1.3.2 (the classic Medium, 7.5 % of the top screen = 40 px on their
// glass), with Small and Large a clear step either side: Small 4.8 %, Medium 7.5 %, Large 9.8 %.
// (Their "59 px is a bit big" was 7.5 % on a taller screen - the fraction is the honest constant, not
// the pixel.) The numbers' font bakes each whole-pixel size once and keeps it (ui.cpp).
constexpr float kMh4sdSizes[] = {.048f, .075f, .098f};
constexpr ImU32 kColours[] = {IM_COL32(255, 255, 255, 0), IM_COL32(255, 214, 40, 0), IM_COL32(255, 80, 64, 0),
                              IM_COL32(110, 200, 255, 0), IM_COL32(110, 230, 110, 0)};
struct Style {
    float height = kTextHeight;
    ImU32 colour = kColours[0];
    int style = kStyleMh4sd;  // ([Graphics] DamageNumberStyle)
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
        // (1.3.3) the option renamed mh4sd; a saved "wilds" (its name to 1.3.2) is read as it
        std::string style_v = app_setting("Graphics", "DamageNumberStyle", "mh4sd");
        if (style_v == "wilds") style_v = "mh4sd";
        const int style_i = key_index(style_v, {"classic", "outline", "compact", "burst", "mh4sd"}, kStyleMh4sd);
        // mh4sd uses the 1.3.5 size ladder (Small 40 / Medium 50 / Large 65 at the 1080-tall reference);
        // the other styles keep theirs
        s.height = style_i == kStyleMh4sd ? kMh4sdSizes[size_i] : kSizes[size_i];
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

// ── (1.3.4) the mh4sd style, the player's spec. THE FONT NEVER CHANGES SIZE mid-number: every number is
// drawn at ONE whole-pixel size (its settled size) through ImGui's own AddText - the same text path the
// menus take, whose texture binding and glyph placement are proven on this device. 1.3.3's own hand
// written vertex path never bound the font's texture (the digits sampled the wrong one: coloured bars,
// "only colors"), and its pen started at the run's CENTRE, not its top-left (every number hung half a
// run right and half a line low of the hit: "inaccuracy"). The pop is now a scale applied to the
// vertices AddText has just written, about the number's centre - no new font size asked of the atlas
// (1.3.1-1.3.2's pop drew at a new size every frame, baking the atlas hundreds of times a second in
// combat: what "physically broke" the numbers), no hand-rolled texture work. The 2-px outline is
// AddText copies at a FIXED 2-px ring (the spec's own 2 px, not the old 11-%-of-size smear that read
// as "a broken png").
constexpr double kMh4sdSeconds = .7;         // a number's life: 650-750 ms of the spec
constexpr float kMh4sdRise = 27.f / 1080.f;  // the rise, of the screen's height (the spec's 24-30 px at 1080p)
constexpr float kMh4sdFadeFrom = .70f;       // full to 70 % of its life, then a smooth ease to gone
// (1.3.5) the stack step scaled with the 1.3.5 sizes: 1.05 digit cells of the MEDIUM size (the mod's own
// 1.05-cell step, kept; 1.3.4 tied it to the 26-px base that no longer exists)
constexpr float kMh4sdStackStep = 1.05f * .075f;
constexpr float kMh4sdStackRadiusUnits = 14.0f;  // the stack radius, in the 400x240 layout's own units
constexpr double kMh4sdStackSeconds = .35;    // a number this young still counts as nearby
constexpr int kMh4sdStackMax = 4;             // at most this many steps up
constexpr double kMh4sdZeroSeconds = .4;      // a zero's own life: 400 ms, no bounce, a quiet fade
// (1.3.5) the outline scaled with the size, not the screen: 4 % of the number's height, at least 2 px and at
// most 6 (the 1.3.4 fixed 2 px is a hairline next to a 50-px digit - the render showed it; the spec's "2 px"
// was written against a 24-27 px number, where 2 px IS this 8-11 %)
constexpr float kMh4sdOutlineOf = .085f;

// the pops, per state (the spec's own keyframes) on a time-based cubic ease-out (never a frame count):
// a number is born at `from`, swells to `over`, and settles at `rest` - a crit holds 1.05 a beat on the
// way home (its own keyframe), a zero rests small at 0.95 with no bounce at all
struct Pop {
    float from, over, rest;
    std::int64_t ns;
};
constexpr Pop kMh4sdPops[] = {
    {.from = .70f, .over = 1.12f, .rest = 1.0f, .ns = 160000000},  // normal: 0.70 -> 1.12 -> 1.0
    {.from = .65f, .over = 1.25f, .rest = 1.0f, .ns = 200000000},  // crit: 0.65 -> 1.25 -> 1.05 -> 1.0
    {.from = .75f, .over = 1.12f, .rest = 1.0f, .ns = 160000000},  // weak point: 0.75 -> 1.12 -> 1.0
    {.from = .85f, .over = .95f, .rest = .95f, .ns = 250000000},   // zero: 0.85 -> 0.95, no bounce
    {.from = .70f, .over = 1.12f, .rest = 1.0f, .ns = 160000000},  // fixed and the game's steps: the normal pop
};

// (1.3.4) the swell over the pop's window: cubic ease-out over the whole window (1.3.3's swell ran
// linearly and finished in half its window - too quick to read, "there's no animations"), then the
// keyframes: to `over` by 40 % of the eased window, settling at `rest` by the end (a crit through a
// 1.05 hold at 70 %). A zero rests at its 0.95 and never bounces.
float swell_at(const Pop& pop, std::int64_t since_ns, std::int64_t now_ns) {
    const double pk = std::clamp((double)(now_ns - since_ns) / (double)pop.ns, 0.0, 1.0);
    const float e = (float)(1.0 - (1.0 - pk) * (1.0 - pk) * (1.0 - pk));  // cubic ease-out
    const bool crit_path = pop.over > 1.2f;  // (a crit's own fourth keyframe)
    if (e < .40f) return pop.from + (pop.over - pop.from) * (e / .40f);
    if (crit_path && e < .70f) return pop.over + (1.05f - pop.over) * ((e - .40f) / .30f);
    const float settle = crit_path ? (e - .70f) / .30f : (e - .40f) / .60f;
    return (crit_path ? 1.05f : pop.over) + (pop.rest - (crit_path ? 1.05f : pop.over)) * settle;
}

// (1.3.4) THE POP ITSELF: a scale on the vertices AddText has just written for this number, about the
// run's centre. AddText appends whole glyph quads to dl->VtxBuffer (its own texture binding, its own
// placement - the proven path); this walks exactly the range the number added and scales each vertex's
// place about the centre - the same shape of scale ImGui itself applies when a size differs from its
// bake. At rest (pop 1.0) nothing is touched: the glyphs sit on the whole pixels AddText put them on.
// No atlas bake mid-animation, no per-frame allocation.
void scale_vertices(ImDrawList* dl, int from, const ImVec2& centre, float k) {
    if (k >= .999f && k <= 1.001f) return;
    ImDrawVert* v = dl->VtxBuffer.Data + from;
    const int n = dl->VtxBuffer.Size - from;
    for (int i = 0; i < n; ++i) {
        v[i].pos.x = centre.x + (v[i].pos.x - centre.x) * k;
        v[i].pos.y = centre.y + (v[i].pos.y - centre.y) * k;
    }
}

// (1.3.3) the mh4sd colours, the spec's own: the BODY keeps the kind's colour (a fixed shell purple, the
// game's step blue - "do not recolour the entire damage number merely because an elemental weapon was
// used", and the kinds are not elements either), the MARK carries the roll - a crit's pink star above,
// a negative affinity's blue accent under. A weak point is the body's own orange with a brighter edge.
constexpr ImU32 kSpecNormal = IM_COL32(245, 242, 236, 0);  // warm white #F5F2EC
constexpr ImU32 kSpecWeak = IM_COL32(255, 154, 56, 0);     // orange #FF9A38, a soft part's word
constexpr ImU32 kSpecWeakEdge = IM_COL32(255, 200, 120, 0);  // the brighter edge the spec asks for it
constexpr ImU32 kSpecFixed = IM_COL32(186, 122, 255, 0);   // fixed damage: a shell, a bomb - purple
constexpr ImU32 kSpecProc = IM_COL32(96, 168, 255, 0);     // the game's own step: poison, blast, the mount - blue
constexpr ImU32 kSpecCritMark = IM_COL32(255, 114, 197, 0);  // a positive crit: pink #FF72C5, the star above
constexpr ImU32 kSpecCritMinus = IM_COL32(120, 170, 255, 0);  // a negative affinity: the blue accent under
constexpr ImU32 kSpecZero = IM_COL32(146, 153, 164, 0);    // zero damage: grey #9299A4, quiet

// (1.3.5) the crit's mark, the spec's: a pink STAR above the number (the body's colour untouched -
// "preserve the underlying hitzone colour"), expanding with the crit's own beat. Drawn as ImGui's own
// filled rects: two crossed bars and four diagonals. The star's reach is 30 % of the number's height
// (1.3.4's 22 % rendered 4 px tall next to a 10-px digit: unreadable; at the 1.3.5 sizes it is 12-20 px).
// The negative affinity's mark: a BLUE accent bar under the number's left half, sliding in with the same
// beat.
void crit_star(ImDrawList* dl, const ImVec2& centre, float h, float open_k, int a) {
    const float r = h * .30f * open_k;  // the star's reach, growing with the mark's own beat
    if (r < 1.5f) return;
    const ImU32 col = kSpecCritMark | IM_COL32(0, 0, 0, a);
    const float w = std::max(2.f, r * .30f);
    const float y = centre.y - h * .80f;  // above the number
    dl->AddRectFilled(ImVec2(centre.x - w * .5f, y - r), ImVec2(centre.x + w * .5f, y + r), col);
    dl->AddRectFilled(ImVec2(centre.x - r, y - w * .5f), ImVec2(centre.x + r, y + w * .5f), col);
    const float d = r * .75f, wd = w * .85f;
    dl->AddRectFilled(ImVec2(centre.x - d - wd, y - d), ImVec2(centre.x - d + wd, y - d + w), col);
    dl->AddRectFilled(ImVec2(centre.x + d - wd, y - d), ImVec2(centre.x + d + wd, y - d + w), col);
    dl->AddRectFilled(ImVec2(centre.x - d - wd, y + d - w), ImVec2(centre.x - d + wd, y + d), col);
    dl->AddRectFilled(ImVec2(centre.x + d - wd, y + d - w), ImVec2(centre.x + d + wd, y + d), col);
}

// the negative affinity's blue accent: a short bar under the number's left half, sliding in from under it
void crit_minus(ImDrawList* dl, float at_x, float baseline_y, float h, float open_k, int a) {
    const float lw = h * .55f * open_k;  // it slides out to its full length with the beat
    if (lw < 1.f) return;
    const float w = std::max(2.f, h * .10f);
    const float x0 = at_x;
    dl->AddRectFilled(ImVec2(x0, baseline_y + h * .16f), ImVec2(x0 + lw, baseline_y + h * .16f + w),
                      kSpecCritMinus | IM_COL32(0, 0, 0, a));
}

std::int64_t steady_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

}  // namespace

std::vector<HuntNumberDrawn> hunt_numbers_layout(const SDL_FRect& top, std::int64_t now_ns, float text_height, int style) {
    std::vector<HuntNumberDrawn> out;
    if (top.w <= 0 || top.h <= 0) return out;
    const float base = std::max(8.f, std::floor(text_height * top.h + .5f));
    auto step = [&](float k) { return std::max(8.f, std::floor(base * k + .5f)); };
    const float size = style == kStyleCompact ? step(.72f)
                       : style == kStyleBurst  ? step(1.1f)
                                                : base;
    const float big = step(style == kStyleBurst ? 1.3f : 1.25f);
    const double life = style == kStyleCompact ? kCompactSeconds
                        : style == kStyleMh4sd ? kMh4sdSeconds
                                               : Port::HuntAids::kNumberSeconds;
    const float rise_k = style == kStyleCompact ? .5f : style == kStyleOutlined ? .8f : style == kStyleBurst ? .15f
                        : style == kStyleMh4sd ? kMh4sdRise / kRise
                                               : 1.f;
    // (1.3.3) the mh4sd numbers of this frame, for the stack (the mod's own spawn rule)
    const std::vector<Port::HuntAids::Number> all = Port::HuntAids::Numbers();
    struct Placed { float x, y; std::int64_t born_ns; };
    std::vector<Placed> placed;
    if (style == kStyleMh4sd) {
        for (const Port::HuntAids::Number& n : all) {
            if (n.shown) placed.push_back(Placed{n.x, n.y, n.born_ns});
        }
    }
    for (const Port::HuntAids::Number& n : all) {
        if (!n.shown) continue;
        // (1.3.3) a zero has its own short life (the spec's 400 ms); everything else the style's own
        const bool zero = style == kStyleMh4sd && n.value == 0;
        const double this_life = zero ? kMh4sdZeroSeconds : life;
        const std::int64_t since = style == kStyleBurst ? n.last_ns : n.born_ns;
        float t = (float)((double)(now_ns - since) / 1e9 / this_life);
        if (t > 1) continue;
        t = std::max(t, 0.f);
        const float age = std::clamp((float)((double)(now_ns - n.born_ns) / 1e9 / this_life), 0.f, 1.f);
        // the rise, eased out (cubic: fast off the hit, gliding to rest)
        const float rise = kRise * rise_k * top.h * (1 - (1 - age) * (1 - age) * (1 - age));
        const float jitter = style == kStyleBurst ? 0.f : (float)((int)(n.id * 37u % 9u) - 4) * kJitter * top.w;
        HuntNumberDrawn d;
        d.x = top.x + n.x * top.w + (style == kStyleMh4sd ? 0.f : jitter);
        d.y = top.y + n.y * top.h - rise;
        d.size = size;
        if ((style == kStyleOutlined || style == kStyleBurst) && now_ns - since < kJumpNs) d.size = big;
        // (1.3.4) the pop, the spec's keyframes on a cubic ease-out: normal 0.70->1.12->1.0, a crit
        // 0.65->1.25->1.05->1.0, a weak point 0.75->1.12->1.0, a zero 0.85->0.95 resting small, no bounce
        d.pop = style == kStyleMh4sd
                    ? swell_at(kMh4sdPops[n.crit > 0 ? 1 : zero ? 3
                                             : n.kind == Port::HuntAids::kHitWeak ? 2 : 4],
                               since, now_ns)
                    : 1.f;
        // (1.3.3) the stack, the mod's spawn rule (unchanged): a number that lands within 14 layout units
        // of one younger than 0.35 s goes 1.05 digit cells higher for each, at most four
        if (style == kStyleMh4sd) {
            int near = 0;
            for (const Placed& p : placed) {
                if (p.born_ns < n.born_ns && n.born_ns - p.born_ns <= (std::int64_t)(kMh4sdStackSeconds * 1e9)) {
                    const float dx = (p.x - n.x) * 400.f, dy = (p.y - n.y) * 240.f;
                    if (dx * dx + dy * dy <= kMh4sdStackRadiusUnits * kMh4sdStackRadiusUnits) ++near;
                }
            }
            d.y -= std::min(near, kMh4sdStackMax) * kMh4sdStackStep * top.h;
        }
        // the fade: full to 70 % of its life, then a smooth ease to gone; a zero fades through most of
        // its own 400 ms (the spec's "small subtle animation, fade within 400 ms")
        const float fade_from = zero ? .25f : kMh4sdFadeFrom;
        d.alpha = style == kStyleMh4sd
                      ? (t <= fade_from ? 1.f
                                       : [&] {
                                             const float tt = (t - fade_from) / (1.f - fade_from);
                                             const float g = 1.f - tt;
                                             return g * g;  // (squared: holds, then out sharp)
                                         }())
                      : (t < kFade ? 1 : 1 - (t - kFade) / (1.f - kFade));
        d.value = n.value;
        d.hits = n.hits;
        d.kind = n.kind;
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
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->PushClipRect(ImVec2(top.x, top.y), ImVec2(top.x + top.w, top.y + top.h), true);

    // (1.3.4) EVERY STYLE DRAWS THROUGH AddText - ImGui's own text path, the one the menus take: its
    // texture binding and glyph placement are its own and proven here (1.3.3's hand written glyph quads
    // bound no texture and placed the pen at the run's centre: bars of flat colour half a number off the
    // hit - "only colors", "inaccuracy", "the numbers don't work"). The mh4sd outline is AddText copies
    // at a FIXED 2-px ring (the spec's own 2 px at the 1080p reference - not the old 11-%-of-size smear
    // that read as "a broken png"), the pop a scale on the vertices the calls just wrote. The values are
    // the game's own booking, shown as they are - never recomputed, never invented; a zero is its own
    // grey state, the game's own step its own blue, fixed damage its own purple, and no element colour
    // exists (the game books one combined number; a split lives only inside the hit calculation, at an
    // address this project does not know).
    ImFont* font = ui_number_font() != nullptr ? ui_number_font() : ImGui::GetFont();
    for (const HuntNumberDrawn& d : numbers) {
        char text[16];
        std::snprintf(text, sizeof text, "%d", d.value);
        const int len = (int)std::strlen(text);
        const float text_size = std::max(8.f, std::floor(d.size + .5f));  // ONE whole-pixel size, ever
        const ImVec2 ts = font->CalcTextSizeA(text_size, 1e9f, 0.f, text, text + len);
        const float w = ts.x;
        // the pixel snap (whole pixels, sharp): the run's left and top at integers; the centre the pop
        // scales about at the run's own middle
        const float left = std::floor(d.x - w * .5f);
        const float top_y = std::floor(d.y - text_size * .5f);
        const ImVec2 centre(left + w * .5f, top_y + text_size * .5f);
        const int a = (int)(255 * std::clamp(d.alpha, 0.f, 1.f));
        if (a <= 0) continue;
        const bool zero = look.style == kStyleMh4sd && d.value == 0;
        // the body's colour: the spec's warm white, the weak point's orange, fixed purple, the game's
        // step blue, a zero grey. The classic styles keep the player's own colour row.
        const ImU32 colour = look.style == kStyleMh4sd
                                 ? (zero ? kSpecZero
                                         : d.kind == Port::HuntAids::kHitWeak ? kSpecWeak
                                         : d.kind == Port::HuntAids::kHitFixed ? kSpecFixed
                                         : d.kind == Port::HuntAids::kHitStatus ? kSpecProc
                                                                                : kSpecNormal)
                                 : look.colour;
        const int vtx_from = dl->VtxBuffer.Size;
        if (look.style == kStyleMh4sd) {
            // (1.3.5) the outline: EIGHT copies at a ring scaled with the number (8.5 % of its height,
            // 2 px at the 1.3.4 size, 4-5 px at the 1.3.5 sizes) - a stroke that reads next to the digit
            // it rings, never the 11-%-of-size mush of 1.3.1-1.3.2 ("a broken png")
            const float o = std::clamp(text_size * kMh4sdOutlineOf, 2.f, 6.f);
            static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
            for (int k = 0; k < 8; ++k)
                dl->AddText(font, text_size, ImVec2(left + DX[k] * o, top_y + DY[k] * o),
                            IM_COL32(12, 12, 16, a * 3 / 4), text);
            // a weak point's brighter edge: a half-ring of the edge colour inside the dark ring, a rim
            // light between the outline and the body - the spec's own "orange with a slightly brighter
            // edge"
            if (d.kind == Port::HuntAids::kHitWeak && !zero) {
                static const float EX[4] = {-1, 1, 0, 0}, EY[4] = {0, 0, -1, 1};
                for (int k = 0; k < 4; ++k)
                    dl->AddText(font, text_size, ImVec2(left + EX[k] * o * .5f, top_y + EY[k] * o * .5f),
                                kSpecWeakEdge | IM_COL32(0, 0, 0, a * 2 / 5), text);
            }
            dl->AddText(font, text_size, ImVec2(left, top_y), colour | IM_COL32(0, 0, 0, a), text);
            // the pop: a scale on the quads AddText just wrote for this number, about its centre - one
            // font size all its life, the motion smooth and time-eased (at rest nothing is touched)
            scale_vertices(dl, vtx_from, centre, d.pop);
        } else {
            const float o = std::max(1.f, d.size * (look.style == kStyleOutlined ? .13f
                                                  : look.style == kStyleCompact ? .06f : .11f));
            static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
            for (int k = 0; k < 8; ++k)
                dl->AddText(font, d.size, ImVec2(left + DX[k] * o, top_y + DY[k] * o), IM_COL32(0, 0, 0, a * 3 / 4),
                            text);
            dl->AddText(font, d.size, ImVec2(left, top_y), colour | IM_COL32(0, 0, 0, a), text);
        }
        // (1.3.3) the roll's marks, the spec's: a positive crit a pink STAR above the number (expanding
        // with the beat, the body's colour untouched); a negative affinity a BLUE accent bar under the
        // number's left. The mark is the roll and nothing else.
        if (look.style == kStyleMh4sd && d.crit > 0) {
            const float open_t = (float)std::clamp((double)(now - d.born_ns) / 150000000.0, 0.0, 1.0);
            const float open_k = 1.f - (1.f - open_t) * (1.f - open_t) * (1.f - open_t);
            crit_star(dl, centre, text_size * d.pop, open_k, a);
        } else if (look.style == kStyleMh4sd && d.crit < 0) {
            const float open_t = (float)std::clamp((double)(now - d.born_ns) / 150000000.0, 0.0, 1.0);
            const float open_k = 1.f - (1.f - open_t) * (1.f - open_t) * (1.f - open_t);
            crit_minus(dl, left, top_y, text_size * d.pop, open_k, a);
        }
        if (look.style == kStyleBurst && d.hits > 1) {  // how many hits the run holds
            char k[16];
            std::snprintf(k, sizeof k, "x%d", d.hits);
            const float ks = std::max(8.f, std::floor(d.size * .42f + .5f)), ko = std::max(1.f, ks * .08f);
            const ImVec2 kat(left + w + ks * .25f, top_y + text_size - ks * 1.05f);
            static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
            for (int j = 0; j < 8; ++j)
                dl->AddText(font, ks, ImVec2(kat.x + DX[j] * ko, kat.y + DY[j] * ko), IM_COL32(0, 0, 0, a * 3 / 4), k);
            dl->AddText(font, ks, kat, IM_COL32(244, 232, 200, a), k);
        }
    }
    dl->PopClipRect();
}
