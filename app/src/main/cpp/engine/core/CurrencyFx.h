#pragma once
// Lightweight global currency animation overlay.
// Renders flying coin/gem sprites and floating toast text on the ImGui
// foreground draw list, so it always sits on top of every scene & popup.
//
// Realtime balances are already driven by ProfileManager (read live every
// frame by CurrencyBar) — this only adds the juicy feedback on top:
//   • burst()  -> a shower of coins/gems that arc toward the top bar
//   • toast()  -> a short floating message (e.g. "Not enough gems!")
#include "engine/imgui/imgui.h"
#include <string>
#include <vector>
#include <atomic>
#include <mutex>

class CurrencyFx {
public:
    static CurrencyFx& getInstance();

    // kind: 0 = coin, 1 = gem
    void setTarget(int kind, float x, float y);     // where the bar slot lives
    void burst(int kind, float fromX, float fromY, int count);
    // Save the originating tap for a later asynchronous billing callback.
    void setQueuedBurstOrigin(float x, float y);
    // Thread-safe: queue a burst from another thread (e.g. JNI billing callback).
    // Uses the most recently saved button tap as its origin when available.
    void requestBurst(int kind, int count);
    void toast(const std::string& text, float x, float y, ImU32 color);
    // Safe to call from JNI / Firebase callbacks running off the render thread.
    void requestXpAward(int xpAdded, int levelsGained, int level,
                        int currentXp, int xpToNextLevel);
    void requestLeaderboardOvertake(int placesPassed, int newRank);

    void update(float dt);
    void render();   // draws onto ImGui foreground draw list

private:
    CurrencyFx() = default;
    CurrencyFx(const CurrencyFx&)            = delete;
    CurrencyFx& operator=(const CurrencyFx&) = delete;

    struct Particle {
        int   kind  = 0;
        float sx = 0, sy = 0;   // start point
        float cx = 0, cy = 0;   // bezier control point (gives the arc)
        float ex = 0, ey = 0;   // end point (bar slot)
        float t  = 0.f;         // progress (<0 = staggered delay)
        float speed = 1.f;      // 1 / duration
        float size  = 32.f;
    };
    struct Toast {
        std::string text;
        float x = 0, y = 0;
        float life = 0.f, maxLife = 1.f;
        ImU32 color = IM_COL32_WHITE;
    };
    struct PendingEvent {
        int type = 0; // 0 = XP, 1 = leaderboard overtake
        int amount = 0;
        int levels = 0;
        int level = 1;
        int currentXp = 0;
        int xpToNext = 1000;
    };
    struct Confetti {
        float x = 0.f, y = 0.f, vx = 0.f, vy = 0.f, rotation = 0.f;
        float size = 10.f, life = 0.f;
        ImU32 color = IM_COL32_WHITE;
    };

    std::vector<Particle> _particles;
    std::vector<Toast>    _toasts;
    std::mutex _eventMutex;
    std::vector<PendingEvent> _pendingEvents;
    std::vector<Confetti> _confetti;
    float _xpLife = 0.f;
    int _xpAdded = 0, _xpLevel = 1, _xpCurrent = 0, _xpRequired = 1000;
    float _xpFromRatio = 0.f, _xpAnim = 1.f;
    float _levelUpLife = 0.f;
    int _levelUpLevel = 1, _levelUpCount = 1;
    float _rankLife = 0.f;
    int _rankPlaces = 0, _rankValue = 0;

    float _coinTX = -1.f, _coinTY = -1.f;
    float _gemTX  = -1.f, _gemTY  = -1.f;
    float _coinPulse = 0.f, _gemPulse = 0.f;  // landing ripple, decays to 0
    float _dispW = 720.f;                      // last known screen size
    float _dispH = 1280.f;

    // Cross-thread burst requests (drained on the render thread in update()).
    std::atomic<int> _queuedCoin{0};
    std::atomic<int> _queuedGem{0};
    std::atomic<float> _queuedSourceX{-1.f};
    std::atomic<float> _queuedSourceY{-1.f};

    bool        _texLoaded = false;
    ImTextureID _coinTex   = (ImTextureID)0;
    ImTextureID _gemTex    = (ImTextureID)0;
    void ensureTextures();
};
