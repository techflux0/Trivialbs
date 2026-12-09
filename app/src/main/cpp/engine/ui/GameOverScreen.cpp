#include "GameOverScreen.h"
#include "engine/utils/AssetManager.h"
#include "engine/core/Engagement.h"

#include <algorithm>
#include <string>

namespace {

    void addLabel(std::vector<RenderCommand>& commands, const std::string& text,
                  float x, float y, float w, float h, unsigned int color,
                  int size, bool bold, char align = 'C') {
        RenderCommand label;
        label.type = RenderCommand::TEXT;
        label.name = text;
        label.x = x;
        label.y = y;
        label.w = w;
        label.h = h;
        label.textSize = size;
        label.color = color;
        label.bold = bold;
        label.align = align;
        commands.push_back(label);
    }

    void addReward(std::vector<RenderCommand>& commands, const std::string& iconAsset,
                   const std::string& text, unsigned int color, float areaX, float areaY,
                   float areaW, float areaH, float screenW, float screenH) {
        const int textSize = static_cast<int>(screenH * 0.034f);
        const float iconSize = areaH * 0.66f;
        const float gap = screenW * 0.006f;
        const float availableTextW = std::max(0.f, areaW - iconSize - gap);
        const float estimatedTextW = std::min(availableTextW,
                static_cast<float>(text.size()) * textSize * 0.58f);
        const float groupW = iconSize + gap + estimatedTextW;
        const float groupX = areaX + (areaW - groupW) * 0.5f;

        RenderCommand icon;
        icon.type = RenderCommand::IMAGE;
        icon.name = iconAsset;
        icon.imagePath = AssetManager::getImagePath(iconAsset);
        icon.x = groupX;
        icon.y = areaY + (areaH - iconSize) * 0.5f;
        icon.w = iconSize;
        icon.h = iconSize;
        commands.push_back(icon);

        addLabel(commands, text, groupX + iconSize + gap, areaY, estimatedTextW, areaH,
                 color, textSize, true, 'L');
    }

    void addRect(std::vector<RenderCommand>& commands, float x, float y, float w, float h,
                 unsigned int color, int radius) {
        RenderCommand r;
        r.type = RenderCommand::RECT;
        r.x = x;
        r.y = y;
        r.w = w;
        r.h = h;
        r.color = color;
        r.cornerRadius = radius;
        commands.push_back(r);
    }

}

void GameOverScreen::append(std::vector<RenderCommand>& commands, float screenW, float screenH,
                            const GameOverScreenData& data) {
    addRect(commands, 0.f, 0.f, screenW, screenH, 0xCC000000, 0);

    const float cardW = std::min(screenW * 0.62f, screenH * 0.95f);
    const float cardH = screenH * 0.66f;
    const float cardX = (screenW - cardW) * 0.5f;
    const float cardY = (screenH - cardH) * 0.5f;
    const int cardRadius = static_cast<int>(screenH * 0.014f);

    RenderCommand frame;
    frame.type = RenderCommand::RECT;
    frame.x = cardX;
    frame.y = cardY;
    frame.w = cardW;
    frame.h = cardH;
    frame.color = 0xFF783818;
    frame.cornerRadius = cardRadius;
    frame.shadow = true;
    frame.shadowDy = 12.f;
    frame.shadowBlur = 24.f;
    frame.shadowColor = 0x88000000;
    commands.push_back(frame);

    const float frameInset = std::max(2.f, screenH * 0.004f);
    addRect(commands, cardX + frameInset, cardY + frameInset,
            cardW - frameInset * 2.f, cardH - frameInset * 2.f,
            0xFFA35125, std::max(0, cardRadius - static_cast<int>(frameInset)));

    const float edge = frameInset * 2.f;
    addRect(commands, cardX + edge, cardY + edge, cardW - edge * 2.f, cardH - edge * 2.f,
            0x22FFC890, std::max(0, cardRadius - static_cast<int>(edge)));
    addRect(commands, cardX + edge + 1.5f, cardY + edge + 1.5f,
            cardW - edge * 2.f - 3.f, cardH - edge * 2.f - 3.f,
            0xFFA35125, std::max(0, cardRadius - static_cast<int>(edge)));

    addLabel(commands, data.title,
             cardX, cardY + cardH * 0.025f, cardW, cardH * 0.15f,
             data.won ? 0xFFFFD700 : 0xFFFFFFFF,
             static_cast<int>(screenH * 0.058f), true);

    const float insetX = cardX + cardW * 0.05f;
    const float insetY = cardY + cardH * 0.30f;
    const float insetW = cardW * 0.90f;
    const float insetH = cardH * 0.50f;
    addRect(commands, insetX - 1.5f, insetY - 1.5f, insetW + 3.f, insetH + 3.f,
            0xFF562A16, static_cast<int>(screenH * 0.010f));
    addRect(commands, insetX, insetY, insetW, insetH,
            0xFF703A20, static_cast<int>(screenH * 0.009f));

    const float starSize = cardH * 0.085f;
    const float starGap = starSize * 0.35f;
    const float starsWidth = 3.f * starSize + 2.f * starGap;
    const float starX = cardX + (cardW - starsWidth) * 0.5f;
    const float starY = cardY + cardH * 0.185f;
    const int stars = std::clamp(data.stars, 0, 3);
    for (int i = 0; i < 3; ++i) {
        addRect(commands, starX + i * (starSize + starGap), starY, starSize, starSize,
                (i < stars) ? 0xFFFFD700 : 0x55462414,
                static_cast<int>(starSize * 0.5f));
    }

    addLabel(commands, data.primaryText,
             insetX, insetY + insetH * 0.06f, insetW, insetH * 0.26f,
             data.primaryColor, static_cast<int>(screenH * 0.042f), true);
    addLabel(commands, data.secondaryText,
             insetX, insetY + insetH * 0.34f, insetW, insetH * 0.22f,
             data.secondaryColor, static_cast<int>(screenH * 0.036f), true);

    const float rewardY = insetY + insetH * 0.64f;
    const float rewardH = insetH * 0.28f;
    const float halfW = insetW * 0.5f;
    addReward(commands, "images/ic_gold.png",
              "+" + std::to_string(data.coinsEarned) + " Coins", 0xFFFFC107,
              insetX, rewardY, halfW - insetW * 0.02f, rewardH, screenW, screenH);
    addReward(commands, "images/ic_coin.png",
              "+" + std::to_string(data.gemsEarned) + " Gems", 0xFF7EC8F0,
              insetX + halfW + insetW * 0.02f, rewardY,
              halfW - insetW * 0.02f, rewardH, screenW, screenH);

    // "Just one more" hook: point at whatever is closest to paying off (a daily goal,
    // the Lucky Chest, the streak). Falls back to the plain prompt when nothing is close.
    const std::string nudge = Engagement::get().nudge();
    if (!nudge.empty()) {
        addLabel(commands, nudge,
                 cardX, cardY + cardH * 0.815f, cardW, cardH * 0.08f,
                 0xFFFFD700, static_cast<int>(screenH * 0.031f), true);
        addLabel(commands, "Tap anywhere to continue",
                 cardX, cardY + cardH * 0.90f, cardW, cardH * 0.07f,
                 0xCCFFFFFF, static_cast<int>(screenH * 0.024f), true);
    } else {
        addLabel(commands, "Tap anywhere to continue",
                 cardX, cardY + cardH * 0.84f, cardW, cardH * 0.12f,
                 0xFFFFFFFF, static_cast<int>(screenH * 0.030f), true);
    }
}
