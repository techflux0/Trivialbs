#pragma once
// One-time Starter Pack offer popup. Styled to match the other ImGui popups
// (Shop / Profile / Reward). Shows everything the player gets and a Buy button
// that hands off to Google Play billing.
#include "engine/core/Types.h"
#include "engine/imgui/imgui.h"
#include <functional>
#include <string>

class StarterPackPopup {
public:
    bool isVisible = false;

    std::function<void()> onClose;
    std::function<void()> onBuy;     // launches the Play purchase

    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);

    // Returns an audio path / action token (same convention as the other popups).
    std::string renderImGui();

private:
    float _W = 0.f, _H = 0.f;
    float _animProgress = 0.f;
    float _bgAlpha = 0.f;
    float _currentScale = 0.9f;
    float _pulseAnim = 0.f;

    ImFont* _titleFont = nullptr;
    ImFont* _textFont  = nullptr;
    ImFont* _btnFont   = nullptr;

    bool        _texLoaded = false;
    ImTextureID _closeTex  = (ImTextureID)0;
    ImTextureID _gemTex    = (ImTextureID)0;
    ImTextureID _coinTex   = (ImTextureID)0;
    ImTextureID _hintTex   = (ImTextureID)0;
    ImTextureID _starterTex= (ImTextureID)0;

    void ensureFontsAndTextures();
};
