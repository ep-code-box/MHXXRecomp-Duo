# Hunting Horn Melodies HUD candidate

Update 2026-12-06: the mod is not loaded or redistributed. The lower screen's horn panel (DexHornView.java) is our reimplementation; the idea, effect table and player fields are credited to Alixknd. The rest of this note is the earlier inspection record.

User-supplied source: https://gamebanana.com/mods/739370 . The user chose this mod instead of developing a separate lower-screen horn music panel. Keep Battle as compact item favorites on the left and native arts on the right.

Official ProfilePage/Core APIs inspected 2026-12-05. Title: Hunting Horn Melodies HUD; author Alixknd; version 2.3, manifest 2.3.0. Official download https://gamebanana.com/dl/1905420 , horn-songs-v23.zip, 48,726 bytes. MD5 matches the official file entry (540369bd78af980fbe75c7f18c8e2aa1); SHA256 46332caa11cc7b5fcb46b13e7dde2c8987aa891749be74b364dbd5e4751a5c08.

The original archive and unchanged installation tree are staged privately at local-build/mods/horn-songs-v23/. No plugin binary is committed or redistributed. The author's listing permits downloading/installing; leave the mod unchanged. Original structure:

    horn-songs/manifest.json
    horn-songs/romfs/nativeNX/plugins/horn_songs.nro

The manifest requires fexty12573/forge >=1.5.1. Our native Forge API reports 1.5.1. All eight imported Forge symbol names are present in the runtime; its ImGui imports include the generated forge_imgui_thunks.inc entry points. These checks do not establish successful loading, hook translation or correct graphics at runtime. The port already loads AArch32 Forge plugins and translates GU addresses to MHXX; do not install the console Forge exefs module into the recomp just to satisfy this plugin.

The official description says it reads the equipped horn's songs, tracks played notes and buffs/durations, and offers Forge settings. Purple-lib r33+ is optional for the in-game Mod Options settings page; with no Purple-lib the Forge menu remains the settings route. Recomp Android can open it through the port menu's Mods / Open the Forge menu. Song-mod changes require a game restart.

Outstanding: this is listed for MHGU. Test JP MHXX 1.5.1 code/data translation, active Korean patch text/font rendering, horn swaps, actual buff timing and the Android layout. Official language listing does not establish Korean support. Do not advertise Japanese/Korean compatibility from the Forge version check alone.

USB was disconnected at inspection time. No mod files have been placed on Duo and no live plugin execution is claimed. On reconnect, back up configuration/save, check that game is stopped before the startup-required plugin change, copy the unchanged horn-songs folder under the existing application mods directory, preserve existing load order and other mods, enable it and inspect plugin logs. Verify with a Hunting Horn equipped; roll back this mod folder/enable entry if it does not load. The local app source and lower-screen native arts changes remain independent.
