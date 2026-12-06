# Selective upstream review for Retroid Duo

User intent: keep the skill builder in the port's own upper-screen menu, simplify the lower companion, and reuse useful upstream dual-screen/gameplay and menu work. Baseline before review: personal/retroid-duo 8369e0a; the dex58 source.bundle contains the complete history. No upstream runtime changes have been merged by this review.

## Fixed upstream evidence

Repository: https://github.com/morerokk/MHGURecomp
Reviewed tag: 0.21.4, tree/commit 9feec747cffe74c7338a230f0c4ba17e1f8b90e5.
The master Korean README inspected earlier omitted the feature; it is insufficient evidence for absence. Release 0.20.3 explicitly fixes touch on the MHXX-style second screen. Tag 0.21.4 contains the implementation:

- runtime/nvn/vulkan/bottom_hud.c / .h
- runtime/nvn/vulkan/second_display*.c / .h
- android/java/io/github/morerokk/mhgurecomp/DualScreen.java
- recording/replay integration in runtime/nvn/vulkan/exec.c
- touch-input integration in runtime/host_input.c
- layout/configuration and controller-binding UI in runtime/settings_panel.cpp

The bottom HUD credits cerroverb's aarch64 fork 89c29ab, under MIT. Preserve this attribution/license if copying the implementation.

## What to reuse and what needs separate work

| Feature | Actual upstream implementation | Duo decision |
| --- | --- | --- |
| Native minimap | Replays selected HUD draws; native game map modes and clipping | Candidate for the hunting Current view. Keep existing material maps accessible. Verify MHXX JP HUD layers/coordinates first. |
| Hunter Arts | Native names/gauges; vertical or horizontal three-art layout; touch holds ZL + X/A/B | High priority. Verify MHXX control type; inject logical game actions after face-button remapping, avoiding the earlier A/B macro regression. |
| Item bar | Native selected-item HUD; sides step through items via itembar_scroll; centre holds Y to use | High priority. Existing MHXX item-bar hooks are ported. This is not an eight-item favorite grid; favorites require additional implementation and live pouch counts. |
| Target camera / camera pad | Target switch and right-stick touch pad | Secondary; physical controls already exist on Duo. Keep optional rather than occupying the default layout. |
| Status / Palico bars | Native HUD groups | Optional; choose based on lower-screen space. |
| Hunting Horn sheet music | No dedicated kind in the reviewed bottom_hud.c (arts, map, itembar, status, palico, target, dpad only) | Separate work: use equipped MHXX weapon notes and Japanese/Korean game message data. Do not describe it as an existing upstream panel. |
| Port settings appearance | Gold/Blue/Hunter theme definitions and frames are already shared with our menu; ours additionally has Double Cross | Keep existing themes; don't replace the custom menu merely for an identical palette. |
| Port controller settings | Newer action-binding UI, controller visualization and binding subwindow (BVColors/draw_bind_window) | Review for selective porting. Preserve custom build simulator, save tools, Korean text and Duo driver entries. |

## Integration constraints

Use one owner for the lower display. Upstream DualScreen creates its own Presentation; enabling it beside DexCompanion would create competing windows. The native SurfaceView should become a view inside our existing presentation, with Current/Wishlist navigation and town/smithy/hunt context preserved.

Upstream draws selected HUD pieces again with the current submission's resources, then copies the finished image to host memory for the panel. Never retain transient descriptors/buffers across submissions. Its no-wait slot handling matters. Measure the additional GPU work and copy cost on Duo at the chosen panel resolution before moving/removing upper HUD components; no performance improvement is established by this source review.

The fixed HUD source coordinates are measured for GU 1.4.0. Validate them against MHXX 1.5.1 with the Korean patch rather than copying GU game addresses or assuming the outlines match. Prefer existing native item-selection/action validity checks; never replace quantity, gauge, or cooldown checks with writes.

The new settings file is substantially larger than ours and includes feature dependencies. Port the relevant UI pieces with their types, localization and input routing; do not wholesale overwrite settings_panel.cpp/config or merge every unrelated renderer/network change.

## Validation needed before installation claims

Confirm correct native HUD groups; art slot/gauge and input by equipped style; item selection/use with depleted, unavailable and sheathed/unsheathed states; physical gamepad focus while touching lower screen; transitions through loading, home/resume and display reconnect; material wishlist and upper-menu custom tools; frame cost at FHD. Horn sheet music has its own content/weapon matching check.

Status updated for dex61: the selective native HUD/SurfaceView integration and compact upper navigation are implemented and build successfully. See `duo-ui-dex61.md` for validation and rollout limits. ADB was disconnected: no installation or physical-screen verification is claimed.
