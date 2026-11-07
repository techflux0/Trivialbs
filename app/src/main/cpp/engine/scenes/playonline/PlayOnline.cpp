#include "PlayOnline.h"
#include "engine/core/QuizManager.h"
#include "engine/network/SharedQuiz.h"
#include "jni/quiz.h"
#include "engine/input/InputManager.h"
#include "engine/utils/AssetManager.h"
#include "engine/utils/AvatarUtil.h"
#include "engine/ui/LottieLoader.h"
#include "data/profile.h"
#include "engine/imgui/imgui.h"
#include "engine/imgui/misc/cpp/imgui_stdlib.h"
#include "jni/currency.h"
#include <cmath>
#include <algorithm>
#include <random>
#include <chrono>
#include <ctime>
#include <android/log.h>

#define LOG_TAG "PlayOnlineScene"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static std::vector<std::string> wrapText(const std::string& text, float fontSz, float maxW) {
    std::vector<std::string> lines;
    if (text.empty()) { lines.push_back(""); return lines; }
    if (maxW <= 0 || fontSz <= 0) { lines.push_back(text); return lines; }
    int maxChars = std::max(4, (int)(maxW / (fontSz * 0.52f)));
    size_t start = 0;
    while (start < text.size()) {
        if ((int)(text.size() - start) <= maxChars) {
            lines.push_back(text.substr(start));
            break;
        }
        size_t breakAt = start + maxChars;
        size_t sp = text.rfind(' ', breakAt);
        if (sp == std::string::npos || sp <= start) {
            lines.push_back(text.substr(start, maxChars));
            start += maxChars;
        } else {
            lines.push_back(text.substr(start, sp - start));
            start = sp + 1;
        }
    }
    if (lines.empty()) lines.push_back(text);
    return lines;
}
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static std::string onlineGuestName(int playerNr) {
    return "Player " + std::to_string(std::max(1, std::abs(playerNr)));
}

namespace OnlineSync {
    static const nByte SEED     = 6;
    static const nByte CATEGORY = 7;
}


void PlayOnlineScene::init(float W, float H) {
    _W = W;
    _H = H;
    _state = State::CONNECTING;
    _loadingAnimTime = 0.f;
    _statusMsg = "Connecting to server...";
    _score = 0;
    _correctAnswers = 0;
    _rewardGranted = false;
    _playerCount = 0;
    _players.clear();
    _isVisible = true;
    _selectedServerIndex = 0;
    _showServerDropdown = false;
    _showJoinDialog = false;
    _joinInput.clear();
    _pendingAudio.clear();
    _gameStarting = false;
    _countdownTimer = 0.f;
    _quickMatchMode = false;
    _botGame = false;
    _matchmakingTimer = 0.f;
    _answeredNrs.clear();
    _botAnswerAt.clear();
    _botAnswerChoice.clear();
    _loadingQuiz = false;
    _pendingQuestionIndex = -1;
    _questionLoadingDialog = false;
    _hostCategoryIndex = -1;
    _selectedCategoryIndex = -1;
    _showCategoryPicker = false;
    _errorNoticeActive = false;
    _switchingRegion = false;
    _quizSeed = 0;

    setupServers();
    setupQuestions();
    setupButtons();
    refreshCategoryList();
    setupPhotonCallbacks();

    LottieLoader::getInstance().reset();

    ProfileManager& profile = ProfileManager::getInstance();
    std::string localName = profile.isLoggedIn() ? profile.getPlayerName() : "";
    if (localName.empty() || localName == "GUEST") localName = onlineGuestName(1);
    PhotonManager::getInstance().setLocalPlayerName(localName);
    PhotonManager::getInstance().setLocalPlayerAvatarUrl(profile.getPhotoUrl());
    PhotonManager::getInstance().connect();
    LOGD("PlayOnlineScene initialized");
}

void PlayOnlineScene::show() {
    _isVisible = true;
    _showJoinDialog = false;
    LottieLoader::getInstance().reset();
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
    LOGD("PlayOnlineScene shown");
}

void PlayOnlineScene::hide() {
    _isVisible = false;
    _showJoinDialog = false;
    _questionLoadingDialog = false;
    _loadingQuiz = false;
    _fetchingQuiz = false;
    PhotonManager::getInstance().disconnect();
    LOGD("PlayOnlineScene hidden");
}

