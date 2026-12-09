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

// of the top screen's height, in whole pixels: one size for every number. The player picks one of three
// ([Graphics] DamageNumberSize: small, medium, large; medium the size they came with) and a colour
// ([Graphics] DamageNumberColour: white, yellow, red, blue, green), read again every half second, so a change in the
// menu shows at once without a file read each frame.
constexpr float kTextHeight = .075f;
constexpr float kSizes[] = {.04f, kTextHeight, .1f};  // (Small was 5.5 %: "still a bit big", the owner on a Galaxy)
// the mh4sd style's own sizes, the curated digit_height of 11.25 layout units of the 240-unit top screen
// (11.25/240 = 4.6875 % of it) at the mod's size 1x: small 0.8x, medium 1x, large 1.3x - the mod's own size
// option's steps. The other styles keep the sizes above.
constexpr float kMh4sdSizes[] = {11.25f / 240.f * .8f, 11.25f / 240.f, 11.25f / 240.f * 1.3f};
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
        // mh4sd uses the mod's own sizes (the curated 4.7 % at medium); the other styles keep theirs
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

// ── (1.3.3) the mh4sd style, the player's spec: "colors size and animations represents what it is what it does".
// THE FONT NEVER CHANGES SIZE mid-number: every number is laid out and drawn at ONE whole-pixel size
// (its settled size), and the pop is a SCALE MULTIPLIER on the vertices the glyphs already have -
// identical to how ImGui itself scales a glyph when size != baked->Size (RenderText's `scale`), so the
// glyphs stay proportional and the atlas is never asked for a new bake mid-animation. 1.3.1-1.3.2's pop
// drew AddText at a new font size every frame (1.6 -> 1.0 over 0.10 s walks ~30 sizes for one number):
// every one of them baked a new glyph atlas page and updated the atlas texture mid-combat - that churn is
// what read as "the visuals look like a broken png number" and what "physically breaks" under a long
// combo (dozens of numbers, hundreds of bakes a second). One size, one bake per size step, drawn scaled.
constexpr double kMh4sdSeconds = .7;         // a number's life: 650-750 ms of the spec
constexpr std::int64_t kMh4sdPopNs = 130000000;  // the pop's own window (0.13 s: the settle of the spec's beat)
constexpr float kMh4sdRise = 27.0f / 240.0f;  // the rise, of the screen's height (the spec's 24-30 px at 1080p)
constexpr float kMh4sdFadeFrom = .70f;       // full to 70 % of its life, then a smooth ease-out to gone
constexpr float kMh4sdStackStep = 1.05f * 11.25f / 240.0f;  // a stack step: 1.05 digit cells (the mod's own)
constexpr float kMh4sdStackRadiusUnits = 14.0f;  // the stack radius, in the 400x240 layout's own units
constexpr double kMh4sdStackSeconds = .35;    // a number this young still counts as nearby
constexpr int kMh4sdStackMax = 4;             // at most this many steps up
constexpr double kMh4sdZeroSeconds = .4;      // a zero's own life: 400 ms, no bounce, a quiet fade
constexpr float kMh4sdOutline = 2.0f;         // the outline, in 1080p-reference pixels: the spec's own 2 px

// the pops, per state (the spec's own keyframes): a number is born at `from`, swells past its size to
// `over` and settles at 1.0 - all on a time-based cubic ease-out, never a frame-count
struct Pop {
    float from, over;
    std::int64_t ns;
};
constexpr Pop kMh4sdPops[] = {
    {.from = .70f, .over = 1.12f, .ns = 130000000},  // normal: 0.70 -> 1.12 -> 1.0
    {.from = .65f, .over = 1.25f, .ns = 150000000},  // crit: 0.65 -> 1.25 -> 1.05 -> 1.0 (over holds 1.05 a beat)
    {.from = .75f, .over = 1.12f, .ns = 130000000},  // weak point: 0.75 -> 1.12 -> 1.0
    {.from = .85f, .over = .95f, .ns = 200000000},   // zero: 0.85 -> 0.95, no bounce, its own 400 ms life
    {.from = .70f, .over = 1.12f, .ns = 130000000},  // fixed and the game's own steps: the normal pop
};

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

