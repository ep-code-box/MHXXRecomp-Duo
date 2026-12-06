// The mouse wheel turns the item bar directly: one item left or right per notch, without holding L (host_input.c).
//
// The player keeps the selected pouch slot at +0x3298 (u16: 0x28 the empty "(No Item)" place, else the slot: in a test
// save 0 Potion, 1 Mega Potion). Its item bar handler (0x4f7f38, r0 = the player; called every update from 0x49baf4)
// returns early unless f_47bcd0(player) == 1, f_47b918(player) == 0 and vfunc +0x230(player, 1) == 1 (the player may
// pick an item now). Then, while the bar is open (L held: vfunc +0x25c(player, 1)) or for the player's actions 0x43 /
// 0x44 (vfunc +0x2e8, "action pressed": an item to the left / right without L), it moves the selection: actions 0xa /
// 0x44 right, 9 / 0x43 left: +0x3298 = f_4880fc(player, slot, 0 right / 1 left), which skips the empty slots (and
// stops at the empty place, the bar's left end), and sets bit 1 (right) or 2 (left) of +0x253c for the bar's turn
// animation. The handler is hooked: after it, a notch of
// the wheel does the same, past the same checks. One notch per update, at most a few waiting; notches while the
// handler doesn't run (towns, menus, cutscenes) or while the player may not pick an item are dropped.
#include "../game/addr.h"
#include <pthread.h>

#include "../hle.h"
#include "itembar.h"
#include "input.h"

#define FN_ITEM_BAR      A_ITEMBAR_FN_ITEM_BAR  // the player's item bar handler (r0 = the player)
#define FN_PL_IS_LOCAL   A_ITEMBAR_FN_PL_IS_LOCAL  // (player) 1: the handler goes on
#define FN_PL_BUSY       A_ITEMBAR_FN_PL_BUSY  // (player) 0: the handler goes on
#define FN_ITEM_NEXT     A_ITEMBAR_FN_ITEM_NEXT  // (player, slot, 0 right / 1 left): the next slot holding an item
#define VF_CAN_SELECT    0x230u     // vfunc (player, 1) 1: may pick an item now
#define PL_ITEM_SLOT     0x3298u    // u16: the selected pouch slot
#define PL_ITEM_FLAGS    0x253cu    // bit 1: turned right, bit 2: turned left (the bar's animation)
// The Prowler's support-move bar (MHXX 1.5.1, found by its likeness to the item bar handler): its handler 0x140c5a0
// (a vfunc of the Prowler player, +0x5c4) goes on when f_478f14(player) == 1 and vfunc +0x230(player, 0x10) == 1; the
// selected place is the player's +0x3336 (u16: 0 the empty place, 1..8 the equipped moves), +0x3338 its turn flags
// (as +0x253c), and f_140c734(player, place, 0 right / 1 left) the next place holding a move. A place's move is the
// player data's (+0x13c4) byte +0x247 + place (vfunc +0x5fc, 0x140c56c; place 0 none; +0x247 itself is not a move: read
// +0x246 + place, the moves came one place off, 2026-12-06).
#define FN_OT_BAR        0x140c5a0u
#define PL_PROWLER_VTABLE 0x196a844u  // (the Prowler player's class, MHXX 1.5.1)
#define FN_OT_NEXT       0x140c734u
#define PL_OT_SLOT       0x3336u
#define PL_OT_FLAGS      0x3338u
// Combinations (MHXX 1.5.1, traced 2026-12-06 combining from the combination list): the item manager (GOT 0x1a5a82c,
// two loads) holds table\itemPreData at +0x20 (f_390000(table, n): record n, 36 bytes: +4 its number, +8 / +0xc the
// materials, +0x10 the result) and at +0x50 a bit by number, the recipes the list shows (set by f_392220(manager,
// record) on a success). f_391a00(manager, material, material, 1 = from the pouch) rolls it with the combination books
// carried and returns the item made | its number << 16 (a failure its own result); f_396ad0(pouch, id, 1) takes a
// material, f_3969c0(pouch, id, number, 0, [sp] 0) gives the result (the pouch: GOT 0x1a5c45c, two loads), as the
// list's own steps (0x3893c8, 0x38b880); f_74a16c(0, 0xb / 0xc) its sound of success / failure.
#define A_MIX_G_MANAGER  0x1a5a82cu
#define A_MIX_G_POUCH    0x1a5c45cu
#define FN_MIX_RECORD    0x390000u
#define FN_MIX_ROLL      0x391a00u
#define FN_MIX_TAKE      0x396ad0u
#define FN_MIX_GIVE      0x3969c0u
#define FN_MIX_LEARN     0x392220u
#define FN_UI_SOUND      0x74a16cu
#define MIX_FAILED       0x10eu
#define MAX_WAITING      4
#define ACTIVE_NS        200000000ull  // notches older than the handler's last run by this much are dropped

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static ItembarSnapshot g_snapshot;
static uint16_t g_requested;
static int g_mix = -1;               // the recipe asked for (-1 none)
static uint8_t g_requested_move;
static uint64_t g_requested_ns;
static int g_steps;                  // notches waiting: < 0 left, > 0 right
static volatile uint64_t g_seen_ns;  // when the handler last ran
// A favourite touched is used in one touch: once the bar has turned to it (its turn flags clear: Y while it turns is
// dropped by the game - one touch came to need two, 2026-12-06), Y is pressed from here, in the handler's own frame
#define USE_WAIT_NS 450000000ull  // (no turn seen to end by then: pressed all the same)
static unsigned g_use_slot = ~0u;    // the slot (item bar) or place (a Prowler's) to use, ~0u none
static uint64_t g_use_ns;
__attribute__((weak)) void bottom_hud_press(int button);  // (nvn/vulkan/bottom_hud.c: Y as the panel presses it)
static void use_when_turned(uint32_t pl, uint32_t slot_at, uint32_t flags_at) {
    if (g_use_slot == ~0u) return;
    uint64_t now = plat_now_ns();
    if (LD16(pl + slot_at) != g_use_slot || now - g_use_ns > 2 * USE_WAIT_NS) { g_use_slot = ~0u; return; }  // (moved on)
    if ((LD32(pl + flags_at) & 6u) && now - g_use_ns < USE_WAIT_NS) return;  // (still turning)
    g_use_slot = ~0u;
    if (bottom_hud_press) bottom_hud_press(BTN_Y);
}

