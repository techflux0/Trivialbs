#include "PlayOnline.h"

#include "engine/imgui/imgui.h"
#include "engine/core/ImGuiManager.h"
#include "engine/utils/AssetManager.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

    ImFont* s_titleFont = nullptr;
    ImFont* s_textFont  = nullptr;
    ImFont* s_btnFont   = nullptr;

    void ensureCategoryFonts() {
        if (!s_titleFont && ImGui::GetCurrentContext() != nullptr) {
            ImGuiIO& io = ImGui::GetIO();
            ImFontConfig cfg;
            cfg.SizePixels = 35.0f; s_titleFont = io.Fonts->AddFontDefault(&cfg);
            cfg.SizePixels = 24.0f; s_textFont  = io.Fonts->AddFontDefault(&cfg);
            cfg.SizePixels = 20.0f; s_btnFont   = io.Fonts->AddFontDefault(&cfg);
        }
    }

    inline ImFont* orDefault(ImFont* f) { return f ? f : ImGui::GetFont(); }

    bool  s_isDragging       = false;
    bool  s_dragMoved        = false;
    float s_dragStartY       = 0.f;
    float s_dragStartScrollY = 0.f;

    void drawBoldText(ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
        dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
        dl->AddText(p, col, text);
        dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
    }

    std::string prettyCategory(const std::string& id) {
        std::string s = id;
        bool cap = true;
        for (char& c : s) {
            if (c == '_' || c == '-') { c = ' '; cap = true; }
            else if (c == ' ')        { cap = true; }
            else if (cap && std::isalpha(static_cast<unsigned char>(c))) {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                cap = false;
            } else {
                cap = false;
            }
        }
        return s;
    }

} // namespace