// (1.3.3) THE OUTLINE, drawn once as a proper ring: the glyph quads scaled about the number's centre
// by (size + 2*o)/size - a uniform 2-px (at the 1080p reference) stroke that follows the glyph's true
// shape, no matter the number's size on this screen. 1.3.1-1.3.2 drew the text EIGHT times at 8 offsets
// of ~11 % of the size: at 40 px that is a 4-px smear of eight half-blended copies, and at the pop's
// changing sizes the copies slid against each other - the "broken png" ring. One scaled copy IS the
// outline games draw: crisp, uniform, cheap (one extra quad per glyph).
//
// drawn with the glyph's own quads (PrimReserve/PrimWriteVtx, exactly ImGui's RenderText loop): the
// baked size is asked for ONCE per number (the settled size, whole pixels), FindGlyph gives its glyphs,
// and each quad is written at its place scaled about the number's centre. No atlas bake mid-animation,
// no per-frame heap allocation (PrimReserve is amortised, as ImGui's own text path).
void glyph_quads(ImDrawList* dl, ImFont* font, float size, const ImVec2& centre, float scale, ImU32 col,
                 const char* text_begin, const char* text_end) {
    ImFontBaked* baked = font->GetFontBaked(size);
    if (baked == nullptr) return;
    const float s = size / baked->Size;  // (the glyph metrics' own scale, ImGui's RenderText's own)
    float x = centre.x, y = centre.y;    // (the caller centres the run itself)
    const int n = (int)(text_end - text_begin);
    dl->PrimReserve(n * 6, n * 4);
    for (const char* p = text_begin; p < text_end; ++p) {
        const unsigned int c = (unsigned char)*p;
        if (c < ' ') continue;
        const ImFontGlyph* glyph = baked->FindGlyph((ImWchar)c);
        if (glyph == nullptr || !glyph->Visible) continue;
        // the glyph's quads, scaled about the run's centre: (glyph_place - centre) * scale + centre
        const float x1 = centre.x + (x + glyph->X0 * s - centre.x) * scale;
        const float x2 = centre.x + (x + glyph->X1 * s - centre.x) * scale;
        const float y1 = centre.y + (y + glyph->Y0 * s - centre.y) * scale;
        const float y2 = centre.y + (y + glyph->Y1 * s - centre.y) * scale;
        dl->PrimWriteVtx(ImVec2(x1, y1), ImVec2(glyph->U0, glyph->V0), col);
        dl->PrimWriteVtx(ImVec2(x2, y1), ImVec2(glyph->U1, glyph->V0), col);
        dl->PrimWriteVtx(ImVec2(x2, y2), ImVec2(glyph->U1, glyph->V1), col);
        dl->PrimWriteVtx(ImVec2(x1, y2), ImVec2(glyph->U0, glyph->V1), col);
        dl->PrimWriteIdx((ImDrawIdx)(dl->_VtxCurrentIdx - 4 + 0));
        dl->PrimWriteIdx((ImDrawIdx)(dl->_VtxCurrentIdx - 4 + 1));
        dl->PrimWriteIdx((ImDrawIdx)(dl->_VtxCurrentIdx - 4 + 2));
        dl->PrimWriteIdx((ImDrawIdx)(dl->_VtxCurrentIdx - 4 + 0));
        dl->PrimWriteIdx((ImDrawIdx)(dl->_VtxCurrentIdx - 4 + 2));
        dl->PrimWriteIdx((ImDrawIdx)(dl->_VtxCurrentIdx - 4 + 3));
        x += glyph->AdvanceX * s;
    }
}

