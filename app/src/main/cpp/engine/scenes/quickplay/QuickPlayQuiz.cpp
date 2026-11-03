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

void QuickPlayScreen::setupQuestions() {
    // Questions are now built fresh per match (see beginQuizLoad/buildSeededQuestions).
    _questions.clear();
}

void QuickPlayScreen::beginQuizLoad() {
    _questions.clear();
    _pendingQuestionIndex = -1;
    _currentQuestion = 0;
    _score = 0;
    _correctAnswers = 0;
    _rewardGranted = false;
    const bool authority = _isHost;
    _fetchingQuiz = authority;
    if (authority) Quiz_requestFreshFetch();
    _loadingQuiz = true;
    _loadTimeout = 20.f;
    _statusMsg = "Loading questions...";
    showLoadingDialog("Loading Questions...", "Preparing your Quick Play match.");
    LOGD("QuickPlay: loading fresh questions (seed=%u)", _quizSeed);
}

bool QuickPlayScreen::buildSeededQuestions() {
    _questions.clear();
    auto data = QuizManager::getInstance().selectMixedBySeed(5, _quizSeed);
    if (data.empty()) return false;
    if (_isHost && !PhotonManager::getInstance().publishQuizQuestions(SharedQuiz::serialize(data)))
        return false;
    for (const auto& d : data) {
        QuizQuestion q;
        q.question     = d.text;
        q.choices[0]   = d.options[0];
        q.choices[1]   = d.options[1];
        q.choices[2]   = d.options[2];
        q.choices[3]   = d.options[3];
        q.correctIndex = d.correctIndex;
        _questions.push_back(q);
    }
    _totalQuestions = std::min(5, (int)_questions.size());
    LOGD("QuickPlay: built %zu seeded questions", _questions.size());
    return !_questions.empty();
}

bool QuickPlayScreen::syncQuizFromRoom() {
    PhotonManager& photon = PhotonManager::getInstance();
    const PhotonQuizSnapshot snapshot = photon.getQuizSnapshot();
    if (snapshot.questions.empty()) {
        if (snapshot.phase == 4) {
            if (!_loadingQuiz) _loadTimeout = 20.f;
            _loadingQuiz = true;
            _statusMsg = "Loading match questions...";
            showLoadingDialog("Loading Questions...", "Waiting for the match questions.");
            return false;
        }
        if (snapshot.phase == 3) {
            _loadingQuiz = false;
            dismissLoadingDialog();
            _state = State::GAME_OVER;
            _statusMsg = "No questions available";
            return true;
        }
        return false;
    }

    if (_sharedQuizData != snapshot.questions || _questions.empty()) {
        std::vector<QuizQuestionData> data;
        if (!SharedQuiz::deserialize(snapshot.questions, data)) return false;
        _questions.clear();
        for (const auto& d : data) {
            QuizQuestion q;
            q.question = d.text;
            for (int i = 0; i < 4; ++i) q.choices[i] = d.options[i];
            q.correctIndex = d.correctIndex;
            _questions.push_back(q);
        }
        _sharedQuizData = snapshot.questions;
        _totalQuestions = static_cast<int>(_questions.size());
        _score = 0;
        _correctAnswers = 0;
        _rewardGranted = false;
    }

    _loadingQuiz = false;
    _fetchingQuiz = false;
    dismissLoadingDialog();
    if (snapshot.questionIndex >= 0 && snapshot.questionIndex < _totalQuestions) {
        _currentQuestion = snapshot.questionIndex;
        if (snapshot.phase == 2 &&
            (_state != State::QUIZ_RESULT || _currentQuestion != snapshot.questionIndex)) {
            _state = State::QUIZ_RESULT;
            _correctAnswer = snapshot.correctAnswer;
            const int elapsedMs = std::max(0, photon.getServerTime() - snapshot.phaseStartedAt);
            _questionTimer = std::max(0.f, 2.f - elapsedMs / 1000.f);
        } else if (snapshot.phase == 1 &&
                   (_state != State::QUIZ_ACTIVE || _currentQuestion != snapshot.questionIndex)) {
            _state = State::QUIZ_ACTIVE;
            _selectedAnswer = -1;
            _correctAnswer = -1;
            const int elapsedMs = std::max(0, photon.getServerTime() - snapshot.phaseStartedAt);
            _questionTimer = std::max(0.f, kQuestionTimer - elapsedMs / 1000.f);
            scheduleBotAnswers();
            updateAnswerLayout();
        }
    } else if (snapshot.phase == 3) {
        _state = State::GAME_OVER;
        _statusMsg = "Quiz Complete!";
    }
    return true;
}

