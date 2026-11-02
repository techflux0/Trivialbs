#include "QuickPlay.h"
#include "QuickPlayInternal.h"
#include "engine/ui/GameOverScreen.h"
#include "engine/core/QuizManager.h"
#include "engine/network/SharedQuiz.h"
#include "jni/quiz.h"
#include "engine/utils/AssetManager.h"
#include "engine/utils/AvatarUtil.h"
#include "engine/ui/LottieLoader.h"
#include "data/profile.h"
#include "jni/currency.h"
#include <cmath>
#include <algorithm>
#include <random>
#include <chrono>
#include <android/log.h>
#include <ctime>
#include <cstdlib>

#define LOG_TAG "QuickPlay"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace {
    struct QuizGeom {
        float lx, lw, rx, rw, py, ph, titleH, timerX, timerW, contentX, contentW, playersX, playersW, qY;
    };

    QuizGeom quizGeom(float W, float H) {
        QuizGeom g;
        const float pad = W * 0.016f;
        g.lx = W * 0.03f;
        g.lw = W * 0.62f;
        g.rx = g.lx + g.lw + W * 0.015f;
        g.rw = W * 0.97f - g.rx;
        g.py = H * 0.13f;
        g.ph = H * 0.84f;
        g.titleH = H * 0.085f;
        g.timerW = W * 0.022f;
        g.timerX = g.lx + pad;
        g.contentX = g.timerX + g.timerW + pad;
        g.contentW = g.lx + g.lw - pad - g.contentX;
        g.playersX = g.rx + pad;
        g.playersW = g.rw - pad * 2.f;
        g.qY = g.py + g.titleH + H * 0.012f;
        return g;
    }

    void addBox(std::vector<RenderCommand>& cmds, float x, float y, float w, float h, float H) {
        const int rad = (int)(H * 0.014f);
        const float fi = std::max(2.f, H * 0.004f);
        RenderCommand frame;
        frame.type = RenderCommand::RECT;
        frame.x = x; frame.y = y; frame.w = w; frame.h = h;
        frame.color = 0xFF783818; frame.cornerRadius = rad;
        frame.shadow = true; frame.shadowDy = 12; frame.shadowBlur = 24; frame.shadowColor = 0x88000000;
        cmds.push_back(frame);

        RenderCommand panel;
        panel.type = RenderCommand::RECT;
        panel.x = x + fi; panel.y = y + fi; panel.w = w - fi * 2.f; panel.h = h - fi * 2.f;
        panel.color = 0xFFA35125; panel.cornerRadius = std::max(0, rad - (int)fi);
        cmds.push_back(panel);
    }
}

std::vector<RenderCommand> QuickPlayScreen::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    if (_W <= 0 || _H <= 0 || !_isVisible) return cmds;

    RenderCommand bg;
    bg.type  = RenderCommand::RECT;
    bg.x = 0; bg.y = 0; bg.w = _W; bg.h = _H;
    bg.color = 0xFFA35125;
    cmds.push_back(bg);

    RenderCommand wash;
    wash.type = RenderCommand::RECT;
    wash.x = 0; wash.y = 0; wash.w = _W; wash.h = _H * 0.3f;
    wash.color = 0x22FFE8D0;
    cmds.push_back(wash);

    addStatusBar(cmds);

    if (_loadingQuiz) {
        addLoadingScreen(cmds);
        return cmds;
    }

    switch (_state) {
        case State::CONNECTING:
            addLoadingScreen(cmds);
            break;

        case State::MATCHMAKING:
            addMatchmakingPanel(cmds);
            break;

        case State::QUIZ_ACTIVE:
            addQuizPanel(cmds);
            break;

        case State::QUIZ_RESULT:
            addQuizPanel(cmds);
            break;

        case State::GAME_OVER:
            addResultPanel(cmds);
            break;
    }

    return cmds;
}

