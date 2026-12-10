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

// ── the classic styles' sizes and colours, unchanged ──
constexpr float kTextHeight = .075f;
constexpr float kSizes[] = {.04f, kTextHeight, .1f};  // (Small was 5.5 %: "still a bit big", the owner on a Galaxy)
// (1.3.6) the mh4sd sizes, LEARNED THE HARD WAY, both halves of it: 1.3.4 halved them (digits 10 px: "super
// tiny"), 1.3.5 swung back PAST what the player meant ("why so big": 35-px digits) - the 1.3.5 Medium was
// the classic styles' 7.5 %, a SOLID-font size, but the mh4sd digits are hairline WIREFRAME now and a
// hairline carries less ink at the same height, so the honest ladder sits where the player's own 1.3.4
// spec always said (24-27 px at the 1080p reference) and below 1.3.5: Small 3.4 %, Medium 4.8 % (26 px on
// the player's 540-px glass), Large 6.2 % (33 px). The size row stays in the menu for mh4sd too (1.3.5
// hid it): the player, not the mod, picks the size.
// (1.3.7) the mh4sd ladder, recalibrated for the player's real glass: their window is 1594x700 with
// the top screen stretched to all of it (single_screen, their log's line 107), so the top rect IS the
// window and the 1.3.6 fractions landed 30% bigger than the 540-px calibration ("too big" - measured
// from the log, not guessed). The ladder now aims Small 14 / Medium 18 / Large 23 px of the base digit
// height at their 700-px window, and THE HIT'S OWN DAMAGE SCALE (hunt_aids.cpp's 0.9-1.9, dropped in
// 1.3.6: "all of the numbers are fixed size") multiplies it again: a 25-damage poke sits at 0.95 of
// the base, a 120 tail at 1.45, a 400 Wyvern's Fire at the 1.9 top - small hits read small.
// (1.3.8) the sizes are the GAME's own units now, not the window's: a digit of N units of the
// game's 240-unit screen, N/240 of top.h (the player's word: "it's in-game" - the number lives in
// the game's picture, so its size travels with the picture, whatever the window), scaled 0.9-1.9
// by the hit's own damage as every number's scale does.
// (1.3.12) HUGE, owned: 1.3.11 set the ladder from the reference sheet's own pixels (15 % of its
// height) - but the sheet is a STYLE sheet drawn large on black, and its numbers say nothing about
// the HUD's size. On the phone the 10/13/16 % ladder stood at 70-112 px BEFORE the damage scale,
// up to 210 px with it - "the damage numbers are huge". The size is the game's own units, exactly
// the 1.3.8 ladder the player had accepted ("it's in-game"): Small 5.5, Medium 7, Large 9 of the
// 240-unit screen = 16 / 20 / 26 px on their 700-px window, scaled 0.9-1.9 by the hit's damage.
// The sheet governs the STYLE (stroke, marks, colours); the game governs the size.
constexpr float kMh4sdSizes[] = {5.5f / 240.f, 7.f / 240.f, 9.f / 240.f};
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
        // (1.3.6) mh4sd reads the size row too (the 1.3.5 menu hid it: the player picks the size);
        // the classic styles keep theirs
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

// ── (1.3.6) the mh4sd style. THE FONT IS GONE: the digits are HAIRLINE WIREFRAME VECTORS (the player's
// reference sheet, "pure outlines/wireframe strokes", hairline monoline): every digit is a polyline
// through control points in a 6x10 cell, stroked by ImGui's own PathStroke - no font atlas involved
// anywhere, so the 1.3.1-1.3.3 bug CLASS is dead (a baked-glyph texture bound wrong, a re-bake per frame,
// a pen at the wrong corner). What the player said, owned: "why is this so generic - any difference
// between ordinary damage numbers and this garbage" was the solid menu font doing the drawing. The body
// colour by what the hit was (the booking's kinds), the MARKS by the rolls - and every mark MOVES.
// (1.3.10) the feel, by the player's own words: "it disappears almost instantly" (0.7 s with a
// squared fade-out was a blink - full ink for 0.49 s, then gone in a snap), "the numbers aren't
// satisfying" (a short pop, a thin stroke, a small rise). The life is now a full second and a
// tenth - long enough to READ a hit - and the fade holds to 80 % of it: what leaves is a drift,
// not a cut. The rise floats farther off the hit. The zero keeps its quiet character, half a second.
constexpr double kMh4sdSeconds = 1.1;         // a number's life: read the value, watch the mark land
constexpr float kMh4sdRise = 38.f / 1080.f;   // the rise: farther, so the number FLOATS off the hit
constexpr float kMh4sdFadeFrom = .80f;       // full to 80 % of its life, then a smooth ease to gone
constexpr double kMh4sdZeroSeconds = .5;      // a zero's own life: still quiet, no longer a blink

// the pops, per state (the spec's own keyframes) on a time-based cubic ease-out (never a frame count):
// a number is born at `from`, swells to `over`, and settles at `rest` - a crit holds 1.05 a beat on the
// way home (its own keyframe), a zero rests small at 0.95 with no bounce at all
struct Pop {
    float from, over, rest;
    std::int64_t ns;
};
constexpr Pop kMh4sdPops[] = {
    // (1.3.10) the landing: 1.3.7's quick swell read fine, but the player wants SATISFYING - the
    // swell now carries further past 1.0 and settles on a slow tail (a hit that lands with weight
    // and stays put, not a twitch). Crits overshoot harder, the zero stays gentle on purpose.
    {.from = .50f, .over = 1.28f, .rest = 1.0f, .ns = 130000000},  // normal: 0.50 -> 1.28 -> 1.0, 130 ms
    {.from = .45f, .over = 1.45f, .rest = 1.0f, .ns = 160000000},  // crit: 0.45 -> 1.45 -> 1.06 -> 1.0
    {.from = .55f, .over = 1.30f, .rest = 1.0f, .ns = 130000000},  // weak point: 0.55 -> 1.30 -> 1.0
    {.from = .85f, .over = .95f, .rest = .95f, .ns = 250000000},   // zero: 0.85 -> 0.95, no bounce
    {.from = .50f, .over = 1.28f, .rest = 1.0f, .ns = 130000000},  // fixed and the game's steps: the normal pop
};

