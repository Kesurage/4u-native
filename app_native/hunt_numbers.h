// Damage numbers (1.0.1, off unless the player turns them on: Graphics & Audio > Screen and HUD): the port finds each
// hit's damage and its place on the top screen (mh4n port/src/hunt_aids.h), the app draws it here, over the top screen's
// picture and under the touch controls, never in the game's picture.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <vector>

// One number as it is drawn: the text's centre (window pixels), its height, its opacity (0..1) and its value; (Burst)
// how many hits it holds; (Wilds) what the hit was and whether it critted, for the colour and the marker, and when it
// was born (the crit's star sweeps in from then)
struct HuntNumberDrawn {
    float x = 0, y = 0, size = 0, alpha = 0;
    int value = 0;
    int hits = 1;
    std::uint8_t kind = 0;      // the hit as the game showed it (hunt_aids.h's kHit*)
    std::int8_t crit = 0;       // 1 a positive crit, -1 a negative one, 0 neither
    float scale = 1.0f;        // (Wilds) the hit against its monster's own run of hits: the size by it, continuous
    std::int64_t born_ns = 0;   // (Wilds) the hit that made it, for the star's sweep
};

// The numbers' styles ([Graphics] DamageNumberStyle): Classic as they came; Outlined, a thick outline and a jump in;
// Compact, smaller and shorter; Burst, a run of hits on one monster summed in one number (mh4n's damage_number_burst)
// that jumps at each hit, stays put and shows how many hits it holds; Wilds, the Monster Hunter Wilds system: the
// colour by what the hit was (a soft part yellow, a hard one white, fixed damage red), a small four-point star over
// the number on a critical hit (pink) or under it on a negative one (blue), a jump in on the crit, the thick outline.
// The player's DamageNumberColour does not apply to it: the kinds colour it as the game means it.
enum HuntNumberStyle { kStyleClassic, kStyleOutlined, kStyleCompact, kStyleBurst, kStyleWilds };

// Where the numbers dealt in the last second go on a top screen drawn at `top` (window pixels), at `now_ns` (the steady
// clock's): each rises 8% of the screen's height while it lasts and fades in its last 40%; its text `text_height` of the
// screen's height (Medium, 7.5%: 18 of the console's 240 lines; Small 4%, Large 10%), whole pixels. Numbers off the
// picture are left out.
std::vector<HuntNumberDrawn> hunt_numbers_layout(const SDL_FRect& top, std::int64_t now_ns, float text_height = .075f,
                                                 int style = kStyleClassic);

// Draws them (Dear ImGui's background list, clipped to the top screen) at the player's size and colour ([Graphics]
// DamageNumberSize / DamageNumberColour, read every half second); nothing while the option is off.
void hunt_numbers_draw(const SDL_FRect& top);
