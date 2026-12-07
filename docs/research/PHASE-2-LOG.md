# Phase 2 implementation log (final build, 1.1-g100)

Date: 2026-12-03 · Branch: `main` · Version: **1.1-g100** (versionCode 20)

## What shipped in Phase 2

### The settings' menu entries (Phase 1's INI keys now have rows)
- **Graphics & Audio > Upscale filter** (graphics 35): now a three-way choice — Smooth / FSR 1 / **SGSR 1** — with the
  FSR 1 sharpness row under FSR 1 as before, and two new rows under it:
  - **Bloom (glow)** on/off, with **Bloom strength** (0–100 %, 35 default) and **Bloom threshold** (0–100 %, 60
    default) shown while bloom is on.
  - **Colour grade**: Off / ACES / Vibrant / Punch.
  - All live: the picture follows the draft while the menu is open (`topfx_set_values` beside `fsr1_set`, the same
    place), so a change shows at once; Save keeps it.
- **Screen and HUD > Damage number style** (settings_hunt_aids.inc): the **Wilds** choice added to
  Classic/Outlined/Compact/Burst (the default since Phase 1), with help text in English and Spanish.

### Fixes and weak-code cleanups found in the Phase 0+1 review
- **topfx program lifecycle**: `Setup()` built programs once per GL context — turning SGSR 1 (or bloom) on *after* a
  first build without it could never work on an ES 3.1-capable context that had started in another mode.
  `topfx_set_values` now re-arms the one-shot build when a mode gains programs after a completed build.
- **Fractional cadence after a hitch**: the carried fraction is reset when the cadence restarts (`anew`), so a hitch
  leaves a clean 3:2 pattern instead of resuming mid-cycle.
- **Wilds numbers, the pop-in**: a number now *pops* — from 65 % of its size over its first 0.1 s with a quarter more
  alpha (a fade-up, not an appearance), the crit's own number comes at 1.45 x the plain size (1.12 x more over its
  jump window), and the crit's star sweeps in from a quarter size to full over the same tenth of a second.
- `topfx_set()` split into `topfx_set()` (INI) and `topfx_set_values()` (values, for the panel's live draft), which
  also fixed the settings-changed-after-first-build hole above.

### Version
`app_version.h` and the patch's `build.gradle`: **1.1-g100**, versionCode 20 (the credits and the APK both say it;
`1.0.2.6-af` was the interim name of the same line).

## Files
`settings_panel.cpp` (Draft fields + rows + live preview + save) · `settings_hunt_aids.inc` (Wilds style) ·
`topfx.cpp/.h` (set_values + rebuild + version) · `hunt_numbers.cpp/.h` (pop-in, crit punch, star sweep) ·
`present_pacing.cpp` (anew frac reset) · `app_version.h` · `patches/g100.patch` (regenerated, 632 lines, applies
clean on HEAD; version bumped inside it)

## The release
CI builds the APK from `main` on push (the G100 patch applied by `scripts/ci_apk.sh`), out as the run's pre-release
(`g100-*`) with the artifact as fallback. This push is the final 1.1-g100 build.

## The release (SHIPPED)
The final build's tag: **g100-11** (run 47149219260, green) — `app-release.apk` 8 MB, prerelease, the notes saying
what 1.1-g100 holds. Install it over the last build; the saves stay.

Three iterations to green after the Phase-2 code (each a real find, all fixed):
1. The G100 patch had absorbed the Phase-2 work (applied in the worktree while it was written), so it was redundant
   against the tree — the CI's apply of it failed. Declared the fixes committed (they were), retired the patch to a
   comment stub, and taught ci_apk.sh's loop `--allow-empty`.
2. A duplicate member: the Draft already had a `bloom` of the game's own (the picture filters' switch, mh4u.ini's
   bloom) — ours is `bloom_glow` now.
3. The release notes now say the 1.1-g100 story, not just the G100 fixes.

## Earlier phases
- Phase 0+1 (the fractional cadence, SGSR 1, bloom, colour grade, Wilds numbers): `PHASE-0-1-LOG.md`
- Research: `RESEARCH-LOG.md`, `4u-native-research-report.docx/.pdf`
