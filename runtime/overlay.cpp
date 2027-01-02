// Forge's ImGui overlay: its "forge" window (About, Loaded Plugins, Plugin UI: each plugin's settings) and whatever
// plugins draw every frame. On the console Forge draws it with its own NVN renderer onto the image about to be shown;
// here Dear ImGui's Vulkan backend draws it into the window image, over the game (runtime/nvn/vulkan/device.c).
//
// Threads:
//   - the game's thread builds the frame (runtime/forge.c's frame update, after the plugins' forge_onUpdate): the
//     plugins' ImGui code runs there (their calls: runtime/forge_imgui.c); texture uploads too, under the Vulkan lock
//   - the render thread draws a copy of the last frame's draw lists (taken under a lock of its own, so it never
//     waits for plugin code)
//   - the host's main thread passes input on: while the menu is open, keyboard and mouse go to ImGui, and the
//     controller moves through the menu (runtime/host_input.c then gives the game none)
// The menu opens and closes with the key of Forge's config (nativeNX/forge/config.ini [menu] key; Insert by default).
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"  // (RegisterUserTexture: the game's pictures for plugins)
// stb_truetype's own copy (ImGui's is static to imgui_draw.cpp): a font file is checked with it before ImGui gets it,
// since ImGui stops the program on one it can't read (font_merge)
namespace font_check {
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "imstb_truetype.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
#undef STB_TRUETYPE_IMPLEMENTATION
#undef STBTT_STATIC
}  // namespace font_check
#if defined(__ANDROID__) && !defined(MHGU_NULL_BACKEND)
// Already embedded by hangulfont.c; Android system fonts may use CFF2,
// which the stb_truetype loader cannot parse and aborts on.
extern "C" const unsigned char mhxx_paperlogy_ttf[], mhxx_paperlogy_ttf_end[];
#endif
#ifndef MHGU_NULL_BACKEND
#include "backends/imgui_impl_vulkan.h"
#else  // (no renderer: no overlay)
struct ImGui_ImplVulkan_InitInfo { int unused; };
static void ImGui_ImplVulkan_NewFrame() {}
static void ImGui_ImplVulkan_UpdateTexture(ImTextureData *) {}
#endif

#include "config.h"
#ifdef __ANDROID__
extern "C" int android_temperature(void);  // [Performance] ShowTemperature: tenths of a degree C, INT_MIN unknown (platform/android.c)
#endif
#include "forge.h"
#include "menu_confirm.h"
#include "overlay.h"
#include "hle/chat.h"
#include "settings_panel.h"
#include "settings_locale.h"
#include "voice.h"
#include "updatecheck.h"
#include "net/net.h"

extern "C" volatile uint64_t g_present_count;  // (runtime/rt.h: frames the game presented)

#define LOG(...) fprintf(stderr, __VA_ARGS__)

extern "C" {
void vk_lock(void);
void vk_queue_lock(void);
void vk_queue_unlock(void);
void vk_unlock(void);
SDL_Window *ui_window(void);
}

static std::atomic<bool> g_enabled, g_ready, g_open, g_wants_text;
static std::atomic<bool> g_settings_open, g_forge_open;
static int g_menu_key;
static float g_font_size;
static ImGuiStyle g_base_style;  // (unscaled; scaled copies follow the window's height)
static float g_scale;

// ------------------------------------------------------------------ input (main thread -> game thread)
struct Ev {
    enum { POS, BUTTON, WHEEL, KEY, TEXT, FOCUS, CLEAR } kind;
    bool down;
    int button;
    float x, y;
    ImGuiKey key;
    SDL_Keymod mods;
    char text[32];
};
static std::mutex g_in_lock;
static std::vector<Ev> g_in;
static OverlayPad g_pad;

static void queue(const Ev &e) {
    std::lock_guard<std::mutex> l(g_in_lock);
    if (g_in.size() < 4096) g_in.push_back(e);
}

static ImGuiKey key_of(SDL_Scancode sc, SDL_Keycode kc) {
    if (kc >= SDLK_A && kc <= SDLK_Z) return (ImGuiKey)(ImGuiKey_A + (int)(kc - SDLK_A));  // (letters as labelled)
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return (ImGuiKey)(ImGuiKey_A + (sc - SDL_SCANCODE_A));
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return (ImGuiKey)(ImGuiKey_1 + (sc - SDL_SCANCODE_1));
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return (ImGuiKey)(ImGuiKey_F1 + (sc - SDL_SCANCODE_F1));
    if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) return (ImGuiKey)(ImGuiKey_Keypad1 + (sc - SDL_SCANCODE_KP_1));
    switch (sc) {
    case SDL_SCANCODE_0: return ImGuiKey_0;
    case SDL_SCANCODE_TAB: return ImGuiKey_Tab;
    case SDL_SCANCODE_LEFT: return ImGuiKey_LeftArrow;
    case SDL_SCANCODE_RIGHT: return ImGuiKey_RightArrow;
    case SDL_SCANCODE_UP: return ImGuiKey_UpArrow;
    case SDL_SCANCODE_DOWN: return ImGuiKey_DownArrow;
    case SDL_SCANCODE_PAGEUP: return ImGuiKey_PageUp;
    case SDL_SCANCODE_PAGEDOWN: return ImGuiKey_PageDown;
    case SDL_SCANCODE_HOME: return ImGuiKey_Home;
    case SDL_SCANCODE_END: return ImGuiKey_End;
    case SDL_SCANCODE_INSERT: return ImGuiKey_Insert;
    case SDL_SCANCODE_DELETE: return ImGuiKey_Delete;
    case SDL_SCANCODE_BACKSPACE: return ImGuiKey_Backspace;
    case SDL_SCANCODE_SPACE: return ImGuiKey_Space;
    case SDL_SCANCODE_RETURN: return ImGuiKey_Enter;
    case SDL_SCANCODE_ESCAPE: return ImGuiKey_Escape;
    case SDL_SCANCODE_APOSTROPHE: return ImGuiKey_Apostrophe;
    case SDL_SCANCODE_COMMA: return ImGuiKey_Comma;
    case SDL_SCANCODE_MINUS: return ImGuiKey_Minus;
    case SDL_SCANCODE_PERIOD: return ImGuiKey_Period;
    case SDL_SCANCODE_SLASH: return ImGuiKey_Slash;
    case SDL_SCANCODE_SEMICOLON: return ImGuiKey_Semicolon;
    case SDL_SCANCODE_EQUALS: return ImGuiKey_Equal;
    case SDL_SCANCODE_LEFTBRACKET: return ImGuiKey_LeftBracket;
    case SDL_SCANCODE_BACKSLASH: return ImGuiKey_Backslash;
    case SDL_SCANCODE_RIGHTBRACKET: return ImGuiKey_RightBracket;
    case SDL_SCANCODE_GRAVE: return ImGuiKey_GraveAccent;
    case SDL_SCANCODE_CAPSLOCK: return ImGuiKey_CapsLock;
    case SDL_SCANCODE_SCROLLLOCK: return ImGuiKey_ScrollLock;
    case SDL_SCANCODE_NUMLOCKCLEAR: return ImGuiKey_NumLock;
    case SDL_SCANCODE_PRINTSCREEN: return ImGuiKey_PrintScreen;
    case SDL_SCANCODE_PAUSE: return ImGuiKey_Pause;
    case SDL_SCANCODE_KP_0: return ImGuiKey_Keypad0;
    case SDL_SCANCODE_KP_PERIOD: return ImGuiKey_KeypadDecimal;
    case SDL_SCANCODE_KP_DIVIDE: return ImGuiKey_KeypadDivide;
    case SDL_SCANCODE_KP_MULTIPLY: return ImGuiKey_KeypadMultiply;
    case SDL_SCANCODE_KP_MINUS: return ImGuiKey_KeypadSubtract;
    case SDL_SCANCODE_KP_PLUS: return ImGuiKey_KeypadAdd;
    case SDL_SCANCODE_KP_ENTER: return ImGuiKey_KeypadEnter;
    case SDL_SCANCODE_KP_EQUALS: return ImGuiKey_KeypadEqual;
    case SDL_SCANCODE_LCTRL: return ImGuiKey_LeftCtrl;
    case SDL_SCANCODE_LSHIFT: return ImGuiKey_LeftShift;
    case SDL_SCANCODE_LALT: return ImGuiKey_LeftAlt;
    case SDL_SCANCODE_LGUI: return ImGuiKey_LeftSuper;
    case SDL_SCANCODE_RCTRL: return ImGuiKey_RightCtrl;
    case SDL_SCANCODE_RSHIFT: return ImGuiKey_RightShift;
    case SDL_SCANCODE_RALT: return ImGuiKey_RightAlt;
    case SDL_SCANCODE_RGUI: return ImGuiKey_RightSuper;
    case SDL_SCANCODE_APPLICATION: return ImGuiKey_Menu;
    default: return ImGuiKey_None;
    }
}

static void set_open(bool open) {
    g_forge_open = open;
    g_open = open || g_settings_open;
    SDL_Window *w = ui_window();
    if (g_open) SDL_ShowCursor();  // (full screen hides it: runtime/ui.c)
    else if (w && (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN)) SDL_HideCursor();
    Ev e = {};
    e.kind = Ev::CLEAR;  // (keys and buttons held as it opens or closes: released)
    queue(e);
    LOG("[overlay] forge %s, settings %s\n", open ? "open" : "closed", g_settings_open ? "open" : "closed");
}

