#include "Credits.h"
#include "engine/input/InputManager.h"
#include "../utils/AssetManager.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

void CreditsScene::init(float W, float H) {
    _W = W;
    _H = H;
    setupCredits();

    const float btnSize = _H * 0.08f;
    backButton.imageName    = "images/ic_prev.png";
    backButton.audioName    = "audios/click.mp3";
    backButton.bgColor      = 0x00000000;
    backButton.cornerRadius = static_cast<int>(btnSize * 0.5f);
    backButton.bounds       = {_W * 0.03f, _H * 0.02f, btnSize, btnSize};
    backButton.onClick      = [this]() { if (onBack) onBack(); };

    _autoScrollSpeed = _H * 0.045f;
}

void CreditsScene::setupCredits() {
    _sections.clear();

    _sections.push_back({"LINBYTE STUDIOS", {}});

    _sections.push_back({"GAME DIRECTOR", {
            {"Flux", "Creative Direction", "images/ic_avatar.png"},
    }});

    _sections.push_back({"PROGRAMMING", {
            {"Flux", "Lead Engineer", "images/ic_avatar.png"},
            {"LinByte Team", "Gameplay Systems", "images/ic_avatar.png"},
    }});

    _sections.push_back({"ART & GRAPHICS", {
            {"LinByte Art", "UI / Illustration", "images/ic_avatar.png"},
            {"LinByte Art", "Character & Icons", "images/ic_avatar.png"},
    }});

    _sections.push_back({"SOUND & MUSIC", {
            {"LinByte Audio", "SFX Design", "images/ic_avatar.png"},
            {"LinByte Audio", "Music Composition", "images/ic_avatar.png"},
    }});

    _sections.push_back({"QUALITY & OPERATIONS", {
            {"LinByte QA", "Testing & Balance", "images/ic_avatar.png"},
    }});

    _sections.push_back({"SPECIAL THANKS", {
            {"Our Players", "For playing Trivia", "images/ic_avatar.png"},
            {"Photon", "Realtime Multiplayer", "images/ic_avatar.png"},
            {"Firebase", "Cloud Services", "images/ic_avatar.png"},
    }});

    _sections.push_back({"THANK YOU FOR PLAYING", {}});

    _contentHeight = 0.f;
    _contentHeight += _H * 0.10f;
    for (const auto& section : _sections) {
        _contentHeight += _H * 0.055f;
        _contentHeight += static_cast<float>(section.members.size()) * rowHeight();
        _contentHeight += _H * 0.02f;
    }
    _contentHeight += _H * 0.35f;
    _maxScroll = std::max(0.f, _contentHeight - contentH());
}

float CreditsScene::rowHeight() const {
    return _H * 0.11f;
}

float CreditsScene::contentY() const {
    return _H * 0.16f;
}

float CreditsScene::contentH() const {
    return _H * 0.84f;
}

void CreditsScene::show() {
    isVisible = true;
    _scrollOffset = 0.f;
    _userScrolling = false;
    _scrollIdleTimer = 0.f;
    InputManager::getInstance().setScrollTarget(this);
}

void CreditsScene::hide() {
    isVisible = false;
    InputManager::getInstance().clearScrollTarget();
}

void CreditsScene::update(float dt) {
    if (!isVisible) return;

    if (_userScrolling) {
        _scrollIdleTimer += dt;
        if (_scrollIdleTimer >= 2.5f) {
            _userScrolling = false;
            _scrollIdleTimer = 0.f;
        }
    } else {
        _scrollOffset += _autoScrollSpeed * dt;
        if (_scrollOffset > _maxScroll) {
            _scrollOffset = 0.f;
        }
    }
}

void CreditsScene::onScroll(float dy) {
    if (!isVisible) return;
    _userScrolling = true;
    _scrollIdleTimer = 0.f;
    _scrollOffset = std::max(0.f, std::min(_scrollOffset + dy * 0.8f, _maxScroll));
}

std::string CreditsScene::onTouch(float tx, float ty) {
    if (!isVisible) return "";
    std::string audio = backButton.onTouch(tx, ty);
    if (!audio.empty()) return AssetManager::getAudioPath(audio);
    return "";
}

