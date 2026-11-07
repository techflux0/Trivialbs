#pragma once

#include "engine/core/Types.h"
#include "engine/input/IScrollable.h"
#include <array>
#include <atomic>
#include <functional>
#include <mutex>
#include <utility>
#include <string>
#include <vector>

class AchievementsScene : public IScrollable {
public:
    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);
    void onScroll(float dy) override;
    std::string onTouch(float x, float y);
    std::string onTouchDown(float x, float y);
    std::string onTouchUp(float x, float y);
    std::vector<RenderCommand> getRenderCommands() const;

    std::function<void()> onBack;
    std::function<void(int, long long)> onAchievementSelected;

    // JNI callbacks enqueue data so the render/input thread applies it safely.
    void setData(const std::string& unlockedMask,
                 const std::string& claimedMask,
                 long long lifetimePoints,
                 bool success);
    void onClaimResult(int index, bool success, bool newlyGranted);

    bool isVisible() const { return _visible; }
    static std::string achievementName(int index);

private:
    struct ClaimResult { int index; bool success; bool newlyGranted; };

    float _W = 0.f;
    float _H = 0.f;
    float _animProgress = 0.f;
    float _bgAlpha = 0.f;
    mutable float _scrollOffset = 0.f;
    mutable float _maxScroll = 0.f;
    float _errorTimer = 0.f;
    bool _visible = false;
    bool _loading = true;
    bool _loadFailed = false;
    std::string _unlockedMask = std::string(100, '0');
    std::string _claimedMask = std::string(100, '0');
    std::array<bool, 100> _claimInFlight{};
    std::array<std::pair<float, float>, 100> _claimOrigins{};
    mutable std::array<Rect, 100> _claimBounds{};
    mutable std::array<Rect, 100> _rowBounds{};
    std::atomic<long long> _lifetimePoints{0};

    std::mutex _callbackMutex;
    bool _hasQueuedData = false;
    std::string _queuedUnlocked;
    std::string _queuedClaimed;
    long long _queuedLifetimePoints = 0;
    bool _queuedLoadSuccess = false;
    std::vector<ClaimResult> _queuedClaimResults;

    void applyCallbackResults();
    long long lifetimePoints() const {
        return _lifetimePoints.load(std::memory_order_relaxed);
    }
    void addText(std::vector<RenderCommand>& cmds, const std::string& text,
                 float x, float y, float w, float h, unsigned int color,
                 int size, bool bold, char align = 'L') const;
};
