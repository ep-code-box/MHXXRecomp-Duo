#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    uint32_t craft;  // 0: a weapon upgrade (cls, id, level); 1: another blacksmith list's row, its materials only;
                     // 2: a creation row (cls = the list's type: 1..5 an armor part, 7..21 a weapon class + 7; id)
    uint32_t cls, id, level, group, points;
    uint16_t items[4], quantities[4];
} ShopSelection;
void shop_selection_init(void);
bool shop_selection_read(ShopSelection *out);
