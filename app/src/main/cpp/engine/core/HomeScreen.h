#pragma once
#include "Button.h"
#include "CurrencyBar.h"
#include "engine/ui/Profile.h"
#include "engine/ui/SettingsPopUp.h"
#include "engine/ui/Announcement.h"
#include "engine/ui/Reward.h"
#include "engine/ui/StarterPack.h"
#include "engine/ui/GoalsPopup.h"
#include "engine/scenes/LeaderBoard.h"
#include "engine/scenes/Credits.h"
#include "Shop.h"
#include <functional>
#include <string>
#include <vector>

struct Topic {
    std::string id;
    std::string name;
    std::string iconName;
    std::string description;
};

class HomeScreen {
public:
    std::string backgroundImage = "images/ic_back.jpg";

    CurrencyBar       currencyBar;
    ImGuiShopPopup    shopPopup;
    ImGuiProfilePopup   profilePopup;
    SettingsPopup     settingsPopup;
    AnnouncementPopup announcementPopup;
    RewardPopup       rewardPopup;
    StarterPackPopup  starterPackPopup;
    GoalsPopup        goalsPopup;
    LeaderboardScene  leaderboardScene;
    CreditsScene      creditsScene;

    std::vector<Topic> topics;
    int currentTopicIndex = 0;

    Button prevButton;
    Button nextButton;
    Button playOnlineButton;
    Button localPlayButton;
    Button playNowButton;
    Button leaderboardButton;
    Button statsButton;

    std::function<void(const std::string& topicId)> onTopicSelected;
    std::function<void(const std::string& scene)>   onNavigate;
    std::function<void()>                           onRewardClaimed;
    std::function<void(const ShopItem& item)>       onPurchaseItem;

    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);
    // Advance popup open/close animation. Call from the GL thread each frame.
    void updatePopups(float dt);

    std::string onTouch    (float tx, float ty);
    std::string onTouchDown(float tx, float ty);
    std::string onTouchUp  (float tx, float ty);
    void        onTouchMoved(float tx, float ty);

    std::vector<RenderCommand> getRenderCommands() const;

    std::string renderImGui();

    void         nextTopic();
    void         prevTopic();
    const Topic& getCurrentTopic() const;

private:
    float _W = 0, _H = 0;
    float _rewardAnim      = 0.f;
    float _playNowAnim     = 0.f;
    float _leaderboardAnim = 0.f;
    float _starterAnim     = 0.f;
    float _shopAnim        = 0.f;
    // Click sound queued when the carousel selection changes during a swipe.
    std::string _pendingSwipeSound;

    float _rewardX   = 0, _rewardY   = 0, _rewardW   = 0, _rewardH   = 0;
    float _shopIconX = 0, _shopIconY = 0, _shopIconW = 0, _shopIconH = 0;
    float _starterX  = 0, _starterY  = 0, _starterW  = 0, _starterH  = 0;
    float _goalsX    = 0, _goalsY    = 0, _goalsW    = 0, _goalsH    = 0;
    float _goalsAnim = 0.f;
    // Starter pack button is only shown to logged-in players who don't own it yet.
    bool  starterButtonVisible() const;
    bool  _categoryDragActive = false;
    bool  _categoryDragged = false;
    float _categoryLastX = 0.f;
    float _categoryLastY = 0.f;
    float _categoryDragOffset = 0.f;
    bool  _statsVisible = false;
    bool hasImGuiOverlay() const {
        return shopPopup.isVisible ||
               profilePopup.isVisible ||
               settingsPopup.isVisible ||
               announcementPopup.isVisible ||
               rewardPopup.isVisible ||
               starterPackPopup.isVisible ||
               goalsPopup.isVisible;
    }
    int _dailyRewardDay = 1;

    void setupTopics();
};
