# Contributing this fork upstream — a merge guide for the 4u-native developer

This fork (`Kesurage/4u-native`, branch `main`, versions 1.1–1.1.9-g100, versionCode up to 29) grew
out of your port, driven by one player's Helio G100 phone and their logs. Everything is meant to be
taken piecemeal: the fork is a straight descendant of your `main` (no history rewrite), so any part
can be cherry-picked, and the notes below say where each thing lives and how it behaves.

## How the work is organised

- **One release per round**, each answering the player's tested feedback. `CHANGELOG.md` holds every
  round in English and Spanish; `docs/research/PHASE-*-LOG.md` are the engineering logs behind them
  (what the player's log showed, what was changed, where).
- The work is **AI-assisted** (drafting and research) under a human maintainer who tests every build
  on the device before it ships. Nothing here is untested.

## What changed vs upstream, by area

### 1. Frame pacing and fps (1.1-g100)
- `mh4n/port/src/hooks.cpp`: the fractional VBlank cadence — a cap the panel can't divide evenly
  holds every frame twice as long (59.83 → ~40 fps); the limiter now picks a steady cadence and
  marks when the game holds the frame. `Pace`/`LimiterSleep` options.
- `app_native/android_main.cpp` + `frame_gen.cpp`: frame generation's vote and the half-refresh gate
  (never interpolates when the game already holds the cap).

### 2. Upscalers (1.1-g100)
- `app_native/fsr1.cpp`: FSR 1.2 fixes — EASU runs in gamma space (the docs' requirement; linear-in
  washed the picture), RCAS sharpness default pulled to the ringing limit.
- `app_native/topfx.cpp`: SGSR 1 (Qualcomm, BSD-3 notices kept in `THIRD_PARTY_NOTICES`) fused into
  one pass; on Mali it needs `highp` constructor guards (the G99/G100 driver rejects `mediump` math).
- Settings: `[Graphics] Upscale = smooth | fsr1 | sgsr1`, `Fsr1Sharpness` (0–95).

### 3. Bloom (1.1.9-g100, the current state)
- **The engine's own bloom pass runs again**, through the original port:
  `mh4n/port/src/hooks.cpp` `FilterRender` no longer skips `FILTER_BLOOM`; the game's `bloom` row and
  `filters_off` decide, as upstream.
- **The app's own tuned chain is removed** (it existed in 1.1–1.1.8: quarter-res dual-Kawase with a
  vertical mask). `app_native/topfx.cpp` is SGSR-1-only now; `fsr1.cpp`'s EASU bloom tap is dead.
- **`bloom_intensity`** (5–200 %, 100 = as the game draws it), the player's side option to tone the
  engine's glow: `mh4n/native/include/mh4n/gpu.h` adds `BloomToneControl`;
  `mh4n/native/src/gpu/native/native_gpu.cpp` `Impl::SetBloomTone` (atomic, renderer-thread safe);
  `mh4n/native/src/gpu/fbops/fixed_function.{h,cpp}` `MakeDynamicState(state, bloom_tone)` scales the
  PICA blend constant (0x103) — the game's bloom composites through the constant-colour factor, so
  scaling it tones what the glow adds, live, with no pipeline rebuild;
  `mh4n/native/src/platform/platform_native.cpp` `SetOption` routes the key to the GPU;
  the settings panel previews and saves it.

### 4. Hunting aids (1.0.1–1.1.6-g100)
- `mh4n/port/src/hunt_aids.cpp`: monsters-on-map paint, per-hit damage numbers over the monster, the
  parts' identity by offset (a walking monster's head stays the same head), fixed-damage rules
  (shells, Wyvern's Fire), the absolute size ladder.
- `app_native/hunt_numbers.cpp` / `hunt_bars.cpp`: the Wilds-style numbers (colour by part, the
  bracketed fixed damage, the crit marks) and the monsters' health bars, drawn in the app's overlay.
- Settings: `monsters_on_map`, `damage_numbers`, `damage_number_burst`, `monster_health_bar` (mh4u.ini),
  `DamageNumberSize`/`Colour`/`Style` (mh4u-app.ini).

### 5. Touch and HUD (1.0–1.0.2-g100)
- Quick items (`quick_items.cpp`), the bow layout and gyro aim (`bow_aim` hook + app side), HUD size
  and per-part moves (`hud_size`, `hud_<part>`), single-screen mode hardening
  (`mh4n/port/src/onescreen.cpp` after Heavenfall's arrangement), quest/touch overlays.

### 6. The renderer itself (1.1-g100)
- `mh4n/native/src/gpu/native/native_gpu.cpp`: the tile-draw path for narrow sources (the bloom
  buffers' ~110 small copies a frame became one instanced pass), memory budgets by device
  (`memory_budget.h`), Adreno blend-plan workarounds, PS1 filter, async screen transfers.
- `mh4n/native/src/display_mem/`: shared-screen pictures for the app's compositor (the AHardwareBuffer
  path the Android app draws through).

## What to take, what to leave

- **Take**: the pacing work, the FSR fixes, SGSR 1, `bloom_intensity` (small and self-contained),
  the hunting aids, the touch/HUD comforts — each is independent of the others.
- **Leave, if you prefer your own**: the Low-end modes and the app's colour grade — they are tastes
  the one player chose, not fixes.
- The `g100` suffix in versions marks the fork's device-specific tuning (Helio G100, Mali-G57 MC2,
  MT6789); the code itself has no device gates beyond the documented ones (Mali SGSR guards, Adreno
  driver checks).

## Housekeeping

- `patches/` holds the code-patch texts the CI regenerates against your HEAD; they apply clean.
- `scripts/ci_apk.sh` builds the APK in GitHub Actions and publishes the release notes; releases are
  `g100-N`.
- The fork carries no game data: `tools/check_no_game_data.py` guards that in CI.
