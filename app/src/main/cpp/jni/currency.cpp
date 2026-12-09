//
// Created by Flux on 10/06/2026.
//

#include <jni.h>
#include <string>
#include <sstream>
#include <mutex>
#include <unordered_set>
#include <android/log.h>
#include "data/profile.h"
#include "engine/core/CurrencyFx.h"
#include "engine/core/Engagement.h"

#define LOG_TAG "CurrencyJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;

static jobject gCurrencyManager = nullptr;
static int gDailyEligibleThrough = 0;
static int gDailyClaimedMask = 0;
static long long gDailySecondsUntilNext = 0;
// Written by Kotlin threads (JNI callbacks), read by the render thread: guard it.
static std::mutex gUnlockMutex;
static std::unordered_set<std::string> gUnlockedCategories = {"technology"};
// Outcome of the most recent unlock request (see Currency_unlockStatus).
static std::string gUnlockRequestId;
static int gUnlockRequestState = 0;   // 0 = none/pending, 1 = succeeded, 2 = failed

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

static void callKotlinStrings(const char* method, const char* sig, const std::string& a,
                              const std::string& b, int coins, int gems, bool withReward) {
    if (!gCurrencyManager) return;
    bool att = false;
    JNIEnv* env = acquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gCurrencyManager);
    jmethodID m = env->GetMethodID(cls, method, sig);
    if (m) {
        jstring ja = env->NewStringUTF(a.c_str());
        if (withReward) {
            jstring jb = env->NewStringUTF(b.c_str());
            env->CallVoidMethod(gCurrencyManager, m, ja, (jint)coins, (jint)gems, jb);
            env->DeleteLocalRef(jb);
        } else {
            env->CallVoidMethod(gCurrencyManager, m, ja);
        }
        env->DeleteLocalRef(ja);
    }
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

void Engagement_saveToCloud(const std::string& blob) {
    callKotlinStrings("saveEngagement", "(Ljava/lang/String;)V", blob, "", 0, 0, false);
}

void Engagement_claimToCloud(const std::string& key, int coins, int gems, const std::string& blob) {
    callKotlinStrings("claimEngagementReward", "(Ljava/lang/String;IILjava/lang/String;)V",
                      key, blob, coins, gems, true);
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
    Engagement::get().onMatchFinished(won, correct, total);   // goals / chest / streak
    callKotlinProgress(correct, total, won, matchScore);
}

bool Currency_isCategoryUnlocked(const std::string& categoryId) {
    if (categoryId == "technology") return true;
    std::lock_guard<std::mutex> lock(gUnlockMutex);
    return gUnlockedCategories.find(categoryId) != gUnlockedCategories.end();
}

void Currency_unlockCategory(const std::string& categoryId, int coins, int gems) {
    if (categoryId.empty()) return;
    {
        std::lock_guard<std::mutex> lock(gUnlockMutex);
        gUnlockRequestId = categoryId;
        gUnlockRequestState = 0;      // pending until Kotlin reports back
    }
    callKotlinUnlockCategory(categoryId, coins, gems);
}

int Currency_unlockStatus(const std::string& categoryId) {
    std::lock_guard<std::mutex> lock(gUnlockMutex);
    if (gUnlockRequestId != categoryId) return 0;
    return gUnlockRequestState;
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
    std::lock_guard<std::mutex> lock(gUnlockMutex);
    gUnlockedCategories = std::move(next);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnEngagementLoaded(
        JNIEnv* env, jclass, jstring blob, jboolean authoritative) {
    const char* chars = blob ? env->GetStringUTFChars(blob, nullptr) : nullptr;
    const std::string text = chars ? chars : "";
    if (chars) env->ReleaseStringUTFChars(blob, chars);
    Engagement::get().onCloudLoaded(text, authoritative == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnCategoryUnlockResult(
        JNIEnv* env, jclass, jstring categoryId, jboolean success, jstring reason) {
    const char* id = categoryId ? env->GetStringUTFChars(categoryId, nullptr) : nullptr;
    const char* why = reason ? env->GetStringUTFChars(reason, nullptr) : nullptr;
    {
        std::lock_guard<std::mutex> lock(gUnlockMutex);
        if (id && gUnlockRequestId == id) gUnlockRequestState = success ? 1 : 2;
    }
    LOGD("Category unlock result id=%s success=%d reason=%s",
         id ? id : "", (int)success, why ? why : "");
    if (id) env->ReleaseStringUTFChars(categoryId, id);
    if (why) env->ReleaseStringUTFChars(reason, why);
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
Java_com_linbytestudios_trivia_firebase_CurrencyManager_nativeOnXpAwarded(
        JNIEnv*, jclass, jint xpAdded, jint levelsGained, jint level,
        jint currentXp, jint xpToNextLevel) {
    CurrencyFx::getInstance().requestXpAward(
            (int)xpAdded, (int)levelsGained, (int)level,
            (int)currentXp, (int)xpToNextLevel);
}


JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterCurrencyManager(
        JNIEnv* env, jobject, jobject mgr) {
    if (gCurrencyManager) env->DeleteGlobalRef(gCurrencyManager);
    gCurrencyManager = env->NewGlobalRef(mgr);
    LOGD("CurrencyManager registered");
}

}