void itembar_scroll(int steps) {
    uint64_t seen = g_seen_ns;
    if (!seen || plat_now_ns() - seen >= ACTIVE_NS) return;  // (no item bar now)
    pthread_mutex_lock(&g_lock);
    g_steps += steps;
    if (g_steps > MAX_WAITING) g_steps = MAX_WAITING;
    if (g_steps < -MAX_WAITING) g_steps = -MAX_WAITING;
    pthread_mutex_unlock(&g_lock);
}

bool itembar_snapshot(ItembarSnapshot *out) {
    pthread_mutex_lock(&g_lock); *out = g_snapshot; pthread_mutex_unlock(&g_lock);
    return out->updated_ns && plat_now_ns() - out->updated_ns < ACTIVE_NS;
}
bool itembar_select(uint16_t id) {
    if (!id || id > 4095) return false;
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_lock);
    bool live = g_snapshot.updated_ns && now - g_snapshot.updated_ns < ACTIVE_NS;
    if (live) { g_requested = id; g_requested_ns = now; g_snapshot.result = 1; }
    pthread_mutex_unlock(&g_lock);
    return live;
}
bool itembar_select_move(uint8_t move) {
    if (!move || move == 0xff) return false;
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_lock);
    bool live = g_snapshot.prowler && g_snapshot.updated_ns && now - g_snapshot.updated_ns < ACTIVE_NS;
    if (live) { g_requested_move = move; g_requested_ns = now; g_snapshot.result = 1; }
    pthread_mutex_unlock(&g_lock);
    return live;
}
bool itembar_mix(uint16_t recipe) {
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_lock);
    bool live = !g_snapshot.prowler && g_snapshot.updated_ns && now - g_snapshot.updated_ns < ACTIVE_NS;
    if (live) { g_mix = recipe; g_requested_ns = now; g_snapshot.mix_result = 1; }
    pthread_mutex_unlock(&g_lock);
    return live;
}
void itembar_cancel_selection(void) {
    pthread_mutex_lock(&g_lock); g_requested = 0; g_requested_move = 0; g_snapshot.result = 0; g_use_slot = ~0u; pthread_mutex_unlock(&g_lock);
}
// f_399530/f_399780: 50 entries, id +0x1a+4*i, signed quantity +0x1c+4*i.
static uint32_t pouch_manager(void) {
    uint32_t p = LD32(A_ITEMBAR_POUCH_MANAGER_SLOT);
    if (!p || !kernel_mapped(p, 4)) return 0;
    uint32_t manager = LD32(p);
    return manager && kernel_mapped(manager, 0xe2) ? manager : 0;
}

