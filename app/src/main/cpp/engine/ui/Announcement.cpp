#include "Announcement.h"
#include "engine/input/InputManager.h"
#include "engine/core/ImGuiManager.h"
#include "PopupMotion.h"
#include "engine/imgui/imgui.h"
#include <cmath>
#include <algorithm>
#include <android/log.h>
#include "../utils/AssetManager.h"
#define LOG_TAG "AnnouncementPopup"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG,LOG_TAG,__VA_ARGS__)

namespace {
    constexpr float kTitleFrac    = 0.12f;
    constexpr float kItemHFrac    = 0.30f;
    constexpr float kRowSpaceFrac = 0.025f;
    constexpr float kTopPadFrac   = 0.020f;
    constexpr float kHPadFrac     = 0.025f;
    constexpr float kColGapFrac   = 0.025f;
    constexpr int   kCols         = 3;

    void drawBoldText(ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
        dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
        dl->AddText(p, col, text);
        dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
    }
}

void AnnouncementPopup::init(float W, float H) {
    _W=W; _H=H;
    _pW=std::min(W*0.70f, H*0.85f);
    _pH=H*0.88f;
    _pX=(W-_pW)/2.f;
    _pY=(H-_pH)/2.f;

    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;

        cfg.SizePixels = 35.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _descFont  = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 20.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }

    announcements.clear();
    announcements.push_back({"Trivia Master", "images/game_trivia.png", 0xFF3498DB});
    announcements.push_back({"Word Puzzle", "images/game_trivia.png", 0xFF27AE60});
    announcements.push_back({"Math Challenge", "images/game_trivia.png", 0xFFE67E22});
    announcements.push_back({"Speed Quiz", "images/game_trivia.png", 0xFFE74C3C});
    announcements.push_back({"Memory Match", "images/game_trivia.png", 0xFF9B59B6});
    announcements.push_back({"Chess Master", "images/game_trivia.png", 0xFF1ABC9C});
    announcements.push_back({"Trivia Master", "images/game_trivia.png", 0xFF3498DB});
    announcements.push_back({"Word Puzzle", "images/game_trivia.png", 0xFF27AE60});
    announcements.push_back({"Math Challenge", "images/game_trivia.png", 0xFFE67E22});

    float total = (float)announcements.size() * (iconSize() + iconSpacing());
    _maxScroll = std::max(0.f, total - contentH() + _H * 0.02f);
}

void AnnouncementPopup::show() {
    _isClosing = false;
    isVisible=true; _animProgress=0; _bgAlpha=0; _scrollOffset=0;
    _scrollY=0.f; _isDragging=false; _currentScale=0.9f;
}

void AnnouncementPopup::hide() {
    if (isVisible) _isClosing=true;
}

void AnnouncementPopup::update(float dt) {
    if(!isVisible)return;
    const float step=std::max(0.f,dt)*7.f;
    _animProgress=_isClosing?std::max(0.f,_animProgress-step):std::min(1.f,_animProgress+step);
    if(_isClosing&&_animProgress<=0.f){isVisible=false;_isClosing=false;_isDragging=false;_bgAlpha=0.f;_currentScale=0.94f;return;}
    _bgAlpha=PopupMotion::backdrop(_animProgress);
    _currentScale=PopupMotion::scale(_animProgress);
}

void AnnouncementPopup::onScroll(float dy) {
    if(!isVisible)return;
    _scrollOffset=std::max(0.f,std::min(_scrollOffset+dy*0.8f,_maxScroll));
}

float AnnouncementPopup::closeSz() const {
    return _pH * 0.09f;
}

float AnnouncementPopup::closeX() const {
    return _pX + _pW - closeSz() - _pW * 0.025f;
}

float AnnouncementPopup::closeY() const {
    return _pY + _pH * 0.015f;
}

float AnnouncementPopup::contentY() const {
    return _pY + _pH * 0.10f + _H * 0.01f;
}

float AnnouncementPopup::contentH() const {
    return _pH - _pH * 0.10f - _H * 0.02f;
}

float AnnouncementPopup::iconSize() const {
    return _pW * 0.20f;
}

float AnnouncementPopup::iconSpacing() const {
    return _H * 0.06f;
}

std::string AnnouncementPopup::onTouch(float tx, float ty) {
    if(!isVisible) return "";

    float cx = closeX();
    float cy = closeY();
    float csz = closeSz();

    if(tx >= cx && tx <= cx + csz && ty >= cy && ty <= cy + csz) {
        hide();
        if(onClose) onClose();
        return "audios/click.mp3";
    }

    float cY = contentY();
    float cH = contentH();
    float iconSz = iconSize();
    float spacing = iconSpacing();
    int cols = 3;
    float colWidth = _pW / 3.f;
    float startY = cY + _H * 0.03f - _scrollOffset;

    for(int i = 0; i < (int)announcements.size(); i++) {
        int col = i % cols;
        int row = i / cols;
        float iconX = _pX + col * colWidth + (colWidth - iconSz) / 2.f;
        float iconY = startY + row * (iconSz + spacing);

        if(iconY + iconSz > cY && iconY < cY + cH) {
            if(tx >= iconX && tx <= iconX + iconSz && ty >= iconY && ty <= iconY + iconSz) {
                if(onGameSelected) onGameSelected(i);
                return "audios/click.mp3";
            }
        }
    }

    return "";
}

