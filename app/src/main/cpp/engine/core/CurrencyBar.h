#pragma once
#include "Types.h"
#include <functional>
#include <string>
#include <vector>

struct CurrencySlot {
    std::string iconName;
    std::string label;
    int         maxAmount    = 0;
    bool        showFraction = false;

    std::string plusImageName;
    std::string plusAudio = "audios/click.mp3";

    Rect containerRect;
    Rect iconRect;
    Rect textRect;
    Rect plusRect;

    std::function<void()> onPlus;
};

class CurrencyBar {
public:
    Rect                      bounds;
    std::vector<CurrencySlot> slots;

    Rect        profileSection;

    std::string title = "TRIVIA PRO";
    Rect        titleRect;

    Rect        settingsIcon;
    Rect        announcementIcon;

    std::function<void()> onProfileClick;
    std::function<void()> onSettingsClick;
    std::function<void()> onAnnouncementClick;

    void        init(float screenW, float screenH);
    std::string onTouch(float tx, float ty);
    void        addRenderCommands(std::vector<RenderCommand>& cmds) const;

    void setMaxAmount(int slotIndex, int maxAmount);

private:
    static int responsiveTextSize(int baseSize, const std::string& text);
};