static std::atomic<int> g_face_positions[4] = {1, 0, 3, 2};
void overlay_face_positions(const int positions[4]) {
    for (int i = 0; i < 4; ++i) g_face_positions[i] = positions[i];
}
int overlay_face_position(int semantic) { return g_face_positions[semantic & 3]; }
void overlay_request_close(void) {
    settings_panel_request_close();
    g_settings_open = true;
    set_open(g_forge_open);
}
bool overlay_settings_dirty(void) { return settings_panel_dirty(); }
bool overlay_pad_capture(void) { return g_settings_open && settings_panel_pad_capturing(); }
void overlay_pad_captured(int src) { settings_panel_pad(src); }
void overlay_toggle_settings(void) {
    if (!g_enabled) return;
    if (g_settings_open) { settings_panel_request_back(); return; }
    g_settings_open = true;
    set_open(g_forge_open);
}

static std::atomic<bool> g_plugin_mouse;
void overlay_plugin_mouse(bool on) { g_plugin_mouse = on; }

bool overlay_event(const SDL_Event *e) {
    if (!g_enabled) return false;
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && settings_panel_key((int)e->key.scancode)) return true;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.which != SDL_TOUCH_MOUSEID &&
        settings_panel_mouse(e->button.button)) return true;
    if (e->type == SDL_EVENT_MOUSE_WHEEL &&
        settings_panel_wheel(e->wheel.integer_y * (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1)))
        return true;
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && e->key.scancode == SDL_SCANCODE_F1) {
        overlay_toggle_settings();
        return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && (int)e->key.scancode == g_menu_key) {
        set_open(!g_forge_open);
        return true;
    }
    bool mouse_only = !g_open && g_plugin_mouse;  // (a plugin's window: its pointer and clicks, the keys the game's)
    if (!g_open && !mouse_only) return false;
    if (mouse_only && e->type != SDL_EVENT_MOUSE_MOTION && e->type != SDL_EVENT_MOUSE_BUTTON_DOWN &&
        e->type != SDL_EVENT_MOUSE_BUTTON_UP && e->type != SDL_EVENT_MOUSE_WHEEL)
        return false;
    SDL_Window *w = ui_window();
    float density = w ? SDL_GetWindowPixelDensity(w) : 1.0f;  // (ImGui works in the image's pixels)
    Ev v = {};
    switch (e->type) {
    case SDL_EVENT_MOUSE_MOTION:
        v.kind = Ev::POS, v.x = e->motion.x * density, v.y = e->motion.y * density;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        static const int map[] = {-1, ImGuiMouseButton_Left, ImGuiMouseButton_Middle, ImGuiMouseButton_Right, 3, 4};
        if (e->button.button >= 6 || map[e->button.button] < 0) return true;
        v.kind = Ev::BUTTON, v.button = map[e->button.button], v.down = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        v.x = e->button.x * density, v.y = e->button.y * density;
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        v.kind = Ev::WHEEL, v.x = -e->wheel.x, v.y = e->wheel.y;
        break;
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
        v.kind = Ev::KEY, v.down = e->type == SDL_EVENT_KEY_DOWN, v.mods = e->key.mod;
        v.key = key_of(e->key.scancode, e->key.key);
        queue(v);
        // the port's own keys still work (screenshots, Alt+Enter full screen)
        bool port_key = (e->key.scancode >= SDL_SCANCODE_F1 && e->key.scancode <= SDL_SCANCODE_F12) ||
                        ((e->key.scancode == SDL_SCANCODE_RETURN || e->key.scancode == SDL_SCANCODE_KP_ENTER) &&
                         (e->key.mod & SDL_KMOD_ALT));
        return !port_key;
    }
    case SDL_EVENT_TEXT_INPUT:
        v.kind = Ev::TEXT;
        SDL_strlcpy(v.text, e->text.text, sizeof v.text);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: case SDL_EVENT_WINDOW_FOCUS_GAINED:
        v.kind = Ev::FOCUS, v.down = e->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
        queue(v);
        return false;  // (the game's input sees it too)
    default:
        return false;
    }
    queue(v);
    return true;
}

void overlay_pad(const OverlayPad *p) {
    std::lock_guard<std::mutex> l(g_in_lock);
    g_pad = *p;
}

bool overlay_enabled(void) { return g_enabled; }
bool overlay_menu_open(void) { return g_open; }
bool overlay_wants_text(void) { return g_wants_text; }

static void apply_input(ImGuiIO &io) {
    std::vector<Ev> evs;
    OverlayPad pad;
    {
        std::lock_guard<std::mutex> l(g_in_lock);
        evs.swap(g_in);
        pad = g_pad;
    }
    for (const Ev &e : evs) {
        switch (e.kind) {
        case Ev::POS: io.AddMousePosEvent(e.x, e.y); break;
        case Ev::BUTTON:
            io.AddMousePosEvent(e.x, e.y);
            io.AddMouseButtonEvent(e.button, e.down);
            break;
        case Ev::WHEEL: io.AddMouseWheelEvent(e.x, e.y); break;
        case Ev::KEY:
            io.AddKeyEvent(ImGuiMod_Ctrl, (e.mods & SDL_KMOD_CTRL) != 0);
            io.AddKeyEvent(ImGuiMod_Shift, (e.mods & SDL_KMOD_SHIFT) != 0);
            io.AddKeyEvent(ImGuiMod_Alt, (e.mods & SDL_KMOD_ALT) != 0);
            io.AddKeyEvent(ImGuiMod_Super, (e.mods & SDL_KMOD_GUI) != 0);
            if (e.key != ImGuiKey_None) io.AddKeyEvent(e.key, e.down);
            break;
        case Ev::TEXT: io.AddInputCharactersUTF8(e.text); break;
        case Ev::FOCUS: io.AddFocusEvent(e.down); break;
        case Ev::CLEAR:
            io.ClearInputKeys();
            io.ClearInputMouse();
            memset(&g_pad, 0, sizeof g_pad);
            pad = {};
            break;
        }
    }
    // the controller (as Forge maps it: A activates, B cancels, the left stick and the d-pad move)
    if (!g_open) pad = {};
    // Apply only to settings. Forge retains its existing semantic A/B mapping.
    if (g_settings_open) {
        int a = overlay_face_position(0), b = overlay_face_position(1);
        int confirm, cancel;
        menu_confirm_buttons(config_live_menu_confirm(), a, b, pad.a, pad.b, &confirm, &cancel);
        pad.a = confirm; pad.b = cancel;
    }
    static int last_policy = -1;
    static bool wait_release, was_settings;
    if (g_settings_open && !was_settings) wait_release = true;
    was_settings = g_settings_open;
    int policy = g_settings_open ? config_live_menu_confirm() : MENU_CONFIRM_ORIGINAL;
    if (last_policy >= 0 && policy != last_policy) wait_release = true;
    last_policy = policy;
    if (wait_release) {
        if (!pad.a && !pad.b) wait_release = false;
        pad.a = pad.b = false;
    }
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown, pad.a);
    io.AddKeyEvent(ImGuiKey_GamepadFaceRight, pad.b);
    io.AddKeyEvent(ImGuiKey_GamepadFaceUp, pad.x);
    io.AddKeyEvent(ImGuiKey_GamepadFaceLeft, pad.y);
    io.AddKeyEvent(ImGuiKey_GamepadDpadUp, pad.up);
    io.AddKeyEvent(ImGuiKey_GamepadDpadDown, pad.down);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, pad.left);
    io.AddKeyEvent(ImGuiKey_GamepadDpadRight, pad.right);
    io.AddKeyEvent(ImGuiKey_GamepadL1, pad.l);
    io.AddKeyEvent(ImGuiKey_GamepadR1, pad.r);
    io.AddKeyEvent(ImGuiKey_GamepadStart, pad.plus);
    io.AddKeyEvent(ImGuiKey_GamepadBack, pad.minus);
    auto axis = [&](ImGuiKey k, float v) { io.AddKeyAnalogEvent(k, v > 0.2f, std::min(v, 1.0f)); };
    axis(ImGuiKey_GamepadLStickLeft, -pad.lx);
    axis(ImGuiKey_GamepadLStickRight, pad.lx);
    axis(ImGuiKey_GamepadLStickUp, pad.ly);
    axis(ImGuiKey_GamepadLStickDown, -pad.ly);
}

