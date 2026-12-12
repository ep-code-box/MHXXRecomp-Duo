# Duo 134: companion UI assets inside the locally built APK

The builder selects eight required atlases and item icon metadata from their own original/mod resident.arc, decodes only those textures with the host extractor, and packages assets/companion_ui/. Missing mod members fall back to the original archive. Invalid/missing required data stops the build. No game-derived image or item data is committed.

DexUiAssets opens APK assets without native startup or a running RomFS. DexWindow and DexGameIcons use those assets for the window, wood nameplate, quest ribbon/frame, backdrop, generic icons, Hunter Art frame and two monster sheets. Live names and gameplay state retain their existing source.

The generated manifest fingerprints the generator, host decoder and source archives and hashes all nine payload files. Packaging rechecks outputs. Generation stages a complete decoded/validated set before replacing the previous directory. Changing the source archive or losing/corrupting an output causes regeneration.

Validation: synthetic archive integration covers a partial mod overlay, per-member original fallback, cache stability, missing output regeneration, missing required members, truncated input and preservation of the previous successful output. Real game extraction produced eight valid PNGs. Full public and personal Android builds completed; their APK asset payload hashes match. Both carry versionName 0.11.1-duo.134, versionCode 1112 in local verification builds, NET_VERSION 0.11.1. Public source defaults to the new display version; installed versionCode remains independently configured. APK signature and packaged asset hashes verified. No device was connected for installation/visual verification.

## Superseded Android decoder result

Subsequent isolated Android testing found all eight original PNGs rejected due to the C writer resetting the empty IEND CRC. APK hash checks and a PC image validator alone did not catch it. duo.135 fixes the writer and validates every chunk CRC before packaging. A separate app with no game data loaded 8/8 fixed images and rendered the production nameplate/backdrop. Use duo.135 or later.
