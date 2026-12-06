// The mouse wheel on the item bar (runtime/hle/itembar.c)
#pragma once

void itembar_init(void);         // hooks the player's item bar handler
void itembar_scroll(int steps);  // wheel notches: < 0 the item to the left, > 0 to the right (any thread)

#include <stdbool.h>
#include <stdint.h>
#define ITEMBAR_SLOTS 50
typedef struct {
    uint16_t ids[ITEMBAR_SLOTS], quantities[ITEMBAR_SLOTS], selected;
    uint64_t updated_ns;
    bool may_select;
    unsigned result; // 0 none, 1 queued, 2 selected, 3 unavailable, 4 busy
    bool prowler;    // the Prowler's support-move bar: moves[1..8] the equipped moves (spt_act_base ids), selected one of them
    uint8_t moves[9];
    uint16_t arts[3];       // (itembar_read_now: a hunter's Hunter Arts equipped, the game's order; 0 none)
    // a combination from the panel (itembar_mix): 0 none, 1 queued, 2 made, 3 failed, 4 not now, 5 the materials missing;
    // the item and number the game gave
    unsigned mix_result;
    uint16_t mix_item, mix_count;
    bool mix_known_valid;
    bool mode_valid;        // (itembar_read_now: our player found, prowler its mode)
    uint8_t mix_known[32];  // the recipes the game shows (its combination list's: a bit by table\itemPreData's number)
} ItembarSnapshot;
bool itembar_snapshot(ItembarSnapshot *out);
bool itembar_select(uint16_t item_id); // Selection only, never item use.
bool itembar_select_move(uint8_t move); // the Prowler's: a support move into hand (selection only, never its use)
void itembar_cancel_selection(void);
bool itembar_mix(uint16_t recipe); // combine one, from the pouch, as the game's combination list does
void itembar_read_now(ItembarSnapshot *out); // the pouch and the recipes shown, read now (any thread, any screen)
bool itembar_gesture(unsigned n); // a gesture (1..16, the game's list's order), as its list starts one