static uint32_t call(Cpu *c, uint32_t fn, uint32_t r0, uint32_t r1, uint32_t r2) {
    uint32_t saved[16];
    for (int i = 0; i < 16; i++) saved[i] = c->r[i];
    c->r[0] = r0, c->r[1] = r1, c->r[2] = r2;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    for (int i = 0; i < 16; i++) c->r[i] = saved[i];
    return v;
}

static uint32_t call4(Cpu *c, uint32_t fn, uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3, uint32_t stack0) {
    uint32_t saved[16];
    for (int i = 0; i < 16; i++) saved[i] = c->r[i];
    c->r[13] -= 8; ST32(c->r[13], stack0); ST32(c->r[13] + 4, 0);
    c->r[0] = r0, c->r[1] = r1, c->r[2] = r2, c->r[3] = r3;
    guest_call(c, fn);
    uint32_t v = c->r[0];
    for (int i = 0; i < 16; i++) c->r[i] = saved[i];
    return v;
}
static uint32_t deref2(uint32_t got) {
    uint32_t p = LD32(got);
    if (!p || !kernel_mapped(p, 4)) return 0;
    p = LD32(p);
    return p && !(p & 3) && kernel_mapped(p, 4) ? p : 0;
}
static uint32_t mix_manager(void) {
    uint32_t m = deref2(A_MIX_G_MANAGER);
    return m && kernel_mapped(m, 0x70) ? m : 0;
}
static bool sane(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }

