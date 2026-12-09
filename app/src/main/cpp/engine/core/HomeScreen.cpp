#include "HomeScreen.h"
#include "Engagement.h"
#include <cmath>
#include <algorithm>
#include "../utils/AssetManager.h"
#include "DEBUG.h"
#include "engine/utils/SettingManager.h"
#include "data/profile.h"
#include "jni/currency.h"
#include "jni/billing.h"
#include "engine/ui/LottieLoader.h"
#include "CurrencyFx.h"

static constexpr float kLeftZone  = 0.27f;
static constexpr float kRightZone = 0.06f;
static constexpr float kArcDepth  = 0.30f;

void HomeScreen::init(float W, float H) {
    _W = W; _H = H;
    if (W <= 0 || H <= 0) return;

    currencyBar.init(W, H);
    float barH = currencyBar.bounds.h;

    shopPopup.init(W, H);
    shopPopup.onClose = [this]() {};
    shopPopup.onPurchase = [this](const ShopItem& item) {
        if (onPurchaseItem) onPurchaseItem(item);
    };

    profilePopup.init(W, H);
    profilePopup.onClose = [this]() { profilePopup.hide(); };

    settingsPopup.init(W, H);
    settingsPopup.onClose = [this]() { settingsPopup.hide(); };
    settingsPopup.onCredits = [this]() {
        settingsPopup.hide();
        creditsScene.show();
    };

    settingsPopup.onMusicChanged         = [](bool v) { Settings_saveMusic(v);         };
    settingsPopup.onSoundChanged         = [](bool v) { Settings_saveSound(v);         };
    settingsPopup.onNotificationsChanged = [](bool v) { Settings_saveNotifications(v); };
    settingsPopup.onVibrationChanged     = [](bool v) { Settings_saveVibration(v);     };
    settingsPopup.onShowHintsChanged     = [](bool v) { Settings_saveShowHints(v);     };

    announcementPopup.init(W, H);
    announcementPopup.onClose = [this]() { announcementPopup.hide(); };

    rewardPopup.init(W, H);
    rewardPopup.onClose = [this]() { rewardPopup.hide(); };
    rewardPopup.onClaimed = [this](int day, float tapX, float tapY) {
        if (!ProfileManager::getInstance().isLoggedIn()) return;
        Currency_claimDailyReward(day);
        CurrencyFx::getInstance().burst(0, tapX, tapY, 20);
        if (day == 7) CurrencyFx::getInstance().burst(1, tapX, tapY, 6);
    };
    rewardPopup.onClaimAll = [this](float tapX, float tapY) {
        if (!ProfileManager::getInstance().isLoggedIn()) return;
        Currency_claimAllDailyRewards();
        CurrencyFx::getInstance().burst(0, tapX, tapY, 28);
        CurrencyFx::getInstance().burst(1, tapX, tapY, 6);
    };

    starterPackPopup.init(W, H);
    starterPackPopup.onClose = [this]() { starterPackPopup.hide(); };
    starterPackPopup.onBuy   = [this]() {
        const ImVec2 tap = ImGui::GetIO().MousePos;
        CurrencyFx::getInstance().setQueuedBurstOrigin(tap.x, tap.y);
        Billing_purchase("starter_pack");
        CurrencyFx::getInstance().toast("Opening Google Play...", tap.x, tap.y,
                                        IM_COL32(255, 255, 255, 255));
    };

    leaderboardScene.init(W, H);
    leaderboardScene.onBack    = [this]() { leaderboardScene.hide(); };
    leaderboardScene.onRefresh = [this]() { leaderboardScene.refreshFromManager(); };

    creditsScene.init(W, H);
    creditsScene.onBack = [this]() { creditsScene.hide(); };

    currencyBar.onProfileClick      = [this]() { profilePopup.show(); };
    currencyBar.onSettingsClick     = [this]() { settingsPopup.show(); };
    currencyBar.onAnnouncementClick = [this]() { announcementPopup.show(); };

    for (size_t i = 0; i < currencyBar.slots.size(); i++)
        currencyBar.slots[i].onPlus = [this]() { shopPopup.show(); };

    setupTopics();

    for (const auto& topic : topics)
        AssetManager::getImagePath(topic.iconName);

    if (topics.empty()) return;

    float baseIcon = std::min(H * 0.22f, W * 0.18f);
    float arcTopY  = barH + H * 0.09f;
    float arcDepth = H * kArcDepth;
    float arcMidY  = arcTopY + (arcDepth + baseIcon) * 0.5f;

    float colX   = W * 0.02f;
    float colW   = std::min(W * 0.075f, H * 0.13f);
    float colTop = barH + H * 0.10f;   // breathing room below the currency bar
    // Four stacked entries now (reward, goals, shop, starter). Tighten the gap just
    // enough to keep the column clear of the bottom action row on any aspect ratio.
    const float goalsSize = colW * 0.86f;
    const float itemsH    = colW + goalsSize + colW * 0.86f + colW;
    float colGap = std::clamp((H * 0.80f - colTop - itemsH) / 3.f, H * 0.015f, H * 0.055f);

    float rbW = colW;
    float rbH = colW;
    float rbX = colX;
    float rbY = colTop;
    _rewardX = rbX; _rewardY = rbY; _rewardW = rbW; _rewardH = rbH;

    // Daily Goals entry (see getRenderCommands).
    _goalsW = goalsSize;
    _goalsH = goalsSize;
    _goalsX = colX + (colW - goalsSize) * 0.5f;
    _goalsY = rbY + rbH + colGap;

    float shopIconSize = colW * 0.86f;
    _shopIconW = shopIconSize;
    _shopIconH = shopIconSize;
    _shopIconX = colX + (colW - shopIconSize) * 0.5f;
    _shopIconY = _goalsY + _goalsH + colGap;

    // Starter-pack button: same left column, directly below the shop icon.
    _starterW = colW;
    _starterH = colW;
    _starterX = colX;
    _starterY = _shopIconY + _shopIconH + colGap;

    float navBtnSize = std::min(H * 0.15f, W * 0.15f);
    // Sit the prev arrow just left of the arc (mirrors the next arrow on the right).
    float prevX      = W * kLeftZone - navBtnSize * 0.6f;
    float prevY      = arcMidY - navBtnSize * 0.5f;

    prevButton.bounds       = {prevX, prevY, navBtnSize, navBtnSize};
    prevButton.imageName    = "images/ic_prev.png";
    prevButton.audioName    = "audios/category_nav.mp3";
    prevButton.bgColor      = 0x00000000;
    prevButton.cornerRadius = static_cast<int>(navBtnSize * 0.5f);
    prevButton.onClick      = [this]() { prevTopic(); };

    float nextX = W - W * kRightZone * 0.4f - navBtnSize;
    float nextY = arcMidY - navBtnSize * 0.5f;

    nextButton.bounds       = {nextX, nextY, navBtnSize, navBtnSize};
    nextButton.imageName    = "images/ic_next.png";
    nextButton.audioName    = "audios/category_nav.mp3";
    nextButton.bgColor      = 0x00000000;
    nextButton.cornerRadius = static_cast<int>(navBtnSize * 0.5f);
    nextButton.onClick      = [this]() { nextTopic(); };

    float actionBtnY = H * 0.81f;
    float actionBtnH = H * 0.11f;

    float playOnlineW = W * 0.13f;
    float playOnlineX = W * 0.05f;
    playOnlineButton.bounds       = {playOnlineX, actionBtnY, playOnlineW, actionBtnH};
    playOnlineButton.imageName    = "";
    playOnlineButton.label        = "Play Online";
    playOnlineButton.audioName    = "audios/click.mp3";
    playOnlineButton.bgColor      = 0xFF27AE60;
    playOnlineButton.cornerRadius = static_cast<int>(actionBtnH * 0.22f);
    playOnlineButton.onClick      = [this]() { if (onNavigate) onNavigate("onlineplay"); };

    float localPlayW = W * 0.13f;
    float localPlayX = playOnlineX + playOnlineW + W * 0.04f;
    localPlayButton.bounds       = {localPlayX, actionBtnY, localPlayW, actionBtnH};
    localPlayButton.imageName    = "";
    localPlayButton.label        = "Play Local";
    localPlayButton.audioName    = "audios/click.mp3";
    localPlayButton.bgColor      = 0xFFE67E22;
    localPlayButton.cornerRadius = static_cast<int>(actionBtnH * 0.22f);
    localPlayButton.onClick      = [this]() { if (onNavigate) onNavigate("localplay"); };

    float leaderboardW = actionBtnH;
    float leaderboardH = actionBtnH;
    float leaderboardX = localPlayX + localPlayW + W * 0.03f;
    float leaderboardY = actionBtnY + (actionBtnH - leaderboardH) * 0.5f;
    leaderboardButton.bounds       = {leaderboardX, leaderboardY, leaderboardW, leaderboardH};
    leaderboardButton.imageName    = "images/leaderboard.png";
    leaderboardButton.audioName    = "audios/click.mp3";
    leaderboardButton.bgColor      = 0x00000000;
    leaderboardButton.cornerRadius = static_cast<int>(leaderboardH * 0.2f);
    leaderboardButton.onClick      = [this]() {
        // Data is prefetched during app startup; the button only opens the scene.
        if (onNavigate) onNavigate("leaderboard");
    };

    float playNowW = W * 0.16f;
    float playNowH = H * 0.14f;
    float playNowX = W - playNowW - W * 0.05f;
    float playNowY = actionBtnY - (playNowH - actionBtnH) * 0.5f;
    playNowButton.bounds       = {playNowX, playNowY, playNowW, playNowH};
    playNowButton.imageName    = "";
    playNowButton.label        = "Quick Play";
    playNowButton.audioName    = "audios/click.mp3";
    playNowButton.bgColor      = 0xFFE74C3C;
    playNowButton.cornerRadius = static_cast<int>(playNowH * 0.22f);
    playNowButton.onClick      = [this]() { if (onNavigate) onNavigate("quickplay"); };
}

