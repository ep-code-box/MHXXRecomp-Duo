// Save tools (the settings menu's Save tools tab): things the game hands out but this port can't get from Capcom's
// server, written into the save file on the title screen before Continue (the game reads the file there), after a backup.
//
// Distribution Palicoes. The Palico skills no level-up table (table\lobby\otSkillIni1-3pt) and no forte's innate
// pair (otLotOwnSkill) has: the collaboration / event skills only distribution Palicoes knew (43 in MHXX 1.5.1).
// They go ten to a Palico, DLC1 ... DLC5, each a copy of a real distribution Palico of the save (flag 0xA0 at +0xE0,
// id 100+ at +0x5F; a level 1 one if there is one) with its own name, the next id, the template's weapon as a new
// gear box entry, the innate pair plus its skills learned (+0x48, the count at +0x57) and nothing equipped. A Palico
// that knows a skill can teach it to others the game's own way. Nothing is added when DLC1 is there already.
//
// Charms, by the game's own rules (main 0x349dc4, the appraisal of a 부적 item; tables in resident.arc):
//   item 0x161-0x164 (source k = 0..3): skill 1 one record of table\amuletSkillData[2k] (tree, min, max), a value in
//   min..max; skill 2 with 0/65/75/85 % one record of amuletSkillData[2k+1], dropped when it is skill 1's tree;
//   row = clamp(v1 / (max1 / 10) + v2 / (max2 / 10), 0, 20) in float (a negative value adds 0); slots from row `row`
//   of amuletSlotData[k] (percent of 0, 1, 2 slots, the rest 3); its kind (name) from row + 2 * slots and k. The
//   random numbers are a 128-bit xorshift: every combination the rules allow can appear. Only those are offered.
// A charm is a 36-byte equipment box entry (character + 0x62ee, 2000 of them): u16 6 (a charm), u16 kind, skills at
// +12/+13, values +14/+15, slots +16, the source item at +18.
//
// The save file: `system` in the save folder's save_0 (and its copy system_backup), 0x481dac bytes; the character
// in use at 36 + u32[52 + 4 * byte 43]. Before a change both files are copied to save_0/backup-<date>-<time>/.
#define _GNU_SOURCE  // (memmem)
#include "saveedit.h"

#include <SDL3/SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <zlib.h>

#include "../romfs.h"
#include "../rt.h"
#include "../kernel.h"

#define SAVE_SIZE 0x481dacu
#define CATS 0x23bb6u
#define CAT_SIZE 324u
#define CAT_SLOTS 84u
#define GEAR 0x17c2eu
#define GEAR_SIZE 36u
#define GEAR_SLOTS 1000u
#define BOX 0x62eeu
#define BOX_SIZE 36u
#define BOX_SLOTS 2000u
#define PER_CAT 10
#define MAX_SPECIAL 64

static const uint16_t ITEMS[4] = {0x161, 0x162, 0x163, 0x164};
static const int SECOND[4] = {0, 65, 75, 85};

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

#ifndef MHGU_NULL_BACKEND
uint32_t hangulfont_decode(const char *in, char *out, uint32_t size);  // (nvn/vulkan/hangulfont.c)
#endif

// ---- the title screen (hle/title_exit.c tells each frame of the title sequence)
// The game reads `system` when the title's Continue opens the save select (state 0x11: checked on the device), so
// the tools write only before that: from Press Start (0x0c) to the Main Menu (0x0f).
static SDL_AtomicU32 title_ms;
static SDL_AtomicInt title_state;
typedef struct { uint32_t at, stride; } LiveBox;  // the equipment box in memory: entry 0, the distance between entries
typedef struct { uint32_t at; int form; } LiveItems;  // the item box: form 0 packed as in the file, 1 u16 id + u16 count
static LiveBox live_box[4];
static LiveItems live_items[4];
static int nlive = -1, nitems;  // -1: not looked for (once a session)
void saveedit_title_seen(uint8_t state) {
    nlive = -1, nitems = 0;  // (back on the title: another character may be loaded next)
    SDL_SetAtomicInt(&title_state, state);
    SDL_SetAtomicU32(&title_ms, (uint32_t)(SDL_GetTicks() | 1));
}
bool saveedit_at_title(void) {
    uint32_t t = SDL_GetAtomicU32(&title_ms);
    int st = SDL_GetAtomicInt(&title_state);
    return t && (uint32_t)SDL_GetTicks() - t < 1000 && st >= 0x0c && st <= 0x0f;
}

// ---- the game's files
static uint8_t *read_file(const char *path, long *size) {
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return NULL;
    uint8_t *buf = NULL;
    long n = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (n > 0 && fseek(f, 0, SEEK_SET) == 0 && (buf = malloc((size_t)n)) && fread(buf, 1, (size_t)n, f) != (size_t)n)
        free(buf), buf = NULL;
    fclose(f);
    if (buf) *size = n;
    return buf;
}
// an archive member by name (any type), decompressed (free it), or NULL
static uint8_t *member(const uint8_t *arc, long n, const char *name, uint32_t *size) {
    if (n < 12 || memcmp(arc, "ARC", 4)) return NULL;
    uint32_t count = arc[6] | arc[7] << 8;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *e = arc + 12 + (uint64_t)i * 80;
        if (e + 80 > arc + n) break;
        char nm[65];
        memcpy(nm, e, 64), nm[64] = 0;
        if (SDL_strcasecmp(nm, name)) continue;
        uint32_t csize = rd32(e + 68), usize = rd32(e + 72) & 0x1fffffff, off = rd32(e + 76);
        if ((uint64_t)off + csize > (uint64_t)n) return NULL;
        uint8_t *out = malloc(usize ? usize : 1);
        if (!out) return NULL;
        if (csize == usize && !(csize >= 1 && arc[off] == 0x78)) {
            memcpy(out, arc + off, usize);
            *size = usize;
            return out;
        }
        uLongf un = usize;
        if (uncompress(out, &un, arc + off, csize) != Z_OK) { free(out); return NULL; }
        *size = (uint32_t)un;
        return out;
    }
    return NULL;
}
// a table's records (8-byte header: the count at +4): the count, or -1 when the size doesn't fit
static int records(const uint8_t *b, uint32_t n, uint32_t rec) {
    if (!b || n < 8) return -1;
    uint32_t c = rd32(b + 4);
    return 8 + (uint64_t)c * rec == n ? (int)c : -1;
}
// a GMD's strings (UTF-8, as stored): an array of count pointers into one copy (free both), or NULL
static char **gmd_strings(const uint8_t *b, uint32_t n, int *count, char **text) {
    if (!b || n < 40 || memcmp(b, "GMD", 4)) return NULL;
    uint32_t c = rd32(b + 24), size = rd32(b + 32);
    if (size > n || c > 100000) return NULL;
    char *t = malloc(size + 1);
    char **out = calloc(c ? c : 1, sizeof *out);
    if (!t || !out) { free(t), free(out); return NULL; }
    memcpy(t, b + n - size, size), t[size] = 0;
    uint32_t at = 0;
    for (uint32_t i = 0; i < c; i++) {
        out[i] = t + (at < size ? at : size);
        while (at < size && t[at]) at++;
        at++;
    }
    *count = (int)c, *text = t;
    return out;
}