void QuickPlayScreen::beginBotMatch() {
    PhotonManager& photon = PhotonManager::getInstance();
    if (!photon.isInRoom() || !photon.isHost()) {
        _matchmakingTimer = 1.f;
        _statusMsg = "Joining match room...";
        return;
    }
    _timerStarted = false;
    _matchmakingTimer = 0.f;

    // Make sure the local player exists even if Photon hasn't confirmed the room.
    if (_localPlayerNr <= 0) _localPlayerNr = 1;
    addPlayer(_localPlayerNr);

    // Always add 1, 2 or 3 bots at random, regardless of how many real players
    // are present, capped so the room never exceeds the max size.
    int botCount = BotSim::randRange(1, 3);
    botCount = std::min(botCount, kMaxPlayers - (int)_players.size());
    if (botCount > 0) {
        auto bots = BotSim::spawnBots(botCount, -1);
        for (auto& b : bots) _players.push_back(b);
    }
    _botGame = true;
    LOGD("Bot match: %d bots, %zu total players", botCount, _players.size());
    startQuiz();
}

void QuickPlayScreen::scheduleBotAnswers() {
    _answeredNrs.clear();
    _botAnswerAt.clear();
    _botAnswerChoice.clear();
    for (const auto& p : _players) {
        if (!BotSim::isBot(p.playerNr)) continue;
        // Answer somewhere between 1.5s and most of the way through the timer.
        _botAnswerAt[p.playerNr]     = BotSim::randFloat(1.5f, std::min(kQuestionTimer - 1.f, 10.f));
        _botAnswerChoice[p.playerNr] = BotSim::randRange(0, 3);   // purely random
    }
}

void QuickPlayScreen::serviceBots() {
    if (_currentQuestion >= (int)_questions.size()) return;
    const int correct = _questions[_currentQuestion].correctIndex;
    const float elapsed = kQuestionTimer - _questionTimer;
    for (auto& p : _players) {
        if (!BotSim::isBot(p.playerNr)) continue;
        if (_answeredNrs.count(p.playerNr)) continue;
        auto it = _botAnswerAt.find(p.playerNr);
        if (it == _botAnswerAt.end() || elapsed < it->second) continue;
        _answeredNrs.insert(p.playerNr);
        if (_botAnswerChoice[p.playerNr] == correct) p.score += 10;
    }
}

bool QuickPlayScreen::everyoneAnswered() const {
    return !_players.empty() && (int)_answeredNrs.size() >= (int)_players.size();
}

void QuickPlayScreen::startQuiz() {
    const bool authority = _isHost;
    if (authority) {
        _quizSeed = (unsigned)std::time(nullptr) ^ (BotSim::nextRand() * 2654435761u);
        if (_isHost) PhotonManager::getInstance().clearQuizState();
        if (_isHost) {
            PhotonManager::getInstance().publishQuizSeed(static_cast<int>(_quizSeed));
            PhotonManager::getInstance().publishQuizProgress(-1, 4);
        }
        PhotonManager::getInstance().sendQuizEvent(QuickPlayEvent::START_GAME, (int)_quizSeed);
    } else {
        _loadingQuiz = true;
        _statusMsg = "Waiting for match questions...";
        _loadTimeout = 20.f;
        showLoadingDialog("Loading Questions...", "Waiting for the match questions.");
        return;
    }
    beginQuizLoad();
}

void QuickPlayScreen::startQuestion(int index) {
    if (index >= _totalQuestions) {
        _state     = State::GAME_OVER;
        _statusMsg = "Quiz Complete!";
        return;
    }

    _currentQuestion = index;
    _selectedAnswer  = -1;
    _correctAnswer   = -1;
    _questionTimer   = kQuestionTimer;
    _state           = State::QUIZ_ACTIVE;
    _statusMsg       = "Question " + std::to_string(index + 1) + "/" + std::to_string(_totalQuestions);

    scheduleBotAnswers();
    updateAnswerLayout();

    const bool authority = _isHost;
    if (_isHost) PhotonManager::getInstance().publishQuizProgress(index, 1);
    if (authority) {
        PhotonManager::getInstance().sendQuizEvent(QuickPlayEvent::QUESTION, index);
    }
    LOGD("Question %d started", index + 1);
}

void QuickPlayScreen::finishQuestion(int correctIdx) {
    _correctAnswer = correctIdx;

    if (_selectedAnswer == correctIdx) {
        _score += 10;
        _correctAnswers++;
        _pendingAudio = AssetManager::getAudioPath("audios/correct.mp3");
    } else {
        _pendingAudio = AssetManager::getAudioPath("audios/wrong.mp3") + "|action:vibrate_wrong";
    }

    _state         = State::QUIZ_RESULT;
    _questionTimer = 2.f;

    const bool authority = _isHost;
    if (_isHost) PhotonManager::getInstance().publishQuizProgress(
            _currentQuestion, 2, correctIdx);
    if (authority) {
        PhotonManager::getInstance().sendQuizEvent(
                QuickPlayEvent::RESULT, _currentQuestion * 4 + correctIdx);
    }
}
