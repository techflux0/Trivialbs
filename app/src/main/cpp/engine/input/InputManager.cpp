#include "engine/input/InputManager.h"
#include <android/log.h>

#define LOG_TAG "InputManager"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN,  LOG_TAG, __VA_ARGS__)

// ─────────────────────────────────────────────────────────────────────────────
InputManager& InputManager::getInstance() {
    // Meyer's singleton — constructed once, destroyed at program exit.
    static InputManager instance;
    return instance;
}

// ─────────────────────────────────────────────────────────────────────────────
void InputManager::setScrollTarget(IScrollable* target) {
    if (target == nullptr) {
        LOGW("setScrollTarget called with nullptr — use clearScrollTarget() instead");
        _scrollTarget = nullptr;
        return;
    }
    _scrollTarget = target;
    LOGI("Scroll target registered: %p", (void*)target);
}

// ─────────────────────────────────────────────────────────────────────────────
void InputManager::clearScrollTarget() {
    if (_scrollTarget != nullptr) {
        LOGI("Scroll target cleared (was %p)", (void*)_scrollTarget);
        _scrollTarget = nullptr;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
void InputManager::dispatchScroll(float dy) {
    if (_scrollTarget == nullptr) {
        // No active scrollable — silently ignore (common when on home screen
        // without any registered scrollable component).
        return;
    }
    _scrollTarget->onScroll(dy);
}
