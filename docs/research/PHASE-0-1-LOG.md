# Phase 0 + 1 implementation log (G100 enhancement)

Date: 2026-12-03 · Branch: `research-g100-phase` → `main` (CI builds the APK on the main push)

## What shipped

### Phase 0 — pacing (present_pacing.cpp)
- **Fractional cadence**: a frame cap that is no whole fraction of the display rate (50 fps on a 120 Hz panel = 2.4
  vsyncs/frame) previously left buffers unpaced — their irregular spread is the "feels like 25 fps" judder below 50.
  The slots now keep the average: n vsyncs, then n+1 (a 3:2 cadence at 50/120), the fraction carried over frames.
  Works down to a 1.4 cadence (1-then-2 vsyncs). Kill switch: `MH4U_FRAC_PACE=0`.
- **FSR 1 audit result**: the upright copy FSR's EASU consumes is the unfiltered gamma-space picture — already what
  FSR 1.2's spec asks for (gamma input, tonemapped first). No change needed; the real visual upgrades came in Phase 1.

### Phase 1 — visuals
- **SGSR 1** (`topfx.cpp`, `[Graphics] Upscale = sgsr1`): Qualcomm's Snapdragon Game Super Resolution 1 mobile
  edge-direction shader, as it ships (BSD-3, THIRD_PARTY_NOTICES), one pass scale+sharpen; needs GLES 3.1+
  (textureGather — Mali-G57 has 3.2). Chosen over NIS for Mali: mobile-tuned thresholds and a proven generic-GPU
  port; NIS dropped per the plan.
- **Dual-Kawase bloom** (`topfx.cpp`, `[Graphics] Bloom` + `BloomStrength` 0–100 + `BloomThreshold` 0–100): bright-pass
  downsample to ½, downs to ¼ and ⅛, ups back, combine (base + bloom×strength). Runs **before** the upscaler on the
  upright picture; FSR 1's own path calls `topfx_bloom` after its upright draw so FSR + bloom work together.
- **Colour grade** (`shared_screens.cpp` Filter, `[Graphics] ColourGrade = aces|vibrant|punch`): ACES filmic tonemap
  (Hill fit) round linear light, and a luma-preserving chroma lift (+25 %). Applies on every screen draw (no extra
  pass); neutral (off) is byte-identical behaviour as before.
- **Wilds damage numbers** (`hunt_numbers.cpp`, `[Graphics] DamageNumberStyle = wilds`, now the default): colour by
  what the hit was — soft part yellow, hard part white, fixed damage red (the port's kHit* kinds); a four-point star
  over the number on a positive crit (pink) / under it on a negative one (blue); jump-in on the crit; 10 %-of-size
  outline; the player colour setting does not apply to this style (the kinds colour it). Other styles unchanged.

## INI keys added (mh4u-app.ini, [Graphics])
| Key | Values (default) | Meaning |
|---|---|---|
| Upscale | `smooth` \| `fsr1` \| `sgsr1` (smooth) | the top screen's upscaler when shown larger than its picture |
| Bloom | on/off (off) | dual-Kawase bloom on the top screen's picture |
| BloomStrength | 0–100 (35) | how much bloom is added |
| BloomThreshold | 0–100 (60) | what counts as bright enough to bloom |
| ColourGrade | off/aces/vibrant/punch (off) | ACES tonemap / chroma lift / both |
| DamageNumberStyle | classic/outline/compact/burst/wilds (wilds) | damage numbers' look |

Settings menu entries for the new keys come with the Phase 2 pass (the INI works today; the panel's FSR checkbox
still reflects fsr1 only).

## NIS — dropped
Per the plan: of NIS and SGSR, the one that works best on Mali ships. SGSR 1's mobile variant is tuned for phones and
proven on non-Qualcomm GPUs; NIS would have added a second single-pass scaler for little gain. The `topfx` seam takes
another scaler without ceremony if it is ever wanted.

## Next (Phase 2)
- Settings-panel entries for the new keys; on-device measurement of SGSR/bloom cost and the fractional cadence;
- the 90 Hz presentation path (frame generator 45→90 mode); render-scale automation; polish + release.

## Files
`app_native/topfx.cpp/.h` (new) · `fsr1.cpp` (bloom hook) · `android_main.cpp` (wiring) · `shared_screens.cpp` (grade)
· `hunt_numbers.cpp/.h` (Wilds style) · `present_pacing.cpp` (fractional cadence) · `CMakeLists.txt` ·
`THIRD_PARTY_NOTICES` (SGSR BSD-3)
