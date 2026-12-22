// Grass by name ([Graphics] GrassSeeThrough): the stages' textures whose names are plants - kusa (grass), happa /
// leaf (leaves), shida / zenmai (ferns), sigemi (thickets), shibafu (lawn), ... - found in the stage archives' tables
// (nativeNX/arc/stage/**.arc), and known again when the game uploads one: the same bytes, for its block-linear
// level 0 is the .tex file's (gametex.c reads them the same way). The renderer draws the cut-outs textured with one
// see-through near the camera (nvn/vulkan/exec.c see_through); ropes, cloth, nets and flags keep their own.
//
// The archives are scanned once, on a thread of its own, from the first texture upload on (the title screen: the
// areas come long after). Only the plant textures are decompressed (a few hundred).
#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <zlib.h>

#include "rt.h"
#include "platform.h"
#include "romfs.h"
#include "grasstex.h"

#define ARC_TEX 0x241f5debu
#define SAMPLE 4096u

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

uint64_t grasstex_key(const uint8_t *level0, uint64_t n, uint32_t w, uint32_t h) {
    uint64_t k = 0xcbf29ce484222325ull ^ ((uint64_t)w << 32 | h);
    if (n > SAMPLE) n = SAMPLE;
    for (uint64_t i = 0; i < n; i++) k = (k ^ level0[i]) * 0x100000001b3ull;
    return k ? k : 1;
}

// the plant words: a texture's name past its area ("m01a00d-kusa03_BM" -> "kusa03_bm", "m07a06d_shida00_BM" ->
// "shida00_bm", "m00-item_kusa00_BM" -> "item_kusa00_bm": the gathering spots' too)
static bool plant_name(const char *path) {
    const char *b = strrchr(path, '\\');
    b = b ? b + 1 : path;
    const char *dash = strchr(b, '-');
    if (dash) b = dash + 1;
    else if (b[0] == 'm' && isdigit((unsigned char)b[1]) && strchr(b, '_')) b = strchr(b, '_') + 1;
    char w[64], first[64];
    size_t n = 0;
    while (b[n] && n < sizeof w - 1) w[n] = (char)tolower((unsigned char)b[n]), n++;
    w[n] = 0;
    n = strcspn(w, "_");
    memcpy(first, w, n);
    while (n && isdigit((unsigned char)first[n - 1])) n--;
    first[n] = 0;
    static const char *const within[] = {"kusa", "grass", "leaf", "lief", "happa", "shida", "sida", "zenmai", "sigemi",
                                         "shibafu", "plant", "syokubutu", "shokubutu", "sugieda", "tuta", "tsuru", "turu",
                                         "ivy", "vine", "zasou", "zassou", "sasa", "bunappa", "bunaeda", "ki-eda"};
    // (chains, local specialties: "kusa" inside; walls with plants painted on)
    if (strstr(w, "kusari") || strstr(w, "tokusan") || strstr(w, "kabe")) return false;
    for (size_t i = 0; i < sizeof within / sizeof *within; i++)
        if (strstr(w, within[i])) return true;
    return !strcmp(first, "ha") || !strcmp(first, "eda") || !strcmp(first, "hana") || !strcmp(first, "aroe");
}

typedef struct { uint64_t key; bool plant; } Ent;
static Ent *keys;  // sorted by key
static uint32_t nkeys, capkeys;
static _Atomic int state;  // 0 not started, 1 scanning, 2 done
static uint32_t ntex;

static void add_tex(const uint8_t *t, uint32_t n, bool plant) {
    if (n < 0x18 || memcmp(t, "TEX", 4)) return;
    uint32_t d1 = rd32(t + 4), d2 = rd32(t + 8), d3 = rd32(t + 12);
    uint32_t levels = d2 & 0x3f, w = (d2 >> 6) & 0x1fff, h = (d2 >> 19) & 0x1fff, count = d3 & 0xff;
    if (d1 >> 28 != 2 || count != 1 || !w || !h) return;
    uint64_t data = 0x14 + 4ull * (levels ? levels : 1);
    if (data + 4 > n) return;
    data += rd32(t + 0x14);
    if (data >= n) return;
    if (nkeys == capkeys) {
        Ent *k = realloc(keys, (capkeys = capkeys ? capkeys * 2 : 512) * sizeof *k);
        if (!k) return;
        keys = k;
    }
    keys[nkeys++] = (Ent){grasstex_key(t + data, n - data, w, h), plant};
    ntex += plant;
}

