#pragma once
// PHASE 5 - LeaderboardScene updated to use real data from LeaderboardManager.
// The local LeaderboardEntry struct is kept for render-layer use (display only).
// Data is pulled from LeaderboardManager on show() and on explicit refresh.

#include "engine/core/Types.h"
#include "engine/core/Button.h"
#include "engine/input/IScrollable.h"
#include <vector>
#include <string>
#include <functional>

struct LeaderboardEntry {
    int         rank;
    std::string uid;      // Firebase UID – the identity we match "you" against
    std::string name;
    int         score;
    int         level;
    int         wins;
    int         losses;
    std::string avatar;   // Firebase photo URL; falls back to the bundled avatar if empty
};

class LeaderboardScene : public IScrollable {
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

    std::function<void()>    onBack;
    std::function<void()>    onRefresh;  // triggers Kotlin LeaderboardRepository.fetchLeaderboard()

    // PHASE 5: replaces loadDummyData(); pulls from LeaderboardManager
    void refreshFromManager();

    bool isVisible = false;

private:
    float _W = 0, _H = 0;
    float _animProgress = 0;
    float _bgAlpha      = 0;
    float _scrollOffset = 0;
    float _maxScroll    = 0;

    Button backButton;

    std::vector<LeaderboardEntry> entries;
    bool _hasRealData = false;   // false while only the "Loading…" placeholder is shown

    float backButtonSize() const;
    float backX()          const;
    float backY()          const;
    float contentY()       const;
    float contentH()       const;
    float rowHeight()      const;

    void addLabelLB(std::vector<RenderCommand>& cmds, const std::string& text,
                    float x, float y, float w, float h, unsigned int color,
                    int size, bool bold, char align) const;
};
