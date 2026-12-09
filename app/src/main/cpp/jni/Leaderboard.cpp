//
// Created by Flux on 10/06/2026.
//

#include <jni.h>
#include <string>
#include <android/log.h>
#include "engine/scenes/LeaderBoardManager.h"
#include "engine/core/CurrencyFx.h"
#include "leaderboard.h"

#define LOG_TAG "LeaderboardJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;
static jobject gLeaderboardRepo = nullptr;

static JNIEnv* lbAcquireEnv(bool& attached) {
    if (!g_jvm) return nullptr;
    JNIEnv* env = nullptr;
    attached = false;
    if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
        else env = nullptr;
    }
    return env;
}

// Called from the leaderboard scene's refresh button.
void Leaderboard_requestRefresh() {
    if (!gLeaderboardRepo) { LOGE("refresh before repo registered"); return; }
    bool att = false;
    JNIEnv* env = lbAcquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gLeaderboardRepo);
    jmethodID m = env->GetMethodID(cls, "fetchLeaderboard", "()V");
    if (m) env->CallVoidMethod(gLeaderboardRepo, m);
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

extern "C" {

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterLeaderboardRepo(
        JNIEnv* env, jobject, jobject repo) {
    if (gLeaderboardRepo) env->DeleteGlobalRef(gLeaderboardRepo);
    gLeaderboardRepo = env->NewGlobalRef(repo);
    LOGD("LeaderboardRepository registered");
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_LeaderboardRepository_nativeClearLeaderboard(
        JNIEnv*, jclass) {
    LeaderboardManager::getInstance().clear();
    LOGD("Leaderboard cleared");
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_LeaderboardRepository_nativeAddLeaderboardEntry(
        JNIEnv* env, jclass,
        jint rank, jstring uid, jstring username,
        jint score, jint level, jint wins, jint losses, jint totalGames,
        jstring photoUrl) {

    const char* cUid   = env->GetStringUTFChars(uid,      nullptr);
    const char* cName  = env->GetStringUTFChars(username, nullptr);
    const char* cPhoto = photoUrl ? env->GetStringUTFChars(photoUrl, nullptr) : nullptr;
    if (!cUid || !cName) return;

    LeaderboardManager::getInstance().addEntry(
            (int)rank,
            std::string(cUid),
            std::string(cName),
            (int)score, (int)level,
            (int)wins, (int)losses, (int)totalGames,
            std::string(cPhoto ? cPhoto : ""));

    LOGD("Entry: rank=%d name=%s score=%d", (int)rank, cName, (int)score);
    env->ReleaseStringUTFChars(uid,      cUid);
    env->ReleaseStringUTFChars(username, cName);
    if (cPhoto) env->ReleaseStringUTFChars(photoUrl, cPhoto);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_LeaderboardRepository_nativeLeaderboardLoadComplete(
        JNIEnv*, jclass) {
    LeaderboardManager::getInstance().setLoaded(true);
    LOGD("Leaderboard load complete: %zu entries",
         LeaderboardManager::getInstance().getEntries().size());
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_LeaderboardRepository_nativeLeaderboardLoadFailed(
        JNIEnv* env, jclass, jstring error) {
    const char* cErr = env->GetStringUTFChars(error, nullptr);
    if (!cErr) return;
    LeaderboardManager::getInstance().setError(std::string(cErr));
    LOGE("Leaderboard load failed: %s", cErr);
    env->ReleaseStringUTFChars(error, cErr);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_LeaderboardRepository_nativeOnLeaderboardOvertake(
        JNIEnv*, jclass, jint placesPassed, jint newRank) {
    CurrencyFx::getInstance().requestLeaderboardOvertake((int)placesPassed, (int)newRank);
}

} // extern "C"
