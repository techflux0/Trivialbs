#include "Game.h"
#include "Engagement.h"
#include "Types.h"
#include "engine/ui/LottieLoader.h"
#include "engine/ui/Splash.h"
#include "engine/ui/ConfirmationDialog.h"
#include "ImGuiManager.h"
#include "CurrencyFx.h"
#include "data/profile.h"
#include "engine/utils/AssetManager.h"
#include "jni/currency.h"
#include "jni/leaderboard.h"
#include "jni/network.h"
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <utility>

#define LOG_TAG "LinByteGameImgui"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

void Game::init(float screenW, float screenH) {
    _screenW = screenW;
    _screenH = screenH;
    _currentScreen = "splash";
    _splashTime = 0.f;
    _splashSoundQueued = false;
    _quizSyncProgress.store(0.f, std::memory_order_relaxed);
    _quizSyncFinished.store(false, std::memory_order_relaxed);
    _internetAvailable = Network_isOnline();
    _networkCheckTimer = 0.f;

    AssetManager::startPreload();

    LottieLoader::getInstance().play();
    LottieLoader::getInstance().setLooping(true);

    _home.onNavigate = [this](const std::string& scene) {
        const std::string selectedCategory = _home.getCurrentTopic().id;
        const bool online = Network_isOnline();
        _internetAvailable = online;
        if (!online && scene == "localplay") {
            enterLocalPlay(selectedCategory, true);
            return;
        }
        if (!online) {
            showOfflineDialog();
            return;
        }
        if (scene == "localplay" && !Currency_isCategoryUnlocked(selectedCategory)) {
            const int unlockCoins = 200;
            const int unlockGems = 2;
            if (!ProfileManager::getInstance().isLoggedIn()) {
                showDialog("Locked Category", "Please sign in before unlocking this category.",
                           [](bool) {});
                return;
            }
            if (ProfileManager::getInstance().getCoins() < unlockCoins ||
                ProfileManager::getInstance().getGems() < unlockGems) {
                showDialog("Not Enough Currency", "This category costs 200 coins and 2 gems to unlock.",
                           [](bool) {});
                return;
            }
            showDialog("Unlock Category", "Spend 200 coins and 2 gems to unlock this category for Local Play?",
                       [this, selectedCategory, unlockCoins, unlockGems](bool confirmed) {
                           if (!confirmed) return;
                           // The unlock is committed to the cloud save asynchronously.
                           // Wait for the confirmation instead of entering a category
                           // that may still be locked (or may have failed to save).
                           Currency_unlockCategory(selectedCategory, unlockCoins, unlockGems);
                           _pendingUnlock = {selectedCategory, 0.f, true};
                           _confirmationDialog.showLoading(
                                   "Unlocking...", "Saving your new category.", "Cancel",
                                   [this]() { _pendingUnlock.active = false; });
                       },
                       "Yes", "No");
            return;
        }
        _currentScreen = scene;
        queueSceneMusic(scene);

        if (scene == "quickplay") {
            _quickPlay.init(_screenW, _screenH);
            _quickPlay.onNavigate = [this](const std::string& s) {
                if (s == "home") _quickPlay.hide();
                _currentScreen = s;
                queueSceneMusic(s);
                if (s == "home") {
                    _home.show();
                }
            };
            _quickPlay.showDialog = [this](const std::string& title, const std::string& msg,
                                           std::function<void(bool)> cb) {
                showDialog(title, msg, cb);
            };
            _quickPlay.showLoading = [this](const std::string& title, const std::string& msg,
                                            std::function<void()> onCancel) {
                _confirmationDialog.showLoading(title, msg, "Cancel", std::move(onCancel));
            };
            _quickPlay.showNotice = [this](const std::string& title, const std::string& msg,
                                           const std::string& buttonLabel,
                                           std::function<void(bool)> cb) {
                showNotice(title, msg, buttonLabel, std::move(cb));
            };
            _quickPlay.dismissDialog = [this]() { _confirmationDialog.dismiss(); };
            _quickPlay.show();
        } else if (scene == "localplay") {
            enterLocalPlay(selectedCategory, false);
        } else if (scene == "onlineplay") {
            _onlinePlay.init(_screenW, _screenH);
            _onlinePlay.onBack = [this]() {
                _currentScreen = "home";
                queueSceneMusic(_currentScreen);
                _home.show();
            };
            _onlinePlay.showDialog = [this](const std::string& title, const std::string& msg,
                                            std::function<void(bool)> cb) {
                showDialog(title, msg, cb);
            };
            _onlinePlay.showNotice = [this](const std::string& title, const std::string& msg,
                                            const std::string& buttonLabel,
                                            std::function<void(bool)> cb) {
                showNotice(title, msg, buttonLabel, cb);
            };
            _onlinePlay.showLoading = [this](const std::string& title, const std::string& msg,
                                             std::function<void()> onCancel) {
                _confirmationDialog.showLoading(title, msg, "Cancel", std::move(onCancel));
            };
            _onlinePlay.dismissDialog = [this]() { _confirmationDialog.dismiss(); };
            _onlinePlay.show();
            _onlinePlay.showLoading("Connecting...", "Connecting to online play. Please wait.", [this]() {
                _onlinePlay.hide();
                if (_onlinePlay.onBack) _onlinePlay.onBack();
            });
        } else if (scene == "leaderboard") {
            // The leaderboard is initialized at startup. Opening it only shows
            // the entries already cached in LeaderboardManager.
            _leaderboard.show();
        } else if (scene == "home") {
            _home.show();
        }
    };

    _leaderboard.init(_screenW, _screenH);
    _leaderboard.onBack = [this]() {
        _currentScreen = "home";
        queueSceneMusic(_currentScreen);
        _home.show();
    };
    // The refresh icon is an explicit user refresh; opening the screen is cache-only.
    _leaderboard.onRefresh = [this]() {
        Leaderboard_requestRefresh();
        _leaderboard.refreshFromManager();
    };

    _achievements.init(_screenW, _screenH);
    _achievements.onBack = [this]() {
        _currentScreen = "home";
        _home.profilePopup.show();
        queueSceneMusic(_currentScreen);
    };
    _achievements.onAchievementSelected = [this](int index, long long lifetimePoints) {
        const long long targetPoints = static_cast<long long>(index + 1) * 100LL;
        const long long currentPoints = std::max(0LL, lifetimePoints);
        const long long remainingPoints = std::max(0LL, targetPoints - currentPoints);
        const float progress = targetPoints > 0
                ? std::min(1.f, static_cast<float>(currentPoints) /
                                  static_cast<float>(targetPoints))
                : 0.f;
        char message[160];
        if (remainingPoints == 0) {
            std::snprintf(message, sizeof(message),
                          "You've reached this achievement's %lld point milestone.",
                          targetPoints);
        } else {
            std::snprintf(message, sizeof(message),
                          "Earn %lld total points to complete this achievement.\n%lld points remain.",
                          targetPoints, remainingPoints);
        }
        char progressLabel[80];
        std::snprintf(progressLabel, sizeof(progressLabel), "%lld / %lld points",
                      std::min(currentPoints, targetPoints), targetPoints);
        _confirmationDialog.showProgress(
                AchievementsScene::achievementName(index), message,
                progress, progressLabel, "Close");
    };

    _home.init(screenW, screenH);
    _tickInitialized = false;

    // PHASE 1 FIX: signal render thread that init is complete
    _initialized.store(true, std::memory_order_release);
}

