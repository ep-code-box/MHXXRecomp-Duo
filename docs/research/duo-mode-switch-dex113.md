# Hunter / Prowler panel switch fix — dex113

Baseline 2ff479b, personal/retroid-duo. Preserves the user's current layout and unrelated pending DexCompanion/DexDecoAdvice work.

The previous switch left the logical mode unchanged until a delayed animation callback, allowing polling to queue repeated transitions. It also faded the full native SurfaceView back to alpha 1 in both modes. That surface draws the hunter-art backgrounds independently of the Java favourite tiles and the outside-quest DexArtsView.

Changes:

- Switch the logical mode and favourites immediately; cancel touches and animations; clear outside-quest hunter-art IDs/view before showing the Prowler tiles. Entry animations never defer the state update or restore an obsolete mode.
- Publish the current player's mode even during quests. A still-fresh bar snapshot from the opposite mode is no longer considered live. This prevents previous hunter data from overriding a Prowler already found by the current-player reader.
- Propagate Prowler state to the native HUD. Hunter-art source capture, empty backgrounds, replay, visibility and touches are suppressed; the map stays enabled. Switching back requires fresh art draws, not previous visibility stamps.
- The Android display thread strips the art region from completed GPU readbacks in Prowler mode, including work submitted before the switch. A mode change forces a fresh post even when idle in town. Other parts of the panel are preserved.

Verification: tests/test_bottom_hud.c includes production code and passed Hunter → Prowler → Hunter and rapid switches, old draw rejection, queued art cancellation, empty-town frame removal, late readback pixel removal, map preservation and fresh hunter restoration. Android arm64 Duo build 0.11.1-duo.113 / 1091 passed. Device transfer/installation evidence is in local-build/dex113. Physical mode-switch behavior still needs checking after loading a character; do not claim visual confirmation from the unit test.
