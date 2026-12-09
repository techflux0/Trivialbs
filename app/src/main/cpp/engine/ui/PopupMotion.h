#pragma once
//
// PopupMotion - shared timing/easing for every popup so they all feel the same.
//
// The look is the classic Unity "pop" dialog:
//   * open : scale 0.80 -> ~1.04 -> 1.00 (ease-out-back overshoot) while fading in
//   * close: scale 1.00 -> 0.90 with a quick ease-in fade (no overshoot)
//   * dimmed backdrop fades with the panel
//   * buttons squash a little while pressed and spring back on release
//
// Popups keep a linear `progress` in [0,1] (0 = hidden, 1 = fully open) and call
// these functions to turn it into scale / alpha / slide. IMPORTANT: advance that
// progress from the GL render thread (ImGui io.DeltaTime), not from the Canvas
// thread, otherwise the motion steps at the Canvas loop's frame rate.
//
#include <algorithm>
#include <cmath>

namespace PopupMotion {

constexpr float kOpenSpeed  = 4.6f;   // progress/second  (~0.22 s)
constexpr float kCloseSpeed = 8.0f;   // progress/second  (~0.12 s)

inline float clamp01(float value) {
    return std::max(0.f, std::min(value, 1.f));
}

inline float easeOutCubic(float progress) {
    const float t = 1.f - clamp01(progress);
    return 1.f - t * t * t;
}

inline float easeInCubic(float progress) {
    const float t = clamp01(progress);
    return t * t * t;
}

// Ease-out-back: overshoots 1.0 by roughly (c1 = overshoot strength).
inline float easeOutBack(float progress, float overshoot = 1.7f) {
    const float t = clamp01(progress) - 1.f;
    return 1.f + (overshoot + 1.f) * t * t * t + overshoot * t * t;
}

// Panel scale. Opening overshoots slightly; closing shrinks without overshoot.
inline float scale(float progress, bool closing = false) {
    const float p = clamp01(progress);
    if (closing) return 0.90f + 0.10f * easeOutCubic(p);
    return 0.80f + 0.20f * easeOutBack(p);
}

// Panel opacity: reaches full a bit before the motion finishes.
inline float alpha(float progress, bool closing = false) {
    const float p = clamp01(progress);
    return closing ? easeOutCubic(p) : clamp01(p * 1.8f);
}

inline float slideY(float progress, float distance) {
    return (1.f - easeOutCubic(progress)) * distance;
}

inline float backdrop(float progress) {
    return 0.78f * easeOutCubic(progress);
}

// Frame-rate independent exponential smoothing (for button press / hover).
inline float approach(float current, float target, float dt, float rate = 18.f) {
    const float k = 1.f - std::exp(-rate * std::max(0.f, dt));
    return current + (target - current) * k;
}

} // namespace PopupMotion
