#include "PlayLocal.h"
#include "PlayLocalInternal.h"
#include "engine/ui/GameOverScreen.h"
#include "engine/utils/AssetManager.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace {
    struct QuizGeom {
        float px, py, pw, ph, titleH, timerX, timerW, contentX, contentW, qY;
    };

    QuizGeom quizGeom(float W, float H) {
        QuizGeom g;
        g.px = W * 0.06f;
        g.py = H * 0.13f;
        g.pw = W * 0.88f;
        g.ph = H * 0.84f;
        g.titleH = H * 0.085f;
        const float pad = W * 0.018f;
        g.timerW = W * 0.026f;
        g.timerX = g.px + pad;
        g.contentX = g.timerX + g.timerW + pad;
        g.contentW = g.px + g.pw - pad - g.contentX;
        g.qY = g.py + g.titleH + H * 0.012f;
        return g;
    }
}

std::vector<RenderCommand> PlayLocalScene::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    if (!_isVisible || _W <= 0 || _H <= 0) return cmds;

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = 0; bg.y = 0; bg.w = _W; bg.h = _H;
    bg.color = 0xFFA35125;
    cmds.push_back(bg);

    RenderCommand gradient;
    gradient.type = RenderCommand::RECT;
    gradient.x = 0; gradient.y = 0; gradient.w = _W; gradient.h = _H * 0.3f;
    gradient.color = 0x22FFE8D0;
    cmds.push_back(gradient);

    if (_state == GameState::MENU) {
        RenderCommand title;
        title.type = RenderCommand::TEXT;
        title.name = "Local Play";
        title.x = 0; title.y = _H * 0.12f; title.w = _W; title.h = _H * 0.08f;
        title.textSize = static_cast<int>(_H * 0.055f);
        title.color = 0xFFFFFFFF;
        title.bold = true;
        title.align = 'C';
        cmds.push_back(title);

        RenderCommand subtitle;
        subtitle.type = RenderCommand::TEXT;
        subtitle.name = "Choose your game mode";
        subtitle.x = 0; subtitle.y = _H * 0.22f; subtitle.w = _W; subtitle.h = _H * 0.05f;
        subtitle.textSize = static_cast<int>(_H * 0.025f);
        subtitle.color = 0xFFFFE8D0;
        subtitle.bold = false;
        subtitle.align = 'C';
        cmds.push_back(subtitle);

        addModeTile(cmds, _oneVsOneButton, "1 VS 1", "Race the CPU to win.");
        addModeTile(cmds, _survivalButton, "SURVIVAL", "Answer right; keep lives.");
        addModeTile(cmds, _dailySprintButton, "DAILY SPRINT", "Five shared questions.");

    } else if (_state == GameState::COUNTDOWN) {
        int countdownValue = (int)std::ceil(_countdownTimer);
        std::string countdownText = std::to_string(countdownValue);

        float textSize = _H * 0.2f;
        float pulse = 0.8f + 0.2f * std::sin(_pulseAnim * 12.f);

        RenderCommand circle;
        circle.type = RenderCommand::RECT;
        circle.x = _W * 0.5f - _W * 0.2f;
        circle.y = _H * 0.5f - _W * 0.2f;
        circle.w = _W * 0.4f;
        circle.h = _W * 0.4f;
        circle.color = 0xFF703A20;
        circle.cornerRadius = (int)(_W * 0.2f);
        cmds.push_back(circle);

        addLabel(cmds, countdownText, 0, _H * 0.4f, _W, _H * 0.2f,
                 0xFFFFD700, (int)(textSize * pulse), true, 'C');

        addLabel(cmds, "Get Ready!", 0, _H * 0.65f, _W, _H * 0.06f,
                 0xFFFFFFFF, (int)(_H * 0.035f), true, 'C');

    } else if (_state == GameState::QUIZ_ACTIVE || _state == GameState::QUIZ_RESULT) {
        const LocalQuizQuestion& q = _questions[_selectedQuestions[_currentQuestion]];
        const QuizGeom g = quizGeom(_W, _H);
        const float pad = _W * 0.018f;
        const int rad = (int)(_H * 0.014f);
        const float fontSz = _H * 0.034f;
        const float lineH = fontSz * 1.4f;

        RenderCommand dim;
        dim.type = RenderCommand::RECT;
        dim.x = 0; dim.y = 0; dim.w = _W; dim.h = _H;
        dim.color = 0x55000000;
        cmds.push_back(dim);

        RenderCommand frame;
        frame.type = RenderCommand::RECT;
        frame.x = g.px; frame.y = g.py; frame.w = g.pw; frame.h = g.ph;
        frame.color = 0xFF783818; frame.cornerRadius = rad;
        frame.shadow = true; frame.shadowDy = 12; frame.shadowBlur = 24; frame.shadowColor = 0x88000000;
        cmds.push_back(frame);

        const float fi = std::max(2.f, _H * 0.004f);
        RenderCommand panel;
        panel.type = RenderCommand::RECT;
        panel.x = g.px + fi; panel.y = g.py + fi; panel.w = g.pw - fi * 2.f; panel.h = g.ph - fi * 2.f;
        panel.color = 0xFFA35125; panel.cornerRadius = std::max(0, rad - (int)fi);
        cmds.push_back(panel);

        addLabel(cmds, "Q" + std::to_string(_currentQuestion + 1) + "/" + std::to_string(_totalQuestions),
                 g.px, g.py, g.pw, g.titleH, 0xFFFFFFFF, (int)(_H * 0.045f), true, 'C');

        float timerFrac = std::max(0.f, std::min(1.f, _questionTimer / PlayLocalDetail::kQuestionTimeLimit));
        unsigned int timerColor = timerFrac > 0.5f ? 0xFF27AE60 : timerFrac > 0.25f ? 0xFFE67E22 : 0xFFE74C3C;

        addLabel(cmds, std::to_string((int)_questionTimer + 1) + "s",
                 g.timerX - pad * 0.5f, g.py, g.timerW + pad, g.titleH,
                 0xFFFFFFFF, (int)(_H * 0.036f), true, 'C');

        std::string scoreText = (_currentMode == GameMode::SURVIVAL) ?
                                "Score: " + std::to_string(_playerScore) + "  x" + std::to_string(_livesRemaining) :
                                "You: " + std::to_string(_playerScore) + " | CPU: " + std::to_string(_opponentScore);
        addLabel(cmds, scoreText, g.contentX, g.py, g.contentW, g.titleH,
                 0xFFFFD700, (int)(_H * 0.034f), true, 'R');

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
            float textX = g.contentX + _W * 0.02f;
            float textW = g.contentW - _W * 0.04f;
            auto lines = PlayLocalDetail::wrapText(q.question, fontSz, textW);
            float totalH = (float)lines.size() * lineH;
            float textY = g.qY + (qH - totalH) * 0.5f;
            for (size_t li = 0; li < lines.size(); li++)
                addLabel(cmds, lines[li], textX, textY + li * lineH,
                         textW, lineH, 0xFFFFFFFF, (int)fontSz, true, 'C');
        }

        const char letters[4] = {'A', 'B', 'C', 'D'};
        const bool reveal = (_state == GameState::QUIZ_RESULT);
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

            float badge  = b.h * 0.62f;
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

            float textX = badgeX + badge + b.w * 0.03f;
            float textW = b.x + b.w - textX - b.h * 0.15f;
            unsigned int textColor = (i == _selectedAnswer && !reveal) ? 0xFF1A1A1A : 0xFFFFFFFF;
            auto clines = PlayLocalDetail::wrapText(q.choices[i], fontSz, textW);
            float totalCH = (float)clines.size() * lineH;
            float cTextY = b.y + (b.h - totalCH) * 0.5f;
            for (size_t li = 0; li < clines.size(); li++)
                addLabel(cmds, clines[li], textX, cTextY + li * lineH,
                         textW, lineH, textColor, (int)fontSz, true, 'L');
        }

        if (reveal && _currentMode == GameMode::SURVIVAL && _selectedAnswer != _correctAnswer) {
            addLabel(cmds, "Lives remaining: " + std::to_string(_livesRemaining),
                     g.contentX, g.py + g.ph - _H * 0.002f, g.contentW, _H * 0.04f,
                     0xFFFFFFFF, (int)(_H * 0.028f), true, 'C');
        }

    } else if (_state == GameState::GAME_OVER && _currentMode == GameMode::DAILY_SPRINT) {
        RenderCommand panel;
        panel.type = RenderCommand::RECT;
        panel.x = _W * 0.12f; panel.y = _H * 0.19f;
        panel.w = _W * 0.76f; panel.h = _H * 0.68f;
        panel.color = 0xFF783818; panel.cornerRadius = static_cast<int>(_H * 0.025f);
        panel.shadow = true; panel.shadowDy = 10; panel.shadowBlur = 24;
        panel.shadowColor = 0x88000000;
        cmds.push_back(panel);
        addLabel(cmds, "DAILY SPRINT COMPLETE  -  " + _dailyCategoryName,
                 _W * 0.16f, _H * 0.25f, _W * 0.68f, _H * 0.09f,
                 0xFFFFD700, (int)(_H * 0.046f), true, 'C');
        addLabel(cmds, std::to_string(_correctAnswers) + " / " + std::to_string(_totalQuestions) + " correct",
                 _W * 0.18f, _H * 0.37f, _W * 0.64f, _H * 0.10f,
                 0xFFFFFFFF, (int)(_H * 0.050f), true, 'C');
        addLabel(cmds, "Score " + std::to_string(_playerScore) + "     Best today " + std::to_string(_dailyBestScore),
                 _W * 0.18f, _H * 0.49f, _W * 0.64f, _H * 0.08f,
                 0xFFFFE8D0, (int)(_H * 0.033f), true, 'C');
        addLabel(cmds, "Same five questions for everyone today. Replay to beat your best.",
                 _W * 0.19f, _H * 0.60f, _W * 0.62f, _H * 0.09f,
                 0xFFFFFFFF, (int)(_H * 0.026f), false, 'C');
        addStyledButton(cmds, _replayButton);
        addStyledButton(cmds, _reviewButton);
        addStyledButton(cmds, _doneButton);
    } else if (_state == GameState::REVIEW_ANSWERS) {
        const LocalQuizQuestion& q = _questions[_selectedQuestions[_currentQuestion]];
        RenderCommand panel;
        panel.type = RenderCommand::RECT;
        panel.x = _W * 0.10f; panel.y = _H * 0.18f;
        panel.w = _W * 0.80f; panel.h = _H * 0.70f;
        panel.color = 0xFF783818; panel.cornerRadius = static_cast<int>(_H * 0.025f);
        panel.shadow = true; panel.shadowDy = 10; panel.shadowBlur = 24;
        panel.shadowColor = 0x88000000;
        cmds.push_back(panel);
        addLabel(cmds, "ANSWER REVIEW  " + std::to_string(_currentQuestion + 1) + "/" + std::to_string(_totalQuestions),
                 _W * 0.15f, _H * 0.23f, _W * 0.70f, _H * 0.08f,
                 0xFFFFD700, (int)(_H * 0.040f), true, 'C');
        auto qLines = PlayLocalDetail::wrapText(q.question, (int)(_H * 0.035f), _W * 0.68f);
        float y = _H * 0.34f;
        for (const auto& line : qLines) {
            addLabel(cmds, line, _W * 0.16f, y, _W * 0.68f, _H * 0.055f,
                     0xFFFFFFFF, (int)(_H * 0.035f), true, 'C');
            y += _H * 0.060f;
        }
        const std::string answer = q.choices[q.correctIndex];
        auto aLines = PlayLocalDetail::wrapText("Answer: " + answer, (int)(_H * 0.031f), _W * 0.68f);
        y += _H * 0.025f;
        for (const auto& line : aLines) {
            addLabel(cmds, line, _W * 0.16f, y, _W * 0.68f, _H * 0.050f,
                     0xFF2ECC71, (int)(_H * 0.031f), true, 'C');
            y += _H * 0.055f;
        }
        if (!q.explanation.empty()) {
            auto eLines = PlayLocalDetail::wrapText(q.explanation, (int)(_H * 0.027f), _W * 0.68f);
            y += _H * 0.02f;
            for (const auto& line : eLines) {
                if (y > _H * 0.75f) break;
                addLabel(cmds, line, _W * 0.16f, y, _W * 0.68f, _H * 0.045f,
                         0xFFFFE8D0, (int)(_H * 0.027f), false, 'C');
                y += _H * 0.048f;
            }
        }
        addLabel(cmds, "Tap to see the next answer", _W * 0.20f, _H * 0.79f,
                 _W * 0.60f, _H * 0.05f, 0xFFFFFFFF, (int)(_H * 0.025f), true, 'C');
    } else if (_state == GameState::GAME_OVER) {
        const bool won = (_currentMode == GameMode::SURVIVAL)
                         ? _questionsAnswered >= 3
                         : _playerScore > _opponentScore;
        const int stars = (_currentMode == GameMode::SURVIVAL)
                          ? (_questionsAnswered >= 10 ? 3 : _questionsAnswered >= 5 ? 2
                                                               : _questionsAnswered >= 3 ? 1 : 0)
                          : (_correctAnswers >= 5 ? 3 : _correctAnswers >= 4 ? 2
                                                      : _correctAnswers >= 3 ? 1 : 0);

        GameOverScreenData result;
        result.won = won;
        result.stars = stars;
        result.title = (_currentMode == GameMode::SURVIVAL)
                       ? (won ? "Well Done!" : "Game Over")
                       : (won ? "Victory!" : (_opponentScore > _playerScore ? "CPU Wins!" : "It's a Tie!"));
        if (_currentMode == GameMode::SURVIVAL) {
            result.primaryText = "Score: " + std::to_string(_playerScore);
            result.secondaryText = std::to_string(_questionsAnswered) + " Questions Answered";
            result.primaryColor = 0xFF2ECC71;
        } else {
            result.primaryText = std::to_string(_correctAnswers) + " / 5 Correct";
            result.secondaryText = "You " + std::to_string(_playerScore) + "  ·  CPU " + std::to_string(_opponentScore);
            result.secondaryColor = (_playerScore > _opponentScore) ? 0xFF2ECC71
                                    : (_opponentScore > _playerScore) ? 0xFFFF6B5B : 0xFFFFD700;
        }
        result.coinsEarned = _lastCoinsEarned;
        result.gemsEarned = _lastGemsEarned;
        GameOverScreen::append(cmds, _W, _H, result);
    }

    addStyledButton(cmds, _backButton);

    return cmds;
}

