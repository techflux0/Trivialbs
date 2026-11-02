#pragma once
#include "engine/core/Types.h"
#include <string>
#include <vector>
#include <memory>

/**
 * LottieLoader - JSON-based animation loader using prebuilt rlottie library.
 *
 * IMPORTANT: This loader ONLY accepts JSON strings as input.
 * NO file paths. NO asset file loading for Lottie.
 *
 * Usage:
 *   static const std::string LOADING_ANIM = R"JSON(
 *   { ... lottie json pasted here ... }
 *   )JSON";
 *
 *   LottieLoader::getInstance().loadFromString(LOADING_ANIM);
 */
class LottieLoader {
public:
    static LottieLoader& getInstance();

    /**
     * Load animation from JSON string only.
     * @param jsonContent - Raw JSON string containing Lottie animation data
     *                      (NO file paths, NO asset loading)
     */
    void loadFromString(const std::string& jsonContent);

    void update(float dt);
    void reset();
    void play();
    void stop();

    bool isPlaying() const { return _isPlaying; }
    void setLooping(bool loop) { _loop = loop; }

    // Returns render commands for procedural animation fallback
    std::vector<RenderCommand> getRenderCommands(float x, float y, float w, float h);

private:
    LottieLoader();
    ~LottieLoader();

    std::string _jsonContent;
    float _currentTime = 0.f;
    float _progress = 0.f;
    bool _isPlaying = false;
    bool _loop = true;
    float _duration = 2.4f;  // Default duration in seconds
};
