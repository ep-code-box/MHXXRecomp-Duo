# Prowler missing slots and title cap — dex129

Device photo showed right-hand second-row favourites absent in Prowler mode.
The layout's `slot >= 7` branch also caught slots 10/11: their computed rows 3/4
were below the panel. This was a coordinate routing bug, not cleared favourites
or a Hunter/Prowler visibility problem.

DexBattleLayout now explicitly maps the 12 stable slot IDs to their logical
cells. Slots 10/11 occupy the right second row (y97–168), 5/6 the right first row,
3/4 the right bottom row. Left favourites and all touch/layout bounds remain at
the original positions. No preference, preset, registration or save is rewritten.

The wooden nameplate's left ornament extends to atlas x64, not x28. Its cap now
keeps those original pixels rather than stretching the remainder across the
centre strip. Heading left padding is 48dp, beyond the ornament.

Validation: production Java helper compiled and exercised by
`tests/test_dex_battle_layout.py`: all 12 slots in bounds, positive, non-overlapping,
map excluded, missing slots restored, other anchor slots stable, alternate column
sizes respected. Existing native Hunter/Prowler switching test also passed.
APK 0.11.1-duo.129 / code 1107 built and signature verified; NET_VERSION 0.11.1.
Physical installation/display check pending device reconnection and saved exit.
Existing DexCompanion.java/DexDecoAdvice.java advice work stays separate.
