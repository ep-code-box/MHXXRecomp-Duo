// While the game runs: a newer release on GitHub shown as a small note at the bottom left ([Application]
// UpdateNotice, F1). The same question the launcher asks at its start (GitHub's latest release, not a draft or a
// pre-release, a version above this one): first a minute after the start, then every 30 minutes; each new version
// noted once. Nothing is downloaded or installed here (the launcher does that). Not for a development build. Android uses Java HTTPS and the Duo build version.
#include "updatecheck.h"
#include "config.h"
#include "rt.h"
#include "../updater/updater.h"
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include "update_version.h"
#ifdef __ANDROID__
#include <jni.h>
#endif

#define FIRST_MS (60 * 1000)
#define EVERY_MS (30 * 60 * 1000)
#define SHOW_NS (20ull * 1000000000ull)  // (the note's time on screen)

extern const char *g_build_version;  // (main.c)
static SDL_Mutex *g_lock;
static char g_latest[64];
static uint64_t g_since;  // when it was noted (0: nothing to show)

typedef struct { char *data; size_t size, cap; } Body;
static bool to_body(void *ctx, const void *data, size_t size) {
    Body *b = ctx;
    if (b->size + size + 1 > 1u << 20) return false;
    if (b->size + size + 1 > b->cap) {
        size_t cap = (b->size + size + 1) * 2;
        char *d = realloc(b->data, cap);
        if (!d) return false;
        b->data = d, b->cap = cap;
    }
    memcpy(b->data + b->size, data, size), b->size += size, b->data[b->size] = 0;
    return true;
}

// The GitHub repository whose releases this build compares with (MHXX_UPDATE_REPO at build time: the Duo fork's own)
#ifndef MHXX_UPDATE_REPO
#define MHXX_UPDATE_REPO "SDK1175/MHXXRecomp"
#endif

const char *update_release_url(void) { return "https://github.com/" MHXX_UPDATE_REPO "/releases/latest"; }

#ifdef __ANDROID__
// SDL attaches its worker thread to the VM; use the Activity's class loader.
static bool android_release(Body *body, HttpResult *r) {
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = env ? SDL_GetAndroidActivity() : NULL;
    if (!activity) return false;
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID method = cls ? (*env)->GetStaticMethodID(env, cls, "fetchRelease", "(Ljava/lang/String;)Ljava/lang/String;") : NULL;
    jstring url = method && !(*env)->ExceptionCheck(env) ? (*env)->NewStringUTF(env, "https://api.github.com/repos/" MHXX_UPDATE_REPO "/releases/latest") : NULL;
    jstring reply = method && url && !(*env)->ExceptionCheck(env) ? (*env)->CallStaticObjectMethod(env, cls, method, url) : NULL;
    bool ok = false;
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    else if (reply) {
        const char *data = (*env)->GetStringUTFChars(env, reply, NULL);
        if (data) {
            ok = to_body(body, data, strlen(data));
            (*env)->ReleaseStringUTFChars(env, reply, data);
        }
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (reply) (*env)->DeleteLocalRef(env, reply);
    if (url) (*env)->DeleteLocalRef(env, url);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    r->status = ok ? 200 : 0;
    return ok;
}
#endif

static void check(void) {
#ifndef __ANDROID__
    const char *url = getenv("MHXX_UPDATE_API");
#endif
    Body b = {0};
    HttpResult r = {0};
#ifdef __ANDROID__
    bool ok = android_release(&b, &r);
#else
    bool ok = http_get(url && *url ? url : "https://api.github.com/repos/" MHXX_UPDATE_REPO "/releases/latest",
                       "application/vnd.github+json", NULL, 5, to_body, &b, &r);
#endif
    Release *rel = ok && r.status == 200 ? calloc(1, sizeof *rel) : NULL;
    bool published = rel && json_release(b.data, b.size, rel) && !rel->draft && !rel->prerelease;
    if (published) LOG("[update] latest release %s (this build %s)\n", rel->tag, g_build_version);
    if (published && update_version_newer(rel->tag, g_build_version)) {
        SDL_LockMutex(g_lock);
        if (strcmp(g_latest, rel->tag)) {
            SDL_strlcpy(g_latest, rel->tag, sizeof g_latest);
            g_since = SDL_GetTicksNS();
            LOG("[update] a newer release on GitHub: %s (this one %s)\n", rel->tag, g_build_version);
        }
        SDL_UnlockMutex(g_lock);
    } else if (!ok || r.status != 200)
        LOG("[update] GitHub not asked or no answer (%s, %d)\n", ok ? "" : r.error, r.status);
    free(rel), free(b.data);
}

static int SDLCALL run(void *unused) {
    (void)unused;
    SDL_Delay(FIRST_MS);
    for (;;) {
        if (config_update_notice()) check();
        SDL_Delay(EVERY_MS);
    }
    return 0;
}

void update_check_start(void) {
    const char *v = g_build_version;
    if (!*v || strstr(v, "-g") || !strcmp(v, "unknown")) return;  // (a development build: no release to compare)
    g_lock = SDL_CreateMutex();
    SDL_Thread *t = g_lock ? SDL_CreateThread(run, "update check", NULL) : NULL;
    if (t) SDL_DetachThread(t);
}

bool update_notice(uint64_t now, char *version, size_t size, float *age) {
    if (!g_lock || !config_update_notice()) return false;
    SDL_LockMutex(g_lock);
    bool show = g_since && now - g_since < SHOW_NS;
    if (show) SDL_strlcpy(version, g_latest, size), *age = (now - g_since) / 1e9f;
    SDL_UnlockMutex(g_lock);
    return show;
}
