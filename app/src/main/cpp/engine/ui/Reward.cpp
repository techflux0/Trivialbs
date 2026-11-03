#include "Reward.h"
#include "engine/input/InputManager.h"
#include "../utils/AssetManager.h"
#include "engine/core/Types.h"
#include "engine/core/ImGuiManager.h"
#include "engine/imgui/imgui.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <android/log.h>
#define LOG_TAG "RewardPopup"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG,LOG_TAG,__VA_ARGS__)

static void drawBoldText(ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
    dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
    dl->AddText(p, col, text);
    dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
}

void RewardPopup::init(float W, float H) {
    _W=W; _H=H;
    _pW=std::min(W*0.72f,H*0.70f);
    _pH=H*0.72f;
    _pX=(W-_pW)/2.f;
    _pY=(H-_pH)/2.f;

    float btnH=_pH*0.14f;
    float btnW=_pW*0.60f;
    _claimBtn={_pX+(_pW-btnW)/2.f, _pY+_pH-btnH-_pH*0.06f, btnW, btnH};

    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;

        cfg.SizePixels = 35.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _descFont  = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 20.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }
}

void RewardPopup::show() {
    isVisible=true; claimed=false;
    _animProgress=0; _bgAlpha=0; _chestAnim=0; _claimedAnim=0;
    InputManager::getInstance().setScrollTarget(this);
    LOGD("RewardPopup shown, day=%d reward=%d", streakDay, rewardCoins);
}

void RewardPopup::hide() {
    isVisible=false;
    InputManager::getInstance().clearScrollTarget();
}

void RewardPopup::update(float dt) {
    if(!isVisible)return;
    _animProgress=std::min(1.f,_animProgress+dt*8.f);
    _bgAlpha=std::min(0.92f,_bgAlpha+dt*12.f);
    _chestAnim+=dt;
    if(_chestAnim>6.2831853f)_chestAnim-=6.2831853f;
    if(claimed)_claimedAnim=std::min(1.f,_claimedAnim+dt*3.f);
}

std::string RewardPopup::onTouch(float tx, float ty) {
    if(!isVisible)return "";
    float cx=closeX(),cy=closeY(),csz=closeSz();
    if(tx>=cx&&tx<=cx+csz&&ty>=cy&&ty<=cy+csz){
        hide();if(onClose)onClose();return "audios/click.mp3";
    }
    if(!claimed && _claimBtn.contains(tx,ty)){
        claimed=true;
        LOGD("Reward claimed: %d coins", rewardCoins);
        if(onClaimed)onClaimed(streakDay, tx, ty);
        return "audios/chest_open.wav";
    }
    return "";
}