// (1.3.4) the swell over the pop's window: cubic ease-out over the whole window, then the
// keyframes: to `over` by 40 % of the eased window, settling at `rest` by the end (a crit through a
// 1.05 hold at 70 %). A zero rests at its 0.95 and never bounces.
float swell_at(const Pop& pop, std::int64_t since_ns, std::int64_t now_ns) {
    const double pk = std::clamp((double)(now_ns - since_ns) / (double)pop.ns, 0.0, 1.0);
    const float e = (float)(1.0 - (1.0 - pk) * (1.0 - pk) * (1.0 - pk));  // cubic ease-out
    const bool crit_path = pop.over > 1.2f;  // (a crit's own fourth keyframe)
    if (e < .40f) return pop.from + (pop.over - pop.from) * (e / .40f);
    if (crit_path && e < .70f) return pop.over + (1.06f - pop.over) * ((e - .40f) / .30f);
    const float settle = crit_path ? (e - .70f) / .30f : (e - .40f) / .60f;
    return (crit_path ? 1.06f : pop.over) + (pop.rest - (crit_path ? 1.06f : pop.over)) * settle;
}

std::int64_t steady_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// (1.3.6) the body colours and the marks' colours, SAMPLED FROM THE PLAYER'S SHEET (sample_sheet_colors.py,
// the stroke cores): the body is the hit's own word, the mark is the roll. "Gold" below is the sheet's
// own warm gold #F4D04C, not the UI's amber.
constexpr ImU32 kSheetWhite = IM_COL32(243, 243, 243, 0);
constexpr ImU32 kSheetHard = IM_COL32(196, 204, 216, 0);    // (1.3.7) a RESISTANT part's own cool dim
                                                          // white - 1.3.6 painted kHitHard the same white
                                                          // as a plain hit, and the two words read as one
constexpr ImU32 kSheetGold = IM_COL32(244, 208, 76, 0);    // #F4D04C, the weak spot
constexpr ImU32 kSheetCoral = IM_COL32(236, 121, 84, 0);   // #EC7954 coral, the broken part (mark)
constexpr ImU32 kSheetRedLine = IM_COL32(195, 72, 75, 0);  // #C3484B, the +crit line
constexpr ImU32 kSheetBlueLine = IM_COL32(72, 130, 195, 0);  // #4882C3, the −crit line
constexpr ImU32 kSheetGrey = IM_COL32(168, 174, 182, 0);   // the sheet's #92979E +15 %: a HAIRLINE grey
                                                          // carries less ink than the sheet's solid grey
constexpr ImU32 kSheetOrange = IM_COL32(245, 138, 31, 0);  // #F19135, fixed damage
constexpr ImU32 kSheetIce = IM_COL32(91, 168, 229, 0);    // #8FC3EE, Apex / Elder
constexpr ImU32 kSheetCyan = IM_COL32(53, 196, 200, 0);  // #76C2CD, the blight double outline
constexpr ImU32 kSheetPurple = IM_COL32(155, 127, 212, 0);  // #B4A6E0, the Wystone arcs
constexpr ImU32 kSheetChevron = IM_COL32(108, 201, 169, 0);  // #6CC9A9, the aerial chevron
constexpr ImU32 kSheetRing = IM_COL32(244, 208, 76, 0);    // the crit-distance ring, the sheet's gold
constexpr ImU32 kSheetProc = IM_COL32(96, 168, 255, 0);    // the game's own step (poison, blast): its own soft
                                                          // blue, kept from 1.3.3 - the sheet's apex is blue
                                                          // PLUS its shield, so the two never read alike
// (1.3.6) alpha into an IM_COL32 the right way: the alpha lives in the TOP byte - 'base | a' with a
// plain int lands in the LOW byte and draws nothing (the harness probe caught exactly that)
inline ImU32 with_a(ImU32 base, int a) { return (base & 0x00FFFFFFu) | ((ImU32)(a > 0 ? a : 0) << 24); }

// (1.3.6) THE DIGIT SET: every digit a polyline through control points in a 6-wide, 10-tall cell
// (x in 0..6, y in 0..10, y down), shaped by hand after the sheet's hairline look. The count comes off the
// table itself (make(), below) so it can never drift from the points; the stroke is ImGui's own PathStroke
// - vector, so it is crisp at every size without any atlas bake; the halo is the SAME path at a thicker
// stroke under the body (the sheet's "1-px dark outer halo at 65 %", so every hairline reads over bright
// snow and lava).
struct DigitDef { const float* pts; int n; bool closed; };
template <int N> constexpr DigitDef make_digit(const float (&p)[N][2], bool closed = false) {
    return {&p[0][0], N, closed};
}
constexpr float D0[][2] = {{3,0.1},{3.41,0.19},{3.8,0.47},{4.17,0.93},{4.48,1.54},{4.75,2.28},{4.94,3.12},{5.06,4.04},{5.1,5},{5.06,5.96},{4.94,6.88},{4.75,7.72},{4.48,8.46},{4.17,9.07},{3.8,9.53},{3.41,9.81},{3,9.9},{3,9.9},{2.65,9.81},{2.31,9.53},{2,9.07},{1.73,8.46},{1.5,7.72},{1.34,6.88},{1.23,5.96},{1.2,5},{1.23,4.04},{1.34,3.12},{1.5,2.28},{1.73,1.54},{2,0.93},{2.31,0.47},{2.65,0.19},{3,0.1}};
constexpr float D1[][2] = {{2.9,1.7},{3.45,0},{3.45,10}};
// (1.3.9) the audit's pixel-read caught two shape bugs 1.3.6 shipped: the 1 leaned bare (a flag and a
// stem, the whole left column empty - "10" read lopsided) and the 4's crossbar TIP met its diagonal
// exactly, so the pocket between them closed and rastered as a filled wedge under the bar. The fixes:
// the 1 gets its left edge (a stem standing at the cell's optical centre, the flag kept); the 4's
// crossbar now stops short of the diagonal - the pocket stays open, as an open hairline 4 reads.
constexpr float D1V2[][2] = {{3.9,10},{3.9,0},{2.2,1.6},{3.9,1.0}};
constexpr float D2[][2] = {{2.61,4.97},{1.82,4.7},{1.16,4.2},{0.71,3.5},{0.51,2.7},{0.58,1.87},{0.92,1.11},{1.49,0.51},{2.23,0.12},{3.05,0},{3.87,0.15},{4.59,0.57},{5.13,1.19},{5.44,1.96},{5.48,2.79},{5.25,3.59},{4.77,4.27},{4.27,4.85},{3.8,5.43},{3.36,6},{2.94,6.57},{2.56,7.13},{2.2,7.69},{1.87,8.23},{1.57,8.78},{1.29,9.32},{1.05,9.85},{1.05,10},{5.2,10}};
constexpr float D3[][2] = {{3,0},{3.52,0.08},{4,0.32},{4.41,0.7},{4.73,1.2},{4.93,1.78},{5,2.4},{4.93,3.02},{4.73,3.6},{4.41,4.1},{4,4.48},{3.52,4.72},{3,4.8},{4.95,5},{3,4.8},{3.45,4.87},{3.87,5.06},{4.25,5.37},{4.56,5.78},{4.8,6.27},{4.95,6.82},{5,7.4},{4.95,7.98},{4.8,8.53},{4.56,9.02},{4.25,9.43},{3.87,9.74},{3.45,9.93},{3,10},{1,9.4}};
constexpr float D4[][2] = {{5,10},{5,0},{2.2,5.8},{5,5.8}};  // (1.3.9) the crossbar's left tip stops SHORT of
                                                              // the diagonal: the pocket between them stays
                                                              // OPEN (1.3.6's {0.8} met it and rastered a
                                                              // filled wedge - the audit's pixel-read caught it)
