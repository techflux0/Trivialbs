#pragma once
#include "engine/models/PlayerInfo.h"
#include <string>
#include <vector>
#include <ctime>

namespace BotSim {

inline const std::vector<std::string>& namePool() {
    static const std::vector<std::string> kNames = {
        "Alex", "Bella", "Carlos", "Diana", "Ethan", "Fatima",
        "Gabe", "Hana", "Ivan", "Jade", "Kofi", "Lina",
        "Marco", "Nadia", "Omar", "Priya", "Quinn", "Rosa",
        "Sam", "Tariq", "Uma", "Vince", "Wendy", "Zane"
    };
    return kNames;
}

inline unsigned& rngState() {
    static unsigned s = static_cast<unsigned>(std::time(nullptr)) ^ 0x9E3779B9u;
    return s;
}
inline unsigned nextRand() {
    unsigned& s = rngState();
    s = s * 1664525u + 1013904223u;
    return s;
}

inline int randRange(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + static_cast<int>(nextRand() % static_cast<unsigned>(hi - lo + 1));
}
inline float randFloat(float lo, float hi) {
    if (hi <= lo) return lo;
    float t = static_cast<float>(nextRand() % 10000u) / 10000.f;
    return lo + (hi - lo) * t;
}

inline bool isBot(int playerNr) { return playerNr < 0; }

inline std::vector<PlayerInfo> spawnBots(int count, int startNr = -1) {
    std::vector<PlayerInfo> bots;
    std::vector<std::string> names = namePool();
    for (int i = 0; i < count && !names.empty(); ++i) {
        int idx = randRange(0, static_cast<int>(names.size()) - 1);
        PlayerInfo b;
        b.playerNr  = startNr - i;
        b.name      = names[idx];
        b.level     = randRange(1, 35);
        b.score     = 0;
        b.isReady   = true;
        b.avatarUrl = "";
        names.erase(names.begin() + idx);
        bots.push_back(b);
    }
    return bots;
}

}