void Game::tickPendingUnlock(float dt) {
    if (!_pendingUnlock.active) return;
    _pendingUnlock.elapsed += dt;
    const std::string id = _pendingUnlock.id;
    const int status = Currency_unlockStatus(id);

    if (Currency_isCategoryUnlocked(id) && status != 2) {
        _pendingUnlock.active = false;
        _confirmationDialog.dismiss();
        CurrencyFx::getInstance().toast("Category unlocked!", _screenW * 0.5f, _screenH * 0.42f,
                                        IM_COL32(255, 221, 116, 255));
        CurrencyFx::getInstance().burst(0, _screenW * 0.5f, _screenH * 0.5f, 18);
        enterLocalPlay(id, false);
        return;
    }
    if (status == 2) {
        _pendingUnlock.active = false;
        showNotice("Unlock failed",
                   "We couldn't unlock this category. You haven't been charged. Please try again.",
                   "OK", [](bool) {});
        return;
    }
    if (_pendingUnlock.elapsed > 15.f) {
        _pendingUnlock.active = false;
        showNotice("Still saving",
                   "Your unlock is taking longer than usual to save. It will appear once "
                   "your connection recovers.", "OK", [](bool) {});
    }
}

void Game::queueSceneMusic(const std::string& scene) {
    const char* track = (scene == "home" || scene == "leaderboard" || scene == "achievements")
                        ? "audios/home.mp3"
                        : "audios/playlocal.mp3";
    _pendingAction = "music:" + AssetManager::getAudioPath(track);
}