void QuickPlayScreen::addStatusBar(std::vector<RenderCommand>& cmds) const {
    float backBtnSz = _H * 0.08f;
    float bx = _W * 0.03f;
    float by = _H * 0.02f;

    RenderCommand backShadow;
    backShadow.type         = RenderCommand::RECT;
    backShadow.x = bx + 2; backShadow.y = by + 2;
    backShadow.w = backBtnSz; backShadow.h = backBtnSz;
    backShadow.color        = 0x44000000;
    backShadow.cornerRadius = (int)(backBtnSz * 0.5f);
    cmds.push_back(backShadow);

    RenderCommand backIcon;
    backIcon.type      = RenderCommand::IMAGE;
    backIcon.name      = "ic_prev";
    backIcon.imagePath = AssetManager::getImagePath("images/ic_prev.png");
    backIcon.x = bx; backIcon.y = by;
    backIcon.w = backBtnSz; backIcon.h = backBtnSz;
    cmds.push_back(backIcon);

    addLabel(cmds, "Quick Play",
             _W * 0.15f, _H * 0.01f, _W * 0.70f, _H * 0.1f,
             0xFFFFFFFF, (int)(_H * 0.055f), true, 'C');

    float statusW = _W * 0.18f;
    float statusH = _H * 0.065f;
    float statusX = _W - statusW - _W * 0.03f;
    float statusY = _H * 0.025f;

    RenderCommand statusBg;
    statusBg.type         = RenderCommand::RECT;
    statusBg.x = statusX; statusBg.y = statusY;
    statusBg.w = statusW; statusBg.h = statusH;
    statusBg.color        = 0xFF703A20;
    statusBg.cornerRadius = (int)(statusH * 0.3f);
    statusBg.shadow       = true;
    cmds.push_back(statusBg);

    std::string statusText = std::to_string(_players.size()) + "/" + std::to_string(kMaxPlayers);
    addLabel(cmds, statusText, statusX, statusY, statusW, statusH,
             0xFFFFFFFF, (int)(statusH * 0.55f), true, 'C');

    addLabel(cmds, _statusMsg,
             _W * 0.02f, _H * 0.10f, _W * 0.96f, _H * 0.035f,
             0xFFFFE8D0, (int)(_H * 0.022f), true, 'C');
}

void QuickPlayScreen::addLoadingScreen(std::vector<RenderCommand>& cmds) const {
    float centerX  = _W * 0.5f;
    float centerY  = _H * 0.4f;
    float animSize = std::min(_W, _H) * 0.25f;

    auto lottieCmds = LottieLoader::getInstance().getRenderCommands(
            centerX - animSize * 0.5f,
            centerY - animSize * 0.5f,
            animSize, animSize);
    cmds.insert(cmds.end(), lottieCmds.begin(), lottieCmds.end());

    int dotCount = (int)(_loadingAnimTime * 2.f) % 4;
    std::string base = _loadingQuiz ? "Loading questions" : "Connecting";
    std::string loadingText = base + std::string(dotCount, '.');
    addLabel(cmds, loadingText,
             0, centerY + animSize * 0.6f, _W, _H * 0.06f,
             0xFFFFFFFF, (int)(_H * 0.035f), true, 'C');
}

