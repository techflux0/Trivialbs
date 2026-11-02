#include "StarterPack.h"
#include "engine/core/ImGuiManager.h"
#include "jni/billing.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

static void drawBoldText(ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
    dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
    dl->AddText(p, col, text);
    dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
}

void StarterPackPopup::init(float screenW, float screenH) {
    _W = screenW;
    _H = screenH;

    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;

        cfg.SizePixels = 35.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _textFont  = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 20.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }
}

void StarterPackPopup::show() {
    isVisible = true;
    _animProgress = 0.f;
    _bgAlpha = 0.f;
    _currentScale = 0.9f;
    _pulseAnim = 0.f;
}

void StarterPackPopup::hide() { isVisible = false; }

void StarterPackPopup::update(float dt) {
    if (!isVisible) return;
    _animProgress = std::min(1.f, _animProgress + dt * 8.f);
    _bgAlpha = std::min(0.92f, _bgAlpha + dt * 12.f);
    _currentScale = 0.9f + (1.f - std::pow(1.f - _animProgress, 3.f)) * 0.1f;
    _pulseAnim += dt * 4.f;
    if (_pulseAnim > 6.2831853f) _pulseAnim -= 6.2831853f;
}

void StarterPackPopup::ensureFontsAndTextures() {
    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;
        cfg.SizePixels = 35.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _textFont  = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 20.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }
    if (!_texLoaded && ImGuiManager::getInstance().isInitialized()) {
        ImGuiManager& mgr = ImGuiManager::getInstance();
        _closeTex   = mgr.loadTexture("images/ic_close.png");
        _gemTex     = mgr.loadTexture("images/ic_coin.png");
        _coinTex    = mgr.loadTexture("images/ic_gold.png");
        _hintTex    = mgr.loadTexture("images/ic_hint.png");
        _starterTex = mgr.loadTexture("images/ic_starter.png");
        _texLoaded = true;
    }
}

