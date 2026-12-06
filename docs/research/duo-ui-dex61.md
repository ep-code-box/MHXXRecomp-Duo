# Duo UI candidate dex61 — 2026-12-05

Baseline: c7c3e83, personal/retroid-duo. Candidate: 0.11.1-duo.61 / 1038.

## Changes

- Shared Android/desktop upper settings navigation uses a compact, responsive grid (up to six columns) with a title/current-page strip. All existing pages remain, including the upper build simulator, save tools and Duo driver selector. This is a selective layout change, not a wholesale replacement by the 0.21.4 settings implementation.
- Lower companion navigation has matching Current / Battle / Wishlist buttons, visible active state and consistent spacing. Current town/hub key quests, material guide and smithy wishlist routes remain. The lower skill builder has not been reintroduced.
- Battle is a SurfaceView inside the existing non-focusable DexCompanion Presentation. It does not create the upstream DualScreen Presentation or take gamepad focus.
- The upstream 0.21.4 bottom_hud replay core is adapted from 9feec747cffe74c7338a230f0c4ba17e1f8b90e5, retaining cerroverb 89c29ab/MIT attribution. Native map, three vertical art slots and item bar are the initial fixed layout. No GU game addresses were imported.
- Native replay uses pass-owned pipelines/descriptors/buffers and runs before their submission ends. A three-slot readback consumes completed GPU work without waiting for it. Picture size is bounded at 640x428; the Android surface consumer polls at 30 Hz. Replay still follows game frames, so there is additional GPU/copy work; no performance gain is claimed.
- Touch actions enter logical Switch input after controller remapping. A short tap survives until one input sample; item edges queue one native item-scroll operation per press, central touch uses Y, art slots use ZL+X/A/B. Hidden, stale and never-drawn slots cannot act. An overlay or text entry clears queued touch input. Multi-touch tracks the first finger and releases on cancellation, view hiding or surface destruction.

## Deliberate rollout limits

The upper HUD remains visible. Automatic Current-to-Battle switching starts disabled; the Battle tab is opt-in until the JP 1.5.1 HUD source coordinates, native minimap clipping, style-dependent art slots and Prowler behavior have been checked on Duo. The current source coordinates originate from GU; tests verify code behavior, not their agreement with JP game rendering.

No dedicated Hunting Horn music/notes panel is implemented in this candidate. Upstream has no such panel; matching equipped MHXX notes to Korean song data is separate work. No arbitrary item favorites grid has been added: this version exposes the game's selected item bar and adjacent selection only.

## Validation

Passed:

- Android arm64 Duo APK compilation/link/signing, versionName/versionCode checked separately in the build record.
- `tests/test_bottom_hud.c` includes the production implementation: quest-clock classification; source layer boundaries; empty-slot guard; logical X/A/B art combinations; short tap pulse; native item selection once per press; Y item use; map click; overlay cancellation; stale/hidden guards.
- Existing `test_dex_shop.js`, `test_dex_builder.js`, `test_dex_field.js`, `test_dex_planning_progress.js` passed. These cover recipes, translated names, wishlist persistence, material tracking, field data, key progression and immutable save reads.
- `git diff --check`.

Not yet checked: visual layout on either physical screen; JP HUD source matching; actual item use/art activation; lower touch focus; home/resume and display reconnect; runtime GPU overhead/FHD frame rate. ADB reported no connected devices during this work. This APK has not been installed or exercised on Duo. The tests above cannot replace those checks.

## Next on-device checks

1. Back up the latest system save and confirm game is stopped before replacement installation.
2. Inspect upper navigation at current menu scale and larger/smaller scales; confirm builder/save tools/driver entries remain accessible.
3. Inspect Current town/hub keys and exact smithy wishlist/material views.
4. In a hunt, open Battle and compare each lower piece with the upper HUD, including map modes and item counts. Use a non-critical item and available art to verify logical input; verify Prowler/empty slots do not trigger absent arts.
5. Switch tabs while holding touch, open settings, home/resume, reconnect the display, and check for stuck input or stale pictures.
6. Compare the same quest/camera at FHD with Battle visible/hidden, using frame and GPU timings. Do not use temperature as the performance criterion.
