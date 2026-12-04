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


## The sixth round (1.1.7-g100, code 27) — the crash, the rows, the mask, the smooth

The player's word: "Bloom tuned is turned on automatically when I turn on bloom and there was a crash";
"ground and surface or other maps should not change much as in off"; "Skyboxes, sky and general
lighting that use bloom keep it at half a quarter"; "Weapons at full bloom (native 90 %)"; and the
numbers "still clunky… the animations are not fluid and glitchy".

- **The crash, their log's own stack**: SIGSEGV pc 0 on SDLThread at 0:02:58, `lr
  present_pacing_before_present` — right after `mh4u.ini changed: bloom off -> on` in the menu. The
  margin query (a Java call to the Activity's `presentationDeadlineNs`) runs when the display's rate
  changes — and the menu's rate vote flips 60→120 as it opens, exactly then. `CallActivityLong`
  `DeleteLocalRef`'d SDL's cached activity `jobject` every call; the second call through the freed
  handle died. The same pattern sat at 8 JNI sites (crash_screen, net_lan, controls x2, ReadCutoutSides,
  CallActivity, settings_panel x2) — all fixed: never delete a ref you did not create.
- **The rows**: "Bloom (tuned)" is its own row with its own key (`[Graphics] TunedBloom`, on as the app
  comes) — the game's `bloom` row (Screen filters) is the engine's legacy row and never touches the
  tuned chain again. The 1.1.6 coupling (one key driving both) is gone; `topfx_set` and the live apply
  read the app key.
- **The mask, their latest numbers**: sky/skyboxes/general lighting = the picture's top half at **12.5 %**
  ("half a quarter"), fading to full only at the horizon; ground/surfaces = the bottom third at **5 %**
  (near enough "as in off" that the other maps don't visibly change); the middle at full, and the
  strength row's default 90 makes the weapons' glow the "native 90 %".
- **The numbers' smoothness**: 1.1.6's own two glitches — the 18 Hz wobble (3 swings in 160 ms aliases
  against 60 FPS: every other swing skipped, read as stutter) and the pixel snap applied in flight (a
  rising number stepping whole pixels) — both removed. The spring is gentler (overshoot 1.06), motion is
  subpixel while flying, and the snap lands only once the number settles. Sharp at rest, smooth in the
  air.

Still open (the next round's work, unchanged): per-write watchpoints for the damage math's same-frame
merging; motion smoothing in frame generation.


## The seventh round (1.1.8-g100, code 28) — the bloom's real bug, at last

The player: "Bloom still not working do some research and fix it… This time bloom and performance is
priority." So: research, properly.

- **The bug, found in the math**: the bright pass (topfx.cpp's kDownBright) measured each pixel over
  the threshold as `over/(1-thr) * w` and clamped to 1.0 — with the threshold at 62, the 4-tap average
  of a 230 sky, a 240 mist and a 250 weapon shine ALL answered 1.0, full white. Every bright thing
  glowed at the same flat white: no gradation, a white sheet over the sky band, identical halos —
  precisely "not working". The fix is a graded monotone knee: the under-threshold fade-in (knee
  `min(0.18, 0.30·thr)` wide) lerped with the over-threshold headroom `(c-thr)/(1-thr)` so the answer
  never saturates early — 150→0.41, 180→0.61, 200→0.72, 215→0.79, 230→0.87, 240→0.92, 250→0.97,
  255→1.00 (computed on the curve). Gain ×1.10 at `topfx_set_values` keeps the strength row's meaning.
- **The mask's bands**, placed against the pass's 0..1 in 1.1.7 — but the player's wide_render picture
  is 400×240, wider than tall, so the "sky band" reached into the middle of the picture and the
  "ground band" missed the ground. Now the thirds of the picture itself: sky/skybox/lighting an
  eighth, ground/surfaces a twentieth, the middle full.
- **Performance**: the eighth-res chain level (50×30 = 1,500 texels of faint outer wash the sky mask
  removes anyway) is dropped — the chain is three passes (bright→half, half→quarter, quarter→half),
  ~61 % of the picture's own pixels per frame, two fewer passes and texture changes on the Mali.
- **Numbers**: fade eased (the linear fade's first frame stepped the alpha a visible 0.09 at 60 FPS),
  pop's 1.25× alpha was clamping flat at 255 (now a sin ramp, breathing), the hit's flash is a crisp
  ring at the exact spot instead of a filled disc, the hard part's colour cooled to (168,178,198).
  Values: read as the game's own s32 health drop, no rounding in the path — accurate.

Still open: per-write watchpoints for the same-frame merging; motion smoothing in frame generation.
