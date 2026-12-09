#include "Engagement.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <random>
#include <sstream>

#include "jni/currency.h"
#include "data/profile.h"

namespace {

long long nowSeconds() { return static_cast<long long>(std::time(nullptr)); }

std::mt19937& rng() {
    static std::mt19937 gen{std::random_device{}() ^ static_cast<unsigned>(nowSeconds())};
    return gen;
}

int randRange(int lo, int hi) {                      // inclusive
    return std::uniform_int_distribution<int>(lo, hi)(rng());
}

float rand01() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng()); }

std::vector<std::string> split(const std::string& text, char sep) {
    std::vector<std::string> parts;
    std::string current;
    std::istringstream stream(text);
    while (std::getline(stream, current, sep)) parts.push_back(current);
    if (!text.empty() && text.back() == sep) parts.emplace_back();
    return parts;
}

bool toInt(const std::string& s, int& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return false;
    out = static_cast<int>(v);
    return true;
}

} // namespace

Engagement& Engagement::get() {
    static Engagement instance;
    return instance;
}

Engagement::Engagement() {
    _state.day = dayKeyFor(nowSeconds());
    generateQuestsLocked(_state.day);
}

int Engagement::dayKeyFor(long long unixSeconds) {
    std::time_t t = static_cast<std::time_t>(unixSeconds);
    std::tm tmv{};
#if defined(_WIN32)
    gmtime_s(&tmv, &t);
#else
    gmtime_r(&t, &tmv);
#endif
    return (tmv.tm_year + 1900) * 10000 + (tmv.tm_mon + 1) * 100 + tmv.tm_mday;
}

// Goals are a pure function of the date, so every device shows the same ones.
void Engagement::generateQuestsLocked(int day) {
    const int seed = day;
    Quest& answer = _state.quests[0];
    answer = Quest{};
    answer.type   = Answer;
    answer.target = 10 + 5 * (seed % 3);             // 10 / 15 / 20
    answer.coins  = answer.target * 10;              // 100 / 150 / 200

    Quest& play = _state.quests[1];
    play = Quest{};
    play.type   = Play;
    play.target = 2 + (seed / 3) % 3;                // 2 / 3 / 4
    play.coins  = play.target * 60;                  // 120 / 180 / 240

    Quest& win = _state.quests[2];
    win = Quest{};
    win.type   = Win;
    win.target = 1 + (seed / 7) % 2;                 // 1 / 2
    win.coins  = 120 * win.target;
    win.gems   = 1;
}

void Engagement::rolloverLocked(long long now) {
    const int today = dayKeyFor(now);
    if (today == _state.day) return;
    _state.day = today;
    generateQuestsLocked(today);
    _dirty = true;
}

int Engagement::streakNowLocked(long long now) const {
    const int today     = dayKeyFor(now);
    const int yesterday = dayKeyFor(now - 86400);
    if (_state.lastPlayDay == today || _state.lastPlayDay == yesterday) return _state.streak;
    return 0;   // missed a day: the streak is broken
}

std::string Engagement::serializeLocked() const {
    // E1|day|lastPlayDay|streak|chestProgress|chestsOpened|p,c;p,c;p,c
    std::ostringstream out;
    out << "E1|" << _state.day << '|' << _state.lastPlayDay << '|' << _state.streak << '|'
        << _state.chestProgress << '|' << _state.chestsOpened << '|';
    for (int i = 0; i < kQuestCount; ++i) {
        if (i) out << ';';
        out << _state.quests[i].progress << ',' << (_state.quests[i].claimed ? 1 : 0);
    }
    return out.str();
}

bool Engagement::parseLocked(const std::string& blob, State& out) const {
    const std::vector<std::string> f = split(blob, '|');
    if (f.size() != 7 || f[0] != "E1") return false;
    int day, last, streak, chest, opened;
    if (!toInt(f[1], day) || !toInt(f[2], last) || !toInt(f[3], streak) ||
        !toInt(f[4], chest) || !toInt(f[5], opened)) return false;
    const std::vector<std::string> qs = split(f[6], ';');
    if (qs.size() != kQuestCount) return false;

    State parsed;
    parsed.day = day;
    parsed.lastPlayDay = last;
    parsed.streak = std::max(0, streak);
    parsed.chestProgress = std::clamp(chest, 0, kChestTarget);
    parsed.chestsOpened = std::max(0, opened);
    for (int i = 0; i < kQuestCount; ++i) {
        const std::vector<std::string> pc = split(qs[i], ',');
        int progress, claimed;
        if (pc.size() != 2 || !toInt(pc[0], progress) || !toInt(pc[1], claimed)) return false;
        parsed.quests[i].progress = std::max(0, progress);
        parsed.quests[i].claimed  = claimed != 0;
    }
    out = parsed;
    return true;
}

