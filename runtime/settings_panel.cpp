#include "settings_panel.h"
#include "binding_view.h"
#include "config.h"
#include "menu_confirm.h"
#include "settings_locale.h"
#include "settings_icons.h"
#include "app_actions.h"
#include "cheats.h"
#include "overlay.h"
#include "updatecheck.h"
#include "keymap.h"
#include "modorder.h"
#include "net/net.h"
#include "net/hub_friends.h"
#include "game/addr.h"
#include "voice.h"
#include "services/saveedit.h"
#include "simbuilder.h"
#include "imgui_internal.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <strings.h>
#include <thread>
#include <vector>

namespace {
enum class View { Main, Keyboard, CloseChanges, Exit, Restart, Reset, Move, Conflicts, KeyCapture, Keybinds, PadBinds, PadCapture };
enum class Command { None, Save };
struct Row {
    std::string id, title, value;
    std::string key, help;  // its ini key (config.c g_settings; its help: config_help), or a help text of its own
    bool enabled = true, cold = false, action = false, warn = false;
    bool header = false, current = false;  // a section title (not a row to select); the choice a dropdown has now
    bool menu = false;                     // Confirm opens a dropdown of its choices
    std::function<void(int)> adjust;
    std::function<void()> activate;
};
struct Target {
    std::string id;
    ImVec2 center;
    bool enabled;
};
struct Origin {
    View view;
    std::string focus;
    float scroll;
};
// A row's choices, listed in a window of their own under it (or above it, near the bottom) while it is open: the
// controller moves in the list, Confirm picks, Back or a click elsewhere closes it
struct Dropdown {
    bool open = false, hovered = false, anchored = false;
    std::string row;  // the row it belongs to
    std::vector<std::string> names;
    int selected = 0;
    std::function<void(int)> set;
    ImRect anchor;  // that row on the screen, this frame (draw_rows)
};
struct Keyboard {
    std::string title, original, buffer;
    size_t cursor = 0, capacity = 255;
    bool upper = false, select_all = false;
    std::function<bool(const std::string &, std::string &)> commit;
    bool paste_only = false;  // (Add a cheat: Paste / Clear / Add / Cancel instead of the on-screen keys)
    std::string keys;         // the on-screen keys and what may be typed: "" all; a number's: its digits
};
struct State {
    Config draft = {}, saved = {};
    bool editing = false, floating = false, advanced = false, focus_request = true, saved_notice = false;
    int page = 0;
    View view = View::Main;
    Command command = Command::None;
    std::string focus, error;
    std::string help_row, hovered;  // the row whose help shows (the one focused or pointed at last); the one pointed at
    bool pointing = false;          // the mouse pointer is on one of the view's rows (hovered: also the focused one)
    float help_height = 0;          // room for the longest help of the tab (last frame's)
    std::vector<Target> targets;
    std::vector<Origin> origins;
    Dropdown dropdown;
    Keyboard keyboard;
    uint64_t quest_keys[HP_QUESTS_MAX] = {}, next_quest_key = 1;
    bool restore_scroll = false;
    float scroll = 0, guide_height = 0;
    int focus_scroll_frames = 0;
    ImVec2 move_start = {}, move_position = {};
    // The mouse: dragging the top of the menu moves it, the grip at its bottom right corner sizes it (custom_size,
    // 0: as tall as its rows, as wide as it is by default); either one detaches it
    ImVec2 custom_size = {}, drag_mouse = {}, drag_from = {};
    int dragging = 0;  // 1 moving, 2 sizing
    bool dragged = false;  // (the press moved the menu: the tab under it is not chosen when it lets go)
    float header_bottom = 0;  // (the top part that moves the menu, from the window's top: last frame's)
    bool position_override = false;
    int capture_bind = -1;     // the keybind (BIND_*) a key is being chosen for; -1: the chat key
    bool capture_add = false;  // the key chosen is that keybind's second, else its only one
    int leave_to = 0;               // View::Exit: 0 the desktop, 1 the launcher (mhxx-launcher)
    bool edit_hunt = false;
    int capture_pad = 0;            // the Switch button (PAD_*) a controller button is being chosen for
    uint64_t capture_pad_since = 0;  // when that began (SDL_GetTicksNS): it gives up after PAD_CAPTURE_SECONDS
    uint64_t remove_deadline = 0;
    uint32_t remove_token = 0;
    bool aspect_custom = false;      // Aspect ratio: Custom chosen (its number shown though it is one of the named ones)
} s;
std::atomic<bool> request_exit, request_back, is_dirty, is_confirming, is_capturing, capture_mouse, capture_wheel,
    capture_pointing;
// (the key pressed while a key is being chosen, or KEY_MOUSE + a mouse button; -1: none yet)
std::atomic<int> captured_key{-1};
// (the controller button pressed while one is being chosen, PAD_SRC_*; -1: none yet)
std::atomic<int> captured_pad{-1};
std::atomic<bool> is_pad_capturing;
constexpr int PAD_CAPTURE_SECONDS = 5;
const char *tr(const char *text) { return settings_text(s.draft.language, text); }
std::string fmt(const char *text, ...) {
    char buffer[512];
    va_list args;
    va_start(args, text);
    vsnprintf(buffer, sizeof buffer, tr(text), args);
    va_end(args);
    return buffer;
}
// The menu's colours ([Application] Theme, applied as it is picked): Blue, the original look; Gold, a warm panel
// where rows light up with a gold bar at their left instead of a frame, and tabs that are only their names,
// underlined; and Hunter, after the game's own windows (the item pouch) - a maroon panel with a red and green rule at
// its top and bottom, gold corners, rows split by lines and the focused one filled gold.
struct Theme {
    ImU32 panel, edge, row, row_hover, row_focus, tab, tab_active, accent, accent_bright, text, text_dim, text_off,
        warn, divider, popup;
    bool bar;         // the focused row: lit with a bar at its left (else framed)
    float rounding;   // of the window, the rows and the tabs
    bool game;        // Hunter: the game's window frame (draw_frame), lines between the rows, a filled header
    ImU32 header;     // (game: the header band's colour)
    bool xx = false;  // Double Cross: MHXX's own menus - a double gold frame with diamonds on its corners (draw_frame)
};
bool launcher_mode;  // (mhxx-launcher: settings_panel_set_launcher)
const Theme &theme() {
    // the launcher: MHXX's own menus - deep navy, gold trim, the chosen row amber
    static const Theme launcher = {IM_COL32(8, 16, 40, 222),     IM_COL32(214, 172, 86, 255),  IM_COL32(255, 255, 255, 6),
                                   IM_COL32(120, 160, 255, 28),  IM_COL32(222, 150, 40, 120),  IM_COL32(0, 0, 0, 0),
                                   IM_COL32(0, 0, 0, 0),         IM_COL32(232, 184, 86, 255),  IM_COL32(255, 216, 124, 255),
                                   IM_COL32(242, 238, 228, 255), IM_COL32(176, 186, 210, 255), IM_COL32(112, 122, 148, 255),
                                   IM_COL32(255, 124, 92, 255),  IM_COL32(214, 172, 86, 70),   IM_COL32(10, 20, 48, 250),
                                   true,                         6.f};
    if (launcher_mode) return launcher;
    // Double Cross: the launcher's look in the game, the panel less see-through (over the game, not a picture)
    static const Theme xx = {IM_COL32(8, 16, 40, 242),     IM_COL32(214, 172, 86, 255),  IM_COL32(255, 255, 255, 6),
                             IM_COL32(120, 160, 255, 28),  IM_COL32(222, 150, 40, 120),  IM_COL32(0, 0, 0, 0),
                             IM_COL32(0, 0, 0, 0),         IM_COL32(232, 184, 86, 255),  IM_COL32(255, 216, 124, 255),
                             IM_COL32(242, 238, 228, 255), IM_COL32(176, 186, 210, 255), IM_COL32(112, 122, 148, 255),
                             IM_COL32(255, 124, 92, 255),  IM_COL32(214, 172, 86, 70),   IM_COL32(10, 20, 48, 252),
                             true,                         6.f,                          false,
                             0,                            true};
    if (s.draft.menu_theme == THEME_XX) return xx;
    static const Theme blue = {IM_COL32(6, 10, 17, 250),     IM_COL32(110, 217, 255, 255), IM_COL32(23, 33, 48, 255),
                               IM_COL32(38, 71, 99, 255),    IM_COL32(41, 82, 117, 255),   IM_COL32(15, 23, 36, 255),
                               IM_COL32(46, 102, 143, 255),  IM_COL32(111, 216, 255, 255), IM_COL32(111, 216, 255, 255),
                               IM_COL32(244, 247, 252, 255), IM_COL32(178, 192, 208, 255), IM_COL32(132, 145, 160, 255),
                               IM_COL32(255, 184, 145, 255), IM_COL32(52, 72, 94, 255),    IM_COL32(13, 20, 31, 255),
                               false,                        3.f};
    static const Theme gold = {IM_COL32(34, 25, 19, 248),    IM_COL32(139, 97, 40, 255),   IM_COL32(251, 236, 206, 10),
                               IM_COL32(229, 195, 126, 28),  IM_COL32(213, 162, 79, 64),   IM_COL32(0, 0, 0, 0),
                               IM_COL32(0, 0, 0, 0),         IM_COL32(213, 162, 79, 255),  IM_COL32(247, 226, 162, 255),
                               IM_COL32(242, 216, 170, 255), IM_COL32(175, 150, 128, 255), IM_COL32(124, 107, 90, 255),
                               IM_COL32(210, 106, 80, 255),  IM_COL32(139, 97, 40, 90),    IM_COL32(42, 31, 23, 252),
                               true,                         6.f};
    static const Theme hunter = {IM_COL32(50, 25, 24, 236),    IM_COL32(0, 0, 0, 255),       IM_COL32(0, 0, 0, 0),
                                 IM_COL32(255, 255, 255, 20),  IM_COL32(176, 145, 24, 235),  IM_COL32(0, 0, 0, 0),
                                 IM_COL32(0, 0, 0, 0),         IM_COL32(236, 212, 44, 255),  IM_COL32(255, 232, 84, 255),
                                 IM_COL32(242, 238, 232, 255), IM_COL32(196, 176, 166, 255), IM_COL32(132, 112, 106, 255),
                                 IM_COL32(255, 96, 72, 255),   IM_COL32(96, 88, 88, 255),    IM_COL32(56, 28, 27, 250),
                                 false,                        0.f,                          true,
                                 IM_COL32(108, 46, 46, 255)};
    return s.draft.menu_theme == THEME_BLUE ? blue : s.draft.menu_theme == THEME_HUNTER ? hunter : gold;
}
ImVec4 vec(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
// The Mods tab: the mods folder's state (modorder.h), which is saved with the rest of the settings
#ifdef __ANDROID__
constexpr int PAGES = 12, FRIENDS_PAGE = 11, MODS_PAGE = 5, CHEATS_PAGE = 6, APP_PAGE = 7, ANDROID_PAGE = 8, SIM_PAGE = 9, TOOLS_PAGE = 10;  // (Android: the tab for its own settings)
#else
constexpr int PAGES = 11, FRIENDS_PAGE = 10, MODS_PAGE = 5, CHEATS_PAGE = 6, APP_PAGE = 7, SIM_PAGE = 8, TOOLS_PAGE = 9;
#endif
struct ScanResult {
    std::vector<std::string> names;  // (the order ModConflict's indexes are in)
    ModScan scan = {};
    std::atomic<bool> done{false};
    ~ScanResult() { modscan_free(&scan); }
};
struct Mods {
    std::vector<ModEntry> draft, saved, boot;
    bool boot_set = false;
    std::shared_ptr<ScanResult> scan;
} mods;
bool same_mods(const std::vector<ModEntry> &a, const std::vector<ModEntry> &b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].on != b[i].on || strcmp(a[i].name, b[i].name))
            return false;
    return true;
}
bool mods_dirty() { return !same_mods(mods.draft, mods.saved); }
// The Cheats tab: each cheat on or off (cheats.h), applied while the game runs when the settings are saved
struct Cheats {
    std::vector<char> draft, saved;
} cheat_tab;
bool cheats_dirty() { return cheat_tab.draft != cheat_tab.saved; }
void load_cheats() {
    cheat_tab.draft.assign(cheats_count(), 0);
    for (int i = 0; i < cheats_count(); ++i)
        cheat_tab.draft[i] = cheats_on(i);
    cheat_tab.saved = cheat_tab.draft;
}
bool mods_restart() { return !same_mods(mods.saved, mods.boot); }
void load_mods() {
    ModEntry all[MODS_MAX];
    int n = mods_installed(all, MODS_MAX);
    mods.draft.assign(all, all + n);
    mods.saved = mods.draft;
    if (!mods.boot_set) {
        mods.boot = mods.draft;
        mods.boot_set = true;
    }
    mods.scan.reset();
}
int mod_index(const std::string &name);
void rescan_mods() {
    std::vector<ModEntry> now(MODS_MAX);
    int n = mods_installed(now.data(), MODS_MAX);
    // new folders join the end (on), gone ones leave; the order and the switches of the rest stay
    std::vector<ModEntry> next;
    for (const auto &m : mods.draft)
        for (int i = 0; i < n; ++i)
            if (!strcmp(now[i].name, m.name)) {
                next.push_back(m);
                break;
            }
    mods.draft = next;
    for (int i = 0; i < n; ++i)
        if (mod_index(now[i].name) < 0) {
            now[i].on = true;  // (as at start: a mod added later loads)
            mods.draft.push_back(now[i]);
        }
    mods.scan.reset();
}
void start_scan() {
    auto result = std::make_shared<ScanResult>();
    for (const auto &m : mods.draft)
        result->names.push_back(m.name);
    std::sort(result->names.begin(), result->names.end(),
              [](const std::string &a, const std::string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
    mods.scan = result;
    std::thread([result]() {
        std::vector<std::array<char, 128>> names;
        for (const auto &n : result->names) {
            names.emplace_back();
            snprintf(names.back().data(), 128, "%s", n.c_str());
        }
        modscan_run(reinterpret_cast<const char(*)[128]>(names.data()), (int)names.size(), &result->scan);
        result->done = true;
    }).detach();
}
int mod_index(const std::string &name) {
    for (int i = 0; i < (int)mods.draft.size(); ++i)
        if (name == mods.draft[i].name)
            return i;
    return -1;
}
bool dirty();
struct GuideLayout {
    ImVec2 offset[4];
    float height = 0;
};
GuideLayout guide_layout(float width) {
    GuideLayout layout;
    float f = ImGui::GetFontSize(), x = 0, y = 0;
    const char *labels[] = {"Navigation", "Confirm", "Back", "Save"};
    for (int i = 0; i < 4; i++) {
        float item_width = f * 1.4f + ImGui::CalcTextSize(tr(labels[i])).x;
        if (x && x + item_width > width) {
            x = 0;
            y += f + ImGui::GetStyle().ItemSpacing.y;
        }
        layout.offset[i] = ImVec2(x, y);
        x += item_width + f;
    }
    layout.height = y + f;
    return layout;
}
void draw_guides(ImGuiWindow *window, const GuideLayout &layout, float top) {
    auto *draw = window->DrawList;
    ImVec2 start(window->InnerRect.Min.x + ImGui::GetStyle().WindowPadding.x, top);
    ImU32 background = ImGui::GetColorU32(ImGuiCol_WindowBg) | IM_COL32_A_MASK;
    draw->AddRectFilled(ImVec2(window->InnerRect.Min.x, top - ImGui::GetStyle().ItemSpacing.y),
                        ImVec2(window->InnerRect.Max.x, top + layout.height), background);
    const int icons[] = {SettingsIcons::Dpad, SettingsIcons::Confirm, SettingsIcons::Back, SettingsIcons::Save};
    const char *labels[] = {"Navigation", "Confirm", "Back", "Save"};
    float f = ImGui::GetFontSize();
    for (int i = 0; i < 4; i++) {
        ImVec2 pos(start.x + layout.offset[i].x, start.y + layout.offset[i].y);
        // (Save: the top face button, Y / X / triangle - Ctrl+S on the keyboard - greyed while there is nothing to save)
        SettingsIcons::draw(draw, pos, f, s.draft.button_icons, icons[i],
                            i == 3 ? 3
                                   : menu_confirm_position(config_live_menu_confirm(), overlay_face_position(0),
                                                           overlay_face_position(1), i == 2));
        draw->AddText(ImVec2(pos.x + f * 1.4f, pos.y),
                      i == 3 && !dirty() ? theme().text_off : ImGui::GetColorU32(ImGuiCol_Text), tr(labels[i]));
    }
}
bool confirmation() {
    return s.view == View::CloseChanges || s.view == View::Exit || s.view == View::Restart ||
           s.view == View::Reset;
}
bool equal(const Config &a, const Config &b) {
#define SAME(f)                                                                                              \
    if (a.f != b.f)                                                                                          \
    return false
    SAME(display_mode);
    SAME(width);
    SAME(height);
    SAME(render_w);
    SAME(render_h);
    SAME(fps);
    SAME(fsr);
    SAME(upscaler_method);
    SAME(fsr_quality);
    SAME(fsr_sharpness);
    SAME(fsr_objmotion);
    SAME(fsr_reactive);
    SAME(fsr_animsurf);
    SAME(framegen);
    SAME(vsync);
    SAME(background_fps);
    SAME(update_notice);
    SAME(shader_prewarm);
    SAME(draw_distance);
    SAME(grass_see_through);
    SAME(smooth_gradients);
    SAME(anisotropy);
    SAME(texture_dump);
    SAME(texture_pack);
    SAME(msaa);
    SAME(fxaa);
    SAME(fxaa_mode);
    SAME(face_buttons);
    SAME(stick_camera_smoothing);
    SAME(game_buttons);
    SAME(ldn_port);
    SAME(sync_small_monsters);
    SAME(bonus_content);
    SAME(village_in_hub);
    SAME(share_urgent);
    SAME(share_deviant);
    SAME(quest_hold_send);
    SAME(hub_consent);
    SAME(share_friend_code);
    SAME(friend_presence);
    SAME(friend_requests);
    SAME(auto_remove_gear);
    SAME(late_join);
    SAME(lag_compensation);
    if (strcmp(a.friend_code, b.friend_code) || strcmp(a.friend_list, b.friend_list)) return false;
    SAME(title_back_exit);
    SAME(quest_skip);
    SAME(quest_skip_online);
    SAME(mouse_sensitivity);
    SAME(aspect_ratio);
    SAME(fov);
    SAME(ui_anchor);
    SAME(korean_font);
    SAME(background_input);
    SAME(combo_window);
    SAME(volume);
    SAME(mute_in_background);
    SAME(voice_mode);
    SAME(talk_button);
    SAME(mic_volume);
    SAME(noise_suppression);
    SAME(voice_volume);
    SAME(button_icons);
    SAME(menu_theme);
    SAME(discord);
    SAME(discord_hunter);
    SAME(language);
    SAME(forge_scale);
    SAME(menu_scale);
    SAME(menu_confirm);
    SAME(confirm_exit);
    SAME(show_fps);
    SAME(menu_chord);
    SAME(gyro);
    SAME(show_battery);
    SAME(show_temperature);
    SAME(updates);
    SAME(android_driver);
    SAME(android_overlay_key);
    SAME(backups_on);
    SAME(save_backups);
    SAME(hp.village);
    SAME(hp.stagger);
    SAME(hp.quests);
    SAME(hunt_controls);
#undef SAME
    if (memcmp(a.hunt_binds, b.hunt_binds, sizeof a.hunt_binds)) return false;
    if (memcmp(a.pad_binds, b.pad_binds, sizeof a.pad_binds))
        return false;
    if (memcmp(a.binds, b.binds, sizeof a.binds))
        return false;
    if (strcmp(a.ldn_ryu_servers, b.ldn_ryu_servers) || strcmp(a.ldn_ryu_host, b.ldn_ryu_host) ||
        strcmp(a.ldn_ryu_pass, b.ldn_ryu_pass)) return false;
    if (strcmp(a.ldn_join, b.ldn_join) || strcmp(a.nickname, b.nickname) || strcmp(a.ldn_server, b.ldn_server) || strcmp(a.ldn_key, b.ldn_key) ||
        strcmp(a.chat_key, b.chat_key) || strcmp(a.talk_key, b.talk_key) || strcmp(a.save_dir, b.save_dir) || strcmp(a.save_location, b.save_location) || strcmp(a.game_dir, b.game_dir))
        return false;
    for (int n = 0; n < 4; ++n)
        if (a.hp.scale[n] != b.hp.scale[n])
            return false;
    for (int i = 0; i < a.hp.quests; ++i) {
        if (a.hp.quest[i].quest != b.hp.quest[i].quest)
            return false;
        for (int n = 0; n < 4; ++n)
            if (a.hp.quest[i].scale[n] != b.hp.quest[i].scale[n])
                return false;
    }
    return true;
}
bool dirty() { return !equal(s.draft, s.saved) || mods_dirty() || cheats_dirty(); }
bool pending_text() {
    bool editing = s.view == View::Keyboard;
    for (const auto &o : s.origins)
        editing |= o.view == View::Keyboard;
    return editing && s.keyboard.buffer != s.keyboard.original;
}
std::string quest_id(int index) { return "quest." + std::to_string(s.quest_keys[index]); }
void quest_keys() {
    for (int i = 0; i < s.draft.hp.quests; ++i)
        s.quest_keys[i] = s.next_quest_key++;
}
void focus(const std::string &id) {
    s.focus = id;
    s.focus_request = true;
}
void close_dropdown() {
    if (!s.dropdown.open)
        return;
    s.dropdown.open = false;
    focus(s.dropdown.row);
}
void push(View view, const std::string &first) {
    s.dropdown.open = false;
    auto *root = ImGui::FindWindowByName("Settings##main");
    s.origins.push_back({s.view, s.focus, root ? root->Scroll.y : 0});
    s.view = view;
    focus(first);
    s.error.clear();
    s.restore_scroll = true;
    s.scroll = 0;
    ImGui::ClearActiveID();
}
void pop() {
    s.dropdown.open = false;
    if (s.origins.empty()) {
        s.view = View::Main;
        s.focus.clear();
    } else {
        auto o = s.origins.back();
        s.origins.pop_back();
        s.view = o.view;
        focus(o.focus);
        s.scroll = o.scroll;
    }
    s.restore_scroll = true;
    s.error.clear();
    ImGui::ClearActiveID();
}
void first_page(int page) {
    s.dropdown.open = false;
    s.page = page;
    s.view = View::Main;
    s.origins.clear();
    s.focus.clear();
    s.focus_request = true;
    s.restore_scroll = true;
    s.scroll = 0;
    s.error.clear();
}
void discard() {
    s.draft = s.saved;
    mods.draft = mods.saved;
    cheat_tab.draft = cheat_tab.saved;
    quest_keys();
    s.error.clear();
    s.saved_notice = false;
}
void ask_back(bool *open) {
    if (s.dropdown.open)
        close_dropdown();
    else if (s.view != View::Main) {
        if (s.view == View::Move) {
            s.move_position = s.move_start;
            s.position_override = true;
        }
        pop();
    } else if (dirty())
        push(View::CloseChanges, "dialog.cancel");
    else
        *open = false;
}
void keyboard(const std::string &title, const std::string &initial, size_t cap,
              std::function<bool(const std::string &, std::string &)> commit, const std::string &keys = "") {
    s.keyboard = {title, initial, initial, initial.size(), cap, false, false, std::move(commit), false, keys};
    s.keyboard.select_all = !keys.empty();  // (a number: typing replaces it)
    push(View::Keyboard, "key.0");
}
void insert(const std::string &text);
void paste_box(const std::string &title, size_t cap, std::function<bool(const std::string &, std::string &)> commit) {
    s.keyboard = {title, "", "", 0, cap, false, false, std::move(commit), true};
    push(View::Keyboard, "key.paste");
}
void paste_clipboard() {
    char *clip = SDL_GetClipboardText();
    if (clip) {
        insert(clip);
        SDL_free(clip);
    }
}
void insert(const std::string &text) {
    if (s.keyboard.select_all) {
        s.keyboard.buffer.clear();
        s.keyboard.cursor = 0;
        s.keyboard.select_all = false;
    }
    if (s.keyboard.buffer.size() + text.size() > s.keyboard.capacity)
        return;
    s.keyboard.buffer.insert(s.keyboard.cursor, text);
    s.keyboard.cursor += text.size();
    s.error.clear();
}
void erase_previous() {
    if (s.keyboard.select_all) {
        s.keyboard.buffer.clear();
        s.keyboard.cursor = 0;
        s.keyboard.select_all = false;
        return;
    }
    if (!s.keyboard.cursor)
        return;
    size_t begin = s.keyboard.cursor - 1;
    while (begin && (static_cast<unsigned char>(s.keyboard.buffer[begin]) & 0xc0) == 0x80)
        --begin;
    s.keyboard.buffer.erase(begin, s.keyboard.cursor - begin);
    s.keyboard.cursor = begin;
    s.error.clear();
}
bool accept_keyboard() {
    if (!s.keyboard.commit(s.keyboard.buffer, s.error))
        return false;
    pop();
    return true;
}
// The row's choices in a dropdown under it; selected: the one it has now (-1: none of them)
void choices(const Row &row, std::vector<std::string> names, int selected, std::function<void(int)> set) {
    int first = std::clamp(selected, 0, (int)names.size() - 1);
    s.dropdown = {true, false, false, row.id, std::move(names), selected, std::move(set), {}};
    focus("choice." + std::to_string(first));
}
// What the settings table (config.c g_settings) says of a setting: does it need a restart, a number's range. ini():
// the key a row is for (its restart mark and its help)
const char *ini(const char *key) { return key; }
bool cold(const char *key) { return key && config_restart_key(key); }
// mhxx-launcher (tools/launcher): the panel shows only what takes effect at the next start (and the mods), in the
// area the launcher gives it, in the launcher's colours (theme()), never closes, and has no exit rows
ImRect launcher_area;
// The game: is mhxx-launcher next to it (Exit to launcher)?
bool launcher_present() {
#ifdef __ANDROID__
    return false;
#else
    static int have = -1;
    if (have < 0) {
        const char *base = SDL_GetBasePath();
        char path[1024];
        SDL_snprintf(path, sizeof path, "%smhxx-launcher%s", base ? base : "",
#ifdef _WIN32
                     ".exe"
#else
                     ""
#endif
        );
        have = SDL_GetPathInfo(path, NULL) ? 1 : 0;
    }
    return have == 1;
#endif
}
float lo(const char *key) { float a = 0, b = 0; config_range(key, &a, &b); return a; }
float hi(const char *key) { float a = 0, b = 0; config_range(key, &a, &b); return b; }
void keyed(Row &r, const char *key) {
    r.key = key ? key : "";
    r.cold = cold(key);
}
void add_bool(std::vector<Row> &rows, const char *id, const char *name, int *value, const char *key = nullptr) {
    Row r;
    r.id = id;
    r.title = tr(name);
    keyed(r, key);
    r.value = tr(*value ? "On" : "Off");
    r.adjust = [value](int d) { *value = d > 0 ? 1 : 0; };
    r.activate = [value]() { *value = !*value; };
    rows.push_back(std::move(r));
}
void add_choice(std::vector<Row> &rows, const char *id, const char *name, int selected,
                const std::vector<std::string> &names, std::function<void(int)> set, const char *key = nullptr) {
    Row r;
    r.id = id;
    r.title = tr(name);
    r.value = names[std::clamp(selected, 0, (int)names.size() - 1)];
    keyed(r, key);
    r.adjust = [selected, names, set](int d) { set((selected + d + (int)names.size()) % (int)names.size()); };
    Row copy = r;
    r.menu = true;
    r.activate = [copy, names, selected, set]() { choices(copy, names, selected, set); };
    rows.push_back(std::move(r));
}
void add_number(std::vector<Row> &rows, const std::string &id, const std::string &name,
                std::function<double()> get, std::function<void(double)> set, double low, double high,
                double step, bool integral, const char *key = nullptr,
                std::function<bool(double, std::string &)> check = {}) {
    char text[64];
    snprintf(text, sizeof text, integral ? "%.0f" : "%.2f", get());
    Row r;
    r.id = id;
    r.title = name;
    r.value = text;
    keyed(r, key);
    // (Confirm, a click: the number typed - left / right step it; with a mouse that was all there was, and Width
    // 1920 -> 2560 took 8 clicks of a key the player didn't know about)
    r.activate = [name, get, set, low, high, integral, check]() {
        char now[64];
        snprintf(now, sizeof now, integral ? "%.0f" : "%.2f", get());
        std::string keys = std::string("1234567890") + (integral ? "" : ".") + (low < 0 ? "-" : "");
        keyboard(name, now, 12, [set, low, high, integral, check](const std::string &typed, std::string &error) {
            char *end = nullptr;
            std::string t = typed;
            for (char &ch : t)
                if (ch == ',') ch = '.';
            double v = strtod(t.c_str(), &end);
            if (t.empty() || !end || *end || (integral && v != (double)(long long)v) || v < low || v > high) {
                error = fmt(tr(integral ? "Type a whole number from %.0f to %.0f." : "Type a number from %.2f to %.2f."),
                            low, high);
                return false;
            }
            if (check && !check(v, error)) return false;
            set(v);
            return true;
        }, keys);
    };
    r.adjust = [get, set, low, high, step, check](int d) {
        double v = std::clamp(get() + d * step, low, high);
        std::string error;
        for (int attempts = 0; attempts <= HP_QUESTS_MAX; ++attempts) {
            if (!check || check(v, error)) {
                set(v);
                break;
            }
            double next = std::clamp(v + d * step, low, high);
            if (next == v)
                break;
            v = next;
        }
    };
    rows.push_back(std::move(r));
}
void number(std::vector<Row> &r, const char *id, const char *name, int *p, int low, int high, int step = 1,
            const char *key = nullptr) {
    add_number(
        r, id, tr(name), [p]() { return (double)*p; }, [p](double v) { *p = (int)v; }, low, high, step, true,
        key);
}
// The largest window the screens can show (the Resolution rows' range): the displays' desktop sizes and fullscreen
// modes (DSR / VSR ones included), at most the file's 16384; 16384 when no display is known
void screen_max(int &w, int &h) {
    static int mw, mh;
    if (!mw) {
        int n = 0;
        SDL_DisplayID *ids = SDL_GetDisplays(&n);
        for (int i = 0; ids && i < n; ++i) {
            if (const SDL_DisplayMode *d = SDL_GetDesktopDisplayMode(ids[i]))
                mw = std::max(mw, d->w), mh = std::max(mh, d->h);
            int m = 0;
            SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(ids[i], &m);
            for (int k = 0; modes && k < m; ++k)
                mw = std::max(mw, modes[k]->w), mh = std::max(mh, modes[k]->h);
            SDL_free(modes);
        }
        SDL_free(ids);
        if (mw < 320 || mh < 180)
            mw = mh = 16384;
        mw = std::min(mw, 16384), mh = std::min(mh, 16384);
    }
    w = mw, h = mh;
}
void number(std::vector<Row> &r, const std::string &id, const std::string &name, float *p, float low,
            float high, float step, const char *key = nullptr) {
    add_number(
        r, id, name, [p]() { return (double)*p; }, [p](double v) { *p = (float)v; }, low, high, step, false,
        key);
}
// A section's title between the rows (not selectable)
void header(std::vector<Row> &rows, const std::string &id, const std::string &title) {
    Row r;
    r.id = id;
    r.title = title;
    r.header = true;
    r.enabled = false;
    rows.push_back(std::move(r));
}
// A gap between groups of rows (a header without a title)
void spacer(std::vector<Row> &rows, const std::string &id) { header(rows, id, ""); }
void action(std::vector<Row> &rows, const std::string &id, const std::string &name, std::function<void()> fn,
            bool enabled = true) {
    Row r;
    r.id = id;
    r.title = name;
    r.action = true;
    r.activate = std::move(fn);
    r.enabled = enabled;
    rows.push_back(std::move(r));
}
// A text setting (a char array of the draft, size bytes) typed on the on-screen keyboard; shown: its row's value
void text(std::vector<Row> &rows, const char *id, const char *name, char *field, size_t size, const std::string &shown,
          const char *key) {
    size_t at = (size_t)(field - (char *)&s.draft);
    Row r;
    r.id = id;
    r.title = tr(name);
    r.value = shown;
    keyed(r, key);
    r.activate = [name, at, size]() {
        keyboard(tr(name), (char *)&s.draft + at, size - 1, [at, size](const std::string &typed, std::string &error) {
            Config temp = s.draft;
            SDL_strlcpy((char *)&temp + at, typed.c_str(), size);
            char why[512];
            if (!config_validate(&temp, why, sizeof why)) {
                error = settings_text(s.draft.language, why);
                return false;
            }
            s.draft = temp;
            return true;
        });
    };
    rows.push_back(std::move(r));
}
// The hub server and key being edited, checked on request (runtime/net/ldn.c); the value: the server's last known
// state, from the check or from the game's own searches and hubs
void hub_check(std::vector<Row> &rows) {
    int ms = -1, hubs = -1;
    std::string state;
    switch (ldn_hub_status(s.draft.ldn_server, s.draft.ldn_key, s.draft.hub_consent, &ms, &hubs)) {
    case HUB_CHECKING: state = tr("Checking..."); break;
    case HUB_OFF: state = tr("Off"); break;
    case HUB_ONLINE:
        state = hubs >= 0 ? fmt("Online, %d ms, %d hub(s)", ms, hubs) : ms >= 0 ? fmt("Online, %d ms", ms) : tr("Online");
        break;
    case HUB_NOT_FOUND: state = tr("Not found"); break;
    case HUB_UNREACHABLE: state = tr("Unreachable"); break;
    case HUB_LOST: state = tr("Connection lost"); break;
    case HUB_NO_ANSWER: state = tr("No answer"); break;
    case HUB_BUSY: state = tr("Busy"); break;
    case HUB_VERSION: state = tr("Other version"); break;
    case HUB_REFUSED: state = tr("Refused"); break;
    case HUB_NO_CONSENT: state = tr("Not agreed"); break;
    default: state = tr("Not checked"); break;
    }
    Row r;
    r.id = "server.check";
    r.title = tr("Check hub server");
    r.help = tr("Asks the hub server above whether it answers, with the matchmaking key above: how long it takes, and how many hubs it lists.");
    r.value = state;
    r.activate = []() { ldn_hub_check(s.draft.ldn_server, s.draft.ldn_key, s.draft.hub_consent); };
    rows.push_back(std::move(r));
}
// The keybinds' rows (config.h BIND_*): what each is called
const char *const bind_titles[BINDS] = {"Move forward", "Move back", "Move left", "Move right", "Walk", "A", "B", "X",
                                        "Y", "L", "R", "ZL", "ZR", "Plus", "Minus", "D-pad up", "D-pad down",
                                        "D-pad left", "D-pad right", "Left stick click", "Right stick click",
                                        "Item left", "Item right"};
// What else a key (or KEY_MOUSE + a mouse button) does: one of the recomp's own keys (keymap.h), a keybind other than
// skip, or (for a keybind's) the chat key; nullptr: nothing
const char *key_use(int code, int skip) {
    if (const char *use = code < KEY_MOUSE ? key_reserved(code) : nullptr)
        return tr(use);
    for (int i = 0; i < BINDS; i++)
        for (int k = 0; k < BIND_KEYS; k++)
            if (i != skip && s.draft.binds[i][k] == code)
                return tr(bind_titles[i]);
    if (skip != -1 && code == (int)SDL_GetScancodeFromName(s.draft.chat_key))
        return tr("Chat key");
    if (skip != -2 && s.draft.voice_mode == 2 && code == (int)SDL_GetScancodeFromName(s.draft.talk_key))
        return tr("Talk key");
    return nullptr;
}
// Choosing a key: for a keybind (BIND_*, add: its second key), the chat key (-1) or the talk key (-2)
void capture(int bind, bool add) {
    s.capture_bind = bind;
    s.capture_add = add;
    captured_key = -1;
    push(View::KeyCapture, "capture.cancel");
}
// The key that opens a line of chat; red when something else already uses it
void chat_key_row(std::vector<Row> &rows) {
    Row r;
    r.id = "chat.key";
    r.title = tr("Chat key");
    keyed(r, ini("ChatKey"));
    SDL_Scancode key = SDL_GetScancodeFromName(s.draft.chat_key);
    r.value = key != SDL_SCANCODE_UNKNOWN ? s.draft.chat_key : tr("None");
    if (const char *use = key != SDL_SCANCODE_UNKNOWN ? key_use((int)key, -1) : nullptr) {
        r.value += std::string(" (") + tr("in use:") + " " + use + ")";
        r.warn = true;
    }
    r.activate = []() { capture(-1, false); };
    rows.push_back(std::move(r));
}
// The Keybinds submenu: a row per keybind (its keys; red where one does something else too), the chat key
void keybind_rows(std::vector<Row> &r) {
    for (int i = 0; i < BINDS; i++) {
        if (i == BIND_MOVE_UP)
            header(r, "bind.movement", tr("Movement"));
        if (i == BIND_A)
            header(r, "bind.buttons", tr("Buttons"));
        if (i == BIND_ITEM_LEFT)
            header(r, "bind.items", tr("Item bar"));
        Row row;
        row.id = "bind." + std::to_string(i);
        row.title = tr(bind_titles[i]);
        for (int k = 0; k < BIND_KEYS; k++) {
            int code = s.draft.binds[i][k];
            if (!code)
                continue;
            row.value += (row.value.empty() ? "" : ", ") + std::string(config_key_name(code));
            if (const char *use = key_use(code, i)) {
                row.value += std::string(" (") + tr("in use:") + " " + use + ")";
                row.warn = true;
            }
        }
        if (row.value.empty())
            row.value = tr("None");
        Row copy = row;
        row.menu = true;
        row.activate = [copy, i]() {
            bool one = s.draft.binds[i][0] && !s.draft.binds[i][1];
            std::vector<std::string> names = {tr("Set key")};
            if (one)
                names.push_back(tr("Add a second key"));
            names.push_back(tr("None"));
            choices(copy, names, -1, [i, one](int v) {
                if (v == (one ? 2 : 1))
                    s.draft.binds[i][0] = s.draft.binds[i][1] = 0;
                else
                    capture(i, v == 1);
            });
        };
        r.push_back(std::move(row));
    }
    header(r, "bind.other", tr("Chat"));
    chat_key_row(r);
    action(r, "bind.reset", tr("Reset keybinds"), []() {
        Config f = config_defaults();
        memcpy(s.draft.binds, f.binds, sizeof f.binds);
        SDL_strlcpy(s.draft.chat_key, f.chat_key, sizeof s.draft.chat_key);
    });
    action(r, "bind.back", tr("Back"), []() { pop(); });
}
// The Controller buttons submenu ([Controller], config.h PAD_*): a row per Switch button, the controller button that
// presses it. The buttons are named as Button icons draws them (Xbox, Switch, PlayStation), with the face buttons'
// place too.
const char *const pad_titles[PAD_BINDS] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "Plus", "Minus", "D-pad up",
                                           "D-pad down", "D-pad left", "D-pad right", "Left stick click",
                                           "Right stick click"};
const char *const pad_ini_keys[PAD_BINDS] = {"PadA", "PadB", "PadX", "PadY", "PadL", "PadR", "PadZL", "PadZR",
                                             "PadPlus", "PadMinus", "PadDpadUp", "PadDpadDown", "PadDpadLeft",
                                             "PadDpadRight", "PadLeftStickClick", "PadRightStickClick"};
// The controller's button names (PAD_SRC_SOUTH..), as the controller in use calls them (else as Button icons draws
// them): 0 Xbox and others, 1 Nintendo, 2 PlayStation
std::vector<std::string> pad_source_names() {
    static const char *const names[3][PAD_SRCS - PAD_SRC_SOUTH] = {
        {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Menu", "View", "D-pad up", "D-pad down", "D-pad left",
         "D-pad right", "LS", "RS", "Paddle 1", "Paddle 2", "Paddle 3", "Paddle 4", "Share", "Touchpad"},
        {"B", "A", "Y", "X", "L", "R", "ZL", "ZR", "+", "-", "D-pad up", "D-pad down", "D-pad left", "D-pad right",
         "L stick", "R stick", "Paddle 1", "Paddle 2", "Paddle 3", "Paddle 4", "Capture", "Touchpad"},
        {"Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "Options", "Share", "D-pad up",
         "D-pad down", "D-pad left", "D-pad right", "L3", "R3", "Paddle 1", "Paddle 2", "Paddle 3", "Paddle 4",
         "Mic", "Touchpad"}};
    int layout = host_pad_layout();
    if (layout < 0)
        layout = std::clamp(s.draft.button_icons, 0, 2);
    std::vector<std::string> v = {tr("Default"), tr("None")};
    for (int i = 0; i < PAD_SRCS - PAD_SRC_SOUTH; i++)
        v.push_back(tr(names[layout][i]));
    return v;
}
// MHGU binding_view uses SDL button numbers plus 0x2000, with two extra axis codes.
// Keep MHXX's persisted PAD_SRC values and the existing capture/validation path.
static int pad_code(int source) {
    static constexpr int codes[] = {
        SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x40, 0x41, SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK,
        SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2,
        SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, SDL_GAMEPAD_BUTTON_MISC1, SDL_GAMEPAD_BUTTON_TOUCHPAD};
    static_assert(sizeof codes / sizeof *codes == PAD_SRCS - PAD_SRC_SOUTH);
    return source >= PAD_SRC_SOUTH && source < PAD_SRCS ? 0x2000 + codes[source - PAD_SRC_SOUTH] : 0;
}

static int *draft_pad() { return s.edit_hunt ? s.draft.hunt_binds : s.draft.pad_binds; }
int effective_pad(int button) {
    int src = draft_pad()[button];
    if (src != PAD_SRC_DEFAULT) return src;
    if (button <= PAD_Y && (s.draft.face_buttons == FACE_POSITION || host_pad_layout() == 1))
        button ^= 1;
    return PAD_SRC_SOUTH + button;
}

static bool binding_picture(float available_height) {
    bool pad = s.view == View::PadCapture;
    if (!pad && (s.view != View::KeyCapture || s.capture_bind < 0)) return false;
    std::map<int, std::vector<BVAction>> actions;
    std::vector<int> selected;
    auto add = [&](int code, int index, const char *label, bool active) {
        if (!code) return;
        actions[code].push_back({index, label, active});
        if (active) selected.push_back(code);
    };
    if (pad) {
        for (int i = 0; i < PAD_BINDS; ++i)
            add(pad_code(effective_pad(i)), i, tr(pad_titles[i]), i == s.capture_pad);
    } else {
        for (int i = 0; i < BINDS; ++i)
            for (int key : s.draft.binds[i]) add(key, i, tr(bind_titles[i]), i == s.capture_bind);
    }
    std::vector<BVInput> inputs;
    for (auto &it : actions)
        inputs.push_back({it.first, it.second.data(), (int)it.second.size(), it.second.size() > 1});
    const Theme &t = theme();
    BVParams params;
    params.scheme = pad ? BV_CONTROLLER : BV_KEYBOARD;
    params.inputs = inputs.data();
    params.n_inputs = (int)inputs.size();
    params.selected_list = selected.data();
    params.n_selected = (int)selected.size();
    params.capturing = true;
    params.time_s = (float)ImGui::GetTime();
    params.font_px = ImGui::GetFontSize();
    params.colors = bv_colors_from(t.panel, t.text_dim, t.text, t.text_dim, t.accent, t.accent_bright, t.warn,
                                   IM_COL32(120, 240, 170, 255));
    params.click_hint = tr("Select an input to assign it.");
    params.max_height = std::max(params.font_px * 8, available_height);
    float room = ImGui::GetContentRegionAvail().x;
    if (room < 160) return false;
    float width = bv_fit_width(params, room);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (room - width) * .5f);
    BVResult hit = bv_draw("##bindview", width, bv_height(params, width), params);
    if (hit.clicked && !hit.reserved) {
        if (pad) {
            for (int src = PAD_SRC_SOUTH; src < PAD_SRCS; ++src)
                if (pad_code(src) == hit.clicked) captured_pad = src;
        } else captured_key = hit.clicked;
    }
    return ImGui::IsItemHovered();
}

