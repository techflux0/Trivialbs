#pragma once

#include "engine/input/IScrollable.h"
#include <functional>
#include <string>
#include <vector>
#include "engine/core/Types.h"
#include "engine/imgui/imgui.h"

class RewardPopup : public IScrollable {
public:
    bool isVisible  = false;
    bool claimed    = false;

    std::function<void()> onClose;
    std::function<void(int day, float tapX, float tapY)> onClaimed;
    std::function<void(float tapX, float tapY)> onClaimAll;

    // Reward config (set before calling show())
    int    rewardCoins   = 100;
    int    rewardGems    = 0;
    int    streakDay     = 1;     // day 1–7 of daily streak
    int    eligibleThrough = 0;
    int    claimedMask = 0;
    long long secondsUntilNext = 0;

    void init(float W, float H);
    void show();
    void hide();
    void update(float dt);
    void onScroll(float dy) override {}   // RewardPopup has no scrollable content
    std::string onTouch(float tx, float ty);
    std::vector<RenderCommand> getRenderCommands() const;
    std::string renderImGui();

private:
    float _W=0,_H=0;
    float _pX=0,_pY=0,_pW=0,_pH=0;
    float _animProgress=0, _bgAlpha=0;
    float _chestAnim=0;
    float _claimedAnim=0;
    ImTextureID _closeTex = 0;
    ImTextureID _chestTex = 0;
    bool _texturesLoaded = false;
    Rect  _claimBtn;

    // ── ImGui drag-scroll state (mirrors ImGuiShopPopup) ───────────────────
    float _scrollY          = 0.f;
    float _dragStartY       = 0.f;
    float _dragStartScrollY = 0.f;
    bool  _isDragging       = false;

    // ── ImGui fonts (mirrors ImGuiShopPopup sizing) ─────────────────────────
    ImFont* _titleFont = nullptr; // "REWARDS"
    ImFont* _descFont  = nullptr; // "DAY 1", "+100 COINS"
    ImFont* _btnFont   = nullptr; // "CLAIM", "CLAIM ALL", timer text

    float closeSz() const { return _pH*0.07f; }
    float closeX()  const { return _pX+_pW-closeSz()-_pW*0.025f; }
    float closeY()  const { return _pY+_pH*0.015f; }
};
