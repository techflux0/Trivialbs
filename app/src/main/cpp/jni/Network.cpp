//
// C++ → Kotlin connectivity bridge. Mirrors the Leaderboard.cpp registration
// pattern: MainActivity hands us a NetworkMonitor and we query isOnline().
//

#include <jni.h>
#include <android/log.h>
#include "network.h"

#define LOG_TAG "NetworkJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;
static jobject gNetworkMonitor = nullptr;

static JNIEnv* netAcquireEnv(bool& attached) {
    if (!g_jvm) return nullptr;
    JNIEnv* env = nullptr;
    attached = false;
    if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
        else env = nullptr;
    }
    return env;
}

bool Network_isOnline() {
    if (!gNetworkMonitor) return true;
    bool att = false;
    JNIEnv* env = netAcquireEnv(att);
    if (!env) return true;

    bool online = true;
    jclass cls = env->GetObjectClass(gNetworkMonitor);
    jmethodID m = env->GetMethodID(cls, "isOnline", "()Z");
    if (m) online = env->CallBooleanMethod(gNetworkMonitor, m) == JNI_TRUE;
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
    return online;
}

extern "C" {

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterNetworkMonitor(
        JNIEnv* env, jobject, jobject monitor) {
    if (gNetworkMonitor) env->DeleteGlobalRef(gNetworkMonitor);
    gNetworkMonitor = env->NewGlobalRef(monitor);
    LOGD("NetworkMonitor registered");
}

} // extern "C"