std::vector<RenderCommand> RewardPopup::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    if(!isVisible)return cmds;

    float r=static_cast<int>(_pW*0.05f);

    RenderCommand ov; ov.type=RenderCommand::RECT;
    ov.x=0;ov.y=0;ov.w=_W;ov.h=_H;
    ov.color=(uint32_t)(_bgAlpha*255)<<24; cmds.push_back(ov);

    float glowScale=1.f+0.04f*std::sin(_chestAnim*3.f);
    float glowW=(_pW+40)*glowScale, glowH=(_pH+40)*glowScale;
    float glowX=_pX+(_pW-glowW)/2.f, glowY=_pY+(_pH-glowH)/2.f;
    RenderCommand glow; glow.type=RenderCommand::RECT;
    glow.x=glowX;glow.y=glowY;glow.w=glowW;glow.h=glowH;
    glow.color=0x22FFD700;glow.cornerRadius=r+24; cmds.push_back(glow);

    RenderCommand border; border.type=RenderCommand::RECT;
    border.x=_pX-3;border.y=_pY-3;border.w=_pW+6;border.h=_pH+6;
    border.color=0xFFFFD700;border.cornerRadius=r+3; cmds.push_back(border);

    RenderCommand panel; panel.type=RenderCommand::RECT;
    panel.x=_pX;panel.y=_pY;panel.w=_pW;panel.h=_pH;
    panel.color=0xFF0F0F2F;panel.cornerRadius=r;
    panel.shadow=true;panel.shadowDy=16;panel.shadowBlur=40;panel.shadowColor=0xCC000000;
    cmds.push_back(panel);

    float titleH=_pH*0.14f;
    RenderCommand tbar; tbar.type=RenderCommand::RECT;
    tbar.x=_pX;tbar.y=_pY;tbar.w=_pW;tbar.h=titleH;
    tbar.color=0xCC1A1A3A;tbar.cornerRadius=r; cmds.push_back(tbar);
    RenderCommand title; title.type=RenderCommand::TEXT; title.name="DAILY REWARD";
    title.x=_pX;title.y=_pY+titleH*0.12f;title.w=_pW;title.h=titleH*0.76f;
    title.textSize=static_cast<int>(titleH*0.52f);title.color=0xFFFFD700;title.bold=true;title.align='C';
    cmds.push_back(title);

    float csz=closeSz(),cx=closeX(),cy=closeY();
    RenderCommand cb; cb.type=RenderCommand::RECT;
    cb.x=cx;cb.y=cy;cb.w=csz;cb.h=csz;cb.color=0xFFE74C3C;cb.cornerRadius=static_cast<int>(csz*0.5f);
    cmds.push_back(cb);
    RenderCommand ct; ct.type=RenderCommand::TEXT; ct.name="X";
    ct.x=cx;ct.y=cy;ct.w=csz;ct.h=csz;ct.textSize=static_cast<int>(csz*0.55f);ct.color=0xFFFFFFFF;ct.bold=true;ct.align='C';
    cmds.push_back(ct);

    float dotY=_pY+titleH+_H*0.018f;
    float dotH=_H*0.04f;
    float dotW=dotH;
    float dotSpacing=(float)(_pW-dotW*7.f)/8.f;
    float dotStartX=_pX+dotSpacing;
    for(int d=0;d<7;d++){
        float dx=dotStartX+d*(dotW+dotSpacing);
        bool active=(d+1<=streakDay);
        RenderCommand dot; dot.type=RenderCommand::RECT;
        dot.x=dx;dot.y=dotY;dot.w=dotW;dot.h=dotH;
        dot.color=active?0xFFFFD700:0xFF2A2A4A;dot.cornerRadius=static_cast<int>(dotH*0.5f);
        if(active){dot.shadow=true;dot.shadowDy=3;dot.shadowBlur=8;dot.shadowColor=0x66FFD700;}
        cmds.push_back(dot);
        char dayStr[4];snprintf(dayStr,sizeof(dayStr),"%d",d+1);
        RenderCommand dayTxt; dayTxt.type=RenderCommand::TEXT; dayTxt.name=dayStr;
        dayTxt.x=dx;dayTxt.y=dotY;dayTxt.w=dotW;dayTxt.h=dotH;
        dayTxt.textSize=static_cast<int>(dotH*0.52f);dayTxt.color=active?0xFF0F0F2F:0x55FFFFFF;dayTxt.bold=true;dayTxt.align='C';
        cmds.push_back(dayTxt);
    }

    float chestSz=std::min(_pW*0.45f,_pH*0.38f);
    float shake=(claimed?0.f:std::sin(_chestAnim*12.f)*5.f);
    float chestX=_pX+(_pW-chestSz)/2.f+shake;
    float chestY=_pY+_pH*0.28f;

    RenderCommand chestGlow; chestGlow.type=RenderCommand::RECT;
    float gs=chestSz+30.f;
    chestGlow.x=chestX+(chestSz-gs)/2.f;chestGlow.y=chestY+(chestSz-gs)/2.f;
    chestGlow.w=gs;chestGlow.h=gs;
    chestGlow.color=(uint32_t)((0.25f+0.08f*std::sin(_chestAnim*4.f))*255.f)<<24|0x00FFD700;
    chestGlow.cornerRadius=static_cast<int>(gs*0.5f); cmds.push_back(chestGlow);

    RenderCommand chest; chest.type=RenderCommand::IMAGE;
    chest.name="images/ic_chest.png";
    chest.x=chestX;chest.y=chestY;chest.w=chestSz;chest.h=chestSz;
    chest.imagePath=AssetManager::getImagePath("images/ic_chest.png");
    cmds.push_back(chest);

    char rewardStr[32];
    snprintf(rewardStr,sizeof(rewardStr),"+%d COINS",rewardCoins);
    float rewardY=chestY+chestSz+_H*0.012f;
    float rewardH=_H*0.055f;
    RenderCommand reward; reward.type=RenderCommand::TEXT; reward.name=rewardStr;
    reward.x=_pX;reward.y=rewardY;reward.w=_pW;reward.h=rewardH;
    reward.textSize=static_cast<int>(rewardH*0.75f);reward.color=0xFFFFD700;reward.bold=true;reward.align='C';
    cmds.push_back(reward);

    const Rect& btn=_claimBtn;
    uint32_t btnColor=claimed?0xFF27AE60:0xFFE74C3C;
    RenderCommand btnBg; btnBg.type=RenderCommand::RECT;
    btnBg.x=btn.x;btnBg.y=btn.y;btnBg.w=btn.w;btnBg.h=btn.h;
    btnBg.color=btnColor;btnBg.cornerRadius=static_cast<int>(btn.h*0.25f);
    btnBg.shadow=true;btnBg.shadowDy=6;btnBg.shadowBlur=18;
    btnBg.shadowColor=claimed?0x66008800:0x66880000;
    cmds.push_back(btnBg);
    const char* btnLabel=claimed?"✓  CLAIMED!":"CLAIM REWARD";
    RenderCommand btnTxt; btnTxt.type=RenderCommand::TEXT; btnTxt.name=btnLabel;
    btnTxt.x=btn.x;btnTxt.y=btn.y;btnTxt.w=btn.w;btnTxt.h=btn.h;
    btnTxt.textSize=static_cast<int>(btn.h*0.42f);btnTxt.color=0xFFFFFFFF;btnTxt.bold=true;btnTxt.align='C';
    cmds.push_back(btnTxt);

    return cmds;
}