static struct {
    int state;  // 0 not read, 1 ready, 2 not this game's files
    SaveEditSkill *skills[8];
    int nskills[8];
    uint8_t slots[4][21][4];
    int special[MAX_SPECIAL], nspecial;
    char **trees, *trees_text, **kinds, *kinds_text, **items, *items_text;
    int ntrees, nkinds, nitems;
} T;

// Fullwidth Latin (ＳＰ, Ｘ) as plain ASCII: the menu's fonts have no fullwidth forms ("??" otherwise)
void saveedit_halfwidth(char *s) {
    unsigned char *r = (unsigned char *)s, *w = r;
    while (*r) {
        if (r[0] == 0xEF && r[1] == 0xBC && r[2] >= 0x81 && r[2] <= 0xBF) *w++ = (unsigned char)(r[2] - 0x60), r += 3;
        else if (r[0] == 0xEF && r[1] == 0xBD && r[2] >= 0x80 && r[2] <= 0x9E) *w++ = (unsigned char)(r[2] - 0x20), r += 3;
        else if (r[0] == 0xE3 && r[1] == 0x80 && r[2] == 0x80) *w++ = ' ', r += 3;
        else *w++ = *r++;
    }
    *w = 0;
}

static const char *text_of(char **v, int n, int i) {
    static char out[8][256];
    static int next;
    if (!v || i < 0 || i >= n) return "?";
    char *o = out[next++ & 7];
    const char *s = v[i];
    // (the first line only, the patch's codes as Hangul)
    char line[256];
    int k = 0;
    while (s[k] && s[k] != '\r' && s[k] != '\n' && k < 255) line[k] = s[k], k++;
    line[k] = 0;
#ifndef MHGU_NULL_BACKEND
    if (hangulfont_decode(line, o, sizeof out[0])) {
        saveedit_halfwidth(o);
        return o;
    }
#endif
    snprintf(o, sizeof out[0], "%s", line);
    saveedit_halfwidth(o);
    return o;
}

bool saveedit_ready(void) {
    if (T.state) return T.state == 1;
    T.state = 2;
    long n = 0;
    uint8_t *arc = read_file(romfs_host_path("nativeNX/arc/resident.arc"), &n);
    if (!arc) { LOG("[saveedit] resident.arc not found\n"); return false; }
    bool ok = true;
    uint32_t sz;
    for (int t = 0; t < 8 && ok; t++) {
        char name[64];
        snprintf(name, sizeof name, "table\\amuletSkillData%02d", t);
        uint8_t *b = member(arc, n, name, &sz);
        int c = records(b, b ? sz : 0, 4);
        if (c < 0) ok = false;
        else {
            T.skills[t] = calloc(c ? c : 1, sizeof *T.skills[t]);
            for (int i = 0; i < c; i++) {
                const uint8_t *r = b + 8 + 4 * i;
                T.skills[t][i] = (SaveEditSkill){rd16(r), (int8_t)r[2], (int8_t)r[3]};
            }
            T.nskills[t] = c;
        }
        free(b);
    }
    for (int k = 0; k < 4 && ok; k++) {
        char name[64];
        snprintf(name, sizeof name, "table\\amuletSlotData%02d", k);
        uint8_t *b = member(arc, n, name, &sz);
        if (records(b, b ? sz : 0, 4) != 21) ok = false;
        else memcpy(T.slots[k], b + 8, sizeof T.slots[k]);
        free(b);
    }
    // the Palico skills only distribution Palicoes have
    if (ok) {
        uint8_t *skl = member(arc, n, "otomo\\ot_skl", &sz);
        int nskl = records(skl, skl ? sz : 0, 11);
        bool known[256] = {0};
        for (int p = 1; p <= 3 && ok; p++) {
            char name[64];
            snprintf(name, sizeof name, "table\\lobby\\otSkillIni%dpt", p);
            uint32_t s2;
            uint8_t *b = member(arc, n, name, &s2);
            int c = records(b, b ? s2 : 0, 6);
            if (c < 0) ok = false;
            for (int i = 0; i < c; i++) known[rd16(b + 8 + 6 * i) & 255] = true;
            free(b);
        }
        uint32_t s3;
        uint8_t *own = member(arc, n, "table\\lobby\\otLotOwnSkill", &s3);
        int c = records(own, own ? s3 : 0, 6);
        if (c < 0 || nskl < 2) ok = false;
        for (int i = 0; i < c; i++) known[rd16(own + 10 + 6 * i) & 255] = known[rd16(own + 12 + 6 * i) & 255] = true;
        for (int i = 1; ok && i < nskl && i < 256; i++)
            if (!known[i] && T.nspecial < MAX_SPECIAL) T.special[T.nspecial++] = i;
        free(skl), free(own);
    }
    if (ok) {
        uint8_t *b = member(arc, n, "table\\skillTypeData_jpn", &sz);
        T.trees = gmd_strings(b, b ? sz : 0, &T.ntrees, &T.trees_text);
        free(b);
        b = member(arc, n, "table\\amuletData_jpn", &sz);
        T.kinds = gmd_strings(b, b ? sz : 0, &T.nkinds, &T.kinds_text);
        free(b);
        b = member(arc, n, "table\\itemData_jpn", &sz);
        T.items = gmd_strings(b, b ? sz : 0, &T.nitems, &T.items_text);
        free(b);
    }
    free(arc);
    T.state = ok ? 1 : 2;
    LOG("[saveedit] tables: %s (%d skills only distribution Palicoes have)\n", ok ? "read" : "not this game's", T.nspecial);
    return ok;
}

