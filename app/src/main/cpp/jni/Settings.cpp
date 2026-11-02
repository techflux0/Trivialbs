//
// Created by Flux on 10/06/2026.
//


#include <jni.h>
#include <string>
#include <android/log.h>
#include "engine/utils/SettingManager.h"

#define LOG_TAG "SettingsJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

// Single JVM ref owned by main.cpp
extern JavaVM* g_jvm;

static jobject gSettingsManager = nullptr;

static JNIEnv* acquireEnv(bool& attached) {
    if (!g_jvm) return nullptr;
    JNIEnv* env = nullptr;
    attached = false;
    if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
        else env = nullptr;
    }
    return env;
}

static void callBool(const char* method, bool v) {
    if (!gSettingsManager) return;
    bool att = false;
    JNIEnv* env = acquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gSettingsManager);
    jmethodID m = env->GetMethodID(cls, method, "(Z)V");
    if (m) env->CallVoidMethod(gSettingsManager, m, (jboolean)v);
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

// Called by HomeScreen SettingsPopup toggle callbacks
void Settings_saveMusic        (bool v) { callBool("setMusicEnabled",         v); }
void Settings_saveSound        (bool v) { callBool("setSoundEnabled",         v); }
void Settings_saveNotifications(bool v) { callBool("setNotificationsEnabled", v); }
void Settings_saveVibration    (bool v) { callBool("setVibrationEnabled",     v); }
void Settings_saveShowHints    (bool v) { callBool("setShowHints",            v); }

extern "C" {

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_SettingsManager_nativeOnMusicChanged(
        JNIEnv*, jclass, jboolean v) {
    SettingsManager::getInstance().setMusic(v == JNI_TRUE);
}
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_SettingsManager_nativeOnSoundChanged(
        JNIEnv*, jclass, jboolean v) {
    SettingsManager::getInstance().setSound(v == JNI_TRUE);
}
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_SettingsManager_nativeOnNotificationsChanged(
        JNIEnv*, jclass, jboolean v) {
    SettingsManager::getInstance().setNotifications(v == JNI_TRUE);
}
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_SettingsManager_nativeOnVibrationChanged(
        JNIEnv*, jclass, jboolean v) {
    SettingsManager::getInstance().setVibration(v == JNI_TRUE);
}
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_SettingsManager_nativeOnShowHintsChanged(
        JNIEnv*, jclass, jboolean v) {
    SettingsManager::getInstance().setShowHints(v == JNI_TRUE);
}
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_SettingsManager_nativeOnLanguageChanged(
        JNIEnv* env, jclass, jstring language) {
    const char* s = env->GetStringUTFChars(language, nullptr);
    if (s) { SettingsManager::getInstance().setLanguage(s); env->ReleaseStringUTFChars(language, s); }
}
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_SettingsManager_nativeOnGraphicsChanged(
        JNIEnv*, jclass, jint q) {
    SettingsManager::getInstance().setGraphics((int)q);
}
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterSettingsManager(
        JNIEnv* env, jobject, jobject mgr) {
    if (gSettingsManager) env->DeleteGlobalRef(gSettingsManager);
    gSettingsManager = env->NewGlobalRef(mgr);
    LOGD("SettingsManager registered");
}

} // extern "C"
// JNI_OnLoad is in main.cpp only.
