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

void QuickPlayScreen::addPlayer(int playerNr, const std::string& name, const std::string& avatarUrl) {
    for (auto& p : _players) {
        if (p.playerNr == playerNr) {
            if (!name.empty()) p.name = name;
            if (!avatarUrl.empty()) p.avatarUrl = AvatarUtil::normalizePhotoUrl(avatarUrl);
            if (playerNr == _localPlayerNr) {
                ProfileManager& profile = ProfileManager::getInstance();
                if (!profile.getPhotoUrl().empty())
                    p.avatarUrl = AvatarUtil::normalizePhotoUrl(profile.getPhotoUrl());
            }
            return;
        }
    }

    PlayerInfo newPlayer;
    newPlayer.playerNr = playerNr;
    if (playerNr == _localPlayerNr) {
        ProfileManager& profile = ProfileManager::getInstance();
        newPlayer.name = profile.getPlayerName();
        if (newPlayer.name.empty() || newPlayer.name == "GUEST") newPlayer.name = _localDisplayName;
        newPlayer.level = profile.isLoggedIn() ? profile.getLevel() : 1;
        newPlayer.avatarUrl = AvatarUtil::normalizePhotoUrl(profile.getPhotoUrl());
    } else {
        newPlayer.name = name.empty() ? QuickPlayDetail::fallbackGuestName(playerNr) : name;
        newPlayer.level = 1;
        newPlayer.avatarUrl = AvatarUtil::normalizePhotoUrl(avatarUrl);
    }
    newPlayer.isReady  = true;
    newPlayer.score    = 0;
    _players.push_back(newPlayer);

    if (playerNr != _localPlayerNr && !BotSim::isBot(playerNr)) {
        _pendingAudio = AssetManager::getAudioPath("audios/joined.mp3");
    }

    _statusMsg = newPlayer.name + " joined! ("
                 + std::to_string(_players.size()) + "/"
                 + std::to_string(kMaxPlayers) + ")";
    LOGD("Player %d joined, total: %zu", playerNr, _players.size());
}

void QuickPlayScreen::removePlayer(int playerNr) {
    auto it = std::find_if(_players.begin(), _players.end(),
                           [playerNr](const PlayerInfo& p){ return p.playerNr == playerNr; });
    if (it != _players.end()) {
        _statusMsg = it->name + " left";
        _pendingAudio = AssetManager::getAudioPath("audios/joined.mp3");
        _players.erase(it);
        LOGD("Player %d left, remaining: %zu", playerNr, _players.size());

        if (_state == State::MATCHMAKING) {
            _gameStarting   = false;
            _countdownTimer = 0.f;
            if (_players.empty()) {
                _timerStarted     = false;
                _matchmakingTimer = 0.f;
                _statusMsg        = "Waiting for players...";
            }
        }
    }
}

void QuickPlayScreen::onPhotonConnected(const std::string& region) {
    LOGD("Connected to region: %s", region.c_str());
    dismissLoadingDialog();
    startMatchmaking();
}

void QuickPlayScreen::onPhotonDisconnected() {
    if (!_isVisible) return;
    _state     = State::CONNECTING;
    _statusMsg = "Disconnected. Reconnecting...";
    _players.clear();
    _gameStarting = false;
    showLoadingDialog("Reconnecting...", "The connection was lost. Reconnecting to Quick Play.");
    PhotonManager::getInstance().connect();
}

void QuickPlayScreen::onPhotonRoomJoined(const std::string& code, int playerNr) {
    _localPlayerNr = playerNr;
    _isHost        = PhotonManager::getInstance().isHost();
    LOGD("Joined room: %s as %s", code.c_str(), _isHost ? "HOST" : "PLAYER");
    _players.clear();
    for (const auto& player : PhotonManager::getInstance().getPlayers()) {
        addPlayer(player.playerNr, player.name, player.avatarUrl);
    }
    addPlayer(playerNr);
    syncQuizFromRoom();
}