const char *saveedit_tree_name(int tree) { return text_of(T.trees, T.ntrees, 2 * tree); }
const char *saveedit_kind_name(int kind) { return text_of(T.kinds, T.nkinds, 2 * kind); }
const char *saveedit_source_name(int src) { return src >= 0 && src < 4 ? text_of(T.items, T.nitems, 2 * ITEMS[src]) : "?"; }
int saveedit_second_chance(int src) { return src >= 0 && src < 4 ? SECOND[src] : 0; }
int saveedit_skills(int src, int which, const SaveEditSkill **out) {
    if (!saveedit_ready() || src < 0 || src > 3) return 0;
    int t = 2 * src + (which ? 1 : 0);
    *out = T.skills[t];
    return T.nskills[t];
}

static float part(int v, int hi) { return v >= 0 ? (float)v / ((float)hi / 10.0f) : 0.0f; }
static int kind_of(int k, float row, int slots) {
    float s = row + (float)(2 * slots);
    if (k == 0) return s < 8 ? 1 : 2;
    if (k == 1) return s < 8 ? 3 : 4;
    if (k == 2) return s >= 13 ? 7 : s < 8 ? 5 : 6;
    return s >= 13 ? 10 : s < 8 ? 8 : 9;
}
int saveedit_charm_slots(int k, int first, int v1, int second, int v2, int kinds[4]) {
    if (!saveedit_ready() || k < 0 || k > 3 || first < 0 || first >= T.nskills[2 * k]) return 0;
    const SaveEditSkill *a = &T.skills[2 * k][first];
    if (v1 < a->lo || v1 > a->hi || v1 == 0) return 0;
    float row = part(v1, a->hi);
    if (second >= 0) {
        if (!SECOND[k] || second >= T.nskills[2 * k + 1]) return 0;
        const SaveEditSkill *b = &T.skills[2 * k + 1][second];
        if (b->tree == a->tree || v2 < b->lo || v2 > b->hi || v2 == 0) return 0;
        row = row + part(v2, b->hi);
    }
    row = row < 0 ? 0 : row > 20 ? 20 : row;
    const uint8_t *p = T.slots[k][(int)row];
    int mask = 0;
    if (p[0] > 0) mask |= 1;
    if (p[1] > 0 && p[0] < 100) mask |= 2;
    if (p[2] > 0 && p[0] + p[1] < 100) mask |= 4;
    if (p[0] + p[1] + p[2] < 100) mask |= 8;
    for (int n = 0; n < 4; n++) kinds[n] = kind_of(k, row, n);
    return mask;
}

// ---- the save file
static void save_path(char *out, size_t size, const char *name) { snprintf(out, size, "%s/save_0/%s", g_save_dir, name); }

static uint8_t *read_save(uint32_t *base, char *msg, int size) {
    char path[1200];
    save_path(path, sizeof path, "system");
    long n = 0;
    uint8_t *s = read_file(path, &n);
    if (!s || n != (long)SAVE_SIZE) {
        snprintf(msg, size, "세이브 파일을 읽지 못했어요 (%s)", path);
        free(s);
        return NULL;
    }
    int slot = s[43];
    if (slot > 2 || !s[40 + slot]) slot = 0;
    uint32_t b = 36 + rd32(s + 52 + 4 * slot);
    if (b < 64 || b + 0x2c500 >= SAVE_SIZE) {
        snprintf(msg, size, "세이브의 캐릭터 위치가 올바르지 않아요");
        free(s);
        return NULL;
    }
    *base = b;
    return s;
}
uint8_t *saveedit_read_character(uint32_t *base) {  // (the build simulator's inventory: free it)
    char msg[256];
    return read_save(base, msg, sizeof msg);
}
static bool copy_file(const char *from, const char *to) {
    long n = 0;
    uint8_t *b = read_file(from, &n);
    if (!b) return false;
    FILE *f = fopen(to, "wb");
    bool ok = f && fwrite(b, 1, (size_t)n, f) == (size_t)n;
    if (f && fclose(f)) ok = false;
    free(b);
    return ok;
}
// the backup, then both files; old: the file as read (it must not have changed since)
static bool write_save(const uint8_t *old, const uint8_t *s, char *msg, int size) {
    char path[1200], now[1200], dir[1200];
    save_path(path, sizeof path, "system");
    long n = 0;
    uint8_t *cur = read_file(path, &n);
    bool same = cur && n == (long)SAVE_SIZE && !memcmp(cur, old, SAVE_SIZE);
    free(cur);
    if (!same) { snprintf(msg, size, "세이브 파일이 그 사이 바뀌었어요. 다시 해 주세요"); return false; }
    time_t t = time(NULL);
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &tm);
    int made = -1;
    for (int k = 0; k < 100 && made; k++) {  // (a new folder: two changes in one second keep both backups)
        if (k) snprintf(dir, sizeof dir, "%s/save_0/backup-%s-%d", g_save_dir, stamp, k);
        else snprintf(dir, sizeof dir, "%s/save_0/backup-%s", g_save_dir, stamp);
#ifdef _WIN32
        made = mkdir(dir);
#else
        made = mkdir(dir, 0755);
#endif
    }
    if (made) { snprintf(msg, size, "백업 폴더를 만들지 못해 아무것도 바꾸지 않았어요"); return false; }
    bool ok = true;
    for (int i = 0; i < 2 && ok; i++) {
        const char *name = i ? "system_backup" : "system";
        save_path(now, sizeof now, name);
        char to[1300];
        snprintf(to, sizeof to, "%s/%s", dir, name);
        ok = copy_file(now, to) || (i == 1 && errno == ENOENT);
    }
    if (!ok) { snprintf(msg, size, "백업을 만들지 못해 아무것도 바꾸지 않았어요 (%s)", dir); return false; }
    for (int i = 0; i < 2 && ok; i++) {
        save_path(now, sizeof now, i ? "system_backup" : "system");
        char tmp[1300];
        snprintf(tmp, sizeof tmp, "%s.new", now);
        FILE *f = fopen(tmp, "wb");
        ok = f && fwrite(s, 1, SAVE_SIZE, f) == SAVE_SIZE;
        if (f && fclose(f)) ok = false;
        ok = ok && !rename(tmp, now);
    }
    if (!ok) { snprintf(msg, size, "세이브를 쓰지 못했어요. 백업: %s", dir); return false; }
    LOG("[saveedit] save written, backup in %s\n", dir);
    return true;
}
static bool cat_used(const uint8_t *c) {
    for (int i = 0; i < 32; i++)
        if (c[i]) return true;
    return false;
}
static bool zero(const uint8_t *p, uint32_t n) {
    for (uint32_t i = 0; i < n; i++)
        if (p[i]) return false;
    return true;
}

