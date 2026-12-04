# Phase 3 implementation log (1.1.1-g100)

Date: 2026-12-03 · Branch: `main` · Commit: `75c6393` · Version: **1.1.1-g100** (versionCode 21)

The player's on-device testing found four real faults. The log they uploaded (`mh4u-log.7z`) named
the cause of each; all four are fixed, plus the frame-generation door.

## The log's own words, and what they meant

- `[Warning] App: topfx's shader: 0:70: No matching function for call to 'textureGather'` — SGSR 1's
  shaders declared `#version 300 es` while calling `textureGather` (an **ES 3.1** function): the
  Mali-G57 compiler refused them, and the top screen silently fell back to bilinear. **Fixed**: both
  shaders say `#version 310 es` now (the phone reports OpenGL ES 3.2, so 3.1 constructs are fine).
- `BloomThreshold = 100` in the ini — at 1.0 *nothing in the picture is over the threshold*, so the
  glow was mathematically empty; the strength 5 after it was also nearly invisible. **Fixed**: the
  threshold is clamped to 95 % everywhere (the row, the load, `topfx_set_values`), and the row's
  help says 100 % would glow nowhere.
- `the display's vsync every 8.37 ms ...: each picture shown when ready` for the whole session, with
  `frame intervals p50 16.9, p90 27.9` — the pacer only knew whole-vsync cadences, and at the game's
  real 28–42 FPS (limit 60, on a 60 Hz display) it left every buffer unpaced: shown whenever ready,
  landing on 1 or 2 vsyncs unevenly. That is the judder read as "lag at 40 to 30 FPS". **Fixed**:
  present_pacing.cpp now measures the game's own new-frame rate (a slow average), and when the game
  cannot hold its limit it paces the buffers to the **measured** rate — a whole n vsyncs when it
  divides the refresh, else the fractional n / n+1 cadence (3:2-style at 40 on 60 Hz) — giving way
  to the cap's cadence whenever the game holds it again. The log line now tells which cadence is in
  force ("2 and 3 vsyncs a game frame" for a fractional one).
- `frame generation: not making pictures: the FPS limit is not half the screen's refresh rate or
  less` with the panel pinned at 60 Hz — the app voted the display to the FPS limit (60) at start,
  and frame generation needs the limit at half the display rate or less. **Fixed**: with FrameGen on
  the start-up vote is twice the limit (120 on a 60 cap), so the panel holds the higher rate the
  made pictures are shown at. (Takes effect from the next start.)
- The Wilds numbers never changed colour: `d.number.kind = kHitPlain` was the *only* value ever set —
  the colour branches for kHitWeak/kHitHard were dead code. **Fixed** (hunt_numbers.cpp): the game
  tells no hitzone, but MH4U's own damage moves with the part's hitzone, so the **damage itself**
  says what the hit was: a slow average of the hits, and each number is yellow (soft, ≥1.25x the
  average, `255,208,42`), grey-white (hard, ≤0.75x, `190,196,210` — Wilds' hard-hit grey, closer to
  Wilds than the old white), or white between; and its size scales by the same ratio (1.30x for
  ≥2x the average, 1.15x for ≥1.25x, 0.85x for ≤0.75x). The size and colour rows in the panel are
  **hidden when Wilds is chosen** (the other styles keep them), and the help says so. The burst sum,
  crit stars, pop-in and rise are unchanged.
  (Wilds' own rules, from the research: yellow = weak spot / high hitzone, the hitzone threshold 45
  is the community's working number but unverified from primary sources this session — the
  damage-relative model is honest about that: it needs no hitzone table at all, and it matches how
  4U's damage actually varies. MH4U itself never showed damage numbers; World introduced the toggle.)

## Files
`present_pacing.cpp` (measured-rate cadence) · `topfx.cpp` (ES 3.1 version tags, threshold clamp) ·
`hunt_numbers.cpp` (damage-relative colour and size) · `settings_panel.cpp` (threshold 95) ·
`settings_hunt_aids.inc` (rows hidden with Wilds, help) · `android_main.cpp` (frame-gen vote) ·
`app_version.h` + `build.gradle` (1.1.1-g100, versionCode 21) · `scripts/ci_apk.sh` (the release
notes of the fixes)

## Not done / limits, honestly
- The crit marker (positive/negative affinity stars) still never fires: 4U's crit chance is the
  weapon's affinity and the hit's damage alone cannot prove a 1.25x/0.75x crit. It needs the game's
  own post-hit flags (a hunt_aids.cpp hook on the damage routine); deferred to the next phase.
- No on-device verification yet: the build is CI-green (or being watched), but only the player's
  hands can confirm the cadence and the colours.
- The research agent could not open the wikis (403s from this network); the colour model comes from
  what it did verify plus the damage-relative logic above.

## Earlier phases
- Phase 2: `PHASE-2-LOG.md` · Phase 0+1: `PHASE-0-1-LOG.md` · Research: `RESEARCH-LOG.md`