static void item_bar(Cpu *c) {
    uint32_t pl = c->r[0];
    fnhook_call_original(c, FN_ITEM_BAR);
    if (!sane(pl) || call(c, FN_PL_IS_LOCAL, pl, 0, 0) != 1) return;
    use_when_turned(pl, PL_ITEM_SLOT, PL_ITEM_FLAGS);
    uint64_t now = plat_now_ns(), seen = g_seen_ns;
    g_seen_ns = now;
    pthread_mutex_lock(&g_lock);
    if (seen && now - seen >= ACTIVE_NS) g_steps = 0;  // (scrolled while it didn't run)
    int dir = g_steps > 0 ? 1 : g_steps < 0 ? -1 : 0;
    uint16_t requested = g_requested;
    if (requested && now - g_requested_ns >= ACTIVE_NS) requested = 0;
    g_requested = 0;
    int mix = g_mix;
    if (mix >= 0 && now - g_requested_ns >= ACTIVE_NS) mix = -1;
    g_mix = -1;
    bool update = !g_snapshot.updated_ns || now - g_snapshot.updated_ns >= 100000000ull || requested || dir || mix >= 0;
    pthread_mutex_unlock(&g_lock);
    if (!update) return;
    uint32_t vt = LD32(pl);
    uint32_t can_select = vt ? LD32(vt + VF_CAN_SELECT) : 0;  // (vtables are in main's image: not heap addresses)
    bool may = call(c, FN_PL_BUSY, pl, 0, 0) == 0 && can_select && call(c, can_select, pl, 1, 0) == 1;
    uint32_t manager = pouch_manager();
    ItembarSnapshot snapshot = {0};
    snapshot.updated_ns = now; snapshot.may_select = may;
    uint32_t selected_slot = LD16(pl + PL_ITEM_SLOT);
    if (manager) for (unsigned i = 0; i < ITEMBAR_SLOTS; i++) {
        int count = (int16_t)LD16(manager + 0x1c + i * 4);
        uint16_t id = LD16(manager + 0x1a + i * 4);
        if (id && id <= 4095 && count > 0) { snapshot.ids[i] = id; snapshot.quantities[i] = count; }
    }
    // Traverse the native selectable ring. Pouch presence alone does not make an item selectable.
    uint32_t target = ITEMBAR_SLOTS;
    if (requested && may && manager) {
        uint64_t visited = 0;
        uint32_t slot = selected_slot;
        for (unsigned i = 0; i < ITEMBAR_SLOTS; i++) {
            slot = call(c, FN_ITEM_NEXT, pl, slot, 0);
            if (slot >= ITEMBAR_SLOTS || (visited & (1ull << slot))) break;
            visited |= 1ull << slot;
            if (snapshot.ids[slot] == requested && snapshot.quantities[slot]) { target = slot; break; }
        }
        if (target < ITEMBAR_SLOTS) {
            ST16(pl + PL_ITEM_SLOT, target);
            ST32(pl + PL_ITEM_FLAGS, LD32(pl + PL_ITEM_FLAGS) | 2u);
            selected_slot = target;
            g_use_slot = target, g_use_ns = now;
        }
    }
    if (selected_slot < ITEMBAR_SLOTS) snapshot.selected = snapshot.ids[selected_slot];
    uint32_t mixer = mix_manager();
    if (mixer) { for (unsigned i = 0; i < sizeof snapshot.mix_known; i++) snapshot.mix_known[i] = LD8(mixer + 0x50 + i); snapshot.mix_known_valid = true; }
    unsigned mix_result = 0; uint16_t mix_item = 0, mix_count = 0;
    if (mix >= 0) {
        uint32_t table = mixer ? LD32(mixer + 0x20) : 0, pouch = deref2(A_MIX_G_POUCH);
        uint32_t record = table && kernel_mapped(table, 0x70) ? call(c, FN_MIX_RECORD, table, (uint32_t)mix, 0) : 0;
        if (!may || !pouch || !record || !kernel_mapped(record, 0x24) || !(snapshot.mix_known[(mix >> 3) & 31] >> (mix & 7) & 1)) mix_result = 4;
        else {
            uint32_t a = LD32(record + 8), b = LD32(record + 0xc);
            unsigned have_a = 0, have_b = 0;
            for (unsigned i = 0; i < ITEMBAR_SLOTS; i++) {
                if (snapshot.ids[i] == a) have_a += snapshot.quantities[i];
                if (snapshot.ids[i] == b) have_b += snapshot.quantities[i];
            }
            if (!a || !b || !have_a || !have_b || (a == b && have_a < 2)) mix_result = 5;
            else {
                uint32_t made = call4(c, FN_MIX_ROLL, mixer, a, b, 1, 0);
                call(c, FN_MIX_TAKE, pouch, a, 1);
                call(c, FN_MIX_TAKE, pouch, b, 1);
                mix_item = made & 0xffffu; mix_count = (uint16_t)(made >> 16);
                if (mix_item && mix_count) call4(c, FN_MIX_GIVE, pouch, mix_item, mix_count, 0, 0);
                bool ok = mix_item && mix_item != MIX_FAILED;
                if (ok) call(c, FN_MIX_LEARN, mixer, record, 0);
                call(c, FN_UI_SOUND, 0, ok ? 0xbu : 0xcu, 0);
                mix_result = ok ? 2 : 3;
                LOG("[mix] recipe %d: %u + %u -> %u x%u%s\n", mix + 1, a, b, mix_item, mix_count, ok ? "" : " (failed)");
                for (unsigned i = 0; i < ITEMBAR_SLOTS; i++) {  // (the pouch as it is now)
                    int count = (int16_t)LD16(manager + 0x1c + i * 4);
                    uint16_t id = LD16(manager + 0x1a + i * 4);
                    snapshot.ids[i] = id && id <= 4095 && count > 0 ? id : 0; snapshot.quantities[i] = count > 0 ? count : 0;
                }
            }
        }
    }
    pthread_mutex_lock(&g_lock);
    if (mix >= 0) snapshot.mix_result = mix_result, snapshot.mix_item = mix_item, snapshot.mix_count = mix_count;
    else snapshot.mix_result = g_snapshot.mix_result, snapshot.mix_item = g_snapshot.mix_item, snapshot.mix_count = g_snapshot.mix_count;
    snapshot.result = requested ? (!may ? 4 : target < ITEMBAR_SLOTS ? 2 : 3) : g_snapshot.result;
    g_snapshot = snapshot;
    g_steps = may ? g_steps - dir : 0;  // (not now: dropped, not kept for when the attack is over)
    pthread_mutex_unlock(&g_lock);
    if (!may || requested || !dir) return;
    uint32_t slot = call(c, FN_ITEM_NEXT, pl, LD16(pl + PL_ITEM_SLOT), dir > 0 ? 0 : 1);
    ST16(pl + PL_ITEM_SLOT, slot);
    ST32(pl + PL_ITEM_FLAGS, LD32(pl + PL_ITEM_FLAGS) | (dir > 0 ? 2u : 4u));
}

