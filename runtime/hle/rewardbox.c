// From MHGU Recomp (b4ff7f0, f77e75d). MHXX 1.5.1: the update is 0x585848, GU's instruction for instruction (GU
// addresses below; sFestaPad's offsets the same, the pointer to it at 0x1a5af6c).
//
// The quest rewards screen (after a quest: the Quest Rewards menu, "Send to the Item Box", the Reward Box grid).
// Its update is main 0x588ee8 (r0 the screen, r1 its mode 0..5): a state machine on +0x44 (2 the menu, 4 the grid
// where the rewards are picked to go to the box) with a cCursor and, at +0xc4, a cBoxCursor: x +0xd8, y +0xd9, cols
// +0xda, rows +0xdb, page +0xdc (u16). The grid's slots are u16 id + u16 count, from the array at +0x5c / +0x64 /
// +0x6c / +0x74 by mode (modes 4 and 5 use mode 0's, as the game's jump table at 0x588fb0 does). In state 4 an A on
// a slot sends it (its entry becomes 0) and the state stays, the cursor where it was.
// [Quest Rewards] One A press in the send grid starts automatic transfers.
// B or a direction cancels; leaving the grid, changing modes or a refused send
// also stops. Every transfer still uses the game's original update once/frame.
#include "../game/addr.h"
#include "../config.h"
#include "../hle.h"

#define FN_REWARDS A_REWARDBOX_FN_UPDATE
#define PAD_ON     0x6bf4u  // sFestaPad: held / pressed this update
#define PAD_TRG    0x6bfcu
#define PAD_DIRS   0x6c34u  // its bits 0xf0 are added to PAD_TRG by 0x588ee8 (the stick's directions)
#define B_A        0x2000u
#define ST_SEND    4u       // the grid that sends to the box
#define B_CANCEL   (0x4000u | 0xf0u)
#define INITIAL_NS 300000000ull
#define REPEAT_NS  70000000ull
static uint64_t g_next_ns;
static uint32_t g_screen, g_mode;
static bool g_running, g_selected;

// The address is a relocated GOT slot: it points to the singleton pointer,
// which then points to sFestaPad (two loads, matching 0x58587c/0x585880).
static uint32_t pad(void) { uint32_t p = LD32(A_REWARDBOX_G_PAD); return p ? LD32(p) : 0; }  // (0: not set up yet; as upstream 744727d)

// Each mode has its own vector (pointer + element count). Palico rewards can
// occupy more than one cursor page. Never read cursor padding as reward entries.
static uint32_t vector_at(uint32_t o, uint32_t mode) {
    static const uint8_t off[6] = {0x5c, 0x64, 0x6c, 0x74, 0x5c, 0x5c};
    return mode < 6 ? o + off[mode] : 0;
}
static uint32_t slot_at(uint32_t o, uint32_t mode, uint32_t x, uint32_t y) {
    uint32_t v = vector_at(o, mode), cols = LD8(o + 0xda), rows = LD8(o + 0xdb);
    if (!v || !cols || !rows || x >= cols || y >= rows) return 0;
    uint32_t base = LD32(v), count = LD32(v + 4);
    uint32_t index = LD16(o + 0xdc) * rows * cols + y * cols + x;
    return base && count <= 256 && index < count ? base + index * 4 : 0;
}

// Search the whole reward vector, wrapping once. A manually moved cursor and
// a second Palico page must not make earlier/unseen items look like an empty box.
static bool select_next(uint32_t o, uint32_t mode) {
    uint32_t v = vector_at(o, mode), cols = LD8(o + 0xda), rows = LD8(o + 0xdb);
    if (!v || !cols || !rows) return false;
    uint32_t base = LD32(v), count = LD32(v + 4), per_page = cols * rows;
    if (!base || !count || count > 256) return false;
    uint32_t here = LD16(o + 0xdc) * per_page + LD8(o + 0xd9) * cols + LD8(o + 0xd8);
    for (uint32_t step = 1; step <= count; step++) {
        uint32_t i = (here + step) % count;
        if (LD16(base + i * 4)) {
            ST16(o + 0xdc, i / per_page);
            ST8(o + 0xd8, i % cols);
            ST8(o + 0xd9, (i % per_page) / cols);
            return true;
        }
    }
    return false;
}

// Advance only after the game has cleared the previous slot. A full box must
// leave the cursor on the rejected item, without retrying forever or skipping it.
static void rewards(Cpu *c) {
    uint32_t o = c->r[0], mode = c->r[1], p = pad();
    uint64_t now = plat_now_ns();
    uint32_t trg = p ? LD32(p + PAD_TRG) : 0;
    uint32_t dirs = p ? LD32(p + PAD_DIRS) : 0;
    bool grid = p && mode < 6 && config_live_quest_hold_send() && LD32(o + 0x44) == ST_SEND;
    bool cancel = (trg & B_CANCEL) || (dirs & 0xf0u);
    if (!grid || cancel || (g_running && (g_screen != o || g_mode != mode)))
        g_running = false, g_selected = false;
    // A new screen/mode needs its own press; never carry automation into menus.
    if (grid && !cancel && !g_running && (trg & B_A)) {
        g_running = true; g_selected = false; g_screen = o; g_mode = mode;
        g_next_ns = now + INITIAL_NS;
        LOG("[rewardbox] auto start: screen=%x mode=%u count=%u\n", o, mode, LD32(vector_at(o, mode) + 4));
    }
    uint32_t slot = g_running ? slot_at(o, mode, LD8(o + 0xd8), LD8(o + 0xd9)) : 0;
    uint16_t before = slot ? LD16(slot) : 0;
    bool repeat = g_running && now >= g_next_ns;
    if (repeat) {
        ST32(p + PAD_TRG, B_A);
        ST32(p + PAD_DIRS, dirs & ~0xf0u);
    }
    fnhook_call_original(c, FN_REWARDS);
    if (repeat) { ST32(p + PAD_TRG, trg); ST32(p + PAD_DIRS, dirs); }
    if (!g_running) return;
    if (LD32(o + 0x44) != ST_SEND) { g_running = false; return; }
    bool attempted = repeat || (trg & B_A);
    if (attempted && slot && before && LD16(slot)) {
        g_running = false;
        LOG("[rewardbox] auto stopped: transfer refused, cursor kept\n");
        return;
    }
    if (slot && !LD16(slot)) g_selected = true;
    if (g_selected) {
        if (!select_next(o, mode)) g_running = false;
        g_selected = false;
    }
    if (repeat) g_next_ns = now + REPEAT_NS;
}

void rewardbox_init(void) {
    PORT_OFF(REWARDBOX, "reward box one-press send");
    fnhook_set(FN_REWARDS, hle_register("rewardbox:update", rewards));
}