constexpr float D5[][2] = {{4.6,0},{1.2,0},{1.2,4.4},{3.6,4.15},{4.35,4.7},{4.8,5.6},{4.9,7.9},{4.83,8.26},{4.72,8.61},{4.58,8.93},{4.41,9.23},{4.21,9.48},{3.99,9.69},{3.75,9.86},{3.5,9.97},{3.24,10.04},{2.97,10.05},{2.71,10.01},{2.46,9.91},{2.21,9.77},{1.98,9.57},{1.77,9.34},{1.59,9.06},{1.44,8.75},{1.31,8.42},{1.22,8.06},{1.17,7.68},{1.15,7.3}};
constexpr float D6[][2] = {{4.8,1.2},{4,0},{2.4,0},{1.2,1},{1,2.4},{1.02,4.2},{1.05,7.2},{1.11,6.53},{1.28,5.9},{1.55,5.34},{1.91,4.9},{2.34,4.58},{2.81,4.42},{3.29,4.42},{3.76,4.58},{4.19,4.9},{4.55,5.34},{4.82,5.9},{4.99,6.53},{5.05,7.2},{4.99,7.87},{4.82,8.5},{4.55,9.06},{4.19,9.5},{3.76,9.82},{3.29,9.98},{2.81,9.98},{2.34,9.82},{1.91,9.5},{1.55,9.06},{1.28,8.5},{1.11,7.87},{1.05,7.2}};
constexpr float D7[][2] = {{0.4,0},{5.6,0},{2.2,10},{1.3,10}};
constexpr float D8[][2] = {{5.35,2.45},{5.23,3.18},{4.9,3.83},{4.38,4.35},{3.73,4.68},{3,4.8},{2.27,4.68},{1.62,4.35},{1.1,3.83},{0.77,3.18},{0.65,2.45},{0.77,1.72},{1.1,1.07},{1.62,0.55},{2.27,0.22},{3,0.1},{3.73,0.22},{4.38,0.55},{4.9,1.07},{5.23,1.72},{5.35,2.45},{5.95,6.95},{5.83,7.78},{5.48,8.54},{4.93,9.18},{4.23,9.63},{3.42,9.87},{2.58,9.87},{1.77,9.63},{1.07,9.18},{0.52,8.54},{0.17,7.78},{0.05,6.95},{0.17,6.12},{0.52,5.36},{1.07,4.72},{1.77,4.27},{2.58,4.03},{3.42,4.03},{4.23,4.27},{4.93,4.72},{5.48,5.36},{5.83,6.12},{5.95,6.95}};
constexpr float D9[][2] = {{5.75,3.05},{5.66,3.76},{5.38,4.42},{4.94,4.99},{4.38,5.43},{3.71,5.71},{3,5.8},{2.29,5.71},{1.63,5.43},{1.06,4.99},{0.62,4.42},{0.34,3.76},{0.25,3.05},{0.34,2.34},{0.62,1.68},{1.06,1.11},{1.62,0.67},{2.29,0.39},{3,0.3},{3.71,0.39},{4.38,0.67},{4.94,1.11},{5.38,1.67},{5.66,2.34},{5.75,3.05},{5.75,4.5},{5.75,10}};
constexpr DigitDef kDigits[] = {
    make_digit(D0), make_digit(D1V2), make_digit(D2), make_digit(D3), make_digit(D4),
    make_digit(D5), make_digit(D6), make_digit(D7), make_digit(D8), make_digit(D9),
};

