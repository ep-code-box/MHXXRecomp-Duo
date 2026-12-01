// Vulkan entry point shared by SDL's surface handling and the runtime's Volk.
// Selection applies only to this process, before the first Vulkan instance.
#include <vulkan/vulkan.h>
#include <SDL3/SDL.h>
#include <jni.h>
#include <adrenotools/driver.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static PFN_vkGetInstanceProcAddr get_proc;
static void *loader;
static void init_loader(void) {
    if (get_proc) return;
    const char *choice = getenv("MHXX_TURNIP");
    if (choice && !strcmp(choice, "1")) {
        char libdir[1024] = "";
        JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
        jobject activity = (jobject)SDL_GetAndroidActivity();
        if (env && activity) {
            jclass cls = (*env)->GetObjectClass(env, activity);
            jmethodID method = (*env)->GetMethodID(env, cls, "getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
            jobject info = (*env)->CallObjectMethod(env, activity, method);
            jclass icls = (*env)->GetObjectClass(env, info);
            jfieldID field = (*env)->GetFieldID(env, icls, "nativeLibraryDir", "Ljava/lang/String;");
            jstring path = (jstring)(*env)->GetObjectField(env, info, field);
            const char *utf = (*env)->GetStringUTFChars(env, path, NULL);
            snprintf(libdir, sizeof libdir, "%s/", utf);
            (*env)->ReleaseStringUTFChars(env, path, utf);
            (*env)->DeleteLocalRef(env, path); (*env)->DeleteLocalRef(env, icls);
            (*env)->DeleteLocalRef(env, info); (*env)->DeleteLocalRef(env, cls);
            (*env)->DeleteLocalRef(env, activity);
        }
        // A722 currently requires sysmem. Do not alter global/system drivers.
        setenv("TU_DEBUG", "sysmem", 1);
        if (libdir[0]) loader = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL,
            ADRENOTOOLS_DRIVER_CUSTOM, NULL, libdir, libdir, "libturnip_v32.so", NULL, NULL);
        __android_log_print(ANDROID_LOG_INFO, "MHXXDriver", "Turnip loader %s", loader ? "opened" : "failed; using system");
    }
    if (!loader) loader = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (loader) get_proc = (PFN_vkGetInstanceProcAddr)dlsym(loader, "vkGetInstanceProcAddr");
    if (!get_proc) __android_log_print(ANDROID_LOG_ERROR, "MHXXDriver", "No Vulkan entry point: %s", dlerror());
}
__attribute__((visibility("default"))) VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
vkGetInstanceProcAddr(VkInstance instance, const char *name) {
    init_loader();
    return get_proc ? get_proc(instance, name) : NULL;
}