void HomeScreen::show() { LOGD("HomeScreen shown"); }
void HomeScreen::hide() { LOGD("HomeScreen hidden"); }

bool HomeScreen::starterButtonVisible() const {
    // Only logged-in players who haven't already bought the one-time pack.
    return ProfileManager::getInstance().isLoggedIn() && !Billing_isStarterOwned();
}

void HomeScreen::setupTopics() {
    topics.clear();
    topics.push_back({"science",     "SCIENCE",   "images/topic_science.png",     "Physics, chemistry & biology"});
    topics.push_back({"geography",   "GEOGRAPHY", "images/topic_geography.png",   "Countries, capitals & maps"});
    topics.push_back({"music",       "MUSIC",     "images/topic_music.png",       "Artists, albums & lyrics"});
    topics.push_back({"movies",      "MOVIES",    "images/topic_movies.png",      "Cinema, directors & awards"});
    topics.push_back({"books",       "BOOKS",     "images/topic_books.png",       "Authors, plots & classics"});
    topics.push_back({"stories",     "STORIES",   "images/topic_stories.png",     "Myths, fables & fiction"});
    topics.push_back({"history",     "HISTORY",   "images/topic_history.png",     "Events, empires & dates"});
    topics.push_back({"sports",      "SPORTS",    "images/topic_sports.png",      "Teams, players & records"});
    topics.push_back({"technology",  "TECH",      "images/topic_tech.png",        "Gadgets, code & innovation"});
    topics.push_back({"art",         "ART",       "images/topic_art.png",         "Paintings, styles & artists"});
    topics.push_back({"animals",     "ANIMALS",   "images/topic_animals.png",     "Wildlife, habitats & facts"});
    topics.push_back({"space",       "SPACE",     "images/topic_space.png",       "Planets, stars & missions"});
    topics.push_back({"food",        "FOOD",      "images/topic_food.png",        "Cuisine, recipes & chefs"});
    topics.push_back({"celebrities", "CELEBS",    "images/topic_celebrities.png", "Fame, gossip & pop culture"});
    currentTopicIndex = 0;
}