void QuickPlayScreen::addMatchmakingPanel(std::vector<RenderCommand>& cmds) const {
    int dots = (int)(_loadingAnimTime * 2.f) % 4;
    addLabel(cmds, "Finding Match" + std::string(dots, '.'),
             0, _H * 0.155f, _W, _H * 0.06f,
             0xFFFFFFFF, (int)(_H * 0.045f), true, 'C');

    float slotW = _W * 0.56f;
    float slotH = _H * 0.125f;
    float slotX = (_W - slotW) / 2.f;
    float slotGapY = _H * 0.018f;
    float startY = _H * 0.235f;

    RenderCommand panel;
    panel.type = RenderCommand::RECT;
    panel.x = slotX - _W * 0.02f; panel.y = startY - _H * 0.015f;
    panel.w = slotW + _W * 0.04f;
    panel.h = kMaxPlayers * slotH + (kMaxPlayers - 1) * slotGapY + _H * 0.03f;
    panel.color = 0xFF783818; panel.cornerRadius = (int)(_H * 0.014f);
    panel.shadow = true;
    cmds.push_back(panel);

    for (int i = 0; i < kMaxPlayers; ++i) {
        const PlayerInfo* player = (i < (int)_players.size()) ? &_players[i] : nullptr;
        float y = startY + i * (slotH + slotGapY);

        RenderCommand slotBg;
        slotBg.type         = RenderCommand::RECT;
        slotBg.x = slotX; slotBg.y = y;
        slotBg.w = slotW; slotBg.h = slotH;
        slotBg.color        = player ? ((player->playerNr == _localPlayerNr) ? 0xFF8A4A1E : 0xFF703A20)
                                     : 0x55462414;
        slotBg.cornerRadius = (int)(slotH * 0.24f);
        cmds.push_back(slotBg);

        float avatarSize = slotH * 0.70f;
        float avatarX    = slotX + _W * 0.02f;
        float avatarY    = y + (slotH - avatarSize) / 2.f;

        RenderCommand avatarBg;
        avatarBg.type         = RenderCommand::RECT;
        avatarBg.x = avatarX; avatarBg.y = avatarY;
        avatarBg.w = avatarSize; avatarBg.h = avatarSize;
        avatarBg.color        = player ? 0xFFF4C468 : 0x33FFFFFF;
        avatarBg.cornerRadius = (int)(avatarSize * 0.5f);
        cmds.push_back(avatarBg);

        if (player) {
            RenderCommand avatar;
            const bool isLocal = (player->playerNr == _localPlayerNr);
            const std::string source = AvatarUtil::resolvePlayerSource(player->avatarUrl, isLocal);
            AvatarUtil::fillAvatarImage(avatar, source, avatarX, avatarY, avatarSize);
            cmds.push_back(avatar);

            float lb = avatarSize * 0.42f;
            float bx = avatarX + avatarSize - lb * 0.55f;
            float by = avatarY + avatarSize - lb * 0.55f;
            RenderCommand badge;
            badge.type = RenderCommand::RECT;
            badge.x = bx; badge.y = by; badge.w = lb; badge.h = lb;
            badge.color = 0xFFFFD700; badge.cornerRadius = (int)(lb * 0.5f);
            cmds.push_back(badge);
            addLabel(cmds, std::to_string(player->level), bx, by, lb, lb,
                     0xFF462414, (int)(lb * 0.55f), true, 'C');

            float infoX = avatarX + avatarSize + _W * 0.02f;
            float infoW = slotW - avatarSize - _W * 0.06f;
            addLabel(cmds, player->name, infoX, y + slotH * 0.14f, infoW, slotH * 0.40f,
                     isLocal ? 0xFFFFD700 : 0xFFFFFFFF, (int)(_H * 0.030f), true, 'L');
            addLabel(cmds, isLocal ? "You" : "Ready", infoX, y + slotH * 0.56f, infoW, slotH * 0.30f,
                     0xFF2ECC71, (int)(_H * 0.024f), true, 'L');
        } else {
            addLabel(cmds, "Searching" + std::string(dots, '.'),
                     avatarX + avatarSize + _W * 0.02f, y, slotW * 0.6f, slotH,
                     0xCCFFE8D0, (int)(_H * 0.026f), true, 'L');
        }
    }
}

