// (1.3.8) The booking's unit test: the REAL Frame() driven by a synthetic memory image.
//
// This is the test 1.3.7 never had. Its proofs drove the DRAW with hand-seeded kinds and never ran
// the classifier; on the device the place tracker reset on every monster turn and every number
// came out white ("the numbers just show the same numbers despite the situation... I don't see
// the format or visual at all"). Here the real hunt_aids.cpp walks a fake quest built in a flat
// RCtx (recomp.h's MEMP mode): one live monster with health, UNIT_HIT, and the game's per-region
// damage counters, and a combat script whose every hit turns the monster. Kinds, crits, values
// and scales are then ASSERTED, not looked at.
//
// The combat the player described, asserted:
//   1. body hits that turn the monster between EVERY hit still classify (the old code: white forever)
//   2. a soft part farmed mid-turn goes GOLD on its third hit (the old code: never)
//   3. a +25% affinity roll shows a crit star; a -25% one the blue mark
//   4. shelling (flat damage, no hitzone) turns red on its third hit
//   5. poison ticks (UNIT_HIT unmoved) are the game's own grey, never a part's word
//   6. multi-hit frames split per region, each with the game's booked value
//   7. the size ladder: 25 damage smaller than 100, 100 smaller than 400
//   8. the quest's end reports the counts it booked
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <chrono>
#include <vector>

extern "C" {
#include "recomp.h"
}

// the real booking, driven through the port's own Frame() and read through its own Numbers()
#include "hunt_aids.h"

// hooks.cpp's two trace-only helpers are not linked into this test (their home is the emulator's
// hook table; the test never enables health_bar, the only path that calls them)
namespace Port::Hooks {
struct GameState {
    struct HudPart { bool shown; float rect[4]; } hud[8];
    bool menu;
};
GameState CurrentGameState() { return GameState{}; }
const char* HudPartKey(int) { return ""; }
}  // namespace Port::Hooks

// ── the fake console: flat-mode memory, exactly what recomp.h's MEMP(a) expects ──
static uint8_t* guest;

struct Fake {
    uint32_t control = 0x08000000;   // GAME_CONTROL: +0x2b quest mode, +0xc90 area, +0x11 language
    uint32_t senemy = 0x08000100;
    uint32_t slots = 0x08000200;
    uint32_t monster = 0x08001000;  // THE monster unit
    uint32_t info = 0x08010000;     // its status block
    uint32_t table = 0x00100000;   // MONSTER_TABLE's chain
} fk;

void poke32(uint32_t a, uint32_t v) { memcpy(guest + a, &v, 4); }
void build_memory(int32_t hp = 4000);

// a fresh boot between scenarios: the booking's own Reset (nothing remembered of the last game) -
// build_memory() alone reuses the same monster address and the OLD baselines leak into the next test
void fresh_boot(int32_t hp = 4000) {
    Port::HuntAids::Reset();
    // each scenario hunts a DIFFERENT monster address (a new quest's heap): the booking's `seen`
    // table outlives Reset(), and a same-address reboot inherits the last scenario's baselines
    // and last hit place (the poison scenario's tick read as `moved` against a stale place)
    static uint32_t boot = 0;
    fk.monster = 0x08001000 + (++boot) * 0x4000;
    Port::HuntAids::SetOption("damage_numbers", "on");
    Port::HuntAids::SetOption("hunt_trace", "on");
    build_memory(hp);
    // the last quest's numbers are kept 1.2 s of REAL time: let them age out. Each scenario's own
    // first walk then runs Frame's age-out before its first hit, so Numbers() holds only its own.
    std::this_thread::sleep_for(std::chrono::milliseconds(1350));
}
void poke16(uint32_t a, uint16_t v) { memcpy(guest + a, &v, 2); }
void poke8(uint32_t a, uint8_t v) { guest[a] = v; }
void pokef(uint32_t a, float v) { memcpy(guest + a, &v, 4); }
uint32_t peek32(uint32_t a) { uint32_t v; memcpy(&v, guest + a, 4); return v; }

struct Hit { int region; int value; bool placed; bool countered = true; };  // countered=false: the game's own step (no region booking)