void Game::showDialog(const std::string& title, const std::string& message,
                      std::function<void(bool)> callback,
                      const std::string& confirmLabel,
                      const std::string& cancelLabel) {
    _confirmationDialog.show(title, message, std::move(callback), confirmLabel, cancelLabel);
}

void Game::showNotice(const std::string& title, const std::string& message,
                      const std::string& buttonLabel,
                      std::function<void(bool)> callback) {
    _confirmationDialog.showNotice(title, message, buttonLabel, std::move(callback));
}

void Game::showOfflineDialog(bool force) {
    if (_offlineDialogShown && !force) return;
    _offlineDialogShown = true;
    _confirmationDialog.showChoiceNotice(
            "No Network",
            "You are offline. Continue with Local Play, or retry your connection.",
            "Play Local", "Retry",
            [this](bool playLocal) {
                if (playLocal) {
                    _offlineDialogShown = false;
                    _offlineLocalPlayMode = true;
                    if (_currentScreen == "localplay") return;
                    enterLocalPlay(_home.getCurrentTopic().id, true);
                    return;
                }

                _internetAvailable = Network_isOnline();
                if (_internetAvailable) {
                    _offlineDialogShown = false;
                    _offlineLocalPlayMode = false;
                } else {
                    showOfflineDialog(true);
                }
            });
}

void Game::checkInternetConnection(float dt) {
    _networkCheckTimer -= dt;
    if (_networkCheckTimer > 0.f) return;
    _networkCheckTimer = 0.25f;

    const bool online = Network_isOnline();
    _internetAvailable = online;
    if (online) {
        _offlineLocalPlayMode = false;
        if (_offlineDialogShown) {
            _offlineDialogShown = false;
            _confirmationDialog.dismiss();
        }
        return;
    }

    if (!_offlineLocalPlayMode && !_offlineDialogShown) showOfflineDialog();
}

void Game::enterLocalPlay(const std::string& categoryId, bool enteredOffline) {
    _currentScreen = "localplay";
    _offlineLocalPlayMode = enteredOffline;
    queueSceneMusic(_currentScreen);
    _localPlay.setCategory(categoryId);
    _localPlay.init(_screenW, _screenH);
    _localPlay.onBack = [this]() {
        _internetAvailable = Network_isOnline();
        if (!_internetAvailable) {
            _offlineLocalPlayMode = true;
            showOfflineDialog(true);
            return;
        }
        _offlineLocalPlayMode = false;
        _currentScreen = "home";
        queueSceneMusic(_currentScreen);
        _home.show();
    };
    _localPlay.showDialog = [this](const std::string& title, const std::string& msg,
                                   std::function<void(bool)> cb) {
        showDialog(title, msg, cb);
    };
    _localPlay.show();
}