void QuickPlayScreen::addQuizPanel(std::vector<RenderCommand>& cmds) const {
    if (_currentQuestion >= _totalQuestions) return;
    const QuizQuestion& q = _questions[_currentQuestion];
    const bool reveal = (_state == State::QUIZ_RESULT);

    const QuizGeom g = quizGeom(_W, _H);
    const float pad = _W * 0.016f;
    const float fontSz = _H * 0.030f;
    const float lineH = fontSz * 1.4f;

    addBox(cmds, g.lx, g.py, g.lw, g.ph, _H);

    float timerFrac = std::max(0.f, std::min(1.f, _questionTimer / kQuestionTimer));
    unsigned int timerColor = timerFrac > 0.60f ? 0xFF27AE60 : timerFrac > 0.30f ? 0xFFE67E22 : 0xFFE74C3C;

    addLabel(cmds, std::to_string((int)_questionTimer + 1) + "s",
             g.timerX - pad * 0.5f, g.py, g.timerW + pad, g.titleH,
             0xFFFFFFFF, (int)(_H * 0.032f), true, 'C');

    addLabel(cmds, "Q" + std::to_string(_currentQuestion + 1) + "/" + std::to_string(_totalQuestions),
             g.contentX, g.py, g.contentW * 0.45f, g.titleH, 0xFFFFFFFF, (int)(_H * 0.040f), true, 'L');

    addLabel(cmds, "Score " + std::to_string(_score),
             g.contentX + g.contentW * 0.45f, g.py, g.contentW * 0.55f, g.titleH,
             0xFFFFD700, (int)(_H * 0.032f), true, 'R');

    const float barTop = g.qY;
    const float barH = g.py + g.ph - pad - barTop;
    RenderCommand track;
    track.type = RenderCommand::RECT;
    track.x = g.timerX; track.y = barTop; track.w = g.timerW; track.h = barH;
    track.color = 0xFF703A20; track.cornerRadius = (int)(g.timerW * 0.5f);
    cmds.push_back(track);

    float fillH = std::max(g.timerW, barH * timerFrac);
    RenderCommand fill;
    fill.type = RenderCommand::RECT;
    fill.x = g.timerX; fill.y = barTop + barH - fillH; fill.w = g.timerW; fill.h = fillH;
    fill.color = timerColor; fill.cornerRadius = (int)(g.timerW * 0.5f);
    cmds.push_back(fill);

    float qH = _questionCardH > 0 ? _questionCardH : _H * 0.18f;
    RenderCommand qborder;
    qborder.type = RenderCommand::RECT;
    qborder.x = g.contentX - 2; qborder.y = g.qY - 2; qborder.w = g.contentW + 4; qborder.h = qH + 4;
    qborder.color = 0xFF562A16; qborder.cornerRadius = (int)(_H * 0.012f);
    cmds.push_back(qborder);

    RenderCommand qcard;
    qcard.type = RenderCommand::RECT;
    qcard.x = g.contentX; qcard.y = g.qY; qcard.w = g.contentW; qcard.h = qH;
    qcard.color = 0xFF703A20; qcard.cornerRadius = (int)(_H * 0.010f);
    cmds.push_back(qcard);

    {
        float textX = g.contentX + _W * 0.015f;
        float textW = g.contentW - _W * 0.03f;
        auto lines = QuickPlayDetail::wrapText(q.question, fontSz, textW);
        float totalH = (float)lines.size() * lineH;
        float textY = g.qY + (qH - totalH) * 0.5f;
        for (size_t li = 0; li < lines.size(); li++)
            addLabel(cmds, lines[li], textX, textY + li * lineH,
                     textW, lineH, 0xFFFFFFFF, (int)fontSz, true, 'C');
    }

    const char letters[4] = {'A', 'B', 'C', 'D'};
    for (int i = 0; i < 4; i++) {
        const Rect& b = _answerBtns[i].bounds;

        unsigned int color, badgeColor;
        if (reveal) {
            if (i == _correctAnswer)       { color = 0xFF27AE60; badgeColor = 0xFF1E8449; }
            else if (i == _selectedAnswer) { color = 0xFFC0392B; badgeColor = 0xFF922B21; }
            else                           { color = 0x66462414; badgeColor = 0x22FFFFFF; }
        } else if (i == _selectedAnswer)   { color = 0xFFF1C40F; badgeColor = 0xCCFFFFFF; }
        else                               { color = 0xFF5E2E18; badgeColor = 0x55F4C468; }

        RenderCommand ab;
        ab.type = RenderCommand::RECT;
        ab.x = b.x; ab.y = b.y; ab.w = b.w; ab.h = b.h;
        ab.color = color; ab.cornerRadius = _answerBtns[i].cornerRadius;
        ab.shadow = !reveal;
        ab.shadowDy = 4; ab.shadowBlur = 10; ab.shadowColor = 0x44000000;
        cmds.push_back(ab);

        float badge = b.h * 0.62f;
        float badgeX = b.x + b.h * 0.20f;
        float badgeY = b.y + (b.h - badge) * 0.5f;
        RenderCommand bd;
        bd.type = RenderCommand::RECT;
        bd.x = badgeX; bd.y = badgeY; bd.w = badge; bd.h = badge;
        bd.color = badgeColor; bd.cornerRadius = (int)(badge * 0.28f);
        cmds.push_back(bd);
        addLabel(cmds, std::string(1, letters[i]), badgeX, badgeY, badge, badge,
                 (i == _selectedAnswer && !reveal) ? 0xFF222222 : 0xFFFFFFFF,
                 (int)(badge * 0.62f), true, 'C');

        float textX   = badgeX + badge + b.w * 0.03f;
        float textW   = b.x + b.w - textX - b.h * 0.15f;
        unsigned int textColor = (i == _selectedAnswer && !reveal) ? 0xFF1A1A1A : 0xFFFFFFFF;
        auto  clines  = QuickPlayDetail::wrapText(q.choices[i], fontSz, textW);
        float totalCH = (float)clines.size() * lineH;
        float cTextY  = b.y + (b.h - totalCH) * 0.5f;
        for (size_t li = 0; li < clines.size(); li++)
            addLabel(cmds, clines[li], textX, cTextY + li * lineH,
                     textW, lineH, textColor, (int)fontSz, true, 'L');
    }

    addPlayerColumn(cmds);
}

