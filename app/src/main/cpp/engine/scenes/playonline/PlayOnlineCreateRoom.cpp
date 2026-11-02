#include "PlayOnline.h"
#include "engine/utils/AssetManager.h"
#include "engine/utils/AvatarUtil.h"

#include <algorithm>

void PlayOnlineScene::addCreateRoomOption(std::vector<RenderCommand>& cmds) const {
    addLobbyOption(cmds, _createRoomButton, "Play with your friends");
}

void PlayOnlineScene::addCreateRoomPanel(std::vector<RenderCommand>& cmds) const {
    int dots = (int)(_loadingAnimTime * 2.f) % 4;

        addLabel(cmds, "WAITING FOR PLAYERS" + std::string(dots, '.'),
                 0, _H * 0.155f, _W, _H * 0.06f,
                 0xFFFFD700, (int)(_H * 0.045f), true, 'C');

        RenderCommand codeBg;
        codeBg.type = RenderCommand::RECT;
        codeBg.x = _W * 0.14f; codeBg.y = _H * 0.222f;
        codeBg.w = _W * 0.48f; codeBg.h = _H * 0.05f;
        codeBg.color = 0xFF202943;
        codeBg.cornerRadius = (int)(_H * 0.014f);
        codeBg.shadow = true;
        cmds.push_back(codeBg);
        addLabel(cmds, "ROOM CODE", _W * 0.15f, _H * 0.222f, _W * 0.15f, _H * 0.05f,
                 0xFFB8C7E0, (int)(_H * 0.020f), true, 'L');
        addLabel(cmds, _roomCode.empty() ? "------" : _roomCode,
                 _W * 0.31f, _H * 0.222f, _W * 0.29f, _H * 0.05f,
                 0xFFFFFFFF, (int)(_H * 0.030f), true, 'C');
        addStyledButton(cmds, _copyRoomCodeButton);

        float slotW  = _W * 0.56f;
        float slotH  = _H * 0.11f;
        float slotX  = (_W - slotW) / 2.f;
        float slotGY = _H * 0.012f;
        float sY     = _H * 0.29f;

        for (int i = 0; i < kMaxPlayers; ++i) {
            const PlayerInfo* p = (i < (int)_players.size()) ? &_players[i] : nullptr;
            float y    = sY + i * (slotH + slotGY);
            bool local = p && p->playerNr == _localPlayerNr;

            RenderCommand bg;
            bg.type = RenderCommand::RECT;
            bg.x = slotX; bg.y = y; bg.w = slotW; bg.h = slotH;
            bg.color = p ? (local ? 0xFF2A2A4A : 0xFF1A1A3A) : 0x55202040;
            bg.cornerRadius = (int)(slotH * 0.24f); bg.shadow = p != nullptr;
            cmds.push_back(bg);

            float av  = slotH * 0.70f;
            float avX = slotX + _W * 0.02f;
            float avY = y + (slotH - av) / 2.f;
            RenderCommand avBg;
            avBg.type = RenderCommand::RECT;
            avBg.x = avX; avBg.y = avY; avBg.w = av; avBg.h = av;
            avBg.color = p ? 0xFF3498DB : 0x33FFFFFF; avBg.cornerRadius = (int)(av * 0.5f);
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
                         0xFF0F0F2F, (int)(lb * 0.55f), true, 'C');

                float infoX = avX + av + _W * 0.02f;
                float infoW = slotW - av - _W * 0.06f;
                addLabel(cmds, p->name, infoX, y + slotH * 0.14f, infoW, slotH * 0.40f,
                         local ? 0xFFFFD700 : 0xFFFFFFFF, (int)(_H * 0.028f), true, 'L');
                addLabel(cmds, local ? "You" : "Ready", infoX, y + slotH * 0.56f, infoW, slotH * 0.30f,
                         0xFF27AE60, (int)(_H * 0.021f), false, 'L');
            } else {
                addLabel(cmds, "Searching" + std::string(dots, '.'),
                         avX + av + _W * 0.02f, y, slotW * 0.6f, slotH,
                         0x99FFFFFF, (int)(_H * 0.024f), false, 'L');
            }
        }

        std::string hint = _isHost ? "Press START QUIZ when ready."
                                   : "Waiting for host to start the quiz...";
        float hintY = sY + kMaxPlayers * (slotH + slotGY) + _H * 0.012f;
        addLabel(cmds, hint, _W * 0.05f, std::min(hintY, _H * 0.855f), _W * 0.9f, _H * 0.048f,
                 0xBBFFFFFF, (int)(_H * 0.024f), false, 'C');

        if (_isHost && _playerCount >= 1 && !_gameStarting) {
            addStyledButton(cmds, _startQuizButton);
        }
    
}


void PlayOnlineScene::addCategoryButton(std::vector<RenderCommand>& cmds) const {
    const Rect& b = _categoryButton.bounds;
    if (b.w <= 0 || b.h <= 0) return;

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = b.x; bg.y = b.y; bg.w = b.w; bg.h = b.h;
    bg.color = _categoryButton.bgColor;
    bg.cornerRadius = _categoryButton.cornerRadius;
    bg.shadow = true;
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
