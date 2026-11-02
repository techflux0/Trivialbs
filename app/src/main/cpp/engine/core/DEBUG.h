//
// Created by Flux on 25/05/2026.
//
#pragma once
#include <android/log.h>
#include <string>

#define LOG_TAG "TriviaDebug"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// Helper to print vector size
#define LOG_VECTOR_SIZE(name, vec) LOGD("%s size: %zu bytes", name, (vec).size())