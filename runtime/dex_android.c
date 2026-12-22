// Read-only Android companion bridge. No guest calls and no save/quest writes.
#ifdef __ANDROID__
#include <jni.h>
#include "rt.h"
#include "game/addr.h"
#include "romfs.h"
#include "config.h"
#include "shop_selection.h"
#include "hle/itembar.h"
#include "services/saveedit.h"
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

static uint32_t dex_read32(uint32_t address) {
    return address && !(address & 3u) && kernel_mapped(address, 4) ? LD32(address) : 0;
}
// The charms the game can make (services/saveedit.c: the appraisal tables), for the companion's gear advice
// (DexDecoAdvice): per source 0..3, {second-skill percent, n1, tree lo hi x n1, n2, tree lo hi x n2}; NULL when the
// tables aren't read (not this game's files).
JNIEXPORT jintArray JNICALL Java_io_github_morerokk_mhgurecomp_DexDecoAdvice_nativeCharmTable(JNIEnv *env, jclass cls, jint src) {
    (void)cls;
    if (!saveedit_ready() || src < 0 || src > 3) return NULL;
    const SaveEditSkill *one = NULL, *two = NULL;
    int n1 = saveedit_skills(src, 0, &one), n2 = saveedit_skills(src, 1, &two);
    if (n1 < 0) n1 = 0;
    if (n2 < 0) n2 = 0;
    jint *v = malloc(sizeof(jint) * (3 + 3 * (n1 + n2)));
    if (!v) return NULL;
    int k = 0;
    v[k++] = saveedit_second_chance(src), v[k++] = n1;
    for (int i = 0; i < n1; i++) v[k++] = one[i].tree, v[k++] = one[i].lo, v[k++] = one[i].hi;
    v[k++] = n2;
    for (int i = 0; i < n2; i++) v[k++] = two[i].tree, v[k++] = two[i].lo, v[k++] = two[i].hi;
    jintArray out = (*env)->NewIntArray(env, k);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, k, v);
    free(v);
    return out;
}
// The slot counts such a charm can have (bit n: n slots); second < 0: none
JNIEXPORT jint JNICALL Java_io_github_morerokk_mhgurecomp_DexDecoAdvice_nativeCharmSlots(JNIEnv *env, jclass cls, jint src, jint first, jint v1, jint second, jint v2) {
    (void)env, (void)cls;
    int kinds[4];
    return saveedit_charm_slots(src, first, v1, second, v2, kinds);
}
JNIEXPORT jstring JNICALL Java_io_github_morerokk_mhgurecomp_DexDecoAdvice_nativeCharmSource(JNIEnv *env, jclass cls, jint src) {
    (void)cls;
    const char *n = saveedit_source_name(src);
    return (*env)->NewStringUTF(env, n ? n : "");
}
// Into the equipment box of the character in play (as the port menu's Save tools do): "1" + what happened, or "0" + why
JNIEXPORT jstring JNICALL Java_io_github_morerokk_mhgurecomp_DexDecoAdvice_nativeCharmAdd(JNIEnv *env, jclass cls, jint src, jint first, jint v1, jint second, jint v2, jint slots) {
    (void)cls;
    char msg[256] = "1";
    bool ok = saveedit_in_game() && saveedit_live_add_charm(src, first, v1, second, v2, slots, msg + 1, sizeof msg - 1);
    if (!ok) {
        if (!saveedit_in_game()) snprintf(msg + 1, sizeof msg - 1, "게임 안(마을·집회소)에서만 넣을 수 있어요.");
        msg[0] = '0';
    }
    return (*env)->NewStringUTF(env, msg);
}
// Decorations (item ids, counts) into the item box of the character in play: "1"/"0" + the message, as nativeCharmAdd
JNIEXPORT jstring JNICALL Java_io_github_morerokk_mhgurecomp_DexDecoAdvice_nativeItemsAdd(JNIEnv *env, jclass cls, jintArray jids, jintArray jcounts) {
    (void)cls;
    char msg[256] = "1";
    jsize n = jids ? (*env)->GetArrayLength(env, jids) : 0;
    jint *ids = n ? (*env)->GetIntArrayElements(env, jids, NULL) : NULL, *counts = n ? (*env)->GetIntArrayElements(env, jcounts, NULL) : NULL;
    int a[64], b[64], m = 0;
    for (jsize i = 0; ids && counts && i < n && m < 64; i++) a[m] = ids[i], b[m] = counts[i], m++;
    if (ids) (*env)->ReleaseIntArrayElements(env, jids, ids, JNI_ABORT);
    if (counts) (*env)->ReleaseIntArrayElements(env, jcounts, counts, JNI_ABORT);
    bool ok = m && saveedit_in_game() && saveedit_live_add_items(a, b, m, msg + 1, sizeof msg - 1);
    if (!ok) {
        if (!saveedit_in_game()) snprintf(msg + 1, sizeof msg - 1, "게임 안(마을·집회소)에서만 넣을 수 있어요.");
        msg[0] = '0';
    }
    return (*env)->NewStringUTF(env, msg);
}
static uint32_t dex_quest_id(uint32_t id) { return id && id < 10000000u ? id : 0; }
JNIEXPORT jlong JNICALL Java_io_github_morerokk_mhgurecomp_MHGUActivity_nativeDexQuest(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    // These are direct singleton globals, unlike rewardbox's relocated GOT slot.
    uint32_t selector = dex_read32(A_G_SELECTOR), quest = dex_read32(A_G_SQUEST);
    uint32_t ordered = 0, active = 0;
    if (selector >= HEAP_BASE && selector < HEAP_MAX - 0xd6cu)
        ordered = dex_quest_id(dex_read32(selector + 0xd68u));
    if (quest >= HEAP_BASE && quest < HEAP_MAX - 0xa8u) {
        uint32_t data = dex_read32(quest + 0xa4u);
        if (data >= HEAP_BASE && data < HEAP_MAX - 12u)
            active = dex_quest_id(dex_read32(data + 8u));
    }
    return (jlong)(((uint64_t)active << 32) | ordered);
}
// The hunting horn (as the "Hunting Horn Melodies HUD" mod by Alixknd reads MHGU 1.4.0; the same places in MHXX 1.5.1):
// our player = sPlayer +0x1c[sGameControl +0x30]; its data +0x13c4: +0x14c the weapon type (12 the horn), +0x16a the
// horn's three notes (1..8). The player's +0x29dc: 29 song-effect slots (a byte each: which level is on), +0x29fc their
// timers (floats, 60 fps frames), +0x2a70 each effect's full time, +0x3325 the notes just played (4 bytes, the
// latest first). Null when the horn is not ours. Read only. Returned: notes[3], levels[29], seconds[29], played[4],
// full[29], frames[29].
static bool dex_heap(uint32_t a, uint32_t size) { return a >= HEAP_BASE && a < HEAP_MAX - size && !(a & 3u) && kernel_mapped(a, size); }
JNIEXPORT jintArray JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeHorn(JNIEnv *env, jclass cls) {
    (void)cls;
    uint32_t gc = dex_read32(A_G_GAMECONTROL), sp = dex_read32(A_G_SPLAYER);
    if (!dex_heap(gc, 0x34) || !dex_heap(sp, 0x2c)) return NULL;
    uint32_t slot = LD32(gc + 0x30);
    if (slot >= 4) return NULL;
    uint32_t pl = LD32(sp + 0x1c + 4 * slot);
    if (!dex_heap(pl, 0x3330)) return NULL;
    uint32_t pd = LD32(pl + 0x13c4);
    if (!dex_heap(pd, 0x180) || LD32(pd + 0x14c) != 12) return NULL;
    enum { N = 3 + 29 * 2 + 4 + 29 * 2 };
    jint out[N];
    for (int k = 0; k < 3; k++) {
        unsigned n = LD16(pd + 0x16a + 2 * k);
        if (n < 1 || n > 8) return NULL;
        out[k] = (jint)n;
    }
    for (int i = 0; i < 29; i++) {
        float t; uint32_t bits = LD32(pl + 0x29fc + 4 * i); memcpy(&t, &bits, 4);
        out[3 + i] = LD8(pl + 0x29dc + i);
        out[3 + 29 + i] = t > 0 && t < 1e7f ? (jint)(t / 60.0f + 0.999f) : 0;  // whole seconds left
        float m; bits = LD32(pl + 0x2a70 + 4 * i); memcpy(&m, &bits, 4);
        out[3 + 58 + 4 + i] = m > 0 && m < 1e7f ? (jint)(m + 0.5f) : 0;            // the effect's full time
        out[3 + 58 + 4 + 29 + i] = t > 0 && t < 1e7f ? (jint)(t + 0.5f) : 0;       // frames left
    }
    // the notes just played, the latest first (+0x3325, 4 bytes): how far into a song the player is
    for (int k = 0; k < 4; k++) { unsigned n = LD8(pl + 0x3325 + k); out[3 + 58 + k] = n <= 8 ? (jint)n : 0; }
    jintArray a = (*env)->NewIntArray(env, N);
    if (a) (*env)->SetIntArrayRegion(env, a, 0, N, out);
    return a;
}
JNIEXPORT jboolean JNICALL Java_io_github_morerokk_mhgurecomp_MHGUActivity_nativeDexKey(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return g_config.android_overlay_key != 0;
}
JNIEXPORT jboolean JNICALL Java_io_github_morerokk_mhgurecomp_MHGUActivity_nativeDexReady(JNIEnv *env,jclass cls) {
    (void)env;(void)cls;ItembarSnapshot now;itembar_read_now(&now);return now.mode_valid?JNI_TRUE:JNI_FALSE;
}
JNIEXPORT jint JNICALL Java_io_github_morerokk_mhgurecomp_MHGUActivity_nativeDexTown(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    uint32_t gc = dex_read32(A_G_GAMECONTROL);
    if (gc < HEAP_BASE || gc >= HEAP_MAX - 0x4du || !kernel_mapped(gc + 0x4cu, 1)) return -1;
    unsigned town = LD8(gc + 0x4cu);
    return town <= 7 || town == 255 ? (jint)town : -1;
}
JNIEXPORT jstring JNICALL Java_io_github_morerokk_mhgurecomp_MHGUActivity_nativeDexShop(JNIEnv *env, jclass cls) {
    (void)cls; ShopSelection s;
    if (!shop_selection_read(&s)) return NULL;
    char json[768]; int n = s.craft
        ? snprintf(json, sizeof json, "{\"kind\":\"craft\",\"made\":%u,\"type\":%u,\"id\":%u,\"recipe\":{\"items\":[", s.craft == 2, s.cls, s.id)
        : snprintf(json, sizeof json,
        "{\"kind\":\"weapon\",\"cls\":%u,\"id\":%u,\"level\":%u,\"recipe\":{\"group\":%u,\"points\":%u,\"items\":[",
        s.cls,s.id,s.level,s.group,s.points);
    bool first = true;
    for (unsigned i=0;i<4;i++) if (s.items[i]) {
        n += snprintf(json+n,sizeof json-n,"%s[%u,%u]",first?"":",",s.items[i],s.quantities[i]); first=false;
    }
    snprintf(json+n,sizeof json-n,"]}}");
    return (*env)->NewStringUTF(env,json);
}
// Fixed table IDs only: no arbitrary file paths are exposed to Java or WebView.
JNIEXPORT jstring JNICALL Java_io_github_morerokk_mhgurecomp_MHGUActivity_nativeDexTextPath(JNIEnv *env, jclass cls, jint table, jboolean original) {
    (void)cls;
    if (!romfs_size()) return NULL;
    static const int classes[14] = {0,1,2,3,4,6,7,8,9,10,11,12,13,14};
    char relative[128], path[1400];
    if (table == 0) snprintf(relative,sizeof relative,"nativeNX/table/armorSeriesData_jpn.gmd");
    else if (table >= 1 && table <= 14) snprintf(relative,sizeof relative,"nativeNX/table/weapon%02dMsgData_jpn.gmd",classes[table-1]);
    else if (table == 15) snprintf(relative,sizeof relative,"nativeNX/table/itemData_jpn.gmd");
    else if (table == 16) snprintf(relative,sizeof relative,"nativeNX/table/skillTypeData_jpn.gmd");
    else if (table == 17) snprintf(relative,sizeof relative,"nativeNX/table/skillData_jpn.gmd");
    else if (table == 18) snprintf(relative,sizeof relative,"nativeNX/arc/resident.arc");
    else if (table == 19) snprintf(relative,sizeof relative,"nativeNX/arc/ui/equipMsgData.arc");
    else if (table == 20) snprintf(relative,sizeof relative,"nativeNX/table/fueMusicInfData_jpn.gmd");
    else return NULL;
    const char *resolved;
    if (original) { extern const char *g_game_dir; snprintf(path,sizeof path,"%s/romfs/%s",g_game_dir,relative); resolved=path; }
    else resolved=romfs_host_path(relative);
    return resolved ? (*env)->NewStringUTF(env,resolved) : NULL;
}
#endif