// the width of a text run at `size` (the metrics' own scale, as CalcTextSizeA's)
float run_width(ImFont* font, float size, const char* text_begin, const char* text_end) {
    ImFontBaked* baked = font->GetFontBaked(size);
    if (baked == nullptr) return 0.f;
    const float s = size / baked->Size;
    float w = 0;
    for (const char* p = text_begin; p < text_end; ++p) {
        const unsigned int c = (unsigned char)*p;
        if (c < ' ') continue;
        w += baked->FindGlyph((ImWchar)c)->AdvanceX * s;
    }
    return w;
}

// (1.3.3) the crit's mark, the spec's: a small pink STAR above the number (the body's colour untouched -
// "preserve the underlying hitzone colour"), expanding with the crit's own pop. Four points, eight
// triangles-worth of rectangle fans drawn as ImGui's own AddConvexPolyFilled-free quads would: here as
// two crossed bars and an x - a star that reads at 20 px. The negative affinity's mark: a BLUE accent
// bar under the number's baseline, sliding in under it with the same beat. The marks are the roll and
// nothing else; a number with no roll carries no mark.
void crit_star(ImDrawList* dl, const ImVec2& centre, float h, float open_k, int a) {
    const float r = h * .22f * open_k;  // the star's reach, growing with the mark's own beat
    if (r < 1.f) return;
    const ImU32 col = kSpecCritMark | IM_COL32(0, 0, 0, a);
    const float w = std::max(1.5f, r * .28f);
    const float y = centre.y - h * .78f;  // above the number
    // the vertical and horizontal bars, and the two diagonals: an 8-point star the eye reads at any size
    dl->AddRectFilled(ImVec2(centre.x - w * .5f, y - r), ImVec2(centre.x + w * .5f, y + r), col);
    dl->AddRectFilled(ImVec2(centre.x - r, y - w * .5f), ImVec2(centre.x + r, y + w * .5f), col);
    const float d = r * .75f, wd = w * .85f;
    dl->AddRectFilled(ImVec2(centre.x - d - wd, y - d), ImVec2(centre.x - d + wd, y - d + w), col);
    dl->AddRectFilled(ImVec2(centre.x + d - wd, y - d), ImVec2(centre.x + d + wd, y - d + w), col);
    dl->AddRectFilled(ImVec2(centre.x - d - wd, y + d - w), ImVec2(centre.x - d + wd, y + d), col);
    dl->AddRectFilled(ImVec2(centre.x + d - wd, y + d - w), ImVec2(centre.x + d + wd, y + d), col);
}

