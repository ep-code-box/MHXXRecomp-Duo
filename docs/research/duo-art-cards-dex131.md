# Separate art cards and consistent favourite transitions — dex131

Corrects the large merged Hunter Art background seen on the device in dex130.
The upper two right-hand grid rows still hold the arts, but each art now has its
own thin rectangle. The 4dp inter-card gap is passed from Java to native code in
the same geometry snapshot as the map/art bounds. Replay and hit testing use the
same subdivisions; touching a gap does not request an art. Unavailable/stale art
frames are omitted, so one equipped art leaves one small card, not a giant empty
container. Outside quests DexArtsView uses the same spacing and frames only its
actual equipped arts. Lower favourite rows and the rest of the grid are retained.

Favourite replacement animations now live in DexItemButton's binding path:
registration, clearing and presets use the same short scale/fade for an actual
item-ID change. Count/availability refreshes do not animate. Mode changes reveal
all visible cards together through that same method, including unchanged and
newly appended slots. Hide/detach cancels transforms and restores alpha/scale.
Async icon/name reloads invalidate bindings without manufacturing replacement
animations. No preference/save schema or registrations change.

Production layout and native HUD regressions passed, including separate art
frames/gaps, no art input in gaps, lower-favourite hit exclusion, single-art empty
frame suppression and Prowler masking. Android build and signature verification
passed. Animation paths were reviewed and compiled; physical animation validation
is pending device connection and saved exit.
APK 0.11.1-duo.131 / code 1109; NET_VERSION remains 0.11.1. Not installed yet.