// draws one wireframe digit `ch` at (left, top), cell height `h` px (width 0.6*h). The halo is the same
// path at stroke+1.2 px in 65 % black (the sheet's "1-px dark outer halo", so hairlines read on snow and
// lava); `under`, when not zero, is the blight double outline - the SAME path at a WIDER stroke (th+3 px,
// breathing with `under_k`), the body drawn on top of it: what shows is a UNIFORM cyan ring around every
// stroke (the first attempt grew the path about the cell's centre, which offset the ring only where the
// path sits far from the centre and hid it under the body everywhere else - the probe read the ring as
// half-alpha edge pixels; caught and replaced).
void wire_digit(ImDrawList* dl, char ch, float left, float top, float h, float th, ImU32 col, ImU32 under = 0,
                 float under_k = 1.f) {
    if (ch < '0' || ch > '9') return;
    const DigitDef& d = kDigits[ch - '0'];
    const float w = h * .60f;
    const int passes = under != 0 ? (under_k < 1.0f ? 4 : 2) : 1;
    // (1.3.13) 4 = the blight's sandwich; 2 = the sharpness underglow; 1 = the bare sheet body
    // the double outline's sandwich, in stroke widths (the 1.3.6 bug the zoom caught: the separator
    // was nearly as wide as the ring, leaving 0.35 px of cyan - a "fringe"). With no double outline
    // the ladder is just the halo and the body - the wide widths are the ring's own, never the body's
    // (the first cut let them leak into every digit: the grid lost 3/4 of its ink; caught, owned).
    // (1.3.11) the sandwich scaled by the stroke (they were absolute px tuned for 1.3.6's fat
    // stroke): the gap and the ring grow with th so the 78's double outline reads at every size.
    const float gap = th * 1.1f, ring_w = th * 1.35f * under_k;
    for (int pass = 0; pass < passes; ++pass) {
        // pass 0 the halo, 1 the cyan ring (wide), 2 the BLACK SEPARATOR (so the ring reads as a true
        // second outline, not a fringe: the sheet's own 78 is stroke-gap-ring), 3 the body.
        // (1.3.7) the halo is a RING now, not a smudge: th+0.7 px at 45% black (the 1.3.6 halo, th+1.2
        // at 65%, swallowed the thin colour stroke it carried - on the phone a gold digit read grey,
        // "colors are broken"), and the body stroke grows with the digit so the colour always carries
        // more ink than the ring around it.
        float t2;
        ImU32 c;
        if (under != 0 && under_k < 1.0f) {
            // (1.3.13) the BLIGHT's breathing double outline: the 4-pass sandwich, as 1.3.6 built it
            t2 = pass == 0 ? th + 2.f * gap + 2.f * ring_w + 1.6f
                : pass == 1 ? th + 2.f * gap + 2.f * ring_w
                : pass == 2 ? th + 2.f * gap
                            : th;
            c = pass == 0 ? ((col >> 24) * 115 / 255) << 24
                : pass == 1 ? under
                : pass == 2 ? (col & 0xFF000000u)  // black at the number's own alpha
                            : col;
        } else if (under != 0) {
            // (1.3.13) the SHARPNESS UNDERGLOW: a two-pass thin ring, th+1.5 px, at the blade's
            // colour and a third of the body's alpha - a whisper of the gauge's colour under the
            // digits, never a border, never a "texture". The body draws on top, untouched.
            t2 = pass == 0 ? th + 1.5f : th;
            c = pass == 0 ? under : col;
        } else {
            // (1.3.11) BARE HAIRLINES, the sheet's own truth: "no halo, no border, no shadow - bare
            // hairline strokes on black" (the VLM of the player's upload, and every 1:1 pixel check
            // of it). Every underlay this file tried since 1.3.6 (65 % halo, 70 % ring, 55 % band)
            // read as a grey penumbra hugging each stroke - the "sandblasted", "generic", "texture
            // not good" of every report. The digits carry themselves: pure colour on whatever the
            // game draws under them, as the sheet does on black. (With passes == 1 this branch runs
            // for the body alone; it stays so any future second pass is explicit.)
            t2 = th;
            c = col;
        }
        dl->PathClear();
        for (int i = 0; i < d.n; ++i) {
            const float x = left + d.pts[i * 2] / 6.f * w;
            const float y = top + d.pts[i * 2 + 1] / 10.f * h;
            dl->PathLineTo(ImVec2(x, y));
        }
        dl->PathStroke(c, t2, (d.closed ? ImDrawFlags_Closed : 0) | ImDrawFlags_RoundCornersAll);
    }
}

// a run of digits centred on (cx, cy), the pop `t` scaling it about that centre: positions, sizes and the
// marks' offsets all by `t`, so the whole number pops as one piece
struct RunBox { float w, h; };  // the run's settled box, for the marks around it
// (1.3.11) PROPORTIONAL advance, the sheet's own look: "Proportional, not monospaced - 1 is visibly
// narrower than 0/8" (VLM on the upload). The old fixed 0.68*h advance gave every digit the same cell,
// and runs like "112" read as spaced-out clip-art. Each digit's advance is its own ink width plus the
// sheet's tight tracking (~0.10 of the cell); the 1 rides at 0.34 - the near-bare stem.
float digit_adv(char ch, float h) {
    // (1.3.11 final) tight but NEVER touching, the sheet's own rhythm ("tightly but never touch"):
    // the ink cell is .60h wide; the advance .62h leaves a clean .02h gap; the 1 rides narrow at
    // .34h, the 4's slant takes .58h. (The first cut's .56h ADVANCE with .60h cells made adjacent
    // digits OVERLAP - "collide", the review's word; the collision was real, caught, fixed.)
    if (ch == '1') return h * .40f;   // (1.3.13) .34 made "112" read as one thick bar (the review: "the two
                                      // 1s nearly touching"); .40 keeps the 1 narrow but two of them breathe
    if (ch == '4') return h * .58f;
    return h * .62f;
}
RunBox wire_run(ImDrawList* dl, const char* text, int len, float cx, float cy, float h, float th, ImU32 col,
                float t, ImU32 under = 0, float under_k = 1.13f) {
    float total = 0;
    for (int i = 0; i < len; ++i) total += digit_adv(text[i], h) * t;
    float left = cx - total * .5f;
    const float top = cy - h * .5f * t;
    for (int i = 0; i < len; ++i) {
        const float adv = digit_adv(text[i], h) * t;
        wire_digit(dl, text[i], left, top, h * t, th, col, under, under_k);
        left += adv;
    }
    return {total, h * t};
}

// ── (1.3.6) THE MARKS, every one MOVING (the player's sheet drawn, not described: "don't just slap a png
// and call it a day"). All are vector paths on the draw list, all driven by the hit's own clock (born_ns,
// never a frame count), all cubic ease-out over their own windows, all scaled with the number's box so
// they ride the pop. `k` below is each mark's own ease 0..1; the pulses run on a steady sine of the age.
// The LAYERING is the blueprint's own: the BODY is the hitzone's word (white a hard part, gold a weak
// one), the LINES are the affinity roll, the OUTLINE the hunter's state, the left ICON the damage's kind,
// the RING the gunner's distance - and they stack without touching: line above, line below, icon left,
// ring outside, brackets outside that.
float ease_out(float k) { k = std::clamp(k, 0.f, 1.f); return 1.f - (1.f - k) * (1.f - k) * (1.f - k); }

