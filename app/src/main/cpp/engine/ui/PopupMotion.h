#pragma once

#include <algorithm>

namespace PopupMotion {
inline float clamp01(float value) {
    return std::max(0.f, std::min(value, 1.f));
}

inline float easeOutCubic(float progress) {
    const float t = 1.f - clamp01(progress);
    return 1.f - t * t * t;
}

// A restrained ease-out-back gives the popup a soft Unity-style overshoot.
inline float scale(float progress) {
    const float t = clamp01(progress) - 1.f;
    const float eased = 1.f + 2.2f * t * t * t + 1.2f * t * t;
    return 0.94f + 0.06f * eased;
}

inline float slideY(float progress, float distance) {
    return (1.f - easeOutCubic(progress)) * distance;
}

inline float backdrop(float progress) {
    return 0.78f * easeOutCubic(progress);
}
}
