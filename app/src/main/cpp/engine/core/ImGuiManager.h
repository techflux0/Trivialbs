//
// Created by Flux on 07/06/2026.
//
#pragma once
#include "../imgui/imgui.h"
#include <string>
#include <unordered_map>

class ImGuiManager {
public:
    static ImGuiManager& getInstance();
    ImFont* loadFont(const std::string& assetPath, float sizePixels);

    void init(float screenW, float screenH);
    void shutdown();

    void newFrame(float dt);
    void render();

    bool isInitialized() const { return _initialized; }

    ImTextureID loadTexture(const std::string& assetPath);
    void        freeTexture(const std::string& assetPath);

    void onTouchDown(float x, float y);
    void onTouchUp  (float x, float y);
    void onTouchMove(float x, float y);

private:
    ImGuiManager()  = default;
    ~ImGuiManager() = default;
    ImGuiManager(const ImGuiManager&)            = delete;
    ImGuiManager& operator=(const ImGuiManager&) = delete;

    bool  _initialized = false;
    float _W           = 0.f;
    float _H           = 0.f;

    std::unordered_map<std::string, ImTextureID> _textureCache;
};
