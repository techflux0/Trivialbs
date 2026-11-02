#pragma once
#include <string>

struct PlayerInfo {
    int playerNr = 0;
    std::string name;
    std::string avatarUrl;
    int level = 1;
    int score = 0;
    bool isReady = true;
};
