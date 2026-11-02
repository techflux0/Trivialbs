//
// Google Play Billing JNI bridge.
//
#include <jni.h>
#include <string>
#include <mutex>
#include <atomic>
#include <unordered_map>
#include <android/log.h>
#include "billing.h"
#include "engine/core/CurrencyFx.h"

#define LOG_TAG "BillingJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;

static jobject gBillingManager = nullptr;
static std::mutex gMutex;
static std::unordered_map<std::string, std::string> gPrices;
static std::atomic<bool> gStarterOwned{false};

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

void Billing_purchase(const std::string& productId) {
    if (!gBillingManager) { LOGE("purchase before BillingManager registered"); return; }
    bool att = false;
    JNIEnv* env = acquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gBillingManager);
    jmethodID m = env->GetMethodID(cls, "launchPurchase", "(Ljava/lang/String;)V");
    if (m) {
        jstring jid = env->NewStringUTF(productId.c_str());
        env->CallVoidMethod(gBillingManager, m, jid);
        env->DeleteLocalRef(jid);
    }
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

std::string Billing_getPrice(const std::string& productId) {
    std::lock_guard<std::mutex> lock(gMutex);
    auto it = gPrices.find(productId);
    return it == gPrices.end() ? std::string() : it->second;
}

bool Billing_isStarterOwned() {
    return gStarterOwned.load(std::memory_order_acquire);
}

extern "C" {

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_BillingManager_nativeOnBillingPrice(
        JNIEnv* env, jclass, jstring productId, jstring price) {
    const char* pid = env->GetStringUTFChars(productId, nullptr);
    const char* pr  = env->GetStringUTFChars(price, nullptr);
    {
        std::lock_guard<std::mutex> lock(gMutex);
        if (pid && pr) gPrices[pid] = pr;
    }
    if (pid) env->ReleaseStringUTFChars(productId, pid);
    if (pr)  env->ReleaseStringUTFChars(price, pr);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_BillingManager_nativeOnStarterOwned(
        JNIEnv*, jclass, jboolean owned) {
    gStarterOwned.store(owned == JNI_TRUE, std::memory_order_release);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_BillingManager_nativeOnPurchaseRewardFx(
        JNIEnv*, jclass, jint coins, jint gems) {
    // Thread-safe: just queues; the render thread spawns the particles.
    if (coins > 0) CurrencyFx::getInstance().requestBurst(0, 22);
    if (gems  > 0) CurrencyFx::getInstance().requestBurst(1, 16);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterBillingManager(
        JNIEnv* env, jobject, jobject mgr) {
    if (gBillingManager) env->DeleteGlobalRef(gBillingManager);
    gBillingManager = env->NewGlobalRef(mgr);
    LOGD("BillingManager registered");
}

}