// ------------------------------------------------------------------ setup
static void forge_style(ImGuiStyle &style) {  // Forge's own (source/forge/graphics.cpp, Graphics::setupStyle)
    style.WindowPadding = {12.0f, 12.0f};
    style.WindowRounding = 2.0f;
    style.WindowBorderSize = 1.0f;
    style.WindowMinSize = {20.0f, 20.0f};
    style.WindowTitleAlign = {0.5f, 0.5f};
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.ChildRounding = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupRounding = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FramePadding = {6.0f, 6.0f};
    style.FrameRounding = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.ItemSpacing = {12.0f, 6.0f};
    style.ItemInnerSpacing = {6.0f, 3.0f};
    style.CellPadding = {12.0f, 6.0f};
    style.IndentSpacing = 20.0f;
    style.ColumnsMinSpacing = 6.0f;
    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabMinSize = 12.0f;
    style.GrabRounding = 1.0f;
    style.TabRounding = 0.0f;
    style.TabBorderSize = 0.0f;
    style.TabCloseButtonMinWidthUnselected = 0.0f;
    style.ColorButtonPosition = ImGuiDir_Right;
    style.ButtonTextAlign = {0.5f, 0.5f};
    style.SelectableTextAlign = {0.0f, 0.0f};
    const ImVec4 bg = {0.078f, 0.086f, 0.102f, 1.0f}, dark = {0.047f, 0.055f, 0.071f, 1.0f},
                 frame = {0.118f, 0.133f, 0.149f, 1.0f}, line = {0.157f, 0.169f, 0.192f, 1.0f},
                 hover = {0.196f, 0.176f, 0.545f, 1.0f}, active = {0.235f, 0.216f, 0.596f, 1.0f},
                 accent = {0.498f, 0.514f, 1.0f, 1.0f}, bar = {0.098f, 0.106f, 0.122f, 1.0f},
                 dim = {0.196f, 0.176f, 0.545f, 0.502f}, sep = {0.157f, 0.184f, 0.251f, 1.0f};
    ImVec4 *c = style.Colors;
    c[ImGuiCol_Text] = {1.0f, 1.0f, 1.0f, 1.0f};
    c[ImGuiCol_TextDisabled] = {0.275f, 0.318f, 0.451f, 1.0f};
    c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = c[ImGuiCol_PopupBg] = c[ImGuiCol_BorderShadow] = bg;
    c[ImGuiCol_Border] = line;
    c[ImGuiCol_FrameBg] = frame;
    c[ImGuiCol_FrameBgHovered] = line;
    c[ImGuiCol_FrameBgActive] = active;
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = dark;
    c[ImGuiCol_TitleBgCollapsed] = bg;
    c[ImGuiCol_MenuBarBg] = bar;
    c[ImGuiCol_ScrollbarBg] = dark;
    c[ImGuiCol_ScrollbarGrab] = c[ImGuiCol_ScrollbarGrabActive] = frame;
    c[ImGuiCol_ScrollbarGrabHovered] = line;
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = {0.537f, 0.553f, 1.0f, 1.0f};
    c[ImGuiCol_Button] = {0.257f, 0.267f, 0.554f, 1.0f};
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_ResizeGripHovered] = hover;
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_ResizeGripActive] = active;
    c[ImGuiCol_Header] = c[ImGuiCol_ResizeGrip] = frame;
    c[ImGuiCol_Separator] = c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_SeparatorActive] = sep;
    c[ImGuiCol_Tab] = c[ImGuiCol_TabDimmed] = dark;
    c[ImGuiCol_TabHovered] = frame;
    c[ImGuiCol_TabSelected] = bar;
    c[ImGuiCol_TabDimmedSelected] = bg;
    c[ImGuiCol_PlotLines] = {0.522f, 0.600f, 0.702f, 1.0f};
    c[ImGuiCol_PlotLinesHovered] = {0.039f, 0.980f, 0.980f, 1.0f};
    c[ImGuiCol_PlotHistogram] = {1.0f, 0.290f, 0.596f, 1.0f};
    c[ImGuiCol_PlotHistogramHovered] = {0.996f, 0.475f, 0.698f, 1.0f};
    c[ImGuiCol_TableHeaderBg] = c[ImGuiCol_TableBorderStrong] = dark;
    c[ImGuiCol_TableBorderLight] = {0.0f, 0.0f, 0.0f, 1.0f};
    c[ImGuiCol_TableRowBg] = frame;
    c[ImGuiCol_TableRowBgAlt] = bar;
    c[ImGuiCol_TextSelectedBg] = active;
    c[ImGuiCol_DragDropTarget] = c[ImGuiCol_NavCursor] = c[ImGuiCol_NavWindowingHighlight] = accent;
    c[ImGuiCol_NavWindowingDimBg] = c[ImGuiCol_ModalWindowDimBg] = dim;
}

// Hangul for the Korean settings menu ([Application] Language = Korean): a font with it merged into the menu's, its
// glyphs loaded as they are drawn (ImGui 1.92). fonts/menu.ttf in the game folder (any .ttf / .otf / .ttc), else the
// system's: Malgun Gothic on Windows, Noto Sans CJK or Nanum Gothic on Linux and Android. None found: Hangul shows
// as boxes (the log says so).
static const char *korean_font(void) {
    static const char *const paths[] = {
        "fonts/menu.ttf", "fonts/menu.otf", "fonts/menu.ttc",
#ifdef _WIN32
        nullptr,  // (%WINDIR%\Fonts\malgun.ttf, below)
#else
        "/system/fonts/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/nanum/NanumGothic.ttf",
        "/usr/share/fonts/nanum/NanumGothic.ttf",
#endif
    };
    static char windows[512];
    for (const char *p : paths) {
        if (!p) {
            const char *w = getenv("WINDIR");
            snprintf(windows, sizeof windows, "%s\\Fonts\\malgun.ttf", w && *w ? w : "C:\\Windows");
            p = windows;
        }
        if (FILE *f = fopen(p, "rb")) {
            fclose(f);
            return p;
        }
    }
    return nullptr;
}

// Japanese the Hangul font lacks (a Japanese hunter's name in voice chat's names): Windows' own Japanese fonts, merged
// after it (so only for what it has no glyph for). Noto Sans CJK (Linux, Android) has Japanese already.
static const char *japanese_font(void) {
#ifdef _WIN32
    static char path[512];
    const char *w = getenv("WINDIR");
    for (const char *name : {"YuGothM.ttc", "meiryo.ttc", "msgothic.ttc"}) {
        snprintf(path, sizeof path, "%s\\Fonts\\%s", w && *w ? w : "C:\\Windows", name);
        if (FILE *f = fopen(path, "rb")) {
            fclose(f);
            return path;
        }
    }
#endif
    return nullptr;
}

// ------------------------------------------------------------------ font files (from MHGU Recomp 71319f0, 8c83116)
#define FONT_MAX (64u << 20)  // (the largest font file read: Noto Sans CJK's .ttc is about 20 MB)
static void *font_load_io(SDL_IOStream *io, size_t *n, const char *path) {
    if (!io) return nullptr;
    Sint64 size = SDL_GetIOSize(io);
    if (size > (Sint64)FONT_MAX) {
        LOG("[overlay] %s: a font file larger than %u MB, not read\n", path, FONT_MAX >> 20);
        SDL_CloseIO(io);
        return nullptr;
    }
    return SDL_LoadFile_IO(io, n, true);
}
static void *font_file(const char *path, size_t *n) {
#ifndef __ANDROID__
    return font_load_io(SDL_IOFromFile(path, "rb"), n, path);
#else
    void *data = nullptr;
    if (FILE *f = fopen(path, "rb")) {
        long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
        if (size > (long)FONT_MAX) LOG("[overlay] %s: a font file larger than %u MB, not read\n", path, FONT_MAX >> 20);
        else if (size > 0 && fseek(f, 0, SEEK_SET) == 0 && (data = SDL_malloc((size_t)size)) &&
                 fread(data, 1, (size_t)size, f) != (size_t)size) {
            SDL_free(data);
            data = nullptr;
        }
        if (data) *n = (size_t)size;
        fclose(f);
        if (size > 0) return data;
    }
    return font_load_io(SDL_IOFromFile(path, "rb"), n, path);
#endif
}

