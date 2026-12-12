# Android audio resume recovery — dex121

Reported: intermittent missing sound after closing the Duo lid for sleep and reopening it. No device log for a failing occurrence has been captured yet, so the actual device root cause is not established.

The pinned SDL 3.4.18 AAudio backend has a matching failure path: ResumeOneDevice calls AAudioStream_requestStart and only logs/sets SDL error when it fails. A stopped/disconnected stream may produce no data callback to signal the semaphore. AAUDIO_WaitDevice then continues waiting; PlayDevice never reaches its existing error-triggered RecoverAAudioDevice path. The actual AAudio error callback already sets error_callback_triggered and signals the semaphore correctly.

The patch routes a failed foreground restart through that same callback. Reopening stays on SDL's audio device thread, outside the resume callback and the audio callbacks. Successful restarts and absent devices are unchanged. The patch does not restart game audio services, reset the game or touch saves. Microphone device errors still follow SDL's existing recording path.

Reproducibility: third_party/sdl3/patches/aaudio-resume-recovery.patch is an explicit SDL build prerequisite in Makefile, applied after unpacking the verified SDL release and before CMake. It is not an ad-hoc cached object edit. Before rebuilding, cached SDL source files were compared with the pinned release: zero preexisting source differences. A future SDL update that no longer accepts the patch stops the build for review.

Validation: tests/test_sdl_audio_resume.py extracts the actual pinned source functions, injects successful restart, disconnected/invalid-state errors and absent-device cases, and compiles/runs them. The unpatched failure was reproduced; the patched cases flag and wake recovery and the normal/empty-device cases remain unchanged. Android arm64 Duo build/signing passed. APK libSDL3.so matches the rebuilt stripped library, and the patched source was checked. Evidence is under local-build/dex121.

Candidate: 0.11.1-duo.121, versionCode 1099, NET_VERSION 0.11.1. Includes the preceding Hunter/Prowler mode fix. Physical lid-sleep cycles, audio rerouting and recovery need device testing after the user returns from work. This build is prepared, not installed. Source tests do not prove that every reported silent-resume occurrence is fixed.