static int count_dlc_palicos(void);
static bool committed(uint32_t g, uint32_t n);
int saveedit_dlc_palicos_present(void) {  // (the menu asks every frame: the file is read again at most every 2 s)
    static uint32_t at;
    static int last = -1;
    uint32_t now = (uint32_t)SDL_GetTicks();
    if (!at || now - at > 2000) at = now | 1, last = count_dlc_palicos();
    return last;
}
static int count_dlc_palicos(void) {
    char msg[256];
    uint32_t base;
    uint8_t *s = read_save(&base, msg, sizeof msg);
    if (!s) return -1;
    int n = 0;
    for (uint32_t i = 0; i < CAT_SLOTS; i++) {
        const uint8_t *c = s + base + CATS + CAT_SIZE * i;
        if (!memcmp(c, "DLC", 3) && c[3] >= '1' && c[3] <= '9' && !c[4]) n++;
    }
    free(s);
    return n;
}

// The DLC Palicoes, made in a Palico list (CAT_SLOTS records of CAT_SIZE) and Palico gear (GEAR_SLOTS of GEAR_SIZE)
// laid out as in the save: from the save file, or copied out of the game's memory. NULL: done; else why not.
static const char *dlc_plan(uint8_t *cats, uint8_t *gear, int *groups_out) {
    const uint8_t *tmpl = NULL;
    uint8_t next_id = 0;
    int empty[CAT_SLOTS], nempty = 0;
    bool have = false;
    for (uint32_t i = 0; i < CAT_SLOTS; i++) {
        const uint8_t *c = cats + CAT_SIZE * i;
        if (!cat_used(c)) {
            if (!c[0xE0]) empty[nempty++] = (int)i;
            continue;
        }
        if (!memcmp(c, "DLC", 3) && c[3] >= '1' && c[3] <= '9') have = true;
        if (c[0x5F] >= next_id) next_id = (uint8_t)(c[0x5F] + 1);
        if (c[0xE0] == 0xA0 && c[0x5F] >= 100 && (!tmpl || (tmpl[0x24] && !c[0x24]))) tmpl = c;
    }
    int groups = (T.nspecial + PER_CAT - 1) / PER_CAT;
    *groups_out = groups;
    if (have) return "이미 DLC 냥이가 있어요";
    if (!tmpl) return "본뜰 배포 냥이가 세이브에 없어요";
    if (nempty < groups) return "냥이 빈자리가 모자라요";
    if (next_id + groups > 255) return "배포 번호가 모자라요";
    uint8_t pair[2] = {tmpl[0x48], tmpl[0x49]};
    for (int i = 0; i < T.nspecial; i++)
        if (T.special[i] == pair[0] || T.special[i] == pair[1]) return "본뜰 냥이의 고유 스킬이 겹쳐요";
    uint32_t free_gear[8];
    int nfree = 0;
    for (uint32_t i = 0; i < GEAR_SLOTS && nfree < groups; i++)
        if (zero(gear + GEAR_SIZE * i, GEAR_SIZE)) free_gear[nfree++] = i;
    if (nfree < groups) return "냥이 장비 빈칸이 모자라요";
    uint8_t t[CAT_SIZE];
    memcpy(t, tmpl, CAT_SIZE);
    uint16_t weapon_ix = rd16(t + 0x100);
    uint8_t weapon[GEAR_SIZE];
    memcpy(weapon, gear + GEAR_SIZE * (weapon_ix < GEAR_SLOTS ? weapon_ix : 0), GEAR_SIZE);
    for (int j = 0; j < groups; j++) {
        uint8_t c[CAT_SIZE];
        memcpy(c, t, CAT_SIZE);
        memset(c, 0, 32);
        snprintf((char *)c, 32, "DLC%d", j + 1);
        int k = 0;
        c[0x48 + k++] = pair[0], c[0x48 + k++] = pair[1];
        for (int i = j * PER_CAT; i < T.nspecial && i < (j + 1) * PER_CAT; i++) c[0x48 + k++] = (uint8_t)T.special[i];
        c[0x57] = (uint8_t)k;
        while (k < 12) c[0x48 + k++] = 96;
        memset(c + 0x30, 0, 8);  // (nothing equipped: the player picks)
        c[0x5F] = (uint8_t)(next_id + j);
        uint32_t gi = free_gear[j];
        memcpy(gear + GEAR_SIZE * gi, weapon, GEAR_SIZE);
        c[0x100] = (uint8_t)gi, c[0x101] = (uint8_t)(gi >> 8);
        c[0x102] = c[0x103] = c[0x104] = c[0x105] = 0xff;
        memcpy(cats + CAT_SIZE * empty[j], c, CAT_SIZE);
    }
    return NULL;
}