// A font file checked before ImGui's stb_truetype reads it. stb_truetype follows the offsets in a font with no bounds
// (its header says not to give it untrusted fonts), and a mod's font may be anything. Checked here: the size, the
// table directory (every table inside the file), the tables stbtt_InitFont needs at the sizes it reads them, every
// glyph's place in glyf (loca) and every cmap subtable's, and stbtt_InitFont itself. CFF (.otf) outlines are read
// through stb_truetype's bounded buffers, which our copy of it (imstb_truetype.h, "MHGU") gives the CFF table's own
// length (stock: 512 MB) and lets refuse damaged INDEXes and dicts instead of asserting: the table being inside the
// file is what that needs. (Refused from mods for a day in 0.23.3: WishFinder and the Skill Simulator ship Noto CJK
// .otf subsets.) Not checked: each glyph's own outline; ImGui gets the file with FONT_PAD zero bytes after it, which covers what
// stb_truetype reads past a glyph index's metrics (hmtx) when the cmap names glyphs the font doesn't have.
// Returns NULL if the font passes, else what is wrong with it.
#define FONT_PAD (256u << 10)
static uint32_t be16(const unsigned char *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static const char *font_problem(const unsigned char *d, size_t n, int font_no, bool from_mod) {
    if (n < 12) return "too short";
    if (n > FONT_MAX) return "too large";
    size_t off = 0;
    if (!memcmp(d, "ttcf", 4)) {
        if (font_no < 0 || 12 + 4 * ((size_t)font_no + 1) > n || (uint32_t)font_no >= be32(d + 8)) return "no such face";
        off = be32(d + 12 + 4 * (size_t)font_no);
    } else if (font_no != 0) {
        return "no such face";
    }
    if (off + 12 > n) return "its table directory is outside the file";
    uint32_t version = be32(d + off);
    if (version != 0x00010000 && version != 0x74727565 && version != 0x4F54544F)  // (1.0, 'true', 'OTTO')
        return "not a TrueType / OpenType font";
    size_t nt = be16(d + off + 4);
    if (!nt || off + 12 + 16 * nt > n) return "its table directory is outside the file";
    struct Table { char tag[5]; size_t at, len; bool found; };
    Table t[] = {{"cmap"}, {"head"}, {"hhea"}, {"hmtx"}, {"maxp"}, {"loca"}, {"glyf"}, {"CFF "}};
    enum { CMAP, HEAD, HHEA, HMTX, MAXP, LOCA, GLYF, CFF };
    for (size_t i = 0; i < nt; i++) {
        const unsigned char *r = d + off + 12 + 16 * i;
        size_t at = be32(r + 8), len = be32(r + 12);
        if (at > n || len > n - at) return "a table is outside the file";
        for (Table &e : t)  // (the first of a tag, as stb_truetype takes)
            if (!e.found && !memcmp(r, e.tag, 4)) e.at = at, e.len = len, e.found = true;
    }
    for (int k : {CMAP, HEAD, HHEA, HMTX, MAXP})
        if (!t[k].found) return "a table it needs is missing";
    if (!t[GLYF].found && !t[CFF].found) return "no glyphs (glyf / CFF)";
    if (!t[GLYF].found && t[CFF].len < 4) return "its CFF table is too short";
    if (t[HEAD].len < 54 || t[HHEA].len < 36 || t[MAXP].len < 6 || t[CMAP].len < 4) return "a table is too short";
    size_t glyphs = be16(d + t[MAXP].at + 4), metrics = be16(d + t[HHEA].at + 34);
    if (!metrics || metrics > glyphs || 4 * metrics + 2 * (glyphs - metrics) > t[HMTX].len)
        return "its metrics (hmtx) don't cover its glyphs";
    // the cmap's subtables (stb_truetype picks one of them)
    const unsigned char *cmap = d + t[CMAP].at;
    size_t subtables = be16(cmap + 2);
    if (4 + 8 * subtables > t[CMAP].len) return "its cmap is too short";
    for (size_t i = 0; i < subtables; i++) {
        size_t at = be32(cmap + 4 + 8 * i + 4);
        if (at + 8 > t[CMAP].len) return "a cmap subtable is outside the cmap";
        uint32_t format = be16(cmap + at);
        size_t len = format == 8 || format == 10 || format == 12 || format == 13 ? be32(cmap + at + 4)
                   : format == 14 ? be32(cmap + at + 2) : be16(cmap + at + 2);
        if (from_mod && len > t[CMAP].len - at) return "a cmap subtable is outside the cmap";
    }
    if (t[GLYF].found) {  // (TrueType outlines: every glyph's place in glyf, from loca)
        uint32_t format = be16(d + t[HEAD].at + 50);
        if (!t[LOCA].found || format > 1) return "no glyph index (loca)";
        size_t size = format ? 4 : 2;
        if ((glyphs + 1) * size > t[LOCA].len) return "its glyph index (loca) is too short";
        const unsigned char *loca = d + t[LOCA].at;
        for (size_t g = 0; g < glyphs; g++) {
            size_t a = format ? be32(loca + 4 * g) : 2 * be16(loca + 2 * g);
            size_t b = format ? be32(loca + 4 * g + 4) : 2 * be16(loca + 2 * g + 2);
            if (a > t[GLYF].len || b > t[GLYF].len || (a != b && a + 10 > t[GLYF].len)) return "a glyph is outside glyf";
        }
    }
    font_check::stbtt_fontinfo info;
    if (!font_check::stbtt_InitFont(&info, d, (int)off)) return "stb_truetype can't read it";
    return nullptr;
}

// The font for ImGui: a copy in ImGui's memory (the atlas keeps it for the glyphs it loads later, and frees it with
// IM_FREE), FONT_PAD zero bytes after it (font_problem)
static void *font_for_imgui(const void *file, size_t n) {
    unsigned char *owned = (unsigned char *)IM_ALLOC(n + FONT_PAD);
    memcpy(owned, file, n);
    memset(owned + n, 0, FONT_PAD);
    return owned;
}

// A plugin's font (runtime/forge_imgui.c: AddFontFromFileTTF / AddFontFromMemoryTTF), checked as a mod's is, and the
// copy for ImGui (font_for_imgui); NULL, logged, if it is not one ImGui can read
extern "C" void *overlay_font_copy(const void *data, size_t n, int font_no, const char *what) {
    if (const char *why = font_problem((const unsigned char *)data, n, font_no, true)) {
        LOG("[forge] a plugin's font %s: not one ImGui can read: %s\n", what, why);
        return nullptr;
    }
    return font_for_imgui(data, n);
}

// A mod's font for the menus (Forge's Roboto-Medium.ttf), checked as font_merge's are; NULL if it is not one
static ImFont *font_add(const char *path, ImFontConfig cfg, bool from_mod = true) {
    size_t n = 0;
    void *file = font_file(path, &n);
    if (!file) return nullptr;
    if (const char *why = font_problem((const unsigned char *)file, n, 0, from_mod)) {
        LOG("[overlay] %s: not a font ImGui can read: %s\n", path, why);
        SDL_free(file);
        return nullptr;
    }
    void *owned = font_for_imgui(file, n);
    SDL_free(file);
    const char *name = path;  // (the file's name, as AddFontFromFileTTF names a font)
    for (const char *s = path; *s; s++)
        if (*s == '/' || *s == '\\') name = s + 1;
    snprintf(cfg.Name, sizeof cfg.Name, "%s", name);
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(owned, (int)n, cfg.SizePixels, &cfg);
}

// ------------------------------------------------------------------ forge_imgui.ini
// Window positions and table layouts (the overlay's and the plugins'), in the game folder beside mhgurecomp.ini.
// ImGui doesn't read it itself (io.IniFilename NULL): its reader trusts the file (a [Table] header's column count sizes
// memory with no check), and a settings file is something mod packs share. Read here instead, at most 1 MiB with no NUL
// in it, and ImGui gets text rebuilt from what parses: [Window] and [Table] sections, every value in range, a table's
// columns 1-512 (IMGUI_TABLE_MAX_COLUMNS); anything else in the file is left out. Plugins' LoadIniSettingsFromMemory /
// FromDisk go through the same (overlay_ini_load). Written here when ImGui asks (io.WantSaveIniSettings), as ImGui did.
#define INI_PATH "forge_imgui.ini"
#define INI_MAX (1u << 20)

static bool ini_lit(const char *&p, const char *lit) {
    size_t n = strlen(lit);
    if (strncmp(p, lit, n)) return false;
    p += n;
    return true;
}
static bool ini_int(const char *&p, long lo, long hi, long *v) {  // (decimal, at most 9 digits)
    const char *s = p + (*p == '-');
    long x = 0;
    int digits = 0;
    for (; *s >= '0' && *s <= '9'; s++, digits++) x = x * 10 + (*s - '0');
    if (!digits || digits > 9) return false;
    if (*p == '-') x = -x;
    if (x < lo || x > hi) return false;
    *v = x, p = s;
    return true;
}
static bool ini_hex(const char *&p, uint32_t *v) {
    uint32_t x = 0;
    int digits = 0;
    for (;; p++, digits++) {
        int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : -1;
        if (d < 0) break;
        x = x << 4 | (uint32_t)d;
    }
    *v = x;
    return digits >= 1 && digits <= 8;
}
static bool ini_float(const char *&p, float lo, float hi, float *v) {
    if (!(*p == '-' || *p == '.' || (*p >= '0' && *p <= '9'))) return false;  // (no "inf", "nan", hex floats)
    char *e;
    float f = strtof(p, &e);
    if (e == p || !(f >= lo && f <= hi)) return false;
    *v = f, p = e;
    return true;
}

static std::string ini_filter(const char *data, size_t n) {
    std::string out;
    if (n > INI_MAX || memchr(data, 0, n)) {
        LOG("[overlay] ImGui settings %s: not read\n", n > INI_MAX ? "larger than 1 MiB" : "with a NUL byte in them");
        return out;
    }
    enum { NONE, WINDOW, TABLE } section = NONE;
    long columns = 0;
    char buf[192];
    for (size_t i = 0; i < n;) {
        size_t j = i;
        while (j < n && data[j] != '\n') j++;
        std::string line(data + i, j - i);
        i = j + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        const char *p = line.c_str();
        long a, b;
        float f;
        uint32_t id;
        if (*p == '[') {  // a section: [Window][name] or [Table][0x<id>,<columns>]
            section = NONE;
            if (ini_lit(p, "[Window][") && line.size() > 10 && line.size() <= 1024 && line.back() == ']') {
                bool printable = true;
                for (unsigned char ch : line) printable &= ch >= 0x20 && ch != 0x7f;
                if (printable) out += "\n" + line + "\n", section = WINDOW;
            } else if (ini_lit(p, "[Table][0x") && ini_hex(p, &id) && ini_lit(p, ",") && ini_int(p, 1, 512, &columns) &&
                       !strcmp(p, "]")) {
                snprintf(buf, sizeof buf, "\n[Table][0x%08X,%ld]\n", id, columns);
                out += buf, section = TABLE;
            }
            continue;
        }
        const char *q = p;
        if (section == WINDOW) {
            if (ini_lit(q = p, "Pos=") && ini_int(q, -32768, 32767, &a) && ini_lit(q, ",") && ini_int(q, -32768, 32767, &b) && !*q)
                snprintf(buf, sizeof buf, "Pos=%ld,%ld\n", a, b), out += buf;
            else if (ini_lit(q = p, "Size=") && ini_int(q, 0, 32767, &a) && ini_lit(q, ",") && ini_int(q, 0, 32767, &b) && !*q)
                snprintf(buf, sizeof buf, "Size=%ld,%ld\n", a, b), out += buf;
            else if (ini_lit(q = p, "Collapsed=") && ini_int(q, 0, 1, &a) && !*q)
                snprintf(buf, sizeof buf, "Collapsed=%ld\n", a), out += buf;
            else if (ini_lit(q = p, "IsChild=") && ini_int(q, 0, 1, &a) && !*q)
                snprintf(buf, sizeof buf, "IsChild=%ld\n", a), out += buf;
        } else if (section == TABLE) {
            if (ini_lit(q = p, "RefScale=") && ini_float(q, 0.01f, 100.0f, &f) && !*q) {
                snprintf(buf, sizeof buf, "RefScale=%g\n", f), out += buf;
                continue;
            }
            // Column <n> [UserID=<hex>] [Width=<px> | Weight=<w>] [Visible=0|1] [Order=<n>] [Sort=<n>v|^]
            long column, width = -1, visible = -1, order = -1, sort = -1;
            float weight = -1;
            uint32_t user = 0;
            char dir = 0;
            if (!ini_lit(q = p, "Column") || (*q != ' ' && *q != '\t')) continue;
            while (*q == ' ' || *q == '\t') q++;
            if (!ini_int(q, 0, columns - 1, &column)) continue;
            bool ok = true;
            while (ok) {
                while (*q == ' ' || *q == '\t') q++;
                if (!*q) break;
                if (ini_lit(q, "UserID=")) ini_lit(q, "0x"), ok = ini_hex(q, &user);
                else if (ini_lit(q, "Width=")) ok = ini_int(q, 0, 100000, &width), weight = -1;
                else if (ini_lit(q, "Weight=")) ok = ini_float(q, 0.0f, 1e6f, &weight), width = -1;
                else if (ini_lit(q, "Visible=")) ok = ini_int(q, 0, 1, &visible);
                else if (ini_lit(q, "Order=")) ok = ini_int(q, 0, columns - 1, &order);
                else if (ini_lit(q, "Sort=")) {  // (ImGui keeps sort orders in a 64-bit mask)
                    ok = ini_int(q, 0, std::min(columns, 64L) - 1, &sort) && (*q == 'v' || *q == '^');
                    if (ok) dir = *q++;
                } else {
                    ok = false;
                }
                ok &= !*q || *q == ' ' || *q == '\t';
            }
            if (!ok) continue;
            std::string s = "Column " + std::to_string(column);
            if (user) snprintf(buf, sizeof buf, " UserID=0x%08X", user), s += buf;
            if (width >= 0) s += " Width=" + std::to_string(width);
            if (weight >= 0) snprintf(buf, sizeof buf, " Weight=%.4f", weight), s += buf;
            if (visible >= 0) s += " Visible=" + std::to_string(visible);
            if (order >= 0) s += " Order=" + std::to_string(order);
            if (sort >= 0) s += " Sort=" + std::to_string(sort) + dir;
            out += s + "\n";
        }
    }
    return out;
}

// (the caller holds ImGui's frame: g_frame_lock, or a plugin's call within the frame)
extern "C" void overlay_ini_load(const char *data, size_t n) {
    std::string s = ini_filter(data, n);
    ImGui::LoadIniSettingsFromMemory(s.c_str(), s.size());
}

static void ini_read(void) {
    FILE *f = fopen(INI_PATH, "rb");
    if (!f) return;
    std::string data;
    char buf[65536];
    size_t got;
    while (data.size() <= INI_MAX && (got = fread(buf, 1, sizeof buf, f)) > 0) data.append(buf, got);
    fclose(f);
    overlay_ini_load(data.data(), data.size());
}

static void ini_save_if_wanted(void) {  // (after the frame's Render)
    ImGuiIO &io = ImGui::GetIO();
    if (!io.WantSaveIniSettings) return;
    io.WantSaveIniSettings = false;
    size_t n = 0;
    const char *s = ImGui::SaveIniSettingsToMemory(&n);
    if (FILE *f = fopen(INI_PATH, "wt")) {
        fwrite(s, 1, n, f);
        fclose(f);
    }
}

void overlay_init(const char *font_path, float font_size, int menu_key) {
#ifdef MHGU_NULL_BACKEND
    return;
#endif
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;  // (forge_imgui.ini: read and written above)
    io.LogFilename = nullptr;  // (ImGui's log goes to no file: plugins' LogToFile opens nothing)
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    io.BackendPlatformName = "mhgurecomp";
    // A link a plugin draws (TextLinkOpenURL) opens nothing: the OS would open whatever it names
    ImGui::GetPlatformIO().Platform_OpenInShellFn = [](ImGuiContext *, const char *path) {
        LOG("[forge] a plugin's link to %.200s: not opened\n", path ? path : "");
        return false;
    };
    ini_read();
    g_font_size = font_size > 0 ? font_size : 12.0f;
    ImFontConfig cfg;
    cfg.SizePixels = g_font_size;
    ImFont *font = font_path ? font_add(font_path, cfg) : nullptr;
    if (!font) io.Fonts->AddFontDefaultVector(&cfg);
#if defined(__ANDROID__) && !defined(MHGU_NULL_BACKEND)
    {
        ImFontConfig merge;
        merge.MergeMode = true;
        merge.SizePixels = g_font_size;
        merge.FontDataOwnedByAtlas = false;  // Static bytes in the runtime, never heap-owned.
        bool ok = io.Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char *>(mhxx_paperlogy_ttf),
            static_cast<int>(mhxx_paperlogy_ttf_end - mhxx_paperlogy_ttf),
            g_font_size, &merge) != nullptr;
        LOG("[overlay] Hangul font embedded Paperlogy%s\n", ok ? "" : ": could not be read");
    }
#else
    if (const char *ko = korean_font()) {
        ImFontConfig merge;
        merge.MergeMode = true;
        merge.SizePixels = g_font_size;
        bool ok = font_add(ko, merge, false) != nullptr;
        LOG("[overlay] Hangul font %s%s\n", ko, ok ? "" : ": could not be read");
    } else
        LOG("[overlay] no Hangul font found (put one at fonts/menu.ttf): Korean shows as boxes\n");
#endif
    if (const char *ja = japanese_font()) {
        ImFontConfig merge;
        merge.MergeMode = true;
        merge.SizePixels = g_font_size;
        bool ok = font_add(ja, merge, false) != nullptr;
        LOG("[overlay] Japanese font %s%s\n", ja, ok ? "" : ": could not be read");
    }
    ImGui::StyleColorsDark();
    forge_style(ImGui::GetStyle());
    ImGui::GetStyle().FontSizeBase = g_font_size;
    g_base_style = ImGui::GetStyle();
    g_menu_key = menu_key;
    g_enabled = true;
    LOG("[forge] ImGui %s overlay: %s opens the menu (font %s, %.0f px)\n", IMGUI_VERSION,
        SDL_GetScancodeName((SDL_Scancode)menu_key), font ? font_path : "ImGui's", g_font_size);
}

