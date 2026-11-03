#include "SettingsPopUp.h"
#include "engine/imgui/imgui.h"
#include "engine/core/ImGuiManager.h"
#include "PopupMotion.h"
#include "data/profile.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <android/log.h>

#define LOG_TAG "SettingsPopup"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

static bool  s_dragging    = false;
static bool  s_didDrag     = false;
static float s_dragStartY  = 0.f;
static float s_dragStartScroll = 0.f;

static void drawBoldText(ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
    dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
    dl->AddText(p, col, text);
    dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
}

void SettingsPopup::init(float screenW, float screenH) {
    _W = screenW;
    _H = screenH;

    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;
        cfg.SizePixels = 34.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 28.0f; _rowFont   = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }
}

void SettingsPopup::show() {
    isVisible     = true;
    _isClosing    = false;
    _animProgress = 0.f;
    _bgAlpha      = 0.f;
    _currentScale = 0.9f;
    _scrollY      = 0.f;
    s_dragging    = false;
    s_didDrag     = false;
    LOGD("SettingsPopup shown");
}

void SettingsPopup::hide() {
    if (isVisible) _isClosing = true;
    LOGD("SettingsPopup hidden");
}

void SettingsPopup::update(float dt) {
    if (!isVisible) return;
    const float step = std::max(0.f, dt) * 7.f;
    _animProgress = _isClosing ? std::max(0.f, _animProgress - step)
                               : std::min(1.f, _animProgress + step);
    if (_isClosing && _animProgress <= 0.f) {
        isVisible = false;
        _isClosing = false;
        _bgAlpha = 0.f;
        _currentScale = 0.94f;
        return;
    }
    _currentScale = PopupMotion::scale(_animProgress);
    _bgAlpha = PopupMotion::backdrop(_animProgress);
}

void SettingsPopup::ensureTextures() {
    if (_texturesLoaded) return;
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (!mgr.isInitialized()) return;
    _closeTex  = mgr.loadTexture("images/ic_close.png");
    _soundTex  = mgr.loadTexture("images/ic_sound.png");
    _musicTex  = mgr.loadTexture("images/ic_music.png");
    _hapticTex = mgr.loadTexture("images/ic_haptic.png");
    _bellTex   = mgr.loadTexture("images/ic_bell.png");
    _playGamesTex = mgr.loadTexture("images/play_games.png");
    _texturesLoaded = true;
}

bool SettingsPopup::renderToggleRow(ImDrawList* dl,
                                    float rx, float ry, float rw, float rh,
                                    const char* label, bool& value, ImTextureID icon) {
    bool hovered = ImGui::IsMouseHoveringRect(ImVec2(rx, ry), ImVec2(rx + rw, ry + rh));
    dl->AddRectFilled(ImVec2(rx, ry), ImVec2(rx + rw, ry + rh),
                      hovered ? IM_COL32(255,255,255,22) : IM_COL32(255,255,255,10), 6.f);

    float iconSz = rh * 0.50f;
    float iconX  = rx + rw * 0.04f;
    float iconY  = ry + (rh - iconSz) * 0.5f;
    if (icon)
        dl->AddImage(icon, ImVec2(iconX, iconY), ImVec2(iconX + iconSz, iconY + iconSz));

    float sepX = iconX + iconSz + rw * 0.03f;
    dl->AddLine(ImVec2(sepX, ry + rh * 0.22f), ImVec2(sepX, ry + rh * 0.78f),
                IM_COL32(255, 255, 255, 60), 1.5f);

    ImGui::PushFont(_rowFont);
    ImVec2 lsz = ImGui::CalcTextSize(label);
    drawBoldText(dl, ImVec2(sepX + rw * 0.035f, ry + (rh - lsz.y) * 0.5f),
                 label, IM_COL32(255,255,255,255));
    ImGui::PopFont();

    float tW = rw * 0.17f;
    float tH = rh * 0.60f;
    float tX = rx + rw - tW - rw * 0.04f;
    float tY = ry + (rh - tH) * 0.5f;
    float tR = tH * 0.5f;

    ImU32 trackClr = value ? IM_COL32(39,174,96,255) : IM_COL32(70,36,20,255);
    ImU32 thumbClr = IM_COL32(255,255,255,255);
    dl->AddRectFilled(ImVec2(tX, tY), ImVec2(tX + tW, tY + tH), trackClr, tR);

    float thumbSz  = tH * 0.80f;
    float thumbOff = value ? (tW - thumbSz - tH * 0.10f) : (tH * 0.10f);
    dl->AddCircleFilled(ImVec2(tX + thumbOff + thumbSz * 0.5f, tY + tH * 0.5f),
                        thumbSz * 0.5f, thumbClr);

    ImGui::SetCursorScreenPos(ImVec2(rx, ry));
    bool tapped = ImGui::InvisibleButton(label, ImVec2(rw, rh));
    if (tapped && s_didDrag) tapped = false;
    if (tapped) { value = !value; }
    return tapped;
}

