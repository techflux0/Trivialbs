//
// Created by Flux on 01/05/2025
//
#include <jni.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include "engine/core/Game.h"
#include "engine/input/InputManager.h"
#include "engine/utils/AssetManager.h"
#include "engine/core/ImGuiManager.h"

#define LOG_TAG "LinByteJNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static Game           g_game;
static AAssetManager* g_assetMgr = nullptr;

JavaVM* g_jvm = nullptr;

JNIEXPORT jint JNI_OnLoad(JavaVM* vm, void*) {
    g_jvm = vm;
    return JNI_VERSION_1_6;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeInit(
        JNIEnv* env, jobject,
        jobject assetManager,
        jint screenW, jint screenH)
{
    g_assetMgr = AAssetManager_fromJava(env, assetManager);
    if (!g_assetMgr) return;
    AssetManager::init(g_assetMgr);
    g_game.init(static_cast<float>(screenW), static_cast<float>(screenH));
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeImGuiInit(
        JNIEnv*, jobject,
        jint screenW, jint screenH)
{
    ImGuiManager::getInstance().init(
            static_cast<float>(screenW),
            static_cast<float>(screenH));
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeImGuiShutdown(
        JNIEnv*, jobject)
{
    ImGuiManager::getInstance().shutdown();
}

extern "C"

JNIEXPORT jstring JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRenderImGui(
        JNIEnv* env, jobject,
        jfloat dt)
{
    std::string result = g_game.renderImGui(static_cast<float>(dt));
    return env->NewStringUTF(result.c_str());
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeHasImGuiOverlay(
        JNIEnv*, jobject)
{
    return static_cast<jboolean>(g_game.hasImGuiOverlay());
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnRoomCode(
        JNIEnv* env, jobject,
        jstring code)
{
    const char* cstr = env->GetStringUTFChars(code, nullptr);
    if (cstr) {
        g_game.onRoomCode(std::string(cstr));
        env->ReleaseStringUTFChars(code, cstr);
    }
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnTouchDown(
        JNIEnv* env, jobject,
        jfloat x, jfloat y)
{
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (mgr.isInitialized()) {
        mgr.onTouchDown(x, y);
        if (g_game.hasImGuiOverlay())
            return env->NewStringUTF("");
    }
    return env->NewStringUTF(g_game.onTouchDown(x, y).c_str());
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnTouchUp(
        JNIEnv* env, jobject,
        jfloat x, jfloat y)
{
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (mgr.isInitialized()) {
        mgr.onTouchUp(x, y);
        if (g_game.hasImGuiOverlay())
            return env->NewStringUTF("");
    }
    return env->NewStringUTF(g_game.onTouchUp(x, y).c_str());
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnTouch(
        JNIEnv* env, jobject,
        jfloat x, jfloat y)
{
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (mgr.isInitialized() && g_game.hasImGuiOverlay())
        return env->NewStringUTF("");
    return env->NewStringUTF(g_game.onTouch(x, y).c_str());
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnTouchMoved(
        JNIEnv*, jobject,
        jfloat x, jfloat y)
{
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (mgr.isInitialized()) mgr.onTouchMove(x, y);
    if (!g_game.hasImGuiOverlay()) g_game.onTouchMoved(x, y);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnScroll(
        JNIEnv*, jobject,
        jfloat dy)
{
    InputManager::getInstance().dispatchScroll(dy);
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeGetRenderCommands(
        JNIEnv* env, jobject)
{
    g_game.update();
    return env->NewStringUTF(g_game.getRenderCommandsJson().c_str());
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeSetCurrency(
        JNIEnv*, jobject,
        jint slot, jint amount)
{
    g_game.setCurrency(slot, amount);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeSetAppInfo(
        JNIEnv* env, jclass, jstring gameName, jstring versionName)
{
    const char* game = gameName ? env->GetStringUTFChars(gameName, nullptr) : nullptr;
    const char* version = versionName ? env->GetStringUTFChars(versionName, nullptr) : nullptr;
    g_game.setAppInfo(game ? game : "Trivia Pro", version ? version : "");
    if (game) env->ReleaseStringUTFChars(gameName, game);
    if (version) env->ReleaseStringUTFChars(versionName, version);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnAchievementsLoaded(
        JNIEnv* env, jclass,
        jstring unlockedMask, jstring claimedMask,
        jlong lifetimePoints, jboolean success)
{
    const char* unlocked = unlockedMask ? env->GetStringUTFChars(unlockedMask, nullptr) : nullptr;
    const char* claimed = claimedMask ? env->GetStringUTFChars(claimedMask, nullptr) : nullptr;
    g_game.setAchievementsData(unlocked ? unlocked : "", claimed ? claimed : "",
                               static_cast<long long>(lifetimePoints), success == JNI_TRUE);
    if (unlocked) env->ReleaseStringUTFChars(unlockedMask, unlocked);
    if (claimed) env->ReleaseStringUTFChars(claimedMask, claimed);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnAchievementClaimResult(
        JNIEnv*, jclass, jint index, jboolean success, jboolean newlyGranted)
{
    g_game.onAchievementClaimResult(index, success == JNI_TRUE,
                                    newlyGranted == JNI_TRUE);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeOnAchievementUnlocked(
        JNIEnv*, jclass, jint index)
{
    g_game.onAchievementUnlocked(index);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeQuizSyncProgress(
        JNIEnv*, jclass, jfloat progress)
{
    g_game.setQuizSyncProgress(static_cast<float>(progress));
}

extern "C"
JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeQuizSyncFinished(
        JNIEnv*, jclass, jboolean success)
{
    g_game.setQuizSyncFinished(success == JNI_TRUE);
}
