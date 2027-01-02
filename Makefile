# MHXX Recomp build (from MHGU Recomp's)
# Windows: MSYS2 UCRT64 (clang, lld, make; see docs/BUILD.md). Linux: clang (planned).
#
#   make gen GAME=<folder with exefs/ and romfs/>   recompile the game code from your own dump into generated/
#   make -j4                                        build "build/MHXX Recomp.exe" (Linux: build/mhgurecomp) and the
#                                                   game code library, the launcher (build/mhxx-launcher.exe) and the
#                                                   texture extractor, with the DLLs and the game files (build/data):
#                                                   start build/mhxx-launcher.exe
# build/ holds only the game folder (what a player copies); the compiler's files go to obj/.
#   make PLATFORM=android ABI=arm64-v8a|x86_64      the Android APK instead (android/android.mk): build-android/
UNAME := $(shell uname -s)
ifneq ($(filter MINGW% MSYS% CYGWIN% Windows_NT,$(UNAME) $(OS)),)
PLATFORM := windows
else
PLATFORM := linux
endif
ANDROID  := $(filter android,$(PLATFORM))
ABI      ?= arm64-v8a

GAME     ?= ../mhxx/game
GEN      ?= generated
B        ?= $(if $(ANDROID),build-android,build)
O        ?= $(if $(ANDROID),obj-android/$(ABI),obj)
CC       := clang
CXX      := clang++
# AVX2 + FMA (Haswell or newer); Android: the ABI's baseline (arm64-v8a: ARMv8.0, x86_64: SSE4.2)
GENARCH  ?= $(if $(ANDROID),,-march=x86-64-v3)
# Device presets for the Android build: the recompiled game code built for one handheld's CPU (make PLATFORM=android
# DEVICE=duo ...). Each turns on only the instructions that CPU has; SVE stays off (the Duo's A720s have it, but its
# Android does not enable it, so code using it would crash). With a preset the game code defaults to -O2.
#   duo        Retroid Pocket Duo, Qualcomm Q-7790: Cortex-A720 + A520 (read from the device)
#   duo-lite   Retroid Pocket Duo Lite, QCS6125: Cortex-A73 + A53
#   thor       AYN Thor Base / Pro / Max (also thor-base, thor-pro, thor-max), Snapdragon 8 Gen 2: X3 + A715 + A710 + A510
#   thor-lite  AYN Thor Lite, Snapdragon 865: Cortex-A77 + A55
# Only duo has been run; if a preset's build crashes at start on its device, build without DEVICE (plain arm64).
DEVICE_ARCH_duo       := -march=armv8.4-a+fp16+i8mm+bf16 -mtune=cortex-a720
DEVICE_ARCH_duo-lite  := -march=armv8-a+crc -mtune=cortex-a73
DEVICE_ARCH_thor      := -march=armv8.4-a+fp16+i8mm+bf16 -mtune=cortex-a715
DEVICE_ARCH_thor-base := $(DEVICE_ARCH_thor)
DEVICE_ARCH_thor-pro  := $(DEVICE_ARCH_thor)
DEVICE_ARCH_thor-max  := $(DEVICE_ARCH_thor)
DEVICE_ARCH_thor-lite := -march=armv8.2-a+fp16+dotprod+rcpc -mtune=cortex-a77
# The rendering resolution a fresh install starts with, for about 60 fps (the in-game settings change it any time).
# duo: measured (village: 1080p 34-36 fps, 1600x900 46, 1280x720 58-59). The others are estimates from their GPUs.
DEVICE_RENDER_duo       := 1280x720
DEVICE_RENDER_duo-lite  := 960x540
DEVICE_RENDER_thor      := Auto
DEVICE_RENDER_thor-base := Auto
DEVICE_RENDER_thor-pro  := Auto
DEVICE_RENDER_thor-max  := Auto
DEVICE_RENDER_thor-lite := 1280x720
RENDER_DEFAULT := $(or $(DEVICE_RENDER_$(DEVICE)),Auto)
# UPDATE_REPO: the GitHub repository whose latest release the update notice compares with (the Duo builds: the Duo fork)
UPDATE_REPO ?= $(if $(filter duo duo-lite,$(DEVICE)),ep-code-box/MHXXRecomp-Duo,SDK1175/MHXXRecomp)
ifneq ($(DEVICE),)
ifeq ($(origin DEVICE_ARCH_$(DEVICE)),undefined)
$(error unknown DEVICE=$(DEVICE): use duo, duo-lite, thor (thor-base, thor-pro, thor-max) or thor-lite)
endif
GENARCH := $(DEVICE_ARCH_$(DEVICE))
endif
# GENOPT: the recompiled game code's optimisation level (upstream -O1: shortest build; -O2 / -O3 faster code, longer build)
GENOPT   ?= $(if $(DEVICE),-O2,-O1)
GENFLAGS := $(GENOPT) -fno-strict-aliasing -ffp-contract=off -fno-math-errno -Wno-return-type -Wno-unused-label \
            -Wno-parentheses-equality -Wno-unused-value -fvisibility=hidden -Iruntime $(GENARCH)

GEN_SRC  := $(wildcard $(GEN)/main/*.c) $(wildcard $(GEN)/sdk/*.c)
GEN_OBJ  := $(patsubst $(GEN)/%.c,$(O)/gen/%.o,$(GEN_SRC)) $(O)/gen/tools/gamelib_entry.o
RT_SRC   := $(wildcard runtime/*.c) $(wildcard runtime/hle/*.c) $(wildcard runtime/services/*.c) $(wildcard runtime/net/*.c) \
            runtime/nvn/objects.c runtime/nvn/cmdbuf.c runtime/nvn/nvn_args.c runtime/nvn/tegra.c runtime/nvn/formats.c \
            runtime/nvn/backend_null.c runtime/nvn/astc.c runtime/nvn/bcn.c runtime/nvn/textex.c runtime/nvn/maxwell/translate.c $(wildcard runtime/nvn/vulkan/*.c) \
            runtime/platform/$(PLATFORM).c
# (simd_int.c / neon.c, helpers of the recompiled code, live in the executable: the game code library imports them,
# and runtime/interp.c uses them too)
RT_HDRS  := $(wildcard runtime/*.h) $(wildcard runtime/game/*.h) $(wildcard runtime/net/*.h) $(wildcard runtime/platform/*.h) $(wildcard runtime/nvn/*.h) $(wildcard runtime/nvn/*/*.h) third_party/sgsr2/src/sgsr2_glsl.h

# FFmpeg (the game's movies, runtime/hle/movie.c): by default a small static build of a pinned FFmpeg release, made
# here from its source (downloaded once to third_party/ffmpeg/, checked against FFMPEG_SHA256) with only what the movies
# use: MP4 holding H.264 video and AAC audio. Nothing to install or ship (Linux distributions carry different FFmpeg
# versions, and an executable linked to one doesn't start with another), and no GPL parts: FFmpeg's LGPL 2.1 only.
# FFMPEG=system links the system's own avformat / avcodec / avutil instead.
FFMPEG        ?= bundled
FFMPEG_VER    := 9.0.2
FFMPEG_SHA256 := 8c3850283eb25fa026482078a04051e0be17347b09ef81a0849bec15a96e002e
FFMPEG_TAR    := third_party/ffmpeg/ffmpeg-$(FFMPEG_VER).tar.xz
FFMPEG_DIR    := $(O)/ffmpeg-$(FFMPEG_VER)
FFMPEG_LIBS   := $(addprefix $(FFMPEG_DIR)/lib/,libavformat.a libavcodec.a libavutil.a)
FFMPEG_CONF   := --disable-everything --disable-programs --disable-doc --disable-network --disable-autodetect \
                 --disable-debug --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample \
                 --enable-static --disable-shared --enable-protocol=file --enable-demuxer=mov \
                 --enable-parser=h264,aac --enable-decoder=h264,aac
# (nasm: FFmpeg's assembly for x86; without it the plain C versions, fast enough for 960x540 movies)
FFMPEG_CONF   += $(if $(shell command -v nasm 2>/dev/null),,--disable-x86asm)
FFMPEG_CC      = $(CC)
ifeq ($(FFMPEG),system)
AV_LIBS  := -lavformat -lavcodec -lavutil
AV_DEPS  :=
else
AV_DEPS  := $(FFMPEG_LIBS)
AV_LIBS  :=
endif