std::string SettingsPopup::renderImGui() {
    if (!isVisible) return "";

    ensureTextures();
    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;
        cfg.SizePixels = 34.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 28.0f; _rowFont   = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }
    std::string sound;

    ImGuiIO& io = ImGui::GetIO();

    ImGui::GetBackgroundDrawList()->AddRectFilled(
            ImVec2(0,0), ImVec2(io.DisplaySize.x, io.DisplaySize.y),
            IM_COL32(0,0,0, (int)(_bgAlpha * 220.f)));

    const float popupW  = std::min(_W * 0.68f, _H * 0.85f);
    const float popupH  = _H * 0.90f;
    const float scaledW = popupW * _currentScale;
    const float scaledH = popupH * _currentScale;
    const float popupX  = (_W - scaledW) * 0.5f;
    const float popupY  = (_H - scaledH) * 0.5f + PopupMotion::slideY(_animProgress, _H * 0.025f);
    const float rounding = 10.f;
    const float titleH  = scaledH * 0.11f;

    ImGui::PushStyleColor(ImGuiCol_WindowBg,             IM_COL32(163, 81, 37, 255));
    ImGui::PushStyleColor(ImGuiCol_Border,               IM_COL32(120, 56, 24, 255));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          IM_COL32(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        IM_COL32(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, IM_COL32(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  IM_COL32(0,0,0,0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,   rounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 3.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,    ImVec2(0,0));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,    0.f);

    ImGui::SetNextWindowPos(ImVec2(popupX, popupY));
    ImGui::SetNextWindowSize(ImVec2(scaledW, scaledH));
    ImGui::SetNextWindowBgAlpha(1.f);

    constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoTitleBar  | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove      | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::Begin("##settings_popup", nullptr, kFlags);
    ImGui::BeginDisabled(_isClosing);

    ImDrawList* dl     = ImGui::GetWindowDrawList();
    ImVec2      winPos = ImGui::GetWindowPos();

    dl->AddRect(ImVec2(winPos.x + 4.f, winPos.y + 4.f),
                ImVec2(winPos.x + scaledW - 4.f, winPos.y + scaledH - 4.f),
                IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

    ImGui::PushFont(_titleFont);
    const char* titleStr = "Settings";
    ImVec2 titleSz = ImGui::CalcTextSize(titleStr);
    drawBoldText(dl, ImVec2(winPos.x + (scaledW - titleSz.x) * 0.5f,
                            winPos.y + (titleH - titleSz.y) * 0.5f),
                 titleStr, IM_COL32(255,255,255,255));
    ImGui::PopFont();

    float csz = titleH * 0.62f;
    float csx = winPos.x + scaledW - csz - scaledW * 0.03f;
    float csy = winPos.y + (titleH - csz) * 0.5f;

    ImGui::SetCursorScreenPos(ImVec2(csx, csy));
    bool doClose = ImGui::InvisibleButton("##close_settings", ImVec2(csz, csz));
    bool closeHov = ImGui::IsItemHovered();
    if (_closeTex) {
        dl->AddImage(_closeTex, ImVec2(csx, csy), ImVec2(csx + csz, csy + csz));
    } else {
        ImVec2 cc(csx + csz * 0.5f, csy + csz * 0.5f);
        float cr = csz * 0.5f;
        dl->AddCircleFilled(ImVec2(cc.x, cc.y + 2.f), cr + 1.f, IM_COL32(0,0,0,90), 32);
        dl->AddCircleFilled(cc, cr, IM_COL32(240,240,240,255), 32);
        dl->AddCircleFilled(cc, cr - 2.5f,
                            closeHov ? IM_COL32(240,50,55,255) : IM_COL32(214,28,36,255), 32);
        float x = cr * 0.36f;
        dl->AddLine(ImVec2(cc.x - x, cc.y - x), ImVec2(cc.x + x, cc.y + x), IM_COL32(255,255,255,255), 3.5f);
        dl->AddLine(ImVec2(cc.x + x, cc.y - x), ImVec2(cc.x - x, cc.y + x), IM_COL32(255,255,255,255), 3.5f);
    }

    const float hPad   = scaledW * 0.05f;
    const float childX = hPad * 0.6f;
    const float childW = scaledW - childX * 2.f;
    const float childY = titleH;
    const float childH = scaledH - titleH - scaledH * 0.03f;
    const float innerPad = childW * 0.04f;
    const float rowW   = childW - innerPad * 2.f;
    const float rowH   = scaledH * 0.115f;
    const float gap    = scaledH * 0.014f;

    ImGui::SetCursorScreenPos(ImVec2(winPos.x + childX, winPos.y + childY));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(112, 58, 32, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.f);

    if (ImGui::BeginChild("##settings_scroll", ImVec2(childW, childH),
                          ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar)) {

        ImDrawList* cdl = ImGui::GetWindowDrawList();
        const ImVec2 org = ImGui::GetCursorScreenPos();

        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                                   ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
            if (ImGui::IsMouseClicked(0)) {
                s_dragging        = true;
                s_didDrag         = false;
                s_dragStartY      = io.MousePos.y;
                s_dragStartScroll = ImGui::GetScrollY();
            }
        }
        if (s_dragging && ImGui::IsMouseDown(0)) {
            float deltaY = io.MousePos.y - s_dragStartY;
            if (std::fabs(deltaY) > 10.f) s_didDrag = true;
            if (s_didDrag) {
                float sy = s_dragStartScroll - deltaY;
                sy = std::max(0.f, std::min(sy, ImGui::GetScrollMaxY()));
                ImGui::SetScrollY(sy);
            }
        }
        if (ImGui::IsMouseReleased(0)) {
            s_dragging = false;
        }
        _scrollY = ImGui::GetScrollY();

        float y = gap * 2.f;

        struct Row { const char* label; bool* value;
            std::function<void(bool)>* cb; ImTextureID icon; };
        Row rows[] = {
                { "Sound Effects",  &_sound,         &onSoundChanged,         _soundTex  },
                { "Music",          &_music,         &onMusicChanged,         _musicTex  },
                { "Vibration",      &_vibration,     &onVibrationChanged,     _hapticTex },
                { "Notifications",  &_notifications, &onNotificationsChanged, _bellTex   },
        };

        for (auto& r : rows) {
            if (renderToggleRow(cdl, org.x + innerPad, org.y + y, rowW, rowH, r.label, *r.value, r.icon)) {
                sound = "audios/click.mp3";
                if (r.cb && *r.cb) (*r.cb)(*r.value);
            }
            y += rowH + gap;
        }

        y += gap * 2.f;

        {
            float btnW = childW * 0.80f;
            float btnH = scaledH * 0.105f;
            float btnX = org.x + (childW - btnW) * 0.5f;
            float btnY = org.y + y;
            bool btnHov = ImGui::IsMouseHoveringRect(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH));
            ImU32 btnClr = btnHov ? IM_COL32(52, 152, 219, 255) : IM_COL32(41, 128, 185, 255);

            cdl->AddRectFilled(ImVec2(btnX + 2, btnY + 3), ImVec2(btnX + btnW + 2, btnY + btnH + 3),
                               IM_COL32(0, 0, 0, 60), btnH * 0.3f);
            cdl->AddRectFilled(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH), btnClr, btnH * 0.3f);

            ImGui::PushFont(_btnFont);
            const char* creditsStr = "Credits";
            ImVec2 creditsSz = ImGui::CalcTextSize(creditsStr);
            cdl->AddText(ImVec2(btnX + (btnW - creditsSz.x) * 0.5f, btnY + (btnH - creditsSz.y) * 0.5f),
                         IM_COL32(255, 255, 255, 255), creditsStr);
            ImGui::PopFont();

            ImGui::SetCursorScreenPos(ImVec2(btnX, btnY));
            if (ImGui::InvisibleButton("##settings_credits", ImVec2(btnW, btnH)) && !s_didDrag) {
                hide();
                if (onCredits) onCredits();
                sound = "audios/click.mp3";
            }
            y += btnH + gap * 2.f;
        }

        auto& pm = ProfileManager::getInstance();
        bool  loggedIn = pm.isLoggedIn();
        std::string username = pm.getPlayerName();

        if (!loggedIn) {
            float btnW = childW * 0.80f;
            float btnH = scaledH * 0.105f;
            float btnX = org.x + (childW - btnW) * 0.5f;
            float btnY = org.y + y;

            cdl->AddRectFilled(ImVec2(btnX+2, btnY+3), ImVec2(btnX+btnW+2, btnY+btnH+3), IM_COL32(0,0,0,60), btnH*0.25f);
            const bool btnHov = ImGui::IsMouseHoveringRect(
                    ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH));
            cdl->AddRectFilled(ImVec2(btnX, btnY), ImVec2(btnX+btnW, btnY+btnH),
                               btnHov ? IM_COL32(86, 153, 255, 255) : IM_COL32(66, 133, 244, 255),
                               btnH*0.25f);

            const float logoSize = btnH * 0.58f;
            const float logoX = btnX + btnH * 0.36f;
            const float logoY = btnY + (btnH - logoSize) * 0.5f;
            if (_playGamesTex)
                cdl->AddImage(_playGamesTex, ImVec2(logoX, logoY),
                              ImVec2(logoX + logoSize, logoY + logoSize));

            ImGui::PushFont(_btnFont);
            const char* loginStr = "Sign in with Play Games";
            ImVec2 loginSz = ImGui::CalcTextSize(loginStr);
            const float textLeft = _playGamesTex ? logoX + logoSize + btnH * 0.24f : btnX;
            const float textWidth = btnX + btnW - textLeft;
            drawBoldText(cdl, ImVec2(textLeft + (textWidth - loginSz.x) * 0.5f,
                                     btnY + (btnH - loginSz.y) * 0.5f),
                         loginStr, IM_COL32(255,255,255,255));
            ImGui::PopFont();

            ImGui::SetCursorScreenPos(ImVec2(btnX, btnY));
            if (ImGui::InvisibleButton("##settings_play_games_login", ImVec2(btnW, btnH)) && !s_didDrag) {
                sound = "action:sign_in";
            }
            y += btnH + gap * 2.f;
        } else {
            float btnW = childW * 0.80f;
            float btnH = scaledH * 0.105f;
            float btnX = org.x + (childW - btnW) * 0.5f;
            float btnY = org.y + y;
            bool  btnHov = ImGui::IsMouseHoveringRect(ImVec2(btnX, btnY), ImVec2(btnX+btnW, btnY+btnH));
            ImU32 btnClr = btnHov ? IM_COL32(231,76,60,255) : IM_COL32(192,57,43,255);

            cdl->AddRectFilled(ImVec2(btnX+2,btnY+3), ImVec2(btnX+btnW+2,btnY+btnH+3), IM_COL32(0,0,0,60), btnH*0.3f);
            cdl->AddRectFilled(ImVec2(btnX,btnY), ImVec2(btnX+btnW,btnY+btnH), btnClr, btnH*0.3f);

            ImGui::PushFont(_btnFont);
            const char* outStr = "Sign Out";
            ImVec2 outSz = ImGui::CalcTextSize(outStr);
            cdl->AddText(ImVec2(btnX + (btnW-outSz.x)*0.5f, btnY + (btnH-outSz.y)*0.5f),
                         IM_COL32(255,255,255,255), outStr);

            ImGui::SetCursorScreenPos(ImVec2(btnX, btnY));
            if (ImGui::InvisibleButton("##settings_logout", ImVec2(btnW, btnH)) && !s_didDrag) {
                sound = "action:sign_out";
            }
            y += btnH + gap * 1.5f;

            char line[128];
           // snprintf(line, sizeof(line), "Signed in as: %s", username.c_str());
            ImVec2 lineSz = ImGui::CalcTextSize(line);
            drawBoldText(cdl, ImVec2(org.x + (childW - lineSz.x) * 0.5f, org.y + y),
                         line, IM_COL32(255,255,255,255));
            y += lineSz.y + gap * 1.5f;

            float delW = childW * 0.80f;
            float delH = scaledH * 0.095f;
            float delX = org.x + (childW - delW) * 0.5f;
            float delY = org.y + y;
            bool  delHov = ImGui::IsMouseHoveringRect(ImVec2(delX, delY), ImVec2(delX+delW, delY+delH));
            ImU32 delClr = delHov ? IM_COL32(120,40,40,255) : IM_COL32(70,24,24,255);

            cdl->AddRectFilled(ImVec2(delX+2,delY+3), ImVec2(delX+delW+2,delY+delH+3), IM_COL32(0,0,0,60), delH*0.3f);
            cdl->AddRectFilled(ImVec2(delX,delY), ImVec2(delX+delW,delY+delH), delClr, delH*0.3f);
            cdl->AddRect(ImVec2(delX,delY), ImVec2(delX+delW,delY+delH), IM_COL32(231,76,60,200), delH*0.3f, 0, 1.5f);

            const char* delStr = "Delete Account";
            ImVec2 delSz = ImGui::CalcTextSize(delStr);
            cdl->AddText(ImVec2(delX + (delW-delSz.x)*0.5f, delY + (delH-delSz.y)*0.5f),
                         IM_COL32(255,205,205,255), delStr);
            ImGui::PopFont();

            ImGui::SetCursorScreenPos(ImVec2(delX, delY));
            if (ImGui::InvisibleButton("##settings_delete_account", ImVec2(delW, delH)) && !s_didDrag) {
                sound = "action:delete_account_confirm";
                hide();
            }
            y += delH + gap * 2.f;
        }

        ImGui::PushFont(_btnFont);
        const char* ver = "v1.0.0  |  LinByte Studios";
        ImVec2 verSz = ImGui::CalcTextSize(ver);
        cdl->AddText(ImVec2(org.x + (childW - verSz.x) * 0.5f, org.y + y),
                     IM_COL32(255,225,200,150), ver);
        y += verSz.y + gap * 2.f;
        ImGui::PopFont();

        ImGui::SetCursorPos(ImVec2(0.f, y));
        ImGui::Dummy(ImVec2(1.f, 1.f));
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    dl->AddRect(ImVec2(winPos.x + childX, winPos.y + childY),
                ImVec2(winPos.x + childX + childW, winPos.y + childY + childH),
                IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);

    if (doClose) {
        hide();
        if (onClose) onClose();
        sound = "audios/click.mp3";
    }

    ImGui::EndDisabled();
    ImGui::End();
    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(6);

    return sound;
}
