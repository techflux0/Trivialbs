#include "QuickPlay.h"
#include "QuickPlayInternal.h"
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

void QuickPlayScreen::init(float W, float H) {
    _W = W;
    _H = H;
    _state = State::CONNECTING;
    _loadingAnimTime = 0.f;
    _statusMsg = "Connecting to server...";
    _localDisplayName.clear();
    _score = 0;
    _correctAnswers = 0;
    _rewardGranted = false;
    _players.clear();
    _isVisible = true;
    _gameStarting = false;
    _countdownTimer = 0.f;
    _matchmakingTimer = 0.f;
    _timerStarted = false;
    _pendingAudio.clear();
    _loadingQuiz = false;
    _loadingDialogActive = false;
    _pendingQuestionIndex = -1;

    setupQuestions();
    setupButtons();
    setupPhotonCallbacks();

    ProfileManager& profile = ProfileManager::getInstance();
    std::string localName = profile.isLoggedIn() ? profile.getPlayerName() : "";
    if (localName.empty() || localName == "GUEST") localName = QuickPlayDetail::fallbackGuestName(1);
    _localDisplayName = localName;
    PhotonManager::getInstance().setLocalPlayerName(localName);
    PhotonManager::getInstance().setLocalPlayerAvatarUrl(profile.getPhotoUrl());
    LOGD("QuickPlayScreen init - Auto-connecting to Photon");
}

void QuickPlayScreen::show() {
    _isVisible = true;
    LOGD("QuickPlayScreen shown");
    ProfileManager& profile = ProfileManager::getInstance();
    if (profile.isLoggedIn()) {
        PhotonManager::getInstance().setLocalPlayerAvatarUrl(profile.getPhotoUrl());
        for (auto& p : _players) {
            if (p.playerNr == _localPlayerNr) {
                p.avatarUrl = profile.getPhotoUrl();
                p.name = profile.getPlayerName();
                p.level = profile.getLevel();
            }
        }
    }
    if (_state == State::CONNECTING) {
        showLoadingDialog("Connecting...", "Connecting to Quick Play. Please wait.");
        PhotonManager::getInstance().connect();
    }
    LottieLoader::getInstance().reset();
}

void QuickPlayScreen::hide() {
    _isVisible = false;
    dismissLoadingDialog();
    LOGD("QuickPlayScreen hidden");
    PhotonManager::getInstance().disconnect();
}

void QuickPlayScreen::showLoadingDialog(const std::string& title, const std::string& message) {
    if (_loadingDialogActive || !showLoading) return;
    _loadingDialogActive = true;
    showLoading(title, message, [this]() {
        _loadingDialogActive = false;
        exitToHome();
    });
}

void QuickPlayScreen::dismissLoadingDialog() {
    if (!_loadingDialogActive) return;
    _loadingDialogActive = false;
    if (dismissDialog) dismissDialog();
}

void QuickPlayScreen::exitToHome() {
    LOGD("Exiting to home screen");
    dismissLoadingDialog();
    PhotonManager::getInstance().disconnect();
    if (onNavigate) {
        onNavigate("home");
    }
}

void QuickPlayScreen::leaveCurrentMatch() {
    LOGD("Leaving current Quick Play match but staying on Quick Play screen");
    PhotonManager::getInstance().disconnect();
    _players.clear();
    _gameStarting = false;
    _timerStarted = false;
    _matchmakingTimer = 0.f;
    _countdownTimer = 0.f;
    _selectedAnswer = -1;
    _correctAnswer = -1;
    _currentQuestion = 0;
    _score = 0;
    _correctAnswers = 0;
    _rewardGranted = false;
    _loadingQuiz = false;
    dismissLoadingDialog();
    _pendingQuestionIndex = -1;
    _state = State::CONNECTING;
    _statusMsg = "Match left. Reconnecting...";
    PhotonManager::getInstance().connect();
}

void QuickPlayScreen::requestBack() {
    if (!showDialog) {
        exitToHome();
        return;
    }

    if (_state == State::QUIZ_ACTIVE || _state == State::QUIZ_RESULT || _state == State::GAME_OVER) {
        showDialog("Leave Match",
                   "Leave this match? You will stay on Quick Play and can start matchmaking again.",
                   [this](bool confirmed) {
                       if (confirmed) leaveCurrentMatch();
                   });
        return;
    }

    showDialog("Back from Quick Play",
               "Cancel matchmaking and return to the home screen?",
               [this](bool confirmed) {
                   if (confirmed) exitToHome();
               });
}

