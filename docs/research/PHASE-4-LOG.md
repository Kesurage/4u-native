# Phase 4 implementation log (1.1.2-g100)

Date: 2026-12-04 · Branch: `main` · Version: **1.1.2-g100** (versionCode 22)

The player's second on-device testing (an Infinix X6882, Helio **G99**, Mali-G57 MC2 — a weaker chip than the G100 the
release targets) came back with three complaints: fps drops more frequent than before with spots at 20, the damage
numbers still never changing, and the bloom still not working while costing fps. The log they uploaded (`mh4u-log.7z`)
convicted specific defects; all are fixed.

## The log's own words, and what they meant

- `the display's vsync every 16.76 ms` on a `display mode @ 120.00001 Hz` panel — and `6.79 ms` in another session.
  **display_vsync.cpp** adopted any off-average Choreographer reading at once: one late or early callback between the
  two sampled vsyncs reads as half the period (or a fraction of it), and the whole pacing stack was built on the wrong
  number. The cadence flapped (`2 vsyncs` → `2 and 3` → `3` → `3 and 4` → `4 vsyncs a game frame` every few seconds in
  the log), frame generation's "half the refresh rate" gate computed against garbage, and the margin auto-raise
  (`presentation margin 25.1 ms`) hit its 3-period cap. **Fixed**: a reading unlike the average is held as a candidate
  and adopted only after it repeats 8 quarter-second samples in a row (2 s: a real rate change holds, a glitch does
  not); the vsync timestamp itself is still taken each sample.
- `presentation margin 25.1 ms` against `2 vsyncs a game frame` (16.7 ms). **present_pacing.cpp**'s margin raise had no
  relation to the cadence: past it, *every* frame is too late for its own slot, each slips a period, and the game falls
  down its own cadence — the "spots at 20" (3 periods of 8.37 ms ≈ 25 ms, the next stable slot). **Fixed**: the raised
  margin is capped at the smaller of 3 periods and (the last cadence's periods − 2 ms).
- `eglGetFrameTimestampsANDROID ... EGL_BAD_ACCESS` — 268 of them, every second or two, all session. The driver never
  answers the lateness query the margin raise feeds on; each failure still counted as "a late buffer" in the retry
  loop. **Fixed**: after 8 consecutive failures the timestamps feedback is given up for the surface (one log line),
  the margin stays at the display's deadline + 2 ms.
- The measured-rate cadence (1.1.1's fix) flapped too: a single hitch (a 34.2 ms frame, logged) or catch-up frame
  moved the EMA whole and with it the cadence. **Fixed**: only intervals within a third of the average (or of the cap)
  move the EMA — outliers drop out whole — and the chosen cadence is held until the measured rate really moves 5 %.
- `frame generation: the game falls behind its 60 FPS with the made pictures` — three pauses, `off until the game
  starts again`, then `making pictures` again a moment later, all session. With the panel at 120 Hz (1.1.1's
  start-up vote of 2× the limit) and `GPU 5.37 ms a made picture`, the G99 could not hold 60 real frames plus made
  pictures — the game ran at 22–47 while the *previous* release (no 120 Hz vote) held more. **Fixed**: the surface's
  frame-rate vote follows the verdict now (`frame_gen.cpp`): twice the limit only while pictures are really being
  made, the limit itself when frame generation gives up for good (the third pause) or is stopped over a second; the
  start-up 2× vote is gone from android_main.cpp. The log line `the surface asks for N frames a second` names which.
- `hooks: damage numbers: each hit's damage over the monster` with the Wilds style on — and the numbers never changed
  colour or size. **hunt_numbers.cpp line 126: `d.kind = n.kind;` overwrote the computed kind** (1.1.1's own bug: the
  colour branches were dead code from the day they were written), and the hook only ever wrote `kHitPlain`. **Fixed**
  (hunt_aids.cpp + hunt_numbers.cpp): the hook classifies each hit against its own monster's run of recent hits (a slow
  per-monster average, the first three hits settling it) — much over the run `kHitWeak` (yellow), much under `kHitHard`
  (grey-white), between `kHitNormal` (white), fixed damage (no hit place written, under 0.4× the run) `kHitFixed`
  (red); and the number's `scale` (the hit against the same run, continuous 0.7–2.0) sizes it — `size = base ×
  (0.8 + 0.4 × scale)`: twice the run ≈ 1.6× the size, a light hit 0.8×. No thresholds, no steps. The Burst run
  carries its last hit's kind and scale.
- `Graphics.Bloom=off, BloomStrength=0, BloomThreshold=0` in the ini — the first run wrote 0s, and 1.1.1's threshold
  clamp turned them into "glow nowhere" even once switched on. And "turning on bloom from the main side just tanks
  fps": **topfx's chain ended with a full-res combine and a full-res copy-back** — two full-resolution passes around a
  quarter-resolution chain. **Fixed**: the FSR 1 path's EASU shader adds the bloom itself (a second sampler, the
  half-size chain result, added after EASU's clamp); the combine and copy passes are gone — the bloom's cost on the
  player's path is now the quarter-res chain alone plus one bilinear tap in a pass that was already running. Turning the
  bloom on with a 0 strength brings it to the 35 % default the once (`add_bool_bloom`, settings_panel.cpp). The SGSR
  path keeps the in-place chain (rare, non-default; noted in topfx.h).

## Files

`display_vsync.cpp` (candidate/streak period) · `present_pacing.cpp` (timestamps give-up, margin cap, EMA inliers,
held cadence) · `frame_gen.cpp` + `android_main.cpp` + `GameActivity`'s caller (the vote follows the verdict) ·
`hunt_aids.cpp`/`hunt_aids.h` (per-monster run, kinds, scale) · `hunt_numbers.cpp`/`.h` (no overwrite, continuous
size) · `topfx.cpp`/`topfx.h` (`BloomChainToHalf`, `topfx_bloom_result`, gain-0 guards) · `fsr1.cpp` (EASU adds the
bloom) · `settings_panel.cpp` (bloom strength bump, FrameGen help) · `app_version.h` + `build.gradle` (1.1.2-g100,
versionCode 22) · `CHANGELOG.md` (en + es) · `scripts/ci_apk.sh` (the notes).

## Not done / limits, honestly

- The crit star still never fires: the game's own post-hit flags are not hooked (the crit chance is the weapon's
  affinity; a hit's damage alone cannot prove a 1.25×/0.75× crit). Deferred as before.
- The hook's kind model is damage-relative (the game tells no hitzone): a monster's *average* hit is white by
  definition, so a weapon that always hits the same soft part shows yellow, and one that always hits the same hard
  part shows grey-white only after the run settles (the first three hits are white). Honest about that; it needs no
  hitzone table (unverified from primary sources this session).
- `topfx_draw`'s SGSR+bloom path still uses the in-place chain (the combine+copy pair) — non-default (Upscale=sgsr1)
  and Qualcomm's shader is left untouched.
- The Wilds numbers' *place* was already the hit's own (UNIT_HIT projected with the frame's camera); nothing changed
  there this phase.

## Earlier phases

- Phase 3: `PHASE-3-LOG.md` · Phase 2: `PHASE-2-LOG.md` · Phase 0+1: `PHASE-0-1-LOG.md` · Research: `RESEARCH-LOG.md`
