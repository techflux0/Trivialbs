#include <jni.h>
#include <string>
#include <android/log.h>
#include "data/profile.h"
#include "engine/network/PhotonManager.h"

#define LOG_TAG "AuthJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern "C" {

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_AuthJNI_onAuthSuccess(
        JNIEnv* env,
        jobject thiz,
        jstring userJson) {

    const char* jsonChars = env->GetStringUTFChars(userJson, nullptr);
    if (!jsonChars) return;
    std::string userData(jsonChars);
    env->ReleaseStringUTFChars(userJson, jsonChars);

    LOGD("Auth success received, updating ProfileManager");
    ProfileManager& profile = ProfileManager::getInstance();
    profile.updateFromJson(userData);
    if (profile.isLoggedIn()) {
        // PGS login can finish after the user enters Quick Play/Play Online.
        // Update Photon immediately so new and already joined clients get the
        // real display name and avatar rather than a Player N placeholder.
        PhotonManager::getInstance().setLocalPlayerName(profile.getPlayerName());
        PhotonManager::getInstance().setLocalPlayerAvatarUrl(profile.getPhotoUrl());
    } else {
        PhotonManager::getInstance().setLocalPlayerName("Guest");
        PhotonManager::getInstance().setLocalPlayerAvatarUrl("");
    }
    LOGD("ProfileManager updated: loggedIn=%d name=%s",
         ProfileManager::getInstance().isLoggedIn() ? 1 : 0,
         ProfileManager::getInstance().getPlayerName().c_str());
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_AuthJNI_onAuthFailure(
        JNIEnv* env,
        jobject thiz,
        jstring errorMessage) {

    const char* errorChars = env->GetStringUTFChars(errorMessage, nullptr);
    if (!errorChars) return;
    std::string error(errorChars);
    env->ReleaseStringUTFChars(errorMessage, errorChars);

    LOGE("Auth failure: %s", error.c_str());
}

}
