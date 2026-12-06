# MHXX 1.5.1 blacksmith selection to Android wishlist

Scope: weapon upgrade target list on the Japanese MHXX 1.5.1 executable, including its enabled Korean message patch. Creation menus, armor upgrading, Palico equipment and other revisions are not claimed by this adapter.

The blacksmith's registered update is 0x8e67d8, vtable 0x199f728 (registration string reference 0x2104a0, constructor 0x8e4d30). Runtime addresses include the main base 0x200000. Update calls the original exactly once and publishes a bounded read-only snapshot, protected by a mutex. JNI never traverses mutable guest objects. Snapshots expire after 1.5 seconds and invalidate outside the verified state.

Verified state: owner+4 byte 7, owner+5 byte 25. Equipment type u16 +0x5c uses the normal equipment type (weapon class +7). Cursor row byte +0x1f71 indexes up to eight 48-byte records at +0x28d4, bounded by u16 +0x64. Record: flags u16 +0, equipment ID u16 +2, category u16 +6, zero-based level byte +9, category points byte +10, material tuples (u16 ID, u8 count) at +20/+24/+28/+32. Flags 0x10 and 0x200 prevent unpublished/locked ??? targets from being exposed.

Static consumers: 0x8ee808 reads equipment ID and zero-based level for the equipment preview; 0x8ef0c8 reads the selected recipe for material display; 0x8f2c04 consumes the material tuples only after the game's confirmation. The companion does not invoke the consuming function.

Live evidence: local-build/dex55/forge-selection.bin, captured from owner 0x0c5e6eb0. Selected row 0 is class 7 ID 9 level 3 (철도 Lv3), materials 323×2 (베어라이트 광석), 318×8 (철광석), category 4 with 6 points. This matches the upper screen. Row 1 resolves to class 7 ID 17 level 1 (톱날비수); rows 3–5 are locked. Test `test_shop_selection.c` accepts the private snapshot as its argument; no game binary or snapshot is committed.

The lower Current page automatically opens the builder on entry to this verified menu, and returns to Current on exit unless the user chooses another tab. The card uses the same resolved patch names as the existing builder. A touch adds/removes an ordinary wishlist target with `shopRecipe`, preserving the exact one-step recipe instead of selecting an alternate direct-forge recipe. A different level of the same weapon replaces the target. Fixed material deficits feed the existing farming goals; category points remain an explicit additional choice and are not advertised as satisfied merely because fixed materials are available. Counts remain based on the latest save.

Checks: native live-snapshot decoding (including branch, locked target, stale snapshot and exit); JS card rendering, exact recipe, category condition, persistence, toggle/replacement and farming goals; existing builder/progress tests; Android APK build. Device observations are recorded separately under local-build/dex55.

## Companion layout in duo.57

Primary navigation is Current / Wishlist. The quest catalogue remains available through Current → 퀘스트 찾기. Key rows use one compact button with a read-only completion mark and a 36dp minimum height (formerly a separate 52dp checkbox row). Native and WebView controls share 12sp/px body labels, 36dp/px minimum buttons, 6dp/px corners, the existing palette and compact card padding. The native heading stays visible across both tabs. Wishlist targets precede the collapsed recommended presets; skill-builder and saved-build entry points are explicit. Entering or changing a live shop target resets the builder scroll to the selection card.

Device verification on duo.55: live 철도 Lv3 recipe, branch change to 톱날비수 Lv1, touch shows ★ 찜됨 and the stored target notification. Branch test wish was removed afterwards. The final duo.57 APK installs successfully (versionCode 1034); save bytes compare identical to the pre-test backup. USB disconnected after that install, so the final compact native layout and post-restart wishlist persistence still need on-device visual confirmation. Host regression tests pass; they do not replace that remaining observation.

## duo.58: builder belongs to the port menu

Per user preference, remove the lower-screen skill-builder and saved-build entry points and builder wording from the status line. Keep the native port-menu simulator unchanged. Wishlist recipe calculation and goals remain shared internal code; recommended wish targets, equipment lookup and material source views remain available. Wishlist and field regression checks and the Android build pass. No device was connected for installation.
