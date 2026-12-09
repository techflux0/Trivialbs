#pragma once
//
// GoalsPopup - "Daily Goals": three rotating goals, the Lucky Chest and the play
// streak (see Engagement). Pure ImGui, Unity-style pop animation, constant fonts.
//
#include <string>

class GoalsPopup {
public:
    bool isVisible = false;

    void show();
    void hide();
    // Draw the popup. Returns an audio asset name (relative, e.g. "audios/click.mp3") or "".
    std::string renderImGui();

private:
    float _anim    = 0.f;
    bool  _closing = false;
    float _clock   = 0.f;
    float _press[8] = {0, 0, 0, 0, 0, 0, 0, 0};   // close, chest, goals 0..2

    struct Reveal {
        bool  active = false;
        float t      = 0.f;
        int   coins  = 0;
        int   gems   = 0;
        int   tier   = 0;
    } _reveal;
};
