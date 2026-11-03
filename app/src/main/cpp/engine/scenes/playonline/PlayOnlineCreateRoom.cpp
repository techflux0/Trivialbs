#include "PlayOnline.h"
#include "engine/utils/AssetManager.h"
#include "engine/utils/AvatarUtil.h"

#include <algorithm>

void PlayOnlineScene::addCreateRoomOption(std::vector<RenderCommand>& cmds) const {
    addLobbyOption(cmds, _createRoomButton, "Play with your friends");
}

void PlayOnlineScene::addCreateRoomPanel(std::vector<RenderCommand>& cmds) const {
    int dots = (int)(_loadingAnimTime * 2.f) % 4;

    addLabel(cmds, "Waiting for Players" + std::string(dots, '.'),
             0, _H * 0.155f, _W, _H * 0.06f,
             0xFFFFFFFF, (int)(_H * 0.045f), true, 'C');

    float slotW  = _W * 0.56f;
    float slotH  = _H * 0.115f;
    float slotX  = (_W - slotW) / 2.f;
    float slotGY = _H * 0.014f;
    float sY     = _H * 0.24f;

    const float codeY = _H * 0.762f;
    const float codeH = _H * 0.075f;
    const float codeW = slotW * 0.68f;

    RenderCommand panel;
    panel.type = RenderCommand::RECT;
    panel.x = slotX - _W * 0.02f; panel.y = sY - _H * 0.012f;
    panel.w = slotW + _W * 0.04f;
    panel.h = (codeY + codeH + _H * 0.014f) - (sY - _H * 0.012f);
    panel.color = 0xFF783818; panel.cornerRadius = (int)(_H * 0.014f);
    panel.shadow = true;
    cmds.push_back(panel);

    for (int i = 0; i < kMaxPlayers; ++i) {
        const PlayerInfo* p = (i < (int)_players.size()) ? &_players[i] : nullptr;
        float y    = sY + i * (slotH + slotGY);
        bool local = p && p->playerNr == _localPlayerNr;

        RenderCommand bg;
        bg.type = RenderCommand::RECT;
        bg.x = slotX; bg.y = y; bg.w = slotW; bg.h = slotH;
        bg.color = p ? (local ? 0xFF8A4A1E : 0xFF703A20) : 0x55462414;
        bg.cornerRadius = (int)(slotH * 0.24f);
        cmds.push_back(bg);

        float av  = slotH * 0.72f;
        float avX = slotX + _W * 0.02f;
        float avY = y + (slotH - av) / 2.f;
        RenderCommand avBg;
        avBg.type = RenderCommand::RECT;
        avBg.x = avX; avBg.y = avY; avBg.w = av; avBg.h = av;
        avBg.color = p ? 0xFFF4C468 : 0x33FFFFFF; avBg.cornerRadius = (int)(av * 0.5f);
        cmds.push_back(avBg);

        if (p) {
            RenderCommand avatar;
            AvatarUtil::fillAvatarImage(avatar,
                                        AvatarUtil::resolvePlayerSource(p->avatarUrl, local), avX, avY, av);
            cmds.push_back(avatar);

            float lb = av * 0.42f;
            float bx = avX + av - lb * 0.55f, by = avY + av - lb * 0.55f;
            RenderCommand badge;
            badge.type = RenderCommand::RECT;
            badge.x = bx; badge.y = by; badge.w = lb; badge.h = lb;
            badge.color = 0xFFFFD700; badge.cornerRadius = (int)(lb * 0.5f);
            cmds.push_back(badge);
            addLabel(cmds, std::to_string(p->level), bx, by, lb, lb,
                     0xFF462414, (int)(lb * 0.6f), true, 'C');

            float infoX = avX + av + _W * 0.02f;
            float infoW = slotW - av - _W * 0.06f;
            addLabel(cmds, p->name, infoX, y + slotH * 0.10f, infoW, slotH * 0.44f,
                     local ? 0xFFFFD700 : 0xFFFFFFFF, (int)(_H * 0.036f), true, 'L');
            addLabel(cmds, local ? "You" : "Ready", infoX, y + slotH * 0.54f, infoW, slotH * 0.36f,
                     0xFF2ECC71, (int)(_H * 0.029f), true, 'L');
        } else {
            addLabel(cmds, "Searching" + std::string(dots, '.'),
                     avX + av + _W * 0.02f, y, slotW * 0.6f, slotH,
                     0xCCFFE8D0, (int)(_H * 0.031f), true, 'L');
        }
    }

    const float edge = std::max(2.f, _H * 0.004f);
    RenderCommand codeFrame;
    codeFrame.type = RenderCommand::RECT;
    codeFrame.x = slotX; codeFrame.y = codeY;
    codeFrame.w = codeW; codeFrame.h = codeH;
    codeFrame.color = 0xFF562A16;
    codeFrame.cornerRadius = (int)(_H * 0.018f);
    cmds.push_back(codeFrame);

    RenderCommand codeBg;
    codeBg.type = RenderCommand::RECT;
    codeBg.x = slotX + edge * 0.5f; codeBg.y = codeY + edge * 0.5f;
    codeBg.w = codeW - edge; codeBg.h = codeH - edge;
    codeBg.color = 0xFF5E2E18;
    codeBg.cornerRadius = (int)(_H * 0.015f);
    cmds.push_back(codeBg);

    addLabel(cmds, "Room Code", slotX + codeW * 0.04f, codeY, codeW * 0.38f, codeH,
             0xFFFFE8D0, (int)(_H * 0.028f), true, 'L');
    addLabel(cmds, _roomCode.empty() ? "------" : _roomCode,
             slotX + codeW * 0.42f, codeY, codeW * 0.56f, codeH,
             0xFFFFFFFF, (int)(_H * 0.042f), true, 'C');

    addStyledButton(cmds, _copyRoomCodeButton);

    std::string hint = _isHost ? "Press START QUIZ when ready."
                               : "Waiting for host to start the quiz...";
    addLabel(cmds, hint, _W * 0.05f, _H * 0.865f, _W * 0.9f, _H * 0.05f,
             0xFFFFFFFF, (int)(_H * 0.028f), true, 'C');

    if (_isHost && _playerCount >= 1 && !_gameStarting) {
        addStyledButton(cmds, _startQuizButton);
    }
}