void QuickPlayScreen::awardSessionRewards() {
    if (_rewardGranted) return;
    _rewardGranted = true;
    if (_score > 0) {
        if (!_pendingAudio.empty()) _pendingAudio += "|";
        _pendingAudio += "action:pgs_match_score:" + std::to_string(_score);
    }
    int correct = std::max(0, std::min(_correctAnswers, 5));
    bool won     = correct >= 3;
    int coins    = correct * 15;
    int gems     = 0;
    if (won)          { coins += 100; gems += 2; }
    if (correct == 5) { coins += 200; gems += 5; }
    _lastCoinsEarned = coins;
    _lastGemsEarned  = gems;
    if (!ProfileManager::getInstance().isLoggedIn()) return;
    Currency_awardQuizProgress(correct, 5, won);
    if (coins > 0) Currency_award(0, coins);
    if (gems  > 0) Currency_award(1, gems);
}

void QuickPlayScreen::onPhotonPlayerJoined(int playerNr, const std::string& name) {
    std::string avatar;
    for (const auto& player : PhotonManager::getInstance().getPlayers()) {
        if (player.playerNr == playerNr) {
            avatar = player.avatarUrl;
            break;
        }
    }
    addPlayer(playerNr, name, avatar);
}

void QuickPlayScreen::onPhotonPlayerLeft(int playerNr) {
    removePlayer(playerNr);
    if ((int)_players.size() < kMaxPlayers && _state == State::MATCHMAKING) {
        _statusMsg = "Waiting for players ("
                     + std::to_string(_players.size()) + "/"
                     + std::to_string(kMaxPlayers) + ")";
    }
}

void QuickPlayScreen::onPhotonQuizEvent(int playerNr, nByte eventCode, int data) {
    LOGD("Quiz event received: %d from player %d with data %d", eventCode, playerNr, data);

    const bool fromMaster = PhotonManager::getInstance().isMasterPlayer(playerNr);
    if (eventCode != QuickPlayEvent::ANSWER && !fromMaster) return;

    switch (eventCode) {
        case QuickPlayEvent::START_GAME:
            if (!_isHost) {
                _questions.clear();
                _sharedQuizData.clear();
                _currentQuestion = 0;
                _score = 0;
                _correctAnswers = 0;
                _rewardGranted = false;
                _loadingQuiz = true;
                _fetchingQuiz = false;
                _loadTimeout = 20.f;
                _statusMsg = "Waiting for match questions...";
                showLoadingDialog("Loading Questions...", "Waiting for the match questions.");
                syncQuizFromRoom();
            }
            break;

        case QuickPlayEvent::QUESTION:
            if (!_isHost) {
                if (!syncQuizFromRoom()) _pendingQuestionIndex = data;
                else if (data >= 0 && data < _totalQuestions &&
                         (_state != State::QUIZ_ACTIVE || _currentQuestion != data))
                    startQuestion(data);
            }
            break;

        case QuickPlayEvent::ANSWER:
            if (data / 4 != _currentQuestion) break;
            LOGD("Player %d answered question %d choice %d", playerNr, data / 4, data % 4);
            _answeredNrs.insert(playerNr);
            break;

        case QuickPlayEvent::RESULT:
            if (!_isHost) {
                if (!syncQuizFromRoom()) break;
                if (data / 4 != _currentQuestion) break;
                _correctAnswer = data % 4;
                _state         = State::QUIZ_RESULT;
                _questionTimer = 2.f;
                if (_selectedAnswer == _correctAnswer) {
                    _score += 10;
                    _correctAnswers++;
                    _pendingAudio = AssetManager::getAudioPath("audios/correct.mp3");
                } else {
                    _pendingAudio = AssetManager::getAudioPath("audios/wrong.mp3") + "|action:vibrate_wrong";
                }
            }
            break;

        case QuickPlayEvent::NEXT_QUESTION:
            if (!_isHost) {
                if (!syncQuizFromRoom()) _pendingQuestionIndex = data;
                else if (data >= 0 && data < _totalQuestions &&
                         (_state != State::QUIZ_ACTIVE || _currentQuestion != data))
                    startQuestion(data);
            }
            break;
    }
}

void QuickPlayScreen::onPhotonError(int code, const std::string& msg) {
    _statusMsg = "Error: " + msg;
    LOGE("Photon error %d: %s", code, msg.c_str());
    if (!_isVisible) return;
    dismissLoadingDialog();
    if (showNotice) {
        showNotice("Connection Failed", "Quick Play couldn't connect: " + msg,
                   "OK", [this](bool) { exitToHome(); });
    }
}