void Game::update() {
    // PHASE 1 FIX: do not update before init is complete
    if (!_initialized.load(std::memory_order_acquire)) return;

    auto  now = std::chrono::steady_clock::now();
    float dt  = 0.016f;
    if (_tickInitialized) {
        dt = std::chrono::duration<float>(now - _lastTick).count();
        if (dt > 0.1f) dt = 0.1f;
    }
    _lastTick        = now;
    _tickInitialized = true;

    checkInternetConnection(dt);

    // Achievement callbacks arrive on Android's UI thread. Queue them here so
    // the shared dialog is only touched on the game/render thread.
    if (!_confirmationDialog.isVisible()) {
        int unlockedIndex = -1;
        {
            std::lock_guard<std::mutex> lock(_achievementUnlockMutex);
            if (!_pendingAchievementUnlocks.empty()) {
                unlockedIndex = _pendingAchievementUnlocks.front();
                _pendingAchievementUnlocks.erase(_pendingAchievementUnlocks.begin());
            }
        }
        if (unlockedIndex >= 0 && unlockedIndex < 100) {
            const long long milestone = (unlockedIndex + 1LL) * 100LL;
            showNotice("Achievement unlocked!",
                       AchievementsScene::achievementName(unlockedIndex) +
                       "\nYou reached " + std::to_string(milestone) + " points.",
                       "Awesome", [] (bool) {});
        }
    }

    // Keep the leaderboard's in-memory snapshot ready before the user opens it.
    _leaderboard.update(dt);

    if (_currentScreen == "splash") {
        _splashTime += dt;
        // Hand off to the menu once assets are actually loaded (after a short
        // minimum so the intro animation plays), or after a safety cap if the
        // background preload stalls for any reason.
        const float kMinSplash = 1.8f;
        const float kMaxSplash = 30.0f;

        // Hold on the splash while offline. The shared connectivity monitor
        // offers Local Play with cached questions or a retry action.
        if (!_internetAvailable) return;

        bool loaded = AssetManager::preloadComplete();
        bool quizReady = _quizSyncFinished.load(std::memory_order_relaxed);
        if ((loaded && quizReady && _splashTime >= kMinSplash) || _splashTime >= kMaxSplash) {
            _currentScreen = "home";
            queueSceneMusic(_currentScreen);
            _home.show();
        }
        return;
    }

    if (_currentScreen == "home")        _home.update(dt);
    if (_currentScreen == "quickplay")   _quickPlay.update(dt);
    if (_currentScreen == "localplay")   _localPlay.update(dt);
    if (_currentScreen == "onlineplay")  _onlinePlay.update(dt);
    if (_currentScreen == "achievements") _achievements.update(dt);
}

std::string Game::onTouch(float x, float y) {
    if (!_initialized.load(std::memory_order_acquire)) return "";
    // Overlay check first so the confirm dialog stays tappable even on splash
    // (e.g. the no-internet notice).
    bool hasOverlay = hasImGuiOverlay();

    if (hasOverlay) {
        ImGuiManager::getInstance().onTouchMove(x, y);
        return "";
    }
    if (_currentScreen == "splash") return "";

    std::string result;
    if      (_currentScreen == "home")        result = _home.onTouch(x, y);
    else if (_currentScreen == "quickplay")   result = _quickPlay.onTouch(x, y);
    else if (_currentScreen == "localplay")   result = _localPlay.onTouch(x, y);
    else if (_currentScreen == "onlineplay")  result = _onlinePlay.onTouch(x, y);
    else if (_currentScreen == "leaderboard") result = _leaderboard.onTouch(x, y);
    else if (_currentScreen == "achievements") result = _achievements.onTouch(x, y);
    return result;
}

std::string Game::onTouchDown(float x, float y) {
    if (!_initialized.load(std::memory_order_acquire)) return "";
    bool hasOverlay = hasImGuiOverlay();

    if (hasOverlay) {
        ImGuiManager::getInstance().onTouchDown(x, y);
        return "";
    }
    if (_currentScreen == "splash") return "";

    std::string result;
    if      (_currentScreen == "home")        result = _home.onTouchDown(x, y);
    else if (_currentScreen == "quickplay")   result = _quickPlay.onTouchDown(x, y);
    else if (_currentScreen == "localplay")   result = _localPlay.onTouchDown(x, y);
    else if (_currentScreen == "onlineplay")  result = _onlinePlay.onTouchDown(x, y);
    else if (_currentScreen == "leaderboard") result = _leaderboard.onTouchDown(x, y);
    else if (_currentScreen == "achievements") result = _achievements.onTouchDown(x, y);

    return result;
}

std::string Game::onTouchUp(float x, float y) {
    if (!_initialized.load(std::memory_order_acquire)) return "";
    bool hasOverlay = hasImGuiOverlay();

    if (hasOverlay) {
        ImGuiManager::getInstance().onTouchUp(x, y);
        return "";
    }
    if (_currentScreen == "splash") return "";

    std::string result;
    if      (_currentScreen == "home")        result = _home.onTouchUp(x, y);
    else if (_currentScreen == "quickplay")   result = _quickPlay.onTouchUp(x, y);
    else if (_currentScreen == "localplay")   result = _localPlay.onTouchUp(x, y);
    else if (_currentScreen == "onlineplay")  result = _onlinePlay.onTouchUp(x, y);
    else if (_currentScreen == "leaderboard") result = _leaderboard.onTouchUp(x, y);
    else if (_currentScreen == "achievements") result = _achievements.onTouchUp(x, y);
    return result;
}

