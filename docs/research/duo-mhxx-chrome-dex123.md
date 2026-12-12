# MHXX chrome — dex123

Reference reviewed: the separate Dragon's Crown project,
`gpu/shim/dcp_dash.cpp` (DrawBackdrop, MenuPanel, TabButton, GameButton),
`tools/dashboard_skin.py`, and its local dashboard-preview.png.
The useful principle is composing original game artwork with functional views;
its layout and Dragon's Crown assets are not copied into MHXX.

Existing view dimensions, touch bounds, navigation order, native HUD placement,
favourites and Hunter/Prowler transition code are retained. The lower-screen
root now uses MHXX's illustrated loading landscape (HD_load00, crop 0,0,580,556),
with aspect ratio preserved and a dark overlay. The heading uses the original
HD_lobby00 carved wooden nameplate (0,272,424,66), split into caps and centre.
Navigation uses the original HD_questCounter ribbon (632,352,256,72), plus the
existing game pictograms. Atlas coordinates are validated before drawing.
Dex122's actual window borders and low-opacity pattern remain in content tiles.
Dark title text on the light wood also has a readable parchment fallback.

All art is read at runtime from the player's resolved resident.arc, decoded off
the UI thread and cached. No extracted game images are packaged or committed.

APK: 0.11.1-duo.123 / installation code 1101; NET_VERSION remains 0.11.1.
Android build/signature verification and whitespace checks passed. The previous
bottom HUD Hunter/Prowler regression passed after the shared chrome changes.
No device installation or physical display validation was performed. The HTML
comparison is an illustrative rendering with sample content, not a device capture.

The pre-existing uncommitted decoration-advice work in DexCompanion.java and
DexDecoAdvice.java is preserved. Only the chrome hunks in DexCompanion.java are
staged for this design change; build backup includes the remaining working tree.
