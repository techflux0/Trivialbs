#include "CurrencyBar.h"
#include "data/profile.h"
#include "CurrencyFx.h"
#include "../utils/AssetManager.h"
#include "../utils/AvatarUtil.h"
#include "engine/imgui/imgui.h"
#include <cstdio>
#include <string>
#include <algorithm>
#include <cmath>
#include <android/log.h>

#define LOG_TAG "CurrencyBar"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

// ── Theme palette (matches Leaderboard / Profile popup) ─────────────────────
namespace theme {
    constexpr unsigned int BAR        = 0xFFA35125;  // main brown
    constexpr unsigned int BAR_EDGE   = 0xFF783818;  // darker brown (borders)
    constexpr unsigned int PANEL      = 0xFF5E2E18;  // pill / profile background
    constexpr unsigned int PANEL_DARK = 0xFF3C1C10;  // progress track
    constexpr unsigned int ICON_WELL  = 0xFFF4C468;  // warm gold behind currency icon
    constexpr unsigned int GOLD       = 0xFFFFD700;
    constexpr unsigned int TEXT       = 0xFFFFFFFF;
    constexpr unsigned int SHADOW     = 0x88000000;
}

int CurrencyBar::responsiveTextSize(int baseSize, const std::string& text) {
    int len = static_cast<int>(text.size());
    if (len <= 4) return baseSize;
    if (len == 5) return static_cast<int>(baseSize * 0.82f);
    if (len == 6) return static_cast<int>(baseSize * 0.68f);
    return         static_cast<int>(baseSize * 0.56f);
}

void CurrencyBar::init(float W, float H) {
    float barH  = H * 0.092f;
    float slotW = W * 0.13f;
    float slotH = barH * 0.85f;
    float slotY = (barH - slotH) / 2.f;

    float leftGap = W * 0.02f;
    float gap     = W * 0.015f;

    float profileW       = W * 0.16f;
    float profileH       = barH * 1.4f;
    float profileX       = leftGap;
    float profilePadding = barH * 0.08f;
    float profileY       = profilePadding;

    float settingsW   = barH * 1.0f;
    float settingsX   = profileX + profileW + (W * 0.01f);
    float barPaddingY = barH * 0.08f;
    float settingsY   = barPaddingY + (barH - settingsW) / 2.f;

    float announcementGap = W * 0.01f;
    float announcementX   = settingsX + settingsW + announcementGap;
    float announcementY   = settingsY;

    float titleStart = announcementX + settingsW + (W * 0.02f);

    float rightGap            = W * 0.02f;
    float currencySlotsStartX = W - rightGap - (2 * slotW + gap);

    float iconSz  = slotH * 0.55f;
    float iconPad = slotW * 0.12f;
    float iconY   = slotY + (slotH - iconSz) / 2.f;

    float plusSz  = slotH * 0.75f;
    float plusPad = slotW * 0.05f;
    float plusY   = slotY + (slotH - plusSz) / 2.f;

    bounds = {0.f, 0.f, W, barH};

    struct SlotDef { const char* icon; const char* label; };
    const SlotDef defs[2] = {
            {"images/ic_coin.png", "Gold"},
            {"images/ic_gold.png", "Coins" },
    };

    slots.clear();

    for (int i = 0; i < 2; i++) {
        float ox = currencySlotsStartX + i * (slotW + gap);

        CurrencySlot s;
        s.iconName      = defs[i].icon;
        s.label         = defs[i].label;
        s.maxAmount     = 0;
        s.showFraction  = false;
        s.plusAudio     = "audios/click.mp3";
        s.plusImageName = "images/ic_plus.png";

        s.containerRect = {ox, slotY, slotW, slotH};
        s.iconRect      = {ox + iconPad, iconY, iconSz, iconSz};

        float plusX = ox + slotW - plusSz - plusPad;
        float txtX  = ox + iconPad + iconSz + iconPad * 0.5f;
        float txtW  = plusX - txtX - iconPad * 0.3f;
        s.textRect  = {txtX, slotY, txtW, slotH};
        s.plusRect  = {plusX, plusY, plusSz, plusSz};

        // PHASE 7: plus buttons open the shop; no direct coin grants.
        // (HomeScreen.init() wires all slot onPlus lambdas to shopPopup.show())
        s.onPlus = nullptr;

        slots.push_back(s);
    }

    profileSection = {profileX, profileY, profileW, profileH};

    float titleEnd   = currencySlotsStartX - (W * 0.01f);
    float titleWidth = titleEnd - titleStart;
    titleRect = {titleStart, slotY, titleWidth, slotH};

    settingsIcon     = {settingsX,     settingsY,     settingsW, settingsW};
    announcementIcon = {announcementX, announcementY, settingsW, settingsW};
}