std::string StarterPackPopup::renderImGui() {
    if (!isVisible) return "";
    ensureFontsAndTextures();

    std::string sound;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::GetBackgroundDrawList()->AddRectFilled(
            ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, (int)(_bgAlpha * 220.f)));

    const float popupW  = std::min(_W * 0.60f, _H * 1.0f);
    const float popupH  = _H * 0.92f;
    const float scaledW = popupW * _currentScale;
    const float scaledH = popupH * _currentScale;
    const float popupX  = (_W - scaledW) * 0.5f;
    const float popupY  = (_H - scaledH) * 0.5f;
    const float rounding = 10.f;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(163, 81, 37, 255));
    ImGui::PushStyleColor(ImGuiCol_Border,   IM_COL32(120, 56, 24, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, rounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 3.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));

    ImGui::SetNextWindowPos(ImVec2(popupX, popupY), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(scaledW, scaledH), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(1.f);

    constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::Begin("##starter_popup", nullptr, kFlags);
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 winPos = ImGui::GetWindowPos();

        float titleH = scaledH * 0.12f;

        dl->AddRect(ImVec2(winPos.x + 4.f, winPos.y + 4.f),
                    ImVec2(winPos.x + scaledW - 4.f, winPos.y + scaledH - 4.f),
                    IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

        ImGui::PushFont(_titleFont);
        const char* titleStr = "Starter Pack";
        ImVec2 titleSz = ImGui::CalcTextSize(titleStr);
        drawBoldText(dl, ImVec2(winPos.x + (scaledW - titleSz.x) * 0.5f,
                                winPos.y + (titleH - titleSz.y) * 0.5f),
                     titleStr, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

        float csz = titleH * 0.62f;
        float csx = winPos.x + scaledW - csz - scaledW * 0.03f;
        float csy = winPos.y + (titleH - csz) * 0.5f;
        ImGui::SetCursorScreenPos(ImVec2(csx, csy));
        bool doClose = ImGui::InvisibleButton("##close_starter", ImVec2(csz, csz));
        bool closeHov = ImGui::IsItemHovered();
        if (_closeTex) {
            dl->AddImage(_closeTex, ImVec2(csx, csy), ImVec2(csx + csz, csy + csz));
        } else {
            ImVec2 cc(csx + csz * 0.5f, csy + csz * 0.5f);
            float cr = csz * 0.5f;
            dl->AddCircleFilled(ImVec2(cc.x, cc.y + 2.f), cr + 1.f, IM_COL32(0, 0, 0, 90), 32);
            dl->AddCircleFilled(cc, cr, IM_COL32(240, 240, 240, 255), 32);
            dl->AddCircleFilled(cc, cr - 2.5f,
                                closeHov ? IM_COL32(240, 50, 55, 255) : IM_COL32(214, 28, 36, 255), 32);
            float x = cr * 0.36f;
            dl->AddLine(ImVec2(cc.x - x, cc.y - x), ImVec2(cc.x + x, cc.y + x), IM_COL32(255, 255, 255, 255), 3.5f);
            dl->AddLine(ImVec2(cc.x + x, cc.y - x), ImVec2(cc.x - x, cc.y + x), IM_COL32(255, 255, 255, 255), 3.5f);
        }

        float heroSz = scaledH * 0.20f;
        float pulse = 1.f + 0.05f * std::sin(_pulseAnim);
        float hs = heroSz * pulse;
        float hx = winPos.x + (scaledW - hs) * 0.5f;
        float hy = winPos.y + titleH + scaledH * 0.015f + (heroSz - hs) * 0.5f;

        float iconRowH = scaledH * 0.105f;
        float textRowH = scaledH * 0.06f;
        float rowsTop = winPos.y + titleH + scaledH * 0.015f + heroSz + scaledH * 0.015f;
        float rowsBottom = rowsTop + iconRowH * 3.f + textRowH * 3.f;

        float btnW = scaledW * 0.66f;
        float btnH = scaledH * 0.09f;
        float btnX = winPos.x + (scaledW - btnW) * 0.5f;
        float btnY = winPos.y + scaledH - btnH - scaledH * 0.03f;

        float insetL = winPos.x + scaledW * 0.05f;
        float insetR = winPos.x + scaledW - scaledW * 0.05f;
        float insetT = winPos.y + titleH;
        float insetB = std::min(rowsBottom + scaledH * 0.01f, btnY - scaledH * 0.025f);

        dl->AddRectFilled(ImVec2(insetL, insetT), ImVec2(insetR, insetB),
                          IM_COL32(112, 58, 32, 255), 4.f);
        dl->AddRect(ImVec2(insetL, insetT), ImVec2(insetR, insetB),
                    IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);

        dl->AddRectFilled(ImVec2(hx - 6, hy - 6), ImVec2(hx + hs + 6, hy + hs + 6),
                          IM_COL32(255, 200, 120, 50), hs * 0.5f);
        if (_starterTex)
            dl->AddImage(_starterTex, ImVec2(hx, hy), ImVec2(hx + hs, hy + hs));
        else
            dl->AddRectFilled(ImVec2(hx, hy), ImVec2(hx + hs, hy + hs), IM_COL32(70, 36, 20, 200), 8.f);

        struct Row { ImTextureID tex; const char* text; };
        Row rows[] = {
                { _gemTex,  "150 Gems" },
                { _coinTex, "5,000 Coins" },
                { _hintTex, "20 Free Hints" },
                { (ImTextureID)0, "Unlock 5 Categories:" },
                { (ImTextureID)0, "Celebs - Science - Geography" },
                { (ImTextureID)0, "Music - Sports" },
        };

        ImGui::PushFont(_textFont);
        float listX = winPos.x + scaledW * 0.16f;
        float iconSz = iconRowH * 0.95f;
        float rowY = rowsTop;
        for (int i = 0; i < 6; ++i) {
            const Row& r = rows[i];
            const float rowH = i < 3 ? iconRowH : textRowH;
            if (r.tex) {
                dl->AddImage(r.tex, ImVec2(listX, rowY + (rowH - iconSz) * 0.5f),
                             ImVec2(listX + iconSz, rowY + (rowH - iconSz) * 0.5f + iconSz));
            }
            ImVec2 tsz = ImGui::CalcTextSize(r.text);
            drawBoldText(dl, ImVec2(listX + iconSz + scaledW * 0.03f, rowY + (rowH - tsz.y) * 0.5f),
                         r.text, IM_COL32(255, 255, 255, 255));
            rowY += rowH;
        }
        ImGui::PopFont();

        bool btnHov = ImGui::IsMouseHoveringRect(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH));
        ImU32 btnClr = btnHov ? IM_COL32(59, 194, 116, 255) : IM_COL32(39, 174, 96, 255);

        dl->AddRectFilled(ImVec2(btnX + 2.f, btnY + 3.f), ImVec2(btnX + btnW + 2.f, btnY + btnH + 3.f),
                          IM_COL32(39, 174, 96, 70), btnH * 0.4f);
        dl->AddRectFilled(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH), btnClr, btnH * 0.4f);

        std::string price = Billing_getPrice("starter_pack");
        if (price.empty()) price = "$9.99";
        char buyLabel[48];
        std::snprintf(buyLabel, sizeof(buyLabel), "BUY  -  %s", price.c_str());

        ImGui::PushFont(_btnFont);
        ImVec2 blsz = ImGui::CalcTextSize(buyLabel);
        drawBoldText(dl, ImVec2(btnX + (btnW - blsz.x) * 0.5f, btnY + (btnH - blsz.y) * 0.5f),
                     buyLabel, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

        ImGui::SetCursorScreenPos(ImVec2(btnX, btnY));
        if (ImGui::InvisibleButton("##buy_starter", ImVec2(btnW, btnH))) {
            if (onBuy) onBuy();
            hide();
            sound = "audios/click.mp3";
        }

        if (doClose) {
            hide();
            if (onClose) onClose();
            sound = "audios/click.mp3";
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
    return sound;
}