// The game's icon atlas (resident.arc GUI\99_texture\HD_cmn_icon_GSM_NOMIP, 512x1024: grey icons the game tints) as
// {w, h, ARGB pixels...} for the lower screen's own pictures: the item shapes in 48 px cells from y 416, ten a row
// (shape s at s % 10, s / 10), the horn's note at the right. Null if not found.
uint8_t *gametex_rgba(const char *arc, const char *name, uint32_t *w, uint32_t *h);
static jintArray texture_pixels(JNIEnv *env, jstring jarc, const char *name);
JNIEXPORT jintArray JNICALL Java_io_github_morerokk_mhgurecomp_DexGameIcons_nativeAtlas(JNIEnv *env, jclass cls, jstring jarc) {
    (void)cls;
    return texture_pixels(env, jarc, "GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP");
}
// The monsters' icons (resident.arc GUI\99_texture\HD_cmn_micon00 / 01_BM_MQ_NOMIP: 72 px cells, seven a row, in the
// order of the game's monster names), sheet 0 or 1, as nativeAtlas.
JNIEXPORT jintArray JNICALL Java_io_github_morerokk_mhgurecomp_DexGameIcons_nativeMonsterSheet(JNIEnv *env, jclass cls, jstring jarc, jint sheet) {
    (void)cls;
    return texture_pixels(env, jarc, sheet ? "GUI\\99_texture\\HD_cmn_micon01_BM_MQ_NOMIP" : "GUI\\99_texture\\HD_cmn_micon00_BM_MQ_NOMIP");
}
// The lower screen's panel sheet (resident.arc GUI\99_texture\HD_custom_pnl2_BM_NOMIP, 512x512): a Hunter Art's bar
// as the quest's HUD draws it - its frame (white, drawn black) at x 211..445 y 12..36 and its name plate x 224..432
// y 49..72 - as nativeAtlas.
JNIEXPORT jintArray JNICALL Java_io_github_morerokk_mhgurecomp_DexGameIcons_nativePanelSheet(JNIEnv *env, jclass cls, jstring jarc) {
    (void)cls;
    return texture_pixels(env, jarc, "GUI\\99_texture\\HD_custom_pnl2_BM_NOMIP");
}
JNIEXPORT jintArray JNICALL Java_io_github_morerokk_mhgurecomp_DexWindow_nativeWindowSheet(JNIEnv *env, jclass cls, jstring jarc) {
    (void)cls;
    return texture_pixels(env, jarc, "GUI\\99_texture\\HD_window_BM_MQ_NOMIP");
}
JNIEXPORT jintArray JNICALL Java_io_github_morerokk_mhgurecomp_DexWindow_nativeDecorSheet(JNIEnv *env, jclass cls, jstring jarc, jint slot) {
    (void)cls;
    static const char *names[]={"GUI\\99_texture\\HD_lobby00_BM_NOMIP", "GUI\\99_texture\\HD_questCounter_BM_NOMIP", "GUI\\99_texture\\HD_load00_BM_NOMIP"};
    return slot>=0 && slot<3 ? texture_pixels(env,jarc,names[slot]) : NULL;
}
static jintArray texture_pixels(JNIEnv *env, jstring jarc, const char *name) {
    uint32_t w = 0, h = 0;
    const char *arc = jarc ? (*env)->GetStringUTFChars(env, jarc, NULL) : NULL;  // (resident.arc, as the companion reads it)
    // (a relative path is the app's files folder's, as Java opens it: SDL's own file opening takes a relative path on
    // Android for one inside the APK, so it goes whole)
    char full[1024];
    if (arc && arc[0] && arc[0] != '/') {
        char cwd[512];
        snprintf(full, sizeof full, "%s/%s", getcwd(cwd, sizeof cwd) ? cwd : ".", arc);
    } else snprintf(full, sizeof full, "%s", arc && arc[0] ? arc : "nativeNX/arc/resident.arc");
    uint8_t *px = gametex_rgba(full, name, &w, &h);
    LOG("[dexicons] %s from %s: %s (%ux%u)\n", name, full, px ? "read" : "not read", w, h);
    if (arc) (*env)->ReleaseStringUTFChars(env, jarc, arc);
    if (!px) return NULL;
    jintArray out = (*env)->NewIntArray(env, (jsize)(2 + w * h));
    jint *o = out ? (*env)->GetIntArrayElements(env, out, NULL) : NULL;
    if (o) {
        o[0] = (jint)w, o[1] = (jint)h;
        for (uint32_t i = 0; i < w * h; i++)
            o[2 + i] = (jint)((uint32_t)px[i * 4 + 3] << 24 | (uint32_t)px[i * 4] << 16 | (uint32_t)px[i * 4 + 1] << 8 | px[i * 4 + 2]);
        (*env)->ReleaseIntArrayElements(env, out, o, 0);
    }
    free(px);
    return out;
}
