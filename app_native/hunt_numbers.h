// Damage numbers (1.0.1, off unless the player turns them on: Graphics & Audio > Screen and HUD): the port finds each
// hit's damage and its place on the top screen (mh4n port/src/hunt_aids.h), the app draws it here, over the top screen's
// picture and under the touch controls, never in the game's picture.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <vector>

// One number as it is drawn: the text's centre (window pixels), its height, its opacity (0..1) and its value; (Burst)
// how many hits it holds; (mh4sd) what the hit was and whether it critted, for the colour and the marker, and when it
// was born (the crit's mark expands from then)
struct HuntNumberDrawn {
    float x = 0, y = 0, size = 0, alpha = 0;
    float pop = 1.0f;        // (mh4sd) the pop's scale on the settled size this frame (1.0: settled)
    int value = 0;
    int hits = 1;
    std::uint8_t kind = 0;      // the hit as the game showed it (hunt_aids.h's kHit*)
    std::int8_t crit = 0;       // 1 a positive crit, -1 a negative one, 0 neither
    std::uint8_t flags = 0;     // (1.3.6) the state marks (hunt_aids.h Number::flags), 0 until a reader exists
    std::uint8_t sharpness = 255;  // (1.3.13) the blade's derived tier 0..6 red..purple (255: not said)
    float scale = 1.0f;        // (mh4sd) the hit against its monster's own run of hits (kept for the trace)
    std::int64_t born_ns = 0;   // (1.3.6) the hit that made it, for the mark's beat
};

// The numbers' styles ([Graphics] DamageNumberStyle): Classic as they came; Outlined, a thick outline and a jump in;
// Compact, smaller and shorter; Burst, a run of hits on one monster summed in one number (mh4n's damage_number_burst)
// that jumps at each hit, stays put and shows how many hits it holds; mh4sd, the MH4U system damage look (once
// "Wilds", renamed 1.3.3 - it is this port's own MH4U damage reading, not another game's): the colour by what the hit
// was (a soft part orange, fixed damage purple, the game's own step blue, a warm white between), a pink star above a
// critical hit and a blue accent under a negative affinity, a 2 px true outline, the pop a scale on one settled size
// (0.70 -> 1.12 -> 1.0, time-eased). The player's DamageNumberColour does not apply to it: the kinds colour it.
enum HuntNumberStyle { kStyleClassic, kStyleOutlined, kStyleCompact, kStyleBurst, kStyleMh4sd };

// Where the numbers dealt in the last second go on a top screen drawn at `top` (window pixels), at `now_ns` (the steady
// clock's): each rises 8% of the screen's height while it lasts and fades in its last 40%; its text `text_height` of the
// screen's height (Medium, 7.5%: 18 of the console's 240 lines; Small 4%, Large 10%), whole pixels. Numbers off the
// picture are left out.
std::vector<HuntNumberDrawn> hunt_numbers_layout(const SDL_FRect& top, std::int64_t now_ns, float text_height = .075f,
                                                 int style = kStyleClassic);

// Draws them (Dear ImGui's background list, clipped to the top screen) at the player's size and colour ([Graphics]
// DamageNumberSize / DamageNumberColour, read every half second); nothing while the option is off.
void hunt_numbers_draw(const SDL_FRect& top);
