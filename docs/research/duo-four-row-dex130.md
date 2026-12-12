# Four-row battle panel — dex130

Implements the approved spacing wireframe in the actual Android/native renderer.
- Left: 2 columns x 4 favourite rows for either mode.
- Hunter right: three native arts within the upper two rows, four favourites in
  the lower two rows. Prowler right: 2 columns x 4 support/favourite rows.
- Centre: square map, then a two-line weakness strip matching the bottom row.
- All inter-panel gaps use the same rounded 4dp pixel value. The centre column
  width derives from map height; the map is not inset into a wider column.

DexBattleLayout computes pixel rectangles shared by Java views and native HUD
replay, coverage, touch hit testing and late Prowler mask clearing. A guarded
native geometry snapshot preserves consistency with rendering/input threads.
Arts use one outer background with three replay/touch subdivisions.

Existing favourite/preset IDs 0..11 retain their meanings and are never reordered.
New IDs 12/13 extend the left bottom row; 14/15 extend the right lower favourites.
Legacy 12-entry preference arrays load with zero-valued new entries. Mode-specific
preferences remain separate. No save or game progress is edited.

Validation: production Java layout tests cover 16 bounds, non-overlap, map square,
all gaps, aligned weakness, hunter/palico slot counts and multiple viewport sizes.
Native C regression covers old and new geometry, art taps 1..3, lower favourites
not triggering arts, enlarged map touches, Prowler masking and map retention.
APK build and signature verified. Install on the test Duo succeeded; installed
0.11.1-duo.130 / code 1108 confirmed. NET_VERSION stays 0.11.1. All 12 external save
files backed up and byte-for-byte hash verified unchanged after the update.
App launch and lower current-page screenshot confirmed. USB disconnected before
opening the battle tab, so the final physical battle-page screenshot/touch check
was not completed. local-build/dex130/lower-start.png is a real device capture.
