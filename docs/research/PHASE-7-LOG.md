# Phase 7 implementation log (1.1.5-g100)

Date: 2026-12-04 · Branch: `main` · Version: **1.1.5-g100** (versionCode 25)

The player's fourth round: "somewhat better" — the parts' colours still read white-only on a walking Great Jaggi
(their exact test: low-rank caravan 2-star, Gore Magala gunlance, "only hits show white, only Wyvern's Fire
shows a small difference"), the sizes "all the same, the calculations do not add up, don't just look at one
monster or one weapon", the numbers' visuals "plain", and the bloom: "remove the bloom glow and optimize the
native bloom… the native bloom has effects on weapons etc., the bloom glow does little to nothing — weapons
glow stays native". Plus the instruction: "research more about MH4U damage systems and monsters and fix it".

## The research (cited, and what it changed)

- **The MH4U damage formula** (GameFAQs guide, the-calculating-palico, Laxaria's bow guide):
  `damage = true raw × motion value × hitzone` (+ element × its hitzone; affinity 1.25/0.75). A part's damage
  ratio to another part is exactly its hitzone ratio — so a **relative** part-vs-monster-run model is the right
  shape, *if* the parts keep their identity long enough to build a baseline.
- **The hitzone dataset** (`the-calculating-palico` json/monster_data.json, 104 monsters, 558 parts): parts over
  45 cut = 37 %, under 25 = 20 %, between 42 % — the Wilds yellow/white/grey split is roughly a 37/42/20 world.
  **Great Jaggi: Head cut 75, Body 48** — a head combo is 1.56× the body. Head/body median across monsters:
  1.57. So the yellow cut belongs at ~1.15, the grey at ~0.85 (1.1.4 had 1.20/0.80).
- **Gunlance shells and Wyvern's Fire are fixed damage** (GameFAQs' gunlance FAQ: "No matter where a shell hits,
  it will always [do the same]… fixed damage is never affected by monster defense values") — the player's
  "only Wyvern's Fire shows a difference" was the fixed-damage path firing alone: 1.1.4's red rule only matched
  *unplaced* drops, and a shell's explosion IS placed. A flat run (<8 % spread, under the monster's run) is the
  shelling signature — now red from the fourth shell.
- **Wilds' colour legend** (Steam guide 3452187737, game8's damage-colours page): white = hard part, yellow =
  soft/weak point, orange = wound, red/pink crit markers — confirms the palette, and that *white-only* is the
  signature of a broken classifier, not of a bad palette.

## The bugs found, each with its cause

1. **Part identity broke on any moving monster** (the white-only hunt): 1.1.4 compared each hit's **world**
   place to the last hit's — a monster that walks 60 units between hits is never "the same part" within 20
   units. `place_hits` never reached 3 → never classified → white, forever. **Fix**: the part is its **offset
   from the monster's own centre** (UNIT_CENTER), which travels with the body; same-part window widened to 120
   units (a monster's own size — a turn doesn't invent a part, a tail-to-head change does). Verified by
   simulation: a walking Jaggi's head now holds its baseline; a body-run then head-combo flips yellow on the
   second head hit.
2. **Sizes were relative to each monster's own run** (the "all the same size"): on a 2600-HP Jaggi every
   low-rank poke reads ~1.0× of the run → identical sizes on every monster and every weapon. **Fix**: an
   absolute ladder — `scale = 0.9 + clamp((log10(damage) − 0.6) / 2, 0, 1)`, i.e. 25 → 0.95, 100 → 1.35,
   250 → 1.65, ≥400 → 1.9, the same for every monster and weapon, as Wilds sizes them. The hook computes it
   (hunt_aids.cpp); the app applies `clamp(n.scale, 0.9, 1.9)` directly.
3. **The numbers were plain text**: a bare `AddText` with a thin outline. **Fix**: a spawn flash (a soft ring of
   the hit's own colour over the first 0.25 s, one `AddCircleFilled`, no sprites), the pop-in already widened
   (1.1.4's 0.16 s from 45 %), a thicker Wilds outline (12 % of height, was 10 %), and the 1.2 s rise/fade.
4. **The app's post-process bloom removed, per the player's word**: the rows (Bloom glow / strength /
   threshold), the apply sites (panel + `topfx_set`), and the draft load all pin the chain off; an old ini's
   `Bloom=on` (written by 1.1–1.1.4) no longer runs it, and the next settings save writes `Bloom=off` back.
   What glows now is the game's own engine bloom — `mh4u.ini`'s `bloom`, the Screen filters' "Bloom" row —
   which glows the weapons' shine, the sky and the monsters' glowing parts in the picture the app already
   receives (the player's own observation: "the native bloom has effects on weapons"). It costs the app nothing
   now: the quarter-res chain never runs, the last GPU work the bloom cost is gone.

## Files

`mh4n/port/src/hunt_aids.cpp` (offset part identity, 120-unit window, 0.9/0.1 run EMA, 1.15/0.85 cuts, flat-run
shelling rule, absolute size ladder, `place_min`/`place_max` fields) · `app_native/hunt_numbers.cpp` (absolute
size application, thicker outline, spawn flash) · `app_native/settings_panel.cpp` (bloom rows removed, apply
sites force the chain off, draft loads off) · `app_native/topfx.cpp` (`topfx_set` pins bloom off) ·
`app_native/settings_hunt_aids.inc` (Wilds help rewritten for the new model, en+es) · `app_version.h` +
`build.gradle` (1.1.5-g100, versionCode 25) · `CHANGELOG.md` (en + es) · `scripts/ci_apk.sh`.

## Honest limits

- The classifier is still damage-relative: an *all-one-part* hunt has no contrast to read, and those numbers
  honestly read white until another part is struck (a real hunt mixes parts — the head is where players aim,
  and any body hit before it sets the run the head then beats). No hitzone table is read from the game itself:
  part names are not available at runtime without hooking the hit routine (its address is still unproven from
  primary sources; the code.bin is not in this sandbox).
- The flat-run shelling rule needs three shells before it says red (the fourth on); a mixed poke-and-shell run
  on one part will classify by the pokes' contrast.
- The crit remains the 1.2×/0.8×-of-part-baseline inference — a lucky roll can read as a crit.
- "Optimize the native bloom": the game's own bloom runs in the emulated console's renderer at its own cost;
  the app-side GPU cost is what was removed (the post chain). If the native bloom still costs the phone, the
  Screen filters' Bloom row is the one to turn off — that row is the game's own work, not ours to re-tune.

## Earlier phases

Phase 6: `PHASE-6-LOG.md` · Phase 5: `PHASE-5-LOG.md` · Phase 4: `PHASE-4-LOG.md` · Phase 3:
`PHASE-3-LOG.md` · Phase 2: `PHASE-2-LOG.md` · Phase 0+1: `PHASE-0-1-LOG.md`