// ------------------------------------------------------------------ notices (any thread -> game thread)
// A few seconds at the top of the screen, menus open or not (runtime/net/ldn.c: the hub server's failures). Drawn on
// the foreground draw list: over every window, taking no input or focus.
static std::mutex g_notice_lock;
static std::string g_notice_title, g_notice_text;
static uint64_t g_notice_ns;  // when it came (SDL_GetTicksNS); 0: none
static bool g_notice_held;    // overlay_notice_hold: kept up, at full strength
static const uint64_t NOTICE_NS = 7000000000ull;

void overlay_notice(const char *title, const char *text) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    g_notice_title = title ? title : "";
    g_notice_text = text ? text : "";
    g_notice_ns = std::max<uint64_t>(SDL_GetTicksNS(), 1);
    g_notice_held = false;
}

void overlay_notice_hold(const char *title, const char *text) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    g_notice_title = title ? title : "";
    g_notice_text = text ? text : "";
    if (!g_notice_held || !g_notice_ns) g_notice_ns = std::max<uint64_t>(SDL_GetTicksNS(), 1);  // (fades in once)
    g_notice_held = true;
}

void overlay_notice_release(void) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    if (!g_notice_held) return;
    g_notice_held = false;
    uint64_t now = SDL_GetTicksNS();
    if (g_notice_ns) g_notice_ns = now > NOTICE_NS - 500000000ull ? now - (NOTICE_NS - 500000000ull) : 1;  // (its last half second: the fade)
}

static bool notice_due(uint64_t now) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    if (g_notice_ns && !g_notice_held && now - g_notice_ns >= NOTICE_NS) g_notice_ns = 0;
    return g_notice_ns != 0;
}

