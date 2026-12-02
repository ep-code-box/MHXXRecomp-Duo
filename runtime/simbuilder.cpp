// The settings menu's build simulator: the skills wanted -> the armor, decorations and charm that give them.
//
// Its gear data is the lower screen's (android/res/raw/dex_equipment.json, made from the player's game files, with
// the Korean patch's names: the dex writes it to the app's files folder as it loads, DexBuilder.java), so the two
// screens name things alike. What the player owns comes from the save (as DexInventory.java reads it): the box's
// gear (character + 0x62ee, 2000 entries of 36 bytes: type & 31 at +0, id +2, decorations +6, a charm's skills +12),
// the items box (+0x278, 2300 packed 19-bit slots) and the worn set (+0x23b39).
//
// The rules are the dex's (dex_builder_core.js calculate / fillDecos / searchBuilds), so both give the same points:
// the torso-up armor doubles the body, the charm counts after 神秘 / 護石強化, decorations fill the slots greedily.
// The search keeps the weapon, takes 16 pieces a part by their target points and slots, beams 180 sets through the
// five parts and the charm, then fills decorations for the best 25 and returns 5. Charms are the worn one or, with
// "suggest", ones the game's appraisal can make (services/saveedit.c: its tables, its slot odds), which the Save
// tools tab can then put in the save on the title screen.
//
// The lower screen's wishlist takes what the menu sends through dex_wish_inbox.json in the same folder (a JSON list
// of wishes, the page's own form); the page reads and deletes it every 2 s.
#include "simbuilder.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>

#include "services/saveedit.h"

extern "C" void rt_log(const char *fmt, ...);
#ifdef __ANDROID__
extern "C" const char *android_home(void);
#endif

namespace sim {
namespace {

// ---- a small JSON reader (the gear data: 3.5 MB once)
struct J {
    enum Type { Null, Bool, Num, Str, Arr, Obj } t = Null;
    double n = 0;
    std::string s;
    std::vector<J> a;
    std::vector<std::pair<std::string, J>> o;
    const J *get(const char *k) const {
        for (auto &e : o)
            if (e.first == k) return &e.second;
        return nullptr;
    }
    int i(const char *k, int def = 0) const {
        const J *v = get(k);
        return v && (v->t == Num || v->t == Bool) ? (int)v->n : def;
    }
    std::string str(const char *k) const {
        const J *v = get(k);
        if (!v || v->t != Str) return std::string();
        std::string s = v->s;
        saveedit_halfwidth(&s[0]);
        s.resize(strlen(s.c_str()));
        return s;
    }
};
struct Parser {
    const char *p, *end;
    void ws() {
        while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    }
    static void put(std::string &out, unsigned c) {
        if (c < 0x80) out += (char)c;
        else if (c < 0x800) out += (char)(0xc0 | c >> 6), out += (char)(0x80 | (c & 63));
        else if (c < 0x10000) out += (char)(0xe0 | c >> 12), out += (char)(0x80 | (c >> 6 & 63)), out += (char)(0x80 | (c & 63));
        else out += (char)(0xf0 | c >> 18), out += (char)(0x80 | (c >> 12 & 63)), out += (char)(0x80 | (c >> 6 & 63)), out += (char)(0x80 | (c & 63));
    }
    unsigned hex4() {
        unsigned v = 0;
        for (int k = 0; k < 4 && p < end; k++, p++) {
            char c = *p;
            v = v << 4 | (unsigned)(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
        }
        return v;
    }
    bool string(std::string &out) {
        if (p >= end || *p != '"') return false;
        p++;
        while (p < end && *p != '"') {
            if (*p != '\\') { out += *p++; continue; }
            if (++p >= end) return false;
            char c = *p++;
            switch (c) {
            case 'n': out += '\n'; break;
            case 't': out += '\t'; break;
            case 'r': out += '\r'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'u': {
                unsigned u = hex4();
                if (u >= 0xd800 && u < 0xdc00 && p + 6 <= end && p[0] == '\\' && p[1] == 'u') {
                    p += 2;
                    unsigned lo = hex4();
                    u = 0x10000 + ((u - 0xd800) << 10) + (lo - 0xdc00);
                }
                put(out, u);
                break;
            }
            default: out += c;
            }
        }
        if (p >= end) return false;
        p++;
        return true;
    }
    bool value(J &v, int depth = 0) {
        ws();
        if (p >= end || depth > 64) return false;
        char c = *p;
        if (c == '{') {
            v.t = J::Obj;
            p++;
            ws();
            if (p < end && *p == '}') { p++; return true; }
            for (;;) {
                ws();
                std::string k;
                if (!string(k)) return false;
                ws();
                if (p >= end || *p++ != ':') return false;
                v.o.emplace_back(std::move(k), J());
                if (!value(v.o.back().second, depth + 1)) return false;
                ws();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == '}') { p++; return true; }
                return false;
            }
        }
        if (c == '[') {
            v.t = J::Arr;
            p++;
            ws();
            if (p < end && *p == ']') { p++; return true; }
            for (;;) {
                v.a.emplace_back();
                if (!value(v.a.back(), depth + 1)) return false;
                ws();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == ']') { p++; return true; }
                return false;
            }
        }
        if (c == '"') { v.t = J::Str; return string(v.s); }
        if (!strncmp(p, "true", 4)) { v.t = J::Bool, v.n = 1, p += 4; return true; }
        if (!strncmp(p, "false", 5)) { v.t = J::Bool, v.n = 0, p += 5; return true; }
        if (!strncmp(p, "null", 4)) { v.t = J::Null, p += 4; return true; }
        char *e = nullptr;
        v.t = J::Num;
        v.n = strtod(p, &e);
        if (e == p) return false;
        p = e;
        return true;
    }
};
Points points(const J *v) {
    Points out;
    if (v && v->t == J::Arr)
        for (auto &x : v->a)
            if (x.t == J::Arr && x.a.size() >= 2) out.emplace_back((int)x.a[0].n, (int)x.a[1].n);
    return out;
}

std::string data_dir() {
#ifdef __ANDROID__
    return android_home();
#else
    return ".";
#endif
}
std::string read_text(const std::string &path) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return {};
    std::string s;
    char b[65536];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
    fclose(f);
    return s;
}

