// engine/core/Button.cpp
#include "Button.h"
#include "../utils/AssetManager.h"

std::string Button::onTouch(float tx, float ty) {
    if (!visible) return "";
    if (bounds.contains(tx, ty)) {
        if (onClick) onClick();
        return audioName;
    }
    return "";
}

void Button::addRenderCommands(std::vector<RenderCommand>& cmds) const {
    if (!visible) return;

    const float bx = bounds.x, by = bounds.y;
    const float bw = bounds.w, bh = bounds.h;

    if ((bgColor >> 24) != 0x00) {
        RenderCommand bg;
        bg.type         = RenderCommand::RECT;
        bg.x = bx; bg.y = by; bg.w = bw; bg.h = bh;
        bg.color        = bgColor;
        bg.cornerRadius = cornerRadius;
        bg.shadow       = true;
        bg.shadowDx     = 0.f;
        bg.shadowDy     = 6.f;
        bg.shadowBlur   = 20.f;
        bg.shadowColor  = 0x55000000;
        cmds.push_back(bg);
    }

    // ── 2. Icon — left side, vertically centred ────────────────────────
    float iconSz  = bh * 0.58f;                        // icon size
    float iconPad = bh * 0.20f;                        // gap from left edge
    float iconX   = bx + iconPad;
    float iconY   = by + (bh - iconSz) / 2.f;         // vertically centred

    if (!imageName.empty()) {
        RenderCommand img;
        img.type = RenderCommand::IMAGE;
        img.name = imageName;
        img.x = iconX; img.y = iconY;
        img.w = iconSz; img.h = iconSz;
        img.imagePath = AssetManager::getImagePath(imageName);  // ← ADD THIS
        cmds.push_back(img);
    }

    // ── 3. Label — fills remaining space to the right of the icon ──────
    if (!label.empty()) {
        float txtX = iconX + iconSz + iconPad * 0.8f; // small gap after icon
        float txtW = bx + bw - txtX - iconPad;        // right padding
        float txtH = bh;

        RenderCommand txt;
        txt.type     = RenderCommand::TEXT;
        txt.name     = label;
        txt.x = txtX; txt.y = by;
        txt.w = txtW; txt.h = txtH;
        txt.textSize = static_cast<int>(bh * 0.42f);
        txt.color    = labelColor;
        txt.bold     = true;
        txt.align    = 'L';
        cmds.push_back(txt);
    }
}