std::string PlayOnlineScene::renderCategoryPicker() {
    ensureCategoryFonts();

    ImGuiIO& io = ImGui::GetIO();
    ImGui::GetBackgroundDrawList()->AddRectFilled(
            ImVec2(0.f, 0.f), io.DisplaySize, IM_COL32(0, 0, 0, 200));

    const float dialogW  = std::min(_W * 0.5f, _H * 0.95f);
    const float dialogH  = _H * 0.72f;
    const float titleH   = dialogH * 0.12f;
    const float rounding = 10.f;

    ImGui::SetNextWindowPos(ImVec2((_W - dialogW) * 0.5f, (_H - dialogH) * 0.5f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(dialogW, dialogH), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(1.f);

    constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoTitleBar      |
            ImGuiWindowFlags_NoResize        |
            ImGuiWindowFlags_NoMove          |
            ImGuiWindowFlags_NoCollapse      |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar     |
            ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(163,  81,  37, 255));
    ImGui::PushStyleColor(ImGuiCol_Border,   IM_COL32(120,  56,  24, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,   rounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 3.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,    ImVec2(0.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,    0.f);

    std::string audio;

    ImGui::Begin("##category_picker", nullptr, kFlags);
    {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList*  dl     = ImGui::GetWindowDrawList();

        dl->AddRect(ImVec2(winPos.x + 4.f, winPos.y + 4.f),
                    ImVec2(winPos.x + dialogW - 4.f, winPos.y + dialogH - 4.f),
                    IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

        ImGui::PushFont(orDefault(s_titleFont));
        const char*  titleStr = "CHOOSE CATEGORY";
        const ImVec2 titleSz  = ImGui::CalcTextSize(titleStr);
        drawBoldText(dl, ImVec2(winPos.x + (dialogW - titleSz.x) * 0.5f,
                                winPos.y + (titleH - titleSz.y) * 0.5f),
                     titleStr, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

        const float csz = titleH * 0.62f;
        const float csx = winPos.x + dialogW - csz - dialogW * 0.03f;
        const float csy = winPos.y + (titleH - csz) * 0.5f;

        ImGui::SetCursorScreenPos(ImVec2(csx, csy));
        const bool doClose  = ImGui::InvisibleButton("##close_cat", ImVec2(csz, csz));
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
            _showCategoryPicker = false;
            audio = AssetManager::getAudioPath("audios/click.mp3");
        }

        const float hPad   = dialogW * 0.04f;
        const float availW = dialogW - hPad * 2.f;
        const float childY = titleH;
        const float childH = dialogH - titleH - dialogH * 0.04f;

        ImGui::SetCursorScreenPos(ImVec2(winPos.x + hPad, winPos.y + childY));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(112, 58, 32, 255));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.f);

        if (ImGui::BeginChild("##cat_scroll", ImVec2(availW, childH),
                              ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar)) {

            ImDrawList* cdl = ImGui::GetWindowDrawList();

            if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                                       ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                ImGui::IsMouseClicked(0)) {
                s_isDragging       = true;
                s_dragMoved        = false;
                s_dragStartY       = io.MousePos.y;
                s_dragStartScrollY = ImGui::GetScrollY();
            }
            if (s_isDragging && ImGui::IsMouseDown(0)) {
                const float deltaY = io.MousePos.y - s_dragStartY;
                if (std::fabs(deltaY) > 8.f) s_dragMoved = true;
                if (s_dragMoved) {
                    float y = s_dragStartScrollY - deltaY;
                    y = std::max(0.f, std::min(y, ImGui::GetScrollMaxY()));
                    ImGui::SetScrollY(y);
                }
            }
            if (ImGui::IsMouseReleased(0)) {
                s_isDragging = false;
            }

            ImGui::SetCursorPos(ImVec2(0.f, 0.f));
            const ImVec2 o = ImGui::GetCursorScreenPos();

            const float topPad   = dialogH * 0.025f;
            const float innerPad = availW * 0.05f;
            const float rowW     = availW - innerPad * 2.f;
            const float rowH     = dialogH * 0.105f;
            const float rowGap   = dialogH * 0.018f;

            static const ImU32 kBadgeColors[4] = {
                    IM_COL32( 52, 152, 219, 255),   // blue
                    IM_COL32( 39, 174,  96, 255),   // green
                    IM_COL32(230, 126,  34, 255),   // orange
                    IM_COL32(231,  76,  60, 255),   // red
            };

            auto drawRow = [&](int rowIndex, const std::string& label, const char* badgeText,
                               ImU32 badgeColor, bool selected) -> bool {
                const float rx = o.x + innerPad;
                const float ry = o.y + topPad + rowIndex * (rowH + rowGap);

                ImGui::SetCursorScreenPos(ImVec2(rx, ry));
                ImGui::PushID(rowIndex);
                const bool tapped = ImGui::InvisibleButton("##row", ImVec2(rowW, rowH)) && !s_dragMoved;
                const bool hov    = ImGui::IsItemHovered();
                const bool held   = ImGui::IsItemActive() && !s_dragMoved;
                ImGui::PopID();

                const float press = held ? 2.f : 0.f;   // small "pressed" nudge
                const ImVec2 a(rx, ry + press);
                const ImVec2 b(rx + rowW, ry + rowH + press);

                cdl->AddRectFilled(a, b,
                                   (hov || held) ? IM_COL32(106, 52, 28, 255) : IM_COL32(86, 42, 22, 255), 6.f);
                if (selected) {
                    cdl->AddRect(a, b, IM_COL32(255, 215, 0, 255), 6.f, 0, 2.5f);
                } else {
                    cdl->AddRect(a, b, IM_COL32(60, 28, 16, 255), 6.f, 0, 1.5f);
                }

                const float sq  = rowH * 0.74f;
                const float sqX = rx + rowW * 0.03f;
                const float sqY = ry + press + (rowH - sq) * 0.5f;
                const float sqR = sq * 0.24f;

                cdl->AddRectFilled(ImVec2(sqX + 2.f, sqY + 3.f), ImVec2(sqX + sq + 2.f, sqY + sq + 3.f),
                                   IM_COL32(0, 0, 0, 90), sqR);
                cdl->AddRectFilled(ImVec2(sqX, sqY), ImVec2(sqX + sq, sqY + sq), badgeColor, sqR);
                cdl->AddRectFilled(ImVec2(sqX, sqY + sq * 0.5f), ImVec2(sqX + sq, sqY + sq),
                                   IM_COL32(0, 0, 0, 55), sqR, ImDrawFlags_RoundCornersBottom);
                cdl->AddRectFilled(ImVec2(sqX + sq * 0.10f, sqY + sq * 0.07f),
                                   ImVec2(sqX + sq * 0.90f, sqY + sq * 0.38f),
                                   IM_COL32(255, 255, 255, 45), sqR * 0.7f);
                cdl->AddRect(ImVec2(sqX, sqY), ImVec2(sqX + sq, sqY + sq),
                             IM_COL32(255, 255, 255, 110), sqR, 0, 1.5f);

                ImFont* bf = orDefault(s_textFont);
                ImGui::PushFont(bf);
                ImVec2 bsz = ImGui::CalcTextSize(badgeText);
                ImGui::PopFont();
                if (bsz.x > sq * 0.84f) {
                    bf = orDefault(s_btnFont);
                    ImGui::PushFont(bf);
                    bsz = ImGui::CalcTextSize(badgeText);
                    ImGui::PopFont();
                }
                ImGui::PushFont(bf);
                drawBoldText(cdl, ImVec2(sqX + (sq - bsz.x) * 0.5f, sqY + (sq - bsz.y) * 0.5f),
                             badgeText, IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();

                const float textX = sqX + sq + rowW * 0.04f;
                const float textW = (rx + rowW) - textX - rowW * 0.03f;
                ImFont* lf = orDefault(s_textFont);
                ImGui::PushFont(lf);
                ImVec2 lsz = ImGui::CalcTextSize(label.c_str());
                ImGui::PopFont();
                if (lsz.x > textW) {
                    lf = orDefault(s_btnFont);
                    ImGui::PushFont(lf);
                    lsz = ImGui::CalcTextSize(label.c_str());
                    ImGui::PopFont();
                }
                ImGui::PushFont(lf);
                drawBoldText(cdl, ImVec2(textX, ry + press + (rowH - lsz.y) * 0.5f),
                             label.c_str(), IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();

                return tapped;
            };

            if (drawRow(0, "Random Mix (5 categories)", "?",
                        IM_COL32(155, 89, 182, 255), _selectedCategoryIndex == -1)) {
                _selectedCategoryIndex = -1;
                _showCategoryPicker = false;
                audio = AssetManager::getAudioPath("audios/click.mp3");
            }

            const int count = static_cast<int>(_categoryIds.size());
            for (int i = 0; i < count; ++i) {
                char num[8];
                std::snprintf(num, sizeof(num), "%d", i + 1);
                if (drawRow(i + 1, prettyCategory(_categoryIds[i]), num,
                            kBadgeColors[i % 4], _selectedCategoryIndex == i)) {
                    _selectedCategoryIndex = i;
                    _showCategoryPicker = false;
                    audio = AssetManager::getAudioPath("audios/click.mp3");
                }
            }

            const float contentH = topPad * 2.f + (count + 1) * (rowH + rowGap);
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
    ImGui::End();

    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(2);
    return audio;
}