bool saveedit_add_dlc_palicos(char *msg, int size) {
    if (saveedit_in_game() && !saveedit_at_title()) return saveedit_live_add_dlc_palicos(msg, size);
    if (!saveedit_at_title()) { snprintf(msg, size, "타이틀 메인 메뉴(CONTINUE 누르기 전)에서만 할 수 있어요"); return false; }
    if (!saveedit_ready()) { snprintf(msg, size, "게임 표를 읽지 못했어요"); return false; }
    uint32_t base;
    uint8_t *s = read_save(&base, msg, size);
    if (!s) return false;
    uint8_t *out = malloc(SAVE_SIZE);
    memcpy(out, s, SAVE_SIZE);
    int groups = 0;
    const char *why = dlc_plan(out + base + CATS, out + base + GEAR, &groups);
    if (why) {
        snprintf(msg, size, "%s", why);
        free(s), free(out);
        return false;
    }
    bool ok = write_save(s, out, msg, size);
    if (ok) snprintf(msg, size, "DLC1~DLC%d 냥이를 넣었어요 (스킬 %d개). 이제 CONTINUE로 들어가세요", groups, T.nspecial);
    free(s), free(out);
    return ok;
}

bool saveedit_add_charm(int k, int first, int v1, int second, int v2, int slots, char *msg, int size) {
    if (saveedit_in_game() && !saveedit_at_title()) return saveedit_live_add_charm(k, first, v1, second, v2, slots, msg, size);
    if (!saveedit_at_title()) { snprintf(msg, size, "타이틀 메인 메뉴(CONTINUE 누르기 전)에서만 할 수 있어요"); return false; }
    int kinds[4];
    int mask = saveedit_charm_slots(k, first, v1, second, v2, kinds);
    if (slots < 0 || slots > 3 || !(mask >> slots & 1)) { snprintf(msg, size, "게임에서 나올 수 없는 호석이에요"); return false; }
    uint32_t base;
    uint8_t *s = read_save(&base, msg, size);
    if (!s) return false;
    uint8_t *out = malloc(SAVE_SIZE);
    memcpy(out, s, SAVE_SIZE);
    uint8_t *box = out + base + BOX;
    int at = -1;
    for (uint32_t i = 0; i < BOX_SLOTS && at < 0; i++)
        if (zero(box + BOX_SIZE * i, BOX_SIZE)) at = (int)i;
    if (at < 0) {
        snprintf(msg, size, "장비 상자에 빈칸이 없어요");
        free(s), free(out);
        return false;
    }
    uint8_t *e = box + BOX_SIZE * at;
    const SaveEditSkill *a = &T.skills[2 * k][first], *b = second >= 0 ? &T.skills[2 * k + 1][second] : NULL;
    e[0] = 6, e[2] = (uint8_t)kinds[slots];
    e[12] = (uint8_t)a->tree, e[13] = b ? (uint8_t)b->tree : 0;
    e[14] = (uint8_t)(int8_t)v1, e[15] = b ? (uint8_t)(int8_t)v2 : 0;
    e[16] = (uint8_t)slots;
    e[18] = (uint8_t)ITEMS[k], e[19] = (uint8_t)(ITEMS[k] >> 8);
    bool ok = write_save(s, out, msg, size);
    if (ok) snprintf(msg, size, "%s을(를) 장비 상자 %d번 칸에 넣었어요", saveedit_kind_name(kinds[slots]), at + 1);
    free(s), free(out);
    return ok;
}

