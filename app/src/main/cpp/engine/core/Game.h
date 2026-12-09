#pragma once
#include "HomeScreen.h"
#include "engine/scenes/quickplay/QuickPlay.h"
#include "engine/scenes/playlocal/PlayLocal.h"
#include "engine/scenes/playonline/PlayOnline.h"
#include "engine/scenes/LeaderBoard.h"
#include "engine/scenes/Achievements.h"
#include "engine/ui/ConfirmationDialog.h"
#include "ImGuiManager.h"
#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

class Game {
public:
    void init(float screenW, float screenH);
    void update();

    std::string onTouchDown(float x, float y);
    std::string onTouchUp  (float x, float y);
    std::string onTouch    (float x, float y);
    void        onTouchMoved(float x, float y);

    void onRoomCode(const std::string& code);
    void showDialog(const std::string& title, const std::string& message,
                    std::function<void(bool)> callback,
                    const std::string& confirmLabel = "Exit",
                    const std::string& cancelLabel  = "Cancel");
    // Single-button variant of the same styled dialog (e.g. "Retry" notices).
    void showNotice(const std::string& title, const std::string& message,
                    const std::string& buttonLabel,
                    std::function<void(bool)> callback);

    std::string getRenderCommandsJson() const;

    std::string renderImGui(float dt);
    bool hasImGuiOverlay() const;

    void setCurrency(int slotIndex, int amount);
    int  getCurrency(int slotIndex) const;
    void setAppInfo(const std::string& gameName, const std::string& versionName);
    void setQuizSyncProgress(float progress);
    void setQuizSyncFinished(bool success);
    void setAchievementsData(const std::string& unlockedMask,
                             const std::string& claimedMask,
                             long long lifetimePoints,
                             bool success);
    void onAchievementClaimResult(int index, bool success, bool newlyGranted);
    void onAchievementUnlocked(int index);

    bool isInitialized() const { return _initialized.load(std::memory_order_acquire); }

private:
    HomeScreen       _home;
    PlayLocalScene   _localPlay;
    PlayOnlineScene  _onlinePlay;
    QuickPlayScreen  _quickPlay;
    LeaderboardScene _leaderboard;
    AchievementsScene _achievements;
    std::string      _currentScreen = "splash";
    float            _splashTime = 0.f;
    bool             _splashSoundQueued = false;

    float _screenW = 0.f;
    float _screenH = 0.f;

    std::chrono::steady_clock::time_point _lastTick;
    bool _tickInitialized = false;

    std::atomic<bool> _initialized{false};
    ConfirmationDialog _confirmationDialog;
    std::mutex _achievementUnlockMutex;
    std::vector<int> _pendingAchievementUnlocks;
    std::string _pendingAction;
    bool _internetAvailable = true;
    float _networkCheckTimer = 0.f;
    bool _offlineLocalPlayMode = false;
    bool _offlineDialogShown = false;
    std::atomic<float> _quizSyncProgress{0.f};
    std::atomic<bool> _quizSyncFinished{false};

    struct PendingUnlock {
        std::string id;
        float elapsed = 0.f;
        bool  active  = false;
    };
    PendingUnlock _pendingUnlock;
    void tickPendingUnlock(float dt);

    void queueSceneMusic(const std::string& scene);
    void checkInternetConnection(float dt);
    void showOfflineDialog(bool force = false);
    void enterLocalPlay(const std::string& categoryId, bool enteredOffline);
    std::vector<RenderCommand> getSplashRenderCommands() const;
};
