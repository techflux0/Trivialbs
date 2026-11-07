#include "jni/image_loader.h"
#include <jni.h>
#include <android/log.h>
#include <mutex>

#define LOG_TAG "ImageLoader"
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;
static std::mutex gRemoteLoaderMutex;
static jclass gRemoteLoaderClass = nullptr;
static jmethodID gRemoteLoadBytes = nullptr;

namespace ImageLoader {

void prepare() {
    if (!g_jvm) return;
    JNIEnv* env = nullptr;
    if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK || !env) return;
    std::lock_guard<std::mutex> lock(gRemoteLoaderMutex);
    if (gRemoteLoaderClass && gRemoteLoadBytes) return;
    jclass localClass = env->FindClass("com/linbytestudios/trivia/RemoteImageLoader");
    if (!localClass) return;
    gRemoteLoaderClass = static_cast<jclass>(env->NewGlobalRef(localClass));
    env->DeleteLocalRef(localClass);
    if (gRemoteLoaderClass) {
        gRemoteLoadBytes = env->GetStaticMethodID(
                gRemoteLoaderClass, "loadBytes", "(Ljava/lang/String;)[B");
    }
}

std::vector<unsigned char> fetchUrl(const std::string& url) {
    std::vector<unsigned char> result;
    if (url.empty() || !g_jvm) return result;

    JNIEnv* env = nullptr;
    bool attached = false;
    const jint status = g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if (g_jvm->AttachCurrentThread(&env, nullptr) != 0) return result;
        attached = true;
    } else if (status != JNI_OK || !env) {
        return result;
    }

    prepare();
    jmethodID mid = gRemoteLoadBytes;
    if (!gRemoteLoaderClass || !mid) {
        LOGW("RemoteImageLoader class or loadBytes method unavailable");
        if (attached) g_jvm->DetachCurrentThread();
        return result;
    }

    jstring jurl = env->NewStringUTF(url.c_str());
    auto* arr = reinterpret_cast<jbyteArray>(env->CallStaticObjectMethod(gRemoteLoaderClass, mid, jurl));
    env->DeleteLocalRef(jurl);

    if (arr) {
        const jsize len = env->GetArrayLength(arr);
        result.resize(static_cast<size_t>(len));
        env->GetByteArrayRegion(arr, 0, len, reinterpret_cast<jbyte*>(result.data()));
        env->DeleteLocalRef(arr);
    }

    if (attached) g_jvm->DetachCurrentThread();
    return result;
}

} // namespace ImageLoader