void PlayOnlineScene::updateAnswerLayout() {
    if (_questions.empty() || _currentQuestion >= (int)_questions.size()) return;
    const OnlineQuizQuestion& q = _questions[_currentQuestion];

    const QuizGeom g = quizGeom();
    const float aHMin = _H * 0.100f;
    const float aGap = _H * 0.011f;
    const float fontSz = _H * 0.030f;
    const float lineH = fontSz * 1.4f;
    const float vPad = _H * 0.028f;

    const float qTextW = g.contentW - _W * 0.03f;
    auto qLines = wrapText(q.question, fontSz, qTextW);
    _questionCardH = std::max(_H * 0.14f, (float)qLines.size() * lineH + _H * 0.045f);

    float badgeSz = aHMin * 0.62f;
    float textW = g.contentW - aHMin * 0.20f - badgeSz - g.contentW * 0.03f - aHMin * 0.15f;

    float ay = g.qY + _questionCardH + aGap;
    for (int i = 0; i < 4; i++) {
        auto cl = wrapText(q.choices[i], fontSz, textW);
        float bh = std::max(aHMin, (float)cl.size() * lineH + vPad);
        _answerBtns[i].bounds = {g.contentX, ay, g.contentW, bh};
        _answerBtns[i].cornerRadius = (int)(bh * 0.22f);
        ay += bh + aGap;
    }
}

PlayOnlineScene::QuizGeom PlayOnlineScene::quizGeom() const {
    QuizGeom g{};
    const float pad = _W * 0.016f;
    g.lx = _W * 0.03f;
    g.lw = _W * 0.62f;
    g.rx = g.lx + g.lw + _W * 0.015f;
    g.rw = _W * 0.97f - g.rx;
    g.py = _H * 0.13f;
    g.ph = _H * 0.84f;
    g.titleH = _H * 0.085f;
    g.timerW = _W * 0.022f;
    g.timerX = g.lx + pad;
    g.contentX = g.timerX + g.timerW + pad;
    g.contentW = g.lx + g.lw - pad - g.contentX;
    g.playersX = g.rx + pad;
    g.playersW = g.rw - pad * 2.f;
    g.qY = g.py + g.titleH + _H * 0.012f;
    return g;
}


