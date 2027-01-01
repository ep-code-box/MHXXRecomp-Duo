# The Android build's settings (Makefile, PLATFORM=android; the APK itself: android/apk.mk). docs/research/android.md.
#
#   make PLATFORM=android ABI=x86_64      (the emulator)        make PLATFORM=android ABI=arm64-v8a      (phones)
#
# Each ABI builds its libraries into build-android/lib/<abi>/ (objects in obj-android/<abi>/), and the APK
# (build-android/mhgurecomp.apk) holds every ABI built so far:
#   libSDL3.so      SDL 3 (its Java activity in the APK starts the game)
#   libmain.so      the runtime (SDL_main), with shaderc and FFmpeg linked in
#   libmhgugame.so  the recompiled game code, linked against libmain.so for the runtime's functions
#
# Needs the Android SDK (ANDROID_HOME, default /c/Android/Sdk) with ndk, cmake, build-tools and platforms/android-35,
# and a JDK 17 or newer (JAVA_HOME, default /c/Android/jdk-21).
to_unix   = $(if $(1),$(shell cygpath -u '$(1)' 2>/dev/null || echo '$(1)'))
ANDROID_SDK ?= $(or $(call to_unix,$(ANDROID_HOME)),/c/Android/Sdk)
# Ignore stale symlinks (an NDK once kept in a removed worktree is not an installed toolchain).
NDK       ?= $(lastword $(sort $(foreach d,$(wildcard $(ANDROID_SDK)/ndk/*),$(if $(wildcard $(d)/toolchains/llvm/prebuilt/*/bin/clang),$(d)))))
JDK       ?= $(or $(call to_unix,$(JAVA_HOME)),/c/Android/jdk-21)
API       := 29
TRIPLE    := $(if $(filter x86_64,$(ABI)),x86_64,aarch64)-linux-android$(API)
LLVM      := $(firstword $(wildcard $(NDK)/toolchains/llvm/prebuilt/*/bin))
ifeq ($(LLVM),)
$(error no Android NDK in $(ANDROID_SDK)/ndk: install it (android sdk install ndk/<version>) or set NDK=)
endif
# (-fPIC: everything here goes into shared libraries; the NDK's default is -fPIE, for executables)
CC        := $(LLVM)/clang --target=$(TRIPLE) -fPIC
CXX       := $(LLVM)/clang++ --target=$(TRIPLE) -fPIC
# 16 KB pages (newer phones): every library's segments aligned for them
PAGE16    := -Wl,-z,max-page-size=16384

EXE       := $(B)/lib/$(ABI)/libmain.so
GAMELIB   := $(B)/lib/$(ABI)/libmhgugame.so
UPDATER   :=
OSFLAGS   :=
GENFLAGS  += -fPIC
RT_SRC    += runtime/platform/linux.c
# (the main Makefile's GLIBC_CHECK is Linux's; nothing to check against bionic)

# SDL3 as a shared library, as SDL's Java activity expects (System.loadLibrary("SDL3")), from the same release as the
# Linux build's; shaderc static, as on Linux. Both with the NDK's CMake toolchain (the SDK's cmake and ninja).
CMAKE_DIR := $(lastword $(sort $(wildcard $(ANDROID_SDK)/cmake/*)))
win_path   = $(shell cygpath -m '$(1)' 2>/dev/null || echo '$(1)')
CMAKE_BUILD = cd $(1) && MAKEFLAGS= "$(CMAKE_DIR)/bin/cmake" -S src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
                  -DCMAKE_MAKE_PROGRAM="$(call win_path,$(CMAKE_DIR)/bin/ninja)" \
                  -DCMAKE_TOOLCHAIN_FILE="$(call win_path,$(NDK)/build/cmake/android.toolchain.cmake)" \
                  -DANDROID_ABI=$(ABI) -DANDROID_PLATFORM=android-$(API) -DANDROID_STL=c++_static \
                  -DCMAKE_SHARED_LINKER_FLAGS="$(PAGE16)" -DCMAKE_POSITION_INDEPENDENT_CODE=ON $(2) > configure.log 2>&1 \
                  || { tail -20 configure.log; exit 1; }; \
              MAKEFLAGS= "$(CMAKE_DIR)/bin/cmake" --build build --parallel $$(getconf _NPROCESSORS_ONLN 2>/dev/null || sysctl -n hw.ncpu) $(3) > build.log 2>&1 || { tail -30 build.log; exit 1; }
SDL3      := bundled
SDL3_CONF := -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
SDL3_NEED :=
SDL_DEPS  := $(SDL3_DIR)/lib/libSDL3.so
SDL_LIBS  := -L$(SDL3_DIR)/lib -lSDL3
$(SDL3_DIR)/lib/libSDL3.so: $(SDL3_DIR)/.built ;
LIB_INC   := -I$(SDL3_DIR)/include -I$(SHADERC_DIR)/include

# FFmpeg cross-compiled with the NDK's clang (its configure runs here, its test programs aren't run). No assembly: its
# configure checks the arm64 assembler without --target (so the NDK's clang fails it), and plain C decodes the game's
# 960x540 movies easily.
FFMPEG_CC    = $(LLVM)/clang
FFMPEG_CONF += --enable-cross-compile --target-os=android --arch=$(if $(filter x86_64,$(ABI)),x86_64,aarch64) \
               --extra-cflags=--target=$(TRIPLE) --extra-ldflags=--target=$(TRIPLE) --cxx=$(LLVM)/clang++ \
               --ar=$(LLVM)/llvm-ar --nm=$(LLVM)/llvm-nm --ranlib=$(LLVM)/llvm-ranlib --strip=$(LLVM)/llvm-strip \
               --host-cc=clang --enable-pic --disable-asm

# libmain.so: SDL calls its SDL_main. (--exclude-libs: shaderc and FFmpeg stay inside, as on Linux; libc++ static.)
# (--no-undefined: a function newer than Android $(API) fails here, not on the player's device when the game starts)
LDFLAGS   := -shared -Wl,-soname,libmain.so -Wl,--no-undefined $(PAGE16) -Wl,--exclude-libs,ALL $(SDL_LIBS) $(AV_LIBS) -lvulkan $(SHADERC_LIBS) \
             -landroid -llog -ldl -lm -lz -static-libstdc++
GAMELIB_LDFLAGS := -shared -Wl,-soname,libmhgugame.so -Wl,--no-undefined $(PAGE16) -L$(B)/lib/$(ABI) -lmain

# Voice chat: pinned Opus, built for the same Android ABI as the runtime.
OPUS_VER := 1.5.2
OPUS_SHA256 := 65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1
OPUS_TAR := third_party/opus/opus-$(OPUS_VER).tar.gz
OPUS_DIR := $(O)/opus-$(OPUS_VER)
OPUS_LIBS := $(OPUS_DIR)/lib/libopus.a
LIB_INC += -I$(OPUS_DIR)/include
LIB_STAMPS += $(OPUS_DIR)/.built
LDFLAGS += $(OPUS_LIBS) -lm

$(OPUS_TAR):
	@mkdir -p $(dir $@)
	curl -fL --retry 3 -o $@.part https://downloads.xiph.org/releases/opus/opus-$(OPUS_VER).tar.gz
	echo "$(OPUS_SHA256)  $@.part" | sha256sum -c -
	mv -f $@.part $@

$(OPUS_DIR)/.built: $(OPUS_TAR)
	@echo "$(OPUS_SHA256)  $<" | sha256sum -c -
	mkdir -p $(OPUS_DIR)/src
	tar -xzf $< -C $(OPUS_DIR)/src --strip-components=1
	$(call CMAKE_BUILD,$(OPUS_DIR),-DCMAKE_INSTALL_PREFIX="$(abspath $(OPUS_DIR))" -DBUILD_SHARED_LIBS=OFF -DOPUS_BUILD_TESTING=OFF -DOPUS_BUILD_PROGRAMS=OFF,--target install)
	touch $@
$(OPUS_LIBS): $(OPUS_DIR)/.built ;

ifeq ($(ABI),arm64-v8a)
LDFLAGS := $(filter-out -lvulkan,$(LDFLAGS))
ADRENO_BUILD := $(O)/adrenotools
DRIVER_LIBS := $(B)/lib/$(ABI)/libmhxxvulkan.so $(B)/lib/$(ABI)/libturnip_v32.so $(B)/lib/$(ABI)/libturnip_duo51.so
LIB_STAMPS += $(ADRENO_BUILD)/.built
$(ADRENO_BUILD)/.built: third_party/adrenotools/CMakeLists.txt
	@mkdir -p $(ADRENO_BUILD)
	"$(CMAKE_DIR)/bin/cmake" -S third_party/adrenotools -B $(ADRENO_BUILD) -G Ninja -DCMAKE_MAKE_PROGRAM="$(CMAKE_DIR)/bin/ninja" -DCMAKE_TOOLCHAIN_FILE="$(NDK)/build/cmake/android.toolchain.cmake" -DANDROID_ABI=$(ABI) -DANDROID_PLATFORM=android-$(API) -DANDROID_STL=c++_static -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_SHARED_LINKER_FLAGS="$(PAGE16)"
	"$(CMAKE_DIR)/bin/cmake" --build $(ADRENO_BUILD) --parallel 8
	@mkdir -p $(B)/lib/$(ABI)
	cp $(ADRENO_BUILD)/src/hook/*.so $(B)/lib/$(ABI)/
	touch $@
$(B)/lib/$(ABI)/libturnip_duo51.so: third_party/turnip-duo51/libvulkan_freedreno.so
	@mkdir -p $(dir $@)
	cp $< $@
$(B)/lib/$(ABI)/libturnip_v32.so: third_party/turnip-v32/libvulkan_freedreno.so
	@mkdir -p $(dir $@)
	cp $< $@
$(B)/lib/$(ABI)/libmhxxvulkan.so: android/vulkan_loader.c $(ADRENO_BUILD)/.built $(SDL3_DIR)/.built
	$(CXX) -x c -O2 -shared -fvisibility=hidden $(PAGE16) -Wl,-soname,libmhxxvulkan.so -I$(SDL3_DIR)/include -Ithird_party/adrenotools/include -c $< -o $(O)/vulkan_loader.o
	$(CXX) -shared $(PAGE16) -Wl,-soname,libmhxxvulkan.so -Wl,--exclude-libs,ALL $(O)/vulkan_loader.o $(ADRENO_BUILD)/libadrenotools.a $(ADRENO_BUILD)/lib/linkernsbypass/liblinkernsbypass.a $(SDL_LIBS) -landroid -llog -ldl -static-libstdc++ -o $@
$(EXE): | $(DRIVER_LIBS)
endif
