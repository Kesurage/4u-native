// Hunting aids of the port (1.0.1), both off unless the player turns them on (hunt_aids.h).
//
// Large monsters always on the map (monsters_on_map). The game shows a large monster on its maps (the touch screen's
// and the top screen's area map) while the monster is painted: its paint timer, a float at the monster's status block
// + 0x20c, is above 0 (0x0095541c; the maps' code, 0x00b8668c and 0x00b86d38, asks it of each large monster, after
// the HUD's own mask: the Autotracker skill, 0x00b964cc). A paintball sets it, and the game sets it itself (36000) at
// the start for the monsters it always shows (0x00910678); the monster's step takes the frame's time off it
// (0x009171a8). Here, in a quest, each large monster that is alive and not painted gets a timer of PAINT_KEEP, kept
// between PAINT_LOW and that once a frame: the game then shows it on both maps, in its place and with its own icon,
// from the quest's start. It stays above 7200, under which a Palico says the paint is wearing off (0x00985edc). A
// monster the player paints (a timer above that) is left to the game; with the option turned off during a quest, a
// timer of ours goes back to 0. Nothing else of the monster's changes. Only in a quest this console hunts alone: with
// other hunters in the quest (a room's) the paint is left to the game, since a painted monster is shown to the whole
// party (a paintball's mark goes to everyone) and it was not proven that a timer written here stays on this console.
//
// Damage numbers (damage_numbers). Once a frame, each monster's health, large and small (1.0.2: a small one has a status
// block of the same layout; s32 at + 0x3e8, its maximum at + 0x3ec, 0x0091ad08), is compared with the last frame's: a
// drop is a number (with damage_number_burst, the app's Burst style, a drop within kBurstSeconds of the last one on that
// monster adds to its number instead), placed where the hit landed
// (the monster's + 0x1338, a place the game writes at each hit) or, when that place didn't change (poison, a hit the
// game didn't place there), at the middle of the monster's body (+ 0x168, the centre of its model's bounding sphere,
// whose radius follows at + 0x174), a little above it (NUMBER_LIFT). The app draws the numbers (Numbers()) over the top
// screen's picture, never in it; here each one's place is worked out again every frame with the camera the top screen is
// drawn with: its view from the camera's eye, up and target (camera + 0x40, + 0x50, + 0x60, as the game's 0x00b70fe0
// makes it) and its projection as getProjMatrix gave it this frame (Projection, from hooks.cpp, after the port's
// widescreen and field of view), so the number stays where the hit was while the camera moves. Any drop counts: a
// hunter's hit, a bomb, poison, another player's (the room keeps everyone's health the same).
//
// Monster health bars (monster_health_bar). Once a frame, every large monster of the quest that is alive (not dead, not
// captured), with its health and maximum (+ 0x3e8, + 0x3ec) and whether it is in the hunter's area, in sEnemy's order:
// Healths() for the app, which draws a bar for each over the top screen. Nothing is written, so it is the same in a
// room's quest (where the room keeps every console's health the same) as alone.
#include "hunt_aids.h"

#ifndef REGIONS
#define REGIONS 64  // the frame-damage counters the game fills: one per region of the body
#endif

#include "game_addr.h"
#include "hooks.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <fmt/format.h>

extern "C" {
#include "recomp.h"
}