// ---- the data
std::vector<Skill> g_skills;
std::unordered_map<int, int> g_skill_at;  // tree -> index
std::vector<Armor> g_armor[6];            // by part 1..5
std::unordered_map<int, int> g_armor_at[6];
std::map<std::pair<int, int>, Weapon> g_weapons;
std::vector<Deco> g_decos;
std::unordered_map<int, int> g_deco_at;
bool g_loaded;
// the save
int g_cls = -1, g_style = 0, g_gender = -1;
std::set<std::pair<int, int>> g_owned;  // (part, id)
std::unordered_map<int, int> g_deco_avail;
Build g_worn;
bool g_worn_charm;
std::vector<Charm> g_box_charms;                              // the charms in the box (not the worn one)
std::unordered_map<int, int> g_items;                         // the box's items (materials)
std::unordered_map<int, std::pair<int, int>> g_reach;          // item -> earliest (village star, hub level) its quests give it
std::unordered_map<std::string, std::vector<std::pair<int, int>>> g_recipe;  // "a:part:id", "d:id" -> materials (first way)
std::unordered_map<int, std::string> g_item_names;
int g_village, g_hub;

constexpr int TORSO_UP = 203, SECRET = 204, CHARM_UP = 205;

void read_save() {
    g_owned.clear(), g_deco_avail.clear(), g_worn = Build(), g_worn_charm = false, g_cls = -1;
    g_box_charms.clear(), g_items.clear(), g_village = g_hub = 0;
    uint32_t base = 0;
    uint8_t *b = saveedit_read_character(&base);
    if (!b) return;
    auto u16 = [&](uint32_t p) { return (int)(b[p] | b[p + 1] << 8); };
    for (int i = 0; i < 2300; i++) {  // (the items box: decorations are items too)
        uint32_t bit = (uint32_t)i * 19, p = base + 0x278 + bit / 8;
        uint64_t v = 0;
        for (int j = 0; j < 4; j++) v |= (uint64_t)b[p + j] << (8 * j);
        int x = (int)(v >> (bit % 8) & 0x7ffff), id = x & 4095, count = x >> 12;
        if (id > 0 && count > 0) g_deco_avail[id] += count, g_items[id] += count;
    }
    struct Gear { int type, id, level; std::vector<int> decos; Points skills; int slots; };
    std::unordered_map<int, Gear> box;
    for (int i = 0; i < 2000; i++) {
        uint32_t p = base + 0x62ee + (uint32_t)i * 36;
        int w = u16(p), type = w & 31;
        if (!type) continue;
        Gear g{type, u16(p + 2), ((w >> 5) & 31) + 1, {}, {}, 0};
        for (int j = 0; j < 3; j++) {
            int d = u16(p + 6 + 2 * j);
            if (d > 0) g.decos.push_back(d), g_deco_avail[d]++;  // (worn in gear: the player can take it out)
        }
        if (type == 6) {
            for (int j = 0; j < 2; j++)
                if (b[p + 12 + j]) g.skills.emplace_back(b[p + 12 + j], (int8_t)b[p + 14 + j]);
            g.slots = b[p + 16];
        }
        if (type >= 1 && type <= 5) g_owned.insert({type, g.id});
        box[i] = g;
    }
    g_village = u16(base + 0x2c4da), g_hub = u16(base + 0x2c4dc);  // (the highest stars open: DexSaveProgress.java)
    if (g_village < 1 || g_village > 10) g_village = 0;
    if (g_hub < 1 || g_hub > 13) g_hub = 0;
    int worn_box = u16(base + 0x23b39 + 6 * 2);
    for (auto &[i, g] : box)
        if (g.type == 6 && i != worn_box && !g.skills.empty()) {
            Charm c;
            c.skills = g.skills, c.slots = g.slots, c.owned = true;
            g_box_charms.push_back(c);
        }
    int cls = b[base + 0x23b47];
    g_cls = cls == 15 ? 7 : cls;
    g_style = b[base + 0x23b4c];
    g_gender = b[base + 0x23b4b];
    g_worn.cls = g_cls, g_worn.style = g_style;
    for (int i = 0; i < 7; i++) {
        auto it = box.find(u16(base + 0x23b39 + i * 2));
        if (it == box.end()) continue;
        const Gear &g = it->second;
        if (i == 0 && g.type >= 7) g_worn.weapon_cls = g.type - 7, g_worn.weapon_id = g.id, g_worn.weapon_level = g.level;
        if (i >= 1 && i <= 5) g_worn.armor[i - 1] = g.id;
        if (i == 6 && g.type == 6) {
            g_worn_charm = true;
            g_worn.has_charm = true;
            g_worn.charm.worn = true;
            g_worn.charm.skills = g.skills;
            g_worn.charm.slots = g.slots;
        }
    }
    free(b);
}