// the negative affinity's blue accent: a short bar under the number's left half, sliding in from under it
void crit_minus(ImDrawList* dl, float at_x, float baseline_y, float size_x, float h, float open_k, int a) {
    const float lw = h * .55f * open_k;  // it slides out to its full length with the beat
    if (lw < 1.f) return;
    const float w = std::max(1.5f, h * .08f);
    const float x0 = at_x + size_x * .06f;
    dl->AddRectFilled(ImVec2(x0, baseline_y + h * .14f), ImVec2(x0 + lw, baseline_y + h * .14f + w),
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
                       : style == kStyleMh4sd  ? base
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
        const double this_life = style == kStyleMh4sd && n.value == 0 ? kMh4sdZeroSeconds : life;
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
        // (1.3.3) the pop, as a SCALE on the settled size - the font is asked for ONE size, the glyphs
        // are drawn scaled about the number's centre (glyph_quads): normal 0.70->1.12->1.0, a crit
        // 0.65->1.25 (holding 1.05 a beat) ->1.0, a weak point 0.75->1.12->1.0, a zero 0.85->0.95 with
        // no bounce - each the spec's own keyframes, on a time-based cubic ease-out (never a frame count)
        if (style == kStyleMh4sd) {
            const int pop_i = n.crit > 0 ? 1 : n.value == 0 ? 3 : n.kind == Port::HuntAids::kHitWeak ? 2 : 4;
            const Pop pop = kMh4sdPops[pop_i];
            const double pk = std::clamp((double)(now_ns - since) / (double)pop.ns, 0.0, 1.0);
            // born at `from`, over to `over` by 40 % of the window, settled by the end: the swell reads
            // as one beat; a crit holds its 1.05 a moment (over * .84 on the way home)
            const float swell = pk < .4 ? (float)(pop.from + (pop.over - pop.from) * (pk / .4))
                                        : (float)(pop.over + (1.f - pop.over) * ((pk - .4) / .6));
            d.pop = swell;
        } else {
            d.pop = 1.f;
        }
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
        // the fade: full to 70 % of its life, then a smooth ease-out to gone (a zero fades its whole
        // 400 ms - "small subtle animation")
        d.alpha = style == kStyleMh4sd
                      ? (t <= kMh4sdFadeFrom ? 1.f
                                             : [&, tt = (t - kMh4sdFadeFrom) / (1.f - kMh4sdFadeFrom)] {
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

    // (1.3.3) ONE DRAW for every style: the glyph quads written by hand (glyph_quads, ImGui's own
    // RenderText loop's shape), the outline ONE scaled copy (a true uniform ring), the body the kind's
    // colour, the roll in the mark above or under. The values are the game's own booking, shown as they
    // are - never recomputed, never invented; a zero is its own grey state, the game's own step its own
    // blue, fixed damage its own purple, and no element colour exists (the game books one combined
    // number; a split lives only inside the hit calculation, at an address this project does not know).
    ImFont* font = ui_number_font() != nullptr ? ui_number_font() : ImGui::GetFont();
    // the 1080p reference: the spec's px are 1080p's, scaled by this screen's own height
    const float ref = std::max(1.f, top.h / 1080.f);
    for (const HuntNumberDrawn& d : numbers) {
        char text[16];
        std::snprintf(text, sizeof text, "%d", d.value);
        const int len = (int)std::strlen(text);
        const float text_size = std::max(8.f, std::floor(d.size + .5f));  // ONE whole-pixel size, ever
        const float w = run_width(font, text_size, text, text + len);
        // the pixel snap (whole pixels, sharp): the run's left and top at integers, the centre the pop
        // scales about at the run's own middle
        const float left = std::floor(d.x - w * .5f);
        const float top_y = std::floor(d.y - text_size * .5f);
        const ImVec2 centre(left + w * .5f, top_y + text_size * .5f);
        const int a = (int)(255 * std::clamp(d.alpha, 0.f, 1.f));
        const bool zero = look.style == kStyleMh4sd && d.value == 0;
        // the body's colour: the spec's warm white, the weak point's orange, fixed purple, the game's
        // step blue, a zero grey. The classic styles keep the player's own colour row.
        ImU32 colour = look.style == kStyleMh4sd
                           ? (zero ? kSpecZero
                                   : d.kind == Port::HuntAids::kHitWeak ? kSpecWeak
                                   : d.kind == Port::HuntAids::kHitFixed ? kSpecFixed
                                   : d.kind == Port::HuntAids::kHitStatus ? kSpecProc
                                                                          : kSpecNormal)
                           : look.colour;
        // (1.3.3) the outline: ONE scaled copy of the glyph quads - a uniform 2-px (1080p reference)
        // ring that follows the glyph's true shape. The classic styles keep their additive text ring.
        if (look.style == kStyleMh4sd) {
            const float o = kMh4sdOutline * ref;
            glyph_quads(dl, font, text_size, centre, (text_size + 2.f * o) / text_size * d.pop,
                        IM_COL32(12, 12, 16, a * 3 / 4), text, text + len);
            glyph_quads(dl, font, text_size, centre, d.pop, colour | IM_COL32(0, 0, 0, a), text, text + len);
            // a weak point's brighter edge: the same ring at a whisper of the edge colour, inside the
            // dark ring (a rim light, not a second outline)
            if (d.kind == Port::HuntAids::kHitWeak && !zero) {
                glyph_quads(dl, font, text_size, centre, (text_size + o) / text_size * d.pop,
                            kSpecWeakEdge | IM_COL32(0, 0, 0, a * 2 / 5), text, text + len);
            }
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
            crit_minus(dl, left, top_y, w, text_size * d.pop, open_k, a);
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