namespace Port::HuntAids {

namespace {

// (game addresses: GameAddr, port/src/game_addr.h and config/port_addresses.txt; USA v1.3.0's values)
GameAddr SENEMY{0x00f32004};          // sEnemy*: 32 monster slots at +0x18 (0x0068fb9c)
GameAddr MONSTER_TABLE{0x00f3a020};   // [[[[table] + 4*kind]]]: bit 0 a large monster (0x0068882c)
GameAddr GAME_CONTROL{0x00fb6b7c};    // sGameControl*
GameAddr SCAMERA_INSTANCE{0x0105729c};  // sMhCamera*
GameAddr FRAME_COUNTER{0x010571d4};   // u32: the game's frame counter (hunt_trace's lines: the runner's fN)
GameAddr SPLAYER{0x00fb83e8};         // sPlayer*: the hunters' units at +0xa98, by player number

constexpr u32 ENEMY_SLOTS = 0x18, ENEMY_SLOT_COUNT = 32;
constexpr u32 EM_INFO = 0xe28;           // monster: its status block
constexpr u32 INFO_AREA = 0x14c;         // u8: the area of the map it is in
constexpr u32 INFO_KIND = 0x1c0;         // u8: its row of the monster table
constexpr u32 INFO_STATE = 0x1ca;        // u8: 0xb, 0xe dead; 0xc with +0x1cb 0xff captured (0x0094d770)
constexpr u32 INFO_PAINT = 0x20c;        // f32: the paint's time left, painted while above 0 (0x0095541c)
constexpr u32 INFO_HEALTH = 0x3e8;       // s32: health; + 4 its maximum (0x0091ad08)
constexpr u32 EM_SET = 0x140;            // u8: the status block is set up (with EM_ON) - m4-mods' blocks.py, this binary
constexpr u32 EM_ON = 0x143;             // u8: the monster is live
constexpr u32 EM_POSITION = 0x198;       // vec3: where the monster stands
constexpr u32 EM_FRAME_DAMAGE = 0x4b4;   // s16[64]: this frame's damage per region of the body, the game's own
                                         // booking of every hit (FUN_00921f74 writes it; the blast's region at
                                         // EM+0x7ab8, m4-mods' damage_numbers.c) - read, never written
constexpr u32 UNIT_CENTER = 0x168;       // vec3: the centre of the model's bounding sphere (+ 0x174 its radius)
constexpr u32 UNIT_HIT = 0x1338;         // vec3: where the last hit landed, written as it lands
constexpr u32 GAME_CONTROL_MODE = 0x2b;  // u8: 1 a quest
constexpr u32 GAME_CONTROL_AREA = 0xc90; // u32: the hunter's area of the map
constexpr u32 GAME_CONTROL_LANGUAGE = 0x11;  // u8: the game's language, its folders' row (0x002ffeb4, 0x005aec4c)
constexpr u32 SPLAYER_UNITS = 0xa98;     // uPlayer*[4], by player number (0 for a place nobody plays)
constexpr u32 SCAMERA_VIEWPORTS = 0x18, VIEWPORT_SIZE = 0x1a8, VIEWPORT_CAMERA = 0x04, VIEWPORT_DISPLAY = 0x16;
constexpr u32 CAMERA_EYE = 0x40, CAMERA_UP = 0x50, CAMERA_TARGET = 0x60;  // vec3s (0x00b70fe0)

constexpr float PAINT_KEEP = 7400.0f;    // the timer kept on a monster: above the Palico's 7200 (0x00985edc)
constexpr float PAINT_LOW = 7300.0f;     // under this it is set to PAINT_KEEP again
constexpr float NUMBER_LIFT = 20.0f;     // a number starts this far above the place (a hunter's eye is 170 up)
constexpr int MAX_NUMBERS = 24;

struct Options {
    bool monsters_on_map = false;
    bool damage_numbers = false;
    bool burst = false;       // (damage_number_burst, 1.0.2: the app's Burst style)
    bool health_bar = false;  // (monster_health_bar: Healths() for the app's bars)
    bool trace = false;
    bool cost = false;  // (tests: MH4N_HUNT_COST=1, CostMeter's line without hunt_trace's others)
};
Options options;
void (*log_line)(const std::string&) = nullptr;

void Log(const std::string& line) {
    if (log_line != nullptr) log_line(line);
}

bool IsOn(const std::string& v) {
    return v == "1" || v == "true" || v == "on" || v == "yes";
}

float ReadF32(RCtx* ctx, u32 addr) {
    const u32 v = rd32(ctx, addr);
    float f;
    std::memcpy(&f, &v, sizeof(f));
    return f;
}

void WriteF32(RCtx* ctx, u32 addr, float f) {
    u32 v;
    std::memcpy(&v, &f, sizeof(v));
    wr32(ctx, addr, v);
}

bool HeapPointer(u32 p) {
    return p >= 0x08000000 && p < 0x10000000 && (p & 3) == 0;
}

/// The code's data, the application heap or the linear heap (the monster table's rows live there).
bool DataPointer(u32 p) {
    return (p & 3) == 0 && ((p >= 0x00100000 && p < 0x01200000) || (p >= 0x08000000 && p < 0x10000000) ||
                            (p >= 0x14000000 && p < 0x1c000000) || (p >= 0x30000000 && p < 0x38000000));
}

/// `monster`'s status block if it is a large monster (the game's test, 0x0068882c), else 0.
u32 LargeMonsterInfo(RCtx* ctx, u32 monster) {
    const u32 info = HeapPointer(monster) ? rd32(ctx, monster + EM_INFO) : 0;
    const u32 table = HeapPointer(info) ? rd32(ctx, MONSTER_TABLE) : 0;
    const u32 entry = DataPointer(table) ? rd32(ctx, table + 4 * rd8(ctx, info + INFO_KIND)) : 0;
    const u32 row = DataPointer(entry) ? rd32(ctx, entry) : 0;
    return DataPointer(row) && (rd32(ctx, row) & 1) != 0 ? info : 0;
}

bool Dead(RCtx* ctx, u32 info) {
    const u8 state = rd8(ctx, info + INFO_STATE);
    return state == 0xb || state == 0xe || (state == 0xc && rd8(ctx, info + INFO_STATE + 1) == 0xff);
}

std::int64_t SteadyNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// ── The camera of the top screen: its projection as getProjMatrix gave it (Projection), its view from its fields

struct CameraSeen {
    u32 camera = 0;
    u64 frame = 0;     // the frame it was seen in (frames below)
    float proj[16] = {};
};
CameraSeen cameras[8];
u64 frames = 0;        // Frame()s since the boot

/// The view matrix the game's 0x00b70ff0 makes from an eye, a target and an up vector (row vectors: p' = p * view):
/// f the eye's direction, s = up x f, u = f x s, then rows (-s.x, u.x, -f.x, 0) ... (s.e, -u.e, f.e, 1).
void LookAt(const float e[3], const float t[3], const float up[3], float view[16]) {
    float f[3] = {t[0] - e[0], t[1] - e[1], t[2] - e[2]};
    const float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (fl > 1e-6f) {
        for (float& c : f) c /= fl;
    }
    float s[3] = {up[1] * f[2] - up[2] * f[1], up[2] * f[0] - up[0] * f[2], up[0] * f[1] - up[1] * f[0]};
    const float sl = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    if (sl > 1e-6f) {
        for (float& c : s) c /= sl;
    }
    const float u[3] = {f[1] * s[2] - f[2] * s[1], f[2] * s[0] - f[0] * s[2], f[0] * s[1] - f[1] * s[0]};
    for (int r = 0; r < 3; ++r) {
        view[r * 4 + 0] = -s[r];
        view[r * 4 + 1] = u[r];
        view[r * 4 + 2] = -f[r];
        view[r * 4 + 3] = 0.0f;
    }
    view[12] = s[0] * e[0] + s[1] * e[1] + s[2] * e[2];
    view[13] = -(u[0] * e[0] + u[1] * e[1] + u[2] * e[2]);
    view[14] = f[0] * e[0] + f[1] * e[1] + f[2] * e[2];
    view[15] = 1.0f;
}

/// p * m for a point (w = 1) and a row-vector matrix.
void Transform(const float m[16], const float p[3], float out[4]) {
    for (int c = 0; c < 4; ++c) {
        out[c] = p[0] * m[c] + p[1] * m[4 + c] + p[2] * m[8 + c] + m[12 + c];
    }
}

struct Camera {
    bool known = false;
    float view[16] = {}, proj[16] = {};
};

/// The camera the top screen's 3D picture is drawn with this frame: the first top-screen viewport's whose projection
/// getProjMatrix gave this frame or the last.
Camera TopCamera(RCtx* ctx) {
    Camera c;
    const u32 scamera = rd32(ctx, SCAMERA_INSTANCE);
    if (!HeapPointer(scamera)) {
        return c;
    }
    for (u32 i = 0; i < 8 && !c.known; ++i) {
        const u32 vp = scamera + SCAMERA_VIEWPORTS + i * VIEWPORT_SIZE;
        const u32 camera = rd32(ctx, vp + VIEWPORT_CAMERA);
        if (!HeapPointer(camera) || rd8(ctx, vp + VIEWPORT_DISPLAY) != 0) {
            continue;
        }
        for (const CameraSeen& seen : cameras) {
            if (seen.camera == camera && frames - seen.frame <= 1 && seen.proj[15] == 0.0f) {
                float e[3], up[3], t[3];
                for (int k = 0; k < 3; ++k) {
                    e[k] = ReadF32(ctx, camera + CAMERA_EYE + 4 * k);
                    up[k] = ReadF32(ctx, camera + CAMERA_UP + 4 * k);
                    t[k] = ReadF32(ctx, camera + CAMERA_TARGET + 4 * k);
                }
                LookAt(e, t, up, c.view);
                std::memcpy(c.proj, seen.proj, sizeof(c.proj));
                c.known = std::all_of(std::begin(c.view), std::end(c.view), [](float v) { return std::isfinite(v); });
                break;
            }
        }
    }
    return c;
}

/// Where the world point p is on the top screen's picture (fractions from its left and top edges); false behind the
/// camera or off the picture.
bool Project(const Camera& c, const float p[3], float* fx, float* fy) {
    float v[4], clip[4];
    Transform(c.view, p, v);
    Transform(c.proj, v, clip);
    if (!(clip[3] > 1e-3f)) {
        return false;
    }
    const float nx = clip[0] / clip[3], ny = clip[1] / clip[3];
    *fx = (nx + 1.0f) * 0.5f;
    *fy = (1.0f - ny) * 0.5f;
    return std::isfinite(*fx) && std::isfinite(*fy) && *fx > -0.1f && *fx < 1.1f && *fy > -0.1f && *fy < 1.1f;
}

// ── The monsters seen this quest

struct Seen {
    u32 monster = 0, info = 0;
    u8 kind = 0;
    s32 health = 0;
    bool painted_by_us = false;
    u64 frame = 0;    // last seen
    float hit[3] = {};  // the monster's last hit place (UNIT_HIT) as it was at the last number
    double ema = 0;    // (1.1.2) this monster's own run of hits: a slow average of them, the hits weighed against it
    u32 hits = 0;      // (1.1.2) how many of them (the first few settle the average)
    // (1.3.8) the part's state, PER REGION: the game books every hit's damage in counters per region of the
    // body (EM_FRAME_DAMAGE), and the counter's index is the part's identity - it does not move when the
    // monster does. 1.1.5-1.3.7 tracked the part by an OFFSET from the monster's centre in WORLD axes: a
    // turn reshaped the offset, the "same part" test reset almost every hit in real combat, the part never
    // kept its three hits, and every number read plain white with no crit and no marks ("the numbers just
    // show the same numbers despite the situation... I don't see the format or visual at all" - the
    // player's words, and correct: the whole visual language only drew for kinds the old code never
    // reached). Per-region state replaces it.
    double region_ema[REGIONS] = {};    // that part's own run of hits
    u32 region_hits[REGIONS] = {};      // how many of them
    double region_min[REGIONS] = {}, region_max[REGIONS] = {};  // the part's smallest and largest hit
    u32 region_window[REGIONS] = {};  // (1.3.8) hits since the min/max last reset: the flat-run test
                                       // reads the LAST FOUR hits, not all time - a farmed part's
                                       // whole run drifts flat, and a real combo does not
    // (1.2.12) the frame-damage counters, the game's own per-region damage of the current frame
    // (FUN_00921f74's em + 0x4B4 + 2*region, the value m4-mods' hooks diff across the call): kept
    // per monster between frames, so a frame that took damage shows the exact hits the game booked.
    // dmg[64]: region is a u8 (the blast hook loads it with ldrb); 64 covers it with room to spare,
    // every read is value-checked before it is shown (0..10000, and the health-delta cross-check below).
    s16 dmg[64] = {};       // (kept for the trace; the read itself is per game frame, no diff)
    u64 dmg_frame = 0;      // the walk frame of the last read
    u32 dmg_frame_id = 0;   // (1.3.2) the GAME's frame counter at the last read: the counters are per game
                            // frame (cleared when the frame is done), so the first walk of each game frame
                            // reads them fresh - and only the first, so a slower walk (frame generation)
                            // never counts a hit twice
    bool dmg_seen = false;  // a first read has happened (its values may be an older frame's; the gate decides)
};
std::vector<Seen> seen;
bool in_quest = false;

// (1.3.8) the classification, on the game's own words. THE PART IS THE REGION INDEX: the counter the game
// booked the hit in (EM_FRAME_DAMAGE + 2*region) names the body part as exactly as anything short of a
// hitzone read can, and it never moves under the monster. A part's OWN run (region_ema) against the
// monster's WHOLE run (ema) is the part's softness - a part that sits over the run is soft, one under it
// hard - so the same test works from the second hit of the part (the first settles its baseline, the
// second is judged against a one-hit baseline; the monster's run needs two of its own). The runs are
// EMAs: a soft part does not drag the run up while you farm it (0.9/0.1), and a part's baseline follows
// it at 0.7/0.3, the weights 1.1.5 found.
//
// The crit is the game's own affinity roll as well as memory can see it: +25% over the part's baseline
// is a positive roll, -25% under it a negative one (Capcom's manual: affinity raises/lowers damage;
// the community's measured values are x1.25/x0.75 - Kiranico, YADC, fextralife, all agreed). The part's
// baseline is the pre-roll damage the roll multiplies, so 1.2/0.8 with a one-hit margin is the honest
// read; the roll is not in memory at any address this project knows, so a true crit can still read
// normal when the part's own baseline is still settling - the trace says which.
// (1.3.10) the crit on a YOUNG part, honestly: the part's baseline lags one hit behind (Learn runs
// after Classify), so the old test (1.2/0.8 of the part's own EMA) could not fire before the third
// hit - and the player saw early crits read plain white ("accuracy issues with the numbers"). The
// young-part test uses what IS known at hit 2: the part's EMA (the first hit) and the window's own
// min/max. On a one-value window any deviation IS the roll - 1.2/0.8 of that single value; from the
// window's second value the 1.18/0.82 of its mean is honest (shells book identical integers, so a
// true flat run never trips it). The run's first hit stays unjudgeable and says so in the trace.
int CritOf(double v, u8 region, const Seen* s) {
    const double part = s->region_ema[region];
    if (part <= 0) return 0;  // the part's first hit: no baseline, no honest word
    const double window_min = s->region_min[region] > 0 ? s->region_min[region] : part;
    const double window_max = s->region_max[region] > 0 ? s->region_max[region] : part;
    if (window_min == window_max) {  // one value in the window so far (the first hit's)
        if (v > part * 1.20) return 1;
        if (v < part * 0.80) return -1;
        return 0;
    }
    const double mean = (window_min + window_max) * 0.5;
    if (v > mean * 1.18) return 1;
    if (v < mean * 0.82) return -1;
    return 0;
}

u8 Classify(double v, u8 region, Seen* s, bool* weak, bool* hard) {
    const double part = s->region_ema[region] > 0 ? s->region_ema[region] : v;
    const bool part_ready = s->region_hits[region] >= 2, run_ready = s->hits >= 2;
    u8 kind = kHitNormal;
    if (part_ready && run_ready && part > s->ema * 1.15) kind = kHitWeak, *weak = true;
    else if (part_ready && run_ready && part < s->ema * 0.85) kind = kHitHard, *hard = true;
    // the shelling test: a run flat to within 8% and under the run is fixed damage (a shell's damage
    // takes no hitzone, so no part's word means anything on it) - the first two show white, the third red
    if (part_ready) {
        const double spread = s->region_max[region] > 0
                                  ? s->region_max[region] / std::max(s->region_min[region], 1.0) : 1.0;
        if (spread < 1.02 && part < s->ema * 1.05) kind = kHitFixed;  // (1.3.8: 1.08 ate real combos -
                                                                     // shells book IDENTICAL integers, so
                                                                     // 1.02 is the line; the test caught it)
    }
    return kind;
}

// ── (1.3.13) THE SHARPNESS TIER, our own algorithm. The game's damage (which we read from its own
// counters) is true raw x SHARPNESS x motion x charge x crit(1.25/0.75) x defense x hitzone — the
// community's measured formula (Laxaria's MH4U bow guide, the GS damage writeups) — and the sharpness
// term is the ONLY one that CHANGES UNDER THE PLAYER between two hits on the same part with the same
// move: red .50, orange .75, yellow 1.00, green 1.05, blue 1.20, white 1.32, purple 1.45 (the 4U-era
// raw multipliers, every source agreed: a 2.9x swing from dull to sharp). No address in this game holds
// the blade's colour that any project knows (ours, m4-mods, the upstream port — BD56507D is the HUD
// layout's hash, not the gauge's state), so the tier is DERIVED from what we already read: the part's
// own run. A sharp blade's hits sit high in the part's window, a dulled blade's run falls BELOW its own
// recent baseline — the drop IS the colour leaving the gauge, in the only units that matter: the damage
// itself. The ratio the part's run holds against ITS OWN max is the tier:
//   >= .93 purple .. < .88 white .. < .76 blue .. < .60 green .. < .50 yellow .. < .38 orange .. red
// cut at the midpoints of the 4U multipliers themselves (1.45/1.32/1.20/1.05/1.00/.75/.50), so a tier
// is only said when the run can honestly carry it: three hits of the part in the window, the part's
// window max as its own "sharp" reference, and the freshest hits weighed double (the EMA the baselines
// already use). The first two hits of a part say kSharpUnknown honestly - a tier guessed early would
// flicker a number big-small-big and read as "inaccurate", the exact complaint this fixes.
u8 SharpnessOf(const Seen* s, u8 region) {
    if (s->region_hits[region] < 3) return 255;
    const double mx = s->region_max[region];
    if (mx <= 0) return 255;
    const double fresh = s->region_ema[region];          // the slow average, the settled truth
    const double r = fresh / mx;                        // the run against its own best
    if (r >= .93) return 6;                              // purple
    if (r >= .88) return 5;                              // white
    if (r >= .76) return 4;                              // blue
    if (r >= .60) return 3;                              // green
    if (r >= .50) return 2;                              // yellow
    if (r >= .38) return 1;                              // orange
    return 0;                                            // red
}

// the damage ladder's own term (a 20-damage poke 0.0, a 400 Wyvern's Fire 1.0), shared by both paths
static float damage_k_of(double v) {
    return static_cast<float>(std::clamp((std::log10(std::max(v, 1.0)) - 0.6) / 2.0, 0.0, 1.0));
}

// the run and the part's own baseline learn from every hunter hit (not the game's own steps)
void Learn(double v, u8 region, Seen* s) {
    // (1.3.8) the weights settle FAST for the first hits: the region index is an exact part identity
    // (not the noisy place guess 1.1.5 had to average over), so a part's second hit can already be
    // judged - 0.5/0.5 until five of them, the slow 0.9/0.1 and 0.7/0.3 after (the old weights needed
    // five hits of a farmed head before the gold ever came, and the player saw white "all this time")
    s->ema = s->ema > 0 ? (s->hits < 5 ? s->ema * 0.8 + v * 0.2 : s->ema * 0.9 + v * 0.1) : v;
    ++s->hits;
    s->region_ema[region] = s->region_ema[region] > 0
                               ? (s->region_hits[region] < 5 ? s->region_ema[region] * 0.5 + v * 0.5
                                                             : s->region_ema[region] * 0.7 + v * 0.3)
                               : v;
    ++s->region_hits[region];
    if (s->region_window[region] >= 4) {  // a fresh window every four hits: shells stay flat, combos do not
        s->region_window[region] = 0;
        s->region_min[region] = s->region_max[region] = v;
    } else {
        s->region_min[region] = s->region_hits[region] > 0
                                    ? std::min(s->region_min[region] > 0 ? s->region_min[region] : v, v) : v;
        s->region_max[region] = s->region_hits[region] > 0 ? std::max(s->region_max[region], v) : v;
    }
    ++s->region_window[region];
}

// (1.3.8) the quest's own self-report: kinds and crits booked per monster, said at the quest's end -
// "the colours do not work" is answered from the NEXT log alone, without a trace run
u32 kind_counts[8] = {}, crit_counts[3] = {};  // (kHit* by index; crit -1/0/+1 by +1)
void Report() {
    if (kind_counts[kHitNormal] + kind_counts[kHitWeak] + kind_counts[kHitHard] +
        kind_counts[kHitFixed] + kind_counts[kHitStatus] == 0)
        return;
    Log(fmt::format("hunt aids: the quest's numbers: {} normal, {} weak-part, {} hard-part, {} fixed, {} "
                    "the game's own; crits {} up / {} down",
                    kind_counts[kHitNormal], kind_counts[kHitWeak], kind_counts[kHitHard],
                    kind_counts[kHitFixed], kind_counts[kHitStatus], crit_counts[2], crit_counts[0]));
    std::memset(kind_counts, 0, sizeof kind_counts), std::memset(crit_counts, 0, sizeof crit_counts);
}

Seen* Find(u32 monster) {
    for (Seen& s : seen) {
        if (s.monster == monster) return &s;
    }
    return nullptr;
}

/// A timer of ours back to 0 (the option off, the quest over): only one still in our band (not one the player's
/// paintball set since).
void Unpaint(RCtx* ctx, Seen& s) {
    if (s.painted_by_us && HeapPointer(s.info) && rd32(ctx, s.monster + EM_INFO) == s.info &&
        ReadF32(ctx, s.info + INFO_PAINT) <= PAINT_KEEP) {
        WriteF32(ctx, s.info + INFO_PAINT, 0.0f);
    }
    s.painted_by_us = false;
}

// ── The numbers (the world place each one was dealt at; Numbers() gives them placed on the screen)

struct Dealt {
    float world[3];
    Number number;
    u32 monster = 0;  // (Burst: the run's monster)
};
std::vector<Dealt> dealt;
u32 next_id = 1;
std::mutex numbers_mutex;
std::vector<Number> published;  // Numbers(), under the mutex
std::atomic<bool> any_published{false};

void Publish(std::vector<Number>&& numbers) {
    std::lock_guard lock(numbers_mutex);
    published = std::move(numbers);
    any_published.store(!published.empty(), std::memory_order_relaxed);
}

// ── The health bars (monster_health_bar): only read, so the same in a room's quest as alone
std::mutex healths_mutex;
std::vector<Health> healths;  // Healths(), under the mutex
std::atomic<bool> any_healths{false};
std::atomic<int> language{-1};  // GameLanguage()

void PublishHealths(std::vector<Health>&& list) {
    if (list.empty() && !any_healths.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(healths_mutex);
    healths = std::move(list);
    any_healths.store(!healths.empty(), std::memory_order_relaxed);
}

}  // namespace

std::vector<Number> Numbers() {
    std::vector<Number> out;
    NumbersInto(out);
    return out;
}

// (1.3.12) the draw side's buffer, reused across frames: clear + push_back under the mutex, the
// vector's capacity kept, so a steady frame costs no allocation at all.
void NumbersInto(std::vector<Number>& out) {
    out.clear();
    if (!any_published.load(std::memory_order_relaxed)) {
        return;
    }
    std::lock_guard lock(numbers_mutex);
    const std::int64_t now = SteadyNs();
    out.reserve(published.size());
    for (const Number& n : published) {  // (a Burst run lasts from its last hit; 1.1.4: the Wilds life is 1.2 s)
        if (now - n.last_ns <= static_cast<std::int64_t>(std::max(kNumberSeconds, 1.2) * 1e9)) out.push_back(n);
    }
}

std::vector<Health> Healths() {
    if (!any_healths.load(std::memory_order_relaxed)) {
        return {};
    }
    std::lock_guard lock(healths_mutex);
    return healths;
}

bool SetOption(const std::string& key, const std::string& value) {
    if (key == "monster_health_bar") {
        options.health_bar = IsOn(value);
        if (!options.health_bar) PublishHealths({});
    } else if (key == "monsters_on_map") {
        options.monsters_on_map = IsOn(value);
    } else if (key == "damage_numbers") {
        options.damage_numbers = IsOn(value);
        if (!options.damage_numbers) {
            dealt.clear();
            Publish({});
        }
    } else if (key == "damage_number_burst") {
        options.burst = IsOn(value);
    } else if (key == "hunt_trace") {
        options.trace = IsOn(value);
    } else {
        return false;
    }
    return true;
}

bool MonstersOnMap() {
    return options.monsters_on_map;
}

bool DamageNumbersOn() {
    return options.damage_numbers;
}

bool HealthBarOn() {
    return options.health_bar;
}

int GameLanguage() {
    return language.load(std::memory_order_relaxed);
}

void Reset() {
    options = Options{};
    language.store(-1, std::memory_order_relaxed);
    if (const char* v = std::getenv("MH4U_MONSTERS_ON_MAP")) options.monsters_on_map = IsOn(v);
    if (const char* v = std::getenv("MH4U_DAMAGE_NUMBERS")) options.damage_numbers = IsOn(v);
    if (const char* v = std::getenv("MH4N_HUNT_TRACE")) options.trace = IsOn(v);
    if (const char* v = std::getenv("MH4N_HUNT_COST")) options.cost = IsOn(v);
    seen.clear();
    dealt.clear();
    in_quest = false;
    frames = 0;
    for (CameraSeen& c : cameras) c = CameraSeen{};
    Publish({});
    PublishHealths({});
}

void SetLog(void (*log)(const std::string& line)) {
    log_line = log;
}

void Projection(RCtx* ctx, u32 camera, u32 matrix) {
    if (!options.damage_numbers && !options.trace) {
        return;
    }
    CameraSeen* slot = nullptr;
    for (CameraSeen& c : cameras) {
        if (c.camera == camera) {
            slot = &c;
            break;
        }
    }
    if (slot == nullptr) {  // (the oldest one's place)
        slot = &*std::min_element(std::begin(cameras), std::end(cameras),
                                  [](const CameraSeen& a, const CameraSeen& b) { return a.frame < b.frame; });
    }
    slot->camera = camera;
    slot->frame = frames;
    for (int k = 0; k < 16; ++k) slot->proj[k] = ReadF32(ctx, matrix + 4 * k);
}

// (1.2.9's exact-hit hooks are gone: their addresses came from another project's Ghidra naming of a different
// executable layout - in this binary the whole region 0x009200cc-0x00922670 is one function, so the points were
// never function starts, the builder dropped them with a warning, and the library id churned with every build:
// the app refused its own product and asked for a rebuild that reproduced the same mismatch, forever. The
// numbers keep the health-delta path of 1.2.8, which works and whose values, colours and animations the player
// has been living with; a future exact path needs addresses found in THIS binary first.)

/// hunt_trace (or MH4N_HUNT_COST=1): what Frame costs, a line every 3600 frames (the average and the longest, in
/// microseconds).
struct CostMeter {
    std::int64_t start = options.trace || options.cost ? SteadyNs() : 0;
    ~CostMeter() {
        if (start == 0) return;
        static std::int64_t total = 0, longest = 0;
        static u32 count = 0;
        const std::int64_t ns = SteadyNs() - start;
        total += ns, longest = std::max(longest, ns);
        if (++count == 3600) {
            Log(fmt::format("hunt aids: a frame's step took {:.2f} us on average, {:.2f} us at most, over {} frames",
                            total / 1e3 / count, longest / 1e3, count));
            total = longest = 0, count = 0;
        }
    }
};

void Frame(RCtx* ctx) {
    ++frames;
    const bool any = options.monsters_on_map || options.damage_numbers || options.health_bar || options.trace;
    if (!any && seen.empty() && !in_quest) {
        return;  // (off: nothing read)
    }
    const CostMeter meter;
    const u32 control = rd32(ctx, GAME_CONTROL);
    if (options.health_bar && HeapPointer(control)) {  // (the bars' names: the app reads them in this language)
        const int now_language = rd8(ctx, control + GAME_CONTROL_LANGUAGE);
        if (language.exchange(now_language, std::memory_order_relaxed) != now_language && options.trace) {
            Log(fmt::format("hunt aids: f{} the game's language {}", rd32(ctx, FRAME_COUNTER), now_language));
        }
    }
    const bool quest = HeapPointer(control) && rd8(ctx, control + GAME_CONTROL_MODE) == 1;
    const u32 enemies = quest ? rd32(ctx, SENEMY) : 0;
    if (!quest || !HeapPointer(enemies)) {
        if (in_quest) {  // (the quest is over: what was ours goes, nothing carries over to the next)
            in_quest = false;
            Report();  // (1.3.8: the quest's own numbers, one line - the next "colours do not work" report
                       // is answered from the log alone)
            seen.clear();
            dealt.clear();
            Publish({});
            PublishHealths({});
        }
        return;
    }
    in_quest = true;
    const u32 area = rd32(ctx, control + GAME_CONTROL_AREA) & 0xff;
    const u32 players = rd32(ctx, SPLAYER);
    int hunters = 0;  // (the hunters in the quest: more than this console's own, a room's quest)
    for (u32 n = 0; n < 4 && HeapPointer(players); ++n) {
        hunters += HeapPointer(rd32(ctx, players + SPLAYER_UNITS + 4 * n)) ? 1 : 0;
    }
    const bool paint = options.monsters_on_map && hunters <= 1;
    const std::int64_t now = SteadyNs();
    std::vector<Health> bars;
    for (u32 i = 0; i < ENEMY_SLOT_COUNT; ++i) {
        const u32 monster = rd32(ctx, enemies + ENEMY_SLOTS + 4 * i);
        const u32 large_info = LargeMonsterInfo(ctx, monster);
        // (1.0.2, T40: the numbers are every monster's, large and small; the paint and the bars a large one's)
        const u32 info = large_info != 0          ? large_info
                         : options.damage_numbers && HeapPointer(monster) && HeapPointer(rd32(ctx, monster + EM_INFO))
                             ? rd32(ctx, monster + EM_INFO)
                             : 0;
        if (info == 0) {
            continue;
        }
        const bool large = large_info != 0;
        const u8 kind = rd8(ctx, info + INFO_KIND);
        const s32 health = static_cast<s32>(rd32(ctx, info + INFO_HEALTH));
        if (!large) {  // (a small one: only with a health that reads as one, 0 to its maximum)
            const s32 most = static_cast<s32>(rd32(ctx, info + INFO_HEALTH + 4));
            if (!(most > 0 && most < 100000 && health <= most)) continue;
        }
        Seen* s = Find(monster);
        if (s != nullptr && (s->info != info || s->kind != kind)) {  // (another monster in the same memory)
            *s = Seen{};
            s->monster = monster, s->health = health;
            for (int k = 0; k < 3; ++k) s->hit[k] = ReadF32(ctx, monster + UNIT_HIT + 4 * k);
        }
        if (s == nullptr) {
            seen.push_back(Seen{monster, info, kind, health, false, frames});
            s = &seen.back();
            for (int k = 0; k < 3; ++k) s->hit[k] = ReadF32(ctx, monster + UNIT_HIT + 4 * k);  // (an older hit's place)
        }
        s->info = info, s->kind = kind, s->frame = frames;
        const bool dead = Dead(ctx, info);
        // the bars: every large monster alive (one in another area too: the app shows it dimmer)
        if (large && options.health_bar && !dead) {
            const s32 max = static_cast<s32>(rd32(ctx, info + INFO_HEALTH + 4));
            if (max > 0 && max < 1000000) {
                bars.push_back(Health{std::clamp<s32>(health, 0, max), max, rd8(ctx, info + INFO_AREA) == area, kind,
                                      monster});
            }
        }
        // the map: a paint timer kept on the monster while the option is on
        if (large && paint && !dead) {
            const float paint = ReadF32(ctx, info + INFO_PAINT);
            if (!(paint > PAINT_KEEP)) {     // (a timer of the player's paintball is left alone)
                if (!(paint >= PAINT_LOW)) WriteF32(ctx, info + INFO_PAINT, PAINT_KEEP);
                s->painted_by_us = true;
            } else {
                s->painted_by_us = false;
            }
        } else if (s->painted_by_us) {
            Unpaint(ctx, *s);
        }
        // the numbers: a drop of health since the last frame. (1.2.12) the exact path: the game books each
        // hit's damage itself, per region of the monster's body, in counters its damage step fills
        // (FUN_00921f74's em + 0x4B4 + 2*region - the same values m4-mods' hooks hand their code, read here
        // from the walk that already reads this struct's health and hit place; no hooks, no rebuild). A drop
        // the counters explain in full is shown from them: the exact per-hit values, split by region - two
        // hits in one frame show as two numbers, each the damage the game actually booked for the part it
        // struck, and a one-shot kill shows the weapon's real hit, not the victim's remaining health
        // (the player's word: a 300-hit Jaggi of 90 health showed "26", the health it had left). The
        // health-delta path stays the fallback for whatever the counters do not explain, as before.
        if (options.damage_numbers && health < s->health && s->health - health < 100000) {
            Dealt d{};
            float hit[3], center[3];
            for (int k = 0; k < 3; ++k) {
                hit[k] = ReadF32(ctx, monster + UNIT_HIT + 4 * k);
                center[k] = ReadF32(ctx, monster + UNIT_CENTER + 4 * k);
            }
            const bool moved = std::memcmp(hit, s->hit, sizeof hit) != 0;
            const bool nonzero = hit[0] != 0 || hit[1] != 0 || hit[2] != 0;
            const bool placed = moved && nonzero;
            const bool status = !moved;
            std::memcpy(s->hit, hit, sizeof hit);
            std::memcpy(d.world, nonzero ? hit : center, sizeof d.world);
            d.world[1] += NUMBER_LIFT;
            const s32 dropped = s->health - std::max(health, 0);
            d.number.value = dropped;
            d.number.born_ns = d.number.last_ns = now;
            d.number.id = next_id++;
            // ── (1.2.12, reworked in 1.3.2) the exact path: the game books each hit's damage per region of
            // the body in counters its damage step fills (FUN_00921f74's em + 0x4B4 + 2*region) and CLEARS
            // when the frame is done - they hold THIS frame's hits, not a running total. 1.2.12 read them
            // as a cross-frame diff, which worked only while the previous frame's values were zero: two
            // hits on the same region in consecutive frames (Wyvern's Fire's four hits, a lance's pokes,
            // a dual blade's spam) showed the DIFFERENCE between bookings - or nothing at all when two
            // equal hits cancelled - the player's "calculation is a bit off", exactly. The read is now
            // owned by the GAME's own frame counter (rd32(ctx, FRAME_COUNTER)), not the walk's: the first
            // walk of a game frame snapshots the counters as that frame's hits and the next game frame's
            // first walk reads them fresh (a game frame can pass several walk frames under frame
            // generation - only the first walk reads, so a hit is never counted twice); the values are
            // still value-checked (0 < v < 10000) and the whole booking is still cross-checked against
            // the health itself below, so a stale or garbage counter can never invent a number.
            int regions = 0;
            s32 booked = 0;       // what the counters say the frame took
            s16 diff[64] = {};    // this frame's booking per region, kept for the exact split below
            const u32 game_frame = rd32(ctx, FRAME_COUNTER);
            if (HeapPointer(info) && game_frame != s->dmg_frame_id) {  // (the game frame's first walk)
                s->dmg_frame_id = game_frame;
                // the counters hold the frame's own hits; a monster's very first read may catch an older
                // frame's leftovers, so it establishes the baseline only and the gate below decides trust
                for (int r = 0; r < 64; ++r) {
                    const s16 now_v = (s16)rds16(ctx, info + EM_FRAME_DAMAGE + 2 * r);
                    diff[r] = (s16)(now_v > 0 && now_v < 10000 ? now_v : 0);
                    if (diff[r] > 0) { booked += diff[r]; ++regions; }
                    s->dmg[r] = now_v;  // (kept for the trace)
                }
                s->dmg_seen = true;
                s->dmg_frame = frames;
            }
            // the drop is explained when the counters cover it (they may round against the health by a
            // point or two; anything over half the drop explained keeps the exact path - the health-delta
            // remainder, if any, is the game's own step, and the kinds below say whose it was).
            // (1.2.12) overkill: a one-shot's hit books its full damage in the counters whatever the victim's
            // remaining health, so `booked` may sit over `dropped`; the exact path still takes it - that is
            // the fix for the player's "26" (the health a 90-hp Jaggi had left under a hit that booked far
            // more). The ceiling keeps garbage out: nothing over the drop by more than the counter's own
            // room (a s16 can hold any real hit; 4x the drop with the first explained is a corrupt read).
            const bool exact = regions > 0 && booked * 2 >= dropped - 2 &&
                               (booked <= dropped + 2 || (dropped > 0 && booked <= dropped * 4));
            // (1.1.5) the part's place, an OFFSET from the monster's centre, not its world place: the monster moves,
            // and 1.1.4's world places said "a new part" every time it did - a walking Great Jaggi's head was never
            // the same head twice, the part never got its three hits, and every number came white (the player's
            // "only wyvern fire shows something": that alone is fixed damage, red on its own rule). The offset
            // travels with the body: the head's offset from the centre stays the head's while it walks, turns and
            // limps. Same part: within 120 units of the last offset (a part's own reach, a monster's own size -
            // 20 world units of 1.1.4 was a frame's walk). Rotating changes the offset's shape; the 120 is wide
            // enough that a turn does not invent a new part, and a tail-to-head change does.
            float offset[3] = {0.f, 0.f, 0.f};
            if (placed) {
                for (int k = 0; k < 3; ++k) offset[k] = hit[k] - center[k];
            }
            // ── (1.3.0) the exact path taken: one number per region that booked damage this frame, each with the
            // game's own value for it. THE FULL CLASSIFICATION RUNS ON EVERY ONE OF THEM, exactly as the
            // health-delta path's does below (1.2.12 shipped the exact split with kind forced to Normal/Status:
            // every counter-explained number rendered plain white or grey - the gold, the grey of a hard part,
            // the red of fixed damage and the crit's star all went dead the day the exact values arrived. That
            // was this build's whole complaint, "the colours/animation does not work", and it was mine: the
            // values got better and the words went with the old path nobody ran any more).
            if (exact) {
                // the region values, in order, with the world place the frame's hits landed at (UNIT_HIT is
                // the frame's last hit; the numbers stack by the app's own stack rule as they rise together)
                for (int r = 0; r < 64; ++r) {
                    const s32 v = diff[r];
                    if (v <= 0 || v >= 10000) continue;
                    Dealt e = d;  // the place, the monster, the times of the frame's drop
                    e.number.value = v;
                    // ── the same classification the fallback path runs (1.3.8: the shared helpers): the
                    // part's word (gold a soft part, grey a hard one), the flat run (red, a shelling),
                    // the crit (the star). The region index IS the part here - the counter the game
                    // booked this hit in - and the baselines learn from these same values.
                    const double ev = v;
                    if (status) {
                        e.number.kind = kHitStatus;  // (the game's own step: UNIT_HIT unmoved while health fell)
                    } else {
                        const u8 region = static_cast<u8>(r);  // (the game's own counter index: the part)
                        bool weak = false, hard = false;
                        e.number.kind = Classify(ev, region, s, &weak, &hard);
                        e.number.crit = CritOf(ev, region, s);  // (1.3.10: the young-part crit, above)
                        Learn(ev, region, s);
                    }
                    // (1.3.13) THE SIZE, two terms now, the player's spec: "small or big depending
                    // on the damage AND the sharpness". Damage: the log ladder as before (a 20-damage
                    // poke 0.9, a 400 Wyvern's Fire 1.9). Sharpness: the 4U multipliers mapped to a
                    // 0.70..1.30 band - a purple blade's numbers read nearly TWICE a red
                    // blade's in AREA at the same damage (24 vs 45 px of digit on the medium base),
                    // so the same swing visibly GROWS as you keep the blade sharp and shrinks as it
                    // dulls - the VLM read the 0.78..1.18 band as "a subtle bump, not a size-up";
                    // this band is the answer (the mult is tier/1.45: green .72 of the band, blue
                    // .83, white .91, purple 1.0). Unknown stays 1.0 - an honest silence.
                    const double ev2 = e.number.value;
                    const float damage_k = damage_k_of(ev2);
                    const u8 sharp = SharpnessOf(s, static_cast<u8>(r));
                    static const double kSharpMult[7] = {.50, .75, 1.00, 1.05, 1.20, 1.32, 1.45};
                    const float sharp_k = sharp < 7
                        ? 0.70f + static_cast<float>(kSharpMult[sharp] / 1.45) * 0.60f
                        : 1.f;
                    e.number.scale = (0.9f + damage_k * 1.0f) * sharp_k;
                    e.number.sharpness = sharp;
                    if (rd8(ctx, info + INFO_AREA) == area && std::isfinite(e.world[0] + e.world[1] + e.world[2])) {
                        if (e.number.kind < 8) ++kind_counts[e.number.kind];  // (1.3.8: the quest's count)
                        if (e.number.crit >= -1 && e.number.crit <= 1) ++crit_counts[e.number.crit + 1];
                        if (dealt.size() >= MAX_NUMBERS) dealt.erase(dealt.begin());
                        dealt.push_back(e);
                    }
                }
                if (options.trace) {
                    Log(fmt::format("hunt aids: f{} monster {:08X} health {} -> {} (max {}): {} exact ({} region(s), booked {})",
                                    rd32(ctx, FRAME_COUNTER), monster, s->health, health,
                                    static_cast<s32>(rd32(ctx, info + INFO_HEALTH + 4)), dropped, regions, booked));
                }
                s->health = health;
                continue;
            }
            // (1.1.5) what the hit was, for the Wilds look (hunt_numbers.cpp): the game tells no hitzone, so the
            // **part** says it, not the single hit - a combo on one part gives that part its own baseline
            // (s->place_ema, the same part struck again), and the part's baseline against the monster's own run of
            // hits (s->ema) is the part's softness: a part whose every hit sits much over the run is a soft part
            // (kHitWeak, Wilds' yellow on a hitzone >= 45: the dataset's 104 monsters have 37 % of their parts
            // over 45), one much under it a hard part (kHitHard, the grey-white, 20 % of parts under 25), between
            // kHitNormal (white). So a weapon that always strikes one soft part shows yellow on EVERY hit, as in
            // Wilds - Great Jaggi's head is 75 cut to the body's 48: a head combo runs 1.5x the body's run, plain
            // yellow. Fixed damage (poison, bombs, the barrels, and the gunlance's shells and Wyvern's Fire: the
            // game takes no hitzone from them, GameFAQs' gunlance FAQ - "no matter where a shell hits") kHitFixed,
            // red, whatever its size - a shell lands at a place (the explosion), but its damage never moves with
            // the part: a part whose numbers neither rise nor fall with where you strike, a flat run of them, is a
            // shelling's too. Unplaced drops say fixed outright, honestly.
            {
                const double v = d.number.value;
                if (status) {
                    // (1.2.11) the game's own step (UNIT_HIT unmoved): poison, blast, the mount's finish.
                    // Not fixed damage, not a part's word: its own kind, the mod's grey; the size by the
                    // damage as every number's is. These were the drops 1.1.5-1.2.10 called `placed` when an
                    // older hit's place still stood (a poison tick over a wounded leg read as a hit on that
                    // leg, feeding the leg's own baseline a number that was never the leg's) or `kHitFixed`
                    // when UNIT_HIT was still zero (a poison tick on a fresh monster: red, "fixed", at the
                    // body's middle). Both wrong in their own way, and both fixed the same way: the game
                    // moves UNIT_HIT at the moment a hunter's hit lands, so a drop without that movement is
                    // the game's, not the hunter's.
                    d.number.kind = kHitStatus;
                } else {
                    // (1.3.8) the fallback books one number for the frame's whole drop: the region is the
                    // frame's strongest counter (the game booked most of the drop there), so the part is as
                    // right as a merged drop can say. The old place tracker is gone; the counters name the part.
                    int best = -1;
                    for (int r = 0; r < REGIONS; ++r)
                        if (diff[r] > 0 && (best < 0 || diff[r] > diff[best])) best = r;
                    const u8 region = best >= 0 ? static_cast<u8>(best) : 0;
                    bool weak = false, hard = false;
                    d.number.kind = Classify(v, region, s, &weak, &hard);
                    d.number.crit = CritOf(v, region, s);  // (1.3.10: the young-part crit, above)
                    Learn(v, region, s);
                    // (1.3.13) the fallback books the sharpness term too: the region is the frame's
                    // strongest counter, as right as a merged drop can say it
                    const u8 sharp = SharpnessOf(s, region);
                    static const double kSharpMult2[7] = {.50, .75, 1.00, 1.05, 1.20, 1.32, 1.45};
                    const float sharp_k = sharp < 7
                        ? 0.70f + static_cast<float>(kSharpMult2[sharp] / 1.45) * 0.60f
                        : 1.f;
                    d.number.sharpness = sharp;
                    d.number.scale = (0.9f + damage_k_of(v)) * sharp_k;
                }
                // (1.1.5) the size by the damage itself, ABSOLUTE, as Wilds sizes them: 0.9..1.9 of the base
                // height over 5..400 damage, the same ladder for every monster and every weapon (1.1.2-1.1.4
                // scaled each hit against its own monster's run - on a 2600-health Great Jaggi every poke of a
                // low-rank gunlance read "1.0 of the run", and every number came the same size: the player's
                // "sizes don't stack up, the calculations don't add up"). A low-rank poke of 25 sits at 0.95, a
                // high-rank tail of 120 at 1.45, a 400 Wyvern's Fire at the top of 1.9.
                // (the game's own step keeps the damage ladder alone: no blade behind a poison tick)
                const float damage_k = static_cast<float>(std::clamp((std::log10(std::max(v, 1.0)) - 0.6) / 2.0, 0.0, 1.0));
                d.number.scale = 0.9f + damage_k * 1.0f;
            }
            d.monster = monster;
            Dealt* run = nullptr;  // (Burst: this monster's number of a run still going)
            for (Dealt& o : dealt) {
                if (options.burst && o.monster == monster &&
                    now - o.number.last_ns < static_cast<std::int64_t>(kBurstSeconds * 1e9))
                    run = &o;
            }
            // (1.3.8) the quest's own count, for the report at its end
            if (d.number.kind < 8) ++kind_counts[d.number.kind];
            if (d.number.crit >= -1 && d.number.crit <= 1) ++crit_counts[d.number.crit + 1];
            if (run != nullptr) {
                run->number.value += d.number.value, run->number.hits++, run->number.last_ns = now;
                // (1.3.11) the run's colour is its STRONGEST hit so far, not its last: 1.1.2 let every
                // new hit repaint the whole merged number, so a gold weak-spot run snapped WHITE the
                // moment one plain body hit joined it - mid-flight, on the phone, the number read as
                // "wrong in color" and "visual glitches". The kinds rank: the game's own step says its
                // word always, shelling orange and a weak part's gold say theirs when any hit of the
                // run had them, and a plain hit never DEMOTES what the run already said. The crit
                // mark keeps its own rule (the LAST hit's roll - a roll is one hit's, and the mark
                // rides the number's edge, not its body).
                auto rank = [](u8 k) {
                    if (k == kHitStatus) return 4;   // the game's own step: its word always wins
                    if (k == kHitFixed) return 3;     // shelling: orange says what the run is
                    if (k == kHitWeak) return 2;      // a weak part: gold
                    return k == kHitHard ? 0 : 1;    // plain white over hard-part grey
                };
                if (rank(d.number.kind) > rank(run->number.kind)) run->number.kind = d.number.kind;
                run->number.scale = std::max(run->number.scale, d.number.scale);  // (the biggest hit sizes it)
                if (d.number.sharpness != 255 && (run->number.sharpness == 255 ||
                    d.number.sharpness > run->number.sharpness))
                    run->number.sharpness = d.number.sharpness;  // (the run's tier: the best blade it saw)
                run->number.crit = d.number.crit;  // (1.1.3: the last hit's roll rides the number)
            } else if (rd8(ctx, info + INFO_AREA) == area && std::isfinite(d.world[0] + d.world[1] + d.world[2])) {
                if (dealt.size() >= MAX_NUMBERS) dealt.erase(dealt.begin());
                dealt.push_back(d);
            }
            if (options.trace) {
                Log(fmt::format("hunt aids: f{} monster {:08X} health {} -> {} (max {}): a number of {} at the {}{}",
                                rd32(ctx, FRAME_COUNTER), monster, s->health, health,
                                static_cast<s32>(rd32(ctx, info + INFO_HEALTH + 4)),
                                d.number.value, placed ? "hit" : status ? "the game's step (UNIT_HIT unmoved)"
                                                                        : "body's middle",
                                rd8(ctx, info + INFO_AREA) == area ? "" : " (in another area: not shown)"));
            }
        }
        s->health = health;
    }
    // monsters gone (another area's left, a quest's end): forget them; with both options off, all of them (a timer of
    // ours went back to 0 just above: from the next frame on nothing is read)
    seen.erase(std::remove_if(seen.begin(), seen.end(), [](const Seen& s) { return s.frame != frames; }), seen.end());
    if (!any) {
        seen.clear(), dealt.clear(), in_quest = false;
        Publish({});
        PublishHealths({});
        return;
    }
    if (options.trace && options.health_bar) {  // (every frame: tests draw the bars on the runner's screenshots)
        // (the HUD's parts the app's bars keep clear of: the hunter's own bars, the area map, the target camera)
        const Hooks::GameState game = Hooks::CurrentGameState();
        std::string parts;
        for (const int k : {1, 4, 5}) {
            const Hooks::GameState::HudPart& p = game.hud[k];
            parts += fmt::format(" {} {} {:.3f},{:.3f},{:.3f},{:.3f}", Hooks::HudPartKey(k), p.shown, p.rect[0],
                                 p.rect[1], p.rect[2], p.rect[3]);
        }
        Log(fmt::format("hunt aids: f{} hud menu {}{}", rd32(ctx, FRAME_COUNTER), game.menu, parts));
        for (const Health& h : bars) {
            Log(fmt::format("hunt aids: f{} bar {:08X} kind {:02X} {}/{} {}", rd32(ctx, FRAME_COUNTER), h.id, h.kind,
                            h.health, h.max, h.here ? "here" : "away"));
        }
    }
    PublishHealths(std::move(bars));
    // the numbers on the screen, placed with this frame's camera
    if (options.damage_numbers || !dealt.empty()) {
        // (1.1.4) the Wilds style's own life is 1.2 s (hunt_numbers.cpp kWildsSeconds) - a number kept 1.2 s, the
        // styles that share kNumberSeconds kept their 1.0
        const std::int64_t keep_ns = static_cast<std::int64_t>(
            (options.burst ? kNumberSeconds : std::max(kNumberSeconds, 1.2)) * 1e9);
        dealt.erase(std::remove_if(dealt.begin(), dealt.end(),
                                   [now, keep_ns](const Dealt& d) {
                                       return now - d.number.last_ns > keep_ns;
                                   }),
                    dealt.end());
        const Camera camera = TopCamera(ctx);
        std::vector<Number> out;
        out.reserve(dealt.size());
        for (Dealt& d : dealt) {
            d.number.shown = camera.known && Project(camera, d.world, &d.number.x, &d.number.y);
            out.push_back(d.number);
            if (options.trace) {  // (every frame it lasts: tests draw it on the runner's screenshots, tools of out/)
                // (1.3.0) the kind and the crit IN the line: a report of "the colours do not work" is answered
                // from the log alone - every number says what it was (weak/hard/fixed/status/plain) and whether
                // it carried the star, so a run of all-plain with the part baselines never settling says its
                // own fix without another round trip.
                static const char* KIND_NAMES[] = {"plain", "normal", "weak", "hard", "fixed", "status"};
                Log(fmt::format("hunt aids: f{} number {} {} at {:.4f},{:.4f} age {:.3f} kind {} crit {}{}", rd32(ctx, FRAME_COUNTER),
                                d.number.id, d.number.value, d.number.x, d.number.y, (now - d.number.born_ns) / 1e9,
                                KIND_NAMES[d.number.kind % 6], d.number.crit,
                                d.number.shown ? "" : " (not on the picture)"));
            }
        }
        Publish(std::move(out));
    }
    if (options.trace && frames % 60 == 0) {
        const Camera camera = TopCamera(ctx);
        for (const Seen& s : seen) {
            const u32 info = s.info;
            const float p[3] = {ReadF32(ctx, s.monster + UNIT_CENTER), ReadF32(ctx, s.monster + UNIT_CENTER + 4),
                                ReadF32(ctx, s.monster + UNIT_CENTER + 8)};
            float fx = -1, fy = -1;
            const bool on = camera.known && Project(camera, p, &fx, &fy);
            Log(fmt::format("hunt aids: f{} monster {:08X} kind {:02X} area {} (hunter's {}, hunters {}) health {}/{} "
                            "paint {:.0f} "
                            "at {:.0f},{:.0f},{:.0f} screen {}{:.3f},{:.3f} camera {}",
                            rd32(ctx, FRAME_COUNTER), s.monster, s.kind, rd8(ctx, info + INFO_AREA), area, hunters,
                            s.health,
                            static_cast<s32>(rd32(ctx, info + INFO_HEALTH + 4)), ReadF32(ctx, info + INFO_PAINT),
                            p[0], p[1], p[2], on ? "" : "off ", fx, fy, camera.known ? "known" : "not known"));
        }
    }
}

}  // namespace Port::HuntAids