std::string CurrencyBar::onTouch(float tx, float ty) {
    if (!bounds.contains(tx, ty)) return "";

    for (auto& s : slots) {
        if (s.plusRect.contains(tx, ty)) {
            if (s.onPlus) s.onPlus();
            return s.plusAudio;
        }
    }

    if (announcementIcon.contains(tx, ty)) {
        if (onAnnouncementClick) onAnnouncementClick();
        return "audios/click.mp3";
    }
    if (settingsIcon.contains(tx, ty)) {
        if (onSettingsClick) onSettingsClick();
        return "audios/click.mp3";
    }
    if (profileSection.contains(tx, ty)) {
        if (onProfileClick) onProfileClick();
        return "audios/click.mp3";
    }

    return "";
}

// Maps a slot to its live amount in ProfileManager
static int slotAmount(const CurrencySlot& s) {
    const ProfileManager& pm = ProfileManager::getInstance();
    if (s.label == "Coins") return pm.getCoins();
    if (s.label == "Gold")  return pm.getGems();
    return 0;
}

static std::string buildAmountStr(const CurrencySlot& s, int amount) {
    char buf[32];
    if (s.showFraction && s.maxAmount > 0)
        snprintf(buf, sizeof(buf), "%d/%d", amount, s.maxAmount);
    else
        snprintf(buf, sizeof(buf), "%d", amount);
    return buf;
}

// Rounded panel with a darker border ring and soft shadow (shared by pills + profile)
static void addPanel(std::vector<RenderCommand>& cmds, float x, float y, float w, float h,
                     unsigned int fillColor) {
    const float border = 2.5f;
    const int   radius = static_cast<int>(h * 0.45f);

    RenderCommand ring;
    ring.type         = RenderCommand::RECT;
    ring.x = x - border; ring.y = y - border;
    ring.w = w + border * 2.f; ring.h = h + border * 2.f;
    ring.color        = theme::BAR_EDGE;
    ring.cornerRadius = radius + static_cast<int>(border);
    ring.shadow       = true;
    ring.shadowDx     = 0.f;
    ring.shadowDy     = 4.f;
    ring.shadowBlur   = 14.f;
    ring.shadowColor  = theme::SHADOW;
    cmds.push_back(ring);

    RenderCommand bg;
    bg.type         = RenderCommand::RECT;
    bg.x = x; bg.y = y; bg.w = w; bg.h = h;
    bg.color        = fillColor;
    bg.cornerRadius = radius;
    bg.shadow       = false;
    cmds.push_back(bg);

    // Inner highlight (glossy top)
    RenderCommand hl;
    hl.type         = RenderCommand::RECT;
    hl.x = x + 2.f; hl.y = y + 2.f;
    hl.w = w - 4.f; hl.h = h * 0.45f;
    hl.color        = 0x22FFFFFF;
    hl.cornerRadius = radius;
    hl.shadow       = false;
    cmds.push_back(hl);
}