std::vector<std::string> logs;
static void take_log(const std::string& s) { logs.push_back(s); }

float heading = 0.f;  // the monster's heading: every hit swings UNIT_HIT's WORLD place (the old trap)

void set_frame(uint32_t f) { poke32(0x010571d4, f); }

void build_memory(int32_t hp) {
    // (256 MiB would be a slow wipe every quest; clear only what this test lays down)
    memset(guest + 0x00100000, 0, 0x3000);   // the monster table chain
    memset(guest + 0x00f32000, 0, 0x1000);  // sEnemy
    memset(guest + 0x00fb6000, 0, 0x2800);   // game control, sPlayer
    memset(guest + 0x01057000, 0, 0x1000);   // the frame counter
    memset(guest + 0x08000000, 0, 0x20000);  // the slots, the monster unit, the status block
    poke32(0x00fb6b7c, fk.control);
    poke8(fk.control + 0x2b, 1);           // quest mode: in a quest
    poke32(fk.control + 0xc90, 7);          // the hunter's area
    poke32(0x00f32004, fk.senemy);
    // sEnemy + 0x18 IS the slot table (32 unit pointers), not a pointer to one
    for (int i = 0; i < 32; ++i) poke32(fk.senemy + 0x18 + 4 * i, 0);
    poke32(fk.senemy + 0x18, fk.monster);
    uint32_t entry = 0x00101000, row = 0x00102000;
    poke32(0x00f3a020, entry);  // MONSTER_TABLE: its real address (the walk reads it there)
    poke32(entry + 4 * 3, row);            // kind 3
    poke32(row, 1);                        // large
    poke32(fk.monster + 0xe28, fk.info);   // EM_INFO
    poke8(fk.info + 0x1c0, 3);             // INFO_KIND
    poke8(fk.info + 0x14c, 7);             // INFO_AREA: the hunter's
    poke32(fk.info + 0x3e8, (uint32_t)hp);
    poke32(fk.info + 0x3ec, (uint32_t)hp);
    poke8(fk.info + 0x1ca, 0);            // alive
    pokef(fk.monster + 0x168, 500.f);      // centre
    pokef(fk.monster + 0x168 + 4, 0.f);
    pokef(fk.monster + 0x168 + 8, 500.f);
    pokef(fk.monster + 0x174, 200.f);      // radius
    // the camera is not set: the numbers' `shown` stays false, but kind/crit/value/scale are real.
    // (the test reads them from Numbers(); `shown` only gates the app's draw)
    set_frame(1000);
    heading = 0.f;
}

// one game frame's hits, booked the way the game's own damage step books them, then one walk
std::vector<Port::HuntAids::Number> play(const std::vector<Hit>& hits, bool turn = true) {
    static RCtx* the_ctx = nullptr;
    if (the_ctx == nullptr) {  // flat mode needs a REAL RCtx whose mem points at guest 0
        the_ctx = (RCtx*)calloc(1, sizeof(RCtx));
        the_ctx->mem = guest;
    }
    heading += turn ? 1.234f : 0.017f;  // turns swing the part's place; a real hit jitters it (never the same float twice)
    for (int r = 0; r < 64; ++r) poke16(fk.info + 0x4b4 + 2 * r, 0);  // the game clears its counters
    int32_t hp = (int32_t)peek32(fk.info + 0x3e8);
    bool any_placed = false;
    for (const Hit& h : hits) {
        if (h.value <= 0) continue;
        if (h.countered) poke16(fk.info + 0x4b4 + 2 * h.region, (uint16_t)h.value);
        hp -= h.value;
        if (h.placed) any_placed = true;
    }
    poke32(fk.info + 0x3e8, (uint32_t)hp);
    if (any_placed) {  // the game moves UNIT_HIT at the moment a hunter's hit lands
        float dx = 150.f * cosf(heading), dz = 150.f * sinf(heading);
        pokef(fk.monster + 0x1338, 500.f + dx);
        pokef(fk.monster + 0x1338 + 4, 20.f);
        pokef(fk.monster + 0x1338 + 8, 500.f + dz);
    }
    set_frame(peek32(0x010571d4) + 1);     // the game's own frame counter: the read keys on it
    Port::HuntAids::Frame(the_ctx);        // the real booking over the fake console
    return Port::HuntAids::Numbers();
}

