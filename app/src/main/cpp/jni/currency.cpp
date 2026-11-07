//
// Created by Flux on 10/06/2026.
//

#include <jni.h>
#include <string>
#include <sstream>
#include <unordered_set>
#include <android/log.h>
#include "data/profile.h"

#define LOG_TAG "CurrencyJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;

static jobject gCurrencyManager = nullptr;
static int gDailyEligibleThrough = 0;
static int gDailyClaimedMask = 0;
static long long gDailySecondsUntilNext = 0;
static std::unordered_set<std::string> gUnlockedCategories = {"technology"};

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

static void callKotlinInt(const char* method, int amount) {
    if (!gCurrencyManager) return;
    bool att = false;
    JNIEnv* env = acquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gCurrencyManager);
    jmethodID m = env->GetMethodID(cls, method, "(I)V");
    if (m) env->CallVoidMethod(gCurrencyManager, m, (jint)amount);
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

static void callKotlinProgress(int correct, int total, bool won, int matchScore) {
    if (!gCurrencyManager) return;
    bool att = false;
    JNIEnv* env = acquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gCurrencyManager);
    jmethodID m = env->GetMethodID(cls, "awardQuizProgress", "(IIZI)V");
    if (m) env->CallVoidMethod(gCurrencyManager, m, (jint)correct, (jint)total,
                               won ? JNI_TRUE : JNI_FALSE, (jint)matchScore);
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

static void callKotlinUnlockCategory(const std::string& categoryId, int coins, int gems) {
    if (!gCurrencyManager) return;
    bool att = false;
    JNIEnv* env = acquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gCurrencyManager);
    jmethodID m = env->GetMethodID(cls, "unlockCategory", "(Ljava/lang/String;II)V");
    if (m) {
        jstring id = env->NewStringUTF(categoryId.c_str());
        env->CallVoidMethod(gCurrencyManager, m, id, (jint)coins, (jint)gems);
        env->DeleteLocalRef(id);
    }
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

static void callKotlinVoid(const char* method) {
    if (!gCurrencyManager) return;
    bool att = false;
    JNIEnv* env = acquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gCurrencyManager);
    jmethodID m = env->GetMethodID(cls, method, "()V");
    if (m) env->CallVoidMethod(gCurrencyManager, m);
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}


void Currency_spend(int slot, int amount) {
    // The balance changes only after the PGS cloud snapshot commits.
    const char* m = (slot == 0) ? "spendCoins" : "spendGems";
    callKotlinInt(m, amount);
}

void Currency_award(int slot, int amount) {
    // The balance changes only after the PGS cloud snapshot commits.
    const char* m = (slot == 0) ? "awardCoins" : "awardGems";
    callKotlinInt(m, amount);
}

void Currency_claimDailyReward(int day) {
    if (day < 1 || day > 7) return;
    callKotlinInt("claimDailyReward", day);
}

void Currency_claimAllDailyRewards() {
    callKotlinVoid("claimAllDailyRewards");
}

void Currency_getDailyRewardState(int& eligibleThrough, int& claimedMask, long long& secondsUntilNext) {
    eligibleThrough = gDailyEligibleThrough;
    claimedMask = gDailyClaimedMask;
    secondsUntilNext = gDailySecondsUntilNext;
}

void Currency_awardQuizProgress(int correct, int total, bool won, int matchScore) {
    callKotlinProgress(correct, total, won, matchScore);
}

bool Currency_isCategoryUnlocked(const std::string& categoryId) {
    return categoryId == "technology" || gUnlockedCategories.find(categoryId) != gUnlockedCategories.end();
}

void Currency_unlockCategory(const std::string& categoryId, int coins, int gems) {
    if (categoryId.empty()) return;
    callKotlinUnlockCategory(categoryId, coins, gems);
}


extern "C" {

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnCurrencyUpdated(
        JNIEnv*, jclass, jint slot, jint newBalance) {
    int diff;
    if (slot == 0) {
        diff = (int)newBalance - ProfileManager::getInstance().getCoins();
        ProfileManager::getInstance().addCoins(diff);
    } else {
        diff = (int)newBalance - ProfileManager::getInstance().getGems();
        ProfileManager::getInstance().addGems(diff);
    }
    LOGD("Currency confirmed slot=%d balance=%d", (int)slot, (int)newBalance);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnSpendFailed(
        JNIEnv* env, jclass, jint slot, jstring reason) {
    const char* r = env->GetStringUTFChars(reason, nullptr);
    LOGE("Spend failed slot=%d reason=%s", (int)slot, r ? r : "");
    if (r) env->ReleaseStringUTFChars(reason, r);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnDailyRewardsUpdated(
        JNIEnv*, jclass, jint eligibleThrough, jint claimedMask, jlong secondsUntilNext) {
    gDailyEligibleThrough = (int)eligibleThrough;
    gDailyClaimedMask = (int)claimedMask;
    gDailySecondsUntilNext = (long long)secondsUntilNext;
    LOGD("Daily rewards updated eligible=%d mask=%d next=%lld",
         gDailyEligibleThrough, gDailyClaimedMask, gDailySecondsUntilNext);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnCategoryUnlocksUpdated(
        JNIEnv* env, jclass, jstring categoryCsv) {
    const char* chars = env->GetStringUTFChars(categoryCsv, nullptr);
    std::unordered_set<std::string> next = {"technology"};
    if (chars) {
        std::stringstream ss(chars);
        std::string token;
        while (std::getline(ss, token, ',')) {
            if (!token.empty()) next.insert(token);
        }
        env->ReleaseStringUTFChars(categoryCsv, chars);
    }
    gUnlockedCategories = std::move(next);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnPlayerProgressUpdated(
        JNIEnv*, jclass, jint level, jint xp, jint xpToNextLevel,
        jint totalGames, jint wins, jint bestStreak, jint) {
    ProfileManager::getInstance().updateProgress(
            (int)level, (int)xp, (int)xpToNextLevel,
            (int)totalGames, (int)wins, (int)bestStreak);
}


JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterCurrencyManager(
        JNIEnv* env, jobject, jobject mgr) {
    if (gCurrencyManager) env->DeleteGlobalRef(gCurrencyManager);
    gCurrencyManager = env->NewGlobalRef(mgr);
    LOGD("CurrencyManager registered");
}

}