// the +crit: a red line DRAWING itself left-to-right over the number, a diamond spark flashing at its
// centre as the line meets the middle (the sheet's 95)
void mark_crit_plus(ImDrawList* dl, float cx, float cy, const RunBox& b, float h, float th, float k, int a) {
    if (b.w < 4) return;
    const float y = cy - b.h * .5f - h * .38f;      // clear of the digit tops
    const float x0 = cx - b.w * .5f, x1 = x0 + b.w * k;  // the line draws itself in, full width
    dl->PathClear();
    dl->PathLineTo(ImVec2(x0, y));
    dl->PathLineTo(ImVec2(x1, y));
    dl->PathStroke(with_a(kSheetRedLine, a), th * .9f, 0);
    // the spark: a small diamond at the centre, flashing in as the line arrives and settling
    const float arrive = std::clamp((k - .45f) / .25f, 0.f, 1.f);
    if (arrive > 0) {
        const float r = h * .22f * (1.f + .35f * (1.f - arrive)) * ease_out(arrive);
        dl->PathClear();
        dl->PathLineTo(ImVec2(cx, y - r));
        dl->PathLineTo(ImVec2(cx + r * .6f, y));
        dl->PathLineTo(ImVec2(cx, y + r));
        dl->PathLineTo(ImVec2(cx - r * .6f, y));
        dl->PathStroke(with_a(kSheetRedLine, (int)(a * .8f)), th * .8f, ImDrawFlags_Closed);
    }
}

// the -crit: a blue line drawing itself in UNDER the number with its centre NOTCHED down (the sheet's 41)
void mark_crit_minus(ImDrawList* dl, float cx, float cy, const RunBox& b, float h, float th, float k, int a) {
    if (b.w < 4) return;
    // (1.3.11) wide as the sheet's 41 ("a wide bracket-line with a center notch" - ours was "a tiny
    // chevron"): the line overhangs the run a third each side, the notch deeper and wider.
    const float y = cy + b.h * .5f + h * .34f;   // under the number
    const float x0 = cx - b.w * .66f;
    const float notch = h * .22f;               // the dip's depth
    const float nw = b.w * .30f;                // the notch's half-width
    const float xe = x0 + b.w * k;              // the line draws itself in, notch and all
    dl->PathClear();
    dl->PathLineTo(ImVec2(x0, y));
    if (xe <= cx - nw) {
        dl->PathLineTo(ImVec2(xe, y));
    } else {
        dl->PathLineTo(ImVec2(cx - nw, y));
        const float over = std::clamp((xe - (cx - nw)) / (nw * 2.f), 0.f, 1.f);
        if (over < .5f) dl->PathLineTo(ImVec2(cx - nw + over * 2.f * nw, y + notch * over * 2.f));
        else {
            dl->PathLineTo(ImVec2(cx, y + notch));
            dl->PathLineTo(ImVec2(cx + (over - .5f) * 2.f * nw, y + notch * (1.f - (over - .5f) * 2.f)));
        }
    }
    dl->PathStroke(with_a(kSheetBlueLine, a), th * .9f, 0);
}

// the zero / the deflection: a grey bar WIPING left-to-right through the number's middle - the sheet's
// own "blocked/deflected cut" (62). Fired today by the game's own booking of a zero (damage nullified);
// the same mark lights for a deflection the day a reader for it exists.
void mark_strike(ImDrawList* dl, float cx, float cy, const RunBox& b, float th, float k, int a) {
    if (b.w < 4) return;
    // (1.3.13) the strike sits UNDER the digits, clear of their waist: 1.3.11 drew it through the middle
    // and the review read "a heavy solid bar colliding with the digits" - on a 20-px number a 2-px grey
    // stroke through the waist mushed the 6 and 2 into one shape. The sheet's own strike is a thin line
    // laid below the number, reading as a label, not a cancellation of the glyphs. th*0.8 keeps it
    // thinner than any digit stroke, and it wipes in from the left as before.
    const float y = cy + b.h * .62f;
    const float x0 = cx - b.w * .5f, x1 = x0 + b.w * k;
    dl->PathClear();
    dl->PathLineTo(ImVec2(x0, y));
    dl->PathLineTo(ImVec2(x1, y));
    dl->PathStroke(with_a(kSheetGrey, a), th * .8f, 0);
}

// the broken part: coral corner brackets SLIDING from the number's centre out to its corners (112)
void mark_broken(ImDrawList* dl, float cx, float cy, const RunBox& b, float h, float th, float k, int a) {
    // (1.3.11) the VLM's verdict: "yours are tiny, tight - the reference brackets are large,
    // thin-cornered, and float well away from the digits". Arms 0.55h, standing off the number
    // by a further 0.18h: the sheet's viewfinder look (its 112).
    const float arm = h * .55f;
    const float gx = b.w * .5f + h * .18f + arm, gy = b.h * .5f + h * .18f + arm;  // corners float clear
    const float e = ease_out(k);
    for (int c = 0; c < 4; ++c) {
        const float sx = c & 1 ? 1.f : -1.f, sy = c & 2 ? 1.f : -1.f;
        const float corner_x = cx + sx * gx, corner_y = cy + sy * gy;
        const float now_x = cx + (corner_x - cx) * e, now_y = cy + (corner_y - cy) * e;
        dl->PathClear();
        dl->PathLineTo(ImVec2(now_x - sx * arm, now_y));
        dl->PathLineTo(ImVec2(now_x, now_y));
        dl->PathLineTo(ImVec2(now_x, now_y - sy * arm));
        dl->PathStroke(with_a(kSheetCoral, a), th, 0);
    }
}

// the Apex / Elder wall: an ice-blue shield OUTLINE left of the number, popping in and BREATHING (34)
void mark_shield(ImDrawList* dl, float left, float cy, const RunBox& b, float h, float th, float k,
                 std::int64_t age_ns, int a) {
    const float e = ease_out(k);
    const float breathe = 1.f + .05f * std::sin(std::fmod(age_ns / 1e9, .6) / .6 * 6.2832f);
    // (1.3.11) the sheet's 34 shield is a real icon, not a speck: 0.68h tall, clear of the run
    const float s = h * .68f * e * breathe;
    const float x = left - h * .72f, y = cy;
    dl->PathClear();
    dl->PathLineTo(ImVec2(x - s * .5f, y - s * .55f));
    dl->PathLineTo(ImVec2(x + s * .5f, y - s * .55f));
    dl->PathLineTo(ImVec2(x + s * .5f, y + s * .2f));
    dl->PathLineTo(ImVec2(x, y + s * .6f));
    dl->PathLineTo(ImVec2(x - s * .5f, y + s * .2f));
    dl->PathStroke(with_a(kSheetIce, a), th * .9f, ImDrawFlags_Closed);
    dl->PathClear();  // the shield's own inner line, the wall it is
    dl->PathLineTo(ImVec2(x - s * .28f, y - s * .34f));
    dl->PathLineTo(ImVec2(x + s * .28f, y - s * .34f));
    dl->PathLineTo(ImVec2(x + s * .28f, y + s * .12f));
    dl->PathLineTo(ImVec2(x, y + s * .38f));
    dl->PathLineTo(ImVec2(x - s * .28f, y + s * .12f));
    dl->PathStroke(with_a(kSheetIce, (int)(a * .7f)), th * .8f, ImDrawFlags_Closed);
}