void CurrencyBar::addRenderCommands(std::vector<RenderCommand>& cmds) const {
    const ProfileManager& pm = ProfileManager::getInstance();

    // ── Bar background (unchanged: transparent) ───────────────────────
    RenderCommand bar;
    bar.type         = RenderCommand::RECT;
    bar.x = 0; bar.y = 0; bar.w = bounds.w; bar.h = bounds.h;
    bar.color        = 0x000A0A1A;
    bar.cornerRadius = 0;
    bar.shadow       = false;
    cmds.push_back(bar);

    // ── Title (once, outside slot loop) ───────────────────────────────
    RenderCommand titleBackground;
    titleBackground.type = RenderCommand::IMAGE;
    titleBackground.name = "images/kennyl/PNG/Blue/Double/button_rectangle_depth_gloss.png";
    titleBackground.imagePath = AssetManager::getImagePath(titleBackground.name);
    titleBackground.w = std::min(titleRect.w, titleRect.h * 3.2f);
    titleBackground.x = titleRect.x + (titleRect.w - titleBackground.w) * 0.5f;
    titleBackground.y = titleRect.y - bounds.h * 0.025f;
    titleBackground.h = titleRect.h + bounds.h * 0.05f;
    cmds.push_back(titleBackground);

    RenderCommand titleCmd;
    titleCmd.type     = RenderCommand::TEXT;
    titleCmd.name     = title;
    titleCmd.x        = titleRect.x;
    titleCmd.y        = titleRect.y;
    titleCmd.w        = titleRect.w;
    titleCmd.h        = titleRect.h;
    titleCmd.textSize = static_cast<int>(titleRect.h * 0.5f);
    titleCmd.color    = theme::TEXT;
    titleCmd.bold     = true;
    titleCmd.align    = 'C';
    cmds.push_back(titleCmd);

    // ── Currency slots ────────────────────────────────────────────────
    for (const auto& s : slots) {
        const Rect& pill   = s.containerRect;
        const int   amount = slotAmount(s);

        // Tell the FX overlay where this slot lives so coin/gem bursts land here.
        // label "Coins" => coins (kind 0), label "Gold" => gems (kind 1).
        {
            float tcx = pill.x + 45.f;            // icon sits ~half the 90px fill
            float tcy = pill.y + pill.h * 0.5f;
            if (s.label == "Coins")     CurrencyFx::getInstance().setTarget(0, tcx, tcy);
            else if (s.label == "Gold") CurrencyFx::getInstance().setTarget(1, tcx, tcy);
        }

        // Fill percent (currently informational; fill.w is constant)
        float fillPercent;
        if (s.maxAmount > 0)
            fillPercent = std::min(1.0f, (float)amount / (float)s.maxAmount);
        else
            fillPercent = std::min(1.0f, (float)amount / 5000.f);
        (void)fillPercent;

        // Pill: border ring + dark brown body + gloss
        addPanel(cmds, pill.x, pill.y, pill.w, pill.h, theme::PANEL);

        // Warm gold well behind the icon
        RenderCommand fill;
        fill.type         = RenderCommand::RECT;
        fill.x = pill.x; fill.y = pill.y;
        fill.w = 90.f;   fill.h = pill.h;
        fill.color        = theme::ICON_WELL;
        fill.cornerRadius = static_cast<int>(pill.h * 0.45f);
        fill.shadow       = false;
        cmds.push_back(fill);

        // Icon
        if (!s.iconName.empty()) {
            const float fillWidth = 90.f;
            const float iconSize  = pill.h * 0.55f;

            RenderCommand icon;
            icon.type      = RenderCommand::IMAGE;
            icon.name      = s.iconName;
            icon.x         = pill.x + (fillWidth * 0.5f) - (iconSize * 0.5f);
            icon.y         = pill.y + (pill.h - iconSize) / 2.f;
            icon.w         = iconSize;
            icon.h         = iconSize;
            icon.imagePath = AssetManager::getImagePath(s.iconName);
            cmds.push_back(icon);
        }

        // Smoothly count currency up and down after cloud-confirmed changes.
        float& animatedAmount = (s.label == "Coins") ? _animatedCoins : _animatedGems;
        if (animatedAmount < 0.f) animatedAmount = static_cast<float>(amount);
        else {
            const float blend = std::min(1.f, ImGui::GetIO().DeltaTime * 10.f);
            animatedAmount += (static_cast<float>(amount) - animatedAmount) * blend;
            if (std::fabs(animatedAmount - static_cast<float>(amount)) < 0.5f)
                animatedAmount = static_cast<float>(amount);
        }
        const int shownAmount = std::max(0, static_cast<int>(std::lround(animatedAmount)));
        std::string amtStr  = buildAmountStr(s, shownAmount);
        int         baseSize = static_cast<int>(pill.h * 0.44f);
        int         fontSize = responsiveTextSize(baseSize, amtStr);

        RenderCommand amt;
        amt.type     = RenderCommand::TEXT;
        amt.name     = amtStr;
        amt.x = s.textRect.x; amt.y = s.textRect.y;
        amt.w = s.textRect.w; amt.h = s.textRect.h;
        amt.textSize = fontSize;
        amt.color    = theme::GOLD;
        amt.bold     = true;
        amt.align    = 'C';
        cmds.push_back(amt);

        // Plus button image
        if (!s.plusImageName.empty()) {
            const Rect& pr = s.plusRect;
            RenderCommand plusImg;
            plusImg.type      = RenderCommand::IMAGE;
            plusImg.name      = s.plusImageName;
            plusImg.x = pr.x; plusImg.y = pr.y;
            plusImg.w = pr.w; plusImg.h = pr.h;
            plusImg.imagePath = AssetManager::getImagePath(s.plusImageName);
            cmds.push_back(plusImg);
        }
    }

    // ── Profile section ───────────────────────────────────────────────
    addPanel(cmds, profileSection.x, profileSection.y,
             profileSection.w, profileSection.h, theme::PANEL);

    // Avatar
    const float avatarSize = profileSection.h * 0.7f;
    const float avatarX    = profileSection.x + (profileSection.h - avatarSize) / 2.f;
    const float avatarY    = profileSection.y + (profileSection.h - avatarSize) / 2.f;

    RenderCommand avatar;
    AvatarUtil::fillAvatarImage(avatar, AvatarUtil::resolveLocalSource(),
                                avatarX, avatarY, avatarSize);
    cmds.push_back(avatar);

    const float textAreaX = profileSection.x + avatarSize + (profileSection.h * 0.15f);
    const float textAreaW = profileSection.w - avatarSize - (profileSection.h * 0.15f)
                            - profileSection.h * 0.05f;

    // Keep the username on one line inside the profile panel. Scale long names
    // down first, then ellipsize only if they still cannot fit at a readable size.
    std::string displayName = pm.getPlayerName();
    if (displayName.empty()) displayName = "Player";
    const int baseNameSize = static_cast<int>(profileSection.h * 0.30f);
    const int minNameSize = std::max(12, static_cast<int>(baseNameSize * 0.55f));
    const float safeTextW = std::max(0.f, textAreaW * 0.94f);
    int nameTextSize = baseNameSize;
    if (!displayName.empty()) {
        nameTextSize = std::min(baseNameSize, static_cast<int>(
                safeTextW / (static_cast<float>(displayName.size()) * 0.66f)));
        nameTextSize = std::max(minNameSize, nameTextSize);
        const size_t maxChars = static_cast<size_t>(
                safeTextW / (static_cast<float>(minNameSize) * 0.66f));
        if (displayName.size() > maxChars) {
            if (maxChars > 3) displayName = displayName.substr(0, maxChars - 3) + "...";
            else displayName = displayName.substr(0, maxChars);
            nameTextSize = minNameSize;
        }
    }

    // Username (bigger)
    RenderCommand usernameTxt;
    usernameTxt.type     = RenderCommand::TEXT;
    usernameTxt.name     = displayName;
    usernameTxt.x        = textAreaX;
    usernameTxt.y        = profileSection.y + profileSection.h * 0.08f;
    usernameTxt.w        = textAreaW;
    usernameTxt.h        = profileSection.h * 0.42f;
    usernameTxt.textSize = nameTextSize;
    usernameTxt.color    = theme::TEXT;
    usernameTxt.bold     = true;
    usernameTxt.align    = 'L';
    cmds.push_back(usernameTxt);

    // "LEVEL" label
    const float rowY       = profileSection.y + profileSection.h * 0.52f;
    const float rowH       = profileSection.h * 0.36f;
    const float levelLblW  = profileSection.h * 0.90f;

    RenderCommand levelLbl;
    levelLbl.type     = RenderCommand::TEXT;
    levelLbl.name     = "LEVEL";
    levelLbl.x        = textAreaX;
    levelLbl.y        = rowY;
    levelLbl.w        = levelLblW;
    levelLbl.h        = rowH;
    levelLbl.textSize = static_cast<int>(profileSection.h * 0.24f);
    levelLbl.color    = theme::TEXT;
    levelLbl.bold     = true;
    levelLbl.align    = 'L';
    cmds.push_back(levelLbl);

    char levelStr[16];
    snprintf(levelStr, sizeof(levelStr), "%d", pm.getLevel());   // ← ProfileManager

    const float badgeSz = rowH * 0.95f;
    const float badgeX  = textAreaX + levelLblW + profileSection.h * 0.04f;
    const float badgeY  = rowY + (rowH - badgeSz) * 0.5f;

    RenderCommand badgeRing;
    badgeRing.type         = RenderCommand::RECT;
    badgeRing.x = badgeX - 2.f; badgeRing.y = badgeY - 2.f;
    badgeRing.w = badgeSz + 4.f; badgeRing.h = badgeSz + 4.f;
    badgeRing.color        = 0xFF562A16;
    badgeRing.cornerRadius = static_cast<int>((badgeSz + 4.f) * 0.5f);
    badgeRing.shadow       = false;
    cmds.push_back(badgeRing);

    RenderCommand badge;
    badge.type         = RenderCommand::RECT;
    badge.x = badgeX; badge.y = badgeY; badge.w = badgeSz; badge.h = badgeSz;
    badge.color        = theme::GOLD;
    badge.cornerRadius = static_cast<int>(badgeSz * 0.5f);
    badge.shadow       = false;
    cmds.push_back(badge);

    const float numScale = std::string(levelStr).size() >= 3 ? 0.40f : 0.52f;
    RenderCommand levelNum;
    levelNum.type     = RenderCommand::TEXT;
    levelNum.name     = levelStr;
    levelNum.x = badgeX; levelNum.y = badgeY; levelNum.w = badgeSz; levelNum.h = badgeSz;
    levelNum.textSize = static_cast<int>(badgeSz * numScale * 1.6f);
    levelNum.color    = 0xFF562A16;
    levelNum.bold     = true;
    levelNum.align    = 'C';
    cmds.push_back(levelNum);

    RenderCommand settingsIconCmd;
    settingsIconCmd.type      = RenderCommand::IMAGE;
    settingsIconCmd.name      = "images/ic_settings.png";
    settingsIconCmd.x = settingsIcon.x; settingsIconCmd.y = settingsIcon.y;
    settingsIconCmd.w = settingsIcon.w; settingsIconCmd.h = settingsIcon.h;
    settingsIconCmd.imagePath = AssetManager::getImagePath("images/ic_settings.png");
    cmds.push_back(settingsIconCmd);

    RenderCommand announcementIconCmd;
    announcementIconCmd.type      = RenderCommand::IMAGE;
    announcementIconCmd.name      = "images/ic_ad.png";
    announcementIconCmd.x = announcementIcon.x; announcementIconCmd.y = announcementIcon.y;
    announcementIconCmd.w = announcementIcon.w; announcementIconCmd.h = announcementIcon.h;
    announcementIconCmd.imagePath = AssetManager::getImagePath("images/ic_ad.png");
    cmds.push_back(announcementIconCmd);
}

void CurrencyBar::setMaxAmount(int idx, int maxAmount) {
    if (idx >= 0 && idx < static_cast<int>(slots.size()))
        slots[idx].maxAmount = maxAmount;
}
