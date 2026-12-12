# MHXX scroll frames — dex124

User feedback: keep the earlier warm brown/gold palette and existing layout;
use actual game window parts rather than thin synthetic rectangles.

Restored DexWindow's original brown/gold palette and matched native HUD fills.
Selected navigation uses the original quest ribbon with an amber colour matrix,
rather than saturated red. Current uses original atlas shape 36 (document),
wishlist shape 44 (heart); battle remains shape 62.

Content frames now use the rolled rods and woven corners of the original quest
scroll: HD_questCounter_BM_NOMIP, rect (800,768)–(1016,1024), sliced at x824/992
and y792/1000. The light centre/crest is omitted. The material underneath comes
from HD_lobby00_BM_NOMIP's brown texture (0,64,128,96), cached as a tiled shader.
Border corners retain their proportions; only straight edge strips stretch.
If decoration sheets are missing, the existing resident window skin or simple
border remains available. Decoder output dimensions are checked for each crop.

A transparent, non-clickable, non-focusable map border view decorates the native
map without filling its centre. It is registered for the same atlas-ready
invalidation as item tiles. Its bounds follow the current map cell exactly;
it does not alter map touches, item slots, Hunter/Prowler state or layout sizes.

APK version 0.11.1-duo.124, installation code 1102, NET_VERSION remains 0.11.1.
Build and v3 signature verification passed. Existing bottom HUD regression
passed (Hunter/Prowler/rapid switching, art removal, map retention). No device
installation or physical display/touch test was performed. The local comparison
image is an illustrative rendering, not an Android screenshot.

Pre-existing DexCompanion.java and DexDecoAdvice.java advice work stays separate
and is retained in the build's working-tree backup.

## Polish pass — dex125

Kept palette/layout/input unchanged. Small tiles use 4dp scroll borders while
large panels retain 6dp. The wooden heading now keeps its source aspect ratio
instead of filling the header's unused width. Navigation pictograms sit closer
to their labels. Empty item slots omit the extra inset box and use dimmer text;
selection relies on the existing highlighted fill/underline instead of a second
outline over the scroll frame. Item labels and quantities use font ascent/descent
for vertical centring. Removed ineffective transparent ribbon marks.

Android 0.11.1-duo.125 / code 1103 built and signature verified; NET_VERSION stays
0.11.1. Design preview inspected at 1280×960. Preview uses sample contents, not
a device capture; physical display verification remains pending.

## Heading and selected menu contrast — dex126

App heading left padding is now 28dp, starting beyond the carved nameplate cap.
Selected and pressed navigation text/pictograms use dark ink on the amber ribbon;
other labels remain cream. A gold loading fallback preserves that contrast before
atlas decoding completes. Removed the short wooden app-nameplate background
inadvertently applied to arbitrary quest titles; quest labels retain their own
semantic colour and wrapping. No layout or input bounds changed.

APK 0.11.1-duo.126 / code 1104 built and signature verified, NET_VERSION 0.11.1.
Preview inspected; device installation and physical display validation pending.

## Selected text red; bright icons retained — dex127

Per user preference, selected/pressed menu labels use dark red (#8b211b) on the
amber ribbon. Pictograms retain their original bright pixels; the dark-ink icon
filter is removed. Other labels remain cream. Heading placement is unchanged.
Android 0.11.1-duo.127 / code 1105 built and signature verified; NET_VERSION is
still 0.11.1. Updated illustrative preview inspected; no device installation.
