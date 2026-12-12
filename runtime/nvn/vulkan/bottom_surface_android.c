// Duo HUD surface lives inside DexCompanion's single Presentation.
#include "bottom_hud.h"
#ifdef MHGU_DUAL_SCREEN
#include <android/native_window_jni.h>
#include <jni.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../../hle/itembar.h"
#include "../../hle/input.h"
#include "../../hle/input.h"
#include <stdio.h>

// Fixed readback size bounds the cost independently of the panel's physical resolution.
#define PANEL_W 640  // (the whole lower panel, landscape: the 4 x 3 grid, bottom_hud.c screen_fit)
#define PANEL_H 352
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static ANativeWindow *window;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static uint32_t picture[PANEL_W * PANEL_H];
static bool fresh;
static void copy_picture(const uint32_t *px, uint32_t w, uint32_t h, void *unused) {
    (void)unused;
    if (w == PANEL_W && h == PANEL_H) memcpy(picture, px, sizeof picture);
}
static void *panel_thread(void *unused) {
    (void)unused;
    uint64_t seq = 0;
    bool empty = false;
    for (;;) {
        struct timespec pause = {0, 33333333};
        nanosleep(&pause, NULL);
        pthread_mutex_lock(&lock);
        if (window) {
            bool changed = false;
            if (bottom_hud_stale()) {
                if (!empty || fresh) bottom_hud_empty_picture(picture, PANEL_W, PANEL_H, true), changed = true;
                empty = true;
            } else if (bottom_hud_take(copy_picture, NULL, &seq)) changed = true, empty = false;
            if (fresh && !changed) bottom_hud_empty_picture(picture, PANEL_W, PANEL_H, true), changed = true;
            if (fresh || changed) {
                ANativeWindow_Buffer out;
                if (ANativeWindow_lock(window, &out, NULL) == 0) {
                    bottom_hud_apply_mode(picture, PANEL_W, PANEL_H);
                    if (out.width == PANEL_W && out.height == PANEL_H)
                        for (int y = 0; y < PANEL_H; y++)
                            memcpy((uint32_t *)out.bits + y * out.stride, picture + y * PANEL_W, PANEL_W * 4);
                    ANativeWindow_unlockAndPost(window);
                    fresh = false;
                }
            }
        }
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}
static void start_thread(void) {
    pthread_t t;
    if (pthread_create(&t, NULL, panel_thread, NULL) == 0) pthread_detach(t);
}
static void set_prowler(bool value){
    pthread_mutex_lock(&lock);
    if(bottom_hud_set_prowler(value))fresh=true;
    pthread_mutex_unlock(&lock);
}
JNIEXPORT void JNICALL Java_io_github_morerokk_mhgurecomp_DexBattleView_nativeProwler(JNIEnv *env,jclass cls,jboolean prowler){
    (void)env;(void)cls;set_prowler(prowler!=0);
}
JNIEXPORT void JNICALL Java_io_github_morerokk_mhgurecomp_DexBattleView_nativeSurface(JNIEnv *env, jclass cls, jobject surface) {
    (void)cls;
    pthread_mutex_lock(&lock);
    g_bottom_hud_on = false;
    bottom_hud_touch(false, 0, 0);
    if (window) ANativeWindow_release(window), window = NULL;
    if (surface) {
        bottom_hud_set_size(PANEL_W, PANEL_H);
        window = ANativeWindow_fromSurface(env, surface);
        if (window && ANativeWindow_setBuffersGeometry(window, PANEL_W, PANEL_H, WINDOW_FORMAT_RGBA_8888) == 0) {
            fresh = true;
            pthread_once(&once, start_thread);
            g_bottom_hud_on = true;
        } else if (window) ANativeWindow_release(window), window = NULL;
    }
    pthread_mutex_unlock(&lock);
}
JNIEXPORT jstring JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeItems(JNIEnv *env, jclass cls) {
    (void)cls;
    ItembarSnapshot s;
    bool live = itembar_snapshot(&s);
    ItembarSnapshot now;
    itembar_read_now(&now);
    // The current player wins over the previous mode's still-fresh quest-bar snapshot.
    if(now.mode_valid){
        if(live&&s.prowler!=now.prowler)live=false;
        set_prowler(now.prowler);
    }else if(live)set_prowler(s.prowler);
    char json[4096];
    // (the Prowler's support moves as 10000 + their id, beside the items' ids)
    int n = snprintf(json, sizeof json, "{\"live\":%s,\"maySelect\":%s,\"selected\":%u,\"result\":%u,\"arts\":%u,\"prowler\":%s,\"items\":[",live?"true":"false",s.may_select?"true":"false",s.prowler&&s.selected?10000u+s.selected:s.selected,s.result,bottom_hud_visible_arts(),(now.mode_valid?now.prowler:s.prowler)?"true":"false");
    bool first = true;
    if (live && s.prowler) for (unsigned k=1;k<=8;k++) if (s.moves[k] && s.moves[k] < 0xf0) {
        n += snprintf(json+n,sizeof json-n,"%s[%u,1]",first?"":",",10000u+s.moves[k]);first=false;
    }
    if (live && !s.prowler)
    for (unsigned i=0;i<ITEMBAR_SLOTS;i++) if (s.ids[i] && s.quantities[i]) {
        n += snprintf(json+n,sizeof json-n,"%s[%u,%u]",first?"":",",s.ids[i],s.quantities[i]);first=false;
    }
    n += snprintf(json+n,sizeof json-n,"],\"mix\":%u,\"mixItem\":%u,\"mixCount\":%u",s.mix_result,s.mix_item,s.mix_count);
    if (!live) {  // (outside a quest: the pouch as it is now, for the picker)
        n += snprintf(json+n,sizeof json-n,",\"pouchNow\":[");
        bool f = true;
        for (unsigned i=0;i<ITEMBAR_SLOTS;i++) if (now.ids[i] && now.quantities[i]) {
            n += snprintf(json+n,sizeof json-n,"%s[%u,%u]",f?"":",",now.ids[i],now.quantities[i]);f=false;
        }
        n += snprintf(json+n,sizeof json-n,"]");
    }
    if (now.mode_valid) {  // current player, even while a previous mode bar is still live
            n += snprintf(json+n,sizeof json-n,",\"prowlerNow\":%s,\"movesNow\":[",now.prowler?"true":"false");
            bool g = true;
            for (unsigned k=1;k<=8;k++) if (now.moves[k] && now.moves[k] < 0xf0) { n += snprintf(json+n,sizeof json-n,"%s%u",g?"":",",10000u+now.moves[k]); g=false; }
            n += snprintf(json+n,sizeof json-n,"]");
            if (!now.prowler) n += snprintf(json+n,sizeof json-n,",\"artsNow\":[%u,%u,%u]",now.arts[0],now.arts[1],now.arts[2]);
        }
    if (!s.mix_known_valid && now.mix_known_valid) { memcpy(s.mix_known, now.mix_known, sizeof s.mix_known); s.mix_known_valid = true; }
    if (s.mix_known_valid) {  // (the recipes the game's own list shows, a bit by number: hex)
        n += snprintf(json+n,sizeof json-n,",\"known\":\"");
        for (unsigned i = 0; i < sizeof s.mix_known; i++) n += snprintf(json+n,sizeof json-n,"%02x",s.mix_known[i]);
        n += snprintf(json+n,sizeof json-n,"\"");
    }
    snprintf(json+n,sizeof json-n,"}");
    return (*env)->NewStringUTF(env,json);
}
JNIEXPORT jboolean JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeSelect(JNIEnv *env, jclass cls, jint id) {
    (void)env; (void)cls;
    if (id > 10000 && id < 10256) return itembar_select_move((uint8_t)(id - 10000));
    return id > 0 && id <= 4095 && itembar_select((uint16_t)id);
}
JNIEXPORT jboolean JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeMix(JNIEnv *env, jclass cls, jint recipe) {
    (void)env; (void)cls;
    return recipe >= 0 && recipe < 256 && itembar_mix((uint16_t)recipe);
}
JNIEXPORT void JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeGeometry(JNIEnv *env,jclass cls,jfloatArray bounds) {
    (void)cls;if(!bounds||(*env)->GetArrayLength(env,bounds)!=9)return;
    float r[9];(*env)->GetFloatArrayRegion(env,bounds,0,9,r);if((*env)->ExceptionCheck(env))return;bottom_hud_set_duo_geometry(r);
}
JNIEXPORT void JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeColumns(JNIEnv *env, jclass cls, jfloatArray x) {
    (void)cls;
    if (!x || (*env)->GetArrayLength(env, x) != 5) return;
    float v[5];
    (*env)->GetFloatArrayRegion(env, x, 0, 5, v);
    bottom_hud_set_columns(v);
}
JNIEXPORT jboolean JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeGesture(JNIEnv *env, jclass cls, jint n) {
    (void)env; (void)cls;
    return n >= 1 && n <= 16 && itembar_gesture((unsigned)n);
}
// A favourite action: 1 kick (-), 2 crouch (B), 3 camera behind (L), 4 chat (ZR), as the game's own tips name them;
// 5 use (Y), after a favourite's selection took
JNIEXPORT void JNICALL Java_io_github_morerokk_mhgurecomp_DexBattlePanel_nativeAction(JNIEnv *env, jclass cls, jint action) {
    (void)env; (void)cls;
    static const int buttons[6] = {-1, BTN_MINUS, BTN_B, BTN_L, BTN_ZR, BTN_Y};  // (5: Y, the item in hand used - a Prowler's move)
    if (action >= 1 && action <= 5) bottom_hud_press(buttons[action]);
}
JNIEXPORT void JNICALL Java_io_github_morerokk_mhgurecomp_DexBattleView_nativeCancel(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    bottom_hud_clear_input();
    itembar_cancel_selection();
}
JNIEXPORT void JNICALL Java_io_github_morerokk_mhgurecomp_DexBattleView_nativeTouch(JNIEnv *env, jclass cls, jboolean down, jfloat x, jfloat y) {
    (void)env; (void)cls;
    if (!down || !g_bottom_hud_on || x < 0 || y < 0 || x >= 1 || y >= 1) bottom_hud_touch(false, 0, 0);
    else bottom_hud_touch(true, (uint32_t)(x * PANEL_W), (uint32_t)(y * PANEL_H));
}
#endif
