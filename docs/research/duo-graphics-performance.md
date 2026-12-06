# Duo graphics performance, 2026-12-05

UI work is deferred by user request. Do not use temperature to judge performance.

## Established work before this pass

- Personal checkpoint 2d67bfd preserves the pre-existing GPU fast-clear work and view-format diagnostics.
- 0436e80 recognizes the JP MHXX 1.5.1 FXAA shader (0xb9ed01c5da55e64e), so FXAA Off actually bypasses it. The measured copy path was about 0.84ms versus the earlier roughly 3.53ms pass; this is a pass measurement, not an app-wide speedup ratio.
- 0436e80 also uses ARM64 NEON for index bounds, validated against a scalar reference. A device microbenchmark showed 128.763ms scalar vs 13.025ms vector; this is not a game-wide 10x gain.
- Optional unmodified Turnip Duo 5.1 is integrated. dex54 recorded actual 1920×1080 rendering, FSR/MSAA/FXAA off, FOV 1.23, DrawDistance 1.47, cap 60, village median 58.75fps. It does not establish a 60fps lock in combat.

## Selective write tracking experiment

Port only the mprotect fallback from morerokk/MHGURecomp 0.21.4 commit 9feec747 (MIT, copyright Rokk), into runtime/platform/write_watch_mprotect.inc. Retain explicit opt-in: `MHGU_WRITE_WATCH=mprotect`. Default and final device state are OFF because repeatable net performance gain was not established.

The renderer's existing page-generation checks can avoid hashing unchanged heap texture/buffer data. Watched blocks are 16KiB; hot blocks back off; partial queries retain unwitnessed page bits; map-budget limits and fallback are retained. Integrate with the fault handler, explicit protection, host IPC writes via plat_commit, and file reads through a host bounce buffer. Do not enable the synchronous userfaultfd path: upstream documents missed writes/old vertex data on some Android kernels. No userfaultfd code is added here.

Independent ARM64 test on Duo (kernel 6.6.127-android15-8, Android API 36): unchanged skip, writes, partial queries, cross-block stores, hot blocks, file/IPC writes, explicit caller protections, concurrent writers and permanent fallback all pass. Reproduce with tools/test_write_watch_android.py, then adb push/run the resulting binary. It extracts the actual platform pread helper during compilation; it does not maintain a second copy of that implementation.

Same APK dex59, same saved vooEp character, same village entry position/camera, no movement, cap 60. CPU is process user+system tick differences, 16 samples about 2 seconds apart (~31.45sec), USER_HZ=100; 100% means one full CPU core. These are observations in run order, not matched deterministic game simulation:

| Run | Tracking | Mean process CPU | Tail FPS observations |
| --- | --- | ---: | --- |
| A | Off | 254.77% | 58.8–59.4, median 59.3 |
| B | mprotect | 241.46% | approximately 59.8 |
| A2 | Off, explicit MHGU_RENDER=1920x1080 | 235.72% | median 59.8; tail also contains loading at 54.4 |

A2 uses less CPU than B. The initial ~5% reduction is not repeatable evidence of improvement. Keep the experiment OFF; a combat comparison and broader transitions/resume/driver checks are still needed before enabling it by default. The final installed dex60 keeps the implementation opt-in.

Raw artifacts are private under local-build/dex59: off/on/off2 logs, off2-gpu.log, CPU JSON measurements and scene captures. No save or game binary is committed.

## Resolution parser correction

The Android preset put the string `1280x720` in ConfigSetting.choices for RenderResolution. SET_SIZE treats any matching choice as zero/Auto, so this exact numeric size was silently interpreted as Auto, rendering at 1920×1080 on Duo. Auto was also rejected in that preset. Runtime logs and 1920×1080 GPU passes establish that both A and B above rendered FHD despite the file's 1280×720 text. The temporary interpretation of those as 720p results was incorrect.

Use `Auto` as the setting's symbolic choice, independent of the device's numeric DEFAULT_INI value. Regression: compiled with MHXX_RENDER_DEFAULT=1280x720, parse/format 1280×720 as numeric and Auto as zero/Auto. It fails before the correction and passes after it. The full settings regression passes after updating two stale assumptions: the repo defaults to Korean, and Korean (language 2) is now a supported language rather than an invalid value.

Final device configuration explicitly says RenderResolution=1920x1080, avoiding ambiguous legacy behavior. Existing config and save backups are in local-build/dex59. The save was byte-identical before and after the comparisons.

## GPU evidence and remaining limit

One FHD village frame from the existing GPU timestamp profiler: total 14.327ms. Main scene passes 1/2/3: 1.202/2.477/3.197ms; shadow pass 0: 0.756ms; FXAA-Off copy: 0.822ms; HUD pass 24: 1.777ms; final pass 25: 0.607ms. This is a single-frame observation, not a percentile or a combat benchmark. The native image copy is already used for FXAA Off. Do not replace scene passes or lower rendering quality merely to advertise an optimization.

The next useful performance evidence is a repeatable heavy combat scene with GPU and CPU timings. Current village results do not prove 60fps at FHD in all hunts. No new lower-screen panel or upper-menu redesign is included in this pass.

## Final dex60 observation

After the final installation and explicit FHD configuration, the village also showed a sustained 56–57fps segment (last recorded 55.5fps). One later GPU profile was 15.374ms, versus the earlier 14.327ms. The driver remained Turnip Duo 5.1. This variation is unresolved; do not claim the latest build holds 59–60fps or that the source changes caused a proven improvement/regression. No temperature measurements or temperature-based conclusions were used. Final scene/log artifacts are in local-build/dex60/final*. The write-tracking experiment remains OFF and UI work remains deferred.