static void ot_bar(Cpu *c) {
    uint32_t pl = c->r[0];
    fnhook_call_original(c, FN_OT_BAR);
    if (!sane(pl) || call(c, FN_PL_IS_LOCAL, pl, 0, 0) != 1) return;
    uint32_t pd = LD32(pl + 0x13c4);
    if (!sane(pd) || !kernel_mapped(pd, 0x252)) return;
    use_when_turned(pl, PL_OT_SLOT, PL_OT_FLAGS);
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_lock);
    uint8_t requested = g_requested_move;
    if (requested && now - g_requested_ns >= ACTIVE_NS) requested = 0;
    g_requested_move = 0;
    bool update = !g_snapshot.updated_ns || !g_snapshot.prowler || now - g_snapshot.updated_ns >= 100000000ull || requested;
    pthread_mutex_unlock(&g_lock);
    if (!update) return;
    uint32_t vt = LD32(pl);
    uint32_t can_select = vt ? LD32(vt + VF_CAN_SELECT) : 0;
    bool may = can_select && call(c, can_select, pl, 0x10, 0) == 1;
    ItembarSnapshot snapshot = {0};
    snapshot.updated_ns = now; snapshot.may_select = may; snapshot.prowler = true;
    for (unsigned k = 1; k <= 8; k++) snapshot.moves[k] = LD8(pd + 0x247 + k);
    unsigned place = LD16(pl + PL_OT_SLOT), target = 9;
    if (requested && may) {
        unsigned at = place;
        for (unsigned i = 0; i < 9; i++) {
            at = call(c, FN_OT_NEXT, pl, at, 0);
            if (at > 8) break;
            if (at && snapshot.moves[at] == requested) { target = at; break; }
        }
        if (target <= 8) {
            ST16(pl + PL_OT_SLOT, target);
            ST32(pl + PL_OT_FLAGS, LD32(pl + PL_OT_FLAGS) | 2u);
            place = target;
            g_use_slot = target, g_use_ns = now;
        }
    }
    snapshot.selected = place >= 1 && place <= 8 ? snapshot.moves[place] : 0;
    pthread_mutex_lock(&g_lock);
    snapshot.result = requested ? (!may ? 4 : target <= 8 ? 2 : 3) : g_snapshot.result;
    g_snapshot = snapshot;
    pthread_mutex_unlock(&g_lock);
}

