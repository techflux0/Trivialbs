#include "PlayLocal.h"
#include "PlayLocalInternal.h"
#include "engine/utils/AssetManager.h"
#include "jni/quiz.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <android/log.h>

#define LOG_TAG "PlayLocalScene"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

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

void PlayLocalScene::init(float W, float H) {
    _W = W;
    _H = H;

    setupQuestions();

    float backBtnSz = H * 0.08f;
    _backButton.bounds = {W * 0.03f, H * 0.03f, backBtnSz, backBtnSz};
    _backButton.imageName = "images/ic_prev.png";
    _backButton.audioName = "audios/click.mp3";
    _backButton.bgColor = 0x00000000;
    _backButton.cornerRadius = static_cast<int>(backBtnSz * 0.5f);
    _backButton.onClick = [this]() {
        if (_state == GameState::REVIEW_ANSWERS) {
            _state = GameState::GAME_OVER;
            _currentQuestion = 0;
            return;
        }
        if (_state != GameState::MENU) {
            if (showDialog) {
                showDialog("Return to Local Play", "Leave this game and return to Local Play?",
                           [this](bool confirmed) {
                               if (confirmed) resetGame();
                           });
            } else {
                resetGame();
            }
        } else {
            if (showDialog) {
                showDialog("Back from Local Play", "Return to the home screen?",
                           [this](bool confirmed) {
                               if (confirmed && onBack) onBack();
                           });
            } else if (onBack) onBack();
        }
    };

    const float tileGap = W * 0.025f;
    const float tileSz = std::min(W * 0.29f, H * 0.46f);
    const float tilesW = tileSz * 3.f + tileGap * 2.f;
    const float tileX = (W - tilesW) * 0.5f;
    const float tileY = H * 0.32f;

    _oneVsOneButton.bounds = {tileX, tileY, tileSz, tileSz};
    _oneVsOneButton.label = "1 VS 1";
    _oneVsOneButton.imageName = "images/local_play.png";
    _oneVsOneButton.audioName = "audios/click.mp3";
    _oneVsOneButton.bgColor = 0xFF27AE60;
    _oneVsOneButton.cornerRadius = static_cast<int>(tileSz * 0.07f);
    _oneVsOneButton.onClick = [this]() {
        LOGD("1v1 mode selected");
        startGame(GameMode::ONE_VS_ONE);
    };

    _survivalButton.bounds = {tileX + tileSz + tileGap, tileY, tileSz, tileSz};
    _survivalButton.label = "SURVIVAL";
    _survivalButton.imageName = "images/local_play.png";
    _survivalButton.audioName = "audios/click.mp3";
    _survivalButton.bgColor = 0xFF3498DB;
    _survivalButton.cornerRadius = static_cast<int>(tileSz * 0.07f);
    _survivalButton.onClick = [this]() {
        LOGD("Survival mode selected");
        startGame(GameMode::SURVIVAL);
    };

    _dailySprintButton.bounds = {tileX + (tileSz + tileGap) * 2.f, tileY, tileSz, tileSz};
    _dailySprintButton.label = "DAILY";
    _dailySprintButton.imageName = "images/local_play.png";
    _dailySprintButton.audioName = "audios/click.mp3";
    _dailySprintButton.bgColor = 0xFFE67E22;
    _dailySprintButton.cornerRadius = static_cast<int>(tileSz * 0.07f);
    _dailySprintButton.onClick = [this]() { startDailySprint(); };

    const float resultBtnW = W * 0.22f;
    const float resultBtnH = H * 0.085f;
    const float resultGap = W * 0.025f;
    const float resultX = (W - resultBtnW * 3.f - resultGap * 2.f) * 0.5f;
    const float resultY = H * 0.77f;
    _replayButton.bounds = {resultX, resultY, resultBtnW, resultBtnH};
    _replayButton.label = "PLAY AGAIN";
    _replayButton.bgColor = 0xFF27AE60;
    _replayButton.cornerRadius = static_cast<int>(resultBtnH * 0.2f);
    _reviewButton.bounds = {resultX + resultBtnW + resultGap, resultY, resultBtnW, resultBtnH};
    _reviewButton.label = "REVIEW";
    _reviewButton.bgColor = 0xFF3498DB;
    _reviewButton.cornerRadius = static_cast<int>(resultBtnH * 0.2f);
    _doneButton.bounds = {resultX + (resultBtnW + resultGap) * 2.f, resultY, resultBtnW, resultBtnH};
    _doneButton.label = "DONE";
    _doneButton.bgColor = 0xFF8E44AD;
    _doneButton.cornerRadius = static_cast<int>(resultBtnH * 0.2f);

    const QuizGeom g = quizGeom(W, H);
    float aH = H * 0.105f;
    int aRad = (int)(aH * 0.22f);
    const unsigned int kAnswerColors[4] = {
            0xFF2980B9, 0xFF27AE60, 0xFFE67E22, 0xFF8E44AD
    };

    for (int i = 0; i < 4; i++) {
        _answerBtns[i].bounds = {g.contentX, H * 0.34f + i * (aH + H * 0.012f), g.contentW, aH};
        _answerBtns[i].bgColor = kAnswerColors[i];
        _answerBtns[i].cornerRadius = aRad;
        int choice = i;
        _answerBtns[i].onClick = [this, choice]() {
            if (_state == GameState::QUIZ_ACTIVE && _selectedAnswer == -1) {
                checkAnswer(choice);
            }
        };
    }

    LOGD("PlayLocalScene initialized with %zu questions", _questions.size());
}

