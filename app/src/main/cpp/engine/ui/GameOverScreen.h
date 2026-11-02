#pragma once

#include "engine/core/Types.h"

#include <string>
#include <vector>

struct GameOverScreenData {
    bool won = false;
    int stars = 0;
    std::string title;
    std::string primaryText;
    std::string secondaryText;
    unsigned int primaryColor = 0xFFFFFFFF;
    unsigned int secondaryColor = 0xFFFFE8D0;
    int coinsEarned = 0;
    int gemsEarned = 0;
};

// Shared game-over panel renderer. Scenes own input behavior and provide the
// result copy and reward values through GameOverScreenData.
class GameOverScreen {
public:
    static void append(std::vector<RenderCommand>& commands, float screenW, float screenH,
                       const GameOverScreenData& data);
};
