#include "LottieLoader.h"
#include <android/log.h>
#include <cmath>

#define LOG_TAG "LottieLoader"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

LottieLoader::LottieLoader() : _currentTime(0.f), _progress(0.f),
                               _isPlaying(false), _loop(true), _duration(2.4f) {}

LottieLoader::~LottieLoader() {}

LottieLoader& LottieLoader::getInstance() {
    static LottieLoader instance;
    return instance;
}

/**
 * loadFromString - Accepts JSON animation data as string.
 * NO file paths. NO asset loading. Pure JSON input only.
 */

void LottieLoader::update(float dt) {
    if (!_isPlaying) return;

    _currentTime += dt;

    if (_currentTime >= _duration) {
        if (_loop) {
            _currentTime = 0.f;
        } else {
            _currentTime = _duration;
            _isPlaying = false;
        }
    }

    _progress = _currentTime / _duration;
    LOGD("Progress: %.2f", _progress);
}

void LottieLoader::reset() {
    _currentTime = 0.f;
    _progress = 0.f;
}

void LottieLoader::play() {
    LOGD("LottieLoader::play()");
    _isPlaying = true;
    _currentTime = 0.f;
    _progress = 0.f;
}

void LottieLoader::stop() {
    _isPlaying = false;
}

/**
 * getRenderCommands - Samsung-style loading animation with rotating dots that expand and converge
 * Dots rotate in a circle while breathing in and out
 */
std::vector<RenderCommand> LottieLoader::getRenderCommands(float x, float y, float w, float h) {
    std::vector<RenderCommand> cmds;

    if (w <= 0 || h <= 0) return cmds;

    LOGD("getRenderCommands - progress: %.2f", _progress);

    float centerX = x + w * 0.5f;
    float centerY = y + h * 0.5f;

    float rotationAngle = _progress * 6.28318f * 1.5f; // 1.5 rotations per cycle

    float breathPhase = _progress * 6.28318f; // 2 * PI
    float expansion = (std::sin(breathPhase - 1.5708f) + 1.0f) * 0.5f; // 0->1 sine wave

    float maxRadius = std::min(w, h) * 0.42f;
    float currentRadius = maxRadius * expansion;

    float dotSizeMin = w * 0.09f;
    float dotSizeMax = w * 0.16f;
    float dotSize = dotSizeMax - (expansion * (dotSizeMax - dotSizeMin));

    unsigned int samsungColors[] = {
            0xFF3498FF,
            0xFF00D4FF,
            0xFF5C8AFF,
            0xFF2C6EEF
    };

    float baseAngles[] = {0.f, 1.5708f, 3.14159f, 4.71239f};

    for (int i = 0; i < 4; i++) {
        float dotAngle = baseAngles[i] + rotationAngle;
        float dotX = centerX + std::cos(dotAngle) * currentRadius;
        float dotY = centerY + std::sin(dotAngle) * currentRadius;

        float individualPhase = breathPhase + (i * 0.5f);
        float individualPulse = 0.7f + 0.3f * std::sin(individualPhase * 2.0f);

        float finalSize = dotSize * individualPulse;

        RenderCommand dot;
        dot.type = RenderCommand::RECT;
        dot.x = dotX - finalSize * 0.5f;
        dot.y = dotY - finalSize * 0.5f;
        dot.w = finalSize;
        dot.h = finalSize;
        dot.color = samsungColors[i % 4];
        dot.cornerRadius = (int)(finalSize * 0.5f);
        dot.shadow = true;
        cmds.push_back(dot);
    }

    float centerAlpha = (1.0f - expansion) * 0.7f;

    if (centerAlpha > 0.05f) {
        float centerGlowSize = w * 0.1f;
        RenderCommand centerGlow;
        centerGlow.type = RenderCommand::RECT;
        centerGlow.x = centerX - centerGlowSize * 0.5f;
        centerGlow.y = centerY - centerGlowSize * 0.5f;
        centerGlow.w = centerGlowSize;
        centerGlow.h = centerGlowSize;
        centerGlow.color = 0x55FFFFFF;
        centerGlow.cornerRadius = (int)(centerGlowSize * 0.5f);
        cmds.push_back(centerGlow);
    }

    float outerAlpha = (1.0f - expansion) * 0.25f;
    if (outerAlpha > 0.02f) {
        float outerSize = w * 0.5f;
        RenderCommand outerRing;
        outerRing.type = RenderCommand::RECT;
        outerRing.x = centerX - outerSize * 0.5f;
        outerRing.y = centerY - outerSize * 0.5f;
        outerRing.w = outerSize;
        outerRing.h = outerSize;

        unsigned int alpha = (unsigned int)(outerAlpha * 255);
        outerRing.color = (alpha << 24) | 0x88AAFF;
        outerRing.cornerRadius = (int)(outerSize * 0.5f);
        cmds.push_back(outerRing);
    }

    return cmds;
}