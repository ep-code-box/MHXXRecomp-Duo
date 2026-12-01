// Read-only Android companion bridge. No guest calls and no save/quest writes.
#ifdef __ANDROID__
#include <jni.h>
#include "rt.h"
#include "game/addr.h"
#include "romfs.h"
#include <stdio.h>

static uint32_t dex_read32(uint32_t address) {
    return address && !(address & 3u) && kernel_mapped(address, 4) ? LD32(address) : 0;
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
    else return NULL;
    const char *resolved;
    if (original) { extern const char *g_game_dir; snprintf(path,sizeof path,"%s/romfs/%s",g_game_dir,relative); resolved=path; }
    else resolved=romfs_host_path(relative);
    return resolved ? (*env)->NewStringUTF(env,resolved) : NULL;
}
#endif