// ---- the character in the game's memory: charms and decorations to wear right away
//
// The game's memory has the equipment box (main 0x33f550: entries 0x2c apart, a 4-byte header first) and the item box
// (u16 id + u16 count a slot, main 0x3964f4) in the heap; if the box's object doesn't match the file, the box is found by one of the save file's entries, then checked against the whole file box at a distance
// of 36, 40, 44 or 48 bytes an entry; the item box by eight of its stacks, packed as in the file (+0x278: 19-bit
// slots, id 12 bits and count 7) or one u16 id + u16 count a slot. Only committed memory is read; every copy found is
// changed alike. A charm goes into an empty box entry, decorations onto their item's stack or an empty slot (99 at most).
bool saveedit_in_game(void) {
    uint32_t t = SDL_GetAtomicU32(&title_ms);
    return !t || (uint32_t)SDL_GetTicks() - t > 3000;  // (no title sequence running: a character is loaded)
}
static bool committed(uint32_t g, uint32_t n) {
    uint64_t at = GUEST_BASE + g, end = at + n, stop;
    while (at < end) {
        if (!plat_committed(at, &stop)) return false;
        at = stop;
    }
    return true;
}
// every committed part of the heap, for fn(start, end) until it says stop
static void heap_parts(bool (*fn)(const uint8_t *, const uint8_t *, void *), void *arg) {
    uint32_t heap = kernel_heap_size();
    uint64_t at = GUEST_BASE + HEAP_BASE, end = at + heap, stop;
    while (at < end) {
        if (!plat_committed(at, &stop)) { at = stop; continue; }
        if (stop > end) stop = end;
        if (!fn((const uint8_t *)(uintptr_t)at, (const uint8_t *)(uintptr_t)stop, arg)) return;
        at = stop;
    }
}
typedef struct { const uint8_t *file; int k0, filled; } BoxSearch;
static bool box_part(const uint8_t *p, const uint8_t *e, void *arg) {
    BoxSearch *q = arg;
    const uint8_t *needle = q->file + BOX_SIZE * q->k0;
    while (p + BOX_SIZE <= e && nlive < 4) {
        const uint8_t *h = memmem(p, (size_t)(e - p), needle, BOX_SIZE);
        if (!h) break;
        static const uint32_t strides[] = {36, 40, 44, 48};
        for (int k = 0; k < 4; k++) {
            uint32_t st = strides[k], hg = H2G(h);
            if (hg < st * (uint32_t)q->k0) continue;
            uint32_t g = hg - st * (uint32_t)q->k0;
            if (!committed(g, st * BOX_SLOTS)) continue;
            int same = 0;
            for (uint32_t i = 0; i < BOX_SLOTS; i++) {
                const uint8_t *f = q->file + BOX_SIZE * i;
                if (!zero(f, BOX_SIZE) && !memcmp(G2H(g + st * i), f, BOX_SIZE)) same++;
            }
            if (same * 10 < q->filled * 8) continue;
            bool dup = false;
            for (int j = 0; j < nlive; j++) dup |= live_box[j].at == g;
            if (!dup) live_box[nlive++] = (LiveBox){g, st};
            break;
        }
        p = h + 1;
    }
    return nlive < 4;
}
static uint32_t packed_get(const uint8_t *p, int slot);
typedef struct { const uint8_t *packed; uint8_t needle[32]; int form; uint32_t back; } ItemSearch;
static bool item_part(const uint8_t *p, const uint8_t *e, void *arg) {
    ItemSearch *q = arg;
    while (p + 32 <= e && nitems < 4) {
        const uint8_t *h = memmem(p, (size_t)(e - p), q->needle, 32);
        if (!h) break;
        uint32_t g = H2G(h) - q->back, n = q->form ? 2300 * 4 : 2300 * 19 / 8;  // (the needle is from slot `first`)
        if (H2G(h) >= q->back && committed(g, n)) {
            int same = 0, filled = 0;
            for (int i = 0; i < 2300; i++) {
                uint32_t x = packed_get(q->packed, i);
                if (!(x & 4095)) continue;
                filled++;
                uint32_t y = q->form ? (uint32_t)(LD16(g + 4 * i) | (LD16(g + 4 * i + 2) << 12)) : packed_get(G2H(g), i);
                same += y == x;
            }
            bool dup = false;
            for (int j = 0; j < nitems; j++) dup |= live_items[j].at == g;
            if (filled && same * 10 >= filled * 8 && !dup) live_items[nitems++] = (LiveItems){g, q->form};
        }
        p = h + 1;
    }
    return nitems < 4;
}
static int live_find(char *msg, int size) {
    if (nlive >= 0) return nlive;
    uint32_t base;
    uint8_t *s = read_save(&base, msg, size);
    if (!s) return 0;
    nlive = 0, nitems = 0;
    BoxSearch bq = {s + base + BOX, -1, 0};
    for (uint32_t i = 0; i < BOX_SLOTS; i++)
        if (!zero(bq.file + BOX_SIZE * i, BOX_SIZE)) { bq.filled++; if (bq.k0 < 0 && bq.file[BOX_SIZE * i + 2 + 0] | bq.file[BOX_SIZE * i + 3]) bq.k0 = (int)i; }
    if (bq.k0 < 0 || bq.filled < 4) { snprintf(msg, size, "세이브의 장비 상자가 거의 비어서 게임 메모리에서 찾을 수 없어요"); free(s); return 0; }
    // The box first where the game keeps it (main 0x33f550, the box's constructor: its object at the global
    // 0x1a78488, 2000 entries of 0x2c bytes from +0x1c, each a 4-byte header then the file's 36 bytes); the heap
    // search only when that one doesn't match the file
    uint32_t owner = LD32(0x1a78488u);
    if (owner >= HEAP_BASE && committed(owner, 0x1c + 0x2c * BOX_SLOTS)) {
        uint32_t g = owner + 0x1c + 4;
        int same = 0;
        for (uint32_t i = 0; i < BOX_SLOTS; i++) {
            const uint8_t *f = bq.file + BOX_SIZE * i;
            if (!zero(f, BOX_SIZE) && !memcmp(G2H(g + 0x2c * i), f, BOX_SIZE)) same++;
        }
        LOG("[saveedit] the game's equipment box at %#x: %d of %d entries as saved\n", g, same, bq.filled);
        if (same * 10 >= bq.filled * 8) live_box[nlive++] = (LiveBox){g, 0x2c};
    }
    if (!nlive) heap_parts(box_part, &bq);
    // the item box: as packed in the file, or one u16 id + u16 count a slot
    const uint8_t *packed = s + base + 0x278;
    for (int form = 0; form < 2 && !nitems; form++) {
        ItemSearch iq = {packed, {0}, form, 0};
        int first = -1;
        for (int i = 0; i + 8 < 2300 && first < 0; i++) {
            bool all = true;
            for (int j = 0; j < 8; j++) all &= (packed_get(packed, i + j) & 4095) != 0;
            if (all) first = i;
        }
        if (first < 0) break;
        iq.back = form ? 4u * (uint32_t)first : (uint32_t)(first * 19 + 7) / 8;
        if (form) {
            for (int j = 0; j < 8; j++) {
                uint32_t x = packed_get(packed, first + j);
                iq.needle[4 * j] = (uint8_t)(x & 4095), iq.needle[4 * j + 1] = (uint8_t)((x & 4095) >> 8);
                iq.needle[4 * j + 2] = (uint8_t)(x >> 12), iq.needle[4 * j + 3] = 0;
            }
        } else memcpy(iq.needle, packed + (first * 19 + 7) / 8, 32);
        heap_parts(item_part, &iq);
    }
    free(s);
    LOG("[saveedit] in memory: equipment box %d cop%s", nlive, nlive == 1 ? "y" : "ies");
    for (int k = 0; k < nlive; k++) LOG(" %#x/%u", live_box[k].at, live_box[k].stride);
    LOG(", item box %d", nitems);
    for (int k = 0; k < nitems; k++) LOG(" %#x/%s", live_items[k].at, live_items[k].form ? "u16" : "packed");
    LOG("\n");
    if (!nlive) snprintf(msg, size, "게임 메모리에서 장비 상자를 찾지 못했어요. 게임에서 한 번 저장한 뒤 다시 해 주세요");
    return nlive;
}
bool saveedit_live_add_charm(int k, int first, int v1, int second, int v2, int slots, char *msg, int size) {
    if (!saveedit_in_game()) { snprintf(msg, size, "게임에 들어간 뒤(마을에서) 할 수 있어요"); return false; }
    int kinds[4];
    int mask = saveedit_charm_slots(k, first, v1, second, v2, kinds);
    if (slots < 0 || slots > 3 || !(mask >> slots & 1)) { snprintf(msg, size, "게임에서 나올 수 없는 호석이에요"); return false; }
    if (!live_find(msg, size)) return false;
    uint8_t e[BOX_SIZE] = {0};
    const SaveEditSkill *a = &T.skills[2 * k][first], *b = second >= 0 ? &T.skills[2 * k + 1][second] : NULL;
    e[0] = 6, e[2] = (uint8_t)kinds[slots];
    e[12] = (uint8_t)a->tree, e[13] = b ? (uint8_t)b->tree : 0;
    e[14] = (uint8_t)(int8_t)v1, e[15] = b ? (uint8_t)(int8_t)v2 : 0;
    e[16] = (uint8_t)slots;
    e[18] = (uint8_t)ITEMS[k], e[19] = (uint8_t)(ITEMS[k] >> 8);
    int at = -1;
    for (uint32_t i = 0; i < BOX_SLOTS && at < 0; i++) {
        bool free_all = true;
        for (int c = 0; c < nlive; c++) free_all &= zero(G2H(live_box[c].at + live_box[c].stride * i), BOX_SIZE);
        if (free_all) at = (int)i;
    }
    if (at < 0) { snprintf(msg, size, "장비 상자에 빈칸이 없어요"); return false; }
    for (int c = 0; c < nlive; c++) memcpy(G2H(live_box[c].at + live_box[c].stride * (uint32_t)at), e, BOX_SIZE);
    LOG("[saveedit] charm put in box entry %d (%d cop%s)\n", at, nlive, nlive == 1 ? "y" : "ies");
    snprintf(msg, size, "%s을(를) 장비 상자 %d번 칸에 만들었어요. 바로 장착할 수 있어요 (저장하면 남아요)", saveedit_kind_name(kinds[slots]), at + 1);
    return true;
}
static uint32_t packed_get(const uint8_t *p, int slot) {
    uint32_t bit = (uint32_t)slot * 19;
    uint64_t v = 0;
    for (int j = 0; j < 4; j++) v |= (uint64_t)p[bit / 8 + j] << (8 * j);
    return (uint32_t)(v >> (bit % 8) & 0x7ffff);
}
static void packed_set(uint8_t *p, int slot, uint32_t x) {
    uint32_t bit = (uint32_t)slot * 19, sh = bit % 8;
    uint64_t v = 0;
    for (int j = 0; j < 4; j++) v |= (uint64_t)p[bit / 8 + j] << (8 * j);
    v = (v & ~((uint64_t)0x7ffff << sh)) | (uint64_t)(x & 0x7ffff) << sh;
    for (int j = 0; j < 4; j++) p[bit / 8 + j] = (uint8_t)(v >> (8 * j));
}
static uint32_t item_get(const LiveItems *L, int slot) {
    return L->form ? (uint32_t)(LD16(L->at + 4 * slot) | LD16(L->at + 4 * slot + 2) << 12) : packed_get(G2H(L->at), slot);
}
static void item_set(const LiveItems *L, int slot, uint32_t x) {
    if (L->form) ST16(L->at + 4 * slot, x & 4095), ST16(L->at + 4 * slot + 2, x >> 12);
    else packed_set((uint8_t *)G2H(L->at), slot, x);
}
bool saveedit_live_add_items(const int *ids, const int *counts, int n, char *msg, int size) {
    if (!saveedit_in_game()) { snprintf(msg, size, "게임에 들어간 뒤(마을에서) 할 수 있어요"); return false; }
    live_find(msg, size);
    if (!nitems) { snprintf(msg, size, "게임 메모리에서 아이템 상자를 찾지 못했어요"); return false; }
    int added = 0;
    for (int i = 0; i < n; i++) {
        if (ids[i] <= 0 || ids[i] > 4095 || counts[i] <= 0) continue;
        int slot = -1, empty = -1;
        for (int j = 0; j < 2300 && slot < 0; j++) {
            uint32_t x = item_get(&live_items[0], j);
            if ((int)(x & 4095) == ids[i] && (x >> 12) < 99) slot = j;
            else if (!(x & 4095) && empty < 0) empty = j;
        }
        if (slot < 0) slot = empty;
        if (slot < 0) { snprintf(msg, size, "아이템 상자에 빈칸이 없어요"); return added > 0; }
        uint32_t have = item_get(&live_items[0], slot);
        uint32_t count = ((have & 4095) == (uint32_t)ids[i] ? have >> 12 : 0) + (uint32_t)counts[i];
        if (count > 99) count = 99;
        for (int c = 0; c < nitems; c++) item_set(&live_items[c], slot, (uint32_t)ids[i] | count << 12);
        added++;
    }
    LOG("[saveedit] %d decoration kinds put in the item box (%d cop%s)\n", added, nitems, nitems == 1 ? "y" : "ies");
    snprintf(msg, size, "장식주 %d종을 아이템 상자에 넣었어요. 바로 장식할 수 있어요 (저장하면 남아요)", added);
    return added > 0;
}