void capture_pad(int pad) {
    s.capture_pad = pad;
    s.capture_pad_since = SDL_GetTicksNS();
    captured_pad = -1;
    captured_key = -1;
    push(View::PadCapture, "padcap.cancel");
}
// The Controller buttons submenu: a row per Switch button, the controller button that presses it (red where another
// row has that button too). Confirm: press the button to use, Default or None.
void padbind_rows(std::vector<Row> &r) {
    std::vector<std::string> names = pad_source_names();
    header(r, "pad.buttons", tr("Switch button"));
    for (int i = 0; i < PAD_BINDS; i++) {
        Row row;
        row.id = "pad." + std::to_string(i);
        row.title = tr(pad_titles[i]);
        keyed(row, s.edit_hunt ? (std::string(ini("Hunt")) + pad_ini_keys[i]).c_str() : pad_ini_keys[i]);
        int src = std::clamp(draft_pad()[i], 0, (int)names.size() - 1);
        row.value = names[src];
        if (src >= PAD_SRC_SOUTH)
            for (int j = 0; j < PAD_BINDS; j++)
                if (j != i && draft_pad()[j] == src) {
                    row.value += std::string(" (") + tr("in use:") + " " + tr(pad_titles[j]) + ")";
                    row.warn = true;
                    break;
                }
        Row copy = row;
        row.menu = true;
        row.activate = [copy, i]() {
            choices(copy, {tr("Press a button"), tr("Default"), tr("None")}, -1, [i](int v) {
                if (v == 0)
                    capture_pad(i);
                else
                    draft_pad()[i] = v == 1 ? PAD_SRC_DEFAULT : PAD_SRC_NONE;
            });
        };
        r.push_back(std::move(row));
    }
    action(r, "pad.reset", tr("Reset controller buttons"), []() {
        Config f = config_defaults();
        memcpy(draft_pad(), f.pad_binds, sizeof f.pad_binds);
    });
    action(r, "pad.back", tr("Back"), []() { pop(); });
}
void reset_section() {
    Config f = config_defaults(), &c = s.draft;
    switch (s.page) {
    case 0:
        c.display_mode = f.display_mode;
        c.width = f.width;
        c.height = f.height;
        c.render_w = f.render_w;
        c.render_h = f.render_h;
        c.aspect_ratio = f.aspect_ratio;
        c.fov = f.fov;
        c.ui_anchor = f.ui_anchor;
        c.korean_font = f.korean_font;
        break;
    case 1:
        c.fsr = f.fsr;
        c.upscaler_method = f.upscaler_method;
        c.fsr_quality = f.fsr_quality;
        c.fsr_sharpness = f.fsr_sharpness;
        c.fsr_objmotion = f.fsr_objmotion;
        c.fsr_reactive = f.fsr_reactive;
        c.fsr_animsurf = f.fsr_animsurf;
        c.framegen = f.framegen;
        c.show_fps = f.show_fps;
        c.show_battery = f.show_battery;
        c.show_temperature = f.show_temperature;
        c.fps = f.fps;
        c.vsync = f.vsync;
        c.background_fps = f.background_fps;
        c.shader_prewarm = f.shader_prewarm;
        c.draw_distance = f.draw_distance;
        c.grass_see_through = f.grass_see_through;
        c.smooth_gradients = f.smooth_gradients;
        c.anisotropy = f.anisotropy;
        c.texture_dump = f.texture_dump;
        c.texture_pack = f.texture_pack;
        c.msaa = f.msaa;
        c.fxaa = f.fxaa;
        c.fxaa_mode = f.fxaa_mode;
        c.volume = f.volume;
        c.mute_in_background = f.mute_in_background;
        break;
    case 2:
        c.face_buttons = f.face_buttons;
        c.stick_camera_smoothing = f.stick_camera_smoothing;
        c.game_buttons = f.game_buttons;
        c.background_input = f.background_input;
        c.menu_chord = f.menu_chord;
        c.gyro = f.gyro;
        c.combo_window = f.combo_window;
        c.mouse_sensitivity = f.mouse_sensitivity;
        SDL_strlcpy(c.chat_key, f.chat_key, sizeof c.chat_key);
        memcpy(c.binds, f.binds, sizeof c.binds);
        c.hunt_controls = f.hunt_controls;
        memcpy(c.hunt_binds, f.hunt_binds, sizeof c.hunt_binds);
        memcpy(c.pad_binds, f.pad_binds, sizeof c.pad_binds);
        break;
    case 3:
        c.late_join = f.late_join;
        c.lag_compensation = f.lag_compensation;
        c.auto_remove_gear = f.auto_remove_gear;
        c.ldn_port = f.ldn_port;
        c.ldn_ryu_servers[0] = c.ldn_ryu_host[0] = c.ldn_ryu_pass[0] = 0;
        SDL_strlcpy(c.ldn_join, f.ldn_join, sizeof c.ldn_join);
        SDL_strlcpy(c.nickname, f.nickname, sizeof c.nickname);
        SDL_strlcpy(c.ldn_server, f.ldn_server, sizeof c.ldn_server);
        SDL_strlcpy(c.ldn_key, f.ldn_key, sizeof c.ldn_key);
        c.discord = f.discord;
        c.discord_hunter = f.discord_hunter;
        break;
    case 4:
        c.sync_small_monsters = f.sync_small_monsters;
        c.village_in_hub = f.village_in_hub;
        c.share_urgent = f.share_urgent;
        c.share_deviant = f.share_deviant;
        c.quest_hold_send = f.quest_hold_send;
        c.hub_consent = f.hub_consent;
        c.hp = f.hp;
        quest_keys();
        break;
    case FRIENDS_PAGE:
        c.share_friend_code = c.friend_presence = c.friend_requests = 0;
        break;
    case MODS_PAGE:
        c.forge_scale = f.forge_scale;
        for (auto &m : mods.draft)
            m.on = m.name[0] != '_';
        std::sort(mods.draft.begin(), mods.draft.end(),
                  [](const ModEntry &a, const ModEntry &b) { return strcasecmp(a.name, b.name) < 0; });
        break;
    case CHEATS_PAGE:
        for (int i = 0; i < (int)cheat_tab.draft.size(); ++i)
            cheat_tab.draft[i] = 1;
        break;
#ifdef __ANDROID__
    case ANDROID_PAGE:
        SDL_strlcpy(c.save_dir, f.save_dir, sizeof c.save_dir);
        SDL_strlcpy(c.game_dir, f.game_dir, sizeof c.game_dir);
        break;
#endif
    case APP_PAGE:
        c.language = f.language;
        c.menu_theme = f.menu_theme;
        c.menu_scale = f.menu_scale;
        c.menu_confirm = f.menu_confirm;
        SDL_strlcpy(c.save_location, f.save_location, sizeof c.save_location);
        c.backups_on = f.backups_on;
        c.save_backups = f.save_backups;
        c.button_icons = f.button_icons;
        c.update_notice = f.update_notice;
        c.confirm_exit = f.confirm_exit;
        c.title_back_exit = f.title_back_exit;
        c.quest_skip = f.quest_skip;
        c.quest_skip_online = f.quest_skip_online;
        c.updates = f.updates;
        c.bonus_content = f.bonus_content;
        break;
    }
    pop();
}
// Suggested order: the mods that replace each other's files keep their places among the mods that are on, with the
// ones that change the most files first and the small tweaks last, so a tweak wins over an overhaul.
std::vector<ModEntry> suggested_mods() {
    std::vector<ModEntry> order = mods.draft;
    auto result = mods.scan;
    if (!result || !result->done)
        return order;
    std::vector<int> slots;
    std::vector<std::string> involved;
    for (int i = 0; i < (int)order.size(); ++i) {
        if (!order[i].on)
            continue;
        for (int k = 0; k < result->scan.nconflicts; ++k) {
            const ModConflict &c = result->scan.conflicts[k];
            if (!c.replaced)
                continue;
            const std::string &a = result->names[c.a], &b = result->names[c.b];
            int ia = mod_index(a), ib = mod_index(b);
            if (ia >= 0 && ib >= 0 && mods.draft[ia].on && mods.draft[ib].on && (order[i].name == a || order[i].name == b)) {
                slots.push_back(i);
                involved.push_back(order[i].name);
                break;
            }
        }
    }
    auto files = [&](const std::string &name) {
        auto at = std::find(result->names.begin(), result->names.end(), name);
        return at == result->names.end() ? 0 : result->scan.files[at - result->names.begin()];
    };
    std::stable_sort(involved.begin(), involved.end(),
                     [&](const std::string &a, const std::string &b) { return files(a) > files(b); });
    for (size_t k = 0; k < slots.size(); ++k)
        snprintf(order[slots[k]].name, sizeof order[slots[k]].name, "%s", involved[k].c_str());
    return order;
}
// One row per pair of mods that are on and change the same file or archive entry; selecting it picks the one used
void conflict_rows(std::vector<Row> &r) {
    auto result = mods.scan;
    if (!result || !result->done)
        return;
    for (int k = 0; k < result->scan.nconflicts; ++k) {
        const ModConflict &c = result->scan.conflicts[k];
        if (!c.replaced)  // (archives whose changes are combined are not a problem)
            continue;
        int ia = mod_index(result->names[c.a]), ib = mod_index(result->names[c.b]);
        if (ia < 0 || ib < 0 || !mods.draft[ia].on || !mods.draft[ib].on)
            continue;
        if (ia > ib)
            std::swap(ia, ib);
        const char *first = mods.draft[ia].name, *second = mods.draft[ib].name;
        std::string text = fmt("%s and %s both change %d file(s); %s is used", first, second, c.replaced, second);
        std::string a = first, b = second;
        action(r, "mods.conflict." + std::to_string(k), text, []() {});
        {  // select it to choose which of the two is used: that one moves below the other
            Row &row = r.back();
            Row copy = row;
            copy.title = tr("Which mod is used?");
            row.menu = true;
            row.activate = [copy, a, b]() {
                choices(copy, {fmt("Use %s", a.c_str()), fmt("Use %s", b.c_str())}, 1, [a, b](int v) {
                    int ia = mod_index(a), ib = mod_index(b), win = v ? ib : ia, lose = v ? ia : ib;
                    if (ia < 0 || ib < 0 || win > lose)
                        return;
                    ModEntry moved = mods.draft[win];
                    mods.draft.erase(mods.draft.begin() + win);
                    mods.draft.insert(mods.draft.begin() + lose, moved);  // (the loser is now one place earlier)
                    s.saved_notice = false;
                });
            };
        }
    }
}
// "Add a cheat": a text box to paste one into (Ctrl+V); Accept checks it, adds it to cheats/added.txt and turns it on
void add_cheat() {
    paste_box(tr("Copy a cheat (its [Name] line and its codes), then Paste and Add."), 65536,
             [](const std::string &text, std::string &error) {
                 int before = cheats_count();
                 char err[256];
                 if (!cheats_add(text.c_str(), err, sizeof err)) {
                     error = tr(err);
                     return false;
                 }
                 for (int i = before; i < cheats_count(); ++i) {  // (on, and running from the next frame)
                     cheat_tab.draft.push_back(1);
                     cheat_tab.saved.push_back(1);
                 }
                 return true;
             });
}
void cheat_rows(std::vector<Row> &r) {
    action(r, "cheats.add", tr("Add a cheat"), []() { add_cheat(); });
    r.back().help = tr("Paste a cheat code (Atmosphere format, as for Ryujinx). It is saved in cheats/added.txt and turns on right away.");
    header(r, "cheats.header", tr("Cheats"));
    if (cheat_tab.draft.empty())
        action(r, "cheats.none", tr("No cheats found in the cheats folder"), []() {});
    for (int i = 0; i < (int)cheat_tab.draft.size(); ++i) {
        Row row;
        row.id = "cheat." + std::to_string(i);
        row.title = cheats_name(i);
        row.help = cheats_file(i);
        if (cheats_master(i)) {
            row.value = tr("Always on");
            row.enabled = false;
        } else {
            row.value = tr(cheat_tab.draft[i] ? "On" : "Off");
            row.adjust = [i](int d) {
                cheat_tab.draft[i] = d > 0;
                s.saved_notice = false;
            };
            row.activate = [i]() {
                cheat_tab.draft[i] = !cheat_tab.draft[i];
                s.saved_notice = false;
            };
        }
        r.push_back(std::move(row));
    }
}
void mods_rows(std::vector<Row> &r) {
    if (!mods.scan)
        start_scan();
    auto result = mods.scan;  // (the scan thread fills it; `done` says when)
    if (mods.draft.empty())
        action(r, "mods.none", tr("No mods found in the mods folder"), []() {});
    for (int i = 0; i < (int)mods.draft.size(); ++i) {
        std::string name = mods.draft[i].name;
        bool on = mods.draft[i].on, clash = false;
        if (on && result->done)
            for (int k = 0; k < result->scan.nconflicts && !clash; ++k) {
                const ModConflict &c = result->scan.conflicts[k];
                if (!c.replaced || (result->names[c.a] != name && result->names[c.b] != name))
                    continue;
                int other = mod_index(result->names[result->names[c.a] == name ? c.b : c.a]);
                clash = other >= 0 && mods.draft[other].on;
            }
        Row row;
        row.id = "mod." + name;
        row.title = name;
        row.value = std::string(tr(on ? "On" : "Off")) + (clash ? " !" : "");
        row.cold = true;
        auto set_on = [name](bool v) {
            int at = mod_index(name);
            if (at >= 0 && mods.draft[at].on != v) {
                mods.draft[at].on = v;
                s.saved_notice = false;
            }
        };
        row.adjust = [set_on](int d) { set_on(d > 0); };
        Row copy = row;
        row.menu = true;
        row.activate = [copy, name, on, set_on]() {
            auto move = [name](int d) {
                int at = mod_index(name), to = at + d;
                if (at >= 0 && to >= 0 && to < (int)mods.draft.size()) {
                    std::swap(mods.draft[at], mods.draft[to]);
                    s.saved_notice = false;
                }
            };
            choices(copy, {tr(on ? "Turn off" : "Turn on"), tr("Move up"), tr("Move down")}, -1,
                    [set_on, move, on](int v) {
                        if (v == 0)
                            set_on(!on);
                        else
                            move(v == 1 ? -1 : 1);
                    });
        };
        r.push_back(std::move(row));
    }
    header(r, "mods.header", tr("Load order"));  // (the rows below are not mods)
    if (!result->done) {
        action(r, "mods.scanning", tr("Checking for conflicts..."), []() {});
    } else {
        std::vector<Row> found;
        conflict_rows(found);
        if (found.empty())
            action(r, "mods.clear", tr("No conflicts found"), []() {});
        else {
            action(r, "mods.conflicts", fmt("Mods change the same files (%d): select to review", (int)found.size()),
                   []() { push(View::Conflicts, ""); });
            r.back().value = "!";
        }
    }
    auto order = suggested_mods();
    action(
        r, "mods.suggest", tr("Apply suggested order"),
        [order]() {
            mods.draft = order;
            s.saved_notice = false;
        },
        !same_mods(order, mods.draft));
    action(r, "mods.rescan", tr("Rescan mods"), []() { rescan_mods(); });
}
// The Save tools tab (services/saveedit.c): Palicoes and charms into the save, on the title screen only
struct CharmDraft {
    int src = 3, first = 0, v1 = 1, second = -1, v2 = 1, slots = 0;
} charm;
std::string tool_message;
std::vector<int> skill_values(const SaveEditSkill &k) {
    std::vector<int> v;
    for (int i = k.hi; i >= k.lo; --i)
        if (i) v.push_back(i);
    return v;
}
// The distribution Palicoes (bonus/DLC_CATS.js, services/saveedit.c), by support type for Palico expeditions: a
// type opens to its Palicoes, each picked or not, then the picked ones go into the special hire list
std::set<int> dist_pick;
int dist_open = -1;
void dist_rows(std::vector<Row> &r, bool live) {
    static const char *TYPES[8] = {"카리스마", "파이트", "가드", "어시스트", "회복", "폭탄", "수집", "야수"};
    header(r, "tools.dist", "배포 냥이 (몬냥대용, 경향별)");
    int n = saveedit_dist_count();
    if (n <= 0) {
        action(r, "tools.dist.none", "배포 냥이 데이터가 없어요 (bonus 폴더의 DLC_CATS.js)", []() {}, false);
        r.back().help = "SilverJolteon의 MHXX/MHGU Save Manager(silverjolteon.github.io/MHGU/save-manager)의 scripts/DLC_CATS.js를 "
                        "게임 폴더의 bonus 폴더에 두면 그 안의 일본판 배포 냥이를 여기서 고를 수 있어요.";
        return;
    }
    struct Cat { int i, type, number; std::string name, own; };
    static std::vector<Cat> cats;
    if ((int)cats.size() != n) {
        cats.clear();
        for (int i = 0; i < n; i++) {
            char name[96], own[256];
            int type = 0, number = 0;
            if (saveedit_dist_info(i, name, sizeof name, &type, own, sizeof own, &number)) cats.push_back({i, type, number, name, own});
        }
    }
    uint8_t listed[SPECIAL_SLOTS_MAX];
    bool hired[256] = {};
    int free_places = 0, nlisted = saveedit_dist_listed(listed, &free_places, hired);
    auto in_list = [&](int number) {
        for (int k = 0; k < nlisted; k++)
            if (listed[k] == number) return true;
        return false;
    };
    for (int t = 0; t < 8; t++) {
        int count = 0, picked = 0;
        for (auto &c : cats)
            if (c.type == t) count++, picked += dist_pick.count(c.i);
        if (!count) continue;
        bool open = dist_open == t;
        action(r, fmt("tools.dist.t%d", t), fmt("%s %s (%d마리%s)", open ? "-" : "+", TYPES[t], count,
                                                 picked ? fmt(", %d 고름", picked).c_str() : ""),
               [t]() { dist_open = dist_open == t ? -1 : t; });
        if (!open) continue;
        action(r, fmt("tools.dist.all%d", t), picked == count ? "   이 경향 전부 풀기" : "   이 경향 전부 고르기", [t, picked, count]() {
            for (auto &c : cats)
                if (c.type == t) {
                    if (picked == count) dist_pick.erase(c.i);
                    else dist_pick.insert(c.i);
                }
        });
        for (auto &c : cats) {
            if (c.type != t) continue;
            int i = c.i;
            std::string line = fmt("   [%s] %s", dist_pick.count(i) ? "O" : " ", c.name.c_str());
            if (!c.own.empty()) line += " · " + c.own;
            if (hired[c.number]) line += " (고용함)";
            else if (in_list(c.number)) line += " (목록에 있음)";
            action(r, fmt("tools.dist.c%d", i), line, [i]() {
                if (!dist_pick.erase(i)) dist_pick.insert(i);
            });
        }
    }
    int picks = (int)dist_pick.size();
    auto change = [](bool take) {
        std::vector<int> which(dist_pick.begin(), dist_pick.end());
        char msg[512];
        if (saveedit_dist_change(which.data(), (int)which.size(), take, msg, sizeof msg)) dist_pick.clear();
        tool_message = msg;
    };
    action(r, "tools.dist.add", nlisted >= 0 ? fmt("고른 냥이 %d마리 특별 고용에 넣기 (빈칸 %d)", picks, free_places) : fmt("고른 냥이 %d마리 특별 고용에 넣기", picks),
           [change]() { change(false); }, live && picks > 0);
    r.back().help = "CONTINUE로 들어간 뒤 마을에서 넣으면 바로 특별 고용에 나와요 (저장하면 남아요). 목록은 50칸이고, 고용한 냥이의 칸은 "
                    "저장한 뒤부터 다시 써요.";
    action(r, "tools.dist.take", fmt("고른 냥이 %d마리 특별 고용에서 빼기", picks), [change]() { change(true); }, live && picks > 0);
    r.back().help = "아직 고용하지 않은 냥이를 목록에서 빼서 칸을 비워요. 언제든 다시 넣을 수 있어요.";
}
void tool_rows(std::vector<Row> &r) {
    bool ready = saveedit_ready(), title = saveedit_at_title(), live = !title && saveedit_in_game();
    if (!ready) {
        action(r, "tools.none", tr("The game's tables could not be read"), []() {});
        return;
    }
    if (!title && !live)
        action(r, "tools.title", tr("Go back to the title screen (before choosing a save) to use these"), []() {});
    if (!tool_message.empty()) action(r, "tools.message", tool_message, []() {});
    header(r, "tools.palico", tr("Distribution Palicoes"));
    int have = title || live ? saveedit_dlc_palicos_present() : -1;
    action(r, "tools.dlc", tr(have > 0 ? "DLC Palicoes are already in the save" : "Add DLC1-DLC5 Palicoes (skills a normal Palico can't learn)"),
           []() {
               char msg[512];
               saveedit_add_dlc_palicos(msg, sizeof msg);
               tool_message = msg;
           },
           (title && have == 0) || live);
    r.back().help = tr("Five level 1 Palicoes, copies of a distribution Palico in your save, that know every skill no normal Palico can learn (collaboration and event skills), so they can pass them on. The save is backed up first.");
    {
        if (title || live)
            action(r, "tools.dlc_repair", "DLC 냥이 고치기 (스킬 10칸으로, 모자란 DLC6 넣기: 그래야 다른 헌터에게 보내져요)", [title]() {
                char msg[512], file[512] = "";
                bool ok = saveedit_live_dlc_palicos_repair(msg, sizeof msg);
                if (title) {  // (the file too: the hired ones are read from it at CONTINUE)
                    saveedit_dlc_palicos_repair(file, sizeof file);
                    if (ok) snprintf(msg + strlen(msg), sizeof msg - strlen(msg), " / 세이브: %s", file);
                    else snprintf(msg, sizeof msg, "%s", file);
                }
                tool_message = msg;
            });
    }
    dist_rows(r, live);
    header(r, "tools.charm", tr("Charm (only ones the game can make)"));
    CharmDraft &c = charm;
    const SaveEditSkill *one = nullptr, *two = nullptr;
    int n1 = saveedit_skills(c.src, 0, &one), n2 = saveedit_skills(c.src, 1, &two);
    if (n1 <= 0) return;
    c.first = std::clamp(c.first, 0, n1 - 1);
    if (!saveedit_second_chance(c.src) || n2 <= 0 || c.second >= n2 || (c.second >= 0 && two[c.second].tree == one[c.first].tree))
        c.second = -1;
    auto v1s = skill_values(one[c.first]);
    if (std::find(v1s.begin(), v1s.end(), c.v1) == v1s.end()) c.v1 = v1s.front();
    std::vector<int> v2s;
    if (c.second >= 0) {
        v2s = skill_values(two[c.second]);
        if (std::find(v2s.begin(), v2s.end(), c.v2) == v2s.end()) c.v2 = v2s.front();
    }
    int kinds[4];
    int mask = saveedit_charm_slots(c.src, c.first, c.v1, c.second, c.v2, kinds);
    std::vector<int> slot_list;
    for (int n = 0; n < 4; n++)
        if (mask >> n & 1) slot_list.push_back(n);
    if (!(mask >> c.slots & 1) && !slot_list.empty()) c.slots = slot_list.back();
    std::vector<std::string> names;
    for (int k = 0; k < 4; k++) names.push_back(saveedit_source_name(k));
    add_choice(r, "charm.src", "Appraised from", c.src, names, [](int v) { charm.src = v; });
    names.clear();
    for (int i = 0; i < n1; i++) names.push_back(saveedit_tree_name(one[i].tree));
    add_choice(r, "charm.first", "Skill 1", c.first, names, [](int v) { charm.first = v; });
    names.clear();
    for (int v : v1s) names.push_back(fmt("%+d", v));
    int at = (int)(std::find(v1s.begin(), v1s.end(), c.v1) - v1s.begin());
    add_choice(r, "charm.v1", "Points", at, names, [v1s](int i) { charm.v1 = v1s[i]; });
    if (saveedit_second_chance(c.src) && n2 > 0) {
        std::vector<int> ids{-1};
        names = {tr("None")};
        for (int i = 0; i < n2; i++)
            if (two[i].tree != one[c.first].tree) ids.push_back(i), names.push_back(saveedit_tree_name(two[i].tree));
        at = (int)(std::find(ids.begin(), ids.end(), c.second) - ids.begin());
        add_choice(r, "charm.second", "Skill 2", at, names, [ids](int i) { charm.second = ids[i]; });
        if (c.second >= 0) {
            names.clear();
            for (int v : v2s) names.push_back(fmt("%+d", v));
            at = (int)(std::find(v2s.begin(), v2s.end(), c.v2) - v2s.begin());
            add_choice(r, "charm.v2", "Points", at, names, [v2s](int i) { charm.v2 = v2s[i]; });
        }
    }
    names.clear();
    for (int n : slot_list) names.push_back(std::to_string(n));
    at = (int)(std::find(slot_list.begin(), slot_list.end(), c.slots) - slot_list.begin());
    if (!slot_list.empty())
        add_choice(r, "charm.slots", "Slots", at, names, [slot_list](int i) { charm.slots = slot_list[i]; });
    std::string what = slot_list.empty() ? "" : saveedit_kind_name(kinds[c.slots]);
    action(r, "charm.add", fmt("Put %s in the item box", what.c_str()),
           []() {
               char msg[512];
               saveedit_add_charm(charm.src, charm.first, charm.v1, charm.second, charm.v2, charm.slots, msg, sizeof msg);
               tool_message = msg;
           },
           (title || live) && !slot_list.empty());
    r.back().help = tr("Only choices the game's own charm appraisal can produce are offered (its tables and its slot odds). The save is backed up first.");
}
// The Build simulator tab (simbuilder.cpp): the skills wanted -> armor, decorations, a charm; the result goes to
// the lower screen's wishlist, its decorations too, and its charm (one the game can make) to the Save tools tab
const std::vector<std::pair<int, const char *>> SIM_CLASSES = {{0, "대검"}, {7, "태도"}, {1, "한손검"}, {11, "쌍검"}, {2, "해머"},
    {12, "수렵피리"}, {3, "랜스"}, {9, "건랜스"}, {8, "슬래시액스"}, {14, "차지액스"}, {13, "조충곤"}, {6, "라이트보우건"},
    {4, "헤비보우건"}, {10, "활"}};
