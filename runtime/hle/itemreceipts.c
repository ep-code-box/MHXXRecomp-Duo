// MHXX 1.5.1 non-quest storage receipts. Native updates perform every transfer.
// See docs/research/item-receipts-mhxx.md for the verified state/field contracts.
#include "../game/addr.h"
#include "../config.h"
#include "../hle.h"

#define RECEIPT_A 0x2000u
#define RECEIPT_B 0x4000u
#define RECEIPT_DIRS 0xf0u
#define RECEIPT_INITIAL_NS 300000000ull
#define RECEIPT_REPEAT_NS 70000000ull

typedef enum { RECEIPT_GUEST, RECEIPT_TRADE, RECEIPT_POUCH, RECEIPT_WIDGET } ReceiptKind;
typedef struct {
    ReceiptKind kind;
    uint32_t owner, source, count, cols, rows, page, cursor, trigger, directions;
} ReceiptView;
typedef struct {
    bool running;
    ReceiptView view;
    uint64_t next, last;
    uint64_t refused;  // (pouch -> box) the places the game would not send: passed over, not stopped at
} ReceiptRun;
static ReceiptRun receipt_run;

static bool receipt_memory(uint32_t p, uint64_t n) {
    return p && n && (uint64_t)p + n <= 0x100000000ull && kernel_mapped(p, n);
}
static uint32_t receipt_read32(uint32_t p) {
    return !(p & 3u) && receipt_memory(p, 4) ? LD32(p) : 0;
}
static uint32_t receipt_pad(void) {
    return receipt_read32(receipt_read32(A_REWARDBOX_G_PAD));
}
static bool receipt_view(ReceiptKind kind, uint32_t owner, ReceiptView *v) {
    *v = (ReceiptView){.kind = kind, .owner = owner};
    if (!config_live_quest_hold_send()) return false;
    if (kind == RECEIPT_POUCH) {
        // f_90b634 (seen 2026-12-06): the pouch -> box list. State u32 +0x44 = 0; cursor x/y/columns/rows/page at
        // +0x188..+0x18c; the item at page*rows*columns + y*columns + x of the pouch manager (+0x1a id, +0x1c count, 4
        // apart, as hle/itembar.c's); the shared pad as the guest's.
        if (!receipt_memory(owner, 0x190) || LD32(owner + 0x44) != 0) return false;
        uint32_t manager = receipt_read32(receipt_read32(A_ITEMBAR_POUCH_MANAGER_SLOT));
        if (!receipt_memory(manager, 0x1a + 50 * 4)) return false;
        v->source = manager + 0x1a;
        v->cursor = owner + 0x188;
        uint32_t pad = receipt_pad();
        if (!receipt_memory(pad, 0x6c38)) return false;
        v->trigger = pad + 0x6bfc; v->directions = pad + 0x6c34;
    } else if (kind == RECEIPT_WIDGET) {
        // f_3b3600, the reward list widget the newer screens share (seen 2026-12-06 in Meownster Hunters' reward box:
        // a press of A there sent one item through it). State u32 +0x10: 3 take into the pouch, 4 send to the box (1, 2
        // other lists); the items a vector at u32 +0x14 (its data +0, number +4; u16 id, u16 count, 4 apart); cursor
        // x/y/columns/rows/page at +0x58..+0x5c; the shared pad read directly.
        uint32_t st = receipt_memory(owner, 0x60) ? LD32(owner + 0x10) : 0;
        if (st != 3 && st != 4) return false;
        uint32_t vec = receipt_read32(owner + 0x14);
        if (!receipt_memory(vec, 8)) return false;
        v->source = LD32(vec); v->count = LD32(vec + 4);
        v->cursor = owner + 0x58;
        uint32_t pad = receipt_pad();
        if (!receipt_memory(pad, 0x6c38)) return false;
        v->trigger = pad + 0x6bfc; v->directions = pad + 0x6c34;
        if (!v->count || v->count > 256 || !receipt_memory(v->source, v->count * 4ull)) return false;
    } else if (kind == RECEIPT_GUEST) {
        // uUIGuestHunterResult::receipt, state 3 = take into the pouch, 4 = send to the box (seen 2026-12-06: 4 with
        // "아이템 박스로 보낸다" chosen); both pick from the same list.
        if (!receipt_memory(owner, 0x96) || (LD32(owner + 0x4c) != 3 && LD32(owner + 0x4c) != 4)) return false;
        v->source = LD32(owner + 0x3c); v->count = LD32(owner + 0x40);
        v->cursor = owner + 0x90;
        uint32_t pad = receipt_pad();
        if (!receipt_memory(pad, 0x6c38)) return false;
        v->trigger = pad + 0x6bfc; v->directions = pad + 0x6c34;
        if (!v->count || v->count > 256 || !receipt_memory(v->source, v->count * 4ull)) return false;
    } else {
        // uUITradeCenter's cargo receipt sub-update, state byte +7: 1 take into the pouch, 2 send to the box (seen
        // 2026-12-06 with "아이템을 박스로 보낸다" chosen; both the same list update, 0x74dfc4), 3 the sale.
        if (!receipt_memory(owner, 0x2b2) || (LD8(owner + 7) != 1 && LD8(owner + 7) != 2)) return false;
        v->source = receipt_read32(receipt_read32(A_RECEIPTS_TRADE_G_MANAGER));
        if (!v->source || !receipt_memory(v->source + 0xea4, 3 * 0x88)) return false;
        v->cursor = owner + 0x2ac;
        v->trigger = owner + 0x80; v->directions = owner + 0x84;
    }
    v->cols = LD8(v->cursor + 2); v->rows = LD8(v->cursor + 3); v->page = LD16(v->cursor + 4);
    if (!v->cols || !v->rows || v->cols > 32 || v->rows > 32) return false;
    if (kind == RECEIPT_POUCH) {
        // the pouch's first page (its items; the next pages hold ammo and coatings)
        if (v->page || v->cols * v->rows > 50) return false;
        v->count = v->cols * v->rows;
    }
    if (kind == RECEIPT_TRADE) {
        // The original hard-codes 10 columns, 3 rows per trade order, three orders.
        if (v->cols != 10 || v->rows > 9 || v->page) return false;
        v->count = v->cols * v->rows;
    }
    return LD8(v->cursor) < v->cols && LD8(v->cursor + 1) < v->rows;
}
static uint32_t receipt_index(const ReceiptView *v) {
    return v->page * v->cols * v->rows + LD8(v->cursor + 1) * v->cols + LD8(v->cursor);
}
static uint32_t receipt_slot(const ReceiptView *v, uint32_t i) {
    if (i >= v->count) return 0;
    if (v->kind != RECEIPT_TRADE) return v->source + i * 4;
    return v->source + 0xea4 + (i / 30) * 0x88 + 0x10 + (i % 30) * 4;
}
static void receipt_cursor(const ReceiptView *v, uint32_t i) {
    uint32_t per = v->cols * v->rows;
    ST8(v->cursor, i % v->cols);
    ST8(v->cursor + 1, (i % per) / v->cols);
    ST16(v->cursor + 4, i / per);
}
static bool receipt_next(const ReceiptView *v, uint32_t after) {
    for (uint32_t step = 1; step <= v->count; step++) {
        uint32_t i = (after + step) % v->count, slot = receipt_slot(v, i);
        if (i < 64 && (receipt_run.refused >> i & 1)) continue;
        if (slot && LD16(slot) && LD16(slot + 2)) { receipt_cursor(v, i); return true; }
    }
    return false;
}
static bool receipt_same(const ReceiptView *a, const ReceiptView *b) {
    return a->kind == b->kind && a->owner == b->owner && a->source == b->source &&
        a->count == b->count && a->cols == b->cols && a->rows == b->rows;
}
static void receipt_update(Cpu *c, ReceiptKind kind, uint32_t fn) {
    uint32_t owner = c->r[0];
    ReceiptView v, post;
    bool active = receipt_view(kind, owner, &v);
    uint64_t now = plat_now_ns();
    uint32_t trigger = active ? LD32(v.trigger) : 0, dirs = active ? LD32(v.directions) : 0;
    bool cancel = (trigger & (RECEIPT_B | RECEIPT_DIRS)) || (dirs & RECEIPT_DIRS);
    if (!active || cancel || (receipt_run.running && (!receipt_same(&receipt_run.view, &v) ||
        now - receipt_run.last > 500000000ull))) receipt_run.running = false;
    if (active && !cancel && !receipt_run.running && (trigger & RECEIPT_A)) {
        receipt_run.running = true; receipt_run.view = v; receipt_run.refused = 0;
        receipt_run.next = now + RECEIPT_INITIAL_NS;
        LOG("[receipts] start kind=%u screen=%x count=%u\n", kind, owner, v.count);
    }
    receipt_run.last = now;
    uint32_t index = active ? receipt_index(&v) : 0;
    uint32_t slot = receipt_run.running ? receipt_slot(&v, index) : 0;
    uint32_t before = slot ? LD32(slot) : 0;
    bool repeat = receipt_run.running && now >= receipt_run.next;
    if (repeat) {
        ST32(v.trigger, RECEIPT_A);
        ST32(v.directions, dirs & ~RECEIPT_DIRS);
    }
    fnhook_call_original(c, fn);  // exactly once: inventory, limits, flags and sounds stay native
    if (repeat) { ST32(v.trigger, trigger); ST32(v.directions, dirs); }
    if (!receipt_run.running) return;
    if (!receipt_view(kind, owner, &post) || !receipt_same(&v, &post)) {
        receipt_run.running = false; return;
    }
    bool attempted = repeat || (trigger & RECEIPT_A);
    if (!attempted) return;
    uint32_t after = slot ? LD32(slot) : 0;
    if ((before & 0xffffu) && (after & 0xffffu)) {
        if (kind == RECEIPT_POUCH && before == after) {  // (an item the game keeps in the pouch: on to the next)
            if (index < 64) receipt_run.refused |= 1ull << index;
            if (!receipt_next(&post, index)) receipt_run.running = false;
        } else if ((before & 0xffffu) != (after & 0xffffu) || (after >> 16) >= (before >> 16)) {
            receipt_run.running = false;
            LOG("[receipts] stopped: transfer refused or list changed\n");
        } else receipt_cursor(&post, index);  // partial stack: finish this item before moving on
    } else if (!receipt_next(&post, index)) receipt_run.running = false;
    if (repeat) receipt_run.next = now + RECEIPT_REPEAT_NS;
}
static void guest_receipts(Cpu *c) { receipt_update(c, RECEIPT_GUEST, A_RECEIPTS_FN_GUEST); }
static void trade_receipts(Cpu *c) { receipt_update(c, RECEIPT_TRADE, A_RECEIPTS_FN_TRADE); }
static void pouch_receipts(Cpu *c) { receipt_update(c, RECEIPT_POUCH, A_RECEIPTS_FN_POUCH); }
static void widget_receipts(Cpu *c) { receipt_update(c, RECEIPT_WIDGET, A_RECEIPTS_FN_WIDGET); }
void itemreceipts_init(void) {
    fnhook_set(A_RECEIPTS_FN_GUEST, hle_register("receipts:guest", guest_receipts));
    fnhook_set(A_RECEIPTS_FN_TRADE, hle_register("receipts:trade", trade_receipts));
    fnhook_set(A_RECEIPTS_FN_POUCH, hle_register("receipts:pouch", pouch_receipts));
    fnhook_set(A_RECEIPTS_FN_WIDGET, hle_register("receipts:widget", widget_receipts));
}
