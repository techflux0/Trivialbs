#include "Shop.h"
#include "engine/imgui/imgui.h"
#include "ImGuiManager.h"
#include "CurrencyFx.h"
#include "engine/ui/PopupMotion.h"
#include "data/profile.h"
#include "jni/currency.h"
#include "jni/billing.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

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

void ImGuiShopPopup::init(float screenW, float screenH) {
    _W = screenW;
    _H = screenH;

    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;

        cfg.SizePixels = 35.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _descFont  = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 20.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }

    setupItems();
}

void ImGuiShopPopup::setupItems() {
    items.clear();

    items.push_back({"gems_t1", "images/ic_coin.png", 0, "100 GEMS",  "gems", 100,  true, "gems_tier1", "$0.99"});
    items.push_back({"gems_t2", "images/ic_coin.png", 0, "350 GEMS",  "gems", 350,  true, "gems_tier2", "$2.99"});
    items.push_back({"gems_t3", "images/ic_coin.png", 0, "700 GEMS",  "gems", 700,  true, "gems_tier3", "$4.99"});
    items.push_back({"gems_t4", "images/ic_coin.png", 0, "1500 GEMS", "gems", 1500, true, "gems_tier4", "$9.99"});

    items.push_back({"convert_gems_100", "images/ic_gold.png",  2, "100 COINS", "coins", 100, false, "", ""});
    items.push_back({"convert_gems_300", "images/ic_gold.png",  5, "300 COINS", "coins", 300, false, "", ""});
    items.push_back({"convert_gems_700", "images/ic_gold.png", 10, "700 COINS", "coins", 700, false, "", ""});

    items.push_back({"boost_time", "images/shop_boost.png",   75, "+30 SECONDS", "boost",   30, false, "", ""});
    items.push_back({"boost_hint", "images/shop_hint.png",    50, "3 HINTS",     "hint",     3, false, "", ""});
    items.push_back({"remove_ads", "images/shop_no_ads.png", 500, "NO ADS",      "feature",  1, false, "", ""});
}

void ImGuiShopPopup::show() {
    isVisible     = true;
    _isClosing    = false;
    _animProgress = 0.f;
    _bgAlpha      = 0.f;
    _currentScale = 0.9f;
}

void ImGuiShopPopup::hide() {
    if (isVisible) _isClosing = true;
}

