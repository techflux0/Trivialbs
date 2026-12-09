//
// Engagement - the retention loop: daily goals, Lucky Chest, play streak.
//
//  * 3 daily goals that rotate by calendar day (answer N, play N, win N).
//  * A Lucky Chest that fills by one for every finished match (any mode).
//    Opening it rolls a variable reward (coins / gems / rare jackpot).
//  * A play streak (consecutive days with a finished match) that boosts the chest.
//  * A one-line "nudge" for the game-over screen that points at whatever is
//    closest to paying off, to make the next match feel like a no-brainer.
//
// State persists in the cloud save as one opaque string (PlayerData.engagement).
// Rewards are paid by Kotlin in a single atomic, de-duplicated commit.
// All methods are thread-safe: events arrive from the Canvas, JNI and GL threads.
//
#pragma once

#include <mutex>
#include <string>
#include <vector>

class Engagement {
public:
    static constexpr int kQuestCount  = 3;
    static constexpr int kChestTarget = 3;   // matches needed per chest

    enum QuestType { Answer = 0, Play = 1, Win = 2 };

    struct Quest {
        QuestType type     = Answer;
        int       target   = 1;
        int       progress = 0;
        bool      claimed  = false;
        int       coins    = 0;
        int       gems     = 0;
        bool complete() const { return progress >= target; }
    };

    struct Snapshot {
        Quest quests[kQuestCount];
        int   streak        = 0;
        int   chestProgress = 0;
        bool  chestReady    = false;
        int   claimable     = 0;     // finished goals + (chest ready ? 1 : 0)
        int   chestsOpened  = 0;
        float streakBonus   = 0.f;   // e.g. 0.3 = +30% chest coins
    };

    struct Reward {
        bool ok    = false;
        int  coins = 0;
        int  gems  = 0;
        int  tier  = 0;              // 0 = common, 1 = gems, 2 = jackpot
    };

    static Engagement& get();

    // Called once per finished match from Currency_awardQuizProgress.
    void onMatchFinished(bool won, int correct, int total);

    // JNI: the cloud save was (re)loaded. `authoritative` overrides unsaved local progress.
    void onCloudLoaded(const std::string& blob, bool authoritative);

    Snapshot snapshot();
    Reward   claimQuest(int index);
    Reward   openChest();

    // Text helpers for the UI.
    static std::string describe(const Quest& quest);

    // "1 more win finishes a goal!" - empty when nothing is close.
    std::string nudge();

    // Queue of short messages ("Goal complete!") for the UI to toast; drains the queue.
    std::vector<std::string> takeToasts();

    // Pure helpers, exposed for testing.
    static int  dayKeyFor(long long unixSeconds);
    std::string serialize();                  // lock-free callers only
    bool        parse(const std::string& blob);

private:
    Engagement();

    struct State {
        int   day          = 0;
        int   lastPlayDay  = 0;
        int   streak       = 0;
        int   chestProgress= 0;
        int   chestsOpened = 0;
        Quest quests[kQuestCount];
    };

    void  rolloverLocked(long long now);
    void  generateQuestsLocked(int day);
    std::string serializeLocked() const;
    bool  parseLocked(const std::string& blob, State& out) const;
    int   streakNowLocked(long long now) const;
    void  persistAndUnlock(std::unique_lock<std::mutex>& lock);

    std::mutex   _mutex;
    State        _state;
    bool         _dirty = false;       // local progress not yet acknowledged by the cloud
    std::string  _lastSavedBlob;
    std::vector<std::string> _toasts;
};