void PlayOnlineScene::setupButtons() {
    float backBtnSz = _H * 0.08f;
    _backButton.bounds = {_W * 0.03f, _H * 0.02f, backBtnSz, backBtnSz};
    _backButton.label = "";
    _backButton.imageName = "images/ic_prev.png";
    _backButton.audioName = "audios/click.mp3";
    _backButton.bgColor = 0x00000000;
    _backButton.cornerRadius = (int)(backBtnSz * 0.5f);
    _backButton.onClick = [this]() {
        if (_state == State::WAITING_ROOM) {
            returnToLobby();
            return;
        }
        if (showDialog) {
            showDialog("Back from Online Play",
                       "Leave online play and return to the home screen?",
                       [this](bool confirmed) {
                           if (confirmed) exitToHome();
                       });
        } else {
            exitToHome();
        }
    };

    float btnW = _W * 0.35f;
    float btnH = _H * 0.125f;
    float btnX = (_W - btnW) / 2.f;
    float btnStartY = _H * 0.25f;
    float btnSpacing = _H * 0.02f;
    int rad = (int)(btnH * 0.2f);

    float tileGap = _W * 0.02f;
    float tileSz = std::min(_W * 0.215f, _H * 0.52f);
    float tilesW = tileSz * 4.f + tileGap * 3.f;
    float tileX0 = (_W - tilesW) * 0.5f;
    float tileY = _H * 0.27f;

    _quickMatchButton.bounds = {tileX0, tileY, tileSz, tileSz};
    _quickMatchButton.label = "QUICK MATCH";
    _quickMatchButton.imageName = "images/ic_energy.png";
    _quickMatchButton.audioName = "audios/click.mp3";
    _quickMatchButton.bgColor = 0xFFE74C3C;
    _quickMatchButton.cornerRadius = rad;
    _quickMatchButton.onClick = [this]() {
        // Auto-matching: no manual start. We wait up to 30s for real players,
        // then fill the remaining slots with bots and start automatically.
        _quickMatchMode = true;
        _botGame = false;
        _answeredNrs.clear();
        _matchmakingTimer = kQuickMatchWait;
        _statusMsg = "Finding match...";
        PhotonManager::getInstance().joinRandomOrCreate();
        if (showLoading) {
            showLoading("Finding a Match...", "Searching for players. Please wait.",
                        [this]() { exitToHome(); });
        }
    };

    _createRoomButton.bounds = {tileX0 + (tileSz + tileGap), tileY, tileSz, tileSz};
    _createRoomButton.label = "CREATE ROOM";
    _createRoomButton.imageName = "images/ic_plus.png";
    _createRoomButton.audioName = "audios/click.mp3";
    _createRoomButton.bgColor = 0xFF9B59B6;
    _createRoomButton.cornerRadius = rad;
    _createRoomButton.onClick = [this]() {
        _quickMatchMode = false;
        static const char kChars[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        char code[7];
        unsigned int seed = (unsigned int)std::time(nullptr);
        for (int i = 0; i < 6; i++) {
            seed = seed * 1664525u + 1013904223u;
            code[i] = kChars[seed % 32];
        }
        code[6] = '\0';
        PhotonManager::getInstance().createRoom(std::string(code));
        _statusMsg = "Creating room...";
        if (showLoading) {
            showLoading("Creating Room...", "Setting up your room. Please wait.",
                        [this]() { exitToHome(); });
        }
    };

    _joinRoomButton.bounds   = {tileX0 + (tileSz + tileGap) * 2.f, tileY, tileSz, tileSz};
    _joinRoomButton.label = "JOIN ROOM";
    _joinRoomButton.imageName = "images/ic_next.png";
    _joinRoomButton.audioName = "audios/click.mp3";
    _joinRoomButton.bgColor = 0xFF3498DB;
    _joinRoomButton.cornerRadius = rad;
    _joinRoomButton.onClick = [this]() {
        _quickMatchMode = false;
        _showJoinDialog = true;
        _joinInput.clear();
    };

    float slotW = _W * 0.56f;
    float slotX = (_W - slotW) * 0.5f;
    float codeY = _H * 0.762f;
    float codeH = _H * 0.075f;
    _copyRoomCodeButton.bounds = {slotX + slotW * 0.71f, codeY, slotW * 0.29f, codeH};
    _copyRoomCodeButton.label = "COPY";
    _copyRoomCodeButton.audioName = "audios/click.mp3";
    _copyRoomCodeButton.bgColor = 0xFF27AE60;
    _copyRoomCodeButton.cornerRadius = (int)(_H * 0.014f);

    float statusW = _W * 0.18f;
    float statusH = _H * 0.085f;
    float statusX = _W - statusW - _W * 0.03f;
    float statusY = _H * 0.02f;

    float serverBtnW = statusW;
    float serverBtnH = statusH;
    float serverBtnX = statusX - serverBtnW - _W * 0.02f;
    float serverBtnY = statusY;

    _serverButton.bounds = {serverBtnX, serverBtnY, serverBtnW, serverBtnH};
    _serverButton.label = _servers[_selectedServerIndex].name;
    _serverButton.audioName = "audios/click.mp3";
    _serverButton.bgColor = 0xFF2C3E50;
    _serverButton.cornerRadius = (int)(serverBtnH * 0.3f);
    _serverButton.onClick = [this]() {
        _showServerDropdown = !_showServerDropdown;
    };

    float sw = _W * 0.20f;
    float sh = _H * 0.080f;
    _startQuizButton.bounds = {_W - sw - _W * 0.03f, _H * 0.02f, sw, sh};
    _startQuizButton.label = "START QUIZ";
    _startQuizButton.audioName = "audios/click.mp3";
    _startQuizButton.bgColor = 0xFF27AE60;
    _startQuizButton.cornerRadius = rad;
    _startQuizButton.onClick = [this]() {
        hostStartQuiz();
    };

    // Category selector (host only) — opens a scrollable picker popup.
    _categoryButton.bounds   = {tileX0 + (tileSz + tileGap) * 3.f, tileY, tileSz, tileSz};
    _categoryButton.label = "CATEGORY: Random Mix";
    _categoryButton.audioName = "audios/click.mp3";
    _categoryButton.imageName = "images/ic_dropdown.png";
    _categoryButton.bgColor = 0xFF34495E;
    _categoryButton.cornerRadius = rad;
    _categoryButton.onClick = [this]() {
        refreshCategoryList();
        _showCategoryPicker = true;
    };

    // Keep answer hitboxes aligned with Quick Play's two-column quiz panel.
    const QuizGeom g = quizGeom();
    float aH = _H * 0.100f;
    float aGap = _H * 0.011f;
    float aTop = _H * 0.34f;
    int aRad = (int)(aH * 0.22f);
    const unsigned int kAnswerColors[4] = {0xFF2980B9, 0xFF27AE60, 0xFFE67E22, 0xFF8E44AD};

    for (int i = 0; i < 4; i++) {
        float ay = aTop + i * (aH + aGap);
        _answerBtns[i].bounds = {g.contentX, ay, g.contentW, aH};
        _answerBtns[i].bgColor = kAnswerColors[i];
        _answerBtns[i].cornerRadius = aRad;
        int choice = i;
        _answerBtns[i].onClick = [this, choice]() {
            if (_selectedAnswer >= 0 || _state != State::QUIZ_ACTIVE) return;
            _selectedAnswer = choice;
            _answeredNrs.insert(_localPlayerNr);
            const int answerData = _currentQuestion * 4 + choice;
            PhotonManager::getInstance().sendQuizEvent(QuizEvent::ANSWER, answerData);
            // Wait for the rest of the room before revealing (handled in update()).
            _statusMsg = everyoneAnswered() ? "Revealing..." : "Waiting for others...";
        };
    }
}


void PlayOnlineScene::setupPhotonCallbacks() {
    PhotonManager& pm = PhotonManager::getInstance();
    pm.onConnected = [this](const std::string& r) { onPhotonConnected(r); };
    pm.onDisconnected = [this]() { onPhotonDisconnected(); };
    pm.onRoomJoined = [this](const std::string& c, int n) { onPhotonRoomJoined(c, n); };
    pm.onPlayerJoined = [this](int n, const std::string& name) { onPhotonPlayerJoined(n, name); };
    pm.onPlayerUpdated = [this](int n, const std::string& name, const std::string& avatar) {
        addPlayer(n, name, avatar);
    };
    pm.onPlayerLeft = [this](int n) { onPhotonPlayerLeft(n); };
    pm.onQuizEvent = [this](int n, nByte e, int d) { onPhotonQuizEvent(n, e, d); };
    pm.onRoomQuizStateChanged = [this]() { syncQuizFromRoom(); };
    pm.onError = [this](int c, const std::string& m) { onPhotonError(c, m); };
}


void PlayOnlineScene::update(float dt) {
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
    PhotonManager& photon = PhotonManager::getInstance();
    if (photon.isInRoom()) _isHost = photon.isHost();
    if (!_isHost && photon.isInRoom()) syncQuizFromRoom();
    _loadingAnimTime += dt;
    LottieLoader::getInstance().update(dt);

    if (_loadingQuiz) {
        const bool authority = _isHost;
        if (!authority) {
            _fetchingQuiz = false;
            _loadTimeout -= dt;
            syncQuizFromRoom();
            if (_loadTimeout <= 0.f && _loadingQuiz) {
                _loadingQuiz = false;
                _state = State::GAME_OVER;
                _statusMsg = "Match questions unavailable";
                showErrorNotice("Questions Unavailable", "We couldn't load this match's questions. Please try another match.");
            }
            return;
        }
        if (!_fetchingQuiz && PhotonManager::getInstance().isInRoom()) {
            const PhotonQuizSnapshot snapshot = PhotonManager::getInstance().getQuizSnapshot();
            if (!snapshot.questions.empty()) {
                syncQuizFromRoom();
                return;
            }
            if (snapshot.phase == 4) {
                _quizSeed = static_cast<unsigned>(snapshot.quizSeed);
                beginQuizLoad();
            }
        }
        _loadTimeout -= dt;
        QuizManager& qm = QuizManager::getInstance();
        if (qm.isLoaded()) {
            buildSeededQuestions();
            _loadingQuiz = false;
            _fetchingQuiz = false;
            if (_questions.empty()) {
                _state = State::GAME_OVER;
                _statusMsg = "No questions available";
                showErrorNotice("Questions Unavailable", "No questions are available for this match. Please try another match.");
                if (_isHost) PhotonManager::getInstance().publishQuizProgress(-1, 3);
                return;
            }
            _currentQuestion = 0;
            _score = 0;
            startQuestion(0);
            dismissQuestionLoadingDialog();
        } else if (!qm.getError().empty() || _loadTimeout <= 0.f) {
            _loadingQuiz = false;
            _fetchingQuiz = false;
            _state = State::GAME_OVER;
            _statusMsg = "Unable to load questions";
            showErrorNotice("Couldn't Load Questions", "There was a problem loading this match. Please try again.");
            if (_isHost) PhotonManager::getInstance().publishQuizProgress(-1, 3);
        }
        return;
    }

    // ── Quick Match: auto-start, no manual button. Wait up to 30s for real
    //    players, then fill the room with bots and begin. ──────────────────────
    if (_quickMatchMode && _state == State::WAITING_ROOM && !_botGame) {
        _matchmakingTimer -= dt;
        int secs = std::max(0, (int)_matchmakingTimer + 1);
        _statusMsg = "Finding players... " + std::to_string(secs) + "s";
        // Start immediately if the room fills with real players.
        if (_playerCount >= kMaxPlayers || _matchmakingTimer <= 0.f) {
            beginQuickMatchBots();
        }
    }

    // ── Create/Join Room: host starts manually, or 15s after 2+ players. ──────
    if (!_quickMatchMode && _state == State::WAITING_ROOM && _isHost && _playerCount >= 2 && !_gameStarting) {
        _gameStarting = true;
        _countdownTimer = 15.f;
        PhotonManager::getInstance().sendQuizEvent(QuizEvent::COUNTDOWN, 15);
        _statusMsg = "Starting in 15...";
    }

    if (!_quickMatchMode && _state == State::WAITING_ROOM && _gameStarting) {
        _countdownTimer -= dt;
        _statusMsg = "Starting in " + std::to_string((int)_countdownTimer + 1);
        if (_countdownTimer <= 0.f) {
            _gameStarting = false;
            hostStartQuiz();
        }
    }

    if (_state == State::QUIZ_ACTIVE) {
        _questionTimer -= dt;
        serviceBots();
        const bool authority = _isHost;
        if (authority && _currentQuestion < (int)_questions.size() &&
            (everyoneAnswered() || _questionTimer <= 0.f)) {
            finishQuestion(_questions[_currentQuestion].correctIndex);
        }
    } else if (_state == State::QUIZ_RESULT) {
        _questionTimer -= dt;
        const bool authority = _isHost;
        if (authority && _questionTimer <= 0.f) {
            _currentQuestion++;
            if (_currentQuestion >= (int)_questions.size()) {
                _state = State::GAME_OVER;
                _statusMsg = "Quiz Complete! Score: " + std::to_string(_score);
                awardSessionRewards();
                if (_isHost) {
                    PhotonManager::getInstance().publishQuizProgress(
                            _currentQuestion, 3, _correctAnswer);
                    PhotonManager::getInstance().sendQuizEvent(QuizEvent::RESET, 0);
                }
                _questions.clear();   // destroy questions when the game is over
            } else {
                startQuestion(_currentQuestion);
            }
        }
    }
}


std::string PlayOnlineScene::onTouch(float tx, float ty) {
    if (!_isVisible) return "";

    if (_showJoinDialog) return "";

    if (_showServerDropdown) {
        float dropY = _serverButton.bounds.y + _serverButton.bounds.h + _H * 0.01f;
        float dropH = _H * 0.055f * _servers.size();
        if (tx >= _serverButton.bounds.x && tx <= _serverButton.bounds.x + _serverButton.bounds.w &&
            ty >= dropY && ty <= dropY + dropH) {
            int index = (int)((ty - dropY) / (_H * 0.055f));
            if (index >= 0 && index < (int)_servers.size()) {
                setServerRegion(index);
            }
            _showServerDropdown = false;
            return AssetManager::getAudioPath("audios/click.mp3");
        } else if (!_serverButton.bounds.contains(tx, ty)) {
            _showServerDropdown = false;
        }
    }

    if (_backButton.bounds.contains(tx, ty)) {
        if (_backButton.onClick) _backButton.onClick();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    if (_serverButton.bounds.contains(tx, ty)) {
        if (_serverButton.onClick) _serverButton.onClick();
        return AssetManager::getAudioPath("audios/click.mp3");
    }

    switch (_state) {
        case State::LOBBY:
            if (_quickMatchButton.bounds.contains(tx, ty)) {
                if (_quickMatchButton.onClick) _quickMatchButton.onClick();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            if (_createRoomButton.bounds.contains(tx, ty)) {
                if (_createRoomButton.onClick) _createRoomButton.onClick();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            if (_joinRoomButton.bounds.contains(tx, ty)) {
                if (_joinRoomButton.onClick) _joinRoomButton.onClick();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            if (_categoryButton.bounds.contains(tx, ty)) {
                if (_categoryButton.onClick) _categoryButton.onClick();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            break;

        case State::WAITING_ROOM:
            if (!_quickMatchMode && _isHost && _copyRoomCodeButton.bounds.contains(tx, ty)) {
                if (_roomCode.empty()) return AssetManager::getAudioPath("audios/click.mp3");
                return "clipboard:" + _roomCode + "|" + AssetManager::getAudioPath("audios/click.mp3");
            }
            if (!_quickMatchMode && _isHost && _startQuizButton.bounds.contains(tx, ty)) {
                if (_startQuizButton.onClick) _startQuizButton.onClick();
                return AssetManager::getAudioPath("audios/click.mp3");
            }
            break;

        case State::QUIZ_ACTIVE:
            for (int i = 0; i < 4; i++) {
                if (_answerBtns[i].bounds.contains(tx, ty)) {
                    if (_answerBtns[i].onClick) _answerBtns[i].onClick();
                    return AssetManager::getAudioPath("audios/click.mp3");
                }
            }
            break;

        case State::GAME_OVER:
            resetGame();
            _quickMatchMode = false;
            _state = State::LOBBY;
            return AssetManager::getAudioPath("audios/click.mp3");

        default:
            break;
    }
    return "";
}

std::string PlayOnlineScene::onTouchDown(float tx, float ty) {
    return "";
}

std::string PlayOnlineScene::onTouchUp(float tx, float ty) {
    return "";
}

std::vector<RenderCommand> PlayOnlineScene::getRenderCommands() const {
    std::vector<RenderCommand> cmds;
    if (!_isVisible || _W <= 0 || _H <= 0) return cmds;

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = 0; bg.y = 0; bg.w = _W; bg.h = _H;
    bg.color = 0xFFA35125;
    cmds.push_back(bg);

    RenderCommand wash;
    wash.type = RenderCommand::RECT;
    wash.x = 0; wash.y = 0; wash.w = _W; wash.h = _H * 0.3f;
    wash.color = 0x22FFE8D0;
    cmds.push_back(wash);

    addStatusBar(cmds);

    switch (_state) {
        case State::CONNECTING:
            break;
        case State::LOBBY:
            addLobbyPanel(cmds);
            break;
        case State::WAITING_ROOM:
            if (_quickMatchMode) addQuickMatchPanel(cmds);
            else if (_isHost) addCreateRoomPanel(cmds);
            else addJoinRoomPanel(cmds);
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

    if (_showServerDropdown) {
        addServerDropdown(cmds);
    }

    return cmds;
}

void PlayOnlineScene::addStatusBar(std::vector<RenderCommand>& cmds) const {
    float backBtnSz = _H * 0.08f;
    float bx = _W * 0.03f;
    float by = _H * 0.02f;

    RenderCommand backShadow;
    backShadow.type = RenderCommand::RECT;
    backShadow.x = bx + 2;
    backShadow.y = by + 2;
    backShadow.w = backBtnSz;
    backShadow.h = backBtnSz;
    backShadow.color = 0x44000000;
    backShadow.cornerRadius = (int)(backBtnSz * 0.5f);
    cmds.push_back(backShadow);

    RenderCommand backIcon;
    backIcon.type = RenderCommand::IMAGE;
    backIcon.name = "ic_prev";
    backIcon.imagePath = AssetManager::getImagePath("images/ic_prev.png");
    backIcon.x = bx;
    backIcon.y = by;
    backIcon.w = backBtnSz;
    backIcon.h = backBtnSz;
    cmds.push_back(backIcon);

    addLabel(cmds, "Play Online", _W * 0.15f, _H * 0.01f, _W * 0.70f, _H * 0.1f,
             0xFFFFFFFF, (int)(_H * 0.055f), true, 'C');

    addLabel(cmds, _statusMsg, _W * 0.02f, _H * 0.1f, _W * 0.96f, _H * 0.035f,
             0xFFFFE8D0, (int)(_H * 0.022f), true, 'C');
}

void PlayOnlineScene::addStyledButton(std::vector<RenderCommand>& cmds, const Button& btn) const {
    if (btn.bounds.w <= 0 || btn.bounds.h <= 0) return;

    RenderCommand btnBg;
    btnBg.type = RenderCommand::RECT;
    btnBg.x = btn.bounds.x;
    btnBg.y = btn.bounds.y;
    btnBg.w = btn.bounds.w;
    btnBg.h = btn.bounds.h;
    btnBg.color = btn.bgColor;
    btnBg.cornerRadius = btn.cornerRadius;
    btnBg.shadow = true;
    cmds.push_back(btnBg);

    if (!btn.label.empty()) {
        addLabel(cmds, btn.label, btn.bounds.x, btn.bounds.y, btn.bounds.w, btn.bounds.h,
                 0xFFFFFFFF, (int)(btn.bounds.h * 0.4f), true, 'C');
    }
}

void PlayOnlineScene::addLabel(std::vector<RenderCommand>& cmds, const std::string& text,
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

void PlayOnlineScene::addLobbyOption(std::vector<RenderCommand>& cmds, const Button& btn,
                                     const std::string& subtitle) const {
    const Rect& b = btn.bounds;
    if (b.w <= 0 || b.h <= 0) return;

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = b.x; bg.y = b.y; bg.w = b.w; bg.h = b.h;
    bg.color = btn.bgColor;
    bg.cornerRadius = btn.cornerRadius;
    bg.shadow = true;
    cmds.push_back(bg);

    float pad = b.h * 0.18f;
    float iconSz = b.h * 0.52f;
    float iconX = b.x + pad;
    float iconY = b.y + (b.h - iconSz) * 0.5f;
    if (!btn.imageName.empty()) {
        RenderCommand disc;
        disc.type = RenderCommand::RECT;
        disc.x = iconX - iconSz * 0.18f; disc.y = b.y + (b.h - iconSz * 1.36f) * 0.5f;
        disc.w = iconSz * 1.36f; disc.h = iconSz * 1.36f;
        disc.color = 0x33FFFFFF;
        disc.cornerRadius = (int)(iconSz * 0.68f);
        cmds.push_back(disc);

        RenderCommand icon;
        icon.type = RenderCommand::IMAGE;
        icon.name = btn.imageName;
        icon.imagePath = AssetManager::getImagePath(btn.imageName);
        icon.x = iconX; icon.y = iconY; icon.w = iconSz; icon.h = iconSz;
        cmds.push_back(icon);
    }

    float textX = iconX + iconSz + b.w * 0.04f;
    float textW = b.x + b.w - textX - pad;
    addLabel(cmds, btn.label, textX, b.y + b.h * 0.16f, textW, b.h * 0.42f,
             0xFFFFFFFF, (int)(b.h * 0.30f), true, 'L');
    addLabel(cmds, subtitle, textX, b.y + b.h * 0.56f, textW, b.h * 0.30f,
             0xCCFFFFFF, (int)(b.h * 0.18f), false, 'L');
}

void PlayOnlineScene::addLobbyPanel(std::vector<RenderCommand>& cmds) const {
    addLabel(cmds, "Multiplayer Lobby", 0, _H * 0.155f, _W, _H * 0.06f,
             0xFFFFFFFF, (int)(_H * 0.045f), true, 'C');

    auto tile = [&](const Button& btn, const std::string& title, const std::string& subtitle) {
        const Rect& b = btn.bounds;
        if (b.w <= 0 || b.h <= 0) return;
        const float sz = b.w;
        const int rad = (int)(sz * 0.07f);
        const float edge = std::max(3.f, sz * 0.02f);

        RenderCommand frame;
        frame.type = RenderCommand::RECT;
        frame.x = b.x; frame.y = b.y; frame.w = sz; frame.h = sz;
        frame.color = 0xFF783818; frame.cornerRadius = rad;
        frame.shadow = true; frame.shadowDy = 10; frame.shadowBlur = 22; frame.shadowColor = 0x88000000;
        cmds.push_back(frame);

        RenderCommand panel;
        panel.type = RenderCommand::RECT;
        panel.x = b.x + edge; panel.y = b.y + edge;
        panel.w = sz - edge * 2.f; panel.h = sz - edge * 2.f;
        panel.color = 0xFFA35125; panel.cornerRadius = std::max(0, rad - (int)edge);
        cmds.push_back(panel);

        RenderCommand inset;
        inset.type = RenderCommand::RECT;
        inset.x = b.x + sz * 0.07f; inset.y = b.y + sz * 0.07f;
        inset.w = sz * 0.86f; inset.h = sz * 0.50f;
        inset.color = 0xFF703A20; inset.cornerRadius = (int)(sz * 0.04f);
        cmds.push_back(inset);

        RenderCommand strip;
        strip.type = RenderCommand::RECT;
        strip.x = b.x + sz * 0.07f; strip.y = b.y + sz * 0.07f + sz * 0.50f - sz * 0.025f;
        strip.w = sz * 0.86f; strip.h = sz * 0.025f;
        strip.color = btn.bgColor; strip.cornerRadius = 0;
        cmds.push_back(strip);

        if (!btn.imageName.empty()) {
            float iconSz = sz * 0.40f;
            RenderCommand icon;
            icon.type = RenderCommand::IMAGE;
            icon.name = btn.imageName;
            icon.imagePath = AssetManager::getImagePath(btn.imageName);
            icon.x = b.x + (sz - iconSz) * 0.5f;
            icon.y = b.y + sz * 0.07f + (sz * 0.50f - iconSz) * 0.5f;
            icon.w = iconSz; icon.h = iconSz;
            cmds.push_back(icon);
        }

        addLabel(cmds, title, b.x, b.y + sz * 0.61f, sz, sz * 0.15f,
                 0xFFFFFFFF, (int)(sz * 0.11f), true, 'C');
        addLabel(cmds, subtitle, b.x, b.y + sz * 0.77f, sz, sz * 0.12f,
                 0xFFFFE8D0, (int)(sz * 0.07f), true, 'C');
    };

    std::string catSub = _categoryButton.label;
    size_t colon = catSub.find(':');
    if (colon != std::string::npos) {
        catSub = catSub.substr(colon + 1);
        while (!catSub.empty() && catSub[0] == ' ') catSub.erase(0, 1);
    }

    tile(_quickMatchButton, "Quick Match", "Play with anyone");
    tile(_createRoomButton, "Create Room", "Invite friends");
    tile(_joinRoomButton, "Join Room", "Enter a room code");
    tile(_categoryButton, "Category", catSub);

    addStyledButton(cmds, _serverButton);

    RenderCommand dropArrow;
    dropArrow.type = RenderCommand::IMAGE;
    dropArrow.name = "ic_dropdown";
    dropArrow.imagePath = AssetManager::getImagePath("images/ic_dropdown.png");
    float arrowSz = _serverButton.bounds.h * 0.55f;
    dropArrow.x = _serverButton.bounds.x + _serverButton.bounds.w - arrowSz - _serverButton.bounds.h * 0.18f;
    dropArrow.y = _serverButton.bounds.y + (_serverButton.bounds.h - arrowSz) * 0.5f;
    dropArrow.w = arrowSz;
    dropArrow.h = arrowSz;
    cmds.push_back(dropArrow);
}

std::string PlayOnlineScene::renderImGui() {
    if (!_pendingAudio.empty()) {
        std::string audio = _pendingAudio;
        _pendingAudio.clear();
        return audio;
    }
    if (_showCategoryPicker) return renderCategoryPicker();
    if (!_showJoinDialog) return "";
    return renderJoinRoomPopup();
}