// ---- progress: a recipe can be made by (village star, hub level) when each material comes from a quest open by
// then in one of the two (materials no quest gives, gathered or bought, count as there from the start)
bool reachable(const std::string &key, int village, int hub) {
    auto it = g_recipe.find(key);
    if (it == g_recipe.end()) return false;
    for (auto &[id, n] : it->second) {
        auto r = g_reach.find(id);
        if (r != g_reach.end() && r->second.first > village && r->second.second > hub) return false;
    }
    return true;
}

// ---- the rules (dex_builder_core.js)
struct Calc {
    int totals[256];
    int deficit;
};
int weapon_slots(const Build &b) {
    if (b.weapon_cls < 0) return 0;
    auto it = g_weapons.find({b.weapon_cls, b.weapon_id});
    if (it == g_weapons.end()) return 0;
    const auto &s = it->second.slots;
    return b.weapon_level >= 0 && b.weapon_level < (int)s.size() ? s[b.weapon_level] : 0;
}
std::array<int, 7> slots_of(const Build &b) {
    std::array<int, 7> c{};
    c[0] = weapon_slots(b);
    for (int p = 1; p <= 5; p++)
        if (const Armor *a = armor(p, b.armor[p - 1])) c[p] = a->slots;
    c[6] = b.has_charm ? b.charm.slots : 0;
    return c;
}
void calculate(const Build &b, int totals[256]) {
    int part[7][256];
    memset(part, 0, sizeof part);
    int torso = 0;
    auto add = [](int *to, const Points &pts) {
        for (auto &[t, v] : pts)
            if (t != TORSO_UP && t >= 0 && t < 256) to[t] += v;
    };
    for (int p = 1; p <= 5; p++)
        if (const Armor *a = armor(p, b.armor[p - 1])) {
            add(part[p], a->skills);
            for (auto &x : a->skills)
                if (x.first == TORSO_UP) { torso++; break; }
        }
    if (b.has_charm) add(part[6], b.charm.skills);
    for (int p = 0; p < 7; p++)
        for (int id : b.decos[p])
            if (const Deco *d = deco(id)) add(part[p], d->skills);
    memset(totals, 0, sizeof(int) * 256);
    for (int p = 0; p < 6; p++)
        for (int t = 0; t < 256; t++) totals[t] += part[p][t] * (p == 2 ? 1 + torso : 1);
    int secret_raw = totals[SECRET] + part[6][SECRET], boost_raw = totals[CHARM_UP] + part[6][CHARM_UP];
    bool secret = secret_raw >= 10, boost = boost_raw + (secret && boost_raw != 0 ? 2 : 0) >= 10;
    for (int t = 0; t < 256; t++) totals[t] += part[6][t] * (boost ? 2 : 1);
    if (secret)
        for (int t = 0; t < 256; t++)
            if (totals[t] && t != TORSO_UP) totals[t] += 2;
}
int deficit(const int totals[256], const std::vector<Target> &targets) {
    int d = 0;
    for (auto &t : targets) d += std::max(0, t.at - totals[t.tree]);
    return d;
}
bool wanted(const Points &pts, const std::vector<Target> &targets) {
    for (auto &[t, v] : pts)
        if (v > 0)
            for (auto &g : targets)
                if (g.tree == t) return true;
    return false;
}
// a decoration the build may use: one in hand, or one that can be made (by the progress, else the rarity)
bool deco_ok(const Deco &d, const Options &o) {
    if (deco_available(d.id) > 0) return true;
    std::string k = "d:" + std::to_string(d.id);
    if (o.village || o.hub) return reachable(k, o.village, o.hub);
    return d.rarity <= o.rarity && g_recipe.count(k);
}
Build fill_decos(Build b, const std::vector<Target> &targets, const Options &o) {
    for (auto &d : b.decos) d.clear();
    int totals[256];
    calculate(b, totals);
    int score = deficit(totals, targets);
    for (int step = 0; step < 21 && score > 0; step++) {
        int best_p = -1, best_id = 0, best_score = score, best_slots = 0;
        auto caps = slots_of(b);
        for (int p = 0; p < 7; p++) {
            int used = 0;
            for (int id : b.decos[p]) used += deco(id)->slots;
            int free = caps[p] - used;
            for (const Deco &d : g_decos) {
                if (d.slots < 1 || d.slots > free || !wanted(d.skills, targets) || !deco_ok(d, o)) continue;
                b.decos[p].push_back(d.id);
                calculate(b, totals);
                int s = deficit(totals, targets);
                b.decos[p].pop_back();
                if (s < score && (best_p < 0 || s < best_score || (s == best_score && d.slots < best_slots)))
                    best_p = p, best_id = d.id, best_score = s, best_slots = d.slots;
            }
        }
        if (best_p < 0) break;
        b.decos[best_p].push_back(best_id);
        score = best_score;
    }
    return b;
}

