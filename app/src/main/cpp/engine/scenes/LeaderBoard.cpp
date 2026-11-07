#include "LeaderBoard.h"
#include "LeaderBoardManager.h"
#include "engine/input/InputManager.h"
#include "../utils/AssetManager.h"
#include "engine/utils/AvatarUtil.h"
#include "data/profile.h"
#include "engine/ui/LottieLoader.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <android/log.h>

#define LOG_TAG "LeaderboardScene"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

static const int kMaxEntries = 50;

// Entries are split evenly across 2 columns: left gets ceil(n/2), right gets the rest.
// n=2 -> 1 left / 1 right, n=50 -> 25 / 25.
static inline int rowsPerColumn(size_t n) {
    return (int)((n + 1) / 2);
}

void LeaderboardScene::init(float W, float H) {
    _W = W;
    _H = H;

    AssetManager::getImagePath("images/ic_prev.png");
    AssetManager::getImagePath("images/ic_refresh.png");
    AssetManager::getImagePath("images/ic_avatar.png");

    refreshFromManager();

    float btnSize = _H * 0.08f;

    backButton.imageName = "images/ic_prev.png";
    backButton.audioName = "audios/click.mp3";
    backButton.bgColor = 0x00000000;
    backButton.cornerRadius = static_cast<int>(btnSize * 0.5f);
    backButton.bounds = {_W * 0.03f, _H * 0.02f, btnSize, btnSize};
    backButton.onClick = [this]() {
        if (onBack) onBack();
    };

    float totalHeight = (float)rowsPerColumn(entries.size()) * rowHeight();
    _maxScroll = std::max(0.f, totalHeight - contentH());
}

void LeaderboardScene::refreshFromManager() {
    entries.clear();
    LeaderboardManager& manager = LeaderboardManager::getInstance();
    auto mgr_entries = manager.getEntries();
    if (mgr_entries.empty()) {
        if (manager.isLoaded()) {
            const std::string error = manager.getError();
            entries.push_back({1, "", error.empty() ? "No players yet" : "Could not load players. Tap refresh.",
                               0, 1, 0, 0, "images/ic_avatar.png"});
            _hasRealData = true;
            LOGD("Leaderboard loaded with no entries");
        } else {
            entries.push_back({1, "", "Loading…", 0, 1, 0, 0, "images/ic_avatar.png"});
            _hasRealData = false;
            LOGD("LeaderboardManager empty; showing placeholder");
        }
        _maxScroll = 0.f;
        return;
    }

    std::stable_sort(mgr_entries.begin(), mgr_entries.end(),
                     [](const auto& a, const auto& b) { return a.rank < b.rank; });

    for (const auto& e : mgr_entries) {
        if ((int)entries.size() >= kMaxEntries) break;   // top 50 only
        entries.push_back({
                                  e.rank, e.uid, e.name, e.score, e.level,
                                  e.wins, e.losses, e.photoUrl
                          });
    }
    _hasRealData = true;
    float totalHeight = (float)rowsPerColumn(entries.size()) * rowHeight();
    _maxScroll = std::max(0.f, totalHeight - contentH());
    _scrollOffset = std::min(_scrollOffset, _maxScroll);
    LOGD("refreshFromManager: %zu entries", entries.size());
}

void LeaderboardScene::show() {
    isVisible = true;
    _animProgress = 0;
    _bgAlpha = 0;
    _scrollOffset = 0;
    InputManager::getInstance().setScrollTarget(this);
}

void LeaderboardScene::hide() {
    isVisible = false;
    InputManager::getInstance().clearScrollTarget();
}

void LeaderboardScene::update(float dt) {
    if (!_hasRealData && LeaderboardManager::getInstance().isLoaded()) {
        refreshFromManager();
    }
    if (!isVisible) return;

    _animProgress = std::min(1.f, _animProgress + dt * 8.f);
    _bgAlpha = std::min(0.92f, _bgAlpha + dt * 12.f);

    if (!_hasRealData) {
        LottieLoader::getInstance().update(dt);
    }
}

float LeaderboardScene::backButtonSize() const {
    return _H * 0.08f;
}

float LeaderboardScene::backX() const {
    return _W * 0.03f;
}

float LeaderboardScene::backY() const {
    return _H * 0.02f;
}

float LeaderboardScene::contentY() const {
    return _H * 0.17f;
}

float LeaderboardScene::contentH() const {
    return _H - contentY() - _H * 0.02f;
}

