// Save tools for the settings menu (runtime/services/saveedit.c): distribution-style Palicoes with the skills a
// normal Palico can't learn, and charms the game itself could make, written into the save file on the title screen.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t tree;
    int8_t lo, hi;
} SaveEditSkill;

void saveedit_halfwidth(char *s);  // fullwidth Latin -> ASCII, in place
bool saveedit_ready(void);          // the game's tables read (once); false: not this game's files
bool saveedit_at_title(void);       // the title sequence runs (no save in use): the tools may write
const char *saveedit_tree_name(int tree);   // a skill tree's name (Korean with the patch)
const char *saveedit_kind_name(int kind);   // a charm's name (1..10)
const char *saveedit_source_name(int src);  // the 부적 item the charm comes from (0..3)
int saveedit_second_chance(int src);        // percent: 0, 65, 75, 85
int saveedit_skills(int src, int which, const SaveEditSkill **out);  // which 0: first skill's table, 1: second's
// The slot counts the game could give (bit n: n slots) and, for each, the charm's kind via kinds[n].
// second < 0: no second skill. Values must be in their records' ranges and not 0.
int saveedit_charm_slots(int src, int first, int v1, int second, int v2, int kinds[4]);
// Writes into the save (title screen only), after a backup; msg: what happened, in the menu's words.
bool saveedit_add_charm(int src, int first, int v1, int second, int v2, int slots, char *msg, int size);
bool saveedit_add_dlc_palicos(char *msg, int size);
// The distribution Palicoes of bonus/DLC_CATS.js (SilverJolteon's Save Manager data, put there by the player)
#define SPECIAL_SLOTS_MAX 50
int saveedit_dist_count(void);  // 0: no file
bool saveedit_dist_info(int i, char *name, int nsize, int *type, char *own, int osize, int *number);
int saveedit_dist_listed(uint8_t numbers[SPECIAL_SLOTS_MAX], int *free_places, bool hired[256]);  // -1: not in the game
bool saveedit_dist_change(const int *which, int n, bool take, char *msg, int size);  // into / out of the special hire list, in the game
int saveedit_dlc_palicos_broken(void);                 // DLCn Palicoes with more than 10 skills (-1 no save)
bool saveedit_dlc_palicos_repair(char *msg, int size);  // their skills shared out again, 8 each (title only)
int saveedit_dlc_palicos_present(void);  // -1 unknown (no save), else how many DLCn Palicoes the save has
uint8_t *saveedit_read_character(uint32_t *base);
// Into the game's memory, for a character in play: a charm (the game's rules) into the equipment
// box, decorations (item ids, how many) into the item box, to wear right away; saving keeps them
bool saveedit_in_game(void);
bool saveedit_live_add_charm(int src, int first, int v1, int second, int v2, int slots, char *msg, int size);
bool saveedit_live_add_dlc_palicos(char *msg, int size);  // (into the special hire list)
bool saveedit_live_dlc_palicos_repair(char *msg, int size);  // (the hired ones and the special hire list's, in memory)
bool saveedit_live_add_items(const int *ids, const int *counts, int n, char *msg, int size);  // the save file (malloc'd, 0x481dac bytes) and the character in use, or NULL

#ifdef __cplusplus
}
#endif