void Game::onTouchMoved(float x, float y) {
    if (!_initialized.load(std::memory_order_acquire)) return;
    if (_currentScreen == "home") _home.onTouchMoved(x, y);
}

void Game::onRoomCode(const std::string& code) {
    if (_currentScreen == "quickplay")  _quickPlay.onRoomCode(code);
    if (_currentScreen == "onlineplay") _onlinePlay.onRoomCode(code);
}

std::string Game::getRenderCommandsJson() const {
    // PHASE 1 FIX: return empty array before init completes
    if (!_initialized.load(std::memory_order_acquire)) return "[]";

    std::vector<RenderCommand> cmds;
    if      (_currentScreen == "splash")      cmds = getSplashRenderCommands();
    else if (_currentScreen == "home")        cmds = _home.getRenderCommands();
    else if (_currentScreen == "quickplay")   cmds = _quickPlay.getRenderCommands();
    else if (_currentScreen == "localplay")   cmds = _localPlay.getRenderCommands();
    else if (_currentScreen == "onlineplay")  cmds = _onlinePlay.getRenderCommands();
    else if (_currentScreen == "leaderboard") cmds = _leaderboard.getRenderCommands();
    else if (_currentScreen == "achievements") cmds = _achievements.getRenderCommands();
    return Json::arrayToJson(cmds);
}

std::string Game::renderImGui(float dt) {
    // PHASE 1 FIX: don't render ImGui before init completes
    if (!_initialized.load(std::memory_order_acquire)) return "";

    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (!mgr.isInitialized()) return "";

    mgr.newFrame(dt);
    CurrencyFx::getInstance().update(dt);
    // Popup animations tick here (GL thread, real frame delta) rather than on
    // the Canvas thread, so open/close motion is as smooth as the display.
    _home.updatePopups(dt);

    std::string sound;
    if (!_pendingAction.empty()) {
        sound = _pendingAction;
        _pendingAction.clear();
    }
    if (_currentScreen == "splash") {
        int   total = AssetManager::preloadTotal();
        int   done  = AssetManager::preloadDone();
        float assetProgress = total > 0 ? (float)done / (float)total
                                        : (AssetManager::preloadComplete() ? 1.f : 0.f);
        float quizProgress = _quizSyncProgress.load(std::memory_order_relaxed);
        float prog = std::clamp(assetProgress, 0.f, 1.f) * 0.25f +
                     std::clamp(quizProgress, 0.f, 1.f) * 0.75f;
        ttt::drawSplash(_splashTime, (int)_screenW, (int)_screenH, prog);

        if (!_splashSoundQueued) {
            _splashSoundQueued = true;
            sound = AssetManager::getAudioPath("audios/category_nav.mp3");
        }
    }
    if (_currentScreen == "home") {
        std::string s = _home.renderImGui();
        if (!s.empty()) sound = s;
    } else if (_currentScreen == "quickplay") {
        std::string s = _quickPlay.getPendingAudio();
        if (!s.empty()) sound = s;
    } else if (_currentScreen == "localplay") {
        std::string s = _localPlay.getPendingAudio();
        if (!s.empty()) sound = s;
    } else if (_currentScreen == "onlineplay") {
        std::string s = _onlinePlay.renderImGui();
        if (!s.empty()) sound = s;
    }

    if (sound == "action:open_achievements") {
        sound.clear();
        _home.profilePopup.hide();
        _currentScreen = "achievements";
        _achievements.show();
        queueSceneMusic(_currentScreen);
        sound = "action:load_achievements";
    } else if (sound == "action:achievements_back") {
        _achievements.hide();
        _currentScreen = "home";
        _home.profilePopup.show();
        queueSceneMusic(_currentScreen);
        sound = AssetManager::getAudioPath("audios/click.mp3");
    }

    // Intercept the native-only delete-account request: show the app-styled
    // confirm dialog instead of forwarding it to Kotlin. Only on confirm do we
    // queue the real "action:delete_account" for the Kotlin/Firebase layer.
    if (sound == "action:delete_account_confirm") {
        sound.clear();
        showDialog(
            "Delete Account",
            "This permanently deletes your account and all progress. This action cannot be undone.",
            [this](bool confirmed) {
                if (confirmed) _pendingAction = "action:delete_account";
            },
            "Delete", "Cancel");
    }

    if (sound == "action:sign_out_confirm") {
        sound.clear();
        showDialog(
            "Sign Out",
            "Are you sure you want to sign out of your account?",
            [this](bool confirmed) {
                if (confirmed) _pendingAction = "action:sign_out";
            },
            "Sign Out", "Cancel");
    }

    tickPendingUnlock(dt);

    // Retention feedback ("Goal complete!", "Lucky Chest ready!") queued by Engagement
    // when a match finished: show it as stacked toasts near the top of the screen.
    {
        const std::vector<std::string> messages = Engagement::get().takeToasts();
        float toastY = _screenH * 0.16f;
        for (const std::string& message : messages) {
            CurrencyFx::getInstance().toast(message, _screenW * 0.5f, toastY, IM_COL32(255, 221, 116, 255));
            toastY += _screenH * 0.065f;
        }
    }

    std::string dialogSound = _confirmationDialog.render();
    if (!dialogSound.empty()) sound = dialogSound;

    CurrencyFx::getInstance().render();   // flying coins/gems, always on top

    mgr.render();
    return sound;
}

