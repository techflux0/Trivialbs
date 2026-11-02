//
// Created by Flux on 10/06/2026.
//

#include <jni.h>
#include <string>
#include <android/log.h>
#include "engine/core/QuizManager.h"
#include "quiz.h"

#define LOG_TAG "QuizJNI"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;
static jobject gQuizRepo = nullptr;

static JNIEnv* quizAcquireEnv(bool& attached) {
    if (!g_jvm) return nullptr;
    JNIEnv* env = nullptr;
    attached = false;
    if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
        else env = nullptr;
    }
    return env;
}

// Called from the quiz scenes at the start of each match.
void Quiz_requestFreshFetch() {
    if (!gQuizRepo) { LOGE("fresh fetch before quiz repo registered"); return; }
    bool att = false;
    JNIEnv* env = quizAcquireEnv(att);
    if (!env) return;
    jclass cls = env->GetObjectClass(gQuizRepo);
    jmethodID m = env->GetMethodID(cls, "requestFreshQuiz", "()V");
    if (m) env->CallVoidMethod(gQuizRepo, m);
    env->DeleteLocalRef(cls);
    if (att) g_jvm->DetachCurrentThread();
}

extern "C" {

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_MainActivity_nativeRegisterQuizRepo(
        JNIEnv* env, jobject, jobject repo) {
    if (gQuizRepo) env->DeleteGlobalRef(gQuizRepo);
    gQuizRepo = env->NewGlobalRef(repo);
    LOGD("QuizRepository registered");
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeClearQuizData(
        JNIEnv*, jclass) {
    QuizManager::getInstance().clear();
    LOGD("Quiz data cleared");
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeAddQuestion(
        JNIEnv* env, jclass,
        jstring categoryId, jstring questionId,
        jstring text,
        jstring option0, jstring option1, jstring option2, jstring option3,
        jint correctIndex,
        jstring explanation, jstring hint) {

    auto getStr = [&](jstring s) -> std::string {
        if (!s) return "";
        const char* c = env->GetStringUTFChars(s, nullptr);
        std::string r = c ? std::string(c) : "";
        if (c) env->ReleaseStringUTFChars(s, c);
        return r;
    };

    QuizManager::getInstance().addQuestion(
            getStr(categoryId), getStr(questionId),
            getStr(text),
            getStr(option0), getStr(option1),
            getStr(option2), getStr(option3),
            static_cast<int>(correctIndex),
            getStr(explanation), getStr(hint));
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeQuizLoadComplete(
        JNIEnv*, jclass, jint totalCategories, jint totalQuestions) {
    QuizManager::getInstance().setLoaded(true);
    LOGD("Quiz load complete: %d categories, %d questions",
         (int)totalCategories, (int)totalQuestions);
}

JNIEXPORT void JNICALL
Java_com_linbytestudios_trivia_firebase_QuizRepository_nativeQuizLoadFailed(
        JNIEnv* env, jclass, jstring error) {
    const char* c = env->GetStringUTFChars(error, nullptr);
    if (c) {
        QuizManager::getInstance().setError(std::string(c));
        LOGE("Quiz load failed: %s", c);
        env->ReleaseStringUTFChars(error, c);
    }
}

} // extern "C"