// charms the appraisal could make that help: the best value of a target skill (and a second one), with the most
// slots those values allow; and one with as many slots as possible for decorations
std::vector<Charm> charm_choices(const std::vector<Target> &targets) {
    std::vector<Charm> out;
    auto is_target = [&](int tree) {
        for (auto &t : targets)
            if (t.tree == tree) return true;
        return false;
    };
    for (int src = 0; src < 4; src++) {
        const SaveEditSkill *one = nullptr, *two = nullptr;
        int n1 = saveedit_skills(src, 0, &one), n2 = saveedit_skills(src, 1, &two);
        auto make = [&](int i1, int v1, int i2, int v2) {
            int kinds[4];
            int mask = saveedit_charm_slots(src, i1, v1, i2, v2, kinds);
            if (!mask) return;
            Charm c;
            c.src = src, c.first = i1, c.v1 = v1, c.second = i2, c.v2 = v2;
            c.slots = mask & 8 ? 3 : mask & 4 ? 2 : mask & 2 ? 1 : 0;
            c.kind = kinds[c.slots];
            c.skills.emplace_back(one[i1].tree, v1);
            if (i2 >= 0) c.skills.emplace_back(two[i2].tree, v2);
            out.push_back(c);
        };
        for (int i = 0; i < n1; i++) {
            if (!is_target(one[i].tree) || one[i].hi <= 0) continue;
            make(i, one[i].hi, -1, 0);
            for (int v = one[i].hi - 1; v >= 1 && v >= one[i].hi / 2; v--) make(i, v, -1, 0);  // (lower: maybe more slots)
            if (saveedit_second_chance(src))
                for (int k = 0; k < n2; k++)
                    if (is_target(two[k].tree) && two[k].hi > 0 && two[k].tree != one[i].tree) make(i, one[i].hi, k, two[k].hi);
        }
        // the slots: the lowest positive first skill a record allows
        for (int i = 0; i < n1; i++)
            if (one[i].lo <= 1 && one[i].hi >= 1) { make(i, 1, -1, 0); break; }
    }
    auto value = [&](const Charm &c) {
        double s = c.slots * 3.0;
        for (auto &[t, v] : c.skills)
            for (auto &g : targets)
                if (g.tree == t && v > 0) s += std::min(v, g.at) * 4.0;
        return s;
    };
    std::stable_sort(out.begin(), out.end(), [&](const Charm &a, const Charm &b) { return value(a) > value(b); });
    std::vector<Charm> kept;
    std::set<std::string> seen;
    for (auto &c : out) {
        std::string key;
        for (auto &[t, v] : c.skills) key += std::to_string(t) + ":" + std::to_string(v) + ",";
        key += std::to_string(c.slots);
        if (seen.insert(key).second) kept.push_back(c);
        if (kept.size() >= 10) break;
    }
    return kept;
}

std::mutex g_lock;
std::vector<Result> g_results;
std::atomic<bool> g_busy{false};
std::string g_status;

