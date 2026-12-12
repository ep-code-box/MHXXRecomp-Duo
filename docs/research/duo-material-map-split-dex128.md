# Material and field map split — dex128

The actual dex_builder.html WebView now uses a fixed left map pane and an
independently scrolling right information pane for material sources, selected
region gathering and selected monster habitat pages. The native app header,
navigation, battle layout and other WebView routes are unchanged.

Existing maps, legends and missing-area notices are moved into the map pane;
existing source/quest/recipe controls remain in the information pane. All source
regions are selectable in a horizontal rail. Gathering entries can select their
region and highlight the matching area without resetting information scroll.
Maps fit the available pane height while retaining their image aspect ratio.
Monster-only materials can show habitat maps. Unmapped materials have a clear
left-pane fallback. The item header shows saved ownership and wishlist/planned
requirements, with its description folded and actions in a compact row.

This corrects the actual product, rather than presenting a separately redesigned
mockup. The demonstration wraps the unchanged outer header around the actual
modified WebView HTML using sample inventory; it is not an Android device capture.

Validation:
- tests/test_dex_map_split.py runs the real HTML/data in isolated headless Chrome
  at 731x431 (Duo WebView dimensions). 18 assertions cover pane geometry, map fit,
  independent scrolling, region selection, area highlight, preserved scroll,
  region/monster pages, monster-only materials, no-map fallback and normal routes.
- Existing test_dex_field.js, test_dex_shop.js and test_dex_builder.js passed.
- APK build, v3 signature verification and whitespace check passed.

APK 0.11.1-duo.128, install code 1106; NET_VERSION remains 0.11.1. No device
installation or physical touch/display validation was performed.
Pre-existing DexCompanion.java/DexDecoAdvice.java changes remain separate.