static void draw_notice(uint64_t now, float scale) {
    std::string title, text;
    uint64_t at;
    bool held;
    {
        std::lock_guard<std::mutex> l(g_notice_lock);
        if (!g_notice_ns) return;
        title = g_notice_title, text = g_notice_text, at = g_notice_ns, held = g_notice_held;
    }
    float age = (now - at) / 1e9f, alpha = std::clamp(std::min(age / .15f, held ? 1.f : (NOTICE_NS / 1e9f - age) / .5f), 0.f, 1.f);
    auto color = [alpha](float r, float g, float b, float a) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * alpha));
    };
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize() * 1.25f, pad = 10 * scale, bar = 4 * scale, gap = 3 * scale;
    float wrap = std::min(vp->WorkSize.x * .6f, 620 * scale);
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, wrap, title.c_str());
    ImVec2 xs = font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str());
    float w = std::max(ts.x, xs.x) + bar + 2 * pad, h = ts.y + gap + xs.y + 2 * pad;
    ImVec2 p0(vp->WorkPos.x + (vp->WorkSize.x - w) * .5f, vp->WorkPos.y + 20 * scale), p1(p0.x + w, p0.y + h);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p0, p1, color(.025f, .04f, .065f, .92f), 6 * scale);
    dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), color(1, .72f, .3f, 1), 6 * scale, ImDrawFlags_RoundCornersLeft);
    ImVec2 at_text(p0.x + bar + pad, p0.y + pad);
    dl->AddText(font, size, at_text, color(1, .8f, .45f, 1), title.c_str(), nullptr, wrap);
    dl->AddText(font, size, ImVec2(at_text.x, at_text.y + ts.y + gap), color(.96f, .97f, 1, 1), text.c_str(), nullptr, wrap);
}

// A newer release (updatecheck.c): a small note at the bottom left for 20 s, fading in and out
static void draw_update(float age, const char *version, float scale) {
    float alpha = std::clamp(std::min(age / .3f, (20.f - age) / 1.f), 0.f, 1.f);
    char title[96];
    snprintf(title, sizeof title, settings_text(config_language(), "New version %s"), version);
#ifdef __ANDROID__
    const char *text = settings_text(config_language(), "Open the release page from Settings > Misc after playing.");
#else
    const char *text = settings_text(config_language(), "Update it from the launcher after playing.");
#endif
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize(), pad = 7 * scale, bar = 3 * scale;
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, title), xs = font->CalcTextSizeA(size * .9f, FLT_MAX, 0, text);
    float w = std::max(ts.x, xs.x) + bar + 2 * pad, h = ts.y + xs.y + 2 * pad + 2 * scale;
    ImVec2 p0(vp->WorkPos.x + 12 * scale, vp->WorkPos.y + vp->WorkSize.y - h - 12 * scale), p1(p0.x + w, p0.y + h);
    auto color = [alpha](float r, float g, float b, float a) { return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * alpha)); };
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p0, p1, color(.025f, .04f, .065f, .85f), 5 * scale);
    dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), color(.45f, .8f, 1, 1), 5 * scale, ImDrawFlags_RoundCornersLeft);
    dl->AddText(font, size, ImVec2(p0.x + bar + pad, p0.y + pad), color(.6f, .88f, 1, 1), title);
    dl->AddText(font, size * .9f, ImVec2(p0.x + bar + pad, p0.y + pad + ts.y + 2 * scale), color(.92f, .94f, 1, 1), text);
}

// The line of chat being typed ("/", runtime/hle/chat.c): where the player dragged it (at first above the game's
// chat window), wrapped
static void draw_chat(const char *line, uint64_t now, float scale) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize() * 1.25f, pad = 8 * scale, bar = 4 * scale;
    std::string text = std::string("Chat: ") + line + ((now / 500000000ull) & 1 ? "_" : " ");
    float wrap = std::min(vp->WorkSize.x * .45f, 560 * scale);  // (a long line wraps; the box grows upwards)
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str());
    float w = std::max(ts.x, 320 * scale) + bar + 2 * pad, h = ts.y + 2 * pad;
    float left, low;
    chat_position(&left, &low);
    float bottom = vp->WorkPos.y + vp->WorkSize.y * low;
    ImVec2 p0(vp->WorkPos.x + vp->WorkSize.x * left, bottom - h), p1(p0.x + w, bottom);
    chat_set_box((p0.x - vp->WorkPos.x) / vp->WorkSize.x, (p0.y - vp->WorkPos.y) / vp->WorkSize.y,
                 (p1.x - vp->WorkPos.x) / vp->WorkSize.x, (p1.y - vp->WorkPos.y) / vp->WorkSize.y);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    // In the settings menu's colours ([Application] Theme, runtime/settings_panel.cpp theme()): Blue and Gold a panel
    // with a bar at its left, Hunter the game's window with a red and green rule along its top and bottom
    int theme = settings_panel_theme();
    if (theme == THEME_HUNTER) {
        float line = 2 * scale;
        dl->AddRectFilled(p0, p1, IM_COL32(50, 25, 24, 236));
        dl->AddRect(p0, p1, IM_COL32(0, 0, 0, 255), 0, 0, 2 * scale);
        dl->AddRectFilled(p0, ImVec2(p1.x, p0.y + line), IM_COL32(176, 34, 30, 255));
        dl->AddRectFilled(ImVec2(p0.x, p0.y + line), ImVec2(p1.x, p0.y + line * 1.7f), IM_COL32(80, 142, 54, 255));
        dl->AddRectFilled(ImVec2(p0.x, p1.y - line * 1.7f), ImVec2(p1.x, p1.y - line), IM_COL32(80, 142, 54, 255));
        dl->AddRectFilled(ImVec2(p0.x, p1.y - line), p1, IM_COL32(176, 34, 30, 255));
    } else if (theme == THEME_XX) {  // (Double Cross: navy, a gold frame and bar)
        dl->AddRectFilled(p0, p1, IM_COL32(8, 16, 40, 240), 6 * scale);
        dl->AddRect(p0, p1, IM_COL32(214, 172, 86, 255), 6 * scale, 0, 1.5f * scale);
        dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), IM_COL32(232, 184, 86, 255), 6 * scale, ImDrawFlags_RoundCornersLeft);
    } else {
        bool gold = theme == THEME_GOLD;
        dl->AddRectFilled(p0, p1, gold ? IM_COL32(34, 25, 19, 240) : IM_COL32(6, 10, 17, 235), 6 * scale);
        dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), gold ? IM_COL32(213, 162, 79, 255) : IM_COL32(111, 216, 255, 255),
                          6 * scale, ImDrawFlags_RoundCornersLeft);
    }
    ImU32 ink = theme == THEME_GOLD ? IM_COL32(242, 216, 170, 255) : theme == THEME_XX ? IM_COL32(242, 238, 228, 255) : IM_COL32(244, 247, 252, 255);
    dl->AddText(font, size, ImVec2(p0.x + bar + pad, p0.y + pad), ink, text.c_str(), nullptr, wrap);
}

// The battery's charge, "87%" ("87% +" while charging); false when there is no battery to tell of (a desktop PC). Asked
// every few seconds: SDL goes through Java on Android.
static bool battery_text(uint64_t now, char *out, size_t size) {
    static uint64_t last;
    static int percent = -1;
    static bool charging;
    if (!last || now - last >= 5000000000ull) {
        last = now;
        int secs;
        SDL_PowerState st = SDL_GetPowerInfo(&secs, &percent);
        charging = st == SDL_POWERSTATE_CHARGING || st == SDL_POWERSTATE_CHARGED;
        if (st == SDL_POWERSTATE_NO_BATTERY || st == SDL_POWERSTATE_ERROR) percent = -1;
    }
    if (percent < 0) return false;
    snprintf(out, size, "%d%%%s", percent, charging ? " +" : "");
    return true;
}

#ifdef __ANDROID__
// The device's temperature ([Performance] ShowTemperature), "36°C": the battery's (runtime/platform/android.c), the
// number and unit only. false while it isn't known.
static bool temperature_text(int unit, char *out, size_t size) {
    int tenths = android_temperature();
    if (tenths == INT_MIN) return false;
    if (unit == TEMP_FAHRENHEIT) snprintf(out, size, "%.0f\xC2\xB0" "F", tenths * 0.18f + 32);
    else snprintf(out, size, "%.0f\xC2\xB0" "C", tenths * 0.1f);
    return true;
}
#endif

