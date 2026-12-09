#include "engine/imgui/imgui.h"
#include "engine/ui/UIFonts.h"
#include "Profile.h"
#include "engine/core/ImGuiManager.h"
#include "PopupMotion.h"
#include "engine/utils/AvatarUtil.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

static void drawBoldText(ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
    dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
    dl->AddText(p, col, text);
    dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
}

void ImGuiProfilePopup::init(float screenW, float screenH) {
    _W = screenW;
    _H = screenH;
    ensureFonts();
}

void ImGuiProfilePopup::show() {
    isVisible = true;
    _isClosing = false;
    _animProgress = 0.f;
    _bgAlpha = 0.f;
    _currentScale = 0.9f;
    _pulseAnim = 0.f;
    _scrollY = 0.f;
    _isDragging = false;
}

void ImGuiProfilePopup::hide() {
    if (isVisible) _isClosing = true;
}

void ImGuiProfilePopup::update(float dt) {
    if (!isVisible) return;
    const float step = std::max(0.f, dt) * (_isClosing ? PopupMotion::kCloseSpeed : PopupMotion::kOpenSpeed);
    _animProgress = _isClosing ? std::max(0.f, _animProgress - step)
                               : std::min(1.f, _animProgress + step);
    if (_isClosing && _animProgress <= 0.f) {
        isVisible = false;
        _isClosing = false;
        _isDragging = false;
        _bgAlpha = 0.f;
        _currentScale = 0.94f;
        return;
    }
    _bgAlpha = PopupMotion::backdrop(_animProgress);
    _currentScale = PopupMotion::scale(_animProgress, _isClosing);
    _pulseAnim += dt * 4.f;
    if (_pulseAnim > 6.2831853f) _pulseAnim -= 6.2831853f;
}

void ImGuiProfilePopup::ensureFonts() {
    // Fonts come from UIFonts (single source of truth); refreshed every call so a
        // rebuilt ImGui context can never leave a dangling ImFont*.
        _titleFont = UIFonts::get(35.0f);
        _textFont = UIFonts::get(24.0f);
        _btnFont = UIFonts::get(20.0f);
}