std::string RewardPopup::renderImGui() {
    if (!isVisible) return "";

    if (!_texturesLoaded && ImGuiManager::getInstance().isInitialized()) {
        _closeTex = ImGuiManager::getInstance().loadTexture("images/ic_close.png");
        _chestTex = ImGuiManager::getInstance().loadTexture("images/ic_chest.png");
        _texturesLoaded = true;
    }
    if (!_titleFont && ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ImFontConfig cfg;
        cfg.SizePixels = 35.0f; _titleFont = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 24.0f; _descFont  = io.Fonts->AddFontDefault(&cfg);
        cfg.SizePixels = 20.0f; _btnFont   = io.Fonts->AddFontDefault(&cfg);
    }

    std::string sound;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::GetBackgroundDrawList()->AddRectFilled(
            ImVec2(0.f, 0.f),
            ImVec2(io.DisplaySize.x, io.DisplaySize.y),
            IM_COL32(0, 0, 0, static_cast<int>(_bgAlpha * 220.f)));

    const float easeT = 1.f - _animProgress;
    const float scale = 0.9f + (1.f - easeT * easeT * easeT) * 0.1f;

    const float popupW   = _W * 0.60f;
    const float popupH   = _H * 0.88f;
    const float scaledW  = popupW * scale;
    const float scaledH  = popupH * scale;
    const float popupX   = (_W - scaledW) * 0.5f;
    const float popupY   = (_H - scaledH) * 0.5f;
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

    ImGui::Begin("##reward_popup", nullptr, kFlags);
    {
        const ImVec2 p  = ImGui::GetWindowPos();
        ImDrawList*  dl = ImGui::GetWindowDrawList();

        dl->AddRect(ImVec2(p.x + 4.f, p.y + 4.f),
                    ImVec2(p.x + scaledW - 4.f, p.y + scaledH - 4.f),
                    IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

        ImGui::PushFont(_titleFont);
        const char*  title   = "Rewards";
        const ImVec2 titleSz = ImGui::CalcTextSize(title);
        drawBoldText(dl, ImVec2(p.x + (scaledW - titleSz.x) * 0.5f,
                                p.y + (titleH  - titleSz.y) * 0.5f),
                     title, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

        const float csz = titleH * 0.62f;
        const float csx = p.x + scaledW - csz - scaledW * 0.03f;
        const float csy = p.y + (titleH - csz) * 0.5f;

        ImGui::SetCursorScreenPos(ImVec2(csx, csy));
        const bool doClose  = ImGui::InvisibleButton("##close_reward", ImVec2(csz, csz));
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

        const float hPad     = popupW * 0.025f;
        const float availW   = scaledW - hPad * 2.f;
        const float innerPad = availW * 0.03f;
        const float gridW    = availW - innerPad * 2.f;
        const float colGap   = popupW * 0.025f;
        const float itemW    = (gridW - colGap * 2.f) / 3.f;
        const float itemH    = scaledH * 0.42f;
        const float rowGap   = scaledH * 0.025f;
        const float topPad   = scaledH * 0.02f;

        const float bottomMargin = scaledH * 0.04f;
        const float claimAllH    = scaledH * 0.075f;
        const float timerReserve = scaledH * 0.045f;
        const float footerGap    = scaledH * 0.02f;

        const float buttonTopY = scaledH - bottomMargin - claimAllH;
        const float timerY     = buttonTopY - timerReserve;
        const float footerTopY = timerY - footerGap;

        const float childY = titleH;
        const float childH = footerTopY - childY;

        int claimable = 0;
        for (int day = 1; day <= 7; ++day) {
            const bool isClaimed = (claimedMask & (1 << (day - 1))) != 0;
            if (day <= eligibleThrough && !isClaimed) claimable++;
        }

        ImGui::SetCursorScreenPos(ImVec2(p.x + hPad, p.y + childY));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(112, 58, 32, 255));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.f);

        if (ImGui::BeginChild("##reward_scroll", ImVec2(availW, childH),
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

            const int rows = 3;

            for (int day = 1; day <= 7; ++day) {
                const int  idx = day - 1;
                const int  row = idx / 3;
                const int  col = idx % 3;
                const bool isClaimed = (claimedMask & (1 << idx)) != 0;
                const bool canClaim  = day <= eligibleThrough && !isClaimed;

                ImGui::SetCursorPos(ImVec2(innerPad + col * (itemW + colGap),
                                           topPad + row * (itemH + rowGap)));
                ImGui::PushID(day);
                const ImVec2 cp = ImGui::GetCursorScreenPos();

                const ImVec2& mpos = io.MousePos;
                const bool hovered = mpos.x >= cp.x && mpos.x <= cp.x + itemW &&
                                     mpos.y >= cp.y && mpos.y <= cp.y + itemH;
                cdl->AddRectFilled(cp, ImVec2(cp.x + itemW, cp.y + itemH),
                                   hovered ? IM_COL32(100, 50, 28, 255) : IM_COL32(86, 42, 22, 255), 6.f);
                cdl->AddRect(cp, ImVec2(cp.x + itemW, cp.y + itemH),
                             (canClaim || hovered) ? IM_COL32(244, 196, 104, 230) : IM_COL32(60, 28, 16, 255),
                             6.f, 0, 1.5f);

                const float cardTopPad = itemH * 0.06f;
                float textBottom = cardTopPad;

                ImGui::PushFont(_descFont);
                char dayText[16];
                std::snprintf(dayText, sizeof(dayText), "DAY %d", day);
                const ImVec2 daySz = ImGui::CalcTextSize(dayText);
                drawBoldText(cdl, ImVec2(cp.x + (itemW - daySz.x) * 0.5f, cp.y + textBottom),
                             dayText, IM_COL32(255, 255, 255, 255));
                textBottom += daySz.y;
                ImGui::PopFont();

                ImGui::PushFont(_btnFont);
                char amount[32];
                std::snprintf(amount, sizeof(amount), "%d COINS", day * 100);
                const ImVec2 amountSz = ImGui::CalcTextSize(amount);
                drawBoldText(cdl, ImVec2(cp.x + (itemW - amountSz.x) * 0.5f, cp.y + textBottom + 1.f),
                             amount, IM_COL32(255, 215, 0, 255));
                textBottom += amountSz.y + 1.f;

                if (day == 7) {
                    const char*  gemsText = "+2 GEMS";
                    const ImVec2 gemsSz   = ImGui::CalcTextSize(gemsText);
                    drawBoldText(cdl, ImVec2(cp.x + (itemW - gemsSz.x) * 0.5f, cp.y + textBottom + 1.f),
                                 gemsText, IM_COL32(255, 215, 0, 255));
                    textBottom += gemsSz.y + 1.f;
                }
                ImGui::PopFont();

                const float btnH = itemH * 0.24f;
                const float btnW = itemW * 0.72f;
                const float btnX = cp.x + (itemW - btnW) * 0.5f;
                const float btnY = cp.y + itemH - btnH - itemH * 0.06f;

                const float iconAreaTop = cp.y + textBottom + itemH * 0.02f;
                const float iconAreaH   = btnY - iconAreaTop - itemH * 0.02f;
                const float iconSz = std::max(10.f, std::min(std::min(iconAreaH, itemH * 0.35f), itemW * 0.40f));
                const float shake  = canClaim ? std::sin(_chestAnim * 12.f + day) * 3.f : 0.f;
                const float iconX  = cp.x + (itemW - iconSz) * 0.5f + shake;
                const float iconY  = iconAreaTop + (iconAreaH - iconSz) * 0.5f;

                if (_chestTex)
                    cdl->AddImage(_chestTex, ImVec2(iconX, iconY), ImVec2(iconX + iconSz, iconY + iconSz));
                else
                    cdl->AddRectFilled(ImVec2(iconX, iconY), ImVec2(iconX + iconSz, iconY + iconSz),
                                       IM_COL32(70, 36, 20, 200), 4.f);

                const bool btnHov = ImGui::IsMouseHoveringRect(ImVec2(btnX, btnY),
                                                               ImVec2(btnX + btnW, btnY + btnH));
                const ImU32 btnClr = isClaimed ? (btnHov ? IM_COL32(59, 194, 116, 255) : IM_COL32(39, 174, 96, 255))
                                               : canClaim ? (btnHov ? IM_COL32(72, 172, 239, 255) : IM_COL32(52, 152, 219, 255))
                                                          : IM_COL32(74, 79, 107, 255);
                const ImU32 btnShdClr = isClaimed ? IM_COL32(39, 174, 96, 70)
                                                  : canClaim ? IM_COL32(52, 152, 219, 70)
                                                             : IM_COL32(0, 0, 0, 40);

                cdl->AddRectFilled(ImVec2(btnX + 2.f, btnY + 3.f),
                                   ImVec2(btnX + btnW + 2.f, btnY + btnH + 3.f),
                                   btnShdClr, btnH * 0.4f);
                cdl->AddRectFilled(ImVec2(btnX, btnY), ImVec2(btnX + btnW, btnY + btnH),
                                   btnClr, btnH * 0.4f);

                ImGui::PushFont(_btnFont);
                const char*  btnText   = isClaimed ? "CLAIMED" : (canClaim ? "CLAIM" : "LOCKED");
                const ImVec2 btnTextSz = ImGui::CalcTextSize(btnText);
                drawBoldText(cdl, ImVec2(btnX + (btnW - btnTextSz.x) * 0.5f,
                                         btnY + (btnH - btnTextSz.y) * 0.5f),
                             btnText, IM_COL32(255, 255, 255, 255));
                ImGui::PopFont();

                ImGui::SetCursorScreenPos(ImVec2(btnX, btnY));
                if (ImGui::InvisibleButton("##claim_day", ImVec2(btnW, btnH)) && canClaim) {
                    if (onClaimed) onClaimed(day, io.MousePos.x, io.MousePos.y);
                    sound = "audios/chest_open.wav";
                }

                ImGui::SetCursorScreenPos(ImVec2(cp.x, cp.y + itemH));
                ImGui::Dummy(ImVec2(itemW, 0.f));
                ImGui::PopID();
            }

            const float contentH = topPad + rows * (itemH + rowGap) + topPad;
            ImGui::SetCursorPos(ImVec2(0.f, contentH));
            ImGui::Dummy(ImVec2(1.f, 1.f));
        }
        ImGui::EndChild();

        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        dl->AddRect(ImVec2(p.x + hPad, p.y + childY),
                    ImVec2(p.x + hPad + availW, p.y + childY + childH),
                    IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);

        const float claimAllW = scaledW * 0.46f;
        const float claimAllX = p.x + (scaledW - claimAllW) * 0.5f;
        const float claimAllY = p.y + buttonTopY;

        const bool claimAllHov = ImGui::IsMouseHoveringRect(ImVec2(claimAllX, claimAllY),
                                                            ImVec2(claimAllX + claimAllW, claimAllY + claimAllH));
        const ImU32 claimAllClr = claimable > 0 ? (claimAllHov ? IM_COL32(241, 90, 73, 255) : IM_COL32(231, 76, 60, 255))
                                                : IM_COL32(74, 79, 107, 255);
        const ImU32 claimAllShd = claimable > 0 ? IM_COL32(231, 76, 60, 70) : IM_COL32(0, 0, 0, 40);

        dl->AddRectFilled(ImVec2(claimAllX + 2.f, claimAllY + 3.f),
                          ImVec2(claimAllX + claimAllW + 2.f, claimAllY + claimAllH + 3.f),
                          claimAllShd, claimAllH * 0.4f);
        dl->AddRectFilled(ImVec2(claimAllX, claimAllY),
                          ImVec2(claimAllX + claimAllW, claimAllY + claimAllH),
                          claimAllClr, claimAllH * 0.4f);

        ImGui::PushFont(_btnFont);
        const char*  claimAllLabel = claimable > 0 ? "CLAIM ALL" : "NO REWARDS READY";
        const ImVec2 claimAllSz    = ImGui::CalcTextSize(claimAllLabel);
        drawBoldText(dl, ImVec2(claimAllX + (claimAllW - claimAllSz.x) * 0.5f,
                                claimAllY + (claimAllH - claimAllSz.y) * 0.5f),
                     claimAllLabel, IM_COL32(255, 255, 255, 255));
        ImGui::PopFont();

        ImGui::SetCursorScreenPos(ImVec2(claimAllX, claimAllY));
        if (ImGui::InvisibleButton("##claim_all", ImVec2(claimAllW, claimAllH)) && claimable > 0) {
            if (onClaimAll) onClaimAll(io.MousePos.x, io.MousePos.y);
            sound = "audios/chest_open.wav";
        }

        if (claimable == 0 && secondsUntilNext > 0) {
            ImGui::PushFont(_btnFont);
            char timer[64];
            const long long h = secondsUntilNext / 3600;
            const long long m = (secondsUntilNext % 3600) / 60;
            const long long s = secondsUntilNext % 60;
            std::snprintf(timer, sizeof(timer), "NEXT REWARD IN %02lld:%02lld:%02lld", h, m, s);
            const ImVec2 timerSz = ImGui::CalcTextSize(timer);
            drawBoldText(dl, ImVec2(p.x + (scaledW - timerSz.x) * 0.5f, p.y + timerY),
                         timer, IM_COL32(255, 255, 255, 255));
            ImGui::PopFont();
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(6);

    return sound;
}
