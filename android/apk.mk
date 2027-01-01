# The APK (Makefile, PLATFORM=android; settings in android/android.mk), made with the SDK's own tools, no Gradle:
# SDL's Java sources (javac + d8 -> classes.dex), the manifest (aapt2), the assets, then the libraries (without their
# debug info, stored uncompressed and 16 KB aligned: Android maps them straight from the APK; the build folder keeps
# them whole, for symbols in crash backtraces), aligned (zipalign) and signed (apksigner).
#   make PLATFORM=android ABI=x86_64            build-android/mhgurecomp.apk: every ABI built so far
#                                                 (build-android/lib/<abi>/), signed with the SDK's debug key
#   make PLATFORM=android ABI=x86_64 install    that APK onto the running emulator / the connected phone (adb)
#   make PLATFORM=android dist VERSION=0.13.0   the release: dist/Android-MHXXRecomp.<version>.apk, arm64-v8a only,
#                                                 signed with the release key (on Windows, make dist does this too)
#   make PLATFORM=android release-key           that key, once ever (below)
# The assets are what a PC release has beside the exe: pipelines.list, licenses/ and bonus/system (BONUS), which the
# app copies into its folder (runtime/platform/android.c).
BUILD_TOOLS := $(lastword $(sort $(wildcard $(ANDROID_SDK)/build-tools/*)))
ANDROID_JAR := $(lastword $(sort $(wildcard $(ANDROID_SDK)/platforms/android-*/android.jar)))
TARGET_API  := $(patsubst android-%,%,$(notdir $(patsubst %/,%,$(dir $(ANDROID_JAR)))))
ADB         := $(ANDROID_SDK)/platform-tools/adb
APK         := $(B)/mhgurecomp.apk
APK_O       := obj-android/apk
JAVA_SRC    := $(SDL3_DIR)/src/android-project/app/src/main/java/org/libsdl/app
APP_JAVA    := $(wildcard android/java/io/github/morerokk/mhgurecomp/*.java)  # (the app's own: the import)
APP_RES     := $(wildcard android/res/*/*)  # (the Android TV home screen's banner, the launcher icon)
DEBUG_KEY   := $(HOME)/.android/debug.keystore
# The release key: every release must be signed with the same one, or Android refuses it as an update, and players
# would have to uninstall first (losing the app's folder: their game files and saves). Made once, by make release-key,
# with a random password in the .pass file beside it: keep both safe, and copy them to every PC that makes releases.
# (In the Windows profile's .android, where the SDK keeps its own: MSYS2's HOME isn't the same in every shell, and
# make dist never makes a new key by itself.)
RELEASE_KEY ?= $(or $(call to_unix,$(USERPROFILE)),$(HOME))/.android/mhxxrecomp-release.keystore
RELEASE_PASS = $(RELEASE_KEY).pass
# A public worktree has fewer commits than the personal fork: commit count made a newer Duo APK a downgrade.
# Version fields provide one ordering across both histories; versionName remains VERSION.
APK_VERSION_CODE ?= $(shell $(PY) android/version_code.py "$(VERSION)")
# (the .bat tools of the SDK need the JDK, found through JAVA_HOME; on Linux and macOS they are shell scripts)
BAT         := $(if $(wildcard $(BUILD_TOOLS)/d8.bat),.bat)
SDK_ENV     := JAVA_HOME="$(call win_path,$(JDK))" PATH="$(JDK)/bin:$$PATH"
# The lower screen's dex data (android/res/raw/dex_*.json), made from YOUR game files by tools/build-companion-data.sh
# at the first build and whenever a generator changes: the game's romfs, the Korean patch's (unzipped in game/ or
# KOR_PATCH=...) and the MHGU database (mhgu.db, fetched once if missing). Private data: never commit or share it.
DEX_ROMFS   := $(firstword $(wildcard game/romfs) $(GAME)/romfs)
KOR_PATCH   ?= $(firstword $(wildcard game/0100C3800049C000/romfs game/*/0100C3800049C000/romfs $(GAME)/0100C3800049C000/romfs))
MHGU_DB     ?= mhgu.db
MHGU_DB_URL := https://github.com/gatheringhallstudios/MHGenDatabase/raw/develop/app/src/main/assets/databases/mhgu.db.zip
DEX_DATA    := android/res/raw/dex_equipment.json
DEX_GEN     := tools/build-companion-data.sh $(wildcard tools/build_dex_*.py tools/add_dex_*.py tools/import_*.py)
$(MHGU_DB):
	curl -fL -o $@.zip $(MHGU_DB_URL) && unzip -o -q $@.zip -d $(dir $@) && rm -f $@.zip
$(DEX_DATA): $(DEX_GEN) | $(MHGU_DB)
	@test -d "$(DEX_ROMFS)" || { echo "도감 자료: 게임 romfs가 없어요 (game/romfs)"; exit 1; }
	@test -n "$(KOR_PATCH)" -a -d "$(KOR_PATCH)" || { echo "도감 자료: 한글패치를 game 폴더 안에 풀어 주세요 (game/0100C3800049C000/romfs), 또는 KOR_PATCH=경로"; exit 1; }
	PY=$(PY) tools/build-companion-data.sh "$(DEX_ROMFS)" "$(KOR_PATCH)" "$(MHGU_DB)"
	@touch $@

# Host decoder: do not run an Android binary on the build computer.
DEX_UI_TOOL := build/mhxx-texextract$(if $(filter MINGW% MSYS% CYGWIN%,$(UNAME)),.exe)
DEX_UI_DIR := android/generated/companion_ui
DEX_UI_MANIFEST := $(DEX_UI_DIR)/manifest.json
$(DEX_UI_TOOL): tools/texextract/texextract.c runtime/nvn/tegra.c runtime/nvn/formats.c runtime/nvn/bcn.c runtime/nvn/astc.c runtime/nvn/tegra.h runtime/nvn/bcn.h runtime/nvn/astc.h
	sh tools/texextract/build.sh
$(APK_O)/companion-ui-source: FORCE
	@mkdir -p $(dir $@); echo '$(abspath $(DEX_ROMFS))|$(abspath $(KOR_PATCH))' > $@.new; \
	    if cmp -s $@.new $@; then rm $@.new; else mv $@.new $@; fi
$(DEX_DATA): $(DEX_UI_TOOL)
$(DEX_UI_MANIFEST): tools/build_dex_ui_assets.py $(DEX_UI_TOOL) $(APK_O)/companion-ui-source $(wildcard $(DEX_ROMFS)/nativeNX/arc/resident.arc $(KOR_PATCH)/nativeNX/arc/resident.arc)
	$(PY) tools/build_dex_ui_assets.py --romfs "$(DEX_ROMFS)" $(if $(KOR_PATCH),--patch-romfs "$(KOR_PATCH)") --extractor "$(DEX_UI_TOOL)" --output "$(DEX_UI_DIR)"

APK_DEPS     = $(DEX_UI_MANIFEST) $(DEX_DATA) $(APK_O)/AndroidManifest.xml $(APP_RES) $(APK_O)/classes.dex $(EXE) $(if $(GEN_SRC),$(GAMELIB)) $(SDL_DEPS) \
               $(DRIVER_LIBS) android/apk.py $(wildcard extras/pipelines.list) $(LICENSE_TXT) $(BONUS)
DEBUG_SIGN   = --ks "$(call win_path,$(DEBUG_KEY))" --ks-pass pass:android --key-pass pass:android
# (no --key-pass: the keystore's; apksigner would read a second line of the same file for it. No v4 signature: it only
# serves adb's incremental install, and would leave an .idsig file beside the APK in dist/)
RELEASE_SIGN = --ks "$(call win_path,$(RELEASE_KEY))" --ks-pass "file:$(call win_path,$(RELEASE_PASS))" \
               --v4-signing-enabled false
DIST_APK     = $(DIST)/Android-MHXXRecomp.$(VERSION).apk

# $(call pack_apk,<apk>,<ABIs>,<apksigner's key options>)
define pack_apk
$(PY) tools/build_dex_ui_assets.py --romfs "$(DEX_ROMFS)" $(if $(KOR_PATCH),--patch-romfs "$(KOR_PATCH)") --extractor "$(DEX_UI_TOOL)" --output "$(DEX_UI_DIR)"
@mkdir -p $(B)/lib/$(ABI) $(APK_O) $(dir $(1))
cp $(SDL_DEPS) $(B)/lib/$(ABI)/
rm -rf $(APK_O)/assets && mkdir -p $(APK_O)/assets/bonus && $(if $(wildcard extras/pipelines.list),cp extras/pipelines.list $(APK_O)/assets/ &&) \
    cp -r $(B)/licenses $(APK_O)/assets/ && cp -R "$(DEX_UI_DIR)" "$(APK_O)/assets/companion_ui" $(if $(BONUS),&& cp "$(BONUS)" $(APK_O)/assets/bonus/system)
"$(BUILD_TOOLS)/aapt2" compile --dir android/res -o $(APK_O)/res.zip
"$(BUILD_TOOLS)/aapt2" link -o $(APK_O)/base.apk --manifest $(APK_O)/AndroidManifest.xml -I "$(call win_path,$(ANDROID_JAR))" \
    -A $(APK_O)/assets $(APK_O)/res.zip --min-sdk-version $(API) --target-sdk-version $(TARGET_API) \
    --version-code $(APK_VERSION_CODE) --version-name $(VERSION)
rm -rf $(APK_O)/lib && for a in $(2); do mkdir -p $(APK_O)/lib/$$a; \
    for f in $(B)/lib/$$a/*.so; do "$(LLVM)/llvm-strip" --strip-debug -o $(APK_O)/lib/$$a/$$(basename $$f) $$f || exit 1; done; done
$(PY) android/apk.py $(APK_O)/base.apk $(APK_O)/unaligned.apk $(APK_O)/classes.dex $(APK_O)/lib
"$(BUILD_TOOLS)/zipalign" -f -P 16 4 $(APK_O)/unaligned.apk $(APK_O)/aligned.apk
$(SDK_ENV) "$(BUILD_TOOLS)/apksigner$(BAT)" sign $(3) --out $(1) $(APK_O)/aligned.apk
@echo "apk: $(1) ($$(du -h $(1) | cut -f1), ABIs: $(2))"
endef

apk: $(APK)

# SINGLE_SCREEN=1: a build for one-screen devices (DexCompanion: the companion over the game, both sticks pressed).
# The manifest as built, rewritten when the choice or the source changes.
SINGLE_SCREEN ?=
SINGLE_VALUE  := $(if $(filter 1,$(SINGLE_SCREEN)),true,false)
$(APK_O)/AndroidManifest.xml: android/AndroidManifest.xml FORCE
	@mkdir -p $(APK_O); sed 's/\(android:name="mhxx.singleScreen" android:value="\)false"/\1$(SINGLE_VALUE)"/' $< > $@.new; \
	    if cmp -s $@.new $@; then rm $@.new; else sleep 1; mv $@.new $@; touch $@; fi  # (sleep: newer than an APK just packed, to make 3.81's seconds)

$(APK_O)/classes.dex: $(SDL3_DIR)/.built $(APP_JAVA)
	rm -rf $(APK_O)/classes $(APK_O)/dex && mkdir -p $(APK_O)/classes $(APK_O)/dex
	"$(JDK)/bin/javac" -nowarn -Xlint:-options -source 8 -target 8 -encoding UTF-8 -bootclasspath "$(call win_path,$(ANDROID_JAR))" \
	    -d $(APK_O)/classes $(JAVA_SRC)/*.java $(APP_JAVA)
	$(SDK_ENV) "$(BUILD_TOOLS)/d8$(BAT)" --release --min-api $(API) --lib "$(call win_path,$(ANDROID_JAR))" --output $(APK_O)/dex \
	    $$(find $(APK_O)/classes -name '*.class')
	cp $(APK_O)/dex/classes.dex $@

$(DEBUG_KEY):
	@mkdir -p $(dir $@)
	"$(JDK)/bin/keytool" -genkeypair -keystore "$(call win_path,$@)" -storepass android -alias androiddebugkey \
	    -keypass android -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"

release-key:
	@test ! -e "$(RELEASE_KEY)" || { echo "apk: $(RELEASE_KEY) exists already: releases keep that one"; exit 1; }
	@mkdir -p $(dir $(RELEASE_KEY))
	@$(PY) -c "import secrets; print(secrets.token_urlsafe(24), end='')" > "$(RELEASE_PASS)"
	"$(JDK)/bin/keytool" -genkeypair -keystore "$(call win_path,$(RELEASE_KEY))" -storetype PKCS12 \
	    -storepass:file "$(call win_path,$(RELEASE_PASS))" -keypass:file "$(call win_path,$(RELEASE_PASS))" \
	    -alias mhxxrecomp -keyalg RSA -keysize 4096 -validity 36500 -dname "CN=MHXXRecomp"
	@echo "apk: made the release key $(RELEASE_KEY) (password in $(RELEASE_PASS)): back both up, every release needs them"
$(RELEASE_KEY):
	@echo "dist: no release key $@: copy it (with its .pass) from the PC that made the earlier releases,"; \
	 echo "      or for the very first release make it: make PLATFORM=android release-key"; exit 1

# (the libraries: whichever ABIs build-android/lib/ has; rebuilt whenever this ABI's change)
$(APK): $(APK_DEPS) $(DEBUG_KEY) android/apk.mk android/version_code.py
	$(call pack_apk,$@,$(notdir $(wildcard $(B)/lib/*)),$(DEBUG_SIGN))

dist: $(APK_DEPS) $(RELEASE_KEY)
	$(CHECK_VERSION)
	@test "$(ABI)" = arm64-v8a || { echo "dist: the release is arm64-v8a (phones): ABI=arm64-v8a"; exit 1; }
	$(call pack_apk,$(DIST_APK),arm64-v8a,$(RELEASE_SIGN))
	@echo "dist: $(DIST_APK)"; echo "      $$(stat -c %s $(DIST_APK)) bytes, sha256:$$(sha256sum $(DIST_APK) | cut -d' ' -f1)"

install: $(APK)
	"$(ADB)" install -r $(APK)

.PHONY: apk install release-key
