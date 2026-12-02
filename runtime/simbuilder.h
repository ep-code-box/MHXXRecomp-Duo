// The settings menu's build simulator (runtime/simbuilder.cpp): the skills wanted -> armor, decorations and a charm,
// from the gear data the lower screen's dex writes (dex_equipment.json, the patch's names) and the save's box.
#pragma once
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace sim {

struct Tier {
    int at = 0;
    std::string name;
};
struct Skill {
    int id = 0;
    std::string name;
    std::vector<Tier> tiers;
};
using Points = std::vector<std::pair<int, int>>;  // (skill tree, points)
struct Armor {
    int id = 0, part = 0, rarity = 0, slots = 0;
    bool male = false, female = false, blade = false, gunner = false, craft = false;
    std::string name;
    Points skills;
};
struct Weapon {
    int cls = 0, id = 0, rarity = 0;
    std::string name;
    std::vector<int> slots;  // by level (index 0 unused)
};
struct Deco {
    int id = 0, slots = 0, rarity = 0;
    std::string name;
    Points skills;
};
struct Target {
    int tree = 0, at = 0;
};
// A charm: the one worn, or one the game's appraisal could make (src >= 0: the Save tools can put it in the save)
struct Charm {
    int src = -1, first = -1, v1 = 0, second = -1, v2 = 0;  // (saveedit's table indexes)
    int kind = 0, slots = 0;
    Points skills;
    bool worn = false, owned = false;  // (owned: in the box)
};
struct Build {
    int cls = 0, style = 0;
    int weapon_cls = -1, weapon_id = 0, weapon_level = 0;  // (-1: no weapon)
    std::array<int, 5> armor = {-1, -1, -1, -1, -1};
    bool has_charm = false;
    Charm charm;
    std::array<std::vector<int>, 7> decos;
};
struct Active {
    int tree = 0, points = 0;
    std::string name;
    bool bad = false;
};
struct Result {
    Build build;
    int missing = 0, new_armor = 0, changed = 0;
    int free_slots = 0;                    // slots no decoration uses
    int lack_kinds = 0, lack_units = 0;    // materials the box lacks for the new armor and the decorations to make
    std::vector<std::pair<int, int>> lacking;  // (item, how many more)
    std::vector<Active> active;
    std::vector<std::pair<int, int>> decos_needed;  // (decoration, how many the build uses), the ones the box lacks
};
struct Options {
    int cls = 0, rarity = 10;
    int village = 0, hub = 0;  // progress: only gear whose materials quests up to these give (0: by rarity only)
    bool owned_only = false, suggest_charm = true;
    std::vector<Target> targets;
};

bool load(std::string &error);  // the gear data and the save's box (again: after a game save)
bool loaded();
const std::vector<Skill> &skills();
const Skill *skill(int tree);
const Armor *armor(int part, int id);
const Weapon *weapon(int cls, int id);
const Deco *deco(int id);
int save_class();  // the character's weapon type, -1 unknown
bool owns_armor(int part, int id);
int deco_available(int id);
int item_count(int id);  // in the box
const std::string &item_name(int id);
int progress_village();  // the save's (0: unknown)
int progress_hub();
// Where a recipe's materials first come from, beyond the progress given: "" (now), "마을 5★", "집회소 3★", ...
std::string unlock_text(const std::string &recipe, int village, int hub);
std::string armor_key(int part, int id);
std::string deco_key(int id);
std::string charm_text(const Charm &c);

void search(const Options &o);  // in the background
bool searching();
std::vector<Result> results();
std::string status();

// To the lower screen's wishlist (dex_wish_inbox.json): the build's gear, or the decorations it needs
bool wish_build(const Result &r, std::string &message);
bool wish_decos(const Result &r, std::string &message);

}  // namespace sim