void HomeScreen::nextTopic() {
    if (!topics.empty()) {
        currentTopicIndex = (currentTopicIndex + 1) % (int)topics.size();
        _categoryDragOffset = 0.f;
    }
}

void HomeScreen::prevTopic() {
    if (!topics.empty()) {
        currentTopicIndex = (currentTopicIndex - 1 + (int)topics.size()) % (int)topics.size();
        _categoryDragOffset = 0.f;
    }
}

const Topic& HomeScreen::getCurrentTopic() const {
    static Topic empty = {"", "", "", ""};
    return topics.empty() ? empty : topics[currentTopicIndex];
}

void HomeScreen::update(float dt) {
    _rewardAnim      += dt * 6.0f; if (_rewardAnim      > 6.2831853f) _rewardAnim      -= 6.2831853f;
    _playNowAnim     += dt * 6.5f; if (_playNowAnim     > 6.2831853f) _playNowAnim     -= 6.2831853f;
    _leaderboardAnim += dt * 7.0f; if (_leaderboardAnim > 6.2831853f) _leaderboardAnim -= 6.2831853f;
    _starterAnim     += dt * 6.0f; if (_starterAnim     > 6.2831853f) _starterAnim     -= 6.2831853f;
    _goalsAnim       += dt * 4.0f; if (_goalsAnim       > 6.2831853f) _goalsAnim       -= 6.2831853f;
    _shopAnim        += dt * 6.0f; if (_shopAnim        > 6.2831853f) _shopAnim        -= 6.2831853f;

    // Popup animation is advanced by updatePopups() from the GL thread so it runs
    // at the real display frame rate (see Game::renderImGui).
    int eligible = 0;
    int claimed = 0;
    long long seconds = 0;
    Currency_getDailyRewardState(eligible, claimed, seconds);
    rewardPopup.eligibleThrough = eligible;
    rewardPopup.claimedMask = claimed;
    rewardPopup.secondsUntilNext = seconds;
    leaderboardScene.update(dt);
    creditsScene.update(dt);
}

void HomeScreen::updatePopups(float dt) {
    shopPopup.update(dt);
    profilePopup.update(dt);
    settingsPopup.update(dt);
    announcementPopup.update(dt);
    rewardPopup.update(dt);
    starterPackPopup.update(dt);
}

std::string HomeScreen::renderImGui() {
    // Play the queued carousel-swipe click (set in onTouchMoved).
    if (!_pendingSwipeSound.empty()) {
        std::string s = _pendingSwipeSound;
        _pendingSwipeSound.clear();
        return s;
    }

    std::string snd = shopPopup.renderImGui();
    if (!snd.empty()) {
        if (snd.rfind("action:", 0) == 0) return snd;
        return AssetManager::getAudioPath(snd);
    }

    snd = profilePopup.renderImGui();
    if (!snd.empty()) {
        if (snd.rfind("action:", 0) == 0) return snd;
        return AssetManager::getAudioPath(snd);
    }

    snd = settingsPopup.renderImGui();
    if (!snd.empty()) {
        if (snd.rfind("action:", 0) == 0) return snd;
        return AssetManager::getAudioPath(snd);
    }

    snd = announcementPopup.renderImGui();
    if (!snd.empty()) return snd;

    snd = rewardPopup.renderImGui();
    if (!snd.empty()) {
        if (snd.rfind("action:", 0) == 0) return snd;
        return AssetManager::getAudioPath(snd);
    }

    snd = starterPackPopup.renderImGui();
    if (!snd.empty()) {
        if (snd.rfind("action:", 0) == 0) return snd;
        return AssetManager::getAudioPath(snd);
    }

    snd = goalsPopup.renderImGui();
    if (!snd.empty()) return AssetManager::getAudioPath(snd);

    return "";
}