std::string Engagement::serialize() {
    std::lock_guard<std::mutex> lock(_mutex);
    return serializeLocked();
}

bool Engagement::parse(const std::string& blob) {
    std::lock_guard<std::mutex> lock(_mutex);
    State parsed;
    if (!parseLocked(blob, parsed)) return false;
    _state = parsed;
    return true;
}

// Sends the current state to the cloud. Must be called with the lock HELD; it
// releases it before calling into Kotlin (JNI must not run under our mutex).
void Engagement::persistAndUnlock(std::unique_lock<std::mutex>& lock) {
    _dirty = true;
    const std::string blob = serializeLocked();
    const bool changed = blob != _lastSavedBlob;
    _lastSavedBlob = blob;
    lock.unlock();
    if (changed && ProfileManager::getInstance().isLoggedIn()) Engagement_saveToCloud(blob);
}

void Engagement::onMatchFinished(bool won, int correct, int total) {
    (void)total;
    std::unique_lock<std::mutex> lock(_mutex);
    const long long now = nowSeconds();
    rolloverLocked(now);

    const int today = dayKeyFor(now);
    if (_state.lastPlayDay != today) {
        _state.streak = (_state.lastPlayDay == dayKeyFor(now - 86400)) ? _state.streak + 1 : 1;
        _state.lastPlayDay = today;
    }

    for (int i = 0; i < kQuestCount; ++i) {
        Quest& quest = _state.quests[i];
        if (quest.claimed) continue;
        const bool wasComplete = quest.complete();
        switch (quest.type) {
            case Answer: quest.progress += std::max(0, correct); break;
            case Play:   quest.progress += 1;                    break;
            case Win:    quest.progress += won ? 1 : 0;          break;
        }
        quest.progress = std::min(quest.progress, quest.target);
        if (!wasComplete && quest.complete()) _toasts.push_back("Goal complete: " + describe(quest));
    }

    if (_state.chestProgress < kChestTarget) {
        ++_state.chestProgress;
        if (_state.chestProgress == kChestTarget) _toasts.push_back("Lucky Chest ready!");
    }
    persistAndUnlock(lock);
}

void Engagement::onCloudLoaded(const std::string& blob, bool authoritative) {
    std::unique_lock<std::mutex> lock(_mutex);

    if (authoritative && blob.empty()) {            // signed out: reset to a clean slate
        _state = State{};
        _state.day = dayKeyFor(nowSeconds());
        generateQuestsLocked(_state.day);
        _dirty = false;
        _lastSavedBlob.clear();
        return;
    }
    if (blob.empty()) {
        // Cloud has nothing yet. Push any local progress up so it is not lost.
        if (_dirty || _state.streak > 0 || _state.chestProgress > 0) persistAndUnlock(lock);
        return;
    }

    State cloud;
    if (!parseLocked(blob, cloud)) return;          // unreadable: keep local state
    const bool sameAsLocal = (blob == serializeLocked());

    if (_dirty && !authoritative && !sameAsLocal) {
        // Unsaved local progress wins; make sure it gets pushed.
        persistAndUnlock(lock);
        return;
    }
    _state = cloud;
    rolloverLocked(nowSeconds());
    _lastSavedBlob = blob;
    _dirty = false;
}

Engagement::Snapshot Engagement::snapshot() {
    std::lock_guard<std::mutex> lock(_mutex);
    const long long now = nowSeconds();
    rolloverLocked(now);                            // may regenerate goals at midnight (UTC)
    Snapshot snap;
    for (int i = 0; i < kQuestCount; ++i) {
        snap.quests[i] = _state.quests[i];
        if (snap.quests[i].complete() && !snap.quests[i].claimed) ++snap.claimable;
    }
    snap.streak        = streakNowLocked(now);
    snap.chestProgress = _state.chestProgress;
    snap.chestReady    = _state.chestProgress >= kChestTarget;
    snap.chestsOpened  = _state.chestsOpened;
    snap.streakBonus   = 0.1f * std::min(snap.streak, 7);
    if (snap.chestReady) ++snap.claimable;
    return snap;
}