void run(Options o) {
    std::vector<Result> found;
    std::string status;
    Build current = g_worn;
    current.cls = o.cls;
    if (current.weapon_cls != o.cls) current.weapon_cls = -1;  // (another weapon type: no slots from the worn one)
    bool gunner = o.cls == 4 || o.cls == 6 || o.cls == 10;
    std::array<std::vector<const Armor *>, 5> cand;
    for (int p = 1; p <= 5; p++) {
        std::vector<const Armor *> list;
        for (const Armor &a : g_armor[p]) {
            if (!a.id || !(gunner ? a.gunner : a.blade)) continue;
            if (g_gender >= 0 && !(g_gender == 0 ? a.male : a.female)) continue;
            bool own = owns_armor(p, a.id);
            if (o.owned_only && !own) continue;
            if (!own) {
                if (!a.craft) continue;
                if (o.village || o.hub ? !reachable(armor_key(p, a.id), o.village, o.hub) : a.rarity > o.rarity) continue;
            }
            list.push_back(&a);
        }
        auto score = [&](const Armor *a) {
            double s = a->slots * 1.1;
            for (auto &[t, n] : a->skills) {
                if (t == TORSO_UP) s += 4;
                for (auto &g : o.targets)
                    if (g.tree == t) s += std::max(0, n) * 4;
            }
            return s;
        };
        std::stable_sort(list.begin(), list.end(), [&](const Armor *a, const Armor *b) {
            double x = score(a), y = score(b);
            return x != y ? x > y : a->rarity > b->rarity;
        });
        const Armor *worn = armor(p, current.armor[p - 1]);
        if (list.size() > 16) list.resize(16);
        if (worn && std::find(list.begin(), list.end(), worn) == list.end() && (!o.owned_only || owns_armor(p, worn->id))) {
            if (list.size() >= 16) list[15] = worn;
            else list.push_back(worn);
        }
        if (list.empty()) {
            std::lock_guard<std::mutex> l(g_lock);
            g_results.clear();
            g_status = "조건에 맞는 방어구가 없는 부위가 있어요";
            g_busy = false;
            return;
        }
        cand[p - 1] = list;
    }
    std::vector<Charm> charms;
    if (g_worn_charm) charms.push_back(g_worn.charm);
    {  // the box's charms: the ones that help most (the targets' points, then slots)
        std::vector<std::pair<double, const Charm *>> mine;
        for (auto &c : g_box_charms) {
            double v = c.slots * 3.0;
            for (auto &[t, n] : c.skills)
                for (auto &g : o.targets)
                    if (g.tree == t && n > 0) v += std::min(n, g.at) * 4.0;
            mine.push_back({v, &c});
        }
        std::stable_sort(mine.begin(), mine.end(), [](auto &a, auto &b) { return a.first > b.first; });
        for (size_t k = 0; k < mine.size() && k < 8; k++) charms.push_back(*mine[k].second);
    }
    if (o.suggest_charm)
        for (auto &c : charm_choices(o.targets)) charms.push_back(c);
    if (charms.empty()) charms.push_back(Charm());  // (none)
    struct State { Build b; double score; };
    std::vector<State> beam{{current, 0}};
    for (auto &a : beam[0].b.armor) a = -1;
    beam[0].b.has_charm = false;
    int totals[256];
    for (int step = 0; step < 6; step++) {
        std::vector<State> next;
        for (const State &st : beam) {
            int n = step < 5 ? (int)cand[step].size() : (int)charms.size();
            for (int k = 0; k < n; k++) {
                State s = st;
                if (step < 5) s.b.armor[step] = cand[step][k]->id;
                else {
                    s.b.charm = charms[k];
                    s.b.has_charm = charms[k].worn || charms[k].owned || charms[k].src >= 0;
                }
                calculate(s.b, totals);
                double covered = 0;
                for (auto &t : o.targets) covered += std::min(t.at, std::max(0, totals[t.tree]));
                int changed = 0, slots = 0;
                for (int j = 0; j < 5; j++) {
                    if (s.b.armor[j] < 0) continue;
                    if (s.b.armor[j] != current.armor[j]) changed++;
                    if (const Armor *a = armor(j + 1, s.b.armor[j])) slots += a->slots;
                }
                if (s.b.has_charm) slots += s.b.charm.slots;
                if (s.b.has_charm && s.b.charm.src >= 0) changed++;  // (a charm to add: a little less good than the worn one)
                s.score = covered * 10 - changed * 0.5 + slots;
                next.push_back(std::move(s));
            }
        }
        std::stable_sort(next.begin(), next.end(), [](const State &a, const State &b) { return a.score > b.score; });
        if (next.size() > 180) next.resize(180);
        beam.swap(next);
    }
    std::set<std::string> seen;
    for (size_t i = 0, tried = 0; i < beam.size() && tried < 25; i++) {
        std::string pre;
        for (int a : beam[i].b.armor) pre += std::to_string(a) + ",";
        if (seen.count(pre)) continue;
        tried++;
        Build b = fill_decos(beam[i].b, o.targets, o);
        std::string key;  // (one candidate an armor set: the beam keeps its best charm first)
        for (int a : b.armor) key += std::to_string(a) + ",";
        if (!seen.insert(key).second) continue;
        Result r;
        r.build = b;
        calculate(b, totals);
        r.missing = deficit(totals, o.targets);
        for (int j = 0; j < 5; j++) {
            if (b.armor[j] >= 0 && !owns_armor(j + 1, b.armor[j])) r.new_armor++;
            if (b.armor[j] != g_worn.armor[j]) r.changed++;
        }
        for (int t = 0; t < 256; t++) {
            if (!totals[t]) continue;
            const Skill *sk = skill(t);
            if (!sk) continue;
            const Tier *best = nullptr;
            for (auto &x : sk->tiers)
                if (totals[t] > 0 ? (x.at > 0 && totals[t] >= x.at && (!best || x.at > best->at))
                                  : (x.at < 0 && totals[t] <= x.at && (!best || x.at < best->at)))
                    best = &x;
            if (best) r.active.push_back({t, totals[t], best->name, best->at < 0});
        }
        std::map<int, int> used;
        for (auto &d : b.decos)
            for (int id : d) used[id]++;
        for (auto &[id, n] : used)
            if (n > deco_available(id)) r.decos_needed.emplace_back(id, n);
        {
            auto caps = slots_of(b);
            for (int p = 0; p < 7; p++) {
                int u = 0;
                for (int id : b.decos[p]) u += deco(id) ? deco(id)->slots : 0;
                r.free_slots += std::max(0, caps[p] - u);
            }
            std::map<int, int> mats;
            for (int j = 0; j < 5; j++)
                if (b.armor[j] >= 0 && !owns_armor(j + 1, b.armor[j])) {
                    auto it = g_recipe.find(armor_key(j + 1, b.armor[j]));
                    if (it != g_recipe.end())
                        for (auto &[id, n] : it->second) mats[id] += n;
                }
            for (auto &[id, n] : r.decos_needed) {
                auto it = g_recipe.find(deco_key(id));
                if (it != g_recipe.end())
                    for (auto &[m, k] : it->second) mats[m] += k * (n - deco_available(id));
            }
            for (auto &[id, n] : mats) {
                int lack = n - item_count(id);
                if (lack > 0) r.lacking.emplace_back(id, lack), r.lack_kinds++, r.lack_units += lack;
            }
        }
        found.push_back(std::move(r));
    }
    std::stable_sort(found.begin(), found.end(), [](const Result &a, const Result &b) {
        int ba = 0, bb = 0;
        for (auto &x : a.active) ba += x.bad;
        for (auto &x : b.active) bb += x.bad;
        if (a.missing != b.missing) return a.missing < b.missing;
        if (ba != bb) return ba < bb;
        if (a.build.charm.src >= 0 != (b.build.charm.src >= 0)) return a.build.charm.src < 0;  // (charms in hand first)
        if (a.lack_kinds != b.lack_kinds) return a.lack_kinds < b.lack_kinds;
        if (a.new_armor != b.new_armor) return a.new_armor < b.new_armor;
        return a.changed < b.changed;
    });
    // Only builds that meet every target; when none does, which targets the nearest one falls short of
    if (!found.empty() && found[0].missing) {
        calculate(found[0].build, totals);
        std::string short_of;
        for (auto &t : o.targets) {
            if (totals[t.tree] >= t.at) continue;
            const Skill *k = skill(t.tree);
            std::string name = k ? k->name : std::to_string(t.tree);
            if (k)
                for (auto &x : k->tiers)
                    if (x.at == t.at) name = x.name;
            short_of += (short_of.empty() ? "" : ", ") + name + " " + std::to_string(std::max(0, totals[t.tree])) + "/" + std::to_string(t.at);
        }
        found.clear();
        status = "목표를 다 채우는 조합이 없어요. 가장 가까운 조합도 " + short_of + " — 목표를 빼거나 낮추고, 장비를 \"전체\"로 바꿔 보세요";
    } else {
        if (found.size() > 5) found.resize(5);
        status = found.empty() ? "후보를 찾지 못했어요" : "후보 " + std::to_string(found.size()) + "개";
    }
    std::lock_guard<std::mutex> l(g_lock);
    g_results = std::move(found);
    g_status = status;
    g_busy = false;
}