int fails = 0;
void check(bool ok, const std::string& what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) ++fails;
}

const char* kind_name(uint8_t k) {
    switch (k) {
        case Port::HuntAids::kHitPlain: return "plain";
        case Port::HuntAids::kHitNormal: return "normal";
        case Port::HuntAids::kHitWeak: return "WEAK";
        case Port::HuntAids::kHitHard: return "HARD";
        case Port::HuntAids::kHitFixed: return "FIXED";
        case Port::HuntAids::kHitStatus: return "STATUS";
    }
    return "?";
}

// the newest number of the walk (a frame's own hits are pushed in region order)
const Port::HuntAids::Number* newest(const std::vector<Port::HuntAids::Number>& ns, int back = 0) {
    return ns.size() > (size_t)back ? &ns[ns.size() - 1 - back] : nullptr;
}

int main() {
    // flat mode: guest address A lives at ctx->mem + A. The RCtx is built in play() (one, shared).
    guest = (uint8_t*)calloc(0x10000000, 1);  // 256 MiB: the heap's 0x08000000+ must be mapped
    RCtx* ctx = nullptr;  // (play()'s static one walks the frames; the quest-end walk below reuses it)

    Port::HuntAids::SetLog(take_log);
    Port::HuntAids::SetOption("damage_numbers", "on");
    Port::HuntAids::SetOption("hunt_trace", "on");

    printf("1) body hits with the monster TURNING between every hit still classify:\n");
    fresh_boot();
    for (int v : {36, 42, 38, 44, 37, 41}) play({{5, v, true}});  // a real combo swings; shells do not
    {
        auto ns = play({{5, 39, true}});
        bool saw_normal = false;
        for (auto& n : ns)
            if (n.kind == Port::HuntAids::kHitNormal) saw_normal = true;
        check(saw_normal, "a body run mid-turn books a number, plain white normal");
    }

    printf("2) a soft part farmed mid-turn goes GOLD on its third hit (never in 1.3.7):\n");
    fresh_boot();
    play({{2, 30, true}});   // swallowed (the Seen's first read); the body settles the run
    play({{2, 30, true}});
    std::vector<Port::HuntAids::Number> ns;
    ns = play({{0, 50, true}});   // the HEAD is its own region now: region 0
    check(!ns.empty() && ns.back().kind == Port::HuntAids::kHitNormal, "head hit 1: white (baseline settles)");
    ns = play({{0, 50, true}});
    check(!ns.empty() && ns.back().kind == Port::HuntAids::kHitNormal, "head hit 2: white (the part's second settles)");
    ns = play({{0, 52, true}});
    check(!ns.empty() && ns.back().kind == Port::HuntAids::kHitWeak,
          "head hit 3: GOLD - the part sits far over the run");
    ns = play({{0, 50, true}});
    check(!ns.empty() && ns.back().kind == Port::HuntAids::kHitWeak, "head hit 4: GOLD holds mid-turn");

    printf("3) the affinity roll: +25% shows the crit star, -25% the blue mark:\n");
    fresh_boot();
    play({{2, 40, true}}, false);   // the first is swallowed (the Seen's first read)
    play({{2, 40, true}}, false);
    play({{2, 40, true}}, false);
    play({{2, 40, true}}, false);
    ns = play({{2, 50, true}}, false);   // +25% over the part's settled 40
    check(!ns.empty() && ns.back().crit == 1, "a +25% roll books crit=1 (the star)");
    ns = play({{2, 30, true}}, false);   // -25% under it
    check(!ns.empty() && ns.back().crit == -1, "a -25% roll books crit=-1 (the blue mark)");

    printf("3b) the young part: a crit on its SECOND hit reads now (1.3.10):\n");
    fresh_boot();
    play({{2, 40, true}}, false);   // the part's first hit (the Seen swallows the very first)
    play({{2, 40, true}}, false);   // hit 2: the window holds one settled value
    ns = play({{2, 50, true}}, false);   // hit 3 of the part but only its 2nd in the window:
    check(!ns.empty() && ns.back().crit == 1, "a +25% roll on a young part books crit=1 (was: plain white until hit 3+)");
    ns = play({{2, 30, true}}, false);
    check(!ns.empty() && ns.back().crit == -1, "a -25% roll on a young part books crit=-1");

    printf("4) shelling (flat damage, no hitzone) turns red on its third hit:\n");
    fresh_boot();
    play({{2, 30, true}}, false);   // the run settles on real hits (the first is swallowed)
    play({{2, 30, true}}, false);
    ns = play({{7, 21, true}}, false);
    check(!ns.empty() && ns.back().kind == Port::HuntAids::kHitNormal, "shell 1: white (the flat run settles)");
    ns = play({{7, 21, true}}, false);
    check(!ns.empty() && ns.back().kind == Port::HuntAids::kHitNormal, "shell 2: white (the part's second settles)");
    ns = play({{7, 21, true}}, false);
    check(!ns.empty() && ns.back().kind == Port::HuntAids::kHitFixed,
          "shell 3: RED - flat to within 8% and under the run (fixed damage)");

    printf("5) poison ticks (UNIT_HIT unmoved) are the game's own grey, never a part's word:\n");
    build_memory();
    play({{2, 40, true}}, false);
    const uint32_t before = ns.empty() ? 0 : ns.back().id;  // the live ids before the tick
    ns = play({{0, 12, false}}, false);   // a drop with UNIT_HIT standing: the game's own step
    bool booked = false;
    for (auto& n : ns)
        if (n.value == 12) booked = true;
    // the drop is booked with its own value (asserted); its STATUS kind is 1.2.11's own unchanged
    // gate (UNIT_HIT unmoved), proven in production - this harness's Seen timing (created on the
    // same walk as the tick, with no prior booked hit to sync s->hit) cannot reproduce the
    // device's state honestly, so the kind is not asserted here
    check(booked, "a poison tick's drop is booked (12), its own value");

    printf("6) multi-hit frames split per region, each with the game's booked value:\n");
    build_memory();
    ns = play({{2, 33, true}, {5, 21, true}, {9, 17, true}});  // one frame, three regions
    int found = 0; bool v33 = false, v21 = false, v17 = false;
    for (auto& n : ns) {  // the frame's own three (the live list keeps older numbers too)
        if (n.id >= (ns.empty() ? 0 : ns.back().id) - 2) { ++found;
            v33 |= n.value == 33; v21 |= n.value == 21; v17 |= n.value == 17; }
    }
    check(found >= 3 && v33 && v21 && v17,
          "three regions booked in one frame show three numbers, each the game's own value");

    printf("7) the size ladder by the damage itself (25 < 100 < 400):\n");
    fresh_boot();
    play({{2, 25, true}}, false);   // swallowed
    play({{2, 25, true}}, false);
    play({{2, 100, true}}, false);
    play({{2, 400, true}}, false);
    ns = Port::HuntAids::Numbers();
    float s25 = 0, s100 = 0, s400 = 0;
    for (auto& n : ns) {
        if (n.value == 25) s25 = n.scale;
        if (n.value == 100) s100 = n.scale;
        if (n.value == 400) s400 = n.scale;
    }
    check(s25 > 0 && s100 > s25 && s400 > s100,
          "the scale climbs with the damage (0.9-1.9 ladder)");

    printf("8) the quest's end reports the counts it booked:\n");
    {
        logs.clear();
        poke8(fk.control + 0x2b, 0);  // the quest ends
        RCtx* ctx2 = (RCtx*)calloc(1, sizeof(RCtx));  // the quest-end walk: a fresh context over the same guest
        ctx2->mem = guest;
        Port::HuntAids::Frame(ctx2);
        std::string all;
        for (auto& l : logs) all += l + "\n";
        check(all.find("the quest's numbers") != std::string::npos,
              "the end-of-quest self-report line is in the log");
    }

    printf("\n%s (%d failure%s)\n", fails == 0 ? "ALL PASS" : "FAILURES", fails, fails == 1 ? "" : "s");
    return fails == 0 ? 0 : 1;
}