void QuickPlayScreen::addPlayerColumn(std::vector<RenderCommand>& cmds) const {
    const QuizGeom g = quizGeom(_W, _H);
    const float pad = _W * 0.016f;
    const float colX = g.playersX;
    const float colW = g.playersW;

    addBox(cmds, g.rx, g.py, g.rw, g.ph, _H);

    addLabel(cmds, "Players " + std::to_string((int)_answeredNrs.size()) + "/" +
                   std::to_string((int)_players.size()),
             g.rx, g.py, g.rw, g.titleH, 0xFFFFFFFF, (int)(_H * 0.034f), true, 'C');

    const bool reveal = (_state == State::QUIZ_RESULT);
    const float startY = g.qY;
    const float gapY = _H * 0.014f;
    const float avail = g.py + g.ph - pad - startY;
    const float cardH = std::min(_H * 0.150f, (avail - 3.f * gapY) / 4.f);
    int slots = std::max(2, std::min(4, (int)_players.size()));

    for (int i = 0; i < slots; ++i) {
        const PlayerInfo* p = (i < (int)_players.size()) ? &_players[i] : nullptr;
        float y = startY + i * (cardH + gapY);
        const bool isLocal  = p && p->playerNr == _localPlayerNr;
        const bool answered = p && _answeredNrs.count(p->playerNr) > 0;

        RenderCommand card;
        card.type = RenderCommand::RECT;
        card.x = colX; card.y = y; card.w = colW; card.h = cardH;
        card.color = !p ? 0x55462414 : (isLocal ? 0xFF8A4A1E : 0xFF703A20);
        card.cornerRadius = (int)(cardH * 0.20f);
        card.shadow = p != nullptr;
        cmds.push_back(card);

        if (p) {
            RenderCommand accent;
            accent.type = RenderCommand::RECT;
            accent.x = colX; accent.y = y; accent.w = colW * 0.025f; accent.h = cardH;
            accent.color = answered ? 0xFF27AE60 : 0xFFE67E22;
            accent.cornerRadius = (int)(cardH * 0.20f);
            cmds.push_back(accent);
        }

        float av = cardH * 0.52f;
        float avX = colX + colW * 0.06f;
        float avY = y + (cardH - av) * 0.5f;
        RenderCommand avBg;
        avBg.type = RenderCommand::RECT;
        avBg.x = avX; avBg.y = avY; avBg.w = av; avBg.h = av;
        avBg.color = p ? 0xFFF4C468 : 0x33FFFFFF; avBg.cornerRadius = (int)(av * 0.5f);
        cmds.push_back(avBg);

        if (!p) {
            addLabel(cmds, "Waiting...", avX + av + colW * 0.05f, y, colW * 0.55f, cardH,
                     0xCCFFE8D0, (int)(_H * 0.024f), true, 'L');
            continue;
        }

        RenderCommand avatar;
        const std::string source = AvatarUtil::resolvePlayerSource(p->avatarUrl, isLocal);
        AvatarUtil::fillAvatarImage(avatar, source, avX, avY, av);
        cmds.push_back(avatar);

        float infoX = avX + av + colW * 0.05f;
        float infoW = colX + colW - infoX - colW * 0.04f;
        addLabel(cmds, isLocal ? (p->name + " (You)") : p->name,
                 infoX, y + cardH * 0.08f, infoW, cardH * 0.32f,
                 isLocal ? 0xFFFFD700 : 0xFFFFFFFF, (int)(_H * 0.026f), true, 'L');

        std::string status = answered ? (reveal ? "Locked in" : "Answered") : "Thinking...";
        unsigned int statusColor = answered ? 0xFF2ECC71 : 0xFFFFC890;
        addLabel(cmds, status, infoX, y + cardH * 0.42f, infoW, cardH * 0.26f,
                 statusColor, (int)(_H * 0.022f), true, 'L');

        int shownScore = isLocal ? _score : p->score;
        addLabel(cmds, std::to_string(shownScore), infoX, y + cardH * 0.68f,
                 infoW, cardH * 0.28f, 0xFFFFD700, (int)(_H * 0.030f), true, 'L');
    }
}

