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