void PlayLocalScene::addModeTile(std::vector<RenderCommand>& cmds, const Button& btn,
                                 const std::string& title, const std::string& description) const {
    const Rect& b = btn.bounds;
    if (b.w <= 0.f || b.h <= 0.f) return;
    const float size = std::min(b.w, b.h);
    const int radius = static_cast<int>(size * 0.07f);
    const float edge = std::max(3.f, size * 0.02f);

    RenderCommand frame;
    frame.type = RenderCommand::RECT;
    frame.x = b.x; frame.y = b.y; frame.w = size; frame.h = size;
    frame.color = 0xFF783818; frame.cornerRadius = radius;
    frame.shadow = true; frame.shadowDy = 10.f; frame.shadowBlur = 22.f;
    frame.shadowColor = 0x88000000;
    cmds.push_back(frame);

    RenderCommand panel;
    panel.type = RenderCommand::RECT;
    panel.x = b.x + edge; panel.y = b.y + edge;
    panel.w = size - edge * 2.f; panel.h = size - edge * 2.f;
    panel.color = 0xFFA35125; panel.cornerRadius = std::max(0, radius - static_cast<int>(edge));
    cmds.push_back(panel);

    RenderCommand iconPanel;
    iconPanel.type = RenderCommand::RECT;
    iconPanel.x = b.x + size * 0.07f; iconPanel.y = b.y + size * 0.07f;
    iconPanel.w = size * 0.86f; iconPanel.h = size * 0.68f;
    iconPanel.color = 0xFF703A20; iconPanel.cornerRadius = static_cast<int>(size * 0.04f);
    cmds.push_back(iconPanel);

    RenderCommand accent;
    accent.type = RenderCommand::RECT;
    accent.x = b.x + size * 0.07f;
    accent.y = b.y + size * 0.07f + size * 0.68f - size * 0.025f;
    accent.w = size * 0.86f; accent.h = size * 0.025f;
    accent.color = btn.bgColor;
    cmds.push_back(accent);

    if (!btn.imageName.empty()) {
        const float iconSize = size * 0.60f;
        RenderCommand icon;
        icon.type = RenderCommand::IMAGE;
        icon.name = btn.imageName;
        icon.imagePath = AssetManager::getImagePath(btn.imageName);
        icon.x = b.x + (size - iconSize) * 0.5f;
        icon.y = b.y + size * 0.07f + (size * 0.68f - iconSize) * 0.5f;
        icon.w = iconSize; icon.h = iconSize;
        cmds.push_back(icon);
    }

    addLabel(cmds, title, b.x, b.y + size * 0.75f, size, size * 0.11f,
             0xFFFFFFFF, static_cast<int>(size * 0.10f), true, 'C');
    addLabel(cmds, description, b.x + size * 0.04f, b.y + size * 0.86f,
             size * 0.92f, size * 0.12f, 0xFFFFE8D0,
             static_cast<int>(size * 0.057f), true, 'C');
}