std::string HomeScreen::onTouchDown(float tx, float ty) {
    if (hasImGuiOverlay() || leaderboardScene.isVisible || creditsScene.isVisible || topics.empty()) return "";

    _categoryDragActive = false;
    _categoryDragged = false;

    if (prevButton.bounds.contains(tx, ty) || nextButton.bounds.contains(tx, ty))
        return "";

    float barH = currencyBar.bounds.h;
    float zoneX = _W * kLeftZone;
    float zoneW = _W * (1.f - kLeftZone - kRightZone);
    float carouselTop = barH + _H * 0.06f;
    float carouselBottom = barH + _H * 0.62f;
    if (tx >= zoneX && tx <= zoneX + zoneW && ty >= carouselTop && ty <= carouselBottom) {
        _categoryDragActive = true;
        _categoryLastX = tx;
        _categoryLastY = ty;
    }
    return "";
}

std::string HomeScreen::onTouchUp(float tx, float ty) {
    bool wasDragging = _categoryDragActive;
    bool didDrag = _categoryDragged;
    _categoryDragActive = false;
    _categoryDragged = false;

    if (didDrag) {
        if (_categoryDragOffset > 0.35f) prevTopic();
        else if (_categoryDragOffset < -0.35f) nextTopic();
        _categoryDragOffset = 0.f;
        return AssetManager::getAudioPath("");
    } else if (wasDragging) {
        _categoryDragOffset = 0.f;
    }

    if (shopPopup.isVisible) return "";
    if (profilePopup.isVisible) return "";
    if (settingsPopup.isVisible) return "";
    if (rewardPopup.isVisible) return "";
    if (announcementPopup.isVisible) return "";
    if (starterPackPopup.isVisible) return "";
    if (goalsPopup.isVisible) return "";
    if (leaderboardScene.isVisible) {
        LOGD("Leaderboard is visible, ignoring home touch");
        return "";
    }
    if (creditsScene.isVisible) {
        return "";
    }

    bool rewardHit = (tx >= _rewardX && tx <= _rewardX + _rewardW &&
                      ty >= _rewardY && ty <= _rewardY + _rewardH);

    if (rewardHit) {
        rewardPopup.show();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    bool goalsHit = (tx >= _goalsX && tx <= _goalsX + _goalsW &&
                     ty >= _goalsY && ty <= _goalsY + _goalsH);
    if (goalsHit) {
        goalsPopup.show();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    bool shopHit = (tx >= _shopIconX && tx <= _shopIconX + _shopIconW &&
                    ty >= _shopIconY && ty <= _shopIconY + _shopIconH);

    if (shopHit) {
        shopPopup.show();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    if (starterButtonVisible()) {
        bool starterHit = (tx >= _starterX && tx <= _starterX + _starterW &&
                           ty >= _starterY && ty <= _starterY + _starterH);
        if (starterHit) {
            starterPackPopup.show();
            return AssetManager::getAudioPath("audios/click.mp3");
        }
    }
































































    



    std::string audio = currencyBar.onTouch(tx, ty);
    if (!audio.empty()) {
        LOGD("Currency bar hit, audio: %s", audio.c_str());
        return AssetManager::getAudioPath(audio);
    }

    audio = prevButton.onTouch(tx, ty);
    if (!audio.empty()) {
        LOGD("Prev button hit");
        return AssetManager::getAudioPath(audio);
    }

    audio = nextButton.onTouch(tx, ty);
    if (!audio.empty()) {
        LOGD("Next button hit");
        return AssetManager::getAudioPath(audio);
    }

    audio = playOnlineButton.onTouch(tx, ty);
    if (!audio.empty()) {
        LOGD("Play Online button hit");
        return AssetManager::getAudioPath(audio);
    }

    audio = localPlayButton.onTouch(tx, ty);
    if (!audio.empty()) {
        LOGD("Play Local button hit");
        return AssetManager::getAudioPath(audio);
    }

    audio = leaderboardButton.onTouch(tx, ty);
    if (!audio.empty()) {
        LOGD("Leaderboard button hit");
        return AssetManager::getAudioPath(audio);
    }

    audio = playNowButton.onTouch(tx, ty);
    if (!audio.empty()) {
        LOGD("Quick Play button hit");
        return AssetManager::getAudioPath(audio);
    }

    LOGD("No hit detected");
    return "";
}

void HomeScreen::onTouchMoved(float tx, float ty) {
    if (!_categoryDragActive || topics.empty()) return;
    float dx = tx - _categoryLastX;
    float dy = ty - _categoryLastY;
    _categoryLastX = tx;
    _categoryLastY = ty;
    if (std::abs(dx) > 8.f || std::abs(dy) > 8.f) _categoryDragged = true;

    _categoryDragOffset += dx / std::max(_W * 0.10f, 1.f);
    while (_categoryDragOffset >= 1.f) {
        currentTopicIndex = (currentTopicIndex - 1 + (int)topics.size()) % (int)topics.size();
        _categoryDragOffset -= 1.f;
        // A new category just slid under the checkmark — click like a selection.
        _pendingSwipeSound = AssetManager::getAudioPath("audios/kennyl/switch-a.ogg");
    }
    while (_categoryDragOffset <= -1.f) {
        currentTopicIndex = (currentTopicIndex + 1) % (int)topics.size();
        _categoryDragOffset += 1.f;
        _pendingSwipeSound = AssetManager::getAudioPath("audios/kennyl/switch-a.ogg");
    }
}

std::string HomeScreen::onTouch(float tx, float ty) {
    if (shopPopup.isVisible) return "";
    if (profilePopup.isVisible) return "";
    if (settingsPopup.isVisible) return "";
    if (rewardPopup.isVisible) return "";
    if (announcementPopup.isVisible) return "";
    if (starterPackPopup.isVisible) return "";
    if (leaderboardScene.isVisible) {
        std::string audio = leaderboardScene.onTouch(tx, ty);
        if (!audio.empty()) return AssetManager::getAudioPath(audio);
        return "";
    }
    if (creditsScene.isVisible) {
        std::string audio = creditsScene.onTouch(tx, ty);
        if (!audio.empty()) return AssetManager::getAudioPath(audio);
        return "";
    }
    return "";
}

std::vector<RenderCommand> HomeScreen::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    if (_W <= 0 || _H <= 0) return cmds;

    RenderCommand bg;
    bg.type      = RenderCommand::IMAGE;
    bg.name      = backgroundImage;
    bg.x = 0; bg.y = 0; bg.w = _W; bg.h = _H;
    bg.imagePath = AssetManager::getImagePath(backgroundImage);
    cmds.push_back(bg);

    RenderCommand ov;
    ov.type  = RenderCommand::RECT;
    ov.x = 0; ov.y = 0; ov.w = _W; ov.h = _H;
    ov.color = 0x88000000;
    cmds.push_back(ov);

    currencyBar.addRenderCommands(cmds);
    float barH = currencyBar.bounds.h;

    RenderCommand t;
    t.type     = RenderCommand::TEXT;
    t.name     = "SELECT CATEGORY";
    t.x = 0; t.y = barH + _H * 0.01f;
    t.w = _W; t.h = _H * 0.06f;
    t.textSize = static_cast<int>(_H * 0.042f);
    t.color    = 0xFFFFD700;
    t.bold     = true;
    t.align    = 'C';
    cmds.push_back(t);

    if (topics.empty()) {
        if (leaderboardScene.isVisible)  { auto c = leaderboardScene.getRenderCommands();  cmds.insert(cmds.end(), c.begin(), c.end()); }
        if (creditsScene.isVisible)      { auto c = creditsScene.getRenderCommands();      cmds.insert(cmds.end(), c.begin(), c.end()); }
        return cmds;
    }

    float baseIcon = std::min(_H * 0.22f, _W * 0.18f);
    int   total    = (int)topics.size();

    float zoneX  = _W * kLeftZone;
    float zoneW  = _W * (1.f - kLeftZone - kRightZone);
    float centerX = zoneX + zoneW * 0.50f;
    float centerY = barH + _H * 0.51f;
    float radiusX = zoneW * 0.36f;
    float radiusY = _H * 0.30f;
    float angleStep = 0.60f;

    {
        float shakeX = std::sin(_rewardAnim * 14.0f) * 3.0f;
        float shakeY = std::sin(_rewardAnim * 18.0f) * 2.0f;
        float scale  = 0.96f + 0.04f * std::sin(_rewardAnim * 12.0f);
        float rbW    = _rewardW * scale;
        float rbH    = _rewardH * scale;
        float rbX    = _rewardX + shakeX;
        float rbY    = _rewardY + shakeY;
        float cx     = rbX + rbW * 0.5f;
        float cy     = rbY + rbH * 0.5f;

        RenderCommand glow;
        glow.type         = RenderCommand::RECT;
        glow.x = rbX; glow.y = rbY; glow.w = rbW; glow.h = rbH;
        glow.color        = 0x33FFD700;
        glow.cornerRadius = static_cast<int>(rbW * 0.5f);
        cmds.push_back(glow);

        float adIconSize = rbW * 0.35f;
        RenderCommand adIcon;
        adIcon.type      = RenderCommand::IMAGE;
        adIcon.name      = "images/ic_ad.png";
        adIcon.x = cx - adIconSize * 0.5f; adIcon.y = cy - rbH * 0.6f;
        adIcon.w = adIconSize; adIcon.h = adIconSize;
        adIcon.imagePath = AssetManager::getImagePath("images/ic_ad.png");
        cmds.push_back(adIcon);

        float chestW = rbW * 0.85f;
        float chestH = rbH * 0.85f;
        RenderCommand img;
        img.type      = RenderCommand::IMAGE;
        img.name      = "images/ic_chest.png";
        img.x = cx - chestW * 0.5f; img.y = cy - chestH * 0.5f + adIconSize * 0.3f;
        img.w = chestW; img.h = chestH;
        img.imagePath = AssetManager::getImagePath("images/ic_chest.png");
        cmds.push_back(img);

        for (int i = 0; i < 3; i++) {
            float angle      = _rewardAnim * 18.0f + i * 2.094f;
            float sparkleX   = cx + std::cos(angle) * rbW * 0.55f;
            float sparkleY   = cy + std::sin(angle) * rbH * 0.45f;
            float sparkleSize= rbW * 0.07f * (0.5f + 0.5f * std::sin(_rewardAnim * 25.0f + i));
            RenderCommand sparkle;
            sparkle.type         = RenderCommand::RECT;
            sparkle.x            = sparkleX - sparkleSize * 0.5f;
            sparkle.y            = sparkleY - sparkleSize * 0.5f;
            sparkle.w            = sparkleSize; sparkle.h = sparkleSize;
            sparkle.color        = 0xFFFFD700;
            sparkle.cornerRadius = static_cast<int>(sparkleSize * 0.5f);
            cmds.push_back(sparkle);
        }
    }

    // ── Daily Goals button: image + badge with the number of rewards waiting ──
    {
        const Engagement::Snapshot goals = Engagement::get().snapshot();
        const bool attention = goals.claimable > 0;
        const float pulse = attention ? 1.f + 0.05f * std::sin(_goalsAnim * 3.0f) : 1.f;
        const float gw = _goalsW * pulse, gh = _goalsH * pulse;
        const float gx = _goalsX + (_goalsW - gw) * 0.5f, gy = _goalsY + (_goalsH - gh) * 0.5f;
        RenderCommand glow;
        glow.type = RenderCommand::RECT;
        glow.x = gx - gw * 0.06f; glow.y = gy - gh * 0.06f; glow.w = gw * 1.12f; glow.h = gh * 1.12f;
        glow.color = attention ? 0x66FFD700 : 0x22FFD700;
        glow.cornerRadius = static_cast<int>(gw * 0.6f);
        cmds.push_back(glow);

        RenderCommand icon;
        icon.type = RenderCommand::IMAGE;
        icon.name = "images/goals.png";
        icon.x = gx; icon.y = gy; icon.w = gw; icon.h = gh;
        icon.imagePath = AssetManager::getImagePath("images/goals.png");
        cmds.push_back(icon);

        if (attention) {
            const float bd = gw * 0.42f;
            RenderCommand badge;
            badge.type = RenderCommand::RECT;
            badge.x = gx + gw - bd * 0.7f; badge.y = gy - bd * 0.3f; badge.w = bd; badge.h = bd;
            badge.color = 0xFFE74C3C;
            badge.cornerRadius = static_cast<int>(bd * 0.5f);
            cmds.push_back(badge);

            RenderCommand count;
            count.type = RenderCommand::TEXT;
            count.name = std::to_string(goals.claimable);
            count.x = badge.x; count.y = badge.y + bd * 0.12f; count.w = bd; count.h = bd;
            count.textSize = static_cast<int>(bd * 0.62f);
            count.color = 0xFFFFFFFF;
            count.bold = true;
            count.align = 'C';
            cmds.push_back(count);
        }
    }

    {
        float shakeX = std::sin(_shopAnim * 14.0f) * 3.0f;
        float shakeY = std::sin(_shopAnim * 18.0f) * 2.0f;
        float scale  = 0.96f + 0.04f * std::sin(_shopAnim * 12.0f);
        float sw = _shopIconW * scale;
        float sh = _shopIconH * scale;
        float sx = _shopIconX + shakeX + (_shopIconW - sw) * 0.5f;
        float sy = _shopIconY + shakeY + (_shopIconH - sh) * 0.5f;

        RenderCommand glow;
        glow.type         = RenderCommand::RECT;
        glow.x = sx; glow.y = sy; glow.w = sw; glow.h = sh;
        glow.color        = 0x33FFD700;
        glow.cornerRadius = static_cast<int>(sw * 0.5f);
        cmds.push_back(glow);

        RenderCommand shop;
        shop.type      = RenderCommand::IMAGE;
        shop.name      = "images/ic_shop.png";
        shop.x = sx; shop.y = sy;
        shop.w = sw; shop.h = sh;
        shop.imagePath = AssetManager::getImagePath("images/ic_shop.png");
        cmds.push_back(shop);
    }

    // ── Starter-pack button (logged-in, not yet owned) — animated like reward ──
    if (starterButtonVisible()) {
        float shakeX = std::sin(_starterAnim * 14.0f) * 3.0f;
        float shakeY = std::sin(_starterAnim * 18.0f) * 2.0f;
        float scale  = 0.96f + 0.04f * std::sin(_starterAnim * 12.0f);
        float sw     = _starterW * scale;
        float sh     = _starterH * scale;
        float sx     = _starterX + shakeX + (_starterW - sw) * 0.5f;
        float sy     = _starterY + shakeY + (_starterH - sh) * 0.5f;
        float cx     = sx + sw * 0.5f;
        float cy     = sy + sh * 0.5f;

        RenderCommand glow;
        glow.type         = RenderCommand::RECT;
        glow.x = sx; glow.y = sy; glow.w = sw; glow.h = sh;
        glow.color        = 0x33FFD700;
        glow.cornerRadius = static_cast<int>(sw * 0.5f);
        cmds.push_back(glow);

        RenderCommand img;
        img.type      = RenderCommand::IMAGE;
        img.name      = "images/ic_starter.png";
        img.x = sx; img.y = sy; img.w = sw; img.h = sh;
        img.imagePath = AssetManager::getImagePath("images/ic_starter.png");
        cmds.push_back(img);

        for (int i = 0; i < 3; i++) {
            float angle       = _starterAnim * 18.0f + i * 2.094f;
            float sparkleX    = cx + std::cos(angle) * sw * 0.55f;
            float sparkleY    = cy + std::sin(angle) * sh * 0.45f;
            float sparkleSize = sw * 0.07f * (0.5f + 0.5f * std::sin(_starterAnim * 25.0f + i));
            RenderCommand sparkle;
            sparkle.type         = RenderCommand::RECT;
            sparkle.x            = sparkleX - sparkleSize * 0.5f;
            sparkle.y            = sparkleY - sparkleSize * 0.5f;
            sparkle.w            = sparkleSize; sparkle.h = sparkleSize;
            sparkle.color        = 0xFFFFD700;
            sparkle.cornerRadius = static_cast<int>(sparkleSize * 0.5f);
            cmds.push_back(sparkle);
        }
    }

    const int visibleSlots = 7;
    const int drawOrder[7] = {0, 6, 1, 5, 2, 4, 3};
    int indices[7];
    for (int i = 0; i < visibleSlots; i++)
        indices[i] = (currentTopicIndex - 3 + i + total) % total;

    float tickSize = baseIcon * 0.28f;
    float lockSize = baseIcon * 0.22f;

    for (int pass = 0; pass < visibleSlots; pass++) {
        int   slot  = drawOrder[pass];
        float pos   = (float)(slot - 3) + _categoryDragOffset;
        float dist  = std::abs(pos);
        float angle = pos * angleStep;
        float scale = std::max(0.46f, 1.f - dist * 0.14f);
        float curSz = baseIcon * scale;
        bool  isSel = (indices[slot] == currentTopicIndex);
        float iconCenterX = centerX + std::sin(angle) * radiusX;
        float iconCenterY = centerY - std::cos(angle) * radiusY;
        float cardW = zoneW * 0.16f;
        float cardX = iconCenterX - cardW * 0.5f;
        float iconX = iconCenterX - curSz * 0.5f;
        float iconY = iconCenterY - curSz * 0.5f;

        const Topic& topic = topics[indices[slot]];
        bool locked = !Currency_isCategoryUnlocked(topic.id);

        RenderCommand rc;
        rc.type      = RenderCommand::IMAGE;
        rc.name      = topic.iconName;
        rc.x = iconX; rc.y = iconY;
        rc.w = curSz; rc.h = curSz;
        rc.imagePath = AssetManager::getImagePath(topic.iconName);
        cmds.push_back(rc);

        if (locked) {
            RenderCommand lock;
            lock.type      = RenderCommand::IMAGE;
            lock.name      = "images/lock.png";
            lock.x         = iconX + curSz * 0.65f;
            lock.y         = iconY + curSz * 0.02f;
            lock.w         = lockSize;
            lock.h         = lockSize;
            lock.imagePath = AssetManager::getImagePath("images/lock.png");
            cmds.push_back(lock);
        }

        if (isSel) {
            RenderCommand tick;
            tick.type      = RenderCommand::IMAGE;
            tick.name      = "images/ic_tick.png";
            tick.x         = iconX + curSz - tickSize - 3;
            tick.y         = iconY - 3;
            tick.w         = tickSize; tick.h = tickSize;
            tick.imagePath = AssetManager::getImagePath("images/ic_tick.png");
            cmds.push_back(tick);
        }

        float nameSz = std::max(curSz * 0.145f, _H * 0.018f);
        RenderCommand name;
        name.type     = RenderCommand::TEXT;
        name.name     = topic.name;
        name.x        = cardX;
        name.y        = iconY + curSz + 7.f;
        name.w        = cardW;
        name.h        = _H * 0.038f;
        name.textSize = static_cast<int>(nameSz);
        name.color    = isSel ? 0xFFFFD700u : (dist < 1.5f) ? 0xCCFFFFFFu : 0x88FFFFFFu;
        name.bold     = isSel;
        name.align    = 'C';
        cmds.push_back(name);

        float descSz = std::max(curSz * 0.108f, _H * 0.014f);
        RenderCommand desc;
        desc.type     = RenderCommand::TEXT;
        desc.name     = topic.description;
        desc.x        = cardX - zoneW * 0.015f;
        desc.y        = name.y + _H * 0.040f;
        desc.w        = cardW + zoneW * 0.03f;
        desc.h        = _H * 0.030f;
        desc.textSize = static_cast<int>(descSz);
        desc.color    = isSel ? 0xCCFFFFFFu : (dist < 1.5f) ? 0x88FFFFFFu : 0x55FFFFFFu;
        desc.bold     = false;
        desc.align    = 'C';
        cmds.push_back(desc);
    }

    prevButton.addRenderCommands(cmds);
    nextButton.addRenderCommands(cmds);

    auto pushButtonRect = [&](const Button& btn) {
        RenderCommand b;
        b.type         = RenderCommand::RECT;
        b.x = btn.bounds.x; b.y = btn.bounds.y;
        b.w = btn.bounds.w; b.h = btn.bounds.h;
        b.color        = btn.bgColor;
        b.cornerRadius = btn.cornerRadius;
        b.shadow       = true;
        cmds.push_back(b);
        if (!btn.label.empty()) {
            RenderCommand txt;
            txt.type     = RenderCommand::TEXT;
            txt.name     = btn.label;
            txt.x = btn.bounds.x; txt.y = btn.bounds.y;
            txt.w = btn.bounds.w; txt.h = btn.bounds.h;
            txt.textSize = static_cast<int>(btn.bounds.h * 0.32f);
            txt.color    = 0xFFFFFFFF;
            txt.bold     = true;
            txt.align    = 'C';
            cmds.push_back(txt);
        }
    };
    pushButtonRect(playOnlineButton);
    pushButtonRect(localPlayButton);

    {
        const Button& btn    = leaderboardButton;
        float shakeX = std::sin(_leaderboardAnim * 14.0f) * 3.0f;
        float shakeY = std::sin(_leaderboardAnim * 18.0f) * 2.0f;
        float scale  = 0.96f + 0.04f * std::sin(_leaderboardAnim * 12.0f);
        float bw     = btn.bounds.w * scale;
        float bh     = btn.bounds.h * scale;
        if (!btn.imageName.empty()) {
            float bx = btn.bounds.x + shakeX + (btn.bounds.w - bw) * 0.5f;
            float by = btn.bounds.y + shakeY + (btn.bounds.h - bh) * 0.5f;

            RenderCommand glow;
            glow.type         = RenderCommand::RECT;
            glow.x = bx; glow.y = by; glow.w = bw; glow.h = bh;
            glow.color        = 0x33FFD700;
            glow.cornerRadius = static_cast<int>(bw * 0.5f);
            cmds.push_back(glow);

            RenderCommand icon;
            icon.type      = RenderCommand::IMAGE;
            icon.name      = btn.imageName;
            icon.x         = bx;
            icon.y         = by;
            icon.w         = bw; icon.h = bh;
            icon.imagePath = AssetManager::getImagePath(btn.imageName);
            cmds.push_back(icon);
        }
    }

    {
        const Button& btn    = playNowButton;
        float shakeX = std::sin(_playNowAnim * 14.0f) * 3.0f;
        float shakeY = std::sin(_playNowAnim * 18.0f) * 2.0f;
        float scale  = 0.96f + 0.04f * std::sin(_playNowAnim * 12.0f);
        float bw     = btn.bounds.w * scale;
        float bh     = btn.bounds.h * scale;
        float bx     = btn.bounds.x + shakeX + (btn.bounds.w - bw) * 0.5f;
        float by_    = btn.bounds.y + shakeY + (btn.bounds.h - bh) * 0.5f;

        RenderCommand b;
        b.type         = RenderCommand::RECT;
        b.x = bx; b.y = by_; b.w = bw; b.h = bh;
        b.color        = 0xFFE74C3C;
        b.cornerRadius = static_cast<int>(bh * 0.22f);
        b.shadow       = true;
        b.shadowDx     = 0; b.shadowDy = 6; b.shadowBlur = 16;
        b.shadowColor  = 0x88E74C3C;
        cmds.push_back(b);

        if (!btn.label.empty()) {
            RenderCommand txt;
            txt.type     = RenderCommand::TEXT;
            txt.name     = btn.label;
            txt.x = bx; txt.y = by_; txt.w = bw; txt.h = bh;
            txt.textSize = static_cast<int>(bh * 0.38f);
            txt.color    = 0xFFFFFFFF;
            txt.bold     = true;
            txt.align    = 'C';
            cmds.push_back(txt);
        }
    }

    if (leaderboardScene.isVisible)  { auto c = leaderboardScene.getRenderCommands();  cmds.insert(cmds.end(), c.begin(), c.end()); }
    if (creditsScene.isVisible)      { auto c = creditsScene.getRenderCommands();      cmds.insert(cmds.end(), c.begin(), c.end()); }

    return cmds;
}