// The frame rate ([Performance] ShowFPS): frames the game presented, counted over half a second. An ImGui window of
// its own, so it can be dragged while the settings menu (which gets the mouse) is open; ImGui keeps where it was put in
// forge_imgui.ini. With ShowBattery = WithFPS the battery's charge is in it; ByItself: a window of its own. Android's
// ShowTemperature: a line under the frame rate, or a window of its own with the frame rate off.
static void draw_fps(uint64_t now) {
    static uint64_t t0, f0;
    static float fps, ms;
    uint64_t frames = g_present_count;
    if (!t0 || frames < f0) t0 = now, f0 = frames;
    if (now - t0 >= 500000000ull) {
        uint64_t n = frames - f0;
        fps = n * 1e9f / (float)(now - t0);
        ms = n ? (now - t0) / 1e6f / n : 0;
        t0 = now, f0 = frames;
    }
#ifdef __ANDROID__  // (a phone's battery and temperature: Android-only settings)
    int battery = config_show_battery(), unit = config_show_temperature();
    char temps[16];
    bool have_temps = unit != TEMP_OFF && temperature_text(unit, temps, sizeof temps);
#else
    int battery = BATTERY_OFF;
    char temps[1] = "";
    bool have_temps = false;
#endif
    char charge[32];
    bool have_charge = battery != BATTERY_OFF && battery_text(now, charge, sizeof charge);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (config_show_fps()) {
        ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.6f);
        if (ImGui::Begin("FPS##counter", nullptr, flags)) {
            if (have_charge && battery == BATTERY_WITH_FPS) ImGui::Text("%.0f FPS  %.1f ms  %s", fps, ms, charge);
            else ImGui::Text("%.0f FPS  %.1f ms", fps, ms);
            if (have_temps) ImGui::TextUnformatted(temps);
        }
        ImGui::End();
    } else if (have_temps) {
        ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.6f);
        if (ImGui::Begin("Temperature##counter", nullptr, flags)) ImGui::TextUnformatted(temps);
        ImGui::End();
    }
    if (have_charge && battery == BATTERY_ALONE) {
        ImGui::SetNextWindowPos(ImVec2(10, 50), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.6f);
        if (ImGui::Begin("Battery##counter", nullptr, flags)) ImGui::Text("%s", charge);
        ImGui::End();
    }
}

