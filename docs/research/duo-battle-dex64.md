# Compact Duo battle panel, dex64

Baseline: 80cdda7 on personal/retroid-duo. Final candidate 0.11.1-duo.64 / 1041.

## User layout

No map in Battle. Left: six persistent item favorites in a 2×3 grid. Right: three native Hunter Art panels. Item favorites select the item; they do not automatically consume it. The existing Current quest/material guide and Wishlist remain, and the skill builder stays in the upper port menu.

The first dex62 layout stretched both halves to the remaining display height. dex63 removed the large header but made the controls even larger. The user explicitly rejected this size and asked for a 3DS appearance. dex64 bounds the entire battle canvas to 320×240 dp, centered, shrinking when the available area is smaller. Favorite tiles are 52 dp wide, with 24 dp icons, small quantities and short names. Item tiles reuse the native 3DS light-panel palette; art panels retain the native HUD rendering. No full-screen stretching of the action grid.

## Item selection

`itembar.c` publishes a bounded, mutex-protected live pouch snapshot from the local player's original item-bar hook. The JP 1.5.1 code at f_4850d8 loads from 0x485104 + 0x15d7364 = 0x1a5c468, then dereferences twice. This is the manager passed to f_399530 and f_399780. Its 50 entries have item ID at +0x1a+4*i and signed quantity at +0x1c+4*i.

A favorite press queues an ID for at most 200 ms. Selection checks the native local/busy/can-select conditions and searches the native f_4850d8 ring, bounded to 50 calls with cycle detection. Presence in the pouch alone is insufficient: a native-ineligible entry is rejected. Only the current selection field and native turn-animation flag change. No quantity, inventory contents, save file or gauge is written.

Registration uses the current pouch when live, otherwise the last saved pouch, labelled accordingly. Favorites persist by item ID in SharedPreferences. Counts never fall back to saved quantities during play. Names use the resolved active Korean patch, with the previously generated Korean equipment cache while the game's text paths become available.

An initial AlertDialog crashed on the secondary Presentation because Android's window context type 2037 did not match the dialog's type 2. Registration now opens as an inline list in the left pane, inside the same Presentation. It was exercised successfully on Duo. No second system dialog/window is created.

## Hunter Art input correction

The upstream bottom-HUD code hardcoded ZL+X/A/B. This is wrong for the user's current Control Type: the equipped Absolute Evasion uses D-pad down. Physical A/B remapping is not changed.

`hunterarts.c` selectively adapts the direct-art request path from upstream 0.21.4 `input_view.c`, under the existing Rokk MIT license. Verified JP addresses:

| Meaning | MHXX 1.5.1 |
| --- | --- |
| Hunter update | 0x4a492c |
| Input wipe/check | 0x47bc78 |
| Its return address in the hunter update | 0x4a4ae0 |
| Request-clear function | 0x482ea0 |
| Request-clear return address inside the wipe | 0x47bdb4 |
| Quest-state function | 0x5a2780 |
| Quest GOT entry used by the hunter update | 0x1a5a98c |

After the original input check, a fresh touch requests only the corresponding bit 0..2 of player +0x143c. The exact caller and local-player flag are checked; host menus/text entry disable requests; native input wiping, quest state 5, invalid pointers, stale requests and cancellation drop them. The game continues to determine whether the art is equipped, charged and usable. No pad combo is injected, and no action is forced or gauge refilled.

A live hunt showed Absolute Evasion in source row 3. Its native prompt was the D-pad direction, matching the user's report. Do not compact visible rows or assume a single visible art belongs to slot 1: source row/slot identity is retained. Empty slots show guidance instead of accepting touches. In town the game does not draw the art HUD, so the panels explain that it appears in a quest.

## Item pictograms

Source: [Gathering Hall Studios MHGenDatabase](https://github.com/gatheringhallstudios/MHGenDatabase), pinned commit 77f44599bc7bfe5c2de93d5621db55e6ca085bee. MIT, Copyright (c) 2014 DavianCorp. Full text is in THIRD_PARTY_NOTICES and the APK raw license resource. These are the public companion app's item pictograms, not newly extracted textures from the user's ROM.

`tools/build_dex_item_icons.py --db local-build/field-source/mhgu.db --download` reproduces the mapping. Local item records supply the icon class and palette index; source DB entries vote for shapes only after matching rarity, capacity, buy and sell values. The pinned item_colors palette is preserved. 2,769 IDs map to 52 shapes; unsupported entries use an explicit question mark. The upstream DB's missing sprout resource uses its herb pictogram. MULTIPLY tint preserves the PNGs' black/grey internal detail; the earlier SRC_IN prototype flattened that detail and was corrected in dex64.

## Validation and limits

Passed production-code tests:

- `tests/test_itembar_favorites.c`: live pouch, native-selectable ring, no consumption, absent/empty/native-ineligible items, busy and can-select guards, expired/cancelled requests, remote players, invalid manager, existing wheel behavior.
- `tests/test_hunterarts.c`: exact slots 1/2/3, no pad bits, host-overlay permission, native-menu wipe, quest-ending state, stale/cancelled inputs, remote players and caller check.
- `tests/test_bottom_hud.c`: art-only source capture, no map/native item bar, direct art requests, blank/stale/hidden/cancelled panel guards.
- Existing shop, field and progress regression tests; signed Android arm64 builds.

On Duo: dex62 layout, inline registration, Korean names appearing after load, favorites surviving installation and real art HUD capture in a hunt were observed. dex63 installed successfully; icon grid, saved registrations and town guidance were captured. Latest save was backed up before installation. The latest 320×240 layout and MULTIPLY tint in dex64 are built but not physically verified: USB disconnected before installation. Actual charged-art activation and live favorite selection against the upper item bar remain to be checked on the final build. Unit tests do not establish those device behaviors.

No Hunting Horn music panel is implemented in this iteration; the user chose multiple favorite item buttons for the left pane and then supplied the Hunting Horn Melodies HUD mod as the music solution. See `horn-songs-mod.md` for its staged original package and pending MHXX verification. Upper action-binding UI from upstream is still separate work.