void ImGuiShopPopup::update(float dt) {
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

std::string ImGuiShopPopup::onTouch(float, float)             { return ""; }
void        ImGuiShopPopup::onTouchMoved(float, float, float) {}
void        ImGuiShopPopup::onDragEnded()                     {}

std::vector<RenderCommand> ImGuiShopPopup::getRenderCommands() const { return {}; }

void ImGuiShopPopup::ensureTextures() {
    if (_texturesLoaded) return;
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (!mgr.isInitialized()) return;
    _closeTex = mgr.loadTexture("images/ic_close.png");
    for (const auto& item : items) {
        if (_textures.find(item.iconName) == _textures.end())
            _textures[item.iconName] = mgr.loadTexture(item.iconName);
    }
    _texturesLoaded = true;
}

std::string ImGuiShopPopup::renderItemCard(const ShopItem& item, float itemW, float itemH) {
    std::string sound;
    ImGui::PushID(item.id.c_str());

    const ImVec2 p  = ImGui::GetCursorScreenPos();
    ImDrawList*  dl = ImGui::GetWindowDrawList();

    const ImVec2& mpos = ImGui::GetIO().MousePos;
    const bool hovered = mpos.x >= p.x && mpos.x <= p.x + itemW &&
                         mpos.y >= p.y && mpos.y <= p.y + itemH;

    dl->AddRectFilled(p, ImVec2(p.x + itemW, p.y + itemH),
                      hovered ? IM_COL32(100, 50, 28, 255) : IM_COL32(86, 42, 22, 255), 6.f);
    dl->AddRect(p, ImVec2(p.x + itemW, p.y + itemH),
                hovered ? IM_COL32(244, 196, 104, 230) : IM_COL32(60, 28, 16, 255), 6.f, 0, 1.5f);

    const char*  desc   = item.description.c_str();
    const float  topPad = itemH * 0.06f;

    const bool isConvert = item.id.find("convert") != std::string::npos;

    float textBottom = topPad;

    ImGui::PushFont(_descFont);
    const ImVec2 descSz = ImGui::CalcTextSize(desc);
    drawBoldText(dl, ImVec2(p.x + (itemW - descSz.x) * 0.5f, p.y + topPad),
                 desc, IM_COL32(255, 255, 255, 255));
    textBottom += descSz.y;
    ImGui::PopFont();

    if (isConvert) {
        ImGui::PushFont(_btnFont);
        const char* cap = "GEMS -> COINS";
        const ImVec2 capSz = ImGui::CalcTextSize(cap);
        drawBoldText(dl, ImVec2(p.x + (itemW - capSz.x) * 0.5f, p.y + textBottom + 1.f),
                     cap, IM_COL32(255, 215, 0, 255));
        textBottom += capSz.y + 1.f;
        ImGui::PopFont();
    }

    const float btnH = itemH * 0.24f;
    const float btnW = itemW * 0.72f;
    const float btnX = p.x + (itemW - btnW) * 0.5f;
    const float btnY = p.y + itemH - btnH - (itemH * 0.06f);

    const float iconAreaTop = p.y + textBottom + itemH * 0.02f;
    const float iconAreaH   = btnY - iconAreaTop - itemH * 0.02f;
    const float iconSz = std::max(10.f, std::min(std::min(iconAreaH, itemH * 0.35f), itemW * 0.40f));
    const float iconX  = p.x + (itemW - iconSz) * 0.5f;
    const float iconY  = iconAreaTop + (iconAreaH - iconSz) * 0.5f;

    auto it = _textures.find(item.iconName);
    if (it != _textures.end() && it->second)
        dl->AddImage(it->second, ImVec2(iconX, iconY), ImVec2(iconX + iconSz, iconY + iconSz));
    else
        dl->AddRectFilled(ImVec2(iconX, iconY), ImVec2(iconX + iconSz, iconY + iconSz),
                          IM_COL32(70, 36, 20, 200), 4.f);

    const bool  payGems = isConvert;
    const int   costSlot = payGems ? 1 : 0;
    const bool  btnHov = ImGui::IsMouseHoveringRect(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH));

    const ImU32 btnClr = item.iap
                         ? (btnHov ? IM_COL32( 59, 194, 116, 255) : IM_COL32( 39, 174,  96, 255))
                         : isConvert
                           ? (btnHov ? IM_COL32(255, 185,  40, 255) : IM_COL32(230, 160,  20, 255))
                           : (btnHov ? IM_COL32( 72, 172, 239, 255) : IM_COL32( 52, 152, 219, 255));
    const ImU32 shdClr = item.iap ? IM_COL32(39, 174, 96, 70)
                                  : isConvert ? IM_COL32(230, 160, 20, 70) : IM_COL32(52, 152, 219, 70);

    dl->AddRectFilled(ImVec2(btnX + 2.f, btnY + 3.f),
                      ImVec2(btnX + btnW + 2.f, btnY + btnH + 3.f),
                      shdClr, btnH * 0.4f);
    dl->AddRectFilled(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH),
                      btnClr, btnH * 0.4f);

    char label[40];
    if (item.iap) {
        std::string price = Billing_getPrice(item.productId);
        if (price.empty()) price = item.defaultPrice;
        std::snprintf(label, sizeof(label), "%s", price.c_str());
    } else if (payGems) {
        std::snprintf(label, sizeof(label), "%d GEMS", item.price);
    } else {
        std::snprintf(label, sizeof(label), "%d COINS", item.price);
    }

    ImGui::PushFont(_btnFont);
    const ImVec2 lblSz = ImGui::CalcTextSize(label);
    drawBoldText(dl, ImVec2(btnX + (btnW - lblSz.x) * 0.5f,
                            btnY + (btnH - lblSz.y) * 0.5f),
                 label, IM_COL32(255, 255, 255, 255));
    ImGui::PopFont();

    ImGui::SetCursorScreenPos(ImVec2(btnX, btnY));
    if (ImGui::InvisibleButton("##buy", ImVec2(btnW, btnH))) {
        const ImVec2 tap = ImGui::GetIO().MousePos;
        const float fxX = tap.x;
        const float fxY = tap.y;

        if (item.iap) {
            CurrencyFx::getInstance().setQueuedBurstOrigin(fxX, fxY);
            Billing_purchase(item.productId);
            CurrencyFx::getInstance().toast("Opening Google Play...", fxX, btnY,
                                            IM_COL32(255, 255, 255, 255));
            sound = "audios/click.mp3";
        } else {
            int current = (costSlot == 0) ? ProfileManager::getInstance().getCoins()
                                          : ProfileManager::getInstance().getGems();
            if (current >= item.price) {
                Currency_spend(costSlot, item.price);

                if (item.rewardType == "coins") {
                    Currency_award(0, item.rewardAmount);
                    CurrencyFx::getInstance().burst(0, fxX, fxY, 16);
                } else if (item.rewardType == "gems") {
                    Currency_award(1, item.rewardAmount);
                    CurrencyFx::getInstance().burst(1, fxX, fxY, 12);
                }
                sound = "audios/click.mp3";
                if (onPurchase) onPurchase(item);
            } else {
                CurrencyFx::getInstance().toast(
                        costSlot == 1 ? "Not enough gems!" : "Not enough coins!",
                        fxX, btnY, IM_COL32(231, 76, 60, 255));
                sound = "audios/click.mp3";
            }
        }
    }

    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + itemH));
    ImGui::Dummy(ImVec2(itemW, 0.f));

    ImGui::PopID();
    return sound;
}