void PlayLocalScene::updateAnswerLayout() {
    if (_questions.empty() || _selectedQuestions.empty() ||
        _currentQuestion >= (int)_selectedQuestions.size()) return;
    const LocalQuizQuestion& q = _questions[_selectedQuestions[_currentQuestion]];

    const QuizGeom g = quizGeom(_W, _H);
    const float fontSz = _H * 0.034f;
    const float lineH  = fontSz * 1.4f;
    const float aHMin  = _H * 0.105f;
    const float aGap   = _H * 0.012f;
    const float vPad   = _H * 0.030f;

    float qTextW = g.contentW - _W * 0.04f;
    auto qLines = PlayLocalDetail::wrapText(q.question, fontSz, qTextW);
    _questionCardH = std::max(_H * 0.15f, (float)qLines.size() * lineH + _H * 0.05f);

    float badgeSz = aHMin * 0.62f;
    float textW   = g.contentW - aHMin * 0.20f - badgeSz - g.contentW * 0.03f - aHMin * 0.15f;

    float ay = g.qY + _questionCardH + aGap;
    for (int i = 0; i < 4; i++) {
        auto cl = PlayLocalDetail::wrapText(q.choices[i], fontSz, textW);
        float bh = std::max(aHMin, (float)cl.size() * lineH + vPad);
        _answerBtns[i].bounds       = {g.contentX, ay, g.contentW, bh};
        _answerBtns[i].cornerRadius = (int)(bh * 0.22f);
        ay += bh + aGap;
    }
}

std::string PlayLocalScene::getPendingAudio() {
    std::string audio = _pendingAudio;
    _pendingAudio.clear();
    return audio;
}

void PlayLocalScene::show() {
    _isVisible = true;
    _animProgress = 0.f;
    resetGame();
    LOGD("PlayLocalScene shown");
}

void PlayLocalScene::hide() {
    _isVisible = false;
    resetGame();
}

void PlayLocalScene::update(float dt) {
    if (!_isVisible) return;

    _animProgress = std::min(1.f, _animProgress + dt * 8.f);
    _pulseAnim += dt * 8.f;
    if (_pulseAnim > 6.28318f) _pulseAnim -= 6.28318f;

    switch (_state) {
        case GameState::COUNTDOWN:
            _countdownTimer -= dt;
            if (_countdownTimer <= 0.f) {
                _currentQuestion = 0;
                startQuestion();
            }
            break;

        case GameState::QUIZ_ACTIVE:
            _questionTimer -= dt;
            if (_questionTimer <= 0.f && _selectedAnswer == -1) {
                checkAnswer(-1);
            }
            break;

        case GameState::QUIZ_RESULT:
            _resultTimer -= dt;
            if (_resultTimer <= 0.f) {
                if (_currentMode == GameMode::SURVIVAL && _livesRemaining > 0) {
                    nextQuestion();
                } else if (_currentMode == GameMode::ONE_VS_ONE ||
                           _currentMode == GameMode::DAILY_SPRINT) {
                    nextQuestion();
                } else {
                    endGame();
                }
            }
            break;

        default:
            break;
    }
}

std::string PlayLocalScene::onTouch(float tx, float ty) {
    if (!_isVisible) return "";

    if (_backButton.bounds.contains(tx, ty)) {
        if (_backButton.onClick) _backButton.onClick();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    switch (_state) {
        case GameState::MENU:
            if (_oneVsOneButton.bounds.contains(tx, ty)) {
                if (_oneVsOneButton.onClick) _oneVsOneButton.onClick();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            if (_survivalButton.bounds.contains(tx, ty)) {
                if (_survivalButton.onClick) _survivalButton.onClick();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            if (_dailySprintButton.bounds.contains(tx, ty)) {
                startDailySprint();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            break;

        case GameState::QUIZ_ACTIVE:
            for (int i = 0; i < 4; i++) {
                if (_answerBtns[i].bounds.contains(tx, ty)) {
                    if (_answerBtns[i].onClick) _answerBtns[i].onClick();
                    return AssetManager::getAudioPath("audios/click.mp3");
                }
            }
            break;

        case GameState::QUIZ_RESULT:
            break;

        case GameState::GAME_OVER:
            if (_currentMode == GameMode::DAILY_SPRINT) {
                if (_replayButton.bounds.contains(tx, ty)) {
                    startDailySprint();
                } else if (_reviewButton.bounds.contains(tx, ty)) {
                    _state = GameState::REVIEW_ANSWERS;
                    _currentQuestion = 0;
                } else if (_doneButton.bounds.contains(tx, ty)) {
                    resetGame();
                }
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            resetGame();
            return AssetManager::getAudioPath("audios/click.mp3");

        case GameState::REVIEW_ANSWERS:
            if (++_currentQuestion >= _totalQuestions) {
                _currentQuestion = 0;
                _state = GameState::GAME_OVER;
            }
            return AssetManager::getAudioPath("audios/click.mp3");

        default:
            break;
    }

    return "";
}

std::string PlayLocalScene::onTouchDown(float tx, float ty) {
    return "";
}

std::string PlayLocalScene::onTouchUp(float tx, float ty) {
    return "";
}
