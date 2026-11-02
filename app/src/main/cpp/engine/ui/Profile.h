//
// Created by Flux on 08/06/2026.
//

#pragma once
#include "engine/core/Types.h"
#include "engine/imgui/imgui.h"
#include "data/profile.h"
#include <functional>
#include <string>

class ImGuiProfilePopup {
public:
    bool isVisible = false;
    std::function<void()> onClose;
    std::function<void()> onGoogleLogin;

    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);

    std::string renderImGui();

private:
    float _W = 0, _H = 0;
    float _animProgress = 0, _bgAlpha = 0, _currentScale = 0.9f;
    float _pulseAnim = 0;

    float _scrollY = 0.f;
    float _dragStartY = 0.f;
    float _dragStartScrollY = 0.f;
    bool  _isDragging = false;

    ImFont* _titleFont = nullptr;
    ImFont* _textFont  = nullptr;
    ImFont* _btnFont   = nullptr;

    void ensureFonts();
};