void itembar_init(void) {
    PORT_OFF(ITEMBAR, "mouse wheel item bar");
    fnhook_set(FN_ITEM_BAR, hle_register("itembar:item_bar", item_bar));
    fnhook_set(FN_OT_BAR, hle_register("itembar:prowler_bar", ot_bar));
}

// Outside the item bar's handler (the village, menus): the pouch and the recipes the game shows, read as they are now
// (the panel's picker; its snapshot is the handler's, in a quest only)
void itembar_read_now(ItembarSnapshot *out) {
    *out = (ItembarSnapshot){0};
    uint32_t manager = pouch_manager();
    if (manager) for (unsigned i = 0; i < ITEMBAR_SLOTS; i++) {
        int count = (int16_t)LD16(manager + 0x1c + i * 4);
        uint16_t id = LD16(manager + 0x1a + i * 4);
        if (id && id <= 4095 && count > 0) { out->ids[i] = id; out->quantities[i] = count; }
    }
    uint32_t mixer = mix_manager();
    if (mixer) { for (unsigned i = 0; i < sizeof out->mix_known; i++) out->mix_known[i] = LD8(mixer + 0x50 + i); out->mix_known_valid = true; }
    // our player (sGameControl +0x30 its slot, sPlayer +0x1c the slots, as hle/dummy.c), a Prowler when its class is
    // the Prowler player's (vtable 0x196a844; a hunter's 0x196a404: seen 2026-12-06 switching the mode in the village); its data (+0x13c4) has the moves equipped at +0x247.. (seen 2026-12-06 in
    // the village, the mode switched there: the same data the quest's bar reads)
    uint32_t gc = LDG(A_G_GAMECONTROL), sp = LDG(A_G_SPLAYER);
    uint32_t slot = gc && kernel_mapped(gc, 0x34) ? LD32(gc + 0x30) : 4;
    uint32_t pl = sp && slot < 4 && kernel_mapped(sp, 0x2c) ? LD32(sp + 0x1c + 4 * slot) : 0;
    if (sane(pl) && kernel_mapped(pl, 0x13c8)) {
        uint32_t vt = LD32(pl);
        out->mode_valid = true;
        out->prowler = vt == PL_PROWLER_VTABLE;
        uint32_t pd = LD32(pl + 0x13c4);
        if (out->prowler && sane(pd) && kernel_mapped(pd, 0x252)) for (unsigned k = 1; k <= 8; k++) out->moves[k] = LD8(pd + 0x247 + k);
        // a hunter's Hunter Arts equipped: u16 at +0x240, +0x242, +0x244 (table\\hunterArtsData's numbers; seen 2026-12-06
        // in the village, [1, 0, 0] as the save's own summary had them, 絶対回避 alone)
        if (!out->prowler && sane(pd) && kernel_mapped(pd, 0x246))
            for (unsigned k = 0; k < 3; k++) { uint16_t a = LD16(pd + 0x240 + 2 * k); out->arts[k] = a < 191 ? a : 0; }
    }
}

// A gesture (액션) as the game's own list starts it (traced 2026-12-06: its update 0x86ad40.. puts the number, from 1, at
// our player's +0x2544, which the player takes and plays), in the village or a quest
static uint32_t local_player_now(void) {
    uint32_t gc = LDG(A_G_GAMECONTROL), sp = LDG(A_G_SPLAYER);
    uint32_t slot = gc && kernel_mapped(gc, 0x34) ? LD32(gc + 0x30) : 4;
    uint32_t pl = sp && slot < 4 && kernel_mapped(sp, 0x2c) ? LD32(sp + 0x1c + 4 * slot) : 0;
    return sane(pl) && kernel_mapped(pl, 0x2548) ? pl : 0;
}
bool itembar_gesture(unsigned n) {
    uint32_t pl = local_player_now();
    if (!pl || n < 1 || n > 16 || LD32(pl + 0x2544)) return false;
    ST32(pl + 0x2544, n);
    return true;
}