// ---- DLC Palicoes into the game's memory, for a character in play
//
// The Palico gear is in the equipment box's object (global 0x1a78488: after the 2000 box entries, 1000 more of the
// same 0x2c bytes from +0x157dc, a 4-byte header then the file's 36). The Palico list is found in the heap by the
// save's first Palico (its first 0x60 bytes: name, skills, number), then checked against every saved Palico at a
// distance of 324..420 bytes; it is only written when the records match the file whole (no other fields between).
typedef struct { const uint8_t *file; int k0, used; uint32_t at, stride; } CatSearch;
static bool cat_part(const uint8_t *p, const uint8_t *e, void *arg) {
    CatSearch *q = arg;
    const uint8_t *needle = q->file + CAT_SIZE * q->k0;
    while (p + 0x60 <= e && !q->at) {
        const uint8_t *h = memmem(p, (size_t)(e - p), needle, 0x60);
        if (!h) break;
        for (uint32_t st = CAT_SIZE; st <= 420 && !q->at; st += 4) {
            uint32_t hg = H2G(h);
            if (hg < st * (uint32_t)q->k0) continue;
            uint32_t g = hg - st * (uint32_t)q->k0;
            if (!committed(g, st * CAT_SLOTS)) continue;
            int whole = 0;
            for (uint32_t i = 0; i < CAT_SLOTS; i++) {
                const uint8_t *f = q->file + CAT_SIZE * i;
                if (cat_used(f) && !memcmp(G2H(g + st * i), f, CAT_SIZE)) whole++;
            }
            if (whole * 10 >= q->used * 8) q->at = g, q->stride = st;
        }
        p = h + 1;
    }
    return !q->at;
}
bool saveedit_live_add_dlc_palicos(char *msg, int size) {
    if (!saveedit_in_game()) { snprintf(msg, size, "게임에 들어간 뒤(마을에서) 할 수 있어요"); return false; }
    if (!saveedit_ready()) { snprintf(msg, size, "게임 표를 읽지 못했어요"); return false; }
    uint32_t base;
    uint8_t *s = read_save(&base, msg, size);
    if (!s) return false;
    const uint8_t *fcats = s + base + CATS, *fgear = s + base + GEAR;
    // the gear: in the box's object, checked against the file
    uint32_t owner = LD32(0x1a78488u), gg = 0;
    if (owner >= HEAP_BASE && committed(owner, 0x157dc + 0x2c * GEAR_SLOTS)) {
        int same = 0, filled = 0;
        for (uint32_t i = 0; i < GEAR_SLOTS; i++) {
            const uint8_t *f = fgear + GEAR_SIZE * i;
            if (zero(f, GEAR_SIZE)) continue;
            filled++;
            same += !memcmp(G2H(owner + 0x157dc + 4 + 0x2c * i), f, GEAR_SIZE);
        }
        LOG("[saveedit] the game's Palico gear at %#x: %d of %d entries as saved\n", owner + 0x157dc + 4, same, filled);
        if (filled && same * 10 >= filled * 8) gg = owner + 0x157dc + 4;
    }
    CatSearch q = {fcats, -1, 0, 0, 0};
    for (uint32_t i = 0; i < CAT_SLOTS; i++)
        if (cat_used(fcats + CAT_SIZE * i)) { q.used++; if (q.k0 < 0) q.k0 = (int)i; }
    if (gg && q.k0 >= 0) heap_parts(cat_part, &q);
    LOG("[saveedit] the game's Palico list: %#x, %u bytes apart (%d saved Palicoes)\n", q.at, q.stride, q.used);
    free(s);
    if (!gg || !q.at) {
        snprintf(msg, size, "게임 메모리에서 냥이 %s을(를) 찾지 못했어요. 게임에서 저장한 뒤 다시 해 주세요", !gg ? "장비" : "목록");
        return false;
    }
    // the plan on copies of the memory, then only what changed written back
    uint8_t *cats = malloc(CAT_SIZE * CAT_SLOTS), *gear = malloc(GEAR_SIZE * GEAR_SLOTS);
    uint8_t *cats0 = malloc(CAT_SIZE * CAT_SLOTS), *gear0 = malloc(GEAR_SIZE * GEAR_SLOTS);
    for (uint32_t i = 0; i < CAT_SLOTS; i++) memcpy(cats + CAT_SIZE * i, G2H(q.at + q.stride * i), CAT_SIZE);
    for (uint32_t i = 0; i < GEAR_SLOTS; i++) memcpy(gear + GEAR_SIZE * i, G2H(gg + 0x2c * i), GEAR_SIZE);
    memcpy(cats0, cats, CAT_SIZE * CAT_SLOTS), memcpy(gear0, gear, GEAR_SIZE * GEAR_SLOTS);
    int groups = 0;
    const char *why = dlc_plan(cats, gear, &groups);
    int ncat = 0, ngear = 0;
    if (!why) {
        for (uint32_t i = 0; i < GEAR_SLOTS; i++)
            if (memcmp(gear + GEAR_SIZE * i, gear0 + GEAR_SIZE * i, GEAR_SIZE))
                memcpy(G2H(gg + 0x2c * i), gear + GEAR_SIZE * i, GEAR_SIZE), ngear++;
        for (uint32_t i = 0; i < CAT_SLOTS; i++)
            if (memcmp(cats + CAT_SIZE * i, cats0 + CAT_SIZE * i, CAT_SIZE))
                memcpy(G2H(q.at + q.stride * i), cats + CAT_SIZE * i, CAT_SIZE), ncat++;
        LOG("[saveedit] DLC Palicoes in memory: %d Palicoes, %d gear entries\n", ncat, ngear);
        snprintf(msg, size, "DLC1~DLC%d 냥이를 넣었어요 (스킬 %d개). 고용 창에서 보세요 (저장하면 남아요)", groups, T.nspecial);
    } else snprintf(msg, size, "%s", why);
    free(cats), free(gear), free(cats0), free(gear0);
    return !why;
}