// fixed damage: an amber SHELL BURST left of the number, rays flying out and settling (50) - the mark for
// damage that ignores hitzones (shells, Wyvern's Fire, bombs, phials), the sheet's own starburst
void mark_burst(ImDrawList* dl, float left, float cy, const RunBox& b, float h, float th, float k, int a) {
    // (1.3.11) the sheet's own 50, by the VLM's final read: "a small starburst with a bullet glyph
    // inside, hugging the number's left edge" - not a big asterisk. A tiny capsule (the shell),
    // SHORT rays fanned around its tip: compact, tight to the digits.
    const float e = ease_out(k);
    const float x = left - h * .50f;                       // hugging the number's edge now
    const float settle = 1.f - .45f * std::max(0.f, 1.f - k * 2.f);
    // the bullet: a small capsule, its tip up-left, flying INTO the number
    dl->PathClear();
    dl->PathLineTo(ImVec2(x, cy - h * .13f));
    dl->PathLineTo(ImVec2(x + h * .07f, cy - h * .04f));
    dl->PathLineTo(ImVec2(x + h * .07f, cy + h * .06f));
    dl->PathLineTo(ImVec2(x, cy + h * .13f));
    dl->PathLineTo(ImVec2(x - h * .07f, cy + h * .06f));
    dl->PathLineTo(ImVec2(x - h * .07f, cy - h * .04f));
    dl->PathStroke(with_a(kSheetOrange, a), th, ImDrawFlags_Closed);
    // the flash: six SHORT rays fanned around the capsule's tip, settling as it rests
    for (int i = 0; i < 6; ++i) {
        const float ang = -1.9f + i * (2.4f / 5.f);       // fanned around the up-left tip
        const float r0 = h * .09f, r1 = h * (.16f + .12f * e) * settle + h * .06f;
        dl->PathClear();
        dl->PathLineTo(ImVec2(x + std::cos(ang) * r0, cy + std::sin(ang) * r0 - h * .02f));
        dl->PathLineTo(ImVec2(x + std::cos(ang) * r1, cy + std::sin(ang) * r1 - h * .02f));
        dl->PathStroke(with_a(kSheetOrange, (int)(a * (.55f + .45f * settle))), th * .8f, 0);
    }
}

// the Wystone: purple ARCS hugging the number's sides, glowing softly in and out (90)
void mark_arcs(ImDrawList* dl, float cx, float cy, const RunBox& b, float h, float th, float k,
               std::int64_t age_ns, int a) {
    const float e = ease_out(k);
    const float glow = .6f + .4f * std::sin(std::fmod(age_ns / 1e9, .8) / .8 * 6.2832f);
    const float r = b.h * 1.4f * (.9f + .1f * e);
    for (int side = 0; side < 2; ++side) {
        const float sx = side == 0 ? -1.f : 1.f;
        const float x = cx + sx * (b.w * .5f + r * .22f);
        const int seg = 12;
        // (1.3.11) the sheet's 90 arcs GLOW ("tall curved parenthesis with a soft outer bloom - glow,
        // not just colour" - the VLM). The bloom: the path built, one wide 30 %-alpha stroke; then the
        // path BUILT AGAIN for the core. (Two PathStroke calls on one shared path drew only the first
        // stroke - the core never showed in the renders; rebuilding per stroke is the sure way, and the
        // pixels confirmed the fix.)
        for (int layer = 0; layer < 2; ++layer) {
            dl->PathClear();
            for (int i = 0; i <= seg; ++i) {
                const float ang = -1.20f + 2.40f * i / seg;
                const float px = x - sx * (1.f - std::cos(ang)) * r * .35f;  // (1.3.11 flipped: parens HUG the digits, bow inward)
                const float py = cy + std::sin(ang) * r * .55f;
                dl->PathLineTo(ImVec2(px, py));
            }
            if (layer == 0)
                dl->PathStroke(with_a(kSheetPurple, (int)(a * glow * .30f)), th * 4.f, 0);
            else
                dl->PathStroke(with_a(kSheetPurple, (int)(a * glow)), th * 1.05f, 0);
        }
    }
}

// the aerial hit: a cyan double chevron left of the number, DROPPING in with a bounce (45)
void mark_chevron(ImDrawList* dl, float left, float cy, const RunBox& b, float h, float th, float k, int a) {
    const float e = ease_out(k);
    const float drop = (1.f - e) * -h * 1.1f;            // starts above, falls to its place
    const float bounce = k > .8f ? std::sin((k - .8f) / .2f * 3.1416f) * h * .08f : 0.f;
    const float x = left - h * .5f;
    const float s = h * .34f;
    for (int i = 0; i < 2; ++i) {
        const float y = cy - s * .7f + i * s * 1.1f + drop + bounce;
        dl->PathClear();
        dl->PathLineTo(ImVec2(x - s * .5f, y - s * .4f));
        dl->PathLineTo(ImVec2(x, y));
        dl->PathLineTo(ImVec2(x + s * .5f, y - s * .4f));
        dl->PathStroke(with_a(kSheetChevron, a), th * .85f, 0);
    }
}

