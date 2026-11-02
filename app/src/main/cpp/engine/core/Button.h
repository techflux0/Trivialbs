#pragma once
#include "Types.h"
#include <functional>
#include <string>

class Button {
public:
    Rect        bounds;
    std::string imageName;
    std::string audioName;
    std::string label;
    unsigned int labelColor  = 0xFFFFFFFF;
    unsigned int bgColor     = 0xFF2C3E50;
    int          cornerRadius = 84;
    bool         visible      = true;

    std::function<void()> onClick;

    std::string onTouch(float tx, float ty);

    void addRenderCommands(std::vector<RenderCommand>& cmds) const;
};