std::string ImGuiShopPopup::renderImGui() {
    if (!isVisible) return "";

    std::string sound;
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

    ImGui::Begin("##shop_popup", nullptr, kFlags);
    ImGui::BeginDisabled(_isClosing);
    {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList*  dl     = ImGui::GetWindowDrawList();

        dl->AddRect(ImVec2(winPos.x + 4.f, winPos.y + 4.f),
                    ImVec2(winPos.x + scaledW - 4.f, winPos.y + scaledH - 4.f),
                    IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

        ImGui::PushFont(_titleFont);
        const char*  shopLabel = "Shop";
        const ImVec2 labelSz   = ImGui::CalcTextSize(shopLabel);
        drawBoldText(dl, ImVec2(winPos.x + (scaledW - labelSz.x) * 0.5f,
                                winPos.y + (titleH  - labelSz.y) * 0.5f),
                     shopLabel, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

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
            sound = "audios/click.mp3";
            hide();
            if (onClose) onClose();
        }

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
        const int   rows   = (static_cast<int>(items.size()) + kCols - 1) / kCols;

        if (ImGui::BeginChild("##shop_scroll", ImVec2(availW, scrollAreaH),
                              ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar)) {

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

            for (int row = 0; row < rows; ++row) {
                for (int col = 0; col < kCols; ++col) {
                    const int idx = row * kCols + col;
                    if (idx >= static_cast<int>(items.size())) break;
                    ImGui::SetCursorPos(ImVec2(innerPad + col * (itemW + colGap),
                                               topPad + row * (itemH + rowSpc)));
                    std::string cardSound = renderItemCard(items[idx], itemW, itemH);
                    if (!cardSound.empty()) sound = cardSound;
                }
            }

            const float contentH = topPad + rows * (itemH + rowSpc) + topPad;
            ImGui::SetCursorPos(ImVec2(0.f, contentH));
            ImGui::Dummy(ImVec2(1.f, 1.f));
        }
        ImGui::EndChild();

        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        dl->AddRect(ImVec2(winPos.x + hPad, winPos.y + titleH),
                    ImVec2(winPos.x + hPad + availW, winPos.y + titleH + scrollAreaH),
                    IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);
    }
    ImGui::EndDisabled();
    ImGui::End();

    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(6);

    return sound;
}