std::string json_escape(const std::string &s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') o += '\\', o += c;
        else if ((unsigned char)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += c;
    }
    return o;
}
bool send_wishes(const std::string &items, std::string &message) {
    std::string path = data_dir() + "/dex_wish_inbox.json", old = read_text(path), text;
    size_t close = old.rfind(']');
    if (!old.empty() && old[0] == '[' && close != std::string::npos && old.find_first_not_of(" \n\r\t[", 0) < close)
        text = old.substr(0, close) + "," + items + "]";
    else text = "[" + items + "]";
    std::string tmp = path + ".new";
    FILE *f = fopen(tmp.c_str(), "wb");
    bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f && fclose(f)) ok = false;
    ok = ok && !rename(tmp.c_str(), path.c_str());
    if (!ok) message = "찜 목록에 보내지 못했어요 (" + path + ")";
    return ok;
}

}  // namespace

bool load(std::string &error) {
    if (!g_loaded) {
        std::string text = read_text(data_dir() + "/dex_equipment.json");
        if (text.empty()) {
            error = "장비 데이터가 아직 없어요. 하단 화면 도감 빌더가 한 번 열리면 생겨요";
            return false;
        }
        J root;
        Parser ps{text.data(), text.data() + text.size()};
        if (!ps.value(root) || root.t != J::Obj) {
            error = "장비 데이터를 읽지 못했어요";
            return false;
        }
        std::set<std::string> recipes;
        if (const J *r = root.get("recipes"))
            for (auto &e : r->o) {
                recipes.insert(e.first);
                if (e.second.t != J::Arr || e.second.a.empty()) continue;
                g_recipe[e.first] = points(e.second.a[0].get("items"));
            }
        if (const J *r = root.get("reach"))
            for (auto &e : r->o)
                if (e.second.t == J::Arr && e.second.a.size() >= 2)
                    g_reach[atoi(e.first.c_str())] = {(int)e.second.a[0].n, (int)e.second.a[1].n};
        if (const J *v = root.get("items"))
            for (auto &x : v->a) g_item_names[x.i("id")] = x.str("name");
        if (const J *v = root.get("skills"))
            for (auto &x : v->a) {
                Skill s;
                s.id = x.i("id"), s.name = x.str("name");
                if (const J *t = x.get("tiers"))
                    for (auto &y : t->a) s.tiers.push_back({y.i("at"), y.str("name")});
                g_skill_at[s.id] = (int)g_skills.size();
                g_skills.push_back(std::move(s));
            }
        if (const J *v = root.get("armor"))
            for (auto &x : v->a) {
                Armor a;
                a.id = x.i("id"), a.part = x.i("part"), a.rarity = x.i("rarity"), a.slots = x.i("slots");
                a.male = x.i("male"), a.female = x.i("female"), a.blade = x.i("blade"), a.gunner = x.i("gunner");
                a.name = x.str("name"), a.skills = points(x.get("skills"));
                a.craft = recipes.count("a:" + std::to_string(a.part) + ":" + std::to_string(a.id)) > 0;
                if (a.part < 1 || a.part > 5) continue;
                g_armor_at[a.part][a.id] = (int)g_armor[a.part].size();
                g_armor[a.part].push_back(std::move(a));
            }
        if (const J *v = root.get("weapons"))
            for (auto &x : v->a) {
                Weapon w;
                w.cls = x.i("cls"), w.id = x.i("id"), w.rarity = x.i("rarity"), w.name = x.str("name");
                if (const J *s = x.get("slots"))
                    for (auto &e : s->o) {
                        int lv = atoi(e.first.c_str());
                        if (lv <= 0 || lv > 64) continue;
                        if ((int)w.slots.size() <= lv) w.slots.resize(lv + 1);
                        w.slots[lv] = (int)e.second.n;
                    }
                g_weapons[{w.cls, w.id}] = std::move(w);
            }
        if (const J *v = root.get("decos"))
            for (auto &x : v->a) {
                Deco d;
                d.id = x.i("id"), d.slots = x.i("slots"), d.rarity = x.i("rarity"), d.name = x.str("name");
                d.skills = points(x.get("skills"));
                g_deco_at[d.id] = (int)g_decos.size();
                g_decos.push_back(std::move(d));
            }
        g_loaded = !g_skills.empty() && !g_armor[1].empty();
        rt_log("[sim] gear data: %zu skills, %zu decorations, %zu weapons\n", g_skills.size(), g_decos.size(), g_weapons.size());
        if (!g_loaded) {
            error = "장비 데이터가 비어 있어요";
            return false;
        }
    }
    saveedit_ready();
    read_save();
    return true;
}
bool loaded() { return g_loaded; }
const std::vector<Skill> &skills() { return g_skills; }
const Skill *skill(int tree) {
    auto it = g_skill_at.find(tree);
    return it == g_skill_at.end() ? nullptr : &g_skills[it->second];
}
const Armor *armor(int part, int id) {
    if (part < 1 || part > 5 || id < 0) return nullptr;
    auto it = g_armor_at[part].find(id);
    return it == g_armor_at[part].end() ? nullptr : &g_armor[part][it->second];
}
const Weapon *weapon(int cls, int id) {
    auto it = g_weapons.find({cls, id});
    return it == g_weapons.end() ? nullptr : &it->second;
}
const Deco *deco(int id) {
    auto it = g_deco_at.find(id);
    return it == g_deco_at.end() ? nullptr : &g_decos[it->second];
}
int save_class() { return g_cls; }
int item_count(int id) {
    auto it = g_items.find(id);
    return it == g_items.end() ? 0 : it->second;
}
const std::string &item_name(int id) {
    static const std::string none = "?";
    auto it = g_item_names.find(id);
    return it == g_item_names.end() ? none : it->second;
}
int progress_village() { return g_village; }
int progress_hub() { return g_hub; }
std::string armor_key(int part, int id) { return "a:" + std::to_string(part) + ":" + std::to_string(id); }
std::string deco_key(int id) { return "d:" + std::to_string(id); }
static std::string hub_name(int level) {
    if (level <= 7) return "집회소 " + std::to_string(level) + "성";
    return "집회소 G" + std::to_string(level - 7) + "성";
}
std::string unlock_text(const std::string &key, int village, int hub) {
    if (!g_recipe.count(key)) return "제작법 없음";
    if (reachable(key, village, hub)) return "";
    int v = 0, h = 0;
    for (int x = std::max(1, village); x <= 10 && !v; x++)
        if (reachable(key, x, hub)) v = x;
    for (int x = std::max(1, hub); x <= 13 && !h; x++)
        if (reachable(key, village, x)) h = x;
    std::string out;
    if (v) out = "마을 " + std::to_string(v) + "성";
    if (h) out += (out.empty() ? "" : " 또는 ") + hub_name(h);
    return out.empty() ? "더 진행한 뒤" : out + "부터";
}
bool owns_armor(int part, int id) { return g_owned.count({part, id}) > 0; }
int deco_available(int id) {
    auto it = g_deco_avail.find(id);
    return it == g_deco_avail.end() ? 0 : it->second;
}
std::string charm_text(const Charm &c) {
    std::string s;
    for (auto &[t, v] : c.skills) {
        const Skill *k = skill(t);
        if (!s.empty()) s += ", ";
        s += (k ? k->name : std::to_string(t)) + (v > 0 ? " +" : " ") + std::to_string(v);
    }
    if (s.empty()) s = "스킬 없음";
    return s + " · 슬롯 " + std::to_string(c.slots);
}

