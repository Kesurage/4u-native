# 4u-native G100 Enhancement — Research Log (Phase 0)

Date: 2026-12-03 · Branch: `research-g100-phase` · Full report: `docs/research/4u-native-research-report.docx` (+ .pdf)

## Verdict per work item

| # | Item | Verdict | Key fact |
|---|------|---------|----------|
| 1 | 70/90 fps on Helio G100 | **Partly achievable** | Hot 50 4G has a 120 Hz 1080x2460 panel (60/90/120 switchable) — not the 90 Hz 720p commonly assumed. Solid 60 is realistic; 90 fps presentation via cadence + interpolation is the Phase 2 path; native 90 fps rendering of every game frame is not realistic on Mali-G57 MC2. |
| 2 | Sub-50 fps stutter fix | **Fixable (pacing, not throughput)** | present_pacing.cpp already does EGL presentation-time stamping + vblank phase control; complaint signature is frame-time variance. Tune margins, extend adaptive backoff, smooth cadence when game frames are late; ADPF hints + A76 affinity pinning cut jitter (MediaTek case study: −25% jitter). |
| 3 | Frame generation | **Exists, extend it** | frame_gen.cpp is a real motion-search interpolator (pyramid, block match, median clean, bidirectional warp, HUD mask, auto-throttle). Extend to 45→90 mode; FSR3-class multi-frame gen impractical on this GPU. |
| 4 | Better FSR | **Concrete fixes** | FSR 1.2 docs require gamma-space EASU input; fix input space, drop RCAS sharpness to 0.1–0.25 (default rings on thin edges). |
| 5 | SGSR | **Add SGSR1** | BSD-3, single-pass 12-tap Lanczos-like; proven ported to generic GPUs (hidayat077/Polar compute port). Runs on Mali. |
| 6 | NIS latest | **Add NIS SDK 1.0.3** | MIT, single-pass directional scaler + sharpen; community GLSL ports prove vendor-agnostic use. |
| 7 | HDR / vibrant | **Cheap to add** | ACES filmic fit (Hill, MIT) + luma-preserving vibrance; tonemap before upscaler. |
| 8 | Bloom | **Dual-Kawase at ≤½ res** | Arm case study: 14× faster than naive Gaussian @1080p; bloom before upscaler; est. 0.5–1.5 ms on G57. |
| 9 | Wilds damage numbers | **Full port feasible** | White <45 hitzone / yellow ≥45 / orange+corner pins wound / pink star above = +crit / blue below = −crit / red fixed / cream skill-bonus; outlined bold condensed digits; ~0.9 s lifetime, 80% spread, height-scaled size. hunt_numbers.cpp is the base; data hooks already read real damage. |

## Architecture facts (from code audit)

- Game renders Vulkan (PICA200→rhi) → AHardwareBuffer → app-side GLES compositing via SDL3; ALL post-processing + ImGui overlays live app-side, config-driven (`mh4u-app.ini`, live reload via version polling). Three seams: screen-draw shaders (colour), FSR-style pass branch (upscalers/bloom/tonemap), ImGui background draw list (damage numbers).
- Frame loop: events → newest screens → [framegen branch] → FSR1 else screen draw → ImGui → present_pacing_before_present() → SDL_RenderPresent. No per-frame glFinish/vkQueueWaitIdle; sync via sync-file fences in poll().
- CI already exists: apk.yml applies patches/g100.patch, builds APK, publishes release + artifact, signs from KEYSTORE_B64 secret.

## Device profile (Hot 50 4G / Helio G100 / MT6789H)

- 2×A76 @2.2 GHz + 6×A55 @2.0 GHz; Mali-G57 MC2 @1 GHz (128 GFLOPS); TSMC 6 nm; LPDDR4X ~17 GB/s; UFS 2.2; Android 14 / XOS 14.5; XArena performance mode; 240 Hz touch; 97% short-run stress stability (long-run curve unpublished → measure in Phase 0).
- G100 ≈ rebranded G99 (same CPU/GPU blocks) → all G99 driver knowledge transfers.

## Roadmap (phases; details in the report)

- **P0 (1–2 wk):** on-device instrumentation; pacing margin/phase tuning for the 40–60 fps band; FSR input-space fix + RCAS 0.15; ADPF sessions; affinity check; XArena guidance.
- **P1 (2–4 wk):** NIS + SGSR1 behind scaler setting; ACES + vibrance; dual-Kawase bloom; Wilds damage numbers. Exit: all live-toggleable, upscaler cost <1.5 ms measured.
- **P2 (2–4 wk):** 90 Hz presentation cadence; framegen 45→90; render-scale auto from GPU headroom. Exit: stable 90 fps presentation in a 10-min hunt, no thermal runaway.
- **P3 (optional):** Arm ASR-class temporal upscaling evaluation (needs motion vectors), multi-frame interpolation research.

## Licensing notes
NIS/FSR/CAS/Arm-ASR = MIT (clean); SGSR = BSD-3 (keep Qualcomm notices, don't imply endorsement; name the setting "Snapdragon Game Super Resolution"); reimplement vibrance/bloom formulas (shader-pack licenses unclear); Lossless Scaling commercial shaders are a hard no for this repo.

## Key sources
ADPF: developer.android.com/games/optimize/adpf + /stories/games/mediatek-adpf · Frame pacing: developer.android.com/games/sdk/frame-pacing · NIS: github.com/NVIDIAGameWorks/NVIDIAImageScaling · SGSR: github.com/SnapdragonGameStudios/snapdragon-gsr · FSR1: gpuopen.com FSR 1.2 manual · Arm ASR: github.com/arm/accuracy-super-resolution · ACES: TheRealMJP/BakingLab ACES.hlsl · Bloom: Arm/Nordeus case study, Kawase GDC2003, Bjorge SIGGRAPH 2015, ETASR 2026 (DOI 10.48084/etasr.19101) · Wilds numbers: Steam guide 3452187737, game8.co, Nexus 262/5224/4692, gamebanana 725408.

Full source register + Wilds damage-number spec table: see the Word report, Appendices A and B.