# SDL3 and shaderc (Linux): by default static builds of pinned releases, made here from their sources like FFmpeg
# (downloaded once to third_party/, checked against their SHA-256), the versions MSYS2 has for the Windows build. Not
# every distribution has them (Ubuntu 24.04 / Linux Mint 22: no SDL3), and a distribution's own can need a newer glibc
# than GLIBC_MAX. SDL still loads X11, Wayland, libdecor, PipeWire / PulseAudio / ALSA, udev... from the system when
# it runs, as its shared library does. Needs cmake. SDL3=system / SHADERC=system link the system's libSDL3.so.0 /
# libshaderc_shared.so.1 instead. (Windows: always MSYS2's, their DLLs bundled.)
SDL3          ?= $(if $(filter windows,$(PLATFORM)),system,bundled)
SHADERC       ?= $(if $(filter windows,$(PLATFORM)),system,bundled)
SDL3_VER      := 3.4.18
SDL3_SHA256   := 9c75cf16330322c217dedd2e0609f1124f1b54b8633e763467b4684d0f4334a3
SDL3_TAR      := third_party/sdl3/SDL3-$(SDL3_VER).tar.gz
SDL3_DIR      := $(O)/sdl3-$(SDL3_VER)
SDL3_PATCHES  := third_party/sdl3/patches/aaudio-resume-recovery.patch
SDL3_CONF     := -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
# (what a player's desktop needs: the configure must find these, or SDL would quietly build without them)
SDL3_NEED     := X11 WAYLAND WAYLAND_LIBDECOR PIPEWIRE PULSEAUDIO ALSA HIDAPI LIBUDEV DBUS
# shaderc with the glslang and SPIRV-Tools / SPIRV-Headers releases it was released with, in one static library
SHADERC_VER   := 2026.4
GLSLANG_VER   := 16.6.0
SPIRV_VER     := 1.4.363.0
SHADERC_PARTS := shaderc-$(SHADERC_VER) glslang-$(GLSLANG_VER) SPIRV-Tools-$(SPIRV_VER) SPIRV-Headers-$(SPIRV_VER)
SHADERC_TARS  := $(patsubst %,third_party/shaderc/%.tar.gz,$(SHADERC_PARTS))
SHADERC_DIR   := $(O)/shaderc-$(SHADERC_VER)
SHADERC_CONF  := -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON \
                 -DSPIRV_SKIP_EXECUTABLES=ON -DSPIRV_SKIP_TESTS=ON -DSPIRV_WERROR=OFF -DSPIRV_TOOLS_BUILD_STATIC=ON \
                 -DENABLE_GLSLANG_BINARIES=OFF -DGLSLANG_TESTS=OFF
# (MAKEFLAGS=: cmake's own make runs on its own, not in this one's jobs)
CMAKE_BUILD   = cd $(1) && MAKEFLAGS= cmake -S src -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=$(CC) \
                    -DCMAKE_CXX_COMPILER=$(CXX) -DCMAKE_POSITION_INDEPENDENT_CODE=ON $(2) > configure.log 2>&1 \
                    || { tail -20 configure.log; exit 1; }; \
                MAKEFLAGS= cmake --build build --parallel $$(nproc) $(3) > build.log 2>&1 || { tail -30 build.log; exit 1; }
ifeq ($(SDL3),system)
SDL_DEPS :=
SDL_LIBS := -lSDL3
else
SDL_DEPS := $(SDL3_DIR)/lib/libSDL3.a
SDL_LIBS := $(SDL_DEPS) -pthread -lm
endif
ifeq ($(SHADERC),system)
SHADERC_DEPS :=
SHADERC_LIBS := -lshaderc_shared
else
SHADERC_DEPS := $(SHADERC_DIR)/lib/libshaderc_combined.a
SHADERC_LIBS := $(SHADERC_DEPS)
endif
# the libraries' headers, for everything compiled here (the stamps: built before anything includes them)
LIB_INC    := $(if $(SDL_DEPS),-I$(SDL3_DIR)/include -DMHGU_SDL_BUNDLED) $(if $(SHADERC_DEPS),-I$(SHADERC_DIR)/include)
LIB_STAMPS := $(if $(SDL_DEPS),$(SDL3_DIR)/.built) $(if $(SHADERC_DEPS),$(SHADERC_DIR)/.built)

ifeq ($(PLATFORM),windows)
# (its name has a space: escaped here for make, quoted in the recipes that use $@)
EXE      := $(B)/MHXX\ Recomp.exe
OSFLAGS  := -D_FILE_OFFSET_BITS=64 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_CRT_RAND_S -D_POSIX_THREAD_SAFE_FUNCTIONS
GENFLAGS += -D_FILE_OFFSET_BITS=64
# (the GCC runtime - libstdc++, libgcc, winpthreads - linked in: three DLLs fewer to ship, and their licenses ask no
# more than their notices then; build/licenses has those)
# Opus (voice chat, runtime/voice.c; pacman -S mingw-w64-ucrt-x86_64-opus): linked in. Without it the game builds with
# voice chat off (voice.c: __has_include).
OPUS_LIBS :=
ifneq ($(shell pkg-config --exists opus 2>/dev/null && echo y),)
OPUS_LIBS := -Wl,-Bstatic -lopus -Wl,-Bdynamic
endif
LDFLAGS  := -fuse-ld=lld -Wl,--stack,268435456 $(SDL_LIBS) $(AV_LIBS) $(OPUS_LIBS) -lvulkan-1 $(SHADERC_LIBS) -lwinmm -lversion -lole32 -lshell32 -luuid -lws2_32 \
            -lbcrypt -lwinhttp -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -lz -Wl,-Bdynamic \
            -Wl,--export-all-symbols -Wl,--out-implib,$(O)/mhgurecomp.dll.a
GAMELIB  := $(B)/mhgugame.dll
GAMELIB_LDFLAGS := -shared -fuse-ld=lld -static-libgcc $(O)/mhgurecomp.dll.a
# the game's icon (extras/icon/mhgurecomp.rc; the launcher's: tools/launcher/icon); llvm-windres comes with MSYS2's
# llvm-tools, which not every setup has: binutils' windres makes it too
WINDRES  ?= $(if $(shell command -v llvm-windres 2>/dev/null),llvm-windres,windres)
ICON_RES := $(O)/icon.res.o
else ifeq ($(PLATFORM),android)
include android/android.mk
else
EXE      := $(B)/mhgurecomp
OSFLAGS  :=
GENFLAGS += -fPIC
RT_SRC   += runtime/platform/linux_glibc.c $(if $(SDL_DEPS),runtime/platform/linux_sdl.c)
FFMPEG_CONF += --enable-pic
# (--exclude-libs: the static libraries linked in - SDL3, shaderc with glslang, FFmpeg - stay inside; only the runtime's
# own functions are exported, for the game code library. A Vulkan layer or overlay with its own glslang or SDL then
# doesn't bind to ours, as happened with ImGui: see IMGUIFLAGS.)
OPUS_LIBS := $(if $(shell pkg-config --exists opus 2>/dev/null && echo y),-lopus)  # (voice chat: libopus-dev)
LDFLAGS  := -fuse-ld=lld -rdynamic -Wl,--exclude-libs,ALL $(SDL_LIBS) $(AV_LIBS) $(OPUS_LIBS) -lvulkan $(SHADERC_LIBS) -lpthread -ldl -lm -lz
# The programs start with glibc GLIBC_MAX or later (Ubuntu 24.04, Linux Mint 22, Debian 13, SteamOS): calls to the
# functions newer glibc versions gave a new symbol version go to the old one (runtime/platform/linux_glibc.c), and the
# link checks that nothing newer is left.
GLIBC_MAX  := 2.39
GLIBC_WRAP := sqrtf acosf asinf atan2f log10f sinh cosh
GLIBC_WRAP_FLAGS := $(foreach f,$(GLIBC_WRAP),-Wl,--wrap=$(f))
LDFLAGS  += $(GLIBC_WRAP_FLAGS)
GAMELIB  := $(B)/mhgugame.so
GAMELIB_LDFLAGS := -shared -fuse-ld=lld
endif

