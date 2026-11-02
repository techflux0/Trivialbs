#pragma once

#include "engine/core/Types.h"
#include "engine/core/Button.h"
#include "engine/input/IScrollable.h"
#include <functional>
#include <string>
#include <vector>

struct CreditMember {
    std::string name;
    std::string role;
    std::string avatarAsset;
};

struct CreditSection {
    std::string title;
    std::vector<CreditMember> members;
};

class CreditsScene : public IScrollable {
public:
    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);
    void onScroll(float dy) override;
    std::string onTouch(float x, float y);
    std::vector<RenderCommand> getRenderCommands() const;

    std::function<void()> onBack;
    bool isVisible = false;

private:
    float _W = 0, _H = 0;
    float _scrollOffset = 0.f;
    float _maxScroll = 0.f;
    float _contentHeight = 0.f;
    float _autoScrollSpeed = 0.f;
    bool  _userScrolling = false;
    float _scrollIdleTimer = 0.f;

    Button backButton;
    std::vector<CreditSection> _sections;

    void setupCredits();
    float rowHeight() const;
    float contentY() const;
    float contentH() const;
};