// the gunner's critical distance: a gold RING locking onto the number, shrinking from wide to hug it,
// its four ticks fading in at the cardinals (105)
void mark_ring(ImDrawList* dl, float cx, float cy, const RunBox& b, float h, float th, float k, int a) {
    const float e = ease_out(k);
    // (1.3.11) the VLM: "reference ring is larger, thinner, with tick marks crossing the ring at 4
    // points, digits smaller inside" - ours was "decent but small". 1.45x the run's diagonal, thin,
    // ticks CROSSING (a stroke each side of the ring, not a stub outward).
    // (1.3.13) the crowding fixed: the ring reads as its OWN layer around the number - 1.62x the
    // diagonal (the review: "digits small inside it, ticks crowd the glyphs"), the stroke a true
    // hairline at th*0.6, the ticks crossing at the CARDINALS only and standing off the box by a
    // quarter-tick so no tick root ever touches a digit's edge at game size.
    const float r0 = std::sqrt(b.w * b.w + b.h * b.h) * .81f + h * .38f;
    const float r = r0 * (1.f + (1.f - e) * .8f);
    dl->AddCircle(ImVec2(cx, cy), r, with_a(kSheetRing, a), 40, th * .6f);
    const float tick = r * .18f;
    for (int i = 0; i < 4; ++i) {
        const float ang = i * 6.2832f / 4.f;
        dl->PathClear();
        dl->PathLineTo(ImVec2(cx + std::cos(ang) * (r - tick), cy + std::sin(ang) * (r - tick)));
        dl->PathLineTo(ImVec2(cx + std::cos(ang) * (r + tick * e), cy + std::sin(ang) * (r + tick * e)));
        dl->PathStroke(with_a(kSheetRing, (int)(a * e)), th * .9f, 0);
    }
}

// the state MARKS' bits (hunt_aids.h Number::flags): no reader sets any yet - the day one is read, its
// reader sets its bit and the mark lights; the wiring is here and honest about it
enum MarkFlags : std::uint8_t {
    kFlagBroken = 1,    // the coral brackets (a broken part taking boosted damage)
    kFlagApex = 2,      // the ice-blue shield (an Apex hardened zone / an Elder's barrier)
    kFlagBlight = 4,    // the cyan double outline (Dragonblight: element and status nullified)
    kFlagWystone = 8,   // the purple arcs (a Wystone suppressing Frenzy/Apex)
    kFlagAerial = 16,     // the cyan chevron (an aerial hit building mount status)
    kFlagRangedCrit = 32,  // the gold ring (a shot inside critical distance)
    kFlagDeflect = 64,   // the grey strikethrough + recoil (a weapon bounce/deflection)
};

// (1.3.4) the old solid-font path for the CLASSIC styles, unchanged: its own sizes, its own colours, its
// own outline ring - only mh4sd moved to the wireframe digits
void classic_number(ImDrawList* dl, ImFont* font, const HuntNumberDrawn& d, float left, float top_y,
                    float text_size, int a, const Style& look) {
    const float o = std::max(1.f, d.size * (look.style == kStyleOutlined ? .13f
                                                  : look.style == kStyleCompact ? .06f : .11f));
    static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    char text[16];
    std::snprintf(text, sizeof text, "%d", d.value);
    for (int k = 0; k < 8; ++k)
        dl->AddText(font, d.size, ImVec2(left + DX[k] * o, top_y + DY[k] * o), IM_COL32(0, 0, 0, a * 3 / 4), text);
    dl->AddText(font, d.size, ImVec2(left, top_y), look.colour | IM_COL32(0, 0, 0, a), text);
}

}  // namespace

