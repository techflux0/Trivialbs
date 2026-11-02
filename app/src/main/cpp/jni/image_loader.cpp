#include "jni/image_loader.h"
#include <jni.h>
#include <android/log.h>

#define LOG_TAG "ImageLoader"
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

extern JavaVM* g_jvm;

namespace ImageLoader {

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

    jclass cls = env->FindClass("com/linbytestudios/trivia/RemoteImageLoader");
    if (!cls) {
        LOGW("RemoteImageLoader class not found");
        if (attached) g_jvm->DetachCurrentThread();
        return result;
    }

    jmethodID mid = env->GetStaticMethodID(cls, "loadBytes", "(Ljava/lang/String;)[B");
    if (!mid) {
        env->DeleteLocalRef(cls);
        if (attached) g_jvm->DetachCurrentThread();
        return result;
    }

    jstring jurl = env->NewStringUTF(url.c_str());
    auto* arr = reinterpret_cast<jbyteArray>(env->CallStaticObjectMethod(cls, mid, jurl));
    env->DeleteLocalRef(jurl);
    env->DeleteLocalRef(cls);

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
