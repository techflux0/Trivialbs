#include "Achievements.h"

#include "engine/core/CurrencyFx.h"
#include "engine/input/InputManager.h"
#include "engine/ui/LottieLoader.h"
#include "engine/utils/AssetManager.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <utility>

namespace {
    constexpr int kAchievementCount = 100;
    constexpr std::array<const char*, 10> kTiers = {
            "Rookie", "Rising Star", "Skilled", "Sharp Mind", "Expert",
            "Master", "Champion", "Legend", "Mythic", "Trivia Titan"
    };

    bool maskValue(const std::string& mask, int index) {
        return index >= 0 && index < static_cast<int>(mask.size()) && mask[index] == '1';
    }
}

void AchievementsScene::init(float screenW, float screenH) {
    _W = screenW;
    _H = screenH;
    AssetManager::getImagePath("images/ic_prev.png");
}

void AchievementsScene::show() {
    _visible = true;
    _loading = true;
    _loadFailed = false;
    _errorTimer = 0.f;
    _animProgress = 0.f;
    _bgAlpha = 0.f;
    _scrollOffset = 0.f;
    _claimInFlight.fill(false);
    InputManager::getInstance().setScrollTarget(this);
}

void AchievementsScene::hide() {
    _visible = false;
    InputManager::getInstance().clearScrollTarget();
}

void AchievementsScene::update(float dt) {
    applyCallbackResults();
    if (_errorTimer > 0.f) _errorTimer = std::max(0.f, _errorTimer - dt);
    if (!_visible) return;
    _animProgress = std::min(1.f, _animProgress + dt * 8.f);
    _bgAlpha = std::min(0.94f, _bgAlpha + dt * 10.f);
    if (_loading) LottieLoader::getInstance().update(dt);
}

std::string AchievementsScene::achievementName(int index) {
    char name[48];
    std::snprintf(name, sizeof(name), "%s %d", kTiers[index / 10], index % 10 + 1);
    return name;
}

void AchievementsScene::setData(const std::string& unlockedMask,
                                const std::string& claimedMask,
                                long long lifetimePoints,
                                bool success) {
    std::lock_guard<std::mutex> lock(_callbackMutex);
    _queuedUnlocked = unlockedMask;
    _queuedClaimed = claimedMask;
    _queuedLifetimePoints = lifetimePoints;
    _queuedLoadSuccess = success;
    _hasQueuedData = true;
}

void AchievementsScene::onClaimResult(int index, bool success, bool newlyGranted) {
    if (index < 0 || index >= kAchievementCount) return;
    std::lock_guard<std::mutex> lock(_callbackMutex);
    _queuedClaimResults.push_back({index, success, newlyGranted});
}

void AchievementsScene::applyCallbackResults() {
    std::string unlocked;
    std::string claimed;
    long long lifetimePoints = 0;
    bool loadSuccess = false;
    bool hasData = false;
    std::vector<ClaimResult> results;
    {
        std::lock_guard<std::mutex> lock(_callbackMutex);
        if (_hasQueuedData) {
            unlocked = std::move(_queuedUnlocked);
            claimed = std::move(_queuedClaimed);
            lifetimePoints = _queuedLifetimePoints;
            loadSuccess = _queuedLoadSuccess;
            _hasQueuedData = false;
            hasData = true;
        }
        results.swap(_queuedClaimResults);
    }

    if (hasData) {
        _loading = false;
        _loadFailed = !loadSuccess;
        if (loadSuccess) {
            _unlockedMask = unlocked.size() == kAchievementCount
                            ? unlocked : std::string(kAchievementCount, '0');
            _claimedMask = claimed.size() == kAchievementCount
                           ? claimed : std::string(kAchievementCount, '0');
            _lifetimePoints.store(std::max(0LL, lifetimePoints), std::memory_order_relaxed);
        }
    }

    for (const ClaimResult& result : results) {
        _claimInFlight[result.index] = false;
        if (result.success) {
            _claimedMask[result.index] = '1';
            if (result.newlyGranted) {
                const auto origin = _claimOrigins[result.index];
                CurrencyFx::getInstance().burst(0, origin.first, origin.second, 10);
                CurrencyFx::getInstance().burst(1, origin.first, origin.second, 4);
            }
        } else {
            _errorTimer = 2.5f;
        }
    }
}