std::vector<RenderCommand> CreditsScene::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    if (!isVisible) return cmds;

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = 0; bg.y = 0; bg.w = _W; bg.h = _H;
    bg.color = 0xFF0A0A1A;
    cmds.push_back(bg);

    const float titleH = _H * 0.10f;
    RenderCommand titleBar;
    titleBar.type = RenderCommand::RECT;
    titleBar.x = 0; titleBar.y = 0;
    titleBar.w = _W; titleBar.h = titleH;
    titleBar.color = 0xCC1A1A3A;
    cmds.push_back(titleBar);

    RenderCommand title;
    title.type = RenderCommand::TEXT;
    title.name = "CREDITS";
    title.x = 0; title.y = titleH * 0.18f;
    title.w = _W; title.h = titleH * 0.65f;
    title.textSize = static_cast<int>(_H * 0.050f);
    title.color = 0xFFFFD700;
    title.bold = true;
    title.align = 'C';
    cmds.push_back(title);

    const float btnSize = _H * 0.08f;
    RenderCommand backIcon;
    backIcon.type = RenderCommand::IMAGE;
    backIcon.name = "ic_prev";
    backIcon.imagePath = AssetManager::getImagePath("images/ic_prev.png");
    backIcon.x = _W * 0.03f; backIcon.y = _H * 0.02f;
    backIcon.w = btnSize; backIcon.h = btnSize;
    cmds.push_back(backIcon);

    const float cY = contentY();
    const float cH = contentH();
    const float rowH = rowHeight();
    float y = cY - _scrollOffset;

    auto addText = [&](const std::string& text, float x, float ty, float w, float h,
                       unsigned int color, int size, bool bold, char align) {
        RenderCommand t;
        t.type = RenderCommand::TEXT;
        t.name = text;
        t.x = x; t.y = ty; t.w = w; t.h = h;
        t.textSize = size;
        t.color = color;
        t.bold = bold;
        t.align = align;
        cmds.push_back(t);
    };

    y += _H * 0.04f;
    for (const auto& section : _sections) {
        if (y + _H * 0.05f > cY && y < cY + cH) {
            addText(section.title, _W * 0.08f, y, _W * 0.84f, _H * 0.05f,
                    0xFFFFD700, static_cast<int>(_H * 0.034f), true, 'C');
        }
        y += _H * 0.055f;

        for (const auto& member : section.members) {
            if (y + rowH > cY && y < cY + cH) {
                const float avatarSz = rowH * 0.72f;
                const float avatarX = _W * 0.12f;
                const float avatarY = y + (rowH - avatarSz) * 0.5f;

                RenderCommand avatarBg;
                avatarBg.type = RenderCommand::RECT;
                avatarBg.x = avatarX; avatarBg.y = avatarY;
                avatarBg.w = avatarSz; avatarBg.h = avatarSz;
                avatarBg.color = 0xFF2A2A4A;
                avatarBg.cornerRadius = static_cast<int>(avatarSz * 0.5f);
                cmds.push_back(avatarBg);

                RenderCommand avatar;
                avatar.type = RenderCommand::IMAGE;
                avatar.name = member.avatarAsset;
                avatar.imagePath = AssetManager::getImagePath(member.avatarAsset);
                avatar.x = avatarX + avatarSz * 0.08f;
                avatar.y = avatarY + avatarSz * 0.08f;
                avatar.w = avatarSz * 0.84f;
                avatar.h = avatarSz * 0.84f;
                cmds.push_back(avatar);

                const float infoX = avatarX + avatarSz + _W * 0.04f;
                const float infoW = _W * 0.72f;
                addText(member.name, infoX, y + rowH * 0.12f, infoW, rowH * 0.40f,
                        0xFFFFFFFF, static_cast<int>(_H * 0.030f), true, 'L');
                addText(member.role, infoX, y + rowH * 0.52f, infoW, rowH * 0.34f,
                        0xBBFFFFFF, static_cast<int>(_H * 0.024f), false, 'L');
            }
            y += rowH;
        }
        y += _H * 0.02f;
    }

    if (y + _H * 0.08f > cY && y < cY + cH) {
        addText("© LinByte Studios", _W * 0.1f, y, _W * 0.8f, _H * 0.05f,
                0x88FFFFFF, static_cast<int>(_H * 0.026f), false, 'C');
    }

    return cmds;
}