void PlayOnlineScene::addCategoryButton(std::vector<RenderCommand>& cmds) const {
    const Rect& b = _categoryButton.bounds;
    if (b.w <= 0 || b.h <= 0) return;

    const float edge = std::max(2.f, _H * 0.004f);
    RenderCommand frame;
    frame.type = RenderCommand::RECT;
    frame.x = b.x; frame.y = b.y; frame.w = b.w; frame.h = b.h;
    frame.color = 0xFF783818;
    frame.cornerRadius = _categoryButton.cornerRadius;
    frame.shadow = true;
    cmds.push_back(frame);

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = b.x + edge; bg.y = b.y + edge; bg.w = b.w - edge * 2.f; bg.h = b.h - edge * 2.f;
    bg.color = 0xFF703A20;
    bg.cornerRadius = std::max(0, _categoryButton.cornerRadius - (int)edge);
    cmds.push_back(bg);

    std::string catName = "Random Mix";
    if (_selectedCategoryIndex >= 0 && _selectedCategoryIndex < (int)_categoryIds.size())
        catName = _categoryIds[_selectedCategoryIndex];
    addLabel(cmds, "Category: " + catName, b.x + b.w * 0.06f, b.y, b.w * 0.82f, b.h,
             0xFFFFFFFF, (int)(b.h * 0.38f), true, 'L');

    RenderCommand arrow;
    arrow.type = RenderCommand::IMAGE;
    arrow.name = "ic_dropdown";
    arrow.imagePath = AssetManager::getImagePath("images/ic_dropdown.png");
    float as = b.h * 0.5f;
    arrow.x = b.x + b.w - as - b.h * 0.2f;
    arrow.y = b.y + (b.h - as) * 0.5f;
    arrow.w = as; arrow.h = as;
    cmds.push_back(arrow);
}