# GAMELIB_ID: what the game code library is compiled against. A library with another id is refused at startup.
GAMELIB_SRCS := tools/gen.py tools/lifter.py tools/neon.py tools/nso.py tools/gamelib_entry.c \
                runtime/hle/hle_symbols.txt runtime/cpu.h runtime/vfp.h runtime/neon_rt.h runtime/gamelib.h
GAMELIB_ID := $(shell (cat $(GAMELIB_SRCS); echo '$(GENFLAGS)') | sha256sum | cut -c1-16)
# SHADER_ID: the shader translator, whose output cache/programs.bin keeps (runtime/nvn/vulkan/exec.c): the cache stays
# valid across builds until the translator changes. (Line endings ignored: the same sources hash the same everywhere.)
SHADER_SRCS := runtime/nvn/maxwell/translate.c runtime/nvn/maxwell/shader.h
SHADER_ID := $(shell cat $(SHADER_SRCS) | tr -d '\r' | sha256sum | cut -c1-16)
# VERSION: this build's release (git describe: 0.10.3 on a release's tag, 0.10.3-4-gabc1234 after it), in the log and
# the release's version.txt (tools/dist.py; the launcher's update compares it with GitHub's). make dist VERSION=0.10.4 for a
# release built before its tag is made.
# Retroid Pocket Duo fork (unofficial): the version shown says it is the fork (the original author asked for it, so
# players don't mistake its different behaviour for upstream's); multiplayer still matches the upstream release it is
# based on. Update UPSTREAM_VERSION when merging a new upstream release.
UPSTREAM_VERSION := 0.11.3
VERSION ?= $(UPSTREAM_VERSION)-duo.174

# The display build may carry a platform-only suffix; wire compatibility is explicit.
NET_VERSION ?= $(UPSTREAM_VERSION)

RT_OBJ   = $(patsubst runtime/%.c,$(O)/rt/%.o,$(RT_SRC)) $(RT_CXX) $(O)/rt/overlay.o $(O)/rt/settings_panel.o $(O)/rt/binding_view.o $(O)/rt/simbuilder.o $(IMGUI_OBJ) \
           $(O)/updater/sha256.o $(O)/updater/json.o $(if $(ANDROID),,$(O)/updater/http.o) $(ICON_RES) $(RNNOISE_OBJ)
# RNNoise 0.1.1 (third_party/rnnoise, BSD): voice chat's noise suppression (runtime/voice.c)
RNNOISE_SRC := $(addprefix third_party/rnnoise/src/,denoise.c rnn.c rnn_data.c pitch.c kiss_fft.c celt_lpc.c)
RNNOISE_OBJ := $(patsubst third_party/rnnoise/src/%.c,$(O)/rnnoise/%.o,$(RNNOISE_SRC))
# (updater/sha256.c: runtime/net/ldn.c hashes the matchmaking key with it)
# Dear ImGui with cimgui's C API (third_party/cimgui: Forge plugins' ImGui, runtime/forge_imgui.c, overlay.cpp)
IMGUI    := third_party/cimgui
IMGUI_SRC := $(IMGUI)/cimgui.cpp $(addprefix $(IMGUI)/imgui/,imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp imgui_demo.cpp)
IMGUI_SRC += $(if $(filter 1,$(NULL_GPU)),,$(IMGUI)/imgui/backends/imgui_impl_vulkan.cpp)
IMGUI_OBJ := $(patsubst $(IMGUI)/%.cpp,$(O)/imgui/%.o,$(IMGUI_SRC))
# (-fvisibility=hidden: without it the executable exports Dear ImGui's C++ symbols, and an overlay that links the
# system ImGui (MangoHud -> libimgui.so.1) binds its HUD's calls into ours: its 1.91 ImFontAtlas handed to our 1.92
# code crashes at swap-chain creation. Our own code and the Forge plugins' ImGui thunks bind inside the executable.)
# (debug info records the build folder unless told otherwise: -fdebug-compilation-dir keeps it out of the release)
NOPATH   := -fdebug-compilation-dir=.
IMGUIFLAGS := -O2 -g -DNDEBUG $(NOPATH) -fvisibility=hidden -DCIMGUI_NO_EXPORT -I$(IMGUI) -I$(IMGUI)/imgui $(LIB_INC)
# (vendored VulkanMemoryAllocator fallback: -I on a missing dir is ignored, so MSYS2 builds
# with the system vulkan-memory-allocator package are unaffected)
RTFLAGS  := -O2 -g -DNDEBUG $(NOPATH) -fno-strict-aliasing -Wall -Wno-unused-function -Iruntime -Ithird_party/vk_mem_alloc -I$(IMGUI) -Ithird_party/sgsr2/src $(OSFLAGS) $(LIB_INC)
RTFLAGS  += -DMHXX_RENDER_DEFAULT='"$(RENDER_DEFAULT)"'
$(O)/rt/updatecheck.o: RTFLAGS += -DMHXX_UPDATE_REPO='"$(UPDATE_REPO)"'
# (config.c is rebuilt when the device's default rendering resolution changes)
$(O)/render.id: FORCE
	@mkdir -p $(O); [ "$$(cat $@ 2>/dev/null)" = '$(RENDER_DEFAULT)' ] || echo '$(RENDER_DEFAULT)' > $@
$(O)/rt/config.o: $(O)/render.id
RTFLAGS  += -Ithird_party/rnnoise/include -DHAVE_RNNOISE
# FSR 3.1 temporal upscaler (runtime/nvn/vulkan/fsr.c): third_party/fsr-vulkan = AMD FidelityFX SDK 1.1.4's FSR 3.1.4
# upscaler and 1.1.4 frame interpolation + optical flow (host schedulers, Vulkan backend, their GLSL) + a portable C
# wrapper, all MIT. No AMD binaries: the shaders are compiled with shaderc from the embedded GLSL when first used
# (src/ffx_*shaderblobs.cpp), linked into the executable.
FSR      := third_party/fsr-vulkan
FFX      := $(FSR)/upstream/ffx-1.1.4/sdk
FSR_SRC  := $(FSR)/src/ffx_vk_portable.c $(FSR)/src/ffx_vk_fsr3_portable.cpp $(FSR)/src/ffx_fsr3_shaderblobs.cpp \
            $(FSR)/src/ffx_fsr3_glsl.c $(FSR)/src/ffx_fg_glsl.c $(FSR)/src/ffx_fi_shaderblobs.cpp \
            $(FSR)/src/ffx_of_shaderblobs.cpp \
            $(addprefix $(FFX)/src/,shared/ffx_assert.cpp shared/ffx_message.cpp shared/ffx_object_management.cpp \
              shared/ffx_breadcrumbs_list.cpp components/fsr3upscaler/ffx_fsr3upscaler.cpp backends/vk/ffx_vk.cpp \
              components/frameinterpolation/ffx_frameinterpolation.cpp components/opticalflow/ffx_opticalflow.cpp \
              backends/shared/ffx_shader_blobs.cpp)
FSR_OBJ  := $(patsubst $(FSR)/%,$(O)/fsr/%.o,$(FSR_SRC))
FSRFLAGS := -O2 -w $(NOPATH) -DFFX_VK_PORTABLE_HAS_FSR3_UPSCALER=1 -DFFX_FSR3UPSCALER=1 -DDISABLE_FFX_DEBUG_BREAK=1 \
             -DFFX_VK_PORTABLE_HAS_FSR3_FRAMEGEN=1 -DFFX_FI=1 -DFFX_OF=1 $(OSFLAGS) $(LIB_INC) \
            -I$(FSR)/include -I$(FFX)/include -I$(FFX)/src/shared -I$(FFX)/src/components -I$(FFX)/src/backends/shared \
            -I$(FFX)/src/backends/shared/blob_accessors