Engagement::Reward Engagement::claimQuest(int index) {
    Reward reward;
    if (index < 0 || index >= kQuestCount) return reward;
    if (!ProfileManager::getInstance().isLoggedIn()) return reward;   // rewards live in the cloud save

    std::unique_lock<std::mutex> lock(_mutex);
    rolloverLocked(nowSeconds());
    Quest& quest = _state.quests[index];
    if (!quest.complete() || quest.claimed) return reward;

    quest.claimed = true;
    reward.ok = true;
    reward.coins = quest.coins;
    reward.gems = quest.gems;
    const std::string key  = std::to_string(_state.day) + ":q" + std::to_string(index);
    const std::string blob = serializeLocked();
    _lastSavedBlob = blob;
    _dirty = true;
    lock.unlock();
    Engagement_claimToCloud(key, reward.coins, reward.gems, blob);
    return reward;
}

Engagement::Reward Engagement::openChest() {
    Reward reward;
    if (!ProfileManager::getInstance().isLoggedIn()) return reward;

    std::unique_lock<std::mutex> lock(_mutex);
    const long long now = nowSeconds();
    rolloverLocked(now);
    if (_state.chestProgress < kChestTarget) return reward;

    const float bonus = 1.f + 0.1f * std::min(streakNowLocked(now), 7);
    const float roll = rand01();
    if (roll < 0.04f) {                       // rare jackpot
        reward.tier = 2;
        reward.coins = static_cast<int>(1500 * bonus);
        reward.gems = 5;
    } else if (roll < 0.22f) {                // gems
        reward.tier = 1;
        reward.gems = randRange(2, 4);
        reward.coins = static_cast<int>(100 * bonus);
    } else {                                  // common
        reward.tier = 0;
        reward.coins = static_cast<int>(randRange(150, 450) * bonus);
    }
    reward.ok = true;

    const std::string key = "chest:" + std::to_string(_state.chestsOpened);
    _state.chestProgress = 0;
    ++_state.chestsOpened;
    const std::string blob = serializeLocked();
    _lastSavedBlob = blob;
    _dirty = true;
    lock.unlock();
    Engagement_claimToCloud(key, reward.coins, reward.gems, blob);
    return reward;
}

std::string Engagement::describe(const Quest& quest) {
    switch (quest.type) {
        case Answer: return "Answer " + std::to_string(quest.target) + " questions correctly";
        case Play:   return "Play " + std::to_string(quest.target) + " matches";
        case Win:    return "Win " + std::to_string(quest.target) + (quest.target == 1 ? " match" : " matches");
    }
    return "";
}

std::string Engagement::nudge() {
    const Snapshot snap = snapshot();
    if (snap.chestReady) return "Your Lucky Chest is ready to open!";
    if (snap.chestProgress == Engagement::kChestTarget - 1) return "1 more match opens your Lucky Chest!";

    // Closest unfinished goal, by fraction complete.
    int best = -1; float bestFrac = -1.f;
    for (int i = 0; i < kQuestCount; ++i) {
        const Quest& q = snap.quests[i];
        if (q.claimed || q.complete()) continue;
        const float frac = static_cast<float>(q.progress) / static_cast<float>(q.target);
        if (frac > bestFrac) { bestFrac = frac; best = i; }
    }
    if (best >= 0 && bestFrac > 0.f) {
        const Quest& q = snap.quests[best];
        const int left = q.target - q.progress;
        const char* unit = q.type == Answer ? (left == 1 ? "answer" : "answers")
                         : q.type == Play   ? (left == 1 ? "match" : "matches")
                                            : (left == 1 ? "win" : "wins");
        return std::to_string(left) + " more " + unit + " to finish a daily goal!";
    }
    if (snap.claimable > 0) return "You have rewards waiting. Tap Goals!";
    if (snap.streak >= 2) return std::to_string(snap.streak) + "-day streak! Keep it alive.";
    return "";
}

std::vector<std::string> Engagement::takeToasts() {
    std::lock_guard<std::mutex> lock(_mutex);
    std::vector<std::string> out;
    out.swap(_toasts);
    return out;
}