void PlayLocalScene::addStyledButton(std::vector<RenderCommand>& cmds, const Button& btn) const {
    if (btn.bounds.w <= 0 || btn.bounds.h <= 0) return;

    RenderCommand btnBg;
    btnBg.type = RenderCommand::RECT;
    btnBg.x = btn.bounds.x; btnBg.y = btn.bounds.y;
    btnBg.w = btn.bounds.w; btnBg.h = btn.bounds.h;
    btnBg.color = btn.bgColor;
    btnBg.cornerRadius = btn.cornerRadius;
    btnBg.shadow = true;
    btnBg.shadowDy = 4;
    btnBg.shadowBlur = 12;
    btnBg.shadowColor = 0x44000000;
    cmds.push_back(btnBg);

    if (!btn.label.empty()) {
        addLabel(cmds, btn.label, btn.bounds.x, btn.bounds.y, btn.bounds.w, btn.bounds.h,
                 0xFFFFFFFF, (int)(btn.bounds.h * 0.38f), true, 'C');
    } else if (!btn.imageName.empty()) {
        RenderCommand img;
        img.type = RenderCommand::IMAGE;
        img.name = "button_image";
        img.imagePath = AssetManager::getImagePath(btn.imageName);
        img.x = btn.bounds.x;
        img.y = btn.bounds.y;
        img.w = btn.bounds.w;
        img.h = btn.bounds.h;
        cmds.push_back(img);
    }
}

void PlayLocalScene::addLabel(std::vector<RenderCommand>& cmds, const std::string& text,
                              float x, float y, float w, float h, unsigned int color,
                              int size, bool bold, char align) const {
    RenderCommand rc;
    rc.type = RenderCommand::TEXT;
    rc.name = text;
    rc.x = x;
    rc.y = y;
    rc.w = w;
    rc.h = h;
    rc.textSize = size;
    rc.color = color;
    rc.bold = bold;
    rc.align = align;
    cmds.push_back(rc);
}