// Taller rows: only ~25 rows per column now, and avatars/fonts are bigger.
float LeaderboardScene::rowHeight() const {
    return _H * 0.15f;
}

void LeaderboardScene::onScroll(float dy) {
    if (!isVisible) return;
    float newOffset = _scrollOffset + dy * 0.8f;
    _scrollOffset = std::max(0.f, std::min(newOffset, _maxScroll));
}

std::string LeaderboardScene::onTouch(float tx, float ty) {
    return "";
}

std::string LeaderboardScene::onTouchDown(float tx, float ty) {
    return "";
}

std::string LeaderboardScene::onTouchUp(float tx, float ty) {
    if (!isVisible) return "";

    std::string audio = backButton.onTouch(tx, ty);
    if (!audio.empty()) {
        return AssetManager::getAudioPath(audio);
    }

    float refreshBtnSize = _H * 0.08f;
    float refreshX = _W - refreshBtnSize - _W * 0.03f;
    float refreshY = _H * 0.02f;

    if (tx >= refreshX && tx <= refreshX + refreshBtnSize &&
        ty >= refreshY && ty <= refreshY + refreshBtnSize) {
        if (onRefresh) onRefresh();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    return "";
}

std::vector<RenderCommand> LeaderboardScene::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    if (!isVisible) return cmds;

    const float titleH  = _H * 0.10f;
    const float headerH = _H * 0.07f;
    const float cY = contentY();
    const float cH = contentH();
    const float rowH = rowHeight();

    // ---- 2-column geometry ----
    const float colGap = _W * 0.01f;
    const float colW   = (_W - colGap * 3.f) * 0.5f;
    const float colX[2] = { colGap, colGap * 2.f + colW };

    // Offsets inside a column (relative to column left edge)
    const float rankBoxS = rowH * 0.62f;                 // rank badge square size
    const float rankX    = colW * 0.02f;
    const float avS      = rowH * 0.80f;                 // avatar size (bigger)
    const float avX0     = rankX + rankBoxS + colW * 0.02f;
    const float lvlX     = colW * 0.60f;
    const float lvlW     = colW * 0.15f;
    const float scoreX   = colW * 0.75f;
    const float scoreW   = colW * 0.23f;

    // Font sizes (bigger)
    const int fsRank   = (int)(_H * 0.040f);
    const int fsName   = (int)(_H * 0.038f);
    const int fsWL     = (int)(_H * 0.026f);
    const int fsLevel  = (int)(_H * 0.036f);
    const int fsScore  = (int)(_H * 0.044f);
    const int fsHeader = (int)(_H * 0.032f);

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = 0; bg.y = 0; bg.w = _W; bg.h = _H;
    bg.color = 0xFFA35125;
    cmds.push_back(bg);

    // One inset panel per column
    for (int c = 0; c < 2; c++) {
        RenderCommand inset;
        inset.type = RenderCommand::RECT;
        inset.x = colX[c]; inset.y = cY; inset.w = colW; inset.h = cH;
        inset.color = 0xFF703A20;
        inset.cornerRadius = 6;
        cmds.push_back(inset);
    }

    const std::string localUid = ProfileManager::getInstance().isLoggedIn()
                                 ? ProfileManager::getInstance().getUid() : "";

    if (!_hasRealData) {
        float sz = std::min(_W * 0.20f, cH * 0.5f);
        float lx = (_W - sz) * 0.5f;
        float ly = cY + (cH - sz) * 0.5f - _H * 0.03f;
        auto spinner = LottieLoader::getInstance().getRenderCommands(lx, ly, sz, sz);
        cmds.insert(cmds.end(), spinner.begin(), spinner.end());
        addLabelLB(cmds, "Loading leaderboard…", 0, ly + sz + _H * 0.005f, _W, _H * 0.06f,
                   0xFFFFFFFF, (int)(_H * 0.036f), true, 'C');
    }

    // ---- Rows (2 columns) ----
    const int n = (int)entries.size();
    const int leftCount = rowsPerColumn(entries.size());

    if (_hasRealData) {
        for (int c = 0; c < 2; c++) {
            const int first = (c == 0) ? 0 : leftCount;
            const int count = (c == 0) ? leftCount : (n - leftCount);
            const float cx = colX[c];

            for (int r = 0; r < count; r++) {
                const float rowY = cY - _scrollOffset + r * rowH;
                if (rowY + rowH <= cY || rowY >= cY + cH) continue;

                const LeaderboardEntry& entry = entries[first + r];
                const bool isLocal = !localUid.empty() && entry.uid == localUid;

                // Row background
                float pad = rowH * 0.07f;
                RenderCommand rowBg;
                rowBg.type = RenderCommand::RECT;
                rowBg.x = cx + colW * 0.01f; rowBg.y = rowY + pad;
                rowBg.w = colW * 0.98f;      rowBg.h = rowH - pad * 2.f;
                rowBg.color = isLocal ? 0xFF8A4A1E : (r % 2 == 0 ? 0xFF5E2E18 : 0xFF562A16);
                rowBg.cornerRadius = static_cast<int>((rowH - pad * 2.f) * 0.22f);
                rowBg.shadow = isLocal;
                cmds.push_back(rowBg);

                // Rank: rounded square badge (medal colors for top 3)
                unsigned int medal = entry.rank == 1 ? 0xFFFFD700 :
                                     entry.rank == 2 ? 0xFFC0C0C0 :
                                     entry.rank == 3 ? 0xFFCD7F32 : 0xFF2E86DE;
                const bool isMedal = entry.rank >= 1 && entry.rank <= 3;
                char rankStr[8];
                if (isMedal) snprintf(rankStr, sizeof(rankStr), "%d", entry.rank);
                else         snprintf(rankStr, sizeof(rankStr), "#%d", entry.rank);

                float bx = cx + rankX;
                float by = rowY + (rowH - rankBoxS) * 0.5f;
                RenderCommand badge;
                badge.type = RenderCommand::RECT;
                badge.x = bx; badge.y = by; badge.w = rankBoxS; badge.h = rankBoxS;
                badge.color = medal;
                badge.cornerRadius = static_cast<int>(rankBoxS * 0.25f);
                cmds.push_back(badge);
                addLabelLB(cmds, rankStr, bx, by, rankBoxS, rankBoxS,
                           isMedal ? 0xFF462414 : 0xFFFFFFFF, fsRank, true, 'C');

                // Avatar
                float avX = cx + avX0;
                float avY = rowY + (rowH - avS) * 0.5f;
                RenderCommand ring;
                ring.type = RenderCommand::RECT;
                ring.x = avX - 3; ring.y = avY - 3; ring.w = avS + 6; ring.h = avS + 6;
                ring.color = isLocal ? 0xFFFFD700 : 0xFFF4C468;
                ring.cornerRadius = static_cast<int>((avS + 6) * 0.5f);
                cmds.push_back(ring);

                RenderCommand avatar;
                const std::string source = AvatarUtil::resolvePlayerSource(entry.avatar, isLocal);
                AvatarUtil::fillAvatarImage(avatar, source, avX, avY, avS);
                cmds.push_back(avatar);

                // Name + W/L
                float nameX = avX + avS + colW * 0.025f;
                float nameW = (cx + lvlX) - nameX - colW * 0.01f;
                addLabelLB(cmds, isLocal ? (entry.name + " (You)") : entry.name,
                           nameX, rowY + rowH * 0.12f, nameW, rowH * 0.42f,
                           isLocal ? 0xFFFFD700 : 0xFFFFFFFF, fsName, true, 'L');
                char wl[32];
                snprintf(wl, sizeof(wl), "%dW - %dL", entry.wins, entry.losses);
                addLabelLB(cmds, wl, nameX, rowY + rowH * 0.54f, nameW, rowH * 0.32f,
                           0xCCFFE8D0, fsWL, false, 'L');

                // Level
                char levelStr[16];
                snprintf(levelStr, sizeof(levelStr), "Lv %d", entry.level);
                addLabelLB(cmds, levelStr, cx + lvlX, rowY, lvlW, rowH,
                           0xFFF1C40F, fsLevel, true, 'C');

                // Score
                char scoreStr[16];
                snprintf(scoreStr, sizeof(scoreStr), "%d", entry.score);
                addLabelLB(cmds, scoreStr, cx + scoreX, rowY, scoreW - colW * 0.02f, rowH,
                           0xFF2ECC71, fsScore, true, 'R');
            }
        }
    }

    // ---- Title bar (drawn over scrolled rows) ----
    RenderCommand titleBar;
    titleBar.type = RenderCommand::RECT;
    titleBar.x = 0; titleBar.y = 0; titleBar.w = _W; titleBar.h = titleH;
    titleBar.color = 0xFFA35125; titleBar.shadow = true;
    cmds.push_back(titleBar);

    addLabelLB(cmds, "Leaderboard", 0, titleH * 0.18f, _W, titleH * 0.65f,
               0xFFFFFFFF, (int)(_H * 0.055f), true, 'C');

    float btnSize = _H * 0.08f;
    RenderCommand backIcon;
    backIcon.type = RenderCommand::IMAGE;
    backIcon.name = "ic_prev";
    backIcon.imagePath = AssetManager::getImagePath("images/ic_prev.png");
    backIcon.x = _W * 0.03f; backIcon.y = _H * 0.02f;
    backIcon.w = btnSize; backIcon.h = btnSize;
    cmds.push_back(backIcon);

    RenderCommand refreshIcon;
    refreshIcon.type = RenderCommand::IMAGE;
    refreshIcon.name = "ic_refresh";
    refreshIcon.imagePath = AssetManager::getImagePath("images/ic_refresh.png");
    refreshIcon.x = _W - btnSize - _W * 0.03f; refreshIcon.y = _H * 0.02f;
    refreshIcon.w = btnSize; refreshIcon.h = btnSize;
    cmds.push_back(refreshIcon);

    // ---- Column header strip (same strip, headers repeated per column) ----
    RenderCommand headerBg;
    headerBg.type = RenderCommand::RECT;
    headerBg.x = 0; headerBg.y = titleH; headerBg.w = _W; headerBg.h = headerH + _H * 0.005f;
    headerBg.color = 0xFF783818;
    cmds.push_back(headerBg);

    const unsigned int pillColor = 0xFFDEB887;   // burlywood
    const unsigned int pillText  = 0xFF462414;   // dark brown for contrast
    const float pillH = headerH * 0.80f;
    const float pillY = titleH + (headerH - pillH) * 0.5f + _H * 0.0025f;
    const float pillPadX = _H * 0.022f;          // slight horizontal margin around text

    // Pill width hugs the text (approx. bold glyph width) + padding
    auto pillWidth = [&](const char* text) {
        return (float)strlen(text) * fsHeader * 0.66f + pillPadX * 2.f;
    };

    // Anchor = x position inside the column; align: 'C' centered on anchor, 'L' starts at anchor, 'R' ends at anchor
    struct HeaderCell { const char* text; float anchor; char align; };
    const HeaderCell cells[4] = {
            { "RANK",   rankX + rankBoxS * 0.5f,           'C' },
            { "PLAYER", avX0,                               'L' },
            { "LEVEL",  lvlX + lvlW * 0.5f,                'C' },
            { "SCORE",  scoreX + scoreW - colW * 0.015f,   'R' },
    };

    for (int c = 0; c < 2; c++) {
        for (const auto& cell : cells) {
            const float pw = pillWidth(cell.text);
            float px = colX[c] + cell.anchor;
            if (cell.align == 'C') px -= pw * 0.5f;
            else if (cell.align == 'R') px -= pw;

            RenderCommand pill;
            pill.type = RenderCommand::RECT;
            pill.x = px; pill.y = pillY; pill.w = pw; pill.h = pillH;
            pill.color = pillColor;
            pill.cornerRadius = static_cast<int>(pillH * 0.30f);
            cmds.push_back(pill);
            addLabelLB(cmds, cell.text, pill.x, pill.y, pill.w, pill.h,
                       pillText, fsHeader, true, 'C');
        }
    }

    // ---- Fade-in ----
    const float t = std::clamp(_animProgress, 0.f, 1.f);
    const float fade = t * t * (3.f - 2.f * t);
    for (auto& cmd : cmds) {
        if (cmd.type == RenderCommand::IMAGE) continue;
        const unsigned int alpha = (cmd.color >> 24) & 0xFF;
        const unsigned int fadedAlpha = static_cast<unsigned int>(alpha * fade);
        cmd.color = (cmd.color & 0x00FFFFFFu) | (fadedAlpha << 24);
    }

    return cmds;
}

void LeaderboardScene::addLabelLB(std::vector<RenderCommand>& cmds, const std::string& text,
                                  float x, float y, float w, float h, unsigned int color,
                                  int size, bool bold, char align) const {
    RenderCommand rc;
    rc.type = RenderCommand::TEXT;
    rc.name = text;
    rc.x = x; rc.y = y; rc.w = w; rc.h = h;
    rc.textSize = size;
    rc.color = color;
    rc.bold = bold;
    rc.align = align;
    cmds.push_back(rc);
}
