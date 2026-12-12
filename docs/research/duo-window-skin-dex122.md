# Duo window skin — dex122

The lower-screen chrome now uses eight border slices from the player's active
`resident.arc` / `GUI\99_texture\HD_window_BM_MQ_NOMIP` (x224–312, y264–360).
The light parchment centre is omitted; its dark diamond texture (72,188,64,56)
is tiled at low opacity behind readable text. No extracted game textures are
bundled in the APK or committed to the repository.

The atlas is decoded once off the UI thread. Live views and drawables are weakly
registered and invalidated when decoding completes. Missing game files retain
a plain thin border and loading retries after three seconds. Existing icon,
favourite, input, Hunter/Prowler switching and layout dimensions are retained.
All neutral panels use charcoal/bronze, with gold reserved for selection.
Native HUD background colours match the Java chrome; native map/HUD frames
remain procedural, rather than claiming all panels use the texture.

Build: versionName `0.11.1-duo.122`, versionCode `1100`, NET_VERSION `0.11.1`.
APK build, v3 signature verification, git diff whitespace check and the existing
Hunter/Prowler bottom HUD regression test passed. No device installation or
physical display verification was performed. The comparison image is an HTML
illustration of the visual rules, with sample content, not an Android capture.

Existing uncommitted DexCompanion.java/DexDecoAdvice.java work is preserved and
included in the local build, but is not part of this design commit.
