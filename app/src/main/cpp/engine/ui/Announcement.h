#pragma once

#include "engine/input/IScrollable.h"
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include "engine/core/Types.h"
#include "engine/imgui/imgui.h"

struct Announcement {
    std::string title;
    std::string iconName;
    uint32_t accentColor;
    std::string packageId;
};

class AnnouncementPopup : public IScrollable {
public:
    bool isVisible = false;
    std::function<void()> onClose;
    std::function<void(int)> onGameSelected;

    void init(float W, float H);
    void show();
    void hide();
    void update(float dt);
    void onScroll(float dy) override;
    std::string onTouch(float tx, float ty);
    std::vector<RenderCommand> getRenderCommands() const;
    std::string renderImGui();

private:
    float _W=0, _H=0;
    float _pX=0, _pY=0, _pW=0, _pH=0;
    float _animProgress=0, _bgAlpha=0;
    float _scrollOffset=0, _maxScroll=0;
    float _currentScale = 0.9f;
    bool _isClosing = false;

    // Drag-to-scroll state (mirrors ImGuiShopPopup)
    float _scrollY          = 0.f;
    float _dragStartY       = 0.f;
    float _dragStartScrollY = 0.f;
    bool  _isDragging       = false;

    bool _texturesLoaded = false;
    ImTextureID _closeTex = 0;
    std::unordered_map<std::string, ImTextureID> _textures;

    ImFont* _titleFont = nullptr; // Font for "ANNOUNCEMENTS"
    ImFont* _descFont  = nullptr; // Font for item titles e.g. "Trivia Master"
    ImFont* _btnFont   = nullptr; // Font for "DOWNLOAD"

    std::vector<Announcement> announcements;

    float closeSz() const;
    float closeX() const;
    float closeY() const;
    float contentY() const;
    float contentH() const;
    float iconSize() const;
    float iconSpacing() const;
    void ensureTextures();
};