std::vector<RenderCommand> Game::getSplashRenderCommands() const {
    // The splash visuals (title, starfield, real-progress bar) are now drawn
    // with ImGui in renderImGui() via ttt::drawSplash(). The GL render pass
    // only needs to clear to a dark backdrop behind it.
    std::vector<RenderCommand> cmds;
    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = 0; bg.y = 0; bg.w = _screenW; bg.h = _screenH;
    bg.color = 0xFF070914;
    cmds.push_back(bg);
    return cmds;
}

bool Game::hasImGuiOverlay() const {
    if (!_initialized.load(std::memory_order_acquire)) return false;
    bool hasOverlay = _confirmationDialog.isVisible();
    if (_currentScreen == "home") {
        // PHASE 4 FIX: settings popup is now ImGui; include in overlay check
        hasOverlay = hasOverlay ||
                     _home.shopPopup.isVisible         ||
                     _home.profilePopup.isVisible      ||
                     _home.settingsPopup.isVisible     ||
                     _home.rewardPopup.isVisible       ||
                     _home.announcementPopup.isVisible;
    } else if (_currentScreen == "onlineplay") {
        hasOverlay = hasOverlay || _onlinePlay.hasPopup();
    }
    return hasOverlay;
}

void Game::setAchievementsData(const std::string& unlockedMask,
                               const std::string& claimedMask,
                               long long lifetimePoints,
                               bool success) {
    _achievements.setData(unlockedMask, claimedMask, lifetimePoints, success);
}

void Game::onAchievementClaimResult(int index, bool success, bool newlyGranted) {
    _achievements.onClaimResult(index, success, newlyGranted);
}

void Game::onAchievementUnlocked(int index) {
    if (index < 0 || index >= 100) return;
    std::lock_guard<std::mutex> lock(_achievementUnlockMutex);
    _pendingAchievementUnlocks.push_back(index);
}

void Game::setCurrency(int slot, int amount) {
    _home.currencyBar.setMaxAmount(slot, amount);
    // PHASE 7 FIX: also push into ProfileManager so balance is always in sync
    if (slot == 0) {
        int diff = amount - ProfileManager::getInstance().getCoins();
        ProfileManager::getInstance().addCoins(diff);
    } else if (slot == 1) {
        int diff = amount - ProfileManager::getInstance().getGems();
        ProfileManager::getInstance().addGems(diff);
    }
}

int Game::getCurrency(int slot) const {
    // PHASE 7 FIX: was always returning 0
    if (slot == 0) return ProfileManager::getInstance().getCoins();
    if (slot == 1) return ProfileManager::getInstance().getGems();
    return 0;
}

void Game::setAppInfo(const std::string& gameName, const std::string& versionName) {
    _home.settingsPopup.setAppInfo(gameName, versionName);
}

void Game::setQuizSyncProgress(float progress) {
    _quizSyncProgress.store(std::clamp(progress, 0.f, 1.f), std::memory_order_relaxed);
}

void Game::setQuizSyncFinished(bool success) {
    if (success) _quizSyncProgress.store(1.f, std::memory_order_relaxed);
    _quizSyncFinished.store(true, std::memory_order_relaxed);
}