static void scan_arc(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return;
    uint8_t hdr[12];
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "ARC", 4)) { fclose(f); return; }
    uint32_t count = hdr[6] | hdr[7] << 8;
    uint8_t *tab = malloc((size_t)count * 80);
    if (!tab || fread(tab, 80, count, f) != count) { free(tab), fclose(f); return; }
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *e = tab + (size_t)i * 80;
        char nm[65];
        memcpy(nm, e, 64), nm[64] = 0;
        bool plant = plant_name(nm);
        if (rd32(e + 64) != ARC_TEX || !plant) continue;
        uint32_t csize = rd32(e + 68), usize = rd32(e + 72) & 0x1fffffff, off = rd32(e + 76);
        uint8_t *c = malloc(csize ? csize : 1), *u = malloc(usize ? usize : 1);
        uLongf un = usize;
        if (c && u && fseek(f, off, SEEK_SET) == 0 && fread(c, 1, csize, f) == csize && uncompress(u, &un, c, csize) == Z_OK)
            add_tex(u, (uint32_t)un, plant);
        free(c), free(u);
    }
    free(tab);
    fclose(f);
}

// every .arc under dir (rel: its RomFS path), each read from its mod's copy when one replaces it
static void walk(const char *dir, const char *rel, int depth) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        char p[1024], r[512];
        snprintf(p, sizeof p, "%s/%s", dir, de->d_name);
        snprintf(r, sizeof r, "%s/%s", rel, de->d_name);
        struct stat s;
        if (stat(p, &s)) continue;
        if (S_ISDIR(s.st_mode)) {
            static const char *const skip[] = {"player", "enemy", "weapon", "otomo", "npc", "sound", "ui", "quest", "ev", "debug", "shell"};
            bool skipped = false;
            for (size_t i = 0; depth == 0 && i < sizeof skip / sizeof *skip; i++) skipped |= !strcmp(de->d_name, skip[i]);
            if (depth < 4 && !skipped) walk(p, r, depth + 1);
        } else {
            size_t l = strlen(de->d_name);
            if (l < 4 || strcasecmp(de->d_name + l - 4, ".arc")) continue;
            const char *host = romfs_host_path(r);
            scan_arc(host ? host : p);
        }
    }
    closedir(d);
}

static int cmp_key(const void *a, const void *b) {
    uint64_t x = ((const Ent *)a)->key, y = ((const Ent *)b)->key;
    return x < y ? -1 : x > y;
}

static void *scan_thread(void *arg) {
    (void)arg;
    const char *one = romfs_host_path("nativeNX/arc/stage/m01d/a00.arc");  // (the stage folder: the base game's)
    if (one) {
        char dir[1024];
        snprintf(dir, sizeof dir, "%s", one);
        char *s = strstr(dir, "/stage/");
        if (s) {
            s[6] = 0;
            walk(dir, "nativeNX/arc/stage", 1);
        }
    }
    qsort(keys, nkeys, sizeof *keys, cmp_key);
    atomic_store(&state, 2);
    return NULL;
}

static const Ent *find(uint64_t k) {
    uint32_t lo = 0, hi = nkeys;
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2;
        if (keys[m].key < k) lo = m + 1; else hi = m;
    }
    return lo < nkeys && keys[lo].key == k ? &keys[lo] : NULL;
}

bool grasstex_match(const uint8_t *level0, uint64_t n, uint32_t w, uint32_t h) {
    int s = atomic_load(&state);
    if (s == 0) {
        int z = 0;
        if (atomic_compare_exchange_strong(&state, &z, 1)) {
            pthread_t th;
            if (pthread_create(&th, NULL, scan_thread, NULL) == 0) pthread_detach(th);
            else atomic_store(&state, 2);
        }
        return false;
    }
    if (s != 2 || !nkeys) return false;
    const Ent *e = find(grasstex_key(level0, n, w, h));
    return e && e->plant;
}

bool grasstex_ready(void) { return atomic_load(&state) == 2; }