std::string QuickPlayScreen::getPendingAudio() {
    std::string audio = _pendingAudio;
    _pendingAudio.clear();
    return audio;
}

void QuickPlayScreen::updateAnswerLayout() {
    if (_questions.empty() || _currentQuestion >= (int)_questions.size()) return;
    const QuizQuestion& q = _questions[_currentQuestion];

    const QuizGeom g = quizGeom(_W, _H);
    const float aHMin  = _H * 0.100f;
    const float aGap   = _H * 0.011f;
    const float fontSz = _H * 0.030f;
    const float lineH  = fontSz * 1.4f;
    const float vPad   = _H * 0.028f;

    float qTextW = g.contentW - _W * 0.03f;
    auto qLines = QuickPlayDetail::wrapText(q.question, fontSz, qTextW);
    _questionCardH = std::max(_H * 0.14f, (float)qLines.size() * lineH + _H * 0.045f);

    float badgeSz = aHMin * 0.62f;
    float textW   = g.contentW - aHMin * 0.20f - badgeSz - g.contentW * 0.03f - aHMin * 0.15f;

    float ay = g.qY + _questionCardH + aGap;
    for (int i = 0; i < 4; i++) {
        auto cl = QuickPlayDetail::wrapText(q.choices[i], fontSz, textW);
        float bh = std::max(aHMin, (float)cl.size() * lineH + vPad);
        _answerBtns[i].bounds       = {g.contentX, ay, g.contentW, bh};
        _answerBtns[i].cornerRadius = (int)(bh * 0.22f);
        ay += bh + aGap;
    }
}

void QuickPlayScreen::setupButtons() {
    float backBtnSz = _H * 0.08f;
    _btnBack.bounds = {_W * 0.03f, _H * 0.02f, backBtnSz, backBtnSz};
    _btnBack.label = "";
    _btnBack.imageName = "images/ic_prev.png";
    _btnBack.audioName = "audios/click.mp3";
    _btnBack.bgColor = 0x00000000;
    _btnBack.cornerRadius = (int)(backBtnSz * 0.5f);
    _btnBack.onClick = [this]() { requestBack(); };

    const QuizGeom g = quizGeom(_W, _H);
    float aH   = _H * 0.100f;
    float aGap = _H * 0.011f;
    float aTop = _H * 0.34f;
    int   aRad = (int)(aH * 0.22f);
    const unsigned int kAnswerColors[4] = {0xFF2980B9, 0xFF27AE60, 0xFFE67E22, 0xFF8E44AD};

    for (int i = 0; i < 4; i++) {
        float ay = aTop + i * (aH + aGap);
        _answerBtns[i].bounds       = {g.contentX, ay, g.contentW, aH};
        _answerBtns[i].bgColor      = kAnswerColors[i];
        _answerBtns[i].cornerRadius = aRad;
        int choice = i;
        _answerBtns[i].onClick = [this, choice]() {
            if (_selectedAnswer >= 0 || _state != State::QUIZ_ACTIVE) return;
            _selectedAnswer = choice;
            _answeredNrs.insert(_localPlayerNr);
            PhotonManager::getInstance().sendQuizEvent(QuickPlayEvent::ANSWER, choice);
            _statusMsg = everyoneAnswered() ? "Revealing..." : "Waiting for others...";
        };
    }
}

void QuickPlayScreen::setupPhotonCallbacks() {
    PhotonManager& pm = PhotonManager::getInstance();
    pm.onConnected    = [this](const std::string& r)           { onPhotonConnected(r);       };
    pm.onDisconnected = [this]()                               { onPhotonDisconnected();      };
    pm.onRoomJoined   = [this](const std::string& c, int n)    { onPhotonRoomJoined(c, n);   };
    pm.onPlayerJoined = [this](int n, const std::string& name) { onPhotonPlayerJoined(n, name); };
    pm.onPlayerUpdated = [this](int n, const std::string& name, const std::string& avatar) {
        addPlayer(n, name, avatar);
    };
    pm.onPlayerLeft   = [this](int n)                          { onPhotonPlayerLeft(n);       };
    pm.onQuizEvent    = [this](int n, nByte e, int d)          { onPhotonQuizEvent(n, e, d); };
    pm.onError        = [this](int c, const std::string& m)    { onPhotonError(c, m);         };
}

