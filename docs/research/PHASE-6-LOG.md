# Phase 6 implementation log (1.1.4-g100)

Date: 2026-12-04 · Branch: `main` · Version: **1.1.4-g100** (versionCode 24)

The player's third session, four verdicts: the damage numbers' visuals "still showing white or yellow" and "I don't
think it's accurate", "plain with no animations"; the bloom "still not working / still lags"; new "line shadows"
beside area walls; frame generation left working; the fps drop explicitly out of scope ("don't worry about it for
now"). The log (`unpack/mh4u-log-3/mh4u-log.txt`) is from **1.1.3** — the first session where SGSR 1 actually ran.

## What the log said, and what it meant

- `topfx ready (…), SGSR 1 on, bloom on` and `topfx: the top screen 1200x720 shown at 1594x706, SGSR 1` — 1.1.3's
  Mali fix worked; the player's upscale path ran SGSR for the first time ever (then they switched
  `Graphics.Upscale sgsr1 -> fsr1` at 1:13). **The "line shadows" are the sharpeners**: SGSR at Qualcomm's full
  EdgeSharpness 2.0 (their shader's own value, previously unreachable on this phone), plus `Fsr1Sharpness=100` —
  RCAS at full strength. Over-sharpening's ringing is exactly a bright and a dark line along each high-contrast
  edge (the walls). **Fix**: SGSR's EdgeSharpness is 1.6 (crisp, no ring), the FSR sharpness row tops at 95, both
  apply sites scale by /95, and the row's help says what 100 did.
- `mh4u.ini: bloom=off` the whole session (the game's own 3DS filter), while `Graphics.Bloom=on` with strength
  70→45 and threshold 95→65→45. **The threshold of 95 was mathematically empty**: the bright pass's own 4-tap
  average happens *before* the threshold, so at 95 (242/255) only a region averaging 243+ passes — a sky at 250,
  and nothing in MH4U's picture. The player asked whether the app's bloom and the game's are separate — they are:
  `Graphics.Bloom` (the app's glow) vs `bloom` in mh4u.ini (the game's engine filter, a different thing, off in
  their ini all along). **Fix**: the bright pass has a soft knee (15 % + 25 % of the threshold's range below the
  threshold fades in; over it, full) — at 95: 250/235 glow fully, 220 at 0.7, ground stays clean; at 60 strong
  parts glow. Verified numerically before writing. The help texts say the two blooms are separate, and that if
  nothing glows, lower the threshold first.
- The damage numbers' verdict "still white or yellow, not accurate" — confirmed by reading 1.1.3's model: the kind
  compared each *hit* to the monster's run, so colour could only flip on an outlier hit; the grey (hard) needed a
  sustained run below 0.75× EMA, and fixed damage required *value* < 0.4× EMA (a bomb's 100 isn't, so bombs came
  out white). **Fix**: the model changed — the *part* is classified, not the hit. A combo on one place (within 20
  units) builds that part's own baseline (`place_ema`, EMA 0.7/0.3); the part's baseline against the monster's run
  is the part's softness: ≥1.20× → kHitWeak (yellow) on **every** hit to that part, ≤0.80× → kHitHard
  (grey-white) on every hit, else white; three hits settle a part's word. Unplaced drops (no `UNIT_HIT` write:
  bombs, poison) → kHitFixed (red), unconditionally — that matches Wilds' red fixed damage honestly, and the old
  <0.4× value test is gone. The crit (1.1.3) rides on the part's baseline unchanged.
- "Plain with no animations": the pop-in was 0.10 s from 65 % size (six frames at 60 fps — half too small to see),
  the rise a tenth of the screen, life 1.0 s. **Fix**: Wilds life 1.2 s (`kWildsSeconds`), pop 0.16 s from 45 %
  (`kWildsPopNs`), rise doubled (fifth of the screen), the number kept 1.2 s in the hook (`Numbers()` and the
  erase filter both use `max(kNumberSeconds, 1.2)`).
- Frame generation: `the surface asks for 120 … the pictures are made`, then `60 (no pictures made: the limit)`
  at the menu, `the screen's refresh rate changed: 60 Hz now` — the 1.1.3 vote logic working as designed (menu →
  down-vote; the phone's own mode change followed). Nothing to fix.
- The fps drop (29.4 / 18.7 FPS stretches, SDLThread-heavy): out of scope per the player's own words this round;
  1.1.2's pacing fixes stand.

## Files

`hunt_aids.cpp` (part-baseline kinds, fixed unconditionally red, 1.2 s keep) · `hunt_numbers.cpp` (Wilds life/pop/
rise) · `topfx.cpp` (soft-knee bright pass, SGSR EdgeSharpness 1.6) · `settings_panel.cpp` (FSR sharpness row 95 +
help, bloom helps: two blooms, threshold guidance; panel apply /95) · `android_main.cpp` (apply /95) ·
`app_version.h` + `build.gradle` (1.1.4-g100, versionCode 24) · `CHANGELOG.md` (en + es) · `scripts/ci_apk.sh`.

## Honest limits

- Still no hitzone read from the game's own hit routine (no hookable address proven from primary sources this
  session; the code.bin is not in this sandbox). The part-baseline model is damage-relative; a part's colour is
  its damage *vs the monster's run*, so a monster uniformly soft everywhere shows white (no contrast to read), and
  the first three hits of a part are white. Elemental weakness vs raw is not told apart (elemental hits ride the
  same baseline).
- The crit remains the 1.2×/0.8×-of-part-baseline inference (a lucky proc can read as a crit).
- The bloom's knee numbers (0.15 + 0.25·range) are chosen by numeric testing, not measured on the device; if the
  glow still looks empty at 95, the threshold is the row to lower, and the help says so now.
- fps drops untouched this round by the player's instruction.

## Earlier phases

Phase 5: `PHASE-5-LOG.md` · Phase 4: `PHASE-4-LOG.md` · Phase 3: `PHASE-3-LOG.md` · Phase 2: `PHASE-2-LOG.md` ·
Phase 0+1: `PHASE-0-1-LOG.md`
