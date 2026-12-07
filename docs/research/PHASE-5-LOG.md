# Phase 5 implementation log (1.1.3-g100)

Date: 2026-12-04 · Branch: `main` · Version: **1.1.3-g100** (versionCode 23)

The player's reply came with a pasted spec of how Monster Hunter **Wilds** does its damage numbers (hitzone ≥ 45 →
gold, the affinity roll → the star, bounce → grey, fixed damage red) and three verdicts: the damage numbers still
"didn't hit the mark", bloom "still lags / the glow still not working", fix frame generation too, don't worry about
the fps drop for now. The log they sent was from **1.1.1** (never 1.1.2), and reading it to the end convicted three
more defects, one of them 1.1.2's own.

## What the log said, and what it meant

- `topfx's shader: 0:77: Expected literal or '(', got 'highp'` followed by `SGSR 1's shader could not be made: the
  top screen scales bilinearly`. **The player's `Upscale = sgsr1` has never once run.** Qualcomm's SGSR fragment
  shader uses `highp` as a constructor qualifier inside expressions (`coord + highp vec2(...)` — three places);
  that is Adreno-driver leniency, illegal under strict ESSL, and Mali (the player's G99 is a Mali-G57) rejects the
  whole shader. The port then silently fell back to bilinear. **Fixed**: the qualifiers are removed from the three
  constructors (`topfx.cpp`) — declarations keep theirs, which is the legal form.
- The player tested bloom *while on sgsr1* (`mh4u-app.ini` lines 394/396: `Bloom=on, Upscale=sgsr1`). So the bloom
  they felt was the one path 1.1.2 did **not** fix: the SGSR path still ran the in-place chain — a full-resolution
  combine and a full-resolution copy-back around the quarter-resolution chain — and with SGSR itself dead (above),
  the glow was nearly the only thing those two passes did. **Fixed**: the bloom is fused into the SGSR pass itself
  (`t_bloom` + `u_gain` uniforms, added after the sharpening; bound on texture unit 1, unbound after), the chain
  stops at its half-size result (`BloomChainToHalf`), and the combine+copy pair is gone from *both* upscale paths.
  The rare fallback cases (SGSR unavailable on a working driver, bloom with no upscale) keep the in-place chain.
- `0:01:33 Graphics.Bloom on -> off` — the player turned it *off* again 93 seconds in. With SGSR dead the whole
  1.1-1.1.2 stack was: bilinear scale + 2 full-res bloom passes at 45% strength on a threshold of 70% on a G99.
  Now: one fused pass.
- **1.1.2's own bug, found reading my fresh code**: the frame-gen vote's hysteresis
  `duration<double>(now - g.making_at).count() > 1e9` — the count is *seconds*; 1e9 seconds is never. The
  down-vote (back to the FPS limit once pictures stop) could never fire, so a panel left at 120 Hz by the startup
  vote would stay there forever with no pictures being made. **Fixed** to 1 s, plus a 10-second hold between vote
  changes so an edge-case phone can't flip the surface mode every few minutes (each mode change is itself a
  hitch). `g.voted_at` added.
- **FSR 1's bloom tap had a real placement bug from 1.1.2**: the half-size mapping. A source pixel `p` is bloom
  texel `p/2`; my shader used `(p + 0.5) / bloom_size` — twice the right offset, the halo pulled toward the
  corner (the picture's top-left would glow when the bright thing sat centre). **Fixed**:
  `(p * 0.5 + 0.5) / bloom_size`.
- The crit star (Wilds' pink-over / blue-under marker) had drawing code since 1.1 and never once triggered: the
  hook never set `crit`, and a single hit's damage can't prove a 1.25×/0.75× affinity roll. **Fixed** in the hook
  (the honest, data-relative way, no unverified hitzone/affinity tables): a combo on one *part* builds that part's
  own baseline — same place (within 20 units of the last hit's position, `UNIT_HIT`) struck again gives a steady
  EMA in `place_ema`; a hit over 1.2× that baseline is a positive crit, under 0.8× a negative one. First three
  hits of a part settle the baseline; a place hit once says nothing (a wanderer's numbers are honestly white).
  The Burst run carries its last hit's crit so the star rides the summed number.

## Files

`topfx.cpp` (SGSR highp fix, fused bloom, `sgsr_bloom`/`sgsr_gain` uniforms, `fused` path) · `fsr1.cpp` (bloom uv
mapping) · `frame_gen.cpp` (vote hysteresis 1 s, 10 s hold, `voted_at`) · `hunt_aids.cpp` (crit via
`place_ema`/`place_hits`, burst carries crit) · `app_version.h` + `build.gradle` (1.1.3-g100, versionCode 23) ·
`CHANGELOG.md` (en + es) · `scripts/ci_apk.sh` (notes).

## Honest limits

- The crit is still damage-relative (1.2×/0.8× of the part's own baseline ≈ the game's 1.25/0.75 with baseline
  noise); the game's own affinity roll flag is not hooked. A hit that is merely *lucky* against the baseline
  (elemental procs, a rage-state modifier) can read as a crit. Wilds style only.
- The fps drops were explicitly out of scope this round per the player ("don't worry about it for now"); the
  1.1.2 pacing fixes (period honesty, margin cap, timestamps give-up) stand untested on-device — the player's log
  predates them.
- SGSR's own numbers (its edge-vote quality) are untouched — only the compile failure and the bloom fuse.

## Earlier phases

- Phase 4: `PHASE-4-LOG.md` · Phase 3: `PHASE-3-LOG.md` · Phase 2: `PHASE-2-LOG.md` · Phase 0+1: `PHASE-0-1-LOG.md`
