// (1.3.9) GENERATED from app_native/hunt_numbers.cpp's own digit table (audit_digits_139)
#pragma once
#include "imgui.h"
struct DigitDef { const float* pts; int n; bool closed; };
template <int N> constexpr DigitDef make_digit(const float (&p)[N][2], bool closed = false) {
    return {&p[0][0], N, closed};
}
constexpr float D0[][2] = {{1,9},{1,1},{3.4,0},{4.6,0},{5,1},{5,9},{4.6,10},{3.4,10},{1,9}};
constexpr float D1[][2] = {{2.6,1.8},{3.2,0},{3.2,10},{2.3,10},{4.1,10}};
// (1.3.9) the audit's pixel-read caught two shape bugs 1.3.6 shipped: the 1 leaned bare (a flag and a
// stem, the whole left column empty - "10" read lopsided) and the 4's crossbar TIP met its diagonal
// exactly, so the pocket between them closed and rastered as a filled wedge under the bar. The fixes:
// the 1 gets its left edge (a stem standing at the cell's optical centre, the flag kept); the 4's
// crossbar now stops short of the diagonal - the pocket stays open, as an open hairline 4 reads.
constexpr float D1V2[][2] = {{3.9,10},{3.9,0},{2.2,1.6},{3.9,1.0}};
constexpr float D2[][2] = {{1,2.4},{1.5,1},{2.8,0},{4,0},{5,1},{5,2.4},{4.2,3.8},{1,9},{1,10},{5,10}};
constexpr float D3[][2] = {{1,1.2},{1,1},{2.2,0},{3.9,0},{5,1.1},{5,2.7},{4.2,4},{3.4,4.2},{4.5,4.9},{5,6},{5,8.9},{3.9,10},{2.1,10},{1,9},{1,8.8}};
constexpr float D4[][2] = {{5,10},{5,0},{2.2,5.8},{5,5.8}};  // (1.3.9) the crossbar's left tip stops SHORT of
                                                              // the diagonal: the pocket between them stays
                                                              // OPEN (1.3.6's {0.8} met it and rastered a
                                                              // filled wedge - the audit's pixel-read caught it)
constexpr float D5[][2] = {{4.7,0},{1,0},{1,4.6},{3.9,3.9},{4.6,4.4},{5,6},{5,8.9},{3.9,10},{2.1,10},{1,9},{1,8.8}};
constexpr float D6[][2] = {{4.8,1.6},{4.8,1},{3.9,0},{2.2,0},{1.2,1},{1,2.2},{1,8.8},{2.1,10},{3.9,10},{4.9,8.9},{5,7.5},{4.8,6.2},{3.9,5.2},{2,5.2},{1,5.9}};
constexpr float D7[][2] = {{0.7,0},{5,0},{2.6,10},{1.8,10}};
constexpr float D8[][2] = {{1,1.4},{1.7,.3},{3.9,.3},{4.9,1.5},{4.8,3},{1.4,6.6},{1,8.5},{1.8,9.8},{3.9,9.8},{5,8.6},{4.9,6.9},{1.3,3.2},{1,1.4}};
constexpr float D9[][2] = {{5,4.1},{4,4.8},{2.1,4.8},{1.2,3.8},{1,2.5},{1.1,1.1},{2.1,0},{3.9,0},{5,1.2},{5,7.8},{4.8,9},{3.8,10},{2.1,10},{1.2,9},{1.2,8.4}};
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