void search(const Options &o) {
    if (g_busy.exchange(true)) return;
    {
        std::lock_guard<std::mutex> l(g_lock);
        g_status = "찾는 중…";
        g_results.clear();
    }
    std::thread(run, o).detach();
}
bool searching() { return g_busy; }
std::vector<Result> results() {
    std::lock_guard<std::mutex> l(g_lock);
    return g_results;
}
std::string status() {
    std::lock_guard<std::mutex> l(g_lock);
    return g_status;
}

bool wish_build(const Result &r, std::string &message) {
    const Build &b = r.build;
    std::string name = "시뮬";
    for (auto &a : r.active)
        if (!a.bad) name += " · " + a.name;
    if (name.size() > 120) name = name.substr(0, 120) + "…";
    char buf[256];
    std::string w = b.weapon_cls >= 0 ? (snprintf(buf, sizeof buf, "{\"cls\":%d,\"id\":%d,\"level\":%d}", b.weapon_cls, b.weapon_id, b.weapon_level), std::string(buf)) : "null";
    std::string armor;
    for (int j = 0; j < 5; j++) armor += (j ? "," : "") + (b.armor[j] >= 0 ? std::to_string(b.armor[j]) : std::string("null"));
    std::string item = "{\"kind\":\"build\",\"name\":\"" + json_escape(name) + "\",\"build\":{\"cls\":" + std::to_string(b.cls) +
                       ",\"style\":" + std::to_string(b.style) + ",\"weapon\":" + w + ",\"charm\":null,\"armor\":[" + armor +
                       "],\"decos\":[[],[],[],[],[],[],[]]}}";
    if (!send_wishes(item, message)) return false;
    message = "하단 찜 목록에 보냈어요: " + name;
    return true;
}
bool wish_decos(const Result &r, std::string &message) {
    if (r.decos_needed.empty()) {
        message = "더 만들 장식주가 없어요";
        return false;
    }
    std::string items;
    for (auto &[id, n] : r.decos_needed) {
        if (!items.empty()) items += ",";
        items += "{\"kind\":\"deco\",\"id\":" + std::to_string(id) + ",\"count\":" + std::to_string(n) + "}";
    }
    if (!send_wishes(items, message)) return false;
    message = "필요한 장식주 " + std::to_string(r.decos_needed.size()) + "종을 하단 찜 목록에 보냈어요";
    return true;
}

}  // namespace sim