# the GLSL embedded by ffx_fsr3_glsl.c (assembler .incbin, paths relative to the directory make runs in)
FFX_GPU  := $(FFX)/include/FidelityFX/gpu
FFX_PASS := $(FFX)/src/backends/vk/shaders/fsr3upscaler
$(O)/fsr/src/ffx_fsr3_glsl.c.o: FSRFLAGS += -DFFX_GPU_DIR='"$(FFX_GPU)"' -DFFX_PASS_DIR='"$(FFX_PASS)"'
$(O)/fsr/src/ffx_fsr3_glsl.c.o: $(wildcard $(FFX_GPU)/*.h $(FFX_GPU)/*/*.h $(FFX_PASS)/*.glsl)
# the same for frame generation's (ffx_fg_glsl.c: frameinterpolation/ and opticalflow/)
FFX_SHADERS := $(FFX)/src/backends/vk/shaders
$(O)/fsr/src/ffx_fg_glsl.c.o: FSRFLAGS += -DFFX_GPU_DIR='"$(FFX_GPU)"' -DFFX_VK_SHADER_DIR='"$(FFX_SHADERS)"'
$(O)/fsr/src/ffx_fg_glsl.c.o: $(wildcard $(FFX_GPU)/*/*.h $(FFX_SHADERS)/*/*.glsl)
# the dispatcher includes the accessors' headers by the -DFFX_FI/-DFFX_OF flags, which make does not track: an object from
# before frame generation is rebuilt because those headers are new
$(O)/fsr/upstream/ffx-1.1.4/sdk/src/backends/shared/ffx_shader_blobs.cpp.o: $(wildcard $(FFX)/src/backends/shared/blob_accessors/*.h)
$(addprefix $(O)/fsr/src/,ffx_fsr3_shaderblobs.cpp.o ffx_fi_shaderblobs.cpp.o ffx_of_shaderblobs.cpp.o): $(FSR)/src/ffx_glsl_blob.hpp
RTFLAGS  += -I$(FSR)/include
# SGSR 2 (runtime/nvn/vulkan/sgsr2.c): Qualcomm's BSD-3-Clause 2-pass fragment GLSL, embedded with .incbin and compiled
# with shaderc at run time like the renderer's other shaders. No binaries are shipped.
SGSR2    := third_party/sgsr2
SGSR2_GLSL := $(SGSR2)/glsl
.DEFAULT_GOAL := all
# NULL_GPU=1: no renderer (runtime/nvn/backend_null.c: the game runs, nothing is drawn)
ifeq ($(NULL_GPU),1)
RTFLAGS  += -DMHGU_NULL_BACKEND
RT_SRC   := $(filter-out runtime/nvn/vulkan/%,$(RT_SRC))
RT_CXX   :=
else
RT_CXX   := $(O)/rt/nvn/vulkan/vma.o $(FSR_OBJ) $(O)/sgsr2/src/sgsr2_glsl.o
endif

all: $(EXE) $(if $(GEN_SRC),$(GAMELIB)) $(if $(filter windows,$(PLATFORM)),bundle) \
     $(if $(ANDROID),apk,data licenses pipelist launcher texextract)

# Host-only INI/settings regression test: no game dump or generated code required.
.PHONY: test-settings
test-settings: $(LIB_STAMPS)
	@mkdir -p $(O)/settings-test
	$(CC) $(RTFLAGS) tests/test_settings.c runtime/config.c runtime/config_store.c $(SDL_LIBS) -lm -o $(O)/settings-test/test-settings$(if $(filter windows,$(PLATFORM)),.exe)
	$(O)/settings-test/test-settings$(if $(filter windows,$(PLATFORM)),.exe) $(O)/settings-test/settings.ini

# Host-only test of the SGSR 2 uniform layout and motion conversion (no game dump or Vulkan headers).
.PHONY: test-sgsr2
test-sgsr2:
	@mkdir -p $(O)/settings-test
	$(CC) -std=c11 -O2 -Iruntime tests/test_sgsr2.c -lm -o $(O)/settings-test/test-sgsr2$(if $(filter windows,$(PLATFORM)),.exe)
	$(O)/settings-test/test-sgsr2$(if $(filter windows,$(PLATFORM)),.exe)

# Engine modules (docs/ENGINE-MODULES.md). example-engine-module builds the example into the folder layout engine_modules/
# expects; test-engine-modules builds the loader (runtime/engine_module.c) into a host program and checks it against test
# modules - one that loads, and the ways one can fail - without the game files.
ENGMOD_EXT  := $(if $(filter windows,$(PLATFORM)),dll,so)
ENGMOD_CC   := $(CC) -O2 -Wall -fPIC -shared -fuse-ld=lld
ENGMOD_TEST := $(O)/engine-module-test
ENGMOD_SRC  := extras/example-engine-module/example_engine_module.c
.PHONY: example-engine-module test-engine-modules
example-engine-module:
	@mkdir -p $(ENGMOD_TEST)/engine_modules/example
	$(ENGMOD_CC) $(ENGMOD_SRC) -o $(ENGMOD_TEST)/engine_modules/example/example.$(ENGMOD_EXT)
	@echo "built $(ENGMOD_TEST)/engine_modules/example: copy the folder to engine_modules/ and add the line 'example' to engine_modules/enabled.txt"

test-engine-modules: $(LIB_STAMPS)
	@rm -rf $(ENGMOD_TEST)/t && mkdir -p $(ENGMOD_TEST)/t/good $(ENGMOD_TEST)/t/hidden $(ENGMOD_TEST)/t/badapi $(ENGMOD_TEST)/t/noapi $(ENGMOD_TEST)/t/declines $(ENGMOD_TEST)/t/notamodule
	$(ENGMOD_CC) $(ENGMOD_SRC) -o $(ENGMOD_TEST)/t/good/good.$(ENGMOD_EXT)
	cp $(ENGMOD_TEST)/t/good/good.$(ENGMOD_EXT) $(ENGMOD_TEST)/t/hidden/hidden.$(ENGMOD_EXT)
	$(ENGMOD_CC) -DEXAMPLE_API=99 $(ENGMOD_SRC) -o $(ENGMOD_TEST)/t/badapi/badapi.$(ENGMOD_EXT)
	$(ENGMOD_CC) -DEXAMPLE_NO_API $(ENGMOD_SRC) -o $(ENGMOD_TEST)/t/noapi/noapi.$(ENGMOD_EXT)
	$(ENGMOD_CC) -DEXAMPLE_DECLINE $(ENGMOD_SRC) -o $(ENGMOD_TEST)/t/declines/declines.$(ENGMOD_EXT)
	printf 'int unrelated;\n' > $(ENGMOD_TEST)/t/notamodule.c
	$(ENGMOD_CC) $(ENGMOD_TEST)/t/notamodule.c -o $(ENGMOD_TEST)/t/notamodule/notamodule.$(ENGMOD_EXT)
	printf '\357\273\277good\n# the loader test\n  badapi  \nnoapi\ndeclines\nnotamodule\nnosuch\n../evil\ngood\n' > $(ENGMOD_TEST)/t/enabled.txt
	$(CC) $(RTFLAGS) tests/test_engine_module.c runtime/engine_module.c runtime/config.c runtime/config_store.c $(SDL_LIBS) -lm -o $(ENGMOD_TEST)/test-engine-module$(if $(filter windows,$(PLATFORM)),.exe)
	MHGU_ENGINE_MODULES_DIR=$(ENGMOD_TEST)/t $(ENGMOD_TEST)/test-engine-module$(if $(filter windows,$(PLATFORM)),.exe) > $(ENGMOD_TEST)/t/out.txt 2>&1 || { cat $(ENGMOD_TEST)/t/out.txt; exit 1; }
	@cat $(ENGMOD_TEST)/t/out.txt
	@for want in 'good: starting' 'good: loaded (Example' '\[example\] port test-version' 'badapi: built for engine module API 99' \
	             'noapi: no mhgu_engine_module_api' 'declines: the module declined' 'notamodule: no mhgu_engine_module_api' \
	             'nosuch: no such folder' '"../evil" is not a folder name' 'engine modules loaded .*: Example' '\[example\] shutdown'; do \
	    grep -q "$$want" $(ENGMOD_TEST)/t/out.txt || { echo "missing in the log: $$want"; exit 1; }; done
	@! grep -q 'hidden' $(ENGMOD_TEST)/t/out.txt || { echo "a module enabled.txt does not list was loaded"; exit 1; }
	@! grep -Eq 'folder .*/(badapi|noapi)' $(ENGMOD_TEST)/t/out.txt || { echo "the entry of a refused module was called"; exit 1; }
	@test "$$(grep -c 'good: loaded' $(ENGMOD_TEST)/t/out.txt)" = 1 || { echo "good loaded twice"; exit 1; }
	@echo "test-engine-modules: OK"

# Host-only test of the cheats folder being read again: no game dump or generated code required.
.PHONY: test-cheats
test-cheats: $(LIB_STAMPS)
	@mkdir -p $(O)/settings-test
	$(CC) $(RTFLAGS) tests/test_cheats.c runtime/cheats.c -lpthread -o $(O)/settings-test/test-cheats$(if $(filter windows,$(PLATFORM)),.exe)
	cd $(O)/settings-test && ./test-cheats$(if $(filter windows,$(PLATFORM)),.exe)

$(O)/gen/%.o: $(GEN)/%.c runtime/cpu.h runtime/vfp.h runtime/neon_rt.h $(O)/genflags.id
	@mkdir -p $(dir $@)
	@$(CC) $(GENFLAGS) -c $< -o $@


# the id as a file, rewritten only when it changes: both sides of the library interface rebuild together
# (the game code is rebuilt when its flags change: GENOPT, DEVICE)
$(O)/genflags.id: FORCE
	@mkdir -p $(O); [ "$$(cat $@ 2>/dev/null)" = '$(GENFLAGS)' ] || echo '$(GENFLAGS)' > $@
$(O)/gamelib.id: FORCE
	@mkdir -p $(O); [ "$$(cat $@ 2>/dev/null)" = '$(GAMELIB_ID)' ] || echo '$(GAMELIB_ID)' > $@

$(O)/gen/tools/gamelib_entry.o: tools/gamelib_entry.c $(O)/gamelib.id
	@mkdir -p $(dir $@)
	$(CC) $(GENFLAGS) -DGAMELIB_ID='"$(GAMELIB_ID)"' -c $< -o $@
$(O)/rt/gamelib.o: $(O)/gamelib.id
$(O)/rt/gamelib.o: RTFLAGS += -DGAMELIB_ID='"$(GAMELIB_ID)"'
$(O)/shader.id: FORCE
	@mkdir -p $(O); [ "$$(cat $@ 2>/dev/null)" = '$(SHADER_ID)' ] || echo '$(SHADER_ID)' > $@
$(O)/rt/nvn/vulkan/exec.o: $(O)/shader.id
$(O)/rt/nvn/vulkan/exec.o: RTFLAGS += -DSHADER_ID='"$(SHADER_ID)"'
$(O)/version.id: FORCE
	@mkdir -p $(O); [ "$$(cat $@ 2>/dev/null)" = '$(VERSION)|$(NET_VERSION)' ] || echo '$(VERSION)|$(NET_VERSION)' > $@
$(O)/rt/ui.o: extras/icon/mhgurecomp-128.png
# (the font the Korean patch's Hangul is drawn again from, built in: .incbin, the path relative to the repository)
$(O)/rt/nvn/vulkan/hangulfont.o: third_party/paperlogy/Paperlogy-5Medium.ttf runtime/nvn/vulkan/hangulfont_ks.h
# (MHGU's fingerprints for GU data mods, built in: tools/gumanifest)
$(O)/rt/gumods.o: extras/gu140.idx
$(O)/rt/main.o: $(O)/version.id
$(O)/rt/main.o: RTFLAGS += -DMHGU_VERSION='"$(VERSION)"' -DMHGU_NET_VERSION='"$(NET_VERSION)"'

$(O)/rt/interp_patches.inc: tools/interp_patches.py tools/gen.py tools/lifter.py tools/neon.py
	@mkdir -p $(dir $@)
	$(PY) -B tools/interp_patches.py > $@.tmp && mv $@.tmp $@
$(O)/rt/interp.o: $(O)/rt/interp_patches.inc
$(O)/rt/interp.o: RTFLAGS += -I$(O)/rt -DMHXX_INTERP_PATCHES

$(O)/rt/net/ldn.o: runtime/net/duo_lobby.inc

$(O)/rt/%.o: runtime/%.c $(RT_HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(RTFLAGS) -c $< -o $@

$(O)/rt/forge_imgui.o: runtime/forge_imgui_thunks.inc $(IMGUI)/cimgui.h
$(O)/rt/forge_imgui.o: RTFLAGS += -DCIMGUI_NO_EXPORT -Wno-unused-variable

$(O)/rt/overlay.o: runtime/overlay.cpp runtime/overlay.h runtime/forge.h $(IMGUI)/imgui/imconfig.h $(IMGUI)/imgui/imstb_truetype.h
	@mkdir -p $(dir $@)
	$(CXX) $(IMGUIFLAGS) $(if $(filter 1,$(NULL_GPU)),-DMHGU_NULL_BACKEND) -Wall -Iruntime -c $< -o $@

$(O)/rt/binding_view.o: runtime/binding_view.cpp runtime/binding_view.h runtime/config.h runtime/keymap.h
	@mkdir -p $(dir $@)
	$(CXX) $(IMGUIFLAGS) -Wall -Iruntime -c $< -o $@

$(O)/rt/settings_panel.o: runtime/settings_panel.cpp runtime/net/hub_friends.h runtime/binding_view.h runtime/settings_panel.h runtime/modorder.h runtime/config.h runtime/settings_locale.h runtime/settings_icons.h runtime/app_actions.h runtime/overlay.h runtime/net/net.h runtime/simbuilder.h runtime/services/saveedit.h
	@mkdir -p $(dir $@)
	$(CXX) $(IMGUIFLAGS) -Wall -Iruntime -c $< -o $@

# the settings menu's build simulator (the gear data from the lower screen's dex, the save's box)
$(O)/rt/simbuilder.o: runtime/simbuilder.cpp runtime/simbuilder.h runtime/services/saveedit.h
	@mkdir -p $(dir $@)
	$(CXX) $(IMGUIFLAGS) -Wall -Iruntime -c $< -o $@

$(O)/rnnoise/%.o: third_party/rnnoise/src/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -w $(NOPATH) -Ithird_party/rnnoise/include -c $< -o $@

$(O)/imgui/%.o: $(IMGUI)/%.cpp $(IMGUI)/imgui/imconfig.h $(IMGUI)/imgui/imstb_truetype.h
	@mkdir -p $(dir $@)
	$(CXX) $(IMGUIFLAGS) -w -c $< -o $@

ifeq ($(ANDROID),android)
ifeq ($(ABI),arm64-v8a)
VK_DISPATCH := -DMHXX_CUSTOM_VULKAN -Ithird_party/volk -include third_party/volk/volk.h
RTFLAGS += $(VK_DISPATCH)
IMGUIFLAGS += $(VK_DISPATCH) -DIMGUI_IMPL_VULKAN_USE_VOLK
FSRFLAGS += $(VK_DISPATCH)
RT_OBJ += $(O)/volk.o
$(O)/volk.o: third_party/volk/volk.c third_party/volk/volk.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -Ithird_party/volk -c $< -o $@
endif
endif
$(RT_OBJ): $(if $(VK_DISPATCH),third_party/volk/volk.h)
$(O)/rt/nvn/vulkan/vma.o: runtime/nvn/vulkan/vma.cpp
	@mkdir -p $(dir $@)
	$(CXX) -O2 -w $(NOPATH) $(VK_DISPATCH) -Ithird_party/vk_mem_alloc -c $< -o $@

# The SGSR 2 GLSL is data: .incbin paths are relative to where make runs, as with FSR's shaders above.
$(O)/sgsr2/src/sgsr2_glsl.o: $(SGSR2)/src/sgsr2_glsl.c $(wildcard $(SGSR2_GLSL)/*.fs) third_party/sgsr2/src/sgsr2_glsl.h
	@mkdir -p $(dir $@)
	$(CC) -std=c11 -DSGSR2_GLSL_DIR='"$(SGSR2_GLSL)"' -c $< -o $@

$(O)/fsr/%.c.o: $(FSR)/%.c
	@mkdir -p $(dir $@)
	$(CC) -std=c11 $(FSRFLAGS) -c $< -o $@

$(O)/fsr/%.cpp.o: $(FSR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 $(FSRFLAGS) -include $(FSR)/src/$(if $(filter windows,$(PLATFORM)),ffx_mingw_portability.hpp,ffx_1_1_4_portability.hpp) -c $< -o $@

$(EXE): $(RT_OBJ) $(AV_DEPS)
	@mkdir -p "$(dir $@)"
	$(CXX) -o "$@" $^ $(LDFLAGS)
	$(GLIBC_CHECK)

# The update's pieces (updater/: HTTPS, SHA-256, archives, the release's JSON) are the launcher's
# (tools/launcher/update.cpp; MHGU Recomp's separate updater program is gone); the game uses updater/sha256.c.
$(O)/updater/%.o: updater/%.c updater/updater.h $(O)/version.id
	@mkdir -p $(dir $@)
	$(CC) -O2 -g $(NOPATH) -Wall $(OSFLAGS) $(LIB_INC) -DMHGU_VERSION='"$(VERSION)"' -c $< -o $@
# (SDL3 / shaderc: their headers before anything is compiled, their archives in LDFLAGS)
$(RT_OBJ): $(LIB_STAMPS)
$(ICON_RES): extras/icon/mhgurecomp.rc extras/icon/mhgurecomp.ico
	@mkdir -p $(dir $@)
	$(WINDRES) -I extras/icon -O coff -o $@ $<

# (Linux: a program starts with glibc GLIBC_MAX and libstdc++ GLIBCXX_MAX or later, see LDFLAGS; this checks the one
# just linked. GLIBCXX_MAX: GCC 13's, the oldest of those distributions.)
GLIBCXX_MAX := 3.4.32
ifeq ($(PLATFORM),linux)
define GLIBC_CHECK
@new=$$(objdump -T $@ | awk -v max=$(GLIBC_MAX) -v cxx=$(GLIBCXX_MAX) ' \
	  match($$0, /GLIBC_[0-9.]+/) { split(substr($$0, RSTART + 6, RLENGTH - 6), v, "."); split(max, m, "."); \
	    if (v[1] * 1000 + v[2] > m[1] * 1000 + m[2]) print "  " $$NF " (glibc " v[1] "." v[2] ")" } \
	  match($$0, /GLIBCXX_[0-9.]+/) { split(substr($$0, RSTART + 8, RLENGTH - 8), v, "."); split(cxx, m, "."); \
	    if (v[3] > m[3]) print "  " $$NF " (libstdc++ GLIBCXX_" v[1] "." v[2] "." v[3] ")" }'); \
	if [ -n "$$new" ]; then printf '%s needs a newer glibc / libstdc++ than $(GLIBC_MAX) / $(GLIBCXX_MAX) for:\n%s\n%s\n' \
	  $@ "$$new" "(glibc: add them to GLIBC_WRAP and runtime/platform/linux_glibc.c)"; rm -f $@; exit 1; fi
endef
endif

# the bundled libraries' sources (see FFMPEG, SDL3 and SHADERC above): downloaded once, checked against their SHA-256
# FETCH(file, url, sha256)
define FETCH
$(1):
	@mkdir -p $$(dir $$@)
	curl -fL --retry 3 -o $$@.part $(2)
	echo "$(3)  $$@.part" | sha256sum -c -
	mv -f $$@.part $$@
endef
$(eval $(call FETCH,$(FFMPEG_TAR),https://ffmpeg.org/releases/ffmpeg-$(FFMPEG_VER).tar.xz,$(FFMPEG_SHA256)))
$(eval $(call FETCH,$(SDL3_TAR),https://github.com/libsdl-org/SDL/releases/download/release-$(SDL3_VER)/SDL3-$(SDL3_VER).tar.gz,$(SDL3_SHA256)))
$(eval $(call FETCH,third_party/shaderc/shaderc-$(SHADERC_VER).tar.gz,https://github.com/google/shaderc/archive/refs/tags/v$(SHADERC_VER).tar.gz,f06ce5bcca94e5df7f34e115743597d0ad2e13c5fe9213c67dc8c76031241947))
$(eval $(call FETCH,third_party/shaderc/glslang-$(GLSLANG_VER).tar.gz,https://github.com/KhronosGroup/glslang/archive/refs/tags/$(GLSLANG_VER).tar.gz,9c09b901149c729df745057dafa815278aaa101b84d2b6e14f16a42de52f97f2))
$(eval $(call FETCH,third_party/shaderc/SPIRV-Tools-$(SPIRV_VER).tar.gz,https://github.com/KhronosGroup/SPIRV-Tools/archive/refs/tags/vulkan-sdk-$(SPIRV_VER).tar.gz,e6c83a215538fbfd265ccf398d3877985055df1273dbed73912bd05307664688))
$(eval $(call FETCH,third_party/shaderc/SPIRV-Headers-$(SPIRV_VER).tar.gz,https://github.com/KhronosGroup/SPIRV-Headers/archive/refs/tags/vulkan-sdk-$(SPIRV_VER).tar.gz,5b3a0d099f5c7649e29c0938476c462e71d66ad89a0bde42fa1ba3eb476956c9))

# the bundled FFmpeg: configure, build into $(FFMPEG_DIR)
$(FFMPEG_DIR)/.built: $(FFMPEG_TAR)
	rm -rf $(FFMPEG_DIR) && mkdir -p $(FFMPEG_DIR)/src
	tar -xJf $< -C $(FFMPEG_DIR)/src --strip-components=1
	cd $(FFMPEG_DIR)/src && CFLAGS= CXXFLAGS= CPPFLAGS= LDFLAGS= ./configure --prefix="$(abspath $(FFMPEG_DIR))" --cc=$(FFMPEG_CC) $(FFMPEG_CONF) > ../configure.log \
	    || { tail -20 ../configure.log; exit 1; }
	$(MAKE) -C $(FFMPEG_DIR)/src install > $(FFMPEG_DIR)/build.log || { tail -30 $(FFMPEG_DIR)/build.log; exit 1; }
	touch $@
	@echo "ffmpeg: FFmpeg $(FFMPEG_VER) (H.264 + AAC in MP4) built in $(FFMPEG_DIR)"

$(FFMPEG_LIBS): $(FFMPEG_DIR)/.built ;

# the bundled SDL3: configure (checking that it found SDL3_NEED), build, install into $(SDL3_DIR)
$(SDL3_DIR)/.built: $(SDL3_TAR) $(SDL3_PATCHES)
	rm -rf $(SDL3_DIR) && mkdir -p $(SDL3_DIR)/src
	tar -xzf $< -C $(SDL3_DIR)/src --strip-components=1
	@for p in $(SDL3_PATCHES); do patch -d $(SDL3_DIR)/src -p1 < $$p || exit 1; done
	$(call CMAKE_BUILD,$(SDL3_DIR),-DCMAKE_INSTALL_PREFIX="$(abspath $(SDL3_DIR))" $(SDL3_CONF),--target install)
	@cd $(SDL3_DIR) && for n in $(SDL3_NEED); do grep -Eq "^-- +SDL_$${n} +\(Wanted: ON\): ON$$" configure.log || \
	    { echo "sdl3: SDL $(SDL3_VER) was configured without SDL_$$n: install its development files (README.md, Linux)"; exit 1; }; done
	touch $@
	@echo "sdl3: SDL $(SDL3_VER) built in $(SDL3_DIR)"

$(SDL3_DIR)/lib/libSDL3.a: $(SDL3_DIR)/.built ;

# the bundled shaderc: its release with glslang, SPIRV-Tools and SPIRV-Headers in its third_party/, built as one static
# library (shaderc_combined) into $(SHADERC_DIR)/lib, its header into $(SHADERC_DIR)/include
$(SHADERC_DIR)/.built: $(SHADERC_TARS)
	rm -rf $(SHADERC_DIR) && mkdir -p $(SHADERC_DIR)/src/third_party/glslang $(SHADERC_DIR)/src/third_party/spirv-tools \
	    $(SHADERC_DIR)/src/third_party/spirv-headers $(SHADERC_DIR)/lib $(SHADERC_DIR)/include
	tar -xzf $(word 1,$^) -C $(SHADERC_DIR)/src --strip-components=1
	tar -xzf $(word 2,$^) -C $(SHADERC_DIR)/src/third_party/glslang --strip-components=1
	tar -xzf $(word 3,$^) -C $(SHADERC_DIR)/src/third_party/spirv-tools --strip-components=1
	tar -xzf $(word 4,$^) -C $(SHADERC_DIR)/src/third_party/spirv-headers --strip-components=1
	$(call CMAKE_BUILD,$(SHADERC_DIR),$(SHADERC_CONF),--target shaderc_combined)
	cp $(SHADERC_DIR)/build/libshaderc/libshaderc_combined.a $(SHADERC_DIR)/lib/
	cp -r $(SHADERC_DIR)/src/libshaderc/include/shaderc $(SHADERC_DIR)/include/
	touch $@
	@echo "shaderc: shaderc $(SHADERC_VER) (glslang $(GLSLANG_VER), SPIRV-Tools $(SPIRV_VER)) built in $(SHADERC_DIR)"

$(SHADERC_DIR)/lib/libshaderc_combined.a: $(SHADERC_DIR)/.built ;

ifneq ($(FFMPEG),system)
$(O)/rt/hle/movie.o: $(FFMPEG_DIR)/.built
$(O)/rt/hle/movie.o: RTFLAGS += -I$(FFMPEG_DIR)/include
endif

# The licenses a copy of the game folder must carry, in $(B)/licenses: this program's own (LICENSE) and its
# THIRD_PARTY_NOTICES (code compiled in: LAS Recomp, Dear ImGui, cimgui, VulkanMemoryAllocator), FFmpeg's LGPL (in the
# executable), on Linux SDL3's and shaderc's (in the programs), and on Windows those of the MSYS2 packages behind the DLLs bundled and the libraries linked in
# (bundle: tools/bundle_dlls.py, which lists them all with their versions and sources in licenses/README.txt).
# The pipelines recorded in the common areas (extras/pipelines.list: the game's shader code hashes and render state,
# nothing of the game itself), built in the background on a first run: runtime/nvn/vulkan/exec.c "pipeline list"
# MHXX: none recorded yet (MHGU's list named GU's shaders): record one with MHGU_PIPELIST_EXPORT=<file> while playing
# the common areas and put it at extras/pipelines.list; without it the build and the release simply have none.
PIPELIST := $(wildcard extras/pipelines.list)
pipelist: $(if $(PIPELIST),$(B)/pipelines.list)
$(B)/pipelines.list: extras/pipelines.list
	@mkdir -p $(dir $@)
	cp $< $@

LICENSE_TXT = $(B)/licenses/LICENSE.txt $(B)/licenses/THIRD_PARTY_NOTICES.txt $(if $(AV_DEPS),$(B)/licenses/FFmpeg.txt) \
              $(if $(SDL_DEPS),$(B)/licenses/SDL3.txt) $(if $(SHADERC_DEPS),$(B)/licenses/shaderc.txt) \
              $(if $(filter 1,$(NULL_GPU)),,$(B)/licenses/Paperlogy.txt) $(if $(ANDROID),$(B)/licenses/Opus.txt $(B)/licenses/AndroidVulkan.txt $(B)/licenses/MHGUFieldData.txt)
licenses: $(LICENSE_TXT)
$(B)/licenses/%.txt: %
	@mkdir -p $(dir $@)
	cp $< $@
$(B)/licenses/Paperlogy.txt: third_party/paperlogy/OFL.txt
	@mkdir -p $(dir $@)
	@{ echo "This program contains the font Paperlogy 5 Medium 1.001 (Copyright 2024 The PAPERLOGY Authors, PT& / Lee Juim,"; \
	   echo "https://freesentation.blog/paperlogy, https://github.com/Freesentation/paperlogy), unmodified, built in: the"; \
	   echo "Korean patch's Hangul is drawn from it (runtime/nvn/vulkan/hangulfont.c). It is under the SIL Open Font License 1.1 (below)."; \
	   echo; cat $<; } > $@
$(B)/licenses/FFmpeg.txt: $(FFMPEG_DIR)/.built
	@mkdir -p $(dir $@)
	@{ echo "This program contains FFmpeg $(FFMPEG_VER) (libavformat, libavcodec, libavutil), linked statically, under the"; \
	   echo "GNU Lesser General Public License 2.1 or later (below). Its source code is the release at"; \
	   echo "https://ffmpeg.org/releases/ffmpeg-$(FFMPEG_VER).tar.xz, built with the options in this program's Makefile (FFMPEG_CONF);"; \
	   echo "the program's own source is at https://github.com/morerokk/MHGURecomp, to rebuild it with a changed FFmpeg."; \
	   echo; cat $(FFMPEG_DIR)/src/COPYING.LGPLv2.1; } > $@

$(B)/licenses/SDL3.txt: $(SDL3_DIR)/.built
	@mkdir -p $(dir $@)
	@{ echo "This program contains SDL $(SDL3_VER), $(if $(ANDROID),as libSDL3.so,linked statically), under the zlib license (below). Its source code is"; \
	   echo "https://github.com/libsdl-org/SDL/releases/download/release-$(SDL3_VER)/SDL3-$(SDL3_VER).tar.gz."; \
	   echo; cat $(SDL3_DIR)/src/LICENSE.txt; } > $@
$(B)/licenses/shaderc.txt: $(SHADERC_DIR)/.built
	@mkdir -p $(dir $@)
	@{ echo "This program contains shaderc $(SHADERC_VER) with glslang $(GLSLANG_VER), SPIRV-Tools $(SPIRV_VER) and SPIRV-Headers"; \
	   echo "$(SPIRV_VER), linked statically, under their licenses (below: shaderc's and SPIRV-Tools' Apache License 2.0,"; \
	   echo "glslang's and SPIRV-Headers' own). Their source code is these releases on GitHub: google/shaderc,"; \
	   echo "KhronosGroup/glslang, KhronosGroup/SPIRV-Tools and KhronosGroup/SPIRV-Headers."; \
	   for f in LICENSE third_party/glslang/LICENSE.txt third_party/spirv-tools/LICENSE third_party/spirv-headers/LICENSE; do \
	     echo; echo "==== $$f"; echo; cat $(SHADERC_DIR)/src/$$f; done; } > $@

$(GAMELIB): $(GEN_OBJ) | $(EXE)
	@mkdir -p $(O)
	$(CC) $(GAMELIB_LDFLAGS) -o $(O)/gamelib.tmp $^
	mv -f $(O)/gamelib.tmp $@

PY := $(firstword $(wildcard tools/venv/Scripts/python.exe) $(wildcard tools/venv/bin/python) python3)

# The build folder is the game folder: mhgurecomp.exe starts from it on its own (runtime/main.c), with
# - bundle (Windows): the MSYS2 DLLs it needs beside it (tools/bundle_dlls.py; not the GPU driver's vulkan-1.dll)
# - data: the game files from $(GAME) in $(B)/data/exefs and $(B)/data/romfs, once (hard links where the file system
#   allows them - no second copy on disk, and deleting them leaves $(GAME) alone - else copies).
# Nothing else: a player copies it as a whole into their game folder (or over it: their settings, caches, mods/ and
# log.txt are written only when the game runs). run-game.bat runs it with those in run/ (MHGU_HOME), not here.
# (--with: MSYS2 packages linked into the executable or into a bundled DLL, whose licenses go along too: the static
# GCC runtime, VulkanMemoryAllocator, and glslang / SPIRV-Tools inside shaderc's DLL)
LICENSE_PKGS := libstdc++ libgcc libwinpthread vulkan-memory-allocator glslang spirv-tools zlib $(if $(OPUS_LIBS),opus)
bundle: $(EXE) $(if $(GEN_SRC),$(GAMELIB))
	@$(PY) tools/bundle_dlls.py "$$(cygpath -m "$$(dirname "$$(command -v $(CC))")")" $(B) $(EXE) $(if $(GEN_SRC),$(GAMELIB)) \
	    --licenses $(B)/licenses --with $(LICENSE_PKGS)

data: $(B)/data/.complete
$(B)/data/.complete:
	@if [ ! -f "$(GAME)/exefs/main" ] || [ ! -d "$(GAME)/romfs" ]; then \
	    echo "data: no game files in $(GAME) (make GAME=<folder with exefs/ and romfs/>): $(B)/data left empty"; \
	else \
	    mkdir -p $(B)/data && for d in exefs romfs; do \
	        rm -rf "$(B)/data/$$d.tmp"; \
	        cp -rl "$(GAME)/$$d" "$(B)/data/$$d.tmp" 2>/dev/null || { rm -rf "$(B)/data/$$d.tmp"; \
	            echo "data: no hard links here, copying $$d"; cp -r "$(GAME)/$$d" "$(B)/data/$$d.tmp"; } || exit 1; \
	        rm -rf "$(B)/data/$$d" && mv "$(B)/data/$$d.tmp" "$(B)/data/$$d" || exit 1; \
	    done && touch $@ && echo "data: game files in $(B)/data"; \
	fi

gen:
	cd tools && ../$(PY) gen.py sdk ../$(GAME)/exefs/sdk 0x02400000 ../$(GEN)/sdk --hle ../runtime/hle/hle_symbols.txt
	cd tools && ../$(PY) gen.py main ../$(GAME)/exefs/main 0x00200000 ../$(GEN)/main

# differential test of the recompiler against Unicorn (tools/test_lift.py)
test-lift:
	cd tools && ../$(PY) test_lift.py ../$(GAME)/exefs/main 0x00200000 --tests 6000
	cd tools && ../$(PY) test_lift.py ../$(GAME)/exefs/sdk 0x02400000 --tests 6000

runtime-objs: $(RT_OBJ)

clean:  # (keeps $(B)/data, and the settings, caches and saves wherever the game ran)
	rm -rf $(O) $(B)/*.dll $(B)/*.so $(EXE) $(B)/mhxx-launcher$(if $(filter windows,$(PLATFORM)),.exe) $(TEXEXTRACT) $(B)/vkprobe.exe

# make dist VERSION=0.10.4: the release archive of the build folder, for GitHub (tools/dist.py): in $(DIST)/,
# Windows-MHGURecomp.<version>.zip or Linux-MHGURecomp.<version>.tar.gz (permissions kept), holding the programs,
# the game code, the DLLs, licenses/, BONUS (the donor save for bonus/system, when given) and the empty folders the
# player fills; never the game files, mods, settings or caches of $(B). It prints each archive's size and SHA-256.
# On Windows, with the Android SDK installed (android/android.mk), it then makes the Android one too (android/apk.mk):
# Android-MHGURecomp.<version>.apk, arm64 only, signed with the release key. ANDROID_DIST= leaves it out.
DIST  ?= dist
BONUS ?= $(wildcard $(B)/bonus/system)
ANDROID_DIST ?= $(if $(filter windows,$(PLATFORM)),$(wildcard $(if $(ANDROID_HOME),$(shell cygpath -u '$(ANDROID_HOME)'),/c/Android/Sdk)/ndk/*))
CHECK_VERSION = @echo '$(VERSION)' | grep -Eq '^[0-9]+(\.[0-9]+)*$$' || \
	{ echo "dist: '$(VERSION)' is not a release version: make dist VERSION=<the release's tag, e.g. 0.10.4>"; exit 1; }
ifndef ANDROID
dist: all
	$(CHECK_VERSION)
	$(PY) tools/dist.py $(B) $(DIST) $(PLATFORM) $(VERSION) $(if $(BONUS),--bonus "$(BONUS)")
	$(if $(ANDROID_DIST),$(MAKE) PLATFORM=android ABI=arm64-v8a dist $(if $(BONUS),BONUS="$(abspath $(BONUS))"),@echo "dist: no Android SDK: no APK")
endif

# mhxx-texextract: every texture in the game files as PNG, named as [Graphics] TextureDump names them
# (tools/texextract/texextract.c): make texextract, then
#   build/mhxx-texextract <romfs folder> <output folder> [<mod romfs folder> ...]
comma := ,
TEXEXTRACT := $(B)/mhxx-texextract$(if $(filter windows,$(PLATFORM)),.exe)
TEXEXTRACT_SRC := tools/texextract/texextract.c runtime/nvn/tegra.c runtime/nvn/formats.c runtime/nvn/bcn.c runtime/nvn/astc.c
.PHONY: texextract
texextract: $(TEXEXTRACT)
$(TEXEXTRACT): $(TEXEXTRACT_SRC) runtime/nvn/tegra.h runtime/nvn/bcn.h runtime/nvn/astc.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -pthread -o $@ $(TEXEXTRACT_SRC) $(if $(filter windows,$(PLATFORM)),-fuse-ld=lld -static-libgcc -Wl$(comma)-Bstatic -lz -lwinpthread -Wl$(comma)-Bdynamic,-lz)

# mhxx-gumanifest: MHGU 1.4.0's fingerprints for GU data mods (runtime/gumods.c), from your own MHGU game files:
#   make gumanifest, then build/mhxx-gumanifest <MHGU romfs folder>   (writes extras/gu140.idx; numbers only)
GUMANIFEST := $(B)/mhxx-gumanifest$(if $(filter windows,$(PLATFORM)),.exe)
GUMANIFEST_SRC := tools/gumanifest/gumanifest.c runtime/nvn/textex.c runtime/nvn/tegra.c runtime/nvn/formats.c runtime/nvn/bcn.c runtime/nvn/astc.c
.PHONY: gumanifest
gumanifest: $(GUMANIFEST)
$(GUMANIFEST): $(GUMANIFEST_SRC) runtime/nvn/textex.h runtime/nvn/tegra.h runtime/nvn/bcn.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -o $@ $(GUMANIFEST_SRC) $(if $(filter windows,$(PLATFORM)),-fuse-ld=lld -static-libgcc -Wl$(comma)-Bstatic -lz -Wl$(comma)-Bdynamic,-lz)

# mhxx-launcher: the launcher (tools/launcher: settings before the game, game file setup, high-resolution textures,
# the update), built by its own script (incremental; its objects in $(O)/launcher)
.PHONY: launcher
launcher: $(LIB_STAMPS)
	B=$(B) O=$(O) sh tools/launcher/build.sh

.PHONY: all gen test-lift runtime-objs clean bundle data licenses pipelist dist FORCE

ifeq ($(PLATFORM),android)
include android/apk.mk
endif

# Exercise real ImGui navigation without a game dump or graphics device.
.PHONY: test-settings-panel
.PHONY: preview-bindings
preview-bindings: $(O)/imgui/imgui/imgui.o $(O)/imgui/imgui/imgui_draw.o $(O)/imgui/imgui/imgui_tables.o $(O)/imgui/imgui/imgui_widgets.o $(LIB_STAMPS)
	@mkdir -p $(O)/binding-preview
	$(CXX) $(IMGUIFLAGS) -Wall -Iruntime tests/preview_bindings.cpp runtime/binding_view.cpp $(filter %.o,$^) $(SDL_LIBS) -lz -o $(O)/binding-preview/preview-bindings$(if $(filter windows,$(PLATFORM)),.exe)
	$(O)/binding-preview/preview-bindings $(O)/binding-preview $(ONLY)

test-settings-panel: $(O)/rt/settings_panel.o $(O)/rt/binding_view.o $(O)/rt/modorder.o $(O)/rt/arcmerge.o $(O)/rt/config.o $(O)/rt/config_store.o $(O)/imgui/imgui/imgui.o $(O)/imgui/imgui/imgui_draw.o $(O)/imgui/imgui/imgui_tables.o $(O)/imgui/imgui/imgui_widgets.o $(LIB_STAMPS)
	@mkdir -p $(O)/settings-test
	$(CXX) $(IMGUIFLAGS) -Iruntime tests/test_settings_panel.cpp $(filter %.o,$^) $(SDL_LIBS) -o $(O)/settings-test/test-settings-panel$(if $(filter windows,$(PLATFORM)),.exe)
	$(O)/settings-test/test-settings-panel$(if $(filter windows,$(PLATFORM)),.exe)

# Translation coverage for both host-menu languages; no game files required.
.PHONY: test-settings-locale
test-settings-locale:
	$(PY) tests/test_settings_locale.py

ifeq ($(PLATFORM),android)
$(B)/licenses/Opus.txt: $(OPUS_DIR)/.built
	@mkdir -p $(dir $@)
	cp $(OPUS_DIR)/src/COPYING $@
endif

$(B)/licenses/AndroidVulkan.txt: third_party/volk/LICENSE.md third_party/adrenotools/LICENSE third_party/adrenotools/lib/linkernsbypass/LICENSE third_party/turnip-v32/MIT.txt third_party/turnip-duo51/MIT.txt third_party/turnip-duo51/SOURCE.txt
	@mkdir -p $(dir $@)
	@cat $^ > $@

$(B)/licenses/MHGUFieldData.txt: third_party/mhgu-database/LICENSE.txt third_party/mhgu-database/SOURCE.txt
	@mkdir -p $(dir $@)
	@cat $^ > $@