struct SimUi {
    bool tried = false;
    int cls = -1, range = 0, selected = 0;  // range: 0 what the save's progress can make, 1 everything
    std::vector<sim::Target> targets;
    std::string error, message;
    std::set<std::string> done;  // (results already put in the game: not twice)
} sim_ui;
void info(std::vector<Row> &r, const std::string &id, const std::string &title, const std::string &value) {
    Row x;
    x.id = id;
    x.title = title;
    x.value = value;
    r.push_back(std::move(x));
}
// The skills as players say them: the activated skill's name (약점 특효), its tree (통격) and points after it;
// the usual ones first
const char *SIM_COMMON[] = {"공격", "달인", "통격", "회심 강화", "장인", "연마사", "차지 단축", "청각보호", "풍압", "내진",
    "회피 성능", "회피 거리", "체술", "기력 회복", "가드 성능", "가드 강화", "버섯식사", "내서", "내한", "한랭 적응", "염열 적응",
    "장전 속도", "속사", "통상탄 강화", "관통탄 강화", "산탄 강화", "반동", "속성 회심", "체력", "회복 속도", "기척"};
struct SimPick { int tree, at; std::string label; };
// What players usually start from for each weapon (tree, points): filled in when the weapon changes, to edit
const std::map<int, std::vector<sim::Target>> SIM_RECOMMENDED = {
    {0, {{40, 10}, {18, 10}, {71, 10}, {75, 10}, {77, 10}}},   // 대검: 발도술【기】 공격 약특 초회심 집중
    {7, {{35, 10}, {71, 10}, {70, 15}, {75, 10}, {18, 10}}},   // 태도
    {1, {{35, 10}, {71, 10}, {70, 15}, {75, 10}, {18, 10}}},   // 한손검
    {11, {{35, 10}, {71, 10}, {70, 15}, {75, 10}, {82, 10}}},  // 쌍검
    {2, {{87, 10}, {35, 10}, {71, 10}, {70, 15}, {77, 10}}},   // 해머
    {12, {{89, 10}, {35, 10}, {71, 10}, {75, 10}, {70, 10}}},  // 수렵피리
    {3, {{85, 15}, {86, 10}, {35, 10}, {18, 15}}},             // 랜스
    {9, {{90, 10}, {85, 10}, {35, 10}, {18, 10}}},             // 건랜스
    {8, {{35, 10}, {71, 10}, {70, 15}, {75, 10}, {18, 10}}},   // 슬래시액스
    {14, {{85, 15}, {35, 15}, {90, 10}, {18, 15}}},            // 차지액스
    {13, {{35, 10}, {71, 10}, {70, 15}, {75, 10}, {18, 10}}},  // 조충곤
    {6, {{48, 10}, {71, 10}, {70, 15}, {75, 10}, {45, 10}}},   // 라이트보우건
    {4, {{49, 10}, {71, 10}, {70, 15}, {46, 10}, {75, 10}}},   // 헤비보우건
    {10, {{48, 10}, {71, 10}, {70, 15}, {75, 10}, {77, 10}}},  // 활
};
void sim_recommend(int cls) {
    auto it = SIM_RECOMMENDED.find(cls);
    sim_ui.targets = it == SIM_RECOMMENDED.end() ? std::vector<sim::Target>{} : it->second;
    sim_ui.selected = 0;
}
const std::vector<SimPick> &sim_picks() {
    static std::vector<SimPick> list;
    if (!list.empty()) return list;
    std::vector<SimPick> common, rest;
    for (auto &k : sim::skills()) {
        if (k.id <= 0) continue;
        std::set<std::string> seen;
        bool is_common = false;
        for (const char *c : SIM_COMMON) is_common |= k.name == c;
        std::vector<sim::Tier> tiers = k.tiers;
        std::sort(tiers.begin(), tiers.end(), [](auto &a, auto &b) { return a.at < b.at; });
        for (auto &t : tiers) {
            if (t.at <= 0 || !seen.insert(t.name).second) continue;
            std::string label = t.name + (t.name == k.name ? "" : " · " + k.name) + " " + std::to_string(t.at);
            (is_common ? common : rest).push_back({k.id, t.at, label});
        }
    }
    auto order = [](const std::string &n) {
        for (size_t i = 0; i < sizeof SIM_COMMON / sizeof *SIM_COMMON; i++)
            if (n == SIM_COMMON[i]) return (int)i;
        return 999;
    };
    std::stable_sort(common.begin(), common.end(), [&](const SimPick &a, const SimPick &b) {
        return order(sim::skill(a.tree)->name) < order(sim::skill(b.tree)->name);
    });
    std::sort(rest.begin(), rest.end(), [](const SimPick &a, const SimPick &b) { return a.label < b.label; });
    for (auto &x : common) x.label = "* " + x.label;
    list = common;
    list.insert(list.end(), rest.begin(), rest.end());
    return list;
}
std::string tier_name(const sim::Skill &k, int at) {
    for (auto &t : k.tiers)
        if (t.at == at) return t.name + " (" + std::to_string(at) + ")";
    return std::to_string(at);
}
void sim_rows(std::vector<Row> &r) {
    SimUi &u = sim_ui;
    if (!sim::loaded() && !u.tried) {
        u.tried = true;
        if (!sim::load(u.error)) {}
        else u.error.clear();
    }
    if (!sim::loaded()) {
        action(r, "sim.error", u.error.empty() ? "장비 데이터를 불러오지 못했어요" : u.error, []() {});
        action(r, "sim.retry", "다시 불러오기", []() { sim_ui.tried = false; });
        return;
    }
    if (u.cls < 0) {
        u.cls = sim::save_class() >= 0 ? sim::save_class() : 0;
        sim_recommend(u.cls);
    }
    if (!u.message.empty()) action(r, "sim.message", u.message, []() {});
    std::vector<std::string> names;
    int at = 0;
    for (size_t i = 0; i < SIM_CLASSES.size(); i++) {
        names.push_back(SIM_CLASSES[i].second);
        if (SIM_CLASSES[i].first == u.cls) at = (int)i;
    }
    add_choice(r, "sim.cls", "무기 종류", at, names, [](int v) {
        sim_ui.cls = SIM_CLASSES[v].first;
        sim_recommend(sim_ui.cls);
    });
    r.back().help = "무기를 바꾸면 그 무기의 추천 스킬로 목표가 채워져요. 아래에서 빼거나 바꾸세요.";
    int pv = sim::progress_village(), ph = sim::progress_hub();
    auto hub_star = [](int h) { return h <= 7 ? std::to_string(h) + "성" : "G" + std::to_string(h - 7) + "성"; };
    add_choice(r, "sim.range", "장비", u.range,
               {pv ? "지금 만들 수 있는 것 (마을 " + std::to_string(pv) + "성 · 집회소 " + hub_star(std::max(1, ph)) + ")" : "지금 만들 수 있는 것", "전체 (G급까지)"},
               [](int v) { sim_ui.range = v; });
    header(r, "sim.targets", "목표 스킬");
    for (size_t i = 0; i < u.targets.size(); i++) {
        const sim::Skill *k = sim::skill(u.targets[i].tree);
        if (!k) continue;
        std::vector<int> ats;
        std::vector<std::string> tn;
        int cur = 0;
        for (auto &t : k->tiers)
            if (t.at > 0 && std::find(ats.begin(), ats.end(), t.at) == ats.end()) {
                if (t.at == u.targets[i].at) cur = (int)ats.size();
                ats.push_back(t.at), tn.push_back(tier_name(*k, t.at));
            }
        tn.push_back("목표에서 빼기");
        std::string shown = k->name;
        for (auto &t : k->tiers)
            if (t.at == u.targets[i].at) shown = t.name == k->name ? k->name : t.name + " (" + k->name + ")";
        add_choice(r, ("sim.t." + std::to_string(k->id)).c_str(), shown.c_str(), cur, tn, [i, ats](int v) {
            if (v >= (int)ats.size()) sim_ui.targets.erase(sim_ui.targets.begin() + i);
            else sim_ui.targets[i].at = ats[v];
        });
        r.back().title = shown;
    }
    names = {"고르기 (* 자주 쓰는 스킬)"};
    std::vector<SimPick> picks{{0, 0, ""}};
    for (auto &x : sim_picks()) {
        bool have = false;
        for (auto &t : u.targets) have |= t.tree == x.tree;
        if (!have) names.push_back(x.label), picks.push_back(x);
    }
    if (u.targets.size() < 8)
        add_choice(r, "sim.add", "목표 스킬 추가", 0, names, [picks](int v) {
            if (v <= 0) return;
            sim_ui.targets.push_back({picks[v].tree, picks[v].at});
        });
    bool busy = sim::searching();
    action(r, "sim.search", busy ? "찾는 중…" : "조합 찾기", []() {
        std::string e;
        sim::load(e);  // (the save again: what the game saved since)
        sim::Options o;
        o.cls = sim_ui.cls;
        int pv = sim::progress_village(), ph = sim::progress_hub();
        o.rarity = 10;
        if (sim_ui.range == 0 && pv) o.village = pv, o.hub = std::max(1, ph);
        o.suggest_charm = true;
        o.targets = sim_ui.targets;
        sim_ui.selected = 0;
        sim_ui.message.clear();
        sim::search(o);
    }, !busy && !u.targets.empty());
    std::string st = sim::status();
    auto res = sim::results();
    if (!st.empty()) header(r, "sim.status", st);
    for (size_t i = 0; i < res.size(); i++) {
        const sim::Result &x = res[i];
        std::string t = (i == (size_t)u.selected ? "▶ " : "") + std::string("후보 ") + std::to_string(i + 1);
        std::string v = (x.missing ? "부족 " + std::to_string(x.missing) + "점" : "목표 달성") + " · 새 방어구 " + std::to_string(x.new_armor) +
                        (x.build.charm.src >= 0 ? " · 호석 추가" : "");
        Row row;
        row.id = "sim.r." + std::to_string(i);
        row.title = t;
        row.value = v;
        row.activate = [i]() { sim_ui.selected = (int)i; };
        r.push_back(std::move(row));
    }
    if (res.empty() || u.selected >= (int)res.size()) return;
    const sim::Result &x = res[u.selected];
    const sim::Build &b = x.build;
    header(r, "sim.detail", "후보 " + std::to_string(u.selected + 1) + " 자세히");
    const sim::Weapon *w = b.weapon_cls >= 0 ? sim::weapon(b.weapon_cls, b.weapon_id) : nullptr;
    info(r, "sim.d.w", "무기", w ? w->name + " (장착 중)" : "없음 (다른 무기 종류: 슬롯 0으로 계산)");
    const char *parts[] = {"머리", "몸통", "팔", "허리", "다리"};
    for (int j = 0; j < 5; j++) {
        const sim::Armor *a = sim::armor(j + 1, b.armor[j]);
        std::string when;
        if (a && !sim::owns_armor(j + 1, a->id)) {
            when = sim::unlock_text(sim::armor_key(j + 1, a->id), sim::progress_village(), std::max(1, sim::progress_hub()));
            if (!when.empty()) when = " (" + when + ")";
        }
        info(r, "sim.d.a" + std::to_string(j), parts[j], a ? a->name + (sim::owns_armor(j + 1, a->id) ? " · 보유" : " · 새로 만들기" + when) : "없음");
    }
    info(r, "sim.d.c", "호석", !b.has_charm ? "없음" : sim::charm_text(b.charm) + (b.charm.src >= 0 ? " · " + std::string(saveedit_kind_name(b.charm.kind)) + " (등록하면 장비 상자에 바로)" : b.charm.owned ? " · 상자에 있음" : " · 장착 중"));
    std::map<int, int> used;
    for (auto &d : b.decos)
        for (int id : d) used[id]++;
    std::string decos;
    for (auto &[id, n] : used) {
        const sim::Deco *d = sim::deco(id);
        decos += (decos.empty() ? "" : ", ") + (d ? d->name : std::to_string(id)) + " ×" + std::to_string(n);
    }
    info(r, "sim.d.d", "장식주", decos.empty() ? "없음" : decos);
    std::string good, bad;
    for (auto &a : x.active) (a.bad ? bad : good) += ((a.bad ? bad : good).empty() ? "" : ", ") + a.name;
    info(r, "sim.d.s", "발동 스킬", good.empty() ? "없음" : good);
    header(r, "sim.act", "등록");
    action(r, "sim.wish", "찜하기 등록 (하단 찜 목록)", [x]() { sim::wish_build(x, sim_ui.message); });
    bool in_game = saveedit_in_game();
    std::string key = std::to_string(u.selected) + sim::status();
    bool decos_done = u.done.count("d" + key) > 0, charm_done = u.done.count("c" + key) > 0;
    action(r, "sim.decos", decos_done ? "장식주를 넣었어요" : "필요 장식주 등록 (아이템 상자에 바로)", [x, key]() {
        std::vector<int> ids, counts;
        for (auto &[id, n] : x.decos_needed) ids.push_back(id), counts.push_back(n - sim::deco_available(id));
        char msg[512];
        if (saveedit_live_add_items(ids.data(), counts.data(), (int)ids.size(), msg, sizeof msg)) sim_ui.done.insert("d" + key);
        sim_ui.message = msg;
    }, in_game && !decos_done && !x.decos_needed.empty());
    action(r, "sim.charmreg", charm_done ? "호석을 만들었어요" : "필요 호석 등록 (장비 상자에 바로)", [x, key]() {
        const sim::Charm &c = x.build.charm;
        char msg[512];
        if (saveedit_live_add_charm(c.src, c.first, c.v1, c.second, c.v2, c.slots, msg, sizeof msg)) sim_ui.done.insert("c" + key);
        sim_ui.message = msg;
    }, in_game && !charm_done && x.build.charm.src >= 0);
    if (!in_game) info(r, "sim.ingame", "호석·장식주 넣기", "게임에 들어간 뒤(마을에서) 할 수 있어요");
}
static std::string friend_label(const char *code) {
    return fmt("%.4s-%.4s-%.4s-%.4s", code, code + 4, code + 8, code + 12);
}

