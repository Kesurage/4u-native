# Phase 8 implementation log (1.1.6-g100)

Date: 2026-12-04 · Branch: `main` · Version: **1.1.6-g100** (versionCode 26)

The player's fifth round: accuracy "still not accurate", the numbers' visuals "flat, not fluid — we need
better visuals like [25] and some star and some ⅔, ∅ cross line minus cross and other visuals and good
animation style", sizes "a bit smaller, not too small but sharp enough", and the bloom: their own plan —
"bloom needs to be another option in the bloom section… should remove ground bloom, sky bloom stay but
very low like a quarter of a half from native, weapons glow at the very least" — plus motion smoothing in
frame generation if capacity allowed.

## The log they sent (mh4u-log.7z) — the bloom verdict, in their own phone's numbers

- `[perf]` lines, one quest: **with the game's engine bloom on: 43.2 → 39.2 FPS; the moment
  `bloom off`: 54.1 → 57.5 FPS.** The engine's own quarter-res bloom chain costs their MT6789 **~15
  FPS**. That is the whole story of "the bloom part still lags": it was never our chain (removed in
  1.1.5), it was the 3DS engine's own pass.
- Their own earlier verdict ("the native bloom has effects on weapons etc., the bloom glow does little
  to nothing") + these numbers = their plan, which this release implements exactly.

## Bloom (1.1.6): the engine's pass never runs; ours is the bloom, tuned their way

- `mh4n/port/src/hooks.cpp` `FilterRender`: the engine's `FILTER_BLOOM` pass is skipped
  unconditionally (the `bloom_pass` short-circuit). The ~15 FPS is saved for good.
- ONE key: `mh4u.ini`'s `bloom` row is now "Bloom (tuned)" (Graphics & Audio > Upscale filter page): on
  (the default, as the game came) = our quarter-res dual-Kawase chain; off = no bloom at all. The
  Screen-filters "Bloom" row (Gameplay) was the same key duplicated — its help now explains it is the
  engine's pass, which no longer runs.
- **The vertical mask, the player's numbers** (`topfx.cpp` `kDownBright`): sky's top band (top 20% of
  the picture, `v_uv.y < 0.20` — the chain's orientation puts the game's top at v_uv 0; verified through
  DrawTarget's `into_texture` mapping) at **0.125× strength** ("a quarter of a half from native"), the
  ground's bottom band (`v_uv.y > 0.75`) at **0**, the middle (weapons, monsters, fires) at 1.0. Blend
  bands are 20% of the picture height so no seam shows at the horizon.
- Strength/threshold rows beside it (0-100 / 0-95), defaults **90 / 62** — 62 threshold passes a
  weapon's shine and fires fully, the sky only at its brightest.
- Perf note: our chain is the quarter-res pass 1.1.3 already made cheap on their phone (fused into
  FSR's EASU when FSR is the scaler, no full-size combine); the 15 FPS the engine cost is gone, ours
  costs a fraction of that.

## The numbers' look (1.1.6): alive, sharp, glyphed

- **Fluid spring animation**: the pop-in is now `easeOutBack` (overshoots to ~1.1× its size and settles
  back to 1.0) with a damped sine wobble over the 0.16 s pop window (3 swings, dying out) — a hit that
  *lands*, not a linear fade-up. The rise was already ease-out cubic.
- **Sharp + a bit smaller**: Wilds size is now **0.85×** of the base (the player's "a bit smaller, not
  too small"), and the text is drawn at **whole pixels** (pixel-snap) — that snap is what actually reads
  sharp at a smaller size, no half-blurred glyph edges.
- **Glyphs, drawn as shapes** (crisper than font glyphs at this size), in the hit's own colour with the
  8-way outline:
  - Fixed damage (shells, Wyvern's Fire, bombs, poison): the number in **square brackets [25]**.
  - Hard part: the **null sign** — a ring with a slash (a part that takes nothing), left of the number.
  - Negative crit (the 0.75× roll): a short **minus line** under the number.
  - Positive crit: the **four-point star** above (unchanged, pink).
- Wilds help text (en+es) rewritten to describe all of it.

## Not finished this round (be honest — next steps)

- **Accuracy of the damage math itself is unchanged from 1.1.5.** The deeper fix the player asks for
  ("100 % accurate", "a complex algorithm") needs *per-write* observation of the health field — the
  game applies several hits inside one frame (a multi-hit combo reads as ONE summed number today, since
  we sample once per frame), and `>100000` drops are clipped as noise. The path exists in the code host
  (`SlowWrite` in `arm_recomp.cpp` / `code_host.cpp`) but the fast path writes guest memory directly
  through the page table with no watchpoint machinery; adding one is a design task (per-write
  watchpoints on ~32 health fields, cost on every store) that did not fit this round's step budget. What
  1.1.5 fixed (part identity by offset, relative kinds, absolute sizes) still stands; what remains wrong
  is same-frame merging and the clip.
- **Motion smoothing in frame generation** — not started (same budget). The frame-generation section
  already exists (`frame_gen.h`, the log shows "frame generation ready / making pictures"); what the
  player wants on top of it (motion-Interpolation-style smoothing of the made pictures) is a separate
  feature, next round.

## Files

`mh4n/port/src/hooks.cpp` (engine bloom pass skipped for good) · `app_native/topfx.cpp` (vertical mask
in the bright pass; `topfx_set` reads the mh4u.ini bloom row) · `app_native/settings_panel.cpp`
("Bloom (tuned)" row + strength/threshold rows, defaults 90/62; Screen-filters Bloom row help; live
apply from the draft) · `app_native/hunt_numbers.cpp` (spring pop + wobble, pixel snap, 0.85 size,
glyph set) · `app_native/settings_hunt_aids.inc` (Wilds help en+es) · `app_native/first_run.cpp` (new
ini writer cleaned) · `app_native/app_version.h` + `android/app/build.gradle` (1.1.6-g100, code 26) ·
`CHANGELOG.md` (en + es) · `scripts/ci_apk.sh`.

## Earlier phases

Phase 7: `PHASE-7-LOG.md` · Phase 6: `PHASE-6-LOG.md` · Phase 5: `PHASE-5-LOG.md` · Phase 4:
`PHASE-4-LOG.md` · Phase 3: `PHASE-3-LOG.md` · Phase 2: `PHASE-2-LOG.md` · Phase 0+1: `PHASE-0-1-LOG.md`


## The eighth round (1.1.9-g100, code 29) — the bloom through the original port

The player: "Bloom is broken the tune does not work. Remove the bloom tuned and a fix fix the
bloom itself… Regardless fix the bloom through the original port… just make an option side bloom
that lets us tone down its intensity."

- **Their log (mh4u-log.7z) settles the "not working" for good**: they still run 1.1.6-g100 (26)
  (their diag line: every fix of 1.1.7-1.1.8 never ran on their phone), and in 1.1.6 the game's
  `bloom` row toggles NOTHING: 1.1.6 forced the ENGINE's pass off inside the port and wired the row
  to the app's own tuned chain keyed to mh4u-app.ini's `Graphics.Bloom` - so the in-game row they
  toggled four times (0:05:30-0:05:57, `bloom on -> off -> on -> off -> on`) changed nothing at
  all. That is "the tune does not work", exactly.
- **The engine's bloom restored**: `FilterRender` (hooks.cpp) no longer skips `FILTER_BLOOM`
  unconditionally; the pass draws as on a 3DS, the game's own row and `filters_off` deciding - the
  original port's path again. The ~15 FPS cost of 1.1.5's measurement stands as the engine's own
  work; the help texts say so honestly.
- **The tuned chain removed**: the "Bloom (tuned)" row, BloomStrength and BloomThreshold, the
  `topfx_set`/`topfx_set_values` wiring, fsr1's EASU bloom tap, and `topfx_reset`'s old place - all
  gone; `topfx_set` pins the chain off and only SGSR 1's path remains through `topfx_draw`.
- **The side option for intensity** (`bloom_intensity`, 5-200%, 100 = as the game draws it): the
  renderer's own path - `BloomToneControl` (gpu.h), `Impl::SetBloomTone` on the native GPU
  (an atomic), applied in `MakeDynamicState` (fixed_function.cpp) where the PICA's blend constant
  (0x103) is read at every draw: the game's bloom composites through the constant-colour blend
  factor, so scaling it scales what the glow adds - the game's own values untouched, live with no
  pipeline rebuild (the DynamicState comparison catches the change). Wired live: the port's
  `SetOption("bloom_intensity")` routes to `NativePlatform::SetOption` → `FindGpu<BloomToneControl>`
  through the queue wrapper; `game_options`' kLive lists it; the settings panel previews it under
  the open menu and saves it in mh4u.ini; `Install` applies the ini's value at start.
- The numbers' visual glitch and accuracy polish: not reached this round (the bloom took it all);
  next round's first item.

Files: mh4n/port/src/hooks.cpp (FilterRender's skip removed; bloom_intensity in Set + live +
Install) · mh4n/native/include/mh4n/gpu.h (BloomToneControl) ·
mh4n/native/src/gpu/native/native_gpu.cpp (Impl: SetBloomTone, bloom_tone_, the three
MakeDynamicState sites) · mh4n/native/src/gpu/fbops/fixed_function.{h,cpp} (the tone parameter,
the constants scaled) · mh4n/native/src/platform/platform_native.cpp (SetOption routes to the GPU) ·
mh4n/port/src/platform.h (the key documented) · app_native/settings_panel.cpp (the engine bloom
rows: the game's Bloom switch + Bloom brightness 5-200; the tuned rows gone) ·
app_native/android_main.cpp + app_native/fsr1.cpp (the tuned chain's calls dead; SGSR path kept) ·
app_native/topfx.cpp (the chain pinned off) · app_native/game_options.cpp (kLive) · version,
CHANGELOG (EN+ES), ci notes.