void QuickPlayScreen::addResultPanel(std::vector<RenderCommand>& cmds) const {
    GameOverScreenData result;
    result.won = _correctAnswers >= 3;
    result.stars = _correctAnswers >= 5 ? 3 : _correctAnswers >= 4 ? 2
                                                                   : _correctAnswers >= 3 ? 1 : 0;
    result.title = result.won ? "Victory!" : "Game Over";
    result.primaryText = std::to_string(_correctAnswers) + " / 5 Correct";
    result.primaryColor = 0xFFFFFFFF;
    result.secondaryText = std::to_string(_score) + " pts";
    result.secondaryColor = 0xFF2ECC71;
    result.coinsEarned = _lastCoinsEarned;
    result.gemsEarned = _lastGemsEarned;
    GameOverScreen::append(cmds, _W, _H, result);
}

void QuickPlayScreen::addStyledButton(std::vector<RenderCommand>& cmds, const Button& btn) const {
    RenderCommand bg;
    bg.type         = RenderCommand::RECT;
    bg.x = btn.bounds.x; bg.y = btn.bounds.y;
    bg.w = btn.bounds.w; bg.h = btn.bounds.h;
    bg.color        = btn.bgColor;
    bg.cornerRadius = btn.cornerRadius;
    bg.shadow       = true;
    cmds.push_back(bg);

    if (!btn.label.empty()) {
        addLabel(cmds, btn.label,
                 btn.bounds.x, btn.bounds.y, btn.bounds.w, btn.bounds.h,
                 0xFFFFFFFF, (int)(btn.bounds.h * 0.36f), true, 'C');
    }
}

void QuickPlayScreen::addLabel(std::vector<RenderCommand>& cmds,
                               const std::string& text,
                               float x, float y, float w, float h,
                               unsigned int color, int size, bool bold, char align) const {
    RenderCommand rc;
    rc.type     = RenderCommand::TEXT;
    rc.name     = text;
    rc.x = x; rc.y = y;
    rc.w = w; rc.h = h;
    rc.textSize = size;
    rc.color    = color;
    rc.bold     = bold;
    rc.align    = align;
    cmds.push_back(rc);
}