std::vector<HuntNumberDrawn> hunt_numbers_layout(const SDL_FRect& top, std::int64_t now_ns, float text_height, int style) {
    // (1.3.12) reused across frames: the draw runs on one thread, the capacity survives
    static std::vector<HuntNumberDrawn> out;
    out.clear();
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
    // (1.3.12) the buffer is owned here and reused: no allocation on a steady frame
    static std::vector<Port::HuntAids::Number> all;
    Port::HuntAids::NumbersInto(all);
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
        d.x = top.x + n.x * top.w + jitter;
        d.y = top.y + n.y * top.h - rise;
        d.size = size;
        if ((style == kStyleOutlined || style == kStyleBurst) && now_ns - since < kJumpNs) d.size = big;
        // (1.3.7) mh4sd: the hit's own damage scale (hunt_aids.cpp's 0.9-1.9, absolute, the same ladder
        // for every monster - the one 1.3.6 dropped, so every number came one size: "all of the
        // numbers are fixed size"). Applied to the BASE height, not the pop: the pop still plays on
        // the settled size.
        if (style == kStyleMh4sd) d.size = std::max(10.f, std::floor(size * n.scale + .5f));
        // (1.3.4) the pop, the spec's keyframes on a cubic ease-out: normal 0.70->1.12->1.0, a crit
        // 0.65->1.25->1.05->1.0, a weak point 0.75->1.12->1.0, a zero 0.85->0.95 resting small, no bounce
        d.pop = style == kStyleMh4sd
                    ? swell_at(kMh4sdPops[n.crit > 0 ? 1 : zero ? 3
                                             : n.kind == Port::HuntAids::kHitWeak ? 2 : 4],
                               since, now_ns)
                    : 1.f;
        // (1.3.7) the stack teleport is GONE: 1.3.6 moved a number up to four digit-cells UP the
        // instant it was born, so a hit's number appeared far from where the hit landed ("the numbers
        // are mismatched" - they were: mismatched to the monster's place). The number now stays at
        // its own hit; runs of hits on one spot spread by their id instead (the jitter the classic
        // styles always had, and mh4sd wrongly shared in 1.3.6 by zeroing it).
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
        d.sharpness = n.sharpness;
        d.crit = n.crit;
        d.flags = n.flags;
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

    // (1.3.6) mh4sd draws NO font at all: hairline WIREFRAME digits (the sheet's own look) - the values
    // the game's own booking, never recomputed. The classic styles keep the solid menu font, their own
    // sizes and colours. The pop is a scale on the run's geometry (one settled size all its life, never a
    // re-baked size per frame); the marks below are the blueprint's layers, and every one MOVES.
    const bool wire = look.style == kStyleMh4sd;
    ImFont* font = ui_number_font() != nullptr ? ui_number_font() : ImGui::GetFont();
    for (const HuntNumberDrawn& d : numbers) {
        char text[16];
        std::snprintf(text, sizeof text, "%d", d.value);
        const int len = (int)std::strlen(text);
        const int a = (int)(255 * std::clamp(d.alpha, 0.f, 1.f));
        if (a <= 0) continue;
        if (!wire) {  // the classic styles, unchanged
            const float text_size = std::max(8.f, std::floor(d.size + .5f));
            const ImVec2 ts = font->CalcTextSizeA(text_size, 1e9f, 0.f, text, text + len);
            const float left = std::floor(d.x - ts.x * .5f), top_y = std::floor(d.y - text_size * .5f);
            classic_number(dl, font, d, left, top_y, text_size, a, look);
            if (look.style == kStyleBurst && d.hits > 1) {  // how many hits the run holds
                char k[16];
                std::snprintf(k, sizeof k, "x%d", d.hits);
                const float ks = std::max(8.f, std::floor(d.size * .42f + .5f)), ko = std::max(1.f, ks * .08f);
                const ImVec2 kat(left + ts.x + ks * .25f, top_y + text_size - ks * 1.05f);
                static const float DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
                for (int j = 0; j < 8; ++j)
                    dl->AddText(font, ks, ImVec2(kat.x + DX[j] * ko, kat.y + DY[j] * ko), IM_COL32(0, 0, 0, a * 3 / 4), k);
                dl->AddText(font, ks, kat, IM_COL32(244, 232, 200, a), k);
            }
            continue;
        }
        // ── mh4sd, the wireframe look ──
        const float h = std::max(10.f, std::floor(d.size + .5f));  // the digit cell height, whole pixels
        // (1.3.12) the hairline at GAME scale: the sheet's 1/24 ratio is drawn on 157-px digits and
        // cannot survive on 16-26-px ones (h/26 of 20 px is 0.77 px - sub-pixel mush, the first
        // 1.3.11 cut's own ghost, 46 % of the ink gone). At game size the FLOOR carries: 1.8 px at
        // the 16-20-px digits, 2.8 px at a crit's 38-px - thin as the window allows, never a ghost,
        // and half of 1.3.10's fat 2.0-3.4.
        // (1.3.13) the floor up one step: the VLM at 3x zoom read the 1.8-px floor as "beaded,
        // dotted strokes" - AA at 1.8 px breaks a hairline into beads on diagonal runs. 2.1 px
        // carries a continuous line at the smallest game digits (16-20 px) and stays thin; the
        // ceiling 3.0 lets a big crit's stroke fill out. Half of 1.3.10's fat stroke, still.
        const float th = std::clamp(h * .058f, 2.1f, 3.0f);       // the hairline, continuous at game scale
        const float mark_t = std::clamp(d.pop, .7f, 1.35f);
        // the body's colour by what the hit was (the booking's kinds), the blueprint's layering rule:
        // the BODY is the hitzone's word - gold a weak part, coral a broken part, ice-blue an Apex wall,
        // white a hard one, amber the fixed shell, grey a zero, and the game's own step its own blue
        const bool zero = d.value == 0;
        // (1.3.13) THE SHARPNESS UNDERGLOW: a thin second ring under the digits in the blade's
        // colour - red dull to purple sharp (the 4U gauge's own order) - the player's spec "small
        // or big depending on the damage AND the sharpness" made visible, not just felt in the
        // size. It is THINNER than the body (th*1.5) and only when the tier is known: the digits
        // stay the sheet's pure hairlines; the underglow is the blade, never a "texture".
        static const ImU32 kSharpCols[7] = {IM_COL32(255, 82, 82, 0), IM_COL32(255, 138, 66, 0),
                                            IM_COL32(255, 214, 90, 0), IM_COL32(132, 220, 96, 0),
                                            IM_COL32(96, 168, 255, 0), IM_COL32(235, 235, 245, 0),
                                            IM_COL32(196, 150, 255, 0)};
        const ImU32 body = zero || (d.flags & kFlagDeflect) ? kSheetGrey
                        : d.flags & kFlagBroken ? kSheetCoral
                        : d.flags & kFlagApex ? kSheetIce
                        : d.kind == Port::HuntAids::kHitWeak ? kSheetGold
                        : d.kind == Port::HuntAids::kHitFixed ? kSheetOrange
                        : d.kind == Port::HuntAids::kHitStatus ? kSheetProc
                        : d.kind == Port::HuntAids::kHitHard ? kSheetHard
                                                              : kSheetWhite;
        // the flags' marks (hunt_aids.h: no reader sets a bit yet - the marks light the day one is)
        const bool blight = d.flags & kFlagBlight;
        const float breathe = 1.f + .06f * std::sin(std::fmod((now - d.born_ns) / 1e9, .7) / .7 * 6.2832f);
        ImU32 under = blight ? with_a(kSheetCyan, a) : 0u;
        float under_k = blight ? .8f + .35f * (breathe - 1.f) : 1.f;
        if (!blight && d.sharpness < 7) under = with_a(kSharpCols[d.sharpness], a * 3 / 8), under_k = 1.13f;
        const RunBox box = wire_run(dl, text, len, d.x, d.y, h, th, with_a(body, a), mark_t, under, under_k);
        // each mark's own draw window (they open after the number's own pop, then hold till the fade)
        const double age_s = (double)(now - d.born_ns) / 1e9;
        const float line_k = (float)std::clamp(age_s / .22, 0.0, 1.0);   // lines/icons open over 220 ms
        const float mark_k = (float)std::clamp((age_s - .04) / .30, 0.0, 1.0);  // big marks over 300 ms
        // the affinity LINES: the body colour untouched, the line carries the roll (the blueprint's rule)
        if (d.crit > 0) mark_crit_plus(dl, d.x, d.y, box, h, th, line_k, a);
        else if (d.crit < 0) mark_crit_minus(dl, d.x, d.y, box, h, th, line_k, a);
        // the zero's strike-through AND a deflection's: the sheet's "blocked/deflected cut", wiping in
        if (zero || (d.flags & kFlagDeflect)) mark_strike(dl, d.x, d.y, box, th, (float)std::clamp(age_s / .22, 0.0, 1.0), a);
        // the flags' marks: brackets, shield, burst, arcs, chevron, ring
        if (d.flags & kFlagBroken) mark_broken(dl, d.x, d.y, box, h, th, mark_k, a);
        if (d.flags & kFlagApex) mark_shield(dl, d.x - box.w * .5f, d.y, box, h, th, mark_k, now - d.born_ns, a);
        if (d.kind == Port::HuntAids::kHitFixed && !zero) mark_burst(dl, d.x - box.w * .5f, d.y, box, h, th, mark_k, a);
        if (d.flags & kFlagWystone) mark_arcs(dl, d.x, d.y, box, h, th, mark_k, now - d.born_ns, a);
        if (d.flags & kFlagAerial) mark_chevron(dl, d.x - box.w * .5f, d.y, box, h, th, mark_k, a);
        if (d.flags & kFlagRangedCrit) mark_ring(dl, d.x, d.y, box, h, th, mark_k, a);
    }
    dl->PopClipRect();
}