static bool change_friend(const std::string &typed, bool remove, std::string &error) {
    char code[17];
    if (!hub_normalize(typed.c_str(), code) || !strcmp(code, s.draft.friend_code)) {
        error = tr("Enter another player's 16-character code.");
        return false;
    }
    std::string list = std::string(" ") + s.draft.friend_list + " ";
    size_t pos = list.find(std::string(" ") + code + " ");
    if (pos != std::string::npos) {
        if (!remove) { error = tr("Already on your list."); return false; }
        list.erase(pos, 17);
    } else if (!remove) {
        if (list.size() > 2) list.insert(list.size() - 1, " ");
        list.insert(list.size() - 1, code);
    }
    list = list.size() <= 2 ? "" : list.substr(1, list.size() - 2);
    if (list.size() >= sizeof s.draft.friend_list) { error = tr("Friend list full."); return false; }
    SDL_strlcpy(s.draft.friend_list, list.c_str(), sizeof s.draft.friend_list);
    return true;
}

static void friend_rows(std::vector<Row> &r) {
    Config &c = s.draft;
    char own[17];
    DuoLobby lobby = {};
    duo_lobby_status(&lobby);
    if (lobby.host) {
        action(r, "friends.lock", tr(lobby.locked ? "Allow new hunters" : "Lock hub to new hunters"),
               [lobby] { duo_lock_hub(lobby.session, !lobby.locked); });
        for (int i = 0; i < lobby.guests; i++) {
            auto guest = lobby.guest[i];
            bool ready = s.remove_token == guest.token && SDL_GetTicks() < s.remove_deadline;
            std::string title = tr(ready ? "Press again to remove" : "Remove from hub");
            action(r, "remove." + std::to_string(guest.ip), title + "  " + guest.name, [lobby, guest, ready] {
                if (ready && guest.token == s.remove_token && SDL_GetTicks() < s.remove_deadline) {
                    s.remove_deadline = 0;
                    duo_remove_guest(lobby.session, guest.ip, guest.token);
                } else {
                    s.remove_token = guest.token;
                    s.remove_deadline = SDL_GetTicks() + 4000;
                }
            });
        }
    }
    if (!hub_normalize(c.friend_code, own)) {
        action(r, "friends.create", tr("Create my Duo code"), [] { hub_new_code(s.draft.friend_code); });
    } else {
        header(r, "friends.mine", std::string(tr("My Duo code")) + "   " + friend_label(own));
        add_bool(r, "friends.share", "Share code in hubs", &c.share_friend_code, ini("ShareFriendCode"));
        r.back().help = tr("After Save, share your public code with everyone in each hub. Codes do not verify identity. No server lookup.");
    }
    if (hub_normalize(c.friend_code, own)) {
        add_bool(r, "friends.presence", "Online friends and invitations", &c.friend_presence, ini("FriendPresence"));
        r.back().help = tr("After Save, send my code and saved codes to the hub server. Only mutual friends see my status. Requires hub consent and a compatible server.");
        if (c.friend_presence) {
            add_bool(r, "friends.requests", "Send and receive friend requests", &c.friend_requests, ini("FriendRequests"));
            r.back().help = tr("Share your code with saved contacts as a request. Both players need this setting. Save to accept.");
            const char *status = !c.hub_consent ? "Hub consent required" : !*c.friend_list && !c.friend_requests ? "Add a friend first" :
                lobby.status == DUO_UNAVAILABLE ? "Friends unavailable on this server" :
                lobby.status == DUO_READY ? "Friend status updated" : "Waiting for server or saved settings";
            header(r, "friends.status", tr(status));
        }
    }
    action(r, "friends.add", tr("Add by Duo code"), [] {
        keyboard(tr("Add by Duo code"), "", 24, [](const std::string &typed, std::string &error) {
            return change_friend(typed, false, error);
        });
    });
    HubFriend peers[HUB_RECENT];
    int count = hub_friends_list(peers);
    std::set<std::string> saved;
    header(r, "friends.saved", tr("Saved codes"));
    std::string list = c.friend_list;
    for (size_t i = 0; i < list.size();) {
        size_t end = list.find(' ', i);
        char code[17];
        bool valid = hub_normalize(list.substr(i, end - i).c_str(), code);
        i = end == std::string::npos ? list.size() : end + 1;
        if (!valid || !saved.insert(code).second) continue;
        std::string id = code;
        action(r, "friend." + id, friend_label(code), [id] { change_friend(id, true, s.error); });
        r.back().help = tr("Select to remove this code. Save to apply.");
        const DuoPeer *peer = nullptr;
        if (c.friend_presence && c.hub_consent)
            for (int j = 0; j < lobby.count; ++j)
                if (id == lobby.peers[j].code && lobby.peers[j].online) peer = &lobby.peers[j];
        if (peer) r.back().value = tr(peer->invited ? "Invited you" : peer->hosting ? "Hosting a hub" : "Online");
        for (int j = 0; j < count; ++j)
            if (id == peers[j].code && peers[j].present)
                r.back().value = std::string(tr("In this hub")) + "  " + peers[j].name;
        if (peer && lobby.host && !lobby.locked) {
            action(r, "invite." + id, tr(peer->sent ? "Cancel invitation" : "Invite to my hub"),
                   [id] { duo_friend_action(id.c_str(), true); });
            r.back().help = tr("Invite one friend for 90 seconds. A new invitation replaces the previous one.");
        } else if (peer && peer->hosting && !lobby.host) {
            action(r, "find." + id, tr(peer->selected ? "Clear hub filter" : "Find this hub"),
                   [id] { duo_friend_action(id.c_str(), false); });
            r.back().help = tr("For 60 seconds, use the in-game hub search to find only this hub. Normal entry rules apply.");
        }
    }
    if (saved.empty()) header(r, "friends.empty", tr("None"));
    static std::set<std::string> ignored;
    if (c.hub_consent && c.friend_presence && c.friend_requests && lobby.status == DUO_READY) {
        for (int i = 0; i < lobby.pending; ++i) {
            std::string id = lobby.requests[i];
            if (saved.count(id) || ignored.count(id)) continue;
            action(r, "accept." + id, std::string(tr("Accept friend request")) + "  " + friend_label(id.c_str()),
                   [id] { change_friend(id, false, s.error); });
            action(r, "ignore." + id, tr("Ignore until restart"), [id] { ignored.insert(id); });
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        header(r, pass ? "friends.recent" : "friends.here", pass ? tr("Recent players this session") : tr("In this hub"));
        bool any = false;
        for (int j = 0; j < count; ++j) {
            std::string id = peers[j].code;
            if (peers[j].present != (pass == 0) || saved.count(id)) continue;
            any = true;
            action(r, "peer." + id, friend_label(id.c_str()), [id] { change_friend(id, false, s.error); });
            r.back().value = peers[j].name;
            r.back().help = tr("Select to add this code. Save to apply.");
        }
        if (!any) header(r, pass ? "recent.none" : "here.none", tr("None"));
    }
}

std::vector<Row> main_rows() {
    std::vector<Row> r;
    Config &c = s.draft;
    switch (s.page) {
    case 0:
        add_choice(
            r, "display.mode", "Window mode", c.display_mode,
            {tr("Windowed"), tr("Fullscreen"), tr("Borderless")}, [](int v) { c.display_mode = v; }, ini("Mode"));
        add_choice(
            r, "display.auto", "Screen resolution", !c.width ? 0 : 1, {tr("Desktop"), tr("Custom")},
            [](int v) {
                s.draft.width = v ? 1920 : 0;
                s.draft.height = v ? 1080 : 0;
            },
            ini("Resolution"));
        if (c.width) {
            int sw, sh;
            screen_max(sw, sh);
            number(r, "display.width", "Width", &c.width, 320, sw, 80, ini("Resolution"));
            number(r, "display.height", "Height", &c.height, 180, sh, 45, ini("Resolution"));
        }
        add_choice(
            r, "render.auto", "Render resolution", !c.render_w ? 0 : 1, {tr("Auto"), tr("Custom")},
            [](int v) {
                s.draft.render_w = v ? 1920 : 0;
                s.draft.render_h = v ? 1080 : 0;
            },
            ini("RenderResolution"));
        if (c.render_w) {
            number(r, "render.width", "Width", &c.render_w, 320, 16384, 80, ini("RenderResolution"));
            number(r, "render.height", "Height", &c.render_h, 180, 16384, 45, ini("RenderResolution"));
        }
        {  // Auto, the usual shapes by name ("21:9", not 2.33), or Custom: a number typed (width / height)
            static const struct { const char *name; float aspect; } shapes[] = {
                {"16:9", 16.f / 9}, {"16:10", 16.f / 10}, {"21:9", 21.f / 9}, {"32:9", 32.f / 9}, {"4:3", 4.f / 3}};
            const int n = (int)(sizeof shapes / sizeof *shapes);
            int sel = n + 1;
            if (c.aspect_ratio == 0) s.aspect_custom = false;  // (Reset: back to Auto)
            if (!s.aspect_custom) {
                if (c.aspect_ratio == 0) sel = 0;
                for (int i = 0; i < n; i++)
                    if (fabsf(c.aspect_ratio - shapes[i].aspect) < 0.005f) sel = i + 1;
            }
            std::vector<std::string> names = {tr("Auto")};
            for (const auto &sh : shapes) names.push_back(sh.name);
            names.push_back(tr("Custom"));
            add_choice(
                r, "aspect", "Aspect ratio", sel, names,
                [n](int v) {
                    s.aspect_custom = v == n + 1;
                    if (s.aspect_custom) {
                        if (!s.draft.aspect_ratio) s.draft.aspect_ratio = 16.f / 9;
                    } else {
                        s.draft.aspect_ratio = v ? shapes[v - 1].aspect : 0;
                    }
                },
                ini("AspectRatio"));
            if (sel == n + 1)
                number(r, "aspect.custom", tr("Width / height"), &c.aspect_ratio, lo("AspectRatio"), hi("AspectRatio"), .05f,
                       ini("AspectRatio"));
        }
        number(r, "fov", tr("Field of view"), &c.fov, lo("FOV"), hi("FOV"), .05f, ini("FOV"));
        add_choice(
            r, "anchor", "HUD anchor", c.ui_anchor - 1, {"16:9", "21:9", "32:9", tr("Edges")},
            [](int v) { c.ui_anchor = v + 1; }, ini("UIAnchor"));
        // (XX has too many screens to fix one by one: the wider anchors are offered as they are)
        if (c.ui_anchor != UI_CENTER)
            header(r, "anchor.note", tr("Experimental: some screens (the Palico expedition map, for one) break. Set 16:9 if a screen looks wrong."));
        add_choice(
            r, "koreanfont", "Korean font", c.korean_font, {"Paperlogy", tr("Korean patch's")},
            [](int v) { c.korean_font = v; }, ini("KoreanFont"));
        r.back().help = tr("With the Korean patch: its Hangul drawn again, sharp, from the font Paperlogy (the MHGU Korean patch's). Takes effect at the next start.");
        break;
    case 1:
        header(r, "audio.header", tr("Audio"));
        number(r, "volume", "Volume (%)", &c.volume, (int)lo("Volume"), (int)hi("Volume"), 1, ini("Volume"));
        add_bool(r, "mutebg", "Mute in background", &c.mute_in_background, ini("MuteInBackground"));
        header(r, "voice.header", tr("Voice chat"));
        add_choice(r, "voice.mode", "Voice chat", c.voice_mode, {tr("Off"), tr("Always"), tr("Push to talk")},
                   [](int v) { c.voice_mode = v; }, ini("VoiceChat"));
        if (c.voice_mode == 2) {
            Row k;  // (chosen as the chat key is: KeyCapture, its bind -2)
            k.id = "voice.key";
            k.title = tr("Talk key");
            keyed(k, ini("TalkKey"));
            SDL_Scancode key = SDL_GetScancodeFromName(c.talk_key);
            k.value = key != SDL_SCANCODE_UNKNOWN ? c.talk_key : tr("None");
            if (const char *use = key != SDL_SCANCODE_UNKNOWN ? key_use((int)key, -2) : nullptr) {
                k.value += std::string(" (") + tr("in use:") + " " + use + ")";
                k.warn = true;
            }
            k.activate = []() { capture(-2, false); };
            r.push_back(std::move(k));
            add_choice(r, "voice.button", "Talk button", c.talk_button,
                       {tr("None"), tr("Share / Capture"), "Paddle 1", "Paddle 2", "Paddle 3", "Paddle 4", tr("Touchpad"),
                        tr("Back / View"), tr("Left stick click"), tr("Right stick click")},
                       [](int v) { c.talk_button = v; }, ini("TalkButton"));
        }
        number(r, "voice.mic", "Mic volume (%)", &c.mic_volume, (int)lo("MicVolume"), (int)hi("MicVolume"), 5, ini("MicVolume"));
        add_bool(r, "voice.noise", "Noise suppression", &c.noise_suppression, ini("NoiseSuppression"));
        r.back().help = tr("Takes fans, keyboards and the room's noise out of your microphone before it is sent. Hear it with the microphone test.");
        number(r, "voice.volume", "Voice volume (%)", &c.voice_volume, (int)lo("VoiceVolume"), (int)hi("VoiceVolume"), 5,
               ini("VoiceVolume"));
        {  // what the microphone hears, packed and unpacked as it will be sent, back at once; its level as a bar
            Row t;
            t.id = "voice.test";
            t.title = tr("Mic test");
            t.help = tr("Plays back what your microphone hears, as the other players will hear it, with its level. Confirm "
                        "again to stop; closing the menu stops it too.");
            if (voice_test_on()) {
                voice_preview(c.mic_volume, c.voice_volume);
                int bars = (int)(voice_mic_level() * 12.0f + 0.5f);
                if (bars > 12) bars = 12;
                t.value = std::string(tr("On")) + "  " + std::string(bars, '|') + std::string(12 - bars, '.');
            } else {
                t.value = *voice_error() ? tr(voice_error()) : tr("Off");
                t.warn = *voice_error() != 0;
            }
            t.activate = []() { voice_test(!voice_test_on()); };
            r.push_back(std::move(t));
        }
        {  // the other players now in the network: each one's volume here (or muted), until the game closes
            uint32_t ips[8];
            char names[8][33];
            int n = ldn_players(ips, names, 8);
            static const int steps[] = {0, 25, 50, 75, 100, 150, 200};
            for (int i = 0; i < n; i++) {
                int now = voice_player_volume(ips[i]), sel = 4;
                for (int k = 0; k < (int)std::size(steps); k++)
                    if (steps[k] == now) sel = k;
                std::vector<std::string> names_k;
                for (int st : steps) names_k.push_back(st ? std::to_string(st) + "%" : std::string(tr("Muted")));
                uint32_t ip = ips[i];
                add_choice(r, ("voice.player." + std::to_string(ip)).c_str(), names[i][0] ? names[i] : "?", sel, names_k,
                           [ip](int v) { voice_set_player_volume(ip, steps[v]); }, nullptr);
                r.back().help = tr("This player's voice, in this game only (until it closes).");
            }
        }
        header(r, "graphics.header", tr("Graphics"));
        add_bool(r, "show.fps", "FPS counter", &c.show_fps, ini("ShowFPS"));
#ifdef __ANDROID__
        add_choice(r, "show.battery", "Battery indicator", c.show_battery, {tr("Off"), tr("With FPS counter"), tr("By itself")},
                   [](int v) { c.show_battery = v; }, ini("ShowBattery"));
        r.back().help = tr("The battery's charge, in the FPS counter's box or in a box of its own (drag it like the FPS counter).");
        add_choice(r, "show.temperature", "Temperature", c.show_temperature, {tr("Off"), tr("Celsius"), tr("Fahrenheit")},
                   [](int v) { c.show_temperature = v; }, ini("ShowTemperature"));
        r.back().help = tr("The device's temperature (its battery's) under the FPS counter, or in a box of its own when the FPS counter is off.");
#endif
        number(r, "fps", "Frame rate limit", &c.fps, (int)lo("FPS"), (int)hi("FPS"), 1, ini("FPS"));
        {  // left / right: one frame per second more or less; Confirm: the common ones
            static const int presets[] = {30, 60, 90, 120, 150, 240};
            r.back().menu = true;
            Row copy = r.back();
            r.back().activate = [copy]() {
                std::vector<std::string> names;
                int now = -1;
                for (int i = 0; i < (int)std::size(presets); i++) {
                    names.push_back(std::to_string(presets[i]));
                    if (presets[i] <= s.draft.fps)
                        now = presets[i] == s.draft.fps ? i : -1 - i;  // (not one of them: start at the one below)
                }
                choices(copy, names, now, [](int v) { s.draft.fps = presets[v]; });
                if (now < -1)
                    focus("choice." + std::to_string(-1 - now));
            };
        }
        add_choice(r, "vsync", "VSync", c.vsync, {tr("Off"), tr("Low latency"), tr("Smooth")},
                   [](int v) { c.vsync = v; }, ini("VSync"));
        number(r, "bgfps", tr("Background FPS"), &c.background_fps, (int)lo("BackgroundFPS"), (int)hi("BackgroundFPS"), 10, ini("BackgroundFPS"));
        r.back().help = tr("The frame rate while another program is in front, so the graphics card is left for it. 0: the same as FPS.");
        add_bool(r, "prewarm", "Shader prewarm", &c.shader_prewarm, ini("ShaderPrewarm"));
        add_choice(r, "msaa", "MSAA",
                   c.msaa == 8   ? 3
                   : c.msaa == 4 ? 2
                   : c.msaa == 2 ? 1
                                 : 0,
                   {tr("Off"), "2x", "4x", "8x"}, [](int v) { c.msaa = 1 << v; }, ini("MSAA"));
        if (g_config.fsr) {
            r.back().cold = true;
            if (c.fsr) {
                r.back().enabled = false;
                r.back().value = tr("Off (FSR)");
            }
        }
        add_bool(r, "fxaa", "FXAA", &c.fxaa, ini("FXAA"));
        if (g_config.fsr) {
            r.back().cold = true;
            if (c.fsr) {
                r.back().enabled = false;
                r.back().value = tr("Off (FSR)");
            }
        }
        add_choice(r, "fxaamode", "FXAA mode", c.fxaa_mode, {tr("Original"), "3.11"}, [](int v) { c.fxaa_mode = v; },
                   ini("FXAAMode"));
        if (g_config.fsr) {
            r.back().cold = true;
            if (c.fsr) {
                r.back().enabled = false;
                r.back().value = tr("Off (FSR)");
            }
        }
        number(r, "drawdist", tr("Draw distance"), &c.draw_distance, lo("DrawDistance"), hi("DrawDistance"), .25f,
               ini("DrawDistance"));
        if (c.draw_distance == 0)
            r.back().value = tr("No limit");
        add_choice(r, "grass", "See-through grass", c.grass_see_through > 0, {tr("Off"), tr("On")},
                   [](int v) { s.draft.grass_see_through = v ? 1200 : 0; }, ini("GrassSeeThrough"));
        r.back().help = tr("Grass and leaves near the camera are thinned out, so the hunter and the monster show through. Off: the game's own grass.");
        add_choice(r, "aniso", "Anisotropic filtering", c.anisotropy, {tr("Game"), "2x", "4x", "8x", "16x"},
                   [](int v) { s.draft.anisotropy = v; }, ini("Anisotropy"));
        add_bool(r, "smooth", "Smooth gradients", &c.smooth_gradients, ini("SmoothGradients"));
        add_bool(r, "texdump", "Dump textures", &c.texture_dump, ini("TextureDump"));
        {  // the high-resolution textures: which, with the graphics card's memory (measured) and what suits it
            static const char *kinds[] = {"", "Off", "Gear only", "Gear and monsters"};
            int rec = texpack_recommended(g_gpu_vram, g_gpu_integrated);
            add_choice(r, "texpack", "High-resolution textures", c.texture_pack,
                       {std::string(tr("Auto")) + " (" + tr(kinds[rec]) + ")", tr("Off"), tr("Gear only"), tr("Gear and monsters")},
                       [](int v) { s.draft.texture_pack = v; }, ini("TexturePack"));
            std::string gpu = g_gpu_vram ? fmt("This computer's graphics card: %s, %.1f GB of memory%s.", g_gpu_name,
                                               g_gpu_vram / 1073741824.0, g_gpu_integrated ? tr(" (shared with the computer)") : "")
                                         : std::string(tr("The graphics card's memory could not be measured."));
            r.back().help = gpu + " " + fmt("Recommended: %s.", tr(kinds[rec])) + " " +
                            tr("Gear (armour, weapons, Palico gear: 4x) is light; monsters (2x, 2048 pictures) need much more graphics memory. With too little of it, choose Off or Gear only. The textures are made in the launcher's High-resolution textures.");
        }
        add_bool(r, "fsr", "FSR", &c.fsr, ini("FSR"));
        if (c.fsr) {
            add_choice(r, "fsr.method", tr("Upscaler method"), c.upscaler_method, {tr("FSR 3.1"), tr("SGSR 2")},
                       [](int v) { s.draft.upscaler_method = v; }, ini("Method"));
            add_choice(
                r, "fsr.quality", "FSR quality", c.fsr_quality,
                {tr("Native AA"), tr("Quality"), tr("Balanced"), tr("Performance"), tr("Ultra performance")},
                [](int v) { s.draft.fsr_quality = v; }, ini("FSRQuality"));
            number(r, "fsr.sharpness", tr("Sharpness"), &c.fsr_sharpness, lo("Sharpness"), hi("Sharpness"), .05f, ini("Sharpness"));
            add_bool(r, "fsr.motion", "Object motion", &c.fsr_objmotion, ini("ObjectMotion"));
            number(r, "fsr.reactive", tr("Reactive mask"), &c.fsr_reactive, lo("Reactive"), hi("Reactive"), .05f, ini("Reactive"));
            add_bool(r, "fsr.surfaces", "Animated surfaces", &c.fsr_animsurf, ini("AnimSurf"));
            add_choice(r, "fsr.framegen", "Frame generation", c.framegen, {tr("Off"), tr("Light"), tr("FSR 3.1")},
                       [](int v) { s.draft.framegen = v; }, ini("FrameGeneration"));
            r.back().help = tr("A generated frame between each two of the game's. Light costs very little; FSR 3.1 costs more. Takes effect after a restart.");
        }
        break;
    case 2:
        add_choice(r, "face", "Face buttons", c.face_buttons, {tr("Position"), tr("Label")},
                   [](int v) { c.face_buttons = v; }, ini("FaceButtons"));
        add_bool(r, "camera.smooth", "Stick camera smoothing", &c.stick_camera_smoothing, ini("StickCameraSmoothing"));
        add_choice(r, "gamebuttons", "Game button prompts", c.game_buttons, {tr("Auto"), "Switch", "Xbox", "PlayStation", tr("Keyboard")},
                   [](int v) { c.game_buttons = v; }, ini("GameButtons"));
        r.back().help = tr("The buttons shown in the game's own prompts and HUD. Each shows the controller button it is pressed with (Controller buttons), or with Keyboard its key (Keybinds). Auto: as the controller connected, the keyboard without one.");
        add_bool(r, "background", "Background input", &c.background_input, ini("BackgroundInput"));
        add_choice(r, "combo", "Combo input window", c.combo_window, {tr("Lenient"), tr("Strict")},
                   [](int v) { c.combo_window = v; }, ini("ComboInputWindow"));
        number(r, "mouse", tr("Mouse sensitivity"), &c.mouse_sensitivity, lo("MouseSensitivity"), hi("MouseSensitivity"), .05f, ini("MouseSensitivity"));
        action(r, "keybinds", tr("Keybinds"), []() { push(View::Keybinds, "bind.0"); });
        r.back().help = tr("The keys and mouse buttons for the Switch controller's buttons, for moving and for the item bar, and the chat key.");
        action(r, "padbinds", tr("Controller buttons"), []() { s.edit_hunt = false; push(View::PadBinds, "pad.0"); });
        r.back().help = tr("Which controller button presses each Switch button. Default keeps the usual one. To swap two buttons, set both. This menu itself always uses the usual buttons, so a wrong setting can be undone with the controller.");
        add_bool(r, "hunt.enabled", "Separate quest controls", &c.hunt_controls, ini("HuntControls"));
        if (c.hunt_controls)
            action(r, "hunt.buttons", tr("Quest buttons"), []() { s.edit_hunt = true; push(View::PadBinds, "pad.0"); });
        add_bool(r, "menu.chord", "Plus + Minus opens this menu", &c.menu_chord, ini("MenuChord"));
        r.back().help = tr("Pressing Plus and Minus together (Start + Back on a controller) opens this menu. Turn it off to keep that combination for the game or a cheat, for example when you play with a keyboard and mouse. F1 still opens the menu.");
        break;
    case 3:
        number(r, "port", "Host port (TCP / UDP)", &c.ldn_port, (int)lo("Port"), (int)hi("Port"), 1, ini("Port"));
        text(r, "hosts", "Search hosts", c.ldn_join, sizeof c.ldn_join, *c.ldn_join ? c.ldn_join : tr("LAN"), ini("Join"));
        add_bool(r, "consent", "Hub server consent", &c.hub_consent, ini("HubConsent"));
        r.back().help = tr("Agree to what the hub server keeps, to play over the internet. While you use it, its admin sees your hunter name and a port ID (a random code this port made), and keeps them for 3 days with the room and time, to act on reports (kick, ban). Your IP address is never stored or shown. Off: the hub server is never contacted; LAN and Search hosts still work.");
        text(r, "server", "Hub server", c.ldn_server, sizeof c.ldn_server,
             !*c.ldn_server ? std::string(tr("Default")) + (*LDN_DEFAULT_SERVER ? " (" LDN_DEFAULT_SERVER ")" : "")
                            : c.ldn_server,
             ini("Server"));
#ifdef __ANDROID__
        text(r, "key", "Matchmaking key", c.ldn_key, sizeof c.ldn_key, *c.ldn_key ? c.ldn_key : tr("Public (Android players only)"), ini("Key"));
#else
        text(r, "key", "Matchmaking key", c.ldn_key, sizeof c.ldn_key, *c.ldn_key ? c.ldn_key : tr("Public"), ini("Key"));
#endif
        hub_check(r);
        text(r, "ryu.servers", "RyuLDN search servers", c.ldn_ryu_servers, sizeof c.ldn_ryu_servers,
             *c.ldn_ryu_servers ? c.ldn_ryu_servers : tr("Off"), ini("RyuServers"));
        r.back().help = tr("Separate emulator servers for MHXX 1.5.1. Enter trusted host:port addresses separated by commas. Restart required.");
        text(r, "ryu.host", "RyuLDN host server", c.ldn_ryu_host, sizeof c.ldn_ryu_host,
             *c.ldn_ryu_host ? c.ldn_ryu_host : tr("Off"), ini("RyuHost"));
        r.back().help = tr("Set this to create hubs on a RyuLDN server. Leave blank for normal hubs. Duo-only features are disabled there.");
        text(r, "ryu.pass", "RyuLDN passphrase", c.ldn_ryu_pass, sizeof c.ldn_ryu_pass,
             *c.ldn_ryu_pass ? "********" : tr("Public"), ini("RyuPassphrase"));
        r.back().help = tr("Use Ryujinx- followed by eight hex digits, or leave blank for public play.");

        add_bool(r, "autogear", "Remove incompatible gear (experimental)", &c.auto_remove_gear, ini("AutoRemoveGear"));
        r.back().help = tr("Host only. Remove a guest after 10 seconds of unsupported weapon class or style in town. No bans. Restart required.");
        add_bool(r, "lagcomp", "Hit lag compensation (experimental)", &c.lag_compensation, ini("LagCompensation"));
        r.back().help = tr("Restart required. Use only with trusted hunters. Compatible peers report melee, bow and bowgun hits on large monsters.");
        add_bool(r, "latejoin", "Join departed quests (experimental)", &c.late_join, ini("LateJoin"));
        r.back().help = tr("Requires a restart and compatible builds for every hunter. Untested on a live hunt. Use only in a trusted hub.");
        header(r, "discord.header", "Discord");
        add_bool(r, "discord", "Discord Rich Presence", &c.discord, ini("RichPresence"));
        add_bool(r, "discord.hunter", "Show hunter name and HR", &c.discord_hunter, ini("ShowHunter"));
        break;
    case 4: {
        const char *per_quest =
            tr("HP multipliers for single quests, by their quest ID: in those quests they are used instead of the ones above.");
        // (MHGU Recomp's features: a row only once MHXX has the feature's addresses, runtime/game/addr.h)
        if (!EMSYNC_PORTED && !VILLAGEHUB_PORTED && !URGENTCREDIT_PORTED && !HPSCALE_PORTED) {
            header(r, "misc.none", tr("Nothing here yet: these features of the MHGU port are not in MHXX yet."));
            break;
        }
        if (EMSYNC_PORTED || VILLAGEHUB_PORTED || URGENTCREDIT_PORTED) header(r, "hub.header", tr("Hub"));
        if (EMSYNC_PORTED) add_bool(r, "sync", "Sync small monsters", &c.sync_small_monsters, ini("SyncSmallMonsters"));
        if (VILLAGEHUB_PORTED) add_bool(r, "village", "Village quests in Hub", &c.village_in_hub, ini("VillageQuestsInHub"));
        if (URGENTCREDIT_PORTED) add_bool(r, "urgent", "Urgent quests count for all", &c.share_urgent, ini("ShareUrgentCredit"));
        if (URGENTCREDIT_PORTED) add_bool(r, "deviant", "Deviant quests count for all", &c.share_deviant, ini("ShareDeviantCredit"));
        if (REWARDBOX_PORTED) {
            add_bool(r, "rewards.hold", "Press A once to send all items to box", &c.quest_hold_send, ini("HoldASend"));
            r.back().help = tr("Press A once in the Reward Box to send all remaining items. B or a direction cancels; a rejected transfer stops automatically.");
        }
        if (!HPSCALE_PORTED) break;
        header(r, "hp.header", tr("Monster HP Scaling"));
        for (int i = 0; i < 4; i++)
            number(r, "hp." + std::to_string(i), std::to_string(i + 1) + " " + tr(i == 0 ? "Hunter" : "Hunters"), &c.hp.scale[i],
                   lo("1Player"), hi("1Player"), .05f, ini("1Player"));
        number(r, "hp.village", tr("Village quests in Hub, 4 hunters"), &c.hp.village, lo("HubHP"), hi("HubHP"), .05f,
               ini("HubHP"));
        r.back().help = tr("A Village quest's monster HP from the Hub: x1 alone, this with four hunters, evenly between (2.0: x1.33 with two, x1.67 with three). The hunter factors above multiply it again.");
        add_bool(r, "hp.stagger", "Scale flinch and part breaks", &c.hp.stagger, ini("ScaleStagger"));
        r.back().help = tr("Flinch and part break (and tail cut) thresholds get the same multiplier as the HP, so a tougher monster doesn't flinch or break more often. In a hub the host's setting is used.");
        action(r, "hp.advanced", tr("Per-quest overrides"), []() { s.advanced = !s.advanced; });
        r.back().help = per_quest;
        if (s.advanced) {
            for (int i = 0; i < c.hp.quests; i++) {
                auto id = quest_id(i);
                add_number(
                    r, id, tr("Quest ID"), [i]() { return (double)s.draft.hp.quest[i].quest; },
                    [i](double v) { s.draft.hp.quest[i].quest = (uint32_t)v; }, 1, 4294967295., 1, true, ini("1Player"),
                    [i](double v, std::string &e) {
                        for (int j = 0; j < s.draft.hp.quests; j++)
                            if (j != i && s.draft.hp.quest[j].quest == (uint32_t)v) {
                                e = tr("Duplicate quest ID.");
                                return false;
                            }
                        return true;
                    });
                for (int n = 0; n < 4; n++)
                    number(r, id + "." + std::to_string(n), std::to_string(n + 1) + " " + tr(n == 0 ? "Hunter" : "Hunters"),
                           &c.hp.quest[i].scale[n], HP_SCALE_MIN, HP_SCALE_MAX, .05f, ini("1Player"));
                action(r, id + ".remove", tr("Remove quest"), [i]() {
                    for (int j = i; j < s.draft.hp.quests - 1; j++) {
                        s.draft.hp.quest[j] = s.draft.hp.quest[j + 1];
                        s.quest_keys[j] = s.quest_keys[j + 1];
                    }
                    --s.draft.hp.quests;
                    focus(i < s.draft.hp.quests ? quest_id(i) : "hp.add");
                });
            }
            action(
                r, "hp.add", tr("Add quest"),
                []() {
                    auto &hp = s.draft.hp;
                    uint32_t q = 1;
                    bool exists;
                    do {
                        exists = false;
                        for (int i = 0; i < hp.quests; i++)
                            if (hp.quest[i].quest == q) {
                                exists = true;
                                ++q;
                                break;
                            }
                    } while (exists);
                    int i = hp.quests++;
                    hp.quest[i].quest = q;
                    for (float &v : hp.quest[i].scale)
                        v = 1;
                    s.quest_keys[i] = s.next_quest_key++;
                    focus(quest_id(i));
                },
                c.hp.quests < HP_QUESTS_MAX);
        }
        for (auto &row : r)
            if (!row.id.compare(0, 6, "quest.") || row.id == "hp.add")
                row.help = per_quest;
        break;
    }
    case FRIENDS_PAGE:
        friend_rows(r);
        break;
    case MODS_PAGE:
        number(r, "mods.forge.scale", "Forge menu scale (%)", &c.forge_scale, (int)lo("ForgeMenuScale"),
               (int)hi("ForgeMenuScale"), 10, ini("ForgeMenuScale"));
        mods_rows(r);
        break;
    case CHEATS_PAGE:
        cheat_rows(r);
        break;
    case TOOLS_PAGE:
        tool_rows(r);
        break;
    case SIM_PAGE:
        sim_rows(r);
        break;
    case APP_PAGE:
        header(r, "look.header", tr("Appearance"));
        add_choice(r, "language", "Language", c.language, {"English", "Español", "한국어"},
                   [](int v) { c.language = v; }, ini("Language"));
        add_choice(r, "theme", "Menu theme", c.menu_theme, {tr("Gold"), tr("Blue"), tr("Hunter"), tr("Double Cross")},
                   [](int v) { c.menu_theme = v; }, ini("Theme"));
        number(r, "scale", "Interface scale (%)", &c.menu_scale, (int)lo("MenuScale"), (int)hi("MenuScale"), 10, ini("MenuScale"));
        action(r, "detach", tr(s.floating ? "Attach menu" : "Detach menu"),
               []() {
                   s.floating = !s.floating;
                   if (!s.floating)
                       s.custom_size = ImVec2(0, 0);
               });
        r.back().help =
            tr(s.floating
                   ? "Puts the menu back at the top of the screen, at its usual size."
                   : "Lets the menu go anywhere on the screen: use Move menu, or drag its tabs with the mouse. Its bottom right corner sizes it.");
        if (s.floating)
            action(r, "move", tr("Move menu"), []() {
                auto *w = ImGui::GetCurrentWindow();
                s.move_start = s.move_position = w->Pos;
                push(View::Move, "move.accept");
            });
        header(r, "menu.controls.header", tr("Menu controls"));
        add_choice(r, "menu.confirm", "Confirm button (recomp)", c.menu_confirm,
                   {tr("Original"), tr("Bottom button"), tr("Right button")},
                   [](int v) { s.draft.menu_confirm = v; }, ini("MenuConfirm"));
        add_choice(r, "icons", "Button icons", c.button_icons, {"Xbox", "Switch", "PlayStation"},
                   [](int v) { c.button_icons = v; }, ini("ButtonIcons"));
        header(r, "general.header", tr("General"));
        add_bool(r, "confirm.exit", "Confirm exit", &c.confirm_exit, ini("ConfirmExit"));
        add_bool(r, "title.back.exit", "B on the title menu asks to quit", &c.title_back_exit, ini("TitleBackExit"));
        add_bool(r, "quest.skip", "R3 after a quest returns at once", &c.quest_skip, ini("QuestClearSkip"));
        r.back().help = tr("When a quest is over, the right stick's click (keyboard: Alt) skips the wait and the closing screens and goes to the results.");
        add_bool(r, "quest.skip.online", "R3 skip in multiplayer (all must press)", &c.quest_skip_online, ini("QuestClearSkipOnline"));
        r.back().help = tr("With other players: everyone returns at once when all the hunters in the quest have pressed R3. Until then the wait goes on as usual. Everyone needs this on.");
#ifndef __ANDROID__
        add_choice(r, "updates", "Updates", c.updates, {tr("Ask"), tr("Auto"), tr("Off")},
                   [](int v) { c.updates = v; }, ini("Updates"));
#endif
        add_bool(r, "update.notice", "Update notice in game", &c.update_notice, ini("UpdateNotice"));
#ifdef __ANDROID__
        r.back().help = tr("Checks this fork's releases in the background. No APK is downloaded or installed.");
        action(r, "update.releases", tr("Open release page"), []() { SDL_OpenURL(update_release_url()); });
#else
        r.back().help = tr("A small note at the bottom left while you play when a new version is out. Update from the launcher.");
#endif
        add_bool(r, "bonus", "Bonus content", &c.bonus_content, ini("BonusContent"));
        add_bool(r, "backups", "Save backups", &c.backups_on, ini("Backups"));
        r.back().help = tr("Each time the game saves, the save's files are copied to a folder named after the date and time (the last 10 are kept). To restore one, close the game and copy its files into save_0.");
#ifndef __ANDROID__  // (Android: its own tab's Save folder)
        header(r, "save.header", tr("Save data"));
        text(r, "save.location", "Save folder", c.save_location, sizeof c.save_location,
             *c.save_location ? c.save_location : tr("Default folder"), ini("SaveLocation"));
        r.back().help = tr("Where the save is kept (the folder that holds save_0), for example on another drive or in a folder you sync. Type a path, or use Choose folder. Press Save, then restart the game. Your current save is not moved: copy the save_0 folder there first.");
        action(r, "save.location.pick", tr("Choose folder"), []() { ui_request_import(4); });
        r.back().help = tr("Opens your system's folder picker to choose the save folder.");
        action(r, "save.location.reset", tr("Use the default folder"), []() { s.draft.save_location[0] = 0; },
               *c.save_location != 0);
        r.back().help = tr("Keeps the save in the default folder again (%APPDATA%\\MHXXRecomp\\save on Windows, ~/.local/share/MHXXRecomp/save on Linux) after Save and a restart. The save in the other folder is left where it is.");
#endif
        break;
#ifdef __ANDROID__
    case ANDROID_PAGE:  // (Android/data can't be written by the player's file managers: the app copies files in and out)
        header(r, "save.header", tr("Save data"));
        text(r, "save.folder", "Save folder", c.save_dir, sizeof c.save_dir, *c.save_dir ? c.save_dir : tr("App folder (default)"),
             ini("SaveFolder"));
        r.back().activate = []() { ui_request_import(4); };
        r.back().help = tr("Where the save is kept, so syncing software can keep it the same on your devices: pick the same folder on each. The folder holds save_0, like the PC version's save folder. Android asks for \"All files access\" so the app can use a folder outside its own. Press Save, then restart the app. Your current save is not moved: use Export save first to put it there.");
        action(r, "save.folder.reset", tr("Use the app's folder"), []() { s.draft.save_dir[0] = 0; }, *c.save_dir != 0);
        r.back().help = tr("Keeps the save in the app's own folder again (after Save and a restart). The save in the other folder is left where it is.");
        action(r, "import.save", tr("Import save"), []() { ui_request_import(2); });
        r.back().help = tr("Copies a save's system and system_backup files into the app from any folder on this device. Your current save is kept. The app closes afterwards.");
        action(r, "export.save", tr("Export save"), []() { ui_request_import(3); });
        r.back().help = tr("Copies the save's system and system_backup files out to any folder on this device, as a backup or to move it to another device.");
        header(r, "companion.header", "도감");
        add_bool(r, "android.companion.key", "L3+R3로 도감 창 열기", &c.android_overlay_key, ini("CompanionKey"));
        r.back().help = "양쪽 스틱 버튼(L3+R3)을 함께 누르면 도감을 게임 위 창으로 띄웁니다. 꺼 두면 스틱 버튼은 게임으로만 갑니다. 저장하면 바로 적용돼요.";
#ifdef MHXX_CUSTOM_VULKAN
        header(r, "driver.header", "그래픽 드라이버");
        add_choice(r, "android.driver", "Vulkan 드라이버", c.android_driver,
            {"기본 드라이버", "Turnip v32 (시험 단계)", "Turnip Duo v5.1 (시험 단계)"}, [](int v) { c.android_driver = v; }, ini("VulkanDriver"));
        r.back().help = "저장한 뒤 앱을 완전히 종료하고 다시 실행하세요. 화면 오류나 충돌이 생기면 기본 드라이버로 되돌리세요.";
#endif
        header(r, "game.header", tr("Game files and mods"));
        text(r, "game.folder", "Game files folder", c.game_dir, sizeof c.game_dir, *c.game_dir ? c.game_dir : tr("App folder (default)"),
             ini("GameFolder"));
        r.back().activate = []() { ui_request_import(7); };
        r.back().help = tr("Uses the game files where they are, for example on a USB drive or SD card, so they don't have to fit in the app's own folder. Pick the folder that holds exefs and romfs. Android asks for \"All files access\" so the app can read it. Press Save, then restart the app. Nothing is copied; the drive has to stay connected while you play.");
        action(r, "game.folder.reset", tr("Use the app's folder"), []() { s.draft.game_dir[0] = 0; }, *c.game_dir != 0);
        r.back().help = tr("Uses the game files in the app's own folder again (after Save and a restart). The files in the other folder are left where they are.");
        action(r, "import.mod.zip", tr("Import mod (zip)"), []() { ui_request_import(5); });
        r.back().help = tr("Adds a mod from a .zip file anywhere on this device. The app checks the zip's layout and offers to fix it if the game couldn't find the mod's files. Close and reopen the app to load it.");
        action(r, "import.mod.folder", tr("Import mod (folder)"), []() { ui_request_import(6); });
        r.back().help = tr("Adds a mod from a folder anywhere on this device. The app checks the folder's layout and offers to fix it if the game couldn't find the mod's files. Close and reopen the app to load it.");
        action(r, "import.game", tr("Import game files"), []() { ui_request_import(1); });
        r.back().help = tr("Copies the exefs and romfs folders into the app from any folder on this device, replacing the game files it has, and uses them from now on. The app closes afterwards.");
        break;
#endif
    }
    spacer(r, "actions.gap");  // (Save and Reset this tab, and on Menu Options Restart and Exit game, apart)
    if (s.page == APP_PAGE) {
#ifndef __ANDROID__  // (Android can't start the app again from itself: close it and open it again)
        action(r, "restart", tr("Restart"), []() { push(View::Restart, "dialog.cancel"); });
#endif
        if (launcher_present())
            action(r, "exit.launcher", tr("Exit to launcher"), []() {
                s.leave_to = 1;
                push(View::Exit, "dialog.cancel");
            });
        action(r, "exit", tr("Exit to desktop"), []() {
            s.leave_to = 0;
            push(View::Exit, "dialog.cancel");
        });
    }
    if (s.page != TOOLS_PAGE && s.page != SIM_PAGE) {  // (the simulator and the save tools: no settings there)
        action(r, "save", tr("Save"), []() { s.command = Command::Save; }, dirty());
        action(r, "reset", tr("Reset this tab"), []() { push(View::Reset, "dialog.cancel"); });
    }
    if (launcher_mode) {  // (only the rows that take effect at the next start; on Mods all of them; their headers)
        std::vector<Row> kept;
        for (size_t i = 0; i < r.size(); i++) {
            const Row &row = r[i];
            if (row.header) {
                bool any = false;
                for (size_t j = i + 1; j < r.size() && !r[j].header; j++)
                    any |= r[j].cold || (s.page == MODS_PAGE && r[j].id != "reset");
                if (any && !row.title.empty()) kept.push_back(row);
            } else if (row.id == "save" || row.cold || (s.page == MODS_PAGE && row.id != "reset")) {
                kept.push_back(row);
            }
        }
        r.swap(kept);
    }
    return r;
}
bool save() {
    if (pending_text()) {
        std::string error;
        if (!s.keyboard.commit(s.keyboard.buffer, error)) {
            while (s.view != View::Keyboard && !s.origins.empty())
                pop();
            s.error = error;
            return false;
        }
        s.keyboard.original = s.keyboard.buffer;
    }
    char error[512];
    if (!config_save(&s.draft, error, sizeof error)) {
        s.error = settings_text(s.draft.language, error);
        return false;
    }
    if (mods_dirty()) {
        if (!mods_save_order(mods.draft.data(), (int)mods.draft.size(), error, sizeof error)) {
            s.error = settings_text(s.draft.language, error);
            return false;
        }
        mods.saved = mods.draft;
    }
    if (cheats_dirty()) {
        std::unique_ptr<bool[]> on(new bool[cheat_tab.draft.size() + 1]);
        for (size_t i = 0; i < cheat_tab.draft.size(); ++i)
            on[i] = cheat_tab.draft[i] != 0;
        if (!cheats_set(on.get(), (int)cheat_tab.draft.size(), error, sizeof error)) {
            s.error = settings_text(s.draft.language, error);
            return false;
        }
        cheat_tab.saved = cheat_tab.draft;
    }
#ifdef __ANDROID__
    g_config.android_overlay_key = s.draft.android_overlay_key;  // (read at every L3+R3: no restart)
#endif
    g_config.backups_on = s.draft.backups_on, g_config.save_backups = s.draft.save_backups;  // (read at each save)
    s.saved = s.draft;
    s.saved_notice = true;
    s.error.clear();
    return true;
}
// The tabs shown: all of them, or in the launcher those with a row that takes effect at the next start
const std::vector<int> &shown_pages() {
    static std::vector<int> pages;
    static bool launcher_pages = false;
    if (!pages.empty() && launcher_pages == launcher_mode) return pages;
    pages.clear();
    launcher_pages = launcher_mode;
    int was = s.page;
    for (int p = 0; p < PAGES; p++) {
        if (!launcher_mode) { pages.push_back(p); continue; }
        if (p == FRIENDS_PAGE || p == CHEATS_PAGE || p == SIM_PAGE || p == TOOLS_PAGE) continue;
        s.page = p;
        for (const Row &row : main_rows())
            if (!row.header && row.id != "save") { pages.push_back(p); break; }
    }
    s.page = was;
    if (pages.empty()) pages.push_back(0);
    return pages;
}
int shown_index(int page) {
    const auto &v = shown_pages();
    for (int i = 0; i < (int)v.size(); i++)
        if (v[i] == page) return i;
    return 0;
}
std::vector<Row> rows_for_view(bool *open) {
    if (s.view == View::Main)
        return main_rows();
    std::vector<Row> r;
    if (s.view == View::Keyboard && s.keyboard.paste_only) {
        action(r, "key.paste", tr("Paste"), []() { paste_clipboard(); });
        action(r, "key.clear", tr("Clear"), []() {
            s.keyboard.buffer.clear();
            s.keyboard.cursor = 0;
        });
        action(r, "key.accept", tr("Add"), []() { accept_keyboard(); });
        action(r, "key.cancel", tr("Cancel"), []() { pop(); });
    } else if (s.view == View::Keyboard) {
        bool number = !s.keyboard.keys.empty();
        std::string chars = number ? s.keyboard.keys : "1234567890abcdefghijklmnopqrstuvwxyz.:,-_/@";
        if (s.keyboard.upper)
            for (char &c : chars)
                c = (char)SDL_toupper(c);
        for (int i = 0; i < (int)chars.size(); i++) {
            std::string ch(1, chars[i]);
            action(r, "key." + std::to_string(i), ch, [ch]() { insert(ch); });
        }
        action(r, "key.delete", tr("Delete"), []() { erase_previous(); });
        action(r, "key.clear", tr("Clear"), []() {
            s.keyboard.buffer.clear();
            s.keyboard.cursor = 0;
        });
        if (!number) {
            action(r, "key.space", tr("Space"), []() { insert(" "); });
            action(r, "key.case", tr("Case"), []() { s.keyboard.upper = !s.keyboard.upper; });
        }
        action(r, "key.accept", tr("Accept"), []() { accept_keyboard(); });
        action(r, "key.cancel", tr("Cancel"), []() { pop(); });
    } else if (s.view == View::Conflicts) {
        conflict_rows(r);
        action(r, "conflicts.back", tr("Back"), []() { pop(); });
    } else if (s.view == View::Keybinds) {
        keybind_rows(r);
    } else if (s.view == View::PadBinds) {
        padbind_rows(r);
    } else if (s.view == View::PadCapture) {
        int key = captured_key.exchange(-1), src = captured_pad.exchange(-1);
        if (src >= PAD_SRC_SOUTH && src < PAD_SRCS) {
            draft_pad()[s.capture_pad] = src;
            pop();
        } else if (key == SDL_SCANCODE_ESCAPE || SDL_GetTicksNS() - s.capture_pad_since > PAD_CAPTURE_SECONDS * 1000000000ull)
            pop();
        if (s.view == View::PadCapture) {  // (the mouse's: the controller's buttons are the one chosen)
            action(r, "padcap.default", tr("Default"), []() {
                draft_pad()[s.capture_pad] = PAD_SRC_DEFAULT;
                pop();
            });
            action(r, "padcap.none", tr("None"), []() {
                draft_pad()[s.capture_pad] = PAD_SRC_NONE;
                pop();
            });
            action(r, "padcap.cancel", tr("Cancel"), []() { pop(); });
        }
    } else if (s.view == View::KeyCapture) {
        int key = captured_key.exchange(-1);
        const char *name = key > 0 && key < KEY_MOUSE ? SDL_GetScancodeName((SDL_Scancode)key) : "";
        const char *reserved = key > 0 && key < KEY_MOUSE ? key_reserved(key) : nullptr;
        if (key == SDL_SCANCODE_ESCAPE)
            pop();
        else if (s.capture_bind >= 0 && key > 0) {
            int *keys = s.draft.binds[s.capture_bind];
            if (reserved)
                s.error = fmt("That key is the recomp's own (%s).", tr(reserved));
            else if (!*config_key_name(key))
                s.error = tr("That key can't be used.");
            else {
                if (!s.capture_add)
                    keys[0] = key, keys[1] = 0;
                else if (keys[0] != key)
                    keys[1] = key;
                pop();
            }
        } else if (key > 0 && *name && strlen(name) < sizeof s.draft.chat_key && !strpbrk(name, ";#")) {
            if (s.capture_bind == -2) SDL_strlcpy(s.draft.talk_key, name, sizeof s.draft.talk_key);
            else SDL_strlcpy(s.draft.chat_key, name, sizeof s.draft.chat_key);
            pop();
        } else if (key > 0)
            s.error = tr("That key can't be used for chat.");
        if (s.view == View::KeyCapture) {
            action(r, "capture.none", tr("None"), []() {
                if (s.capture_bind >= 0)
                    s.draft.binds[s.capture_bind][0] = s.draft.binds[s.capture_bind][1] = 0;
                else if (s.capture_bind == -2)
                    s.draft.talk_key[0] = 0;
                else
                    s.draft.chat_key[0] = 0;
                pop();
            });
            action(r, "capture.cancel", tr("Cancel"), []() { pop(); });
        }
    } else if (s.view == View::Move) {
        action(r, "move.accept", tr("Accept"), []() { pop(); });
        action(r, "move.cancel", tr("Cancel"), []() {
            s.move_position = s.move_start;
            s.position_override = true;
            pop();
        });
    } else if (s.view == View::Exit) {  // Exit: to the launcher (when there is one), to the desktop, or not
        auto leave = [](int to) {
            if ((dirty() || pending_text()) && !save()) return;  // (the settings changed in the menu: kept)
            if (to == 1) ui_request_exit_to_launcher();
            else ui_request_action(false);
        };
        if (launcher_present()) {
            action(r, "dialog.launcher", tr("Exit to launcher"), [leave]() { leave(1); });
            action(r, "dialog.yes", tr("Exit to desktop"), [leave]() { leave(0); });
        } else
            action(r, "dialog.yes", tr("Yes"), [leave]() { leave(0); });
        // ("Where do you want to go?" is answered with Cancel; "Do you really want to exit?" with No)
        action(r, "dialog.cancel", tr(launcher_present() ? "Cancel" : "No"), []() { pop(); });
    } else {
        action(r, "dialog.cancel", tr("Cancel"), []() { pop(); });
        if (s.view == View::Reset)
            action(r, "dialog.reset", tr("Reset"), []() { reset_section(); });
        if (s.view == View::CloseChanges) {
            action(r, "dialog.save", tr("Save and close"), [open]() {
                if (save())
                    *open = false;
            });
            action(r, "dialog.discard", tr("Discard and close"), [open]() {
                discard();
                *open = false;
            });
        }
        if (s.view == View::Restart)
            action(r, "dialog.restart", tr("Save and restart"), []() {
                if (save())
                    ui_request_action(true);
            });
    }
    return r;
}
// The open dropdown's choices
std::vector<Row> dropdown_rows() {
    std::vector<Row> r;
    for (int i = 0; i < (int)s.dropdown.names.size(); i++) {
        action(r, "choice." + std::to_string(i), s.dropdown.names[i], [i]() {
            auto set = s.dropdown.set;
            close_dropdown();
            set(i);
        });
        r.back().current = i == s.dropdown.selected;
    }
    return r;
}
// A row's help: its own, or what the default ini says of its setting (each line looked up in settings_locale.h)
std::string help_text(const Row &r) {
    if (!r.help.empty() || r.key.empty())
        return r.help;
    static std::vector<std::pair<std::string, std::string>> cache;  // (key, help in English)
    auto at = std::find_if(cache.begin(), cache.end(), [&](const auto &e) { return e.first == r.key; });
    if (at == cache.end()) {
        char buf[2048];
        cache.emplace_back(r.key, config_help(r.key.c_str(), buf, sizeof buf) ? buf : "");
        at = cache.end() - 1;
    }
    std::string out, line;
    for (size_t i = 0, j; i < at->second.size(); i = j + 1) {
        j = at->second.find('\n', i);
        if (j == std::string::npos)
            j = at->second.size();
        line = at->second.substr(i, j - i);
        if (!line.compare(0, 9, "Default: "))  // (its value as the menu would name it: On, Auto, Korean...)
            line = std::string(tr("Default:")) + " " + tr(line.c_str() + 9);
        else
            line = tr(line.c_str());
        out += (out.empty() ? "" : "\n") + line;
    }
    return out;
}
bool pressed(ImGuiKey key, bool repeat = false) { return ImGui::IsKeyPressed(key, repeat); }
bool direction(ImGuiKey a, ImGuiKey b, ImGuiKey c) {
    return pressed(a, true) || pressed(b, true) || pressed(c, true);
}
// list: a dropdown's choices (left / right do nothing there)
void navigate(std::vector<Row> &rows, bool list = false) {
    if (rows.empty())
        return;
    auto it =
        std::find_if(rows.begin(), rows.end(), [](const Row &r) { return r.id == s.focus && r.enabled; });
    if (it == rows.end()) {
        it = std::find_if(rows.begin(), rows.end(), [](const Row &r) { return r.enabled; });
        if (it == rows.end())
            return;
        focus(it->id);
    }
    int index = (int)(it - rows.begin());
    int dy = direction(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown) ? 1
             : direction(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp)     ? -1
                                                                                                 : 0;
    int dx = direction(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight) ? 1
             : direction(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft)  ? -1
                                                                                                    : 0;
    if (pressed(ImGuiKey_Tab, true))
        dy = ImGui::GetIO().KeyShift ? -1 : 1;
    if (list)
        dx = 0;
    if (dx && it->adjust) {
        it->adjust(dx);
        return;
    }
    int delta = dy;
    if (s.view == View::Keyboard && (dx || dy) && !pressed(ImGuiKey_Tab, true)) {
        auto from =
            std::find_if(s.targets.begin(), s.targets.end(), [](const Target &t) { return t.id == s.focus; });
        if (from != s.targets.end()) {
            float best = 1e30f;
            std::string next;
            for (const auto &t : s.targets) {
                float x = t.center.x - from->center.x, y = t.center.y - from->center.y;
                if (!t.enabled || (dy && y * dy <= 1) || (dx && (x * dx <= 1 || std::abs(y) > 1)))
                    continue;
                float score = dy ? std::abs(y) * 1000 + std::abs(x) : std::abs(x);
                if (score < best) {
                    best = score;
                    next = t.id;
                }
            }
            if (!next.empty())
                focus(next);
            return;
        }
    }
    if (dx)
        delta = dx;
    if (delta) {
        int next = std::clamp(index + delta, 0, (int)rows.size() - 1);
        int step = delta > 0 ? 1 : -1;
        while (next >= 0 && next < (int)rows.size() && !rows[next].enabled)
            next += step;
        if (next >= 0 && next < (int)rows.size())
            focus(rows[next].id);
    }
    auto first = std::find_if(rows.begin(), rows.end(), [](const Row &r) { return r.enabled; });
    auto last = std::find_if(rows.rbegin(), rows.rend(), [](const Row &r) { return r.enabled; });
    if (pressed(ImGuiKey_Home))
        focus(first->id);
    if (pressed(ImGuiKey_End))
        focus(last->id);
}
// Keep ImGui internals at this boundary: rows retain native activation and rendering.
void own_focus(ImGuiWindow *w, ImGuiID id, const ImRect &rect) {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    // (mhxx-launcher: a press on one of its own buttons, beside the menu, keeps its window - focusing the menu would
    // end the press before it is a click)
    if (launcher_mode && g.ActiveId && g.ActiveIdWindow && g.ActiveIdWindow->RootWindow != w->RootWindow)
        return;
    // Focus first: a click outside the menu leaves no focused window, and SetNavID asserts one
    ImGui::FocusWindow(w);
    ImGui::SetNavID(id, ImGuiNavLayer_Main, 0,
                    ImRect(ImVec2(rect.Min.x - w->Pos.x, rect.Min.y - w->Pos.y),
                           ImVec2(rect.Max.x - w->Pos.x, rect.Max.y - w->Pos.y)));
    g.NavCursorVisible = true;
    g.NavInitRequest = false;
    g.NavMoveSubmitted = false;
    // Let auto-sizing settle after a view change; do not fight later mouse-wheel scrolling.
    if (s.focus_request) {
        s.focus_scroll_frames = 3;
        s.focus_request = false;
    }
    if (s.focus_scroll_frames > 0) {
        --s.focus_scroll_frames;
        if (s.guide_height) {
            float top = w->ClipRect.Min.y, bottom = w->ClipRect.Max.y;
            float delta = rect.Min.y < top ? rect.Min.y - top : rect.Max.y > bottom ? rect.Max.y - bottom : 0;
            if (delta)
                ImGui::SetScrollY(w, w->Scroll.y + delta);
        } else
            ImGui::ScrollToRect(w, rect, ImGuiScrollFlags_KeepVisibleEdgeY);
    }
}
// list: a dropdown's choices; else the view's rows (while a dropdown is open they keep its row marked, the focus being
// in the dropdown)
void draw_rows(std::vector<Row> &rows, bool list = false) {
    auto *w = ImGui::GetCurrentWindow();
    float font = ImGui::GetFontSize(), width = ImGui::GetContentRegionAvail().x;
    bool keyboard_view = s.view == View::Keyboard && !list;
    bool passive = s.dropdown.open && !list;
    float gap = ImGui::GetStyle().ItemSpacing.x;
    float cell = (width - 9 * gap) / 10;
    if (!list) {
        s.targets.clear();
        s.hovered.clear();
        s.pointing = false;
        s.dropdown.anchored = false;
    }
    std::function<void()> activate;
    for (int i = 0; i < (int)rows.size(); i++) {
        Row &r = rows[i];
        if (r.header) {  // (a section's title: accent-coloured, a little apart from the rows above it)
            ImVec2 p = ImGui::GetCursorScreenPos();
            float h = font * (i ? 2.2f : 1.6f);
            ImGui::Dummy(ImVec2(width, h));
            w->DrawList->AddText(ImGui::GetFont(), font, ImVec2(p.x + font * .25f, p.y + h - font * 1.35f),
                                 theme().accent, r.title.c_str());
            continue;
        }
        bool grid = keyboard_view && r.id.size() > 4 && r.id[4] >= '0' && r.id[4] <= '9';
        float rw = grid ? cell : width;
        if (grid && i % 10)
            ImGui::SameLine();
        ImVec2 p = ImGui::GetCursorScreenPos();
        float wrap = std::max(font, rw * (r.action ? 1.f : .58f) - font);
        ImVec2 label = ImGui::CalcTextSize(r.title.c_str(), nullptr, false, wrap);
        float h = grid ? font * 2 : std::max(font * 2.1f, label.y + font * .8f);
        ImGui::PushID(r.id.c_str());
        ImGuiID id = w->GetID("row");
        ImRect rect(p, ImVec2(p.x + rw, p.y + h));
        bool selected = passive ? r.id == s.dropdown.row : s.focus == r.id;
        if (passive && selected)
            s.dropdown.anchor = rect, s.dropdown.anchored = true;
        const Theme &t = theme();
        ImGui::PushStyleColor(ImGuiCol_Button, vec(selected && r.enabled ? t.row_focus : t.row));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, vec(selected && r.enabled ? t.row_focus : t.row_hover));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, vec(t.row_focus));
        ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, t.rounding);
        ImGui::BeginDisabled(!r.enabled);
        bool clicked = ImGui::Button("###row", ImVec2(rw, h));
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);
        if (!list && ImGui::IsItemHovered())
            s.hovered = r.id;
        if (!list && ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride))
            s.pointing = true;
        if (selected && r.enabled) {
            if (!passive)
                own_focus(w, id, rect);
            if (t.bar)
                w->DrawList->AddRectFilled(rect.Min, ImVec2(rect.Min.x + font * .22f, rect.Max.y), t.accent,
                                           t.rounding, ImDrawFlags_RoundCornersLeft);
            else if (!t.game)
                w->DrawList->AddRect(rect.Min, rect.Max, t.accent, t.rounding, 0, 2.f);
        }
        if (t.game && !grid)  // (Hunter: a line under each row)
            w->DrawList->AddLine(ImVec2(rect.Min.x, rect.Max.y + ImGui::GetStyle().ItemSpacing.y * .5f),
                                 ImVec2(rect.Max.x, rect.Max.y + ImGui::GetStyle().ItemSpacing.y * .5f), t.divider,
                                 2.f);
        w->DrawList->PushClipRect(rect.Min, rect.Max, true);
        ImU32 ink = !r.enabled ? t.text_off : selected && t.bar ? t.accent_bright : t.text;
        ImU32 value_ink = r.warn ? IM_COL32(255, 110, 96, 255) : ink;
        if (r.current)  // (the dropdown's choice now: a bar on its left)
            w->DrawList->AddRectFilled(rect.Min, ImVec2(rect.Min.x + font * .22f, rect.Max.y), t.accent,
                                       t.rounding, ImDrawFlags_RoundCornersLeft);
        w->DrawList->AddText(ImGui::GetFont(), font, ImVec2(p.x + font * .5f, p.y + (h - label.y) * .5f), ink,
                             r.title.c_str(), nullptr, wrap);
        float arrow = 0;
        if (r.menu && r.enabled) {  // (Confirm opens a dropdown: an arrow after the value)
            arrow = font * 1.1f;
            ImGui::RenderArrow(w->DrawList, ImVec2(p.x + rw - font * .5f - font * .7f, p.y + (h - font) * .5f), ink,
                               s.dropdown.open && s.dropdown.row == r.id ? ImGuiDir_Up : ImGuiDir_Down, .7f);
        }
        if (!r.value.empty()) {
            std::string value = r.value + (r.cold ? " *" : "");
            float available = rw * .38f - font - arrow;
            if (ImGui::CalcTextSize(value.c_str()).x > available) {
                do {
                    size_t n = value.size() - 1;
                    while (n && ((unsigned char)value[n] & 0xc0) == 0x80)
                        --n;
                    value.resize(n);
                } while (!value.empty() && ImGui::CalcTextSize((value + "...").c_str()).x > available);
                value += "...";
            }
            auto sz = ImGui::CalcTextSize(value.c_str());
            w->DrawList->AddText(ImVec2(p.x + rw - font * .5f - arrow - sz.x, p.y + (h - font) * .5f), value_ink,
                                 value.c_str());
        }
        w->DrawList->PopClipRect();
        s.targets.push_back({r.id, rect.GetCenter(), r.enabled});
        ImGui::PopID();
        if (clicked && r.enabled) {
            focus(r.id);
            activate = r.activate;
        }
    }
    if (activate)
        activate();
}
// The open dropdown, a window of its own over the menu: under its row, at the right, or above the row when there is
// more room there; it scrolls when it doesn't fit. scale, base: the menu's (settings_panel)
void draw_dropdown(std::vector<Row> &options, float scale, float base) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    const ImGuiStyle &style = ImGui::GetStyle();
    float font = base * scale, longest = 0;
    for (const auto &o : options)
        longest = std::max(longest, ImGui::CalcTextSize(o.title.c_str()).x * scale);
    const ImRect &a = s.dropdown.anchor;
    float w = std::clamp(longest + font * 2 + style.WindowPadding.x * 2, a.GetWidth() * .4f, a.GetWidth());
    float h = options.size() * (font * 2.1f + style.ItemSpacing.y) - style.ItemSpacing.y + style.WindowPadding.y * 2;
    float below = vp->WorkPos.y + vp->WorkSize.y - a.Max.y, above = a.Min.y - vp->WorkPos.y;
    bool up = h > below && above > below;
    h = std::min(h, up ? above : below);
    ImGui::SetNextWindowPos(ImVec2(a.Max.x - w, up ? a.Min.y - h : a.Max.y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, vec(theme().popup));
    ImGui::PushStyleColor(ImGuiCol_Border, vec(theme().edge));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme().rounding);
    ImGui::Begin("Settings##dropdown", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(scale);
    draw_rows(options, true);
    s.dropdown.hovered = ImGui::IsWindowHovered();
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}
// Hunter's window frame, over the rest: a red rule with a green one inside it along the top and the bottom, and a gold
// square on each corner
void draw_frame(ImGuiWindow *w, const Theme &look) {
    if (look.xx) {  // (Double Cross: dark gold outside, bright gold inside it, a gold diamond on each corner)
        const ImU32 gold = IM_COL32(214, 172, 86, 255), dark = IM_COL32(140, 104, 40, 255);
        float k = std::max(1.f, ImGui::GetFontSize() / 18.f), r = 6 * k;
        ImVec2 a = w->Pos, z(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y);
        w->DrawList->PushClipRectFullScreen();
        w->DrawList->AddRect(a, z, dark, w->WindowRounding, 0, 3 * k);
        w->DrawList->AddRect(ImVec2(a.x + 4 * k, a.y + 4 * k), ImVec2(z.x - 4 * k, z.y - 4 * k), gold,
                             std::max(0.f, w->WindowRounding - 2 * k), 0, 1.2f * k);
        for (ImVec2 c : {a, ImVec2(z.x, a.y), z, ImVec2(a.x, z.y)})
            w->DrawList->AddQuadFilled(ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r),
                                       ImVec2(c.x - r, c.y), gold);
        w->DrawList->PopClipRect();
        return;
    }
    if (!look.game)
        return;
    const ImU32 red = IM_COL32(176, 34, 30, 255), green = IM_COL32(80, 142, 54, 255), gold = IM_COL32(222, 190, 40, 255);
    float b = w->WindowBorderSize, x0 = w->Pos.x + b, x1 = w->Pos.x + w->Size.x - b, y0 = w->Pos.y + b,
          y1 = w->Pos.y + w->Size.y - b, line = std::max(2.f, ImGui::GetFontSize() * .14f);
    w->DrawList->PushClipRectFullScreen();
    w->DrawList->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + line), red);
    w->DrawList->AddRectFilled(ImVec2(x0, y0 + line), ImVec2(x1, y0 + line * 1.7f), green);
    w->DrawList->AddRectFilled(ImVec2(x0, y1 - line * 1.7f), ImVec2(x1, y1 - line), green);
    w->DrawList->AddRectFilled(ImVec2(x0, y1 - line), ImVec2(x1, y1), red);
    float c = ImGui::GetFontSize() * .5f;
    for (ImVec2 corner : {w->Pos, ImVec2(w->Pos.x + w->Size.x, w->Pos.y), ImVec2(w->Pos.x, w->Pos.y + w->Size.y),
                          ImVec2(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y)}) {
        ImVec2 a(corner.x - c * .5f, corner.y - c * .5f), z(corner.x + c * .5f, corner.y + c * .5f);
        w->DrawList->AddRectFilled(a, z, IM_COL32(0, 0, 0, 255));
        w->DrawList->AddRect(ImVec2(a.x + 1, a.y + 1), ImVec2(z.x - 1, z.y - 1), gold, 0, 0, std::max(1.f, c * .16f));
        w->DrawList->AddRectFilled(ImVec2(corner.x - c * .14f, corner.y - c * .14f),
                                   ImVec2(corner.x + c * .14f, corner.y + c * .14f), gold);
    }
    w->DrawList->PopClipRect();
}
// The corner grip that sizes the menu (mouse_drag): three short lines across the bottom right corner
float grip_size() { return ImGui::GetFontSize() * 1.3f; }
void draw_grip(ImGuiWindow *w, const Theme &look) {
    ImVec2 corner(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y);
    float g = grip_size(), inset = look.bar ? g * .35f : g * .2f;
    bool lit =
        s.dragging == 2 || ImRect(ImVec2(corner.x - g, corner.y - g), corner).Contains(ImGui::GetIO().MousePos);
    w->DrawList->PushClipRectFullScreen();
    for (int i = 1; i <= 3; i++) {
        float d = g * .22f * i;
        w->DrawList->AddLine(ImVec2(corner.x - inset - d, corner.y - inset),
                             ImVec2(corner.x - inset, corner.y - inset - d), lit ? look.accent : look.text_off, 1.5f);
    }
    w->DrawList->PopClipRect();
}
// The mouse on the menu, before it is drawn: a press on its top part (the tabs, or a dialog's title) and a drag moves
// it, one on the grip at its bottom right corner sizes it. Either one detaches it (Menu Options: Attach menu puts it back).
void mouse_drag(ImGuiViewport *vp, float width) {
    ImGuiIO &io = ImGui::GetIO();
    auto *w = ImGui::FindWindowByName("Settings##main");
    if (!w || s.view == View::Move)
        return;
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !s.dropdown.open) {
        float g = grip_size();
        ImVec2 corner(w->Pos.x + w->Size.x, w->Pos.y + w->Size.y);
        s.dragged = false;
        bool grip = ImRect(ImVec2(corner.x - g, corner.y - g), corner).Contains(io.MousePos);
        bool top = ImRect(w->Pos, ImVec2(corner.x, w->Pos.y + s.header_bottom)).Contains(io.MousePos);
        s.dragging = grip ? 2 : top ? 1 : 0;
        s.drag_mouse = io.MousePos;
        s.drag_from = s.dragging == 2 ? w->Size : w->Pos;
    }
    if (!s.dragging)
        return;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        s.dragging = 0;
        return;
    }
    ImVec2 d(io.MousePos.x - s.drag_mouse.x, io.MousePos.y - s.drag_mouse.y);
    if (!s.dragged && d.x * d.x + d.y * d.y < io.MouseDragThreshold * io.MouseDragThreshold)
        return;
    s.dragged = true;
    if (!s.floating) {
        s.floating = true;
        s.move_position = w->Pos;
    }
    if (s.dragging == 2) {
        s.custom_size = ImVec2(s.drag_from.x + d.x, s.drag_from.y + d.y);
        s.move_position = w->Pos;
    } else {
        float h = w->Size.y;
        s.move_position.x = std::clamp(s.drag_from.x + d.x, vp->WorkPos.x - width * .5f,
                                       vp->WorkPos.x + vp->WorkSize.x - width * .5f);
        s.move_position.y = std::clamp(s.drag_from.y + d.y, vp->WorkPos.y,
                                       vp->WorkPos.y + std::max(0.f, vp->WorkSize.y - h * .25f));
    }
    s.position_override = true;
}
} // namespace
void settings_panel_request_close() { request_exit.store(true); }
void settings_panel_request_back() { request_back.store(true); }
bool settings_panel_dirty() { return is_dirty.load(); }
int settings_panel_forge_scale() { return s.editing ? s.draft.forge_scale : config_editable().forge_scale; }
int settings_panel_theme() { return s.editing ? s.draft.menu_theme : config_editable().menu_theme; }
bool settings_panel_confirming() { return is_confirming.load() || request_exit.load(); }
bool settings_panel_key(int scancode) {
    if (!is_capturing.load())
        return false;
    captured_key = scancode;
    return true;
}
bool settings_panel_mouse(int button) {
    if (!capture_mouse.load() || button < 1 || button > SDL_BUTTON_X2 ||
        (button == SDL_BUTTON_LEFT && capture_pointing.load()))  // (a left click on the view's buttons is theirs)
        return false;
    captured_key = KEY_MOUSE + button;
    return true;
}
bool settings_panel_pad_capturing() { return is_pad_capturing.load(); }
void settings_panel_mods_changed(void) { rescan_mods(); }
bool settings_panel_typing(void) { return s.editing && s.view == View::Keyboard; }
void settings_panel_set_launcher(float x, float y, float w, float h) {
    launcher_mode = true;
    launcher_area = ImRect(x, y, x + w, y + h);
}
bool settings_panel_save_now() { return (!dirty() && !pending_text()) || save(); }
void settings_panel_pad(int src) { captured_pad = src; }
bool settings_panel_wheel(int notches) {
    if (!capture_wheel.load() || !notches)
        return false;
    captured_key = notches > 0 ? KEY_WHEEL_UP : KEY_WHEEL_DOWN;
    return true;
}
// Ownership has to precede NewFrame: native cancel/windowing runs there.
void settings_panel_before_frame(bool open) {
    if (!open && voice_test_on()) voice_test(false);  // (the mic test: only while the menu shows it)
    if (!open && !request_exit.load())
        return;
    const ImGuiKey keys[] = {ImGuiKey_GamepadFaceRight,
                             ImGuiKey_GamepadFaceLeft,
                             ImGuiKey_GamepadFaceUp,
                             ImGuiKey_GamepadL1,
                             ImGuiKey_GamepadR1,
                             ImGuiKey_GamepadDpadUp,
                             ImGuiKey_GamepadDpadDown,
                             ImGuiKey_GamepadDpadLeft,
                             ImGuiKey_GamepadDpadRight,
                             ImGuiKey_GamepadLStickUp,
                             ImGuiKey_GamepadLStickDown,
                             ImGuiKey_GamepadLStickLeft,
                             ImGuiKey_GamepadLStickRight,
                             ImGuiKey_Escape,
                             ImGuiKey_UpArrow,
                             ImGuiKey_DownArrow,
                             ImGuiKey_LeftArrow,
                             ImGuiKey_RightArrow,
                             ImGuiKey_Tab,
                             ImGuiKey_Home,
                             ImGuiKey_End};
    for (ImGuiKey key : keys)
        ImGui::SetKeyOwner(key, 0x6d686775, ImGuiInputFlags_LockThisFrame);
    if (s.view == View::Keyboard) {
        ImGui::SetKeyOwner(ImGuiKey_Enter, 0x6d686775, ImGuiInputFlags_LockThisFrame);
        ImGui::SetKeyOwner(ImGuiKey_KeypadEnter, 0x6d686775, ImGuiInputFlags_LockThisFrame);
        ImGui::SetKeyOwner(ImGuiKey_Space, 0x6d686775, ImGuiInputFlags_LockThisFrame);
    }
}
void settings_panel(bool *open) {
    if (!*open) {
        s.editing = false;
        is_dirty = false;
        is_confirming = false;
        is_capturing = false;
        capture_mouse = false;
        return;
    }
    if (!s.editing) {
        s.draft = s.saved = config_editable();
        s.editing = true;
        s.view = View::Main;
        s.origins.clear();
        s.focus.clear();
        s.focus_request = true;
        s.error.clear();
        s.saved_notice = false;
        s.floating = false;
        s.advanced = false;
        s.dropdown.open = false;
        s.help_row.clear();
        quest_keys();
        load_mods();
        cheats_rescan();  // (files added, edited or removed since the last time count from now)
        load_cheats();
    }
    if (request_exit.exchange(false) && s.view != View::Exit) {  // (the window's X: to the desktop)
        s.leave_to = 0;
        push(View::Exit, "dialog.cancel");
    }
    Config before = s.draft;
    ImGuiViewport *vp = ImGui::GetMainViewport();
    float scale = s.draft.menu_scale / 100.f;
    float base = ImGui::GetFontSize();
    float margin = std::min(16.f, vp->WorkSize.x * .025f);
    float width = std::min(vp->WorkSize.x - 2 * margin, base * scale * 56);
    bool sized = s.custom_size.x > 0;
    if (launcher_mode) {  // (the launcher's area: always)
        s.custom_size = launcher_area.GetSize();
        s.floating = true;
        s.move_position = launcher_area.Min;
        s.position_override = true;
        sized = true;
        width = s.custom_size.x;
        ImGui::SetNextWindowSize(s.custom_size, ImGuiCond_Always);
    } else if (sized) {
        ImVec2 least(std::min(base * scale * 26, vp->WorkSize.x), std::min(base * scale * 14, vp->WorkSize.y));
        s.custom_size.x = std::clamp(s.custom_size.x, least.x, vp->WorkSize.x);
        s.custom_size.y = std::clamp(s.custom_size.y, least.y, vp->WorkSize.y);
        width = s.custom_size.x;
        ImGui::SetNextWindowSize(s.custom_size, ImGuiCond_Always);
    } else {
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, vp->WorkSize.y - 2 * margin));
    }
    mouse_drag(vp, width);
    if (s.view == View::Move) {
        float x =
            (direction(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight) ? 1 : 0) -
            (direction(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft) ? 1 : 0);
        float y =
            (direction(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown) ? 1 : 0) -
            (direction(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp) ? 1 : 0);
        auto *w = ImGui::FindWindowByName("Settings##main");
        float h = w ? w->Size.y : 200;
        s.move_position.x = std::clamp(s.move_position.x + x * 16, vp->WorkPos.x,
                                       vp->WorkPos.x + std::max(0.f, vp->WorkSize.x - width));
        s.move_position.y = std::clamp(s.move_position.y + y * 16, vp->WorkPos.y,
                                       vp->WorkPos.y + std::max(0.f, vp->WorkSize.y - h));
        s.position_override = true;
    }
    if (s.position_override && s.floating) {
        ImGui::SetNextWindowPos(s.move_position, ImGuiCond_Always);
        s.position_override = false;
    }
    if (!s.floating)
        ImGui::SetNextWindowPos(
            ImVec2(vp->WorkPos.x + (vp->WorkSize.x - width) * .5f, vp->WorkPos.y + margin), ImGuiCond_Always);
    const Theme &look = theme();
    ImGui::PushStyleColor(ImGuiCol_WindowBg, vec(look.panel));
    ImGui::PushStyleColor(ImGuiCol_Text, vec(look.text));
    ImGui::PushStyleColor(ImGuiCol_Border, vec(look.edge));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,
                        look.xx ? 6.f : look.bar ? 12.f : look.game ? 0.f : ImGui::GetStyle().WindowRounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,
                        look.xx ? 0.f : look.bar ? 1.5f : look.game ? 2.f : ImGui::GetStyle().WindowBorderSize);
    ImGui::Begin("Settings##main", nullptr,
                 (sized ? 0 : ImGuiWindowFlags_AlwaysAutoResize) | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize);
    ImGui::SetWindowFontScale(scale);
    if (s.restore_scroll) {
        ImGui::SetScrollY(s.scroll);
        s.restore_scroll = false;
    }
    if (request_back.exchange(false) || pressed(ImGuiKey_GamepadFaceRight) || pressed(ImGuiKey_Escape))
        ask_back(open);
    if (s.dropdown.open && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        // Touch can move and click in one frame. Last frame's hover state
        // describes the old pointer position and must not discard this choice.
        ImGuiWindow *popup = ImGui::FindWindowByName("Settings##dropdown");
        if (!popup || !popup->Rect().Contains(ImGui::GetIO().MousePos)) close_dropdown();
    }  // (a click elsewhere: on a row, it acts as it does with no dropdown open)
    bool pinned_guides = s.view == View::Main;
    bool clipped_body = false;
    auto *window = ImGui::GetCurrentWindow();
    float spacing = ImGui::GetStyle().ItemSpacing.y;
    GuideLayout guides = guide_layout(ImGui::GetContentRegionAvail().x);
    // pinned above the guides: the help of the row focused or pointed at, with room for the longest of the tab
    float help_area = pinned_guides && s.help_height > 0 ? s.help_height + spacing * 2 : 0;
    s.guide_height = pinned_guides ? guides.height + help_area : 0;
    float guide_top =
        std::max(window->Pos.y + window->Size.y - ImGui::GetStyle().WindowPadding.y - guides.height,
                 window->InnerClipRect.Min.y);
    float help_top = std::max(guide_top - help_area, window->InnerClipRect.Min.y);
    if (pinned_guides)
        ImGui::PushClipRect(
            window->InnerClipRect.Min,
            ImVec2(window->InnerClipRect.Max.x, std::max(window->InnerClipRect.Min.y, help_top - spacing)), true);
    if (s.view == View::Main) {
        // Save from anywhere on the tab: the top face button, or Ctrl+S
        if ((pressed(ImGuiKey_GamepadFaceUp) || (ImGui::GetIO().KeyCtrl && pressed(ImGuiKey_S))) && dirty() &&
            !s.dropdown.open)
            s.command = Command::Save;
        const std::vector<int> &shown = shown_pages();
        int nshown = (int)shown.size();
        if (pressed(ImGuiKey_GamepadR1))
            first_page(shown[(shown_index(s.page) + 1) % nshown]);
        if (pressed(ImGuiKey_GamepadL1))
            first_page(shown[(shown_index(s.page) + nshown - 1) % nshown]);
        const char *pages[] = {"Display", "Graphics & Audio", "Controls", "Network", "Misc", "Mods", "Cheats", "Menu Options"
#ifdef __ANDROID__
                               , "Android"
#endif
                               , "Build simulator", "Save tools", "Friends"
        };
        float avail = ImGui::GetContentRegionAvail().x;
        float fw = ImGui::GetFontSize();
        ImVec2 scrolling_start = ImGui::GetCursorScreenPos();
        ImVec2 tabs_start(scrolling_start.x, window->Pos.y + ImGui::GetStyle().WindowPadding.y);
        ImGui::SetCursorScreenPos(tabs_start);
        float gutter = fw * 2.1f;
        float tabs_width = avail - gutter * 2;
        // Same responsive navigation on Android and desktop. Avoid a tall three-row tab wall.
        int columns = std::clamp((int)(tabs_width / (fw * 7.2f)), 1, std::min(6, nshown));
        float tabw = (tabs_width - ImGui::GetStyle().ItemSpacing.x * (columns - 1)) / columns;
        float tabh = fw * 1.9f;
        float titleh = fw * 1.65f;
        int lines = (nshown + columns - 1) / columns;
        float header_height = titleh + tabh * lines + ImGui::GetStyle().ItemSpacing.y * (lines - 1);
        auto *header = ImGui::GetWindowDrawList();
        {  // (over the rows scrolled under the tabs; inside the border, with the window's rounded top corners - the
           // right one left to the window where the scrollbar is)
            float border = window->WindowBorderSize;
            bool scrollbar = window->ScrollbarY;
            header->AddRectFilled(
                ImVec2(window->Pos.x + border, window->Pos.y + border),
                ImVec2(scrollbar ? window->InnerRect.Max.x : window->Pos.x + window->Size.x - border,
                       tabs_start.y + header_height + ImGui::GetStyle().ItemSpacing.y),
                look.game ? look.header : ImGui::GetColorU32(ImGuiCol_WindowBg) | IM_COL32_A_MASK, std::max(0.f, window->WindowRounding - border),
                scrollbar ? ImDrawFlags_RoundCornersTopLeft : ImDrawFlags_RoundCornersTop);
        }
        SettingsIcons::draw(header, ImVec2(tabs_start.x, tabs_start.y + (titleh - fw) * .5f), fw,
                            s.draft.button_icons, SettingsIcons::Left, 0);
        SettingsIcons::draw(
            header, ImVec2(tabs_start.x + avail - fw * 1.5f, tabs_start.y + (titleh - fw) * .5f), fw,
            s.draft.button_icons, SettingsIcons::Right, 0);
        const char *page_title = tr(pages[s.page]);
        header->AddText(ImVec2(tabs_start.x + gutter, tabs_start.y), look.accent_bright, "MHXX RECOMP");
        float page_x = tabs_start.x + avail - gutter - ImGui::CalcTextSize(page_title).x;
        if (page_x > tabs_start.x + gutter + fw * 13)
            header->AddText(ImVec2(page_x, tabs_start.y), look.text_dim, page_title);
        ImGui::SetCursorScreenPos(ImVec2(tabs_start.x + gutter, tabs_start.y + titleh));
        for (int k = 0; k < nshown; k++) {
            int i = shown[k];
            if (k % columns)
                ImGui::SameLine();
            else
                ImGui::SetCursorPosX(tabs_start.x - ImGui::GetWindowPos().x + gutter);
            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            bool active = s.page == i;
            ImGui::PushStyleColor(ImGuiCol_Button, vec(active ? look.tab_active : look.tab));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, vec(look.row_hover));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, look.rounding);
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
            if (ImGui::Button("###tab", ImVec2(tabw, tabh)) && !s.dragged)
                first_page(i);
            ImGui::PopItemFlag();
            ImGui::PopStyleVar();
            // A label wraps at its spaces; one word wider than the tab is drawn smaller instead of
            // being cut in two
            const char *name = tr(pages[i]);
            float room = tabw - fw * .5f, size = fw;
            float word = ImGui::CalcTextSize(name).x;
            if (!strchr(name, ' ') && word > room) size = fw * room / word;
            auto label = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, room, name);
            // (Gold: the names centred, the other tabs dimmed, the active one underlined in its middle)
            bool named = look.bar || look.game;
            float indent = named ? (tabw - label.x) * .5f : fw * .25f;
            ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), size,
                                                ImVec2(p.x + indent, p.y + (tabh - label.y) * .5f),
                                                named ? (active ? look.accent_bright : look.text_dim) : look.text,
                                                name, nullptr, room);
            float inset = named ? tabw * .18f : 0;
            if (active)
                ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x + inset, p.y + tabh - 3),
                                                          ImVec2(p.x + tabw - inset, p.y + tabh), look.accent,
                                                          named && !look.game ? 2.f : 0.f);
            ImGui::PopStyleColor(2);
            ImGui::PopID();
        }
        if (look.bar) {  // (Gold: a rule under the tabs, gold at the sides and fading out in the middle)
            float y = tabs_start.y + header_height + ImGui::GetStyle().ItemSpacing.y * .5f;
            float mid = (window->InnerRect.Min.x + window->InnerRect.Max.x) * .5f;
            ImU32 clear = look.accent & ~IM_COL32_A_MASK;
            header->AddRectFilledMultiColor(ImVec2(tabs_start.x, y), ImVec2(mid, y + 2), look.accent, clear, clear,
                                            look.accent);
            header->AddRectFilledMultiColor(ImVec2(mid, y), ImVec2(tabs_start.x + avail, y + 2), clear, look.accent,
                                            look.accent, clear);
        }
        ImGui::SetCursorScreenPos(
            ImVec2(scrolling_start.x, scrolling_start.y + header_height + ImGui::GetStyle().ItemSpacing.y));
        float body_top = tabs_start.y + header_height + ImGui::GetStyle().ItemSpacing.y;
        s.header_bottom = body_top - window->Pos.y;
        ImGui::PushClipRect(ImVec2(window->ClipRect.Min.x, std::min(body_top, window->ClipRect.Max.y)),
                            window->ClipRect.Max, true);
        clipped_body = true;
    } else {
        std::string title = s.view == View::Keyboard ? s.keyboard.title
                            : s.view == View::KeyCapture && s.capture_bind >= 0
                                ? fmt("Press a key or mouse button for %s (Esc: cancel)", tr(bind_titles[s.capture_bind]))
                            : s.view == View::PadCapture
                                ? fmt("Press the controller button for %s (%d s, Esc: cancel)", tr(pad_titles[s.capture_pad]),
                                      (int)std::max<int64_t>(0, PAD_CAPTURE_SECONDS - (int64_t)((SDL_GetTicksNS() - s.capture_pad_since) / 1000000000ull)))
                                : tr(s.view == View::Exit && launcher_present()
                                         ? "Where do you want to go?\nIf you haven't saved the game, save it before you exit."
                                     : s.view == View::Exit       ? "Do you really want to exit?\nIf you haven't saved the game, save it before you exit."
                                     : s.view == View::Restart    ? "Restart game?"
                                     : s.view == View::Reset      ? "Reset this tab?"
                                     : s.view == View::Move       ? "Move menu"
                                     : s.view == View::Conflicts  ? "Mod conflicts"
                                     : s.view == View::Keybinds   ? "Keybinds"
                                     : s.view == View::PadBinds   ? (s.edit_hunt ? "Quest buttons" : "Controller buttons")
                                     : s.view == View::KeyCapture ? "Press the key for chat (Esc: cancel)"
                                                                  : "Unsaved changes");
        ImGui::TextWrapped("%s", title.c_str());
    }
    if (s.view == View::Keyboard) {
        ImGuiIO &io = ImGui::GetIO();
        const std::string &only = s.keyboard.keys;
        for (ImWchar ch : io.InputQueueCharacters) {
            if (!only.empty() && (ch > 127 || only.find((char)ch) == std::string::npos)) continue;  // (a number: digits)
            char utf8[5];
            int n = ImTextCharToUtf8(utf8, ch);
            utf8[n] = 0;
            insert(utf8);
        }
        if (io.InputQueueCharacters.empty())  // (the number pad without Num Lock, or no text from the system)
            for (int k = 0; k < 10; k++)
                if (pressed((ImGuiKey)(ImGuiKey_Keypad0 + k), true)) insert(std::string(1, (char)('0' + k)));
        if (pressed(ImGuiKey_Backspace, true))
            erase_previous();
        if (io.KeyCtrl && pressed(ImGuiKey_V))
            paste_clipboard();
        if (io.KeyCtrl && pressed(ImGuiKey_A))
            s.keyboard.select_all = true;
        if (pressed(ImGuiKey_Delete, true) && s.keyboard.select_all)
            erase_previous();
        else if (pressed(ImGuiKey_Delete, true) && s.keyboard.cursor < s.keyboard.buffer.size()) {
            size_t n = s.keyboard.cursor + 1;
            while (n < s.keyboard.buffer.size() && ((unsigned char)s.keyboard.buffer[n] & 0xc0) == 0x80)
                ++n;
            s.keyboard.buffer.erase(s.keyboard.cursor, n - s.keyboard.cursor);
        }
        if (pressed(ImGuiKey_GamepadL1, true) && s.keyboard.cursor) {
            --s.keyboard.cursor;
            while (s.keyboard.cursor && ((unsigned char)s.keyboard.buffer[s.keyboard.cursor] & 0xc0) == 0x80)
                --s.keyboard.cursor;
        }
        if (pressed(ImGuiKey_GamepadR1, true) && s.keyboard.cursor < s.keyboard.buffer.size()) {
            ++s.keyboard.cursor;
            while (s.keyboard.cursor < s.keyboard.buffer.size() &&
                   ((unsigned char)s.keyboard.buffer[s.keyboard.cursor] & 0xc0) == 0x80)
                ++s.keyboard.cursor;
        }
        if (pressed(ImGuiKey_Enter) || pressed(ImGuiKey_KeypadEnter))
            accept_keyboard();
        if (s.view == View::Keyboard) {
            auto text = s.keyboard.buffer;
            text.insert(s.keyboard.cursor, "|");
            ImGui::TextWrapped("%s", text.c_str());
        }
    }
    bool over_picture = binding_picture(vp->WorkSize.y - 2 * margin - ImGui::GetFontSize() * 13);
    auto rows = rows_for_view(open);
    std::vector<Row> options;  // (a dropdown open: the controller moves in it)
    if (s.dropdown.open)
        options = dropdown_rows();
    if (s.view == View::Move)
        focus("move.accept");
    else
        navigate(s.dropdown.open ? options : rows, s.dropdown.open);
    draw_rows(rows);
    float help_wrap = window->InnerRect.GetWidth() - 2 * ImGui::GetStyle().WindowPadding.x;
    std::string help;
    if (s.view == View::Main) {  // (the row moved to, or the one the mouse moved onto)
        static std::string last_focus;
        if (s.focus != last_focus)
            last_focus = s.help_row = s.focus;
        ImVec2 moved = ImGui::GetIO().MouseDelta;
        if ((moved.x || moved.y) && !s.hovered.empty())
            s.help_row = s.hovered;
        const std::string &id = s.dropdown.open ? s.dropdown.row : s.help_row;
        float tallest = 0;
        for (const auto &r : rows) {
            std::string text = help_text(r);
            if (!text.empty())
                tallest = std::max(tallest, ImGui::CalcTextSize(text.c_str(), nullptr, false, help_wrap).y);
            if (r.id == id)
                help = text;
        }
        s.help_height = tallest;
    } else
        s.help_height = 0;
    if (s.command != Command::None) {
        auto cmd = s.command;
        s.command = Command::None;
        if (cmd == Command::Save && save())
            focus("reset");
    }
    if (!equal(before, s.draft) && dirty())
        s.saved_notice = false;
    {  // (the folder Save folder's or Game files folder's picker chose: the picker ran on the window's thread)
        char folder[sizeof s.draft.save_dir];
        int which = ui_take_picked_folder(folder, sizeof folder);
#ifdef __ANDROID__
        if (which == 4) SDL_strlcpy(s.draft.save_dir, folder, sizeof s.draft.save_dir);
        if (which == 7) SDL_strlcpy(s.draft.game_dir, folder, sizeof s.draft.game_dir);
#else
        Config temp = s.draft;  // (a folder whose path the settings file can't hold, with ';' or '#', is not taken)
        if (which == 4 && SDL_strlcpy(temp.save_location, folder, sizeof temp.save_location) < sizeof temp.save_location &&
            config_validate(&temp, nullptr, 0))
            s.draft = temp;
#endif
    }
    if (ui_action_failed())
        s.error = tr("Restart failed. The game is still running.");
    if (!s.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, vec(look.warn));
        ImGui::TextWrapped("%s", s.error.c_str());
        ImGui::PopStyleColor();
    } else if (s.saved_notice)
        ImGui::TextUnformatted(tr((config_restart_required(&s.draft) || mods_restart()) ? "Saved - restart pending" : "Saved"));
    if (s.view == View::Main) {
        if (s.page == 1 && (s.draft.fsr || g_config.fsr))
            ImGui::TextWrapped("%s", tr("FSR overrides MSAA and FXAA while active."));
        if (s.page == MODS_PAGE)
            ImGui::TextWrapped("%s", tr("Mods load from top to bottom: a later mod wins. Select a conflict to choose which mod is used. Press Save, then restart."));
        if (s.page == CHEATS_PAGE) {
            ImGui::PushStyleColor(ImGuiCol_Text, vec(theme().warn));
            ImGui::TextWrapped("%s", tr("Online: only use cheats when everyone in the lobby agrees to it."));
            ImGui::PopStyleColor();
            ImGui::TextWrapped("%s", tr("Cheats turn on and off when you press Save, no restart needed. Turning one off undoes its changes to the game's code; values it already changed (money, items) stay. Cheats added with Add a cheat work right away; cheat files added or edited in the folder show up the next time this menu opens."));
        }
        if (std::any_of(rows.begin(), rows.end(), [](const Row &r) { return r.cold; }))  // (the rows with " *")
            ImGui::TextUnformatted(tr("* Restart required"));
        // Keep scroll space for the pinned hints so the last action can scroll fully above them.
        ImGui::Dummy(ImVec2(1, guides.height + help_area + ImGui::GetStyle().ItemSpacing.y));
    }
    if (clipped_body)
        ImGui::PopClipRect();
    if (pinned_guides)
        ImGui::PopClipRect();
    if (pinned_guides && help_area > 0) {
        auto *draw = window->DrawList;
        float x0 = window->InnerRect.Min.x, x1 = window->InnerRect.Max.x, pad = ImGui::GetStyle().WindowPadding.x;
        draw->AddRectFilled(ImVec2(x0, help_top - spacing), ImVec2(x1, guide_top),
                            ImGui::GetColorU32(ImGuiCol_WindowBg) | IM_COL32_A_MASK);
        draw->AddLine(ImVec2(x0 + pad, help_top), ImVec2(x1 - pad, help_top), look.divider);
        if (!help.empty())
            draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(x0 + pad, help_top + spacing),
                          look.text_dim, help.c_str(), nullptr, help_wrap);
    }
    if (pinned_guides && s.view == View::Main)
        draw_guides(window, guides, guide_top);
    if (s.view != View::Main)
        s.header_bottom = ImGui::GetStyle().WindowPadding.y + ImGui::GetFontSize() * 1.5f;
    draw_frame(window, look);
    draw_grip(window, look);
    ImGui::End();
    if (s.dropdown.open && s.dropdown.anchored && !options.empty())
        draw_dropdown(options, scale, base);
    else
        s.dropdown.hovered = false;
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    is_dirty = *open && (dirty() || pending_text());
    is_confirming = *open && confirmation();
    is_capturing = *open && (s.view == View::KeyCapture || s.view == View::PadCapture);  // (PadCapture: for Esc)
    is_pad_capturing = *open && s.view == View::PadCapture;
    // (a click on the capture view's buttons is theirs; anywhere else it is the mouse button chosen)
    capture_mouse = *open && s.view == View::KeyCapture && s.capture_bind >= 0;  // (from MHGU Recomp 534dbc7: side
    capture_pointing = s.pointing || over_picture;  // buttons too with the pointer on the view)
    capture_wheel = *open && s.view == View::KeyCapture && s.capture_bind >= 0;  // (the capture view doesn't scroll)
    if (!*open)
        s.editing = false;
}