void AchievementsScene::onScroll(float dy) {
    if (!_visible) return;
    _scrollOffset = std::clamp(_scrollOffset + dy * 0.8f, 0.f, _maxScroll);
}

std::string AchievementsScene::onTouch(float, float) {
    return {};
}

std::string AchievementsScene::onTouchDown(float, float) {
    return {};
}

std::string AchievementsScene::onTouchUp(float x, float y) {
    if (!_visible) return {};

    const float backSize = _H * 0.08f;
    const Rect backRect{_W * 0.03f, _H * 0.02f, backSize, backSize};
    if (backRect.contains(x, y)) {
        hide();
        if (onBack) onBack();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    if (_loading || _loadFailed) return {};
    for (int i = 0; i < kAchievementCount; ++i) {
        if (!maskValue(_unlockedMask, i) || maskValue(_claimedMask, i) || _claimInFlight[i])
            continue;
        if (!_claimBounds[i].contains(x, y)) continue;
        _claimOrigins[i] = {x, y};
        _claimInFlight[i] = true;
        return "action:achievement_claim:" + std::to_string(i) + "|" +
               AssetManager::getAudioPath("audios/click.mp3");
    }
    for (int i = 0; i < kAchievementCount; ++i) {
        if (!_rowBounds[i].contains(x, y)) continue;
        if (onAchievementSelected)
            onAchievementSelected(i, lifetimePoints());
        return AssetManager::getAudioPath("audios/click.mp3");
    }
    return {};
}

void AchievementsScene::addText(std::vector<RenderCommand>& cmds,
                                const std::string& text,
                                float x, float y, float w, float h,
                                unsigned int color, int size,
                                bool bold, char align) const {
    RenderCommand command;
    command.type = RenderCommand::TEXT;
    command.name = text;
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.color = color;
    command.textSize = size;
    command.bold = bold;
    command.align = align;
    cmds.push_back(std::move(command));
}

std::vector<RenderCommand> AchievementsScene::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    _claimBounds.fill(Rect{0.f, 0.f, 0.f, 0.f});
    _rowBounds.fill(Rect{0.f, 0.f, 0.f, 0.f});
    if (!_visible) return cmds;

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = 0.f; bg.y = 0.f; bg.w = _W; bg.h = _H;
    bg.color = 0xFFA35125;
    cmds.push_back(bg);

    RenderCommand wash;
    wash.type = RenderCommand::RECT;
    wash.x = 0.f; wash.y = 0.f; wash.w = _W; wash.h = _H * 0.3f;
    wash.color = 0x22FFE8D0;
    cmds.push_back(wash);

    const float backSize = _H * 0.08f;
    RenderCommand back;
    back.type = RenderCommand::IMAGE;
    back.name = "images/ic_prev.png";
    back.imagePath = AssetManager::getImagePath(back.name);
    back.x = _W * 0.03f; back.y = _H * 0.02f;
    back.w = backSize; back.h = backSize;
    cmds.push_back(back);

    addText(cmds, "Achievements", _W * 0.18f, _H * 0.015f,
            _W * 0.64f, _H * 0.09f, 0xFFFFFFFF,
            static_cast<int>(_H * 0.050f), true, 'C');

    int unlockedCount = 0;
    int claimedCount = 0;
    for (int i = 0; i < kAchievementCount; ++i) {
        if (maskValue(_unlockedMask, i)) ++unlockedCount;
        if (maskValue(_claimedMask, i)) ++claimedCount;
    }
    char summary[96];
    std::snprintf(summary, sizeof(summary), "%d / %d unlocked     %d rewards claimed",
                  unlockedCount, kAchievementCount, claimedCount);
    addText(cmds, summary, _W * 0.05f, _H * 0.105f, _W * 0.90f, _H * 0.05f,
            0xFFFFE8D0, static_cast<int>(_H * 0.030f), true, 'C');

    const float listTop = _H * 0.18f;
    const float listBottom = _H * 0.98f;
    const float listHeight = listBottom - listTop;
    const float rowHeight = std::max(_H * 0.090f, 80.f);
    const float sectionHeight = std::max(_H * 0.056f, 52.f);
    const float sidePad = _W * 0.035f;
    const float rowGap = _H * 0.009f;
    const float rowX = sidePad;
    const float rowW = _W - sidePad * 2.f;

    RenderCommand frame;
    frame.type = RenderCommand::RECT;
    frame.x = sidePad * 0.45f; frame.y = listTop - _H * 0.006f;
    frame.w = _W - sidePad * 0.9f; frame.h = listHeight + _H * 0.006f;
    frame.color = 0xFF783818;
    frame.cornerRadius = static_cast<int>(_H * 0.014f);
    frame.shadow = true;
    frame.shadowDy = 10.f;
    frame.shadowBlur = 20.f;
    frame.shadowColor = 0x88000000;
    cmds.push_back(frame);

    RenderCommand inset;
    inset.type = RenderCommand::RECT;
    inset.x = sidePad * 0.45f + 3.f; inset.y = listTop - _H * 0.006f + 3.f;
    inset.w = _W - sidePad * 0.9f - 6.f; inset.h = listHeight + _H * 0.006f - 6.f;
    inset.color = 0xFF703A20;
    inset.cornerRadius = static_cast<int>(_H * 0.011f);
    cmds.push_back(inset);

    int unlockedCountTotal = unlockedCount;
    const int pendingCount = kAchievementCount - unlockedCountTotal;
    float contentHeight = 0.f;
    if (unlockedCountTotal > 0)
        contentHeight += sectionHeight + unlockedCountTotal * (rowHeight + rowGap);
    if (pendingCount > 0)
        contentHeight += sectionHeight + pendingCount * (rowHeight + rowGap);
    _maxScroll = std::max(0.f, contentHeight - listHeight);
    _scrollOffset = std::clamp(_scrollOffset, 0.f, _maxScroll);

    if (_loading || _loadFailed) {
        if (_loading) {
            const float spinnerSize = std::min(_W * 0.20f, listHeight * 0.35f);
            const float spinnerX = (_W - spinnerSize) * 0.5f;
            const float spinnerY = listTop + listHeight * 0.20f;
            auto spinner = LottieLoader::getInstance().getRenderCommands(
                    spinnerX, spinnerY, spinnerSize, spinnerSize);
            cmds.insert(cmds.end(), spinner.begin(), spinner.end());
            addText(cmds, "Loading achievements...", 0.f,
                    spinnerY + spinnerSize + _H * 0.015f, _W, _H * 0.06f,
                    0xFFFFFFFF, static_cast<int>(_H * 0.036f), true, 'C');
        } else {
            addText(cmds, "Could not load Play Games achievements. Reopen to retry.",
                    sidePad, listTop + listHeight * 0.15f, rowW, _H * 0.08f,
                    0xFFFFFFFF, static_cast<int>(_H * 0.032f), true, 'C');
        }
        return cmds;
    }

    if (_errorTimer > 0.f) {
        addText(cmds, "Reward claim failed. Please try again.", sidePad,
                _H * 0.145f, rowW, _H * 0.035f, 0xFFFFD0C0,
                static_cast<int>(_H * 0.026f), true, 'C');
    }

    float cursorY = listTop - _scrollOffset;
    auto drawSection = [&](bool unlocked, const char* label, int count) {
        if (count <= 0) return;
        const float headerY = cursorY;
        if (headerY >= listTop && headerY + sectionHeight <= listBottom) {
            RenderCommand sectionBg;
            sectionBg.type = RenderCommand::RECT;
            sectionBg.x = rowX; sectionBg.y = headerY;
            sectionBg.w = rowW; sectionBg.h = sectionHeight * 0.80f;
            sectionBg.color = 0xFF562A16;
            sectionBg.cornerRadius = static_cast<int>(sectionHeight * 0.18f);
            cmds.push_back(sectionBg);
            char text[48];
            std::snprintf(text, sizeof(text), "%s  (%d)", label, count);
            addText(cmds, text, rowX + rowW * 0.035f, headerY,
                    rowW * 0.93f, sectionHeight * 0.80f,
                    unlocked ? 0xFFFFD700 : 0xFFFFE8D0,
                    static_cast<int>(_H * 0.034f), true, 'L');
        }
        cursorY += sectionHeight;

        for (int i = 0; i < kAchievementCount; ++i) {
            if (maskValue(_unlockedMask, i) != unlocked) continue;
            const float y = cursorY;
            const bool visible = y >= listTop && y + rowHeight <= listBottom;
            if (visible) {
                _rowBounds[i] = Rect{rowX, y, rowW, rowHeight};
                RenderCommand row;
                row.type = RenderCommand::RECT;
                row.x = rowX; row.y = y; row.w = rowW; row.h = rowHeight;
                row.color = unlocked ? 0xFF8A4A1E : 0xFF5E2E18;
                row.cornerRadius = static_cast<int>(rowHeight * 0.14f);
                row.shadow = unlocked;
                row.shadowBlur = 8.f;
                row.shadowDy = 3.f;
                cmds.push_back(row);

                if (unlocked) {
                    RenderCommand accent;
                    accent.type = RenderCommand::RECT;
                    accent.x = rowX; accent.y = y;
                    accent.w = rowW * 0.012f; accent.h = rowHeight;
                    accent.color = 0xFFFFD700;
                    accent.cornerRadius = static_cast<int>(rowHeight * 0.14f);
                    cmds.push_back(accent);
                }

                const float textX = rowX + rowW * 0.045f;
                const float textW = rowW * 0.62f;
                addText(cmds, achievementName(i), textX, y + rowHeight * 0.06f,
                        textW, rowHeight * 0.48f,
                        unlocked ? 0xFFFFFFFF : 0xFFFFE8D0,
                        static_cast<int>(_H * 0.036f), true, 'L');

                std::string subLabel;
                if (!unlocked) subLabel = "Pending";
                else if (maskValue(_claimedMask, i)) subLabel = "Claimed";
                else subLabel = "+10 coins  +1 gem";
                addText(cmds, subLabel, textX, y + rowHeight * 0.52f,
                        textW, rowHeight * 0.36f,
                        !unlocked ? 0xCCFFE8D0 :
                        (maskValue(_claimedMask, i) ? 0xFF2ECC71 : 0xFFFFD700),
                        static_cast<int>(_H * 0.027f), true, 'L');

                if (unlocked && !maskValue(_claimedMask, i)) {
                    const float buttonW = rowW * 0.24f;
                    const float buttonH = rowHeight * 0.62f;
                    const float buttonX = rowX + rowW - buttonW - rowW * 0.035f;
                    const float buttonY = y + (rowHeight - buttonH) * 0.5f;
                    const bool waiting = _claimInFlight[i];
                    RenderCommand claim;
                    claim.type = RenderCommand::RECT;
                    claim.x = buttonX; claim.y = buttonY;
                    claim.w = buttonW; claim.h = buttonH;
                    claim.color = waiting ? 0xFF8A6A50 : 0xFF27AE60;
                    claim.cornerRadius = static_cast<int>(buttonH * 0.22f);
                    claim.shadow = !waiting;
                    claim.shadowColor = 0x5530B86A;
                    claim.shadowDy = 3.f;
                    claim.shadowBlur = 8.f;
                    cmds.push_back(claim);
                    addText(cmds, waiting ? "..." : "Claim", buttonX, buttonY,
                            buttonW, buttonH, 0xFFFFFFFF,
                            static_cast<int>(_H * 0.030f), true, 'C');
                    _claimBounds[i] = Rect{buttonX, buttonY, buttonW, buttonH};
                }
            }
            cursorY += rowHeight + rowGap;
        }
    };

    drawSection(true, "Unlocked", unlockedCountTotal);
    drawSection(false, "Pending", pendingCount);
    return cmds;
}