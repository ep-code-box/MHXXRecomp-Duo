// Read only: MHXX 1.5.1 blacksmith weapon-upgrade list. No inventory/save writes.
#include "rt.h"
#include "hle.h"
#include "shop_selection.h"
#include <string.h>
#ifdef __ANDROID__
#define SHOP_UPDATE 0x8e67d8u
static pthread_mutex_t shop_lock = PTHREAD_MUTEX_INITIALIZER;
static ShopSelection selected;
static uint64_t selected_at;
static bool selection_valid;
// The blacksmith's other lists (armor and weapon creation): the same rows (+0x28d4, 48 bytes, materials at +20) are
// assumed, and only the materials are passed on: the companion names the equipment only when they are exactly one
// recipe's (dex_builder_core.js shopWish). The creation list itself (main 3) names its rows: decode_shop.
static bool decode_craft(uint32_t owner, ShopSelection *out) {
    unsigned inner = LD8(owner + 5), type = LD16(owner + 0x5c), row = LD8(owner + 0x1f71), rows = LD16(owner + 0x64);
    if (inner == 25 || row >= 8 || row >= rows) return false;
    uint32_t entry = owner + 0x28d4 + row * 48;
    if (LD16(entry) & 0x210u) return false;
    *out = (ShopSelection){.craft = 1, .cls = type, .id = LD16(entry + 2)};
    unsigned count = 0;
    for (unsigned k = 0; k < 4; k++) {
        unsigned id = LD16(entry + 20 + 4 * k), qty = LD8(entry + 22 + 4 * k);
        if ((!id) != (!qty) || id >= 2991) return false;
        out->items[k] = id, out->quantities[k] = qty, count += id != 0;
    }
    return count != 0;
}
static bool decode_shop(uint32_t owner, ShopSelection *out) {
    if (owner < HEAP_BASE || owner > HEAP_MAX - 0x2a54u || !kernel_mapped(owner, 0x2a54)) return false;
    if (LD32(owner) != 0x199f728u) return false;
    if (LD8(owner + 4) == 3) {  // creation (seen on the device 2026-12-06): type 1..5 the armor part, 7..21 the weapon
        unsigned part = LD16(owner + 0x5c), row = LD8(owner + 0x1f71);  // class + 7; +2 the row's armor / weapon id
        if (part < 1 || part > 21 || part == 6 || part == 12 || row >= 8 || row >= LD16(owner + 0x64)) return false;
        uint32_t entry = owner + 0x28d4 + row * 48;
        if (LD16(entry) & 0x210u) return false;
        *out = (ShopSelection){.craft = 2, .cls = part, .id = LD16(entry + 2)};
        unsigned count = 0;
        for (unsigned k = 0; k < 4; k++) {
            unsigned id = LD16(entry + 20 + 4 * k), qty = LD8(entry + 22 + 4 * k);
            if ((!id) != (!qty) || id >= 2991) return false;
            out->items[k] = id, out->quantities[k] = qty, count += id != 0;
        }
        return out->id && count;
    }
    if (LD8(owner + 4) != 7) return false;
    // Verified against the running JP 1.5.1 UI: main 7, inner 25 is the upgrade target list.
    if (LD8(owner + 5) != 25) return decode_craft(owner, out);
    unsigned type = LD16(owner + 0x5c), row = LD8(owner + 0x1f71);
    if (type < 7 || type > 21 || type == 12 || row >= 8 || row >= LD16(owner + 0x64)) return false;
    uint32_t entry = owner + 0x28d4 + row * 48;
    // 0x10 = unavailable row; 0x200 = its weapon is still shown as ???. Do not reveal locked targets.
    if (LD16(entry) & 0x210u) return false;
    *out = (ShopSelection){.cls=type-7, .id=LD16(entry+2), .level=LD8(entry+9)+1,
                          .group=LD16(entry+6), .points=LD8(entry+10)};
    if (!out->id || out->level > 32) return false;
    unsigned count = 0;
    for (unsigned i=0; i<4; i++) {
        unsigned id = LD16(entry+20+4*i), qty = LD8(entry+22+4*i);
        if ((!id) != (!qty) || id >= 2991) return false;
        out->items[i] = id; out->quantities[i] = qty; count += id != 0;
    }
    return count != 0;
}
static void shop_update(Cpu *c) {
    uint32_t owner = c->r[0];
    fnhook_call_original(c, SHOP_UPDATE);
    ShopSelection snapshot = {0}; bool valid = decode_shop(owner, &snapshot);
    pthread_mutex_lock(&shop_lock);
    selected = snapshot; selection_valid = valid; selected_at = plat_now_ns();
    pthread_mutex_unlock(&shop_lock);
}
void shop_selection_init(void) { fnhook_set(SHOP_UPDATE, hle_register("dex:shop-selection", shop_update)); }
bool shop_selection_read(ShopSelection *out) {
    pthread_mutex_lock(&shop_lock);
    bool valid = selection_valid && plat_now_ns() - selected_at < 1500000000ull;
    if (valid) *out = selected;
    pthread_mutex_unlock(&shop_lock);
    return valid;
}
#else
void shop_selection_init(void) {}
bool shop_selection_read(ShopSelection *out) { (void)out; return false; }
#endif