void QuickPlayScreen::update(float dt) {
    if (!_isVisible) return;

    ProfileManager& pm = ProfileManager::getInstance();
    if (pm.isLoggedIn() && _localPlayerNr > 0) {
        for (auto& p : _players) {
            if (p.playerNr != _localPlayerNr) continue;
            if (!pm.getPhotoUrl().empty()) p.avatarUrl = pm.getPhotoUrl();
            if (!pm.getPlayerName().empty() && pm.getPlayerName() != "GUEST")
                p.name = pm.getPlayerName();
            p.level = pm.getLevel();
        }
    }

    PhotonManager::getInstance().service();
    _loadingAnimTime += dt;
    LottieLoader::getInstance().update(dt);

    if (_loadingQuiz) {
        _loadTimeout -= dt;
        QuizManager& qm = QuizManager::getInstance();
        bool ready = qm.isLoaded() && qm.hasData();
        if (ready || _loadTimeout <= 0.f) {
            buildSeededQuestions();
            _loadingQuiz = false;
            dismissLoadingDialog();
            if (_questions.empty()) {
                _state = State::GAME_OVER;
                _statusMsg = "No questions available";
                if (showNotice) {
                    showNotice("Questions Unavailable", "No questions are available for this match. Please try again.",
                               "OK", [this](bool) { startMatchmaking(); });
                }
                return;
            }
            _state = State::QUIZ_ACTIVE;
            if (_isHost || _botGame) {
                startQuestion(0);
            } else if (_pendingQuestionIndex >= 0) {
                int idx = _pendingQuestionIndex;
                _pendingQuestionIndex = -1;
                startQuestion(idx);
            } else {
                _currentQuestion = 0;
                _statusMsg = "Get ready...";
            }
        }
        return;
    }

    if (_state == State::MATCHMAKING) {
        if (_timerStarted && !_gameStarting) {
            _matchmakingTimer -= dt;
            int secondsLeft = std::max(0, (int)_matchmakingTimer + 1);
            _statusMsg = "Finding players... " + std::to_string(secondsLeft) + "s";
            if (_matchmakingTimer <= 0.f) {
                beginBotMatch();
            }
        }
    }

    if (_state == State::QUIZ_ACTIVE) {
        _questionTimer -= dt;
        serviceBots();
        if (everyoneAnswered() || _questionTimer <= 0.f) {
            finishQuestion(_questions[_currentQuestion].correctIndex);
        }
    } else if (_state == State::QUIZ_RESULT) {
        _questionTimer -= dt;
        if (_questionTimer <= 0.f) {
            _currentQuestion++;
            if (_currentQuestion >= _totalQuestions) {
                _state     = State::GAME_OVER;
                _statusMsg = "Quiz Complete!";
                awardSessionRewards();
                _questions.clear();
            } else {
                if (_isHost || _botGame)
                    PhotonManager::getInstance().sendQuizEvent(QuickPlayEvent::NEXT_QUESTION, _currentQuestion);
                startQuestion(_currentQuestion);
            }
        }
    }
}

void QuickPlayScreen::startMatchmaking() {
    dismissLoadingDialog();
    _state          = State::MATCHMAKING;
    _players.clear();
    _botGame        = false;
    _gameStarting   = false;
    _countdownTimer = 0.f;
    _statusMsg      = "Finding players...";
    _matchmakingTimer = 2.f;
    _timerStarted   = true;
    _answeredNrs.clear();
    PhotonManager::getInstance().joinRandomOrCreate();
    LOGD("Matchmaking started (2s)");
}

std::string QuickPlayScreen::onTouchDown(float tx, float ty) {
    return "";
}

std::string QuickPlayScreen::onTouchUp(float tx, float ty) {
    if (!_isVisible) return "";

    if (_btnBack.bounds.contains(tx, ty)) {
        if (_btnBack.onClick) _btnBack.onClick();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    if (_state == State::QUIZ_ACTIVE) {
        for (int i = 0; i < 4; i++) {
            if (_answerBtns[i].bounds.contains(tx, ty)) {
                if (_answerBtns[i].onClick) _answerBtns[i].onClick();
                if (_isHost && _correctAnswer >= 0) {
                    return AssetManager::getAudioPath(
                            (_selectedAnswer == _correctAnswer)
                            ? "audios/correct.mp3"
                            : "audios/wrong.mp3") + (_selectedAnswer == _correctAnswer ? "" : "|action:vibrate_wrong");
                }
                return "";
            }
        }
    }

    if (_state == State::GAME_OVER) {
        startMatchmaking();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    return "";
}

std::string QuickPlayScreen::onTouch(float tx, float ty) {
    return "";
}

void QuickPlayScreen::onRoomCode(const std::string& code) {
    LOGD("QuickPlay received room code: %s (ignored)", code.c_str());
}