std::string ImGuiProfilePopup::renderImGui() {
    if (!isVisible) return "";
    ensureFonts();

    std::string sound;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::GetBackgroundDrawList()->AddRectFilled(
            ImVec2(0.f, 0.f),
            ImVec2(io.DisplaySize.x, io.DisplaySize.y),
            IM_COL32(0, 0, 0, static_cast<int>(_bgAlpha * 220.f)));

    const float popupW   = _W * 0.44f;
    const float popupH   = _H * 0.88f;
    const float scaledW  = popupW * _currentScale;
    const float scaledH  = popupH * _currentScale;
    const float popupX   = (_W - scaledW) * 0.5f;
    const float popupY   = (_H - scaledH) * 0.5f + PopupMotion::slideY(_animProgress, _H * 0.025f);
    const float titleH   = scaledH * 0.12f;
    const float rounding = 10.f;

    ImGui::PushStyleColor(ImGuiCol_WindowBg,             IM_COL32(163,  81,  37, 255));
    ImGui::PushStyleColor(ImGuiCol_Border,               IM_COL32(120,  56,  24, 255));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          IM_COL32(  0,   0,   0,   0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        IM_COL32(  0,   0,   0,   0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, IM_COL32(  0,   0,   0,   0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  IM_COL32(  0,   0,   0,   0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,    rounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,  3.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,     ImVec2(0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,     0.f);

    ImGui::SetNextWindowPos(ImVec2(popupX, popupY));
    ImGui::SetNextWindowSize(ImVec2(scaledW, scaledH));
    ImGui::SetNextWindowBgAlpha(1.f);

    constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoTitleBar      |
            ImGuiWindowFlags_NoResize        |
            ImGuiWindowFlags_NoMove          |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar     |
            ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::Begin("##profile_popup", nullptr, kFlags);
    ImGui::BeginDisabled(_isClosing);
    {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList*  dl     = ImGui::GetWindowDrawList();

        dl->AddRect(ImVec2(winPos.x + 4.f, winPos.y + 4.f),
                    ImVec2(winPos.x + scaledW - 4.f, winPos.y + scaledH - 4.f),
                    IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

        ImGui::PushFont(_titleFont);
        const char*  titleStr = "My Profile";
        const ImVec2 titleSz  = ImGui::CalcTextSize(titleStr);
        drawBoldText(dl, ImVec2(winPos.x + (scaledW - titleSz.x) * 0.5f,
                                winPos.y + (titleH  - titleSz.y) * 0.5f),
                     titleStr, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

        const float csz = titleH * 0.62f;
        const float csx = winPos.x + scaledW - csz - scaledW * 0.03f;
        const float csy = winPos.y + (titleH - csz) * 0.5f;

        ImGui::SetCursorScreenPos(ImVec2(csx, csy));
        const bool doClose  = ImGui::InvisibleButton("##close_prof", ImVec2(csz, csz));
        const bool closeHov = ImGui::IsItemHovered();

        ImTextureID closeTex = ImGuiManager::getInstance().loadTexture("images/ic_close.png");
        if (closeTex) {
            dl->AddImage(closeTex, ImVec2(csx, csy), ImVec2(csx + csz, csy + csz));
        } else {
            const ImVec2 cc(csx + csz * 0.5f, csy + csz * 0.5f);
            const float cr = csz * 0.5f;
            dl->AddCircleFilled(ImVec2(cc.x, cc.y + 2.f), cr + 1.f, IM_COL32(0, 0, 0, 90), 32);
            dl->AddCircleFilled(cc, cr, IM_COL32(240, 240, 240, 255), 32);
            dl->AddCircleFilled(cc, cr - 2.5f,
                                closeHov ? IM_COL32(240, 50, 55, 255) : IM_COL32(214, 28, 36, 255), 32);
            const float x = cr * 0.36f;
            dl->AddLine(ImVec2(cc.x - x, cc.y - x), ImVec2(cc.x + x, cc.y + x), IM_COL32(255, 255, 255, 255), 3.5f);
            dl->AddLine(ImVec2(cc.x + x, cc.y - x), ImVec2(cc.x - x, cc.y + x), IM_COL32(255, 255, 255, 255), 3.5f);
        }

        if (doClose) {
            sound = "audios/click.mp3";
            hide();
            if (onClose) onClose();
        }

        auto& pm = ProfileManager::getInstance();
        const bool loggedIn = pm.isLoggedIn();
        const std::string pName = pm.getPlayerName();
        const int pLevel  = pm.getLevel();
        const int pExp    = pm.getExp();
        const int pMaxExp = pm.getMaxExp();

        struct Stat { const char* label; char value[32]; ImU32 color; };
        Stat stats[4];
        stats[0].label = "GAMES PLAYED"; stats[0].color = IM_COL32(52, 152, 219, 255);
        std::snprintf(stats[0].value, sizeof(stats[0].value), "%d", pm.getTotalGames());
        stats[1].label = "TOTAL WINS";   stats[1].color = IM_COL32(39, 174, 96, 255);
        std::snprintf(stats[1].value, sizeof(stats[1].value), "%d", pm.getTotalWins());
        stats[2].label = "BEST STREAK";  stats[2].color = IM_COL32(230, 126, 34, 255);
        std::snprintf(stats[2].value, sizeof(stats[2].value), "%d", pm.getBestStreak());
        stats[3].label = "GLOBAL RANK";  stats[3].color = IM_COL32(231, 76, 60, 255);
        std::snprintf(stats[3].value, sizeof(stats[3].value), "%d", pm.getGlobalRank());

        const float hPad   = popupW * 0.03f;
        const float availW = scaledW - hPad * 2.f;
        const float childY = titleH;
        const float childH = scaledH - titleH - scaledH * 0.03f;

        ImGui::SetCursorScreenPos(ImVec2(winPos.x + hPad, winPos.y + childY));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(112, 58, 32, 255));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.f);

        if (ImGui::BeginChild("##profile_scroll", ImVec2(availW, childH),
                              ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar)) {

            ImDrawList* cdl = ImGui::GetWindowDrawList();

            if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                                       ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
                if (ImGui::IsMouseClicked(0)) {
                    _isDragging       = true;
                    _dragStartY       = ImGui::GetIO().MousePos.y;
                    _dragStartScrollY = _scrollY;
                }
                if (ImGui::IsMouseDragging(0) && _isDragging) {
                    float deltaY = ImGui::GetIO().MousePos.y - _dragStartY;
                    _scrollY = _dragStartScrollY - deltaY;
                    _scrollY = std::max(0.f, std::min(_scrollY, ImGui::GetScrollMaxY()));
                    ImGui::SetScrollY(_scrollY);
                }
                if (ImGui::IsMouseReleased(0)) {
                    _isDragging = false;
                }
            }
            if (!_isDragging) {
                _scrollY = ImGui::GetScrollY();
            }

            ImGui::SetCursorPos(ImVec2(0.f, 0.f));
            const ImVec2 o = ImGui::GetCursorScreenPos();

            const float topPad   = scaledH * 0.03f;
            const float innerPad = availW * 0.05f;
            const float contentW = availW - innerPad * 2.f;

            const float avatarSz = std::min(availW * 0.34f, scaledH * 0.20f);
            const float avatarX  = o.x + (availW - avatarSz) * 0.5f;
            const float avatarY  = o.y + topPad;

            const float glowScale = 1.0f + 0.06f * std::sin(_pulseAnim);
            const float glowSz    = avatarSz * glowScale + 8.f;
            cdl->AddRectFilled(ImVec2(avatarX + (avatarSz - glowSz) * 0.5f, avatarY + (avatarSz - glowSz) * 0.5f),
                               ImVec2(avatarX + (avatarSz + glowSz) * 0.5f, avatarY + (avatarSz + glowSz) * 0.5f),
                               IM_COL32(255, 200, 120, 68), glowSz * 0.5f);
            cdl->AddRectFilled(ImVec2(avatarX, avatarY), ImVec2(avatarX + avatarSz, avatarY + avatarSz),
                               IM_COL32(70, 36, 20, 255), avatarSz * 0.5f);

            ImTextureID avTex = ImGuiManager::getInstance().loadTexture(AvatarUtil::resolveLocalSource());
            if (avTex) {
                cdl->AddImageRounded(avTex, ImVec2(avatarX, avatarY),
                                     ImVec2(avatarX + avatarSz, avatarY + avatarSz),
                                     ImVec2(0.f, 0.f), ImVec2(1.f, 1.f),
                                     IM_COL32(255, 255, 255, 255), avatarSz * 0.5f);
            }

            const float badgeSz = avatarSz * 0.38f;
            const float badgeX  = avatarX + avatarSz - badgeSz * 0.6f;
            const float badgeY  = avatarY + avatarSz - badgeSz * 0.6f;
            cdl->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeSz, badgeY + badgeSz),
                               IM_COL32(255, 215, 0, 255), badgeSz * 0.5f);
            cdl->AddRect(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeSz, badgeY + badgeSz),
                         IM_COL32(86, 42, 22, 255), badgeSz * 0.5f, 0, 2.f);

            char lvlStr[16];
            std::snprintf(lvlStr, sizeof(lvlStr), "%d", pLevel);
            ImFont* lvlFont = _textFont;
            ImGui::PushFont(lvlFont);
            ImVec2 lvlSz = ImGui::CalcTextSize(lvlStr);
            ImGui::PopFont();
            if (lvlSz.x > badgeSz * 0.8f) {
                lvlFont = _btnFont;
                ImGui::PushFont(lvlFont);
                lvlSz = ImGui::CalcTextSize(lvlStr);
                ImGui::PopFont();
            }
            ImGui::PushFont(lvlFont);
            cdl->AddText(ImVec2(badgeX + (badgeSz - lvlSz.x) * 0.5f, badgeY + (badgeSz - lvlSz.y) * 0.5f),
                         IM_COL32(86, 42, 22, 255), lvlStr);
            ImGui::PopFont();

            ImFont* nameFont = _titleFont;
            ImGui::PushFont(nameFont);
            ImVec2 nameSz = ImGui::CalcTextSize(pName.c_str());
            ImGui::PopFont();
            if (nameSz.x > availW * 0.92f) {
                nameFont = _textFont;
                ImGui::PushFont(nameFont);
                nameSz = ImGui::CalcTextSize(pName.c_str());
                ImGui::PopFont();
            }
            const float nameY = avatarY + avatarSz + scaledH * 0.02f;
            ImGui::PushFont(nameFont);
            drawBoldText(cdl, ImVec2(o.x + (availW - nameSz.x) * 0.5f, nameY),
                         pName.c_str(), IM_COL32(255, 255, 255, 255));
            ImGui::PopFont();

            const float xpW = availW * 0.80f;
            const float xpH = scaledH * 0.028f;
            const float xpX = o.x + (availW - xpW) * 0.5f;
            const float xpY = nameY + nameSz.y + scaledH * 0.015f;

            cdl->AddRectFilled(ImVec2(xpX, xpY), ImVec2(xpX + xpW, xpY + xpH),
                               IM_COL32(70, 36, 20, 255), xpH * 0.5f);
            const float xpFill = xpW * std::min(1.f, static_cast<float>(pExp) /
                                                     static_cast<float>(pMaxExp > 0 ? pMaxExp : 1));
            if (xpFill > 0.f) {
                cdl->AddRectFilled(ImVec2(xpX, xpY), ImVec2(xpX + xpFill, xpY + xpH),
                                   IM_COL32(255, 215, 0, 255), xpH * 0.5f);
            }

            ImGui::PushFont(_textFont);
            char xpStr[48];
            std::snprintf(xpStr, sizeof(xpStr), "EXP %d / %d", pExp, pMaxExp);
            const ImVec2 xpSz    = ImGui::CalcTextSize(xpStr);
            const float  xpTextY = xpY + xpH + scaledH * 0.01f;
            drawBoldText(cdl, ImVec2(o.x + (availW - xpSz.x) * 0.5f, xpTextY),
                         xpStr, IM_COL32(255, 255, 255, 255));
            ImGui::PopFont();

            const float rowH   = scaledH * 0.11f;
            const float rowGap = scaledH * 0.02f;
            const float statsY = xpTextY + xpSz.y + scaledH * 0.035f;

            for (int i = 0; i < 4; ++i) {
                const float rx = o.x + innerPad;
                const float ry = statsY + i * (rowH + rowGap);

                cdl->AddRectFilled(ImVec2(rx, ry), ImVec2(rx + contentW, ry + rowH),
                                   IM_COL32(86, 42, 22, 255), 6.f);
                cdl->AddRect(ImVec2(rx, ry), ImVec2(rx + contentW, ry + rowH),
                             IM_COL32(60, 28, 16, 255), 6.f, 0, 1.5f);

                ImGui::PushFont(_textFont);
                const ImVec2 lblSz = ImGui::CalcTextSize(stats[i].label);
                drawBoldText(cdl, ImVec2(rx + contentW * 0.05f, ry + (rowH - lblSz.y) * 0.5f),
                             stats[i].label, IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();

                const float sq  = rowH * 0.78f;
                const float sqX = rx + contentW - sq - contentW * 0.04f;
                const float sqY = ry + (rowH - sq) * 0.5f;
                const float sqR = sq * 0.24f;

                cdl->AddRectFilled(ImVec2(sqX + 2.f, sqY + 3.f), ImVec2(sqX + sq + 2.f, sqY + sq + 3.f),
                                   IM_COL32(0, 0, 0, 90), sqR);
                cdl->AddRectFilled(ImVec2(sqX, sqY), ImVec2(sqX + sq, sqY + sq), stats[i].color, sqR);
                cdl->AddRectFilled(ImVec2(sqX, sqY + sq * 0.5f), ImVec2(sqX + sq, sqY + sq),
                                   IM_COL32(0, 0, 0, 55), sqR, ImDrawFlags_RoundCornersBottom);
                cdl->AddRectFilled(ImVec2(sqX + sq * 0.10f, sqY + sq * 0.07f),
                                   ImVec2(sqX + sq * 0.90f, sqY + sq * 0.38f),
                                   IM_COL32(255, 255, 255, 45), sqR * 0.7f);
                cdl->AddRect(ImVec2(sqX, sqY), ImVec2(sqX + sq, sqY + sq),
                             IM_COL32(255, 255, 255, 110), sqR, 0, 1.5f);

                ImFont* valFont = _titleFont;
                ImGui::PushFont(valFont);
                ImVec2 valSz = ImGui::CalcTextSize(stats[i].value);
                ImGui::PopFont();
                if (valSz.x > sq * 0.84f) {
                    valFont = _textFont;
                    ImGui::PushFont(valFont);
                    valSz = ImGui::CalcTextSize(stats[i].value);
                    ImGui::PopFont();
                }
                if (valSz.x > sq * 0.84f) {
                    valFont = _btnFont;
                    ImGui::PushFont(valFont);
                    valSz = ImGui::CalcTextSize(stats[i].value);
                    ImGui::PopFont();
                }
                ImGui::PushFont(valFont);
                drawBoldText(cdl, ImVec2(sqX + (sq - valSz.x) * 0.5f, sqY + (sq - valSz.y) * 0.5f),
                             stats[i].value, IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();
            }

            const float btnH = scaledH * 0.12f;
            const float btnY = statsY + 4.f * (rowH + rowGap) + scaledH * 0.01f;

            auto drawProfileAction = [&](const char* id, const char* label, float y,
                                         ImU32 color, ImU32 hoverColor,
                                         ImTextureID icon) {
                const float btnW = contentW;
                const float btnX = o.x + innerPad;
                const bool hovered = ImGui::IsMouseHoveringRect(
                        ImVec2(btnX, y), ImVec2(btnX + btnW, y + btnH));
                cdl->AddRectFilled(ImVec2(btnX + 2.f, y + 3.f),
                                   ImVec2(btnX + btnW + 2.f, y + btnH + 3.f),
                                   IM_COL32(0, 0, 0, 80), btnH * 0.4f);
                cdl->AddRectFilled(ImVec2(btnX, y), ImVec2(btnX + btnW, y + btnH),
                                   hovered ? hoverColor : color, btnH * 0.4f);
                const float logoSize = btnH * 0.58f;
                const float logoX = btnX + btnH * 0.36f;
                const float logoY = y + (btnH - logoSize) * 0.5f;
                if (icon)
                    cdl->AddImage(icon, ImVec2(logoX, logoY),
                                  ImVec2(logoX + logoSize, logoY + logoSize));
                ImGui::PushFont(_textFont);
                const ImVec2 labelSize = ImGui::CalcTextSize(label);
                const float textLeft = icon ? logoX + logoSize + btnH * 0.24f : btnX;
                const float textWidth = btnX + btnW - textLeft;
                drawBoldText(cdl, ImVec2(textLeft + (textWidth - labelSize.x) * 0.5f,
                                         y + (btnH - labelSize.y) * 0.5f),
                             label, IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();
                ImGui::SetCursorScreenPos(ImVec2(btnX, y));
                ImGui::PushID(id);
                const bool clicked = ImGui::InvisibleButton("##profile_action", ImVec2(btnW, btnH));
                ImGui::PopID();
                return clicked;
            };

            float contentH;
            if (!loggedIn) {
                const ImTextureID playGamesTex = ImGuiManager::getInstance().loadTexture("images/play_games.png");
                if (drawProfileAction("play_games_sign_in", "SIGN IN WITH PLAY GAMES", btnY,
                                      IM_COL32(66, 133, 244, 255), IM_COL32(86, 153, 255, 255),
                                      playGamesTex)) {
                    sound = "action:sign_in";
                }
                contentH = (btnY + btnH - o.y) + topPad;
            } else {
                const float actionGap = scaledH * 0.012f;
                const float achievementsY = btnY;
                if (drawProfileAction("profile_achievements", "ACHIEVEMENTS",
                                      achievementsY,
                                      IM_COL32(196, 142, 38, 255),
                                      IM_COL32(220, 166, 58, 255),
                                      (ImTextureID)0)) {
                    sound = "action:open_achievements";
                }
                const float logoutY = achievementsY + btnH + actionGap;
                if (drawProfileAction("profile_sign_out", "SIGN OUT", logoutY,
                                      IM_COL32(231, 76, 60, 255), IM_COL32(241, 90, 73, 255),
                                      (ImTextureID)0)) {
                    sound = "action:sign_out_confirm";
                }
                contentH = (logoutY + btnH - o.y) + topPad;
            }

            ImGui::SetCursorPos(ImVec2(0.f, contentH));
            ImGui::Dummy(ImVec2(1.f, 1.f));
        }
        ImGui::EndChild();

        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        dl->AddRect(ImVec2(winPos.x + hPad, winPos.y + childY),
                    ImVec2(winPos.x + hPad + availW, winPos.y + childY + childH),
                    IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);
    }
    ImGui::EndDisabled();
    ImGui::End();

    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(6);

    return sound;
}