std::vector<RenderCommand> AnnouncementPopup::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    return cmds;
}

void AnnouncementPopup::ensureTextures() {
    if (_texturesLoaded) return;
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (!mgr.isInitialized()) return;
    _closeTex = mgr.loadTexture("images/ic_close.png");
    for (const auto& item : announcements) {
        if (_textures.find(item.iconName) == _textures.end())
            _textures[item.iconName] = mgr.loadTexture(item.iconName);
    }
    _texturesLoaded = true;
}

std::string AnnouncementPopup::renderImGui() {
    if (!isVisible) return "";

    std::string audio;
    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;
        cfg.SizePixels = 35.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _descFont  = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 20.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }
    ensureTextures();

    ImGuiIO& io = ImGui::GetIO();

    ImGui::GetBackgroundDrawList()->AddRectFilled(
            ImVec2(0.f, 0.f),
            ImVec2(io.DisplaySize.x, io.DisplaySize.y),
            IM_COL32(0, 0, 0, static_cast<int>(_bgAlpha * 220.f)));

    const float popupW   = _W * 0.60f;
    const float popupH   = _H * 0.88f;
    const float scaledW  = popupW * _currentScale;
    const float scaledH  = popupH * _currentScale;
    const float popupX   = (_W - scaledW) * 0.5f;
    const float popupY   = (_H - scaledH) * 0.5f + PopupMotion::slideY(_animProgress, _H * 0.025f);
    const float titleH   = scaledH * kTitleFrac;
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

    ImGui::Begin("##announcement_popup", nullptr, kFlags);
    ImGui::BeginDisabled(_isClosing);
    {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList*  dl     = ImGui::GetWindowDrawList();

        // Inner decorative border
        dl->AddRect(ImVec2(winPos.x + 4.f, winPos.y + 4.f),
                    ImVec2(winPos.x + scaledW - 4.f, winPos.y + scaledH - 4.f),
                    IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

        // Title
        ImGui::PushFont(_titleFont);
        const char*  titleLabel = "ANNOUNCEMENTS";
        const ImVec2 labelSz    = ImGui::CalcTextSize(titleLabel);
        drawBoldText(dl, ImVec2(winPos.x + (scaledW - labelSz.x) * 0.5f,
                                winPos.y + (titleH  - labelSz.y) * 0.5f),
                     titleLabel, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

        // Close button
        const float csz = titleH * 0.62f;
        const float csx = winPos.x + scaledW - csz - scaledW * 0.03f;
        const float csy = winPos.y + (titleH - csz) * 0.5f;

        ImGui::SetCursorScreenPos(ImVec2(csx, csy));
        bool doClose = ImGui::InvisibleButton("##close_btn", ImVec2(csz, csz));
        const bool closeHov = ImGui::IsItemHovered();
        if (_closeTex) {
            dl->AddImage(_closeTex, ImVec2(csx, csy), ImVec2(csx + csz, csy + csz));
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
            audio = AssetManager::getAudioPath("audios/click.mp3");
            hide();
            if (onClose) onClose();
        }

        // Scroll area
        const float hPad        = popupW * kHPadFrac;
        const float availW      = scaledW - hPad * 2.f;
        const float scrollAreaH = scaledH - titleH - scaledH * 0.03f;

        ImGui::SetCursorScreenPos(ImVec2(winPos.x + hPad, winPos.y + titleH));

        ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(112, 58, 32, 255));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.f);

        const float innerPad = availW * 0.03f;
        const float gridW  = availW - innerPad * 2.f;
        const float colGap = popupW * kColGapFrac;
        const float itemW  = (gridW - colGap * (kCols - 1)) / kCols;
        const float itemH  = popupH  * kItemHFrac    * _currentScale;
        const float rowSpc = popupH  * kRowSpaceFrac * _currentScale;
        const float topPad = popupH  * kTopPadFrac   * _currentScale;
        const int   rows   = (static_cast<int>(announcements.size()) + kCols - 1) / kCols;

        if (ImGui::BeginChild("##announcement_grid", ImVec2(availW, scrollAreaH),
                              ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar)) {

            // Manual drag scrolling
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
                    _scrollY = std::max(0.0f, std::min(_scrollY, ImGui::GetScrollMaxY()));
                    ImGui::SetScrollY(_scrollY);
                }
                if (ImGui::IsMouseReleased(0)) {
                    _isDragging = false;
                }
            }
            if (!_isDragging) {
                _scrollY = ImGui::GetScrollY();
            }

            ImDrawList* cdl = ImGui::GetWindowDrawList();

            for (int i = 0; i < (int)announcements.size(); ++i) {
                const int row = i / kCols;
                const int col = i % kCols;
                ImGui::SetCursorPos(ImVec2(innerPad + col * (itemW + colGap),
                                           topPad + row * (itemH + rowSpc)));

                ImGui::PushID(i);
                const Announcement& a = announcements[i];
                const ImVec2 p = ImGui::GetCursorScreenPos();

                // Card background
                const ImVec2& mpos = io.MousePos;
                const bool hovered = mpos.x >= p.x && mpos.x <= p.x + itemW &&
                                     mpos.y >= p.y && mpos.y <= p.y + itemH;
                cdl->AddRectFilled(p, ImVec2(p.x + itemW, p.y + itemH),
                                   hovered ? IM_COL32(100, 50, 28, 255) : IM_COL32(86, 42, 22, 255), 6.f);
                cdl->AddRect(p, ImVec2(p.x + itemW, p.y + itemH),
                             hovered ? IM_COL32(244, 196, 104, 230) : IM_COL32(60, 28, 16, 255),
                             6.f, 0, 1.5f);

                // Title (falls back to the smaller font if it doesn't fit)
                const float topTextPad = itemH * 0.06f;
                ImFont* titleFont = _descFont;
                ImGui::PushFont(titleFont);
                ImVec2 textSz = ImGui::CalcTextSize(a.title.c_str());
                ImGui::PopFont();
                if (textSz.x > itemW * 0.92f) {
                    titleFont = _btnFont;
                    ImGui::PushFont(titleFont);
                    textSz = ImGui::CalcTextSize(a.title.c_str());
                    ImGui::PopFont();
                }
                ImGui::PushFont(titleFont);
                drawBoldText(cdl, ImVec2(p.x + (itemW - textSz.x) * 0.5f, p.y + topTextPad),
                             a.title.c_str(), IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();

                // Button geometry
                const float btnH = itemH * 0.24f;
                const float btnW = itemW * 0.72f;
                const float btnX = p.x + (itemW - btnW) * 0.5f;
                const float btnY = p.y + itemH - btnH - (itemH * 0.06f);

                // Icon (fills space between title and button)
                const float iconAreaTop = p.y + topTextPad + textSz.y + itemH * 0.02f;
                const float iconAreaH   = btnY - iconAreaTop - itemH * 0.02f;
                const float iconSz = std::max(10.f, std::min(std::min(iconAreaH, itemH * 0.35f), itemW * 0.40f));
                const float iconX  = p.x + (itemW - iconSz) * 0.5f;
                const float iconY  = iconAreaTop + (iconAreaH - iconSz) * 0.5f;

                auto tex = _textures.find(a.iconName);
                if (tex != _textures.end() && tex->second)
                    cdl->AddImage(tex->second, ImVec2(iconX, iconY), ImVec2(iconX + iconSz, iconY + iconSz));
                else
                    cdl->AddRectFilled(ImVec2(iconX, iconY), ImVec2(iconX + iconSz, iconY + iconSz),
                                       IM_COL32(70, 36, 20, 200), 4.f);

                // Button
                const bool btnHov = ImGui::IsMouseHoveringRect(ImVec2(btnX, btnY),
                                                               ImVec2(btnX + btnW, btnY + btnH));
                cdl->AddRectFilled(ImVec2(btnX + 2.f, btnY + 3.f),
                                   ImVec2(btnX + btnW + 2.f, btnY + btnH + 3.f),
                                   IM_COL32(52, 152, 219, 70), btnH * 0.4f);
                cdl->AddRectFilled(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH),
                                   btnHov ? IM_COL32(72, 172, 239, 255) : IM_COL32(52, 152, 219, 255),
                                   btnH * 0.4f);

                const char* label = "GET";
                ImGui::PushFont(_btnFont);
                const ImVec2 lblSz = ImGui::CalcTextSize(label);
                drawBoldText(cdl, ImVec2(btnX + (btnW - lblSz.x) * 0.5f,
                                         btnY + (btnH - lblSz.y) * 0.5f),
                             label, IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();

                ImGui::SetCursorScreenPos(ImVec2(btnX, btnY));
                if (ImGui::InvisibleButton("##get", ImVec2(btnW, btnH))) {
                    if (onGameSelected) onGameSelected(i);
                    audio = AssetManager::getAudioPath("audios/click.mp3");
                }

                ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + itemH));
                ImGui::Dummy(ImVec2(itemW, 0.f));
                ImGui::PopID();
            }

            const float contentH = topPad + rows * (itemH + rowSpc) + topPad;
            ImGui::SetCursorPos(ImVec2(0.f, contentH));
            ImGui::Dummy(ImVec2(1.f, 1.f));
        }
        ImGui::EndChild();

        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        // Outline around the scroll panel
        dl->AddRect(ImVec2(winPos.x + hPad, winPos.y + titleH),
                    ImVec2(winPos.x + hPad + availW, winPos.y + titleH + scrollAreaH),
                    IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);
    }
    ImGui::EndDisabled();
    ImGui::End();

    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(6);

    return audio;
}