// Voice chat (voice.c): who is talking now, by the left edge - this player ("You") while their voice is sent, the others
// by the names the network gives them. Not a window to move or click.
static bool voice_marks() { return voice_sending() || voice_talking() > 0; }
static void draw_voice(float scale) {
    uint32_t ids[8];
    int n = voice_speakers(ids, 8);
    bool me = voice_sending();
    if (!n && !me) return;
    uint32_t ips[8];
    char names[8][33];
    int np = ldn_players(ips, names, 8);
    ImGui::SetNextWindowPos(ImVec2(10 * scale, ImGui::GetIO().DisplaySize.y * 0.35f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Voice##talking", nullptr, flags)) {
        const ImVec4 green(0.45f, 0.95f, 0.45f, 1.0f);
        if (me) ImGui::TextColored(green, "%s  %s", ">>", settings_text(config_language(), "You"));
        for (int i = 0; i < n; i++) {
            const char *name = "?";
            for (int k = 0; k < np; k++)
                if (ips[k] == ids[i] && names[k][0]) name = names[k];
            ImGui::TextColored(green, "%s  %s", "<<", name);
        }
    }
    ImGui::End();
}

// ------------------------------------------------------------------ frames (game thread)
static std::mutex g_snap_lock;  // the copy the render thread draws
static ImDrawData g_snap;
static std::atomic<uint32_t> g_disp_w, g_disp_h;
static bool g_plugins_init;
static uint64_t g_last_ns;

// The Forge window at [Application] ForgeMenuScale (k: 1 = 100%): the style's sizes and its fonts, for the window, the
// plugins' settings in it and the popups they open. Not for the rest of the frame: the settings menu has a scale of its
// own, and what plugins draw over the game (forge_onImGuiFreeRender) is placed to the game's picture. FontScaleDpi
// rather than a pushed font size, so that a plugin's own PushFont sizes grow too.
struct ForgeStyle { ImGuiStyle before, scaled; };
static void forge_scale_begin(ForgeStyle &f, float k) {
    ImGuiStyle &style = ImGui::GetStyle();
    f.before = style;
    style.ScaleAllSizes(k);
    style.FontScaleDpi *= k;
    ImGui::UpdateCurrentFontSize(0.0f);
    f.scaled = style;
}
// Back to the sizes before, but for what a plugin has changed in the style itself meanwhile (igGetStyle), which stays
static void forge_scale_end(const ForgeStyle &f) {
    static_assert(sizeof(ImGuiStyle) % 4 == 0, "the style is compared in words");
    char *now = (char *)&ImGui::GetStyle();
    const char *before = (const char *)&f.before, *scaled = (const char *)&f.scaled;
    for (size_t i = 0; i < sizeof(ImGuiStyle); i += 4)
        if (!memcmp(now + i, scaled + i, 4)) memcpy(now + i, before + i, 4);
    ImGui::UpdateCurrentFontSize(0.0f);
}

// The Forge window's size follows the scale when it changes, within the screen. The size wanted is kept beside the one
// that fitted, so that a scale tried and taken back gives the window its size back.
static float g_forge_k;  // the scale the window's size is for (0: no frame yet)
static void forge_window_rescale(float k) {  // (in the window)
    static ImVec2 wanted, given;
    if (k == g_forge_k) return;
    ImGuiWindow *w = ImGui::GetCurrentWindow();
    ImVec2 from = w->SizeFull.x == given.x && w->SizeFull.y == given.y ? wanted : w->SizeFull;
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    wanted = ImVec2(from.x * k / g_forge_k, from.y * k / g_forge_k);
    given.x = (float)(int)(std::min(wanted.x, std::max(screen.x - w->Pos.x, screen.x * 0.5f)) + 0.5f);
    given.y = (float)(int)(std::min(wanted.y, std::max(screen.y - w->Pos.y, screen.y * 0.5f)) + 0.5f);
    ImGui::SetWindowSize(given);
    g_forge_k = k;
}

static void snap_clear(void) {
    for (ImDrawList *l : g_snap.CmdLists) IM_DELETE(l);
    g_snap.CmdLists.resize(0);
    g_snap.CmdListsCount = g_snap.TotalIdxCount = g_snap.TotalVtxCount = 0;
    g_snap.Valid = false;
}

// A texture ImGui wants made whose descriptor set could not be had (VK_ERROR_OUT_OF_POOL_MEMORY: the backend's pool
// full). The backend still made its image, gave it a null set and marked it ready, and the next draw naming it
// asserts ("ImDrawCmd is referring to ImTextureData that wasn't uploaded"). Undo it and ask again next frame, by
// when textures ImGui let go of (an outgrown font atlas: freed after ImageCount frames) have freed their sets.
// VkOverlayTex: the backend's ImGui_ImplVulkan_Texture (imgui_impl_vulkan.cpp, internal to it), field for field.
#ifndef MHGU_NULL_BACKEND
struct VkOverlayTex { VkDeviceMemory memory; VkImage image; VkImageView view; VkDescriptorSet set; };
static VkDevice g_dev;
static bool tex_create_failed(ImTextureData *tex) {
    VkOverlayTex *bt = (VkOverlayTex *)tex->BackendUserData;
    if (!bt || bt->set != VK_NULL_HANDLE) return false;
    static int logged;
    if (logged++ < 8) LOG("[forge] ImGui texture %dx%d: no descriptor set free, again next frame\n", tex->Width, tex->Height);
    vkDestroyImageView(g_dev, bt->view, nullptr);
    vkDestroyImage(g_dev, bt->image, nullptr);
    vkFreeMemory(g_dev, bt->memory, nullptr);
    IM_FREE(bt);
    tex->BackendUserData = nullptr;
    tex->SetStatus(ImTextureStatus_WantCreate);
    return true;
}
#else
static bool tex_create_failed(ImTextureData *) { return false; }
#endif

// Plugins reach ImGui's textures (their mirrors, runtime/forge_imgui.c) and draw with texture references of their own.
// A texture's update rectangle is kept inside it (the backend copies that rectangle of its pixels), and a draw naming a
// texture by a bare ID (no ImTextureData) must name one of ImGui's textures (the game's pictures for plugins are registered there):
// anything else would reach the Vulkan driver as a descriptor set handle. Such a draw is left out (an empty clip, as
// draw_snap does).
static void tex_update_rect_clamp(ImTextureData *tex) {
    ImTextureRect &r = tex->UpdateRect;
    int w = tex->Width > 0 ? tex->Width : 0, h = tex->Height > 0 ? tex->Height : 0;
    if (r.x > w) r.x = (unsigned short)w;
    if (r.y > h) r.y = (unsigned short)h;
    if (r.x + r.w > w) r.w = (unsigned short)(w - r.x);
    if (r.y + r.h > h) r.h = (unsigned short)(h - r.y);
}
static void snap_texids_check(void) {
    std::vector<ImTextureID> known;
    for (ImTextureData *tex : ImGui::GetPlatformIO().Textures)
        if (tex->TexID != ImTextureID_Invalid) known.push_back(tex->TexID);
    for (ImDrawList *list : g_snap.CmdLists)
        for (ImDrawCmd &cmd : list->CmdBuffer) {
            if (cmd.UserCallback || cmd.TexRef._TexData) continue;
            if (std::find(known.begin(), known.end(), cmd.TexRef._TexID) != known.end()) continue;
            static bool told;
            if (!told) told = true, LOG("[forge] a plugin draws with texture %llx, which is none of ImGui's: left out\n",
                                        (unsigned long long)cmd.TexRef._TexID);
            cmd.ClipRect = ImVec4(0, 0, 0, 0);
        }
}

void overlay_frame(void *cpu) {
    if (!g_ready) return;
    if (!g_settings_open) { bool closed = false; settings_panel(&closed); }
    bool open = g_open, free_render = forge_plugins_have(FORGE_IMGUI_FREE_RENDER);
    uint64_t now = SDL_GetTicksNS();
    bool notice = notice_due(now);
    char line[256];
    bool chat = chat_composing(line, sizeof line);
    ImGuiIO &io = ImGui::GetIO();
    g_wants_text = open && io.WantTextInput;  // (as of the last frame; the window side reads it: runtime/textinput.c)
#ifdef __ANDROID__
    bool fps = config_show_fps() || config_show_battery() == BATTERY_ALONE || config_show_temperature() != TEMP_OFF;
#else
    bool fps = config_show_fps();
#endif
    bool voice = voice_marks();
    char update_version[64];
    float update_age = 0;
    bool update = update_notice(now, update_version, sizeof update_version, &update_age);
    if (!open && !free_render && !notice && !chat && !fps && !voice && !update) {  // (nothing to draw)
        std::lock_guard<std::mutex> l(g_snap_lock);
        if (g_snap.Valid) snap_clear();
        apply_input(io);  // (keep the queue short)
        g_last_ns = 0;
        return;
    }
    uint32_t w = g_disp_w, h = g_disp_h;
    if (!w || !h) return;
    io.DisplaySize = ImVec2((float)w, (float)h);
    io.DisplayFramebufferScale = ImVec2(1, 1);
    float scale = std::max(1.0f, h / 720.0f);  // (Forge's sizes are for the console's 720p screen)
    if (scale != g_scale) {
        ImGuiStyle &style = ImGui::GetStyle();
        style = g_base_style;
        style.ScaleAllSizes(scale);
        style.FontScaleDpi = scale;
        g_scale = scale;
    }
    io.DeltaTime = g_last_ns ? std::clamp((now - g_last_ns) / 1e9f, 1e-4f, 0.1f) : 1.0f / 30;
    g_last_ns = now;
    apply_input(io);
    if (!g_forge_k) g_forge_k = settings_panel_forge_scale() / 100.f;

    if (!g_plugins_init) {  // (Forge: right after its context is made)
        g_plugins_init = true;
        forge_imgui_init(cpu);
    }
    ImGui_ImplVulkan_NewFrame();
    settings_panel_before_frame(g_settings_open);
    ImGui::NewFrame();
    bool settings = g_settings_open;
    settings_panel(&settings);
    if (settings_panel_confirming()) settings = true;
    if (settings != g_settings_open) { g_settings_open = settings; set_open(g_forge_open); }
    if (g_forge_open) {
        bool keep = true;
        float k = settings_panel_forge_scale() / 100.0f;
        ForgeStyle normal;
        if (k != 1) forge_scale_begin(normal, k);
        ImGui::SetNextWindowPos(ImVec2(40 * scale, 40 * scale), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(std::min(420 * scale * g_forge_k, w - 80 * scale),
                                        std::min(360 * scale * g_forge_k, h - 80 * scale)), ImGuiCond_FirstUseEver);
        bool shown = ImGui::Begin("forge", &keep);
        forge_window_rescale(k);
        if (shown) {
            if (ImGui::CollapsingHeader("About Forge")) {
                ImGui::Text("Version: %s", "1.5.1");
                ImGui::SeparatorText("Developers");
                ImGui::BulletText("Fexty");
                ImGui::BulletText("jeffi2287");

                ImGui::SeparatorText("Libraries Used");
                ImGui::BulletText("devkitARM/libnx (32-bit)");
                ImGui::BulletText("NNSDK");
                ImGui::BulletText("switch-tools");
                ImGui::BulletText("iniparser");
                ImGui::BulletText("Dear ImGui");
            }
            if (ImGui::CollapsingHeader("Loaded Plugins")) {
                const char *names[FORGE_PLUGIN_LIMIT];
                int n = forge_plugin_titles(names, FORGE_PLUGIN_LIMIT);
                for (int i = 0; i < n; i++) ImGui::BulletText("%s", names[i]);
            }
            if (ImGui::CollapsingHeader("Plugin UI")) forge_imgui_run(cpu, FORGE_IMGUI_RENDER);
        }
        ImGui::End();
        if (k != 1) forge_scale_end(normal);
        if (!keep) set_open(false);
    }
    forge_imgui_run(cpu, FORGE_IMGUI_FREE_RENDER);
    if (notice) draw_notice(now, scale);
    if (chat) draw_chat(line, now, scale);
    if (fps) draw_fps(now);
    if (voice) draw_voice(scale);
    if (update) draw_update(update_age, update_version, scale);
    ImGui::Render();
    ini_save_if_wanted();

    ImDrawData *dd = ImGui::GetDrawData();
    bool tex_failed = false;
    if (dd->Textures)  // (texture uploads: on this thread, between the render thread's submissions)
        for (ImTextureData *tex : *dd->Textures)
            if (tex->Status != ImTextureStatus_OK) {
                bool create = tex->Status == ImTextureStatus_WantCreate;
                tex_update_rect_clamp(tex);
                vk_lock();
                vk_queue_lock();
                ImGui_ImplVulkan_UpdateTexture(tex);
                vk_queue_unlock();
                if (create && tex->TexID == ImTextureID_Invalid) tex_failed |= tex_create_failed(tex);
                vk_unlock();
            }
    std::lock_guard<std::mutex> l(g_snap_lock);
    snap_clear();
    if (tex_failed) return;  // (nothing drawn this frame: a draw naming a texture with no descriptor set is an assert)
    for (ImDrawList *list : dd->CmdLists) g_snap.CmdLists.push_back(list->CloneOutput());
    snap_texids_check();
    g_snap.CmdListsCount = dd->CmdListsCount;
    g_snap.TotalIdxCount = dd->TotalIdxCount;
    g_snap.TotalVtxCount = dd->TotalVtxCount;
    g_snap.DisplayPos = dd->DisplayPos;
    g_snap.DisplaySize = dd->DisplaySize;
    g_snap.FramebufferScale = dd->FramebufferScale;
    g_snap.Textures = nullptr;  // (done above)
    g_snap.Valid = true;
}

// ------------------------------------------------------------------ drawing (render thread)
static VkRenderPass g_pass;

static void vk_check(VkResult r) {
    if (r < 0) LOG("[forge] ImGui Vulkan error %d\n", (int)r);
}

void overlay_draw(VkCommandBuffer cb, const OverlayTarget *t) {
#ifndef MHGU_NULL_BACKEND
    if (!g_enabled) return;
    g_disp_w = t->width, g_disp_h = t->height;
    if (t->pass != g_pass) {  // (the window's render pass: made once, again only if the window's format changes)
        if (g_pass) {
            g_ready = false;
            ImGui_ImplVulkan_Shutdown();
        }
        ImGui_ImplVulkan_InitInfo info = {};
        info.ApiVersion = VK_API_VERSION_1_2;
        info.Instance = t->inst;
        info.PhysicalDevice = t->phys;
        info.Device = t->dev;
        info.QueueFamily = t->qfam;
        info.Queue = t->queue;
        info.PipelineCache = t->cache;
        // One set per ImGui texture: the font atlases (a new texture each time one grows or is repacked, the old one freed
        // ImageCount frames later; damage numbers at many sizes do that over and over) and the plugins' own. 16 ran out.
        info.DescriptorPoolSize = 1024;
        info.MinImageCount = 2;
        info.ImageCount = 8;  // (vertex buffers in turn: more than the frames ever in flight)
        info.PipelineInfoMain.RenderPass = t->pass;
        info.PipelineInfoMain.Subpass = 0;
        info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        info.CheckVkResultFn = vk_check;
        if (!ImGui_ImplVulkan_Init(&info)) {
            LOG("[forge] ImGui's Vulkan renderer did not start: no overlay\n");
            g_enabled = false;
            return;
        }
        g_pass = t->pass;
        g_dev = t->dev;
        g_ready = true;
    }
    std::lock_guard<std::mutex> l(g_snap_lock);
    if (g_snap.Valid && g_snap.CmdListsCount) ImGui_ImplVulkan_RenderDrawData(&g_snap, cb);
#endif
}

// ------------------------------------------------------------------ the game's pictures for plugins (runtime/gametex.c)
// An RGBA picture as an ImGui user texture: ImGui uploads it with its next frame (the loop above, dd->Textures), and a
// plugin draws it by its ID (ImDrawList_AddImage with _TexID) once it has one.
extern "C" void *overlay_user_texture(const uint8_t *rgba, int w, int h) {
    if (!ImGui::GetCurrentContext() || w <= 0 || h <= 0) return nullptr;
    ImTextureData *t = IM_NEW(ImTextureData)();
    t->Create(ImTextureFormat_RGBA32, w, h);
    memcpy(t->GetPixels(), rgba, (size_t)w * h * 4);
    t->UsedRect = {0, 0, (unsigned short)w, (unsigned short)h};
    t->UpdateRect = t->UsedRect;
    ImGui::RegisterUserTexture(t);
    return t;
}
extern "C" uint64_t overlay_user_texture_id(void *tex) {
    ImTextureData *t = (ImTextureData *)tex;
    return t && t->Status == ImTextureStatus_OK ? (uint64_t)t->TexID : 0;
}
