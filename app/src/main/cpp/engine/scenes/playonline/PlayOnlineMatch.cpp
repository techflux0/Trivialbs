#include "PlayOnline.h"
#include "engine/core/QuizManager.h"
#include "engine/network/SharedQuiz.h"
#include "jni/quiz.h"
#include "engine/input/InputManager.h"
#include "engine/utils/AssetManager.h"
#include "engine/utils/AvatarUtil.h"
#include "engine/ui/LottieLoader.h"
#include "engine/ui/GameOverScreen.h"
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

static void addQuizPanelBox(std::vector<RenderCommand>& cmds,
                            float x, float y, float w, float h, float screenH) {
    const int radius = static_cast<int>(screenH * 0.014f);
    const float inset = std::max(2.f, screenH * 0.004f);
    RenderCommand frame;
    frame.type = RenderCommand::RECT;
    frame.x = x; frame.y = y; frame.w = w; frame.h = h;
    frame.color = 0xFF783818; frame.cornerRadius = radius;
    frame.shadow = true; frame.shadowDy = 12; frame.shadowBlur = 24;
    frame.shadowColor = 0x88000000;
    cmds.push_back(frame);

    RenderCommand panel;
    panel.type = RenderCommand::RECT;
    panel.x = x + inset; panel.y = y + inset;
    panel.w = w - inset * 2.f; panel.h = h - inset * 2.f;
    panel.color = 0xFFA35125;
    panel.cornerRadius = std::max(0, radius - static_cast<int>(inset));
    cmds.push_back(panel);
}

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace OnlineSync {
    static const nByte SEED     = 6;
    static const nByte CATEGORY = 7;
}

void PlayOnlineScene::setupQuestions() {
    // Questions are now built fresh per match (see beginQuizLoad / buildSeededQuestions).
    _questions.clear();
}


void PlayOnlineScene::refreshCategoryList() {
    _categoryIds = QuizManager::getInstance().getSortedCategoryIds();
}

void PlayOnlineScene::beginQuizLoad() {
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
    showQuestionLoadingDialog();
    LOGD("PlayOnline: loading fresh questions (seed=%u, cat=%d)", _quizSeed, _hostCategoryIndex);
}

void PlayOnlineScene::showQuestionLoadingDialog() {
    if (_questionLoadingDialog) return;
    _questionLoadingDialog = true;
    if (showLoading) {
        showLoading("Loading Questions...", "Preparing your quiz. Please wait.",
                    [this]() { exitToHome(); });
    } else {
        _questionLoadingDialog = false;
    }
}

void PlayOnlineScene::dismissQuestionLoadingDialog() {
    if (!_questionLoadingDialog) return;
    _questionLoadingDialog = false;
    if (dismissDialog) dismissDialog();
}

bool PlayOnlineScene::buildSeededQuestions() {
    _questions.clear();
    QuizManager& qm = QuizManager::getInstance();

    std::vector<QuizQuestionData> data;
    if (_hostCategoryIndex >= 0) {
        auto cats = qm.getSortedCategoryIds();
        if (_hostCategoryIndex < (int)cats.size())
            data = qm.selectFromCategoryBySeed(cats[_hostCategoryIndex], 5, _quizSeed);
    }
    if (data.empty())
        data = qm.selectMixedBySeed(5, _quizSeed);

    if (data.empty()) return false;
    if (_isHost && !PhotonManager::getInstance().publishQuizQuestions(SharedQuiz::serialize(data)))
        return false;

    for (const auto& d : data) {
        OnlineQuizQuestion q;
        q.question     = d.text;
        q.choices[0]   = d.options[0];
        q.choices[1]   = d.options[1];
        q.choices[2]   = d.options[2];
        q.choices[3]   = d.options[3];
        q.correctIndex = d.correctIndex;
        _questions.push_back(q);
    }
    LOGD("PlayOnline: built %zu seeded questions", _questions.size());
    return !_questions.empty();
}


bool PlayOnlineScene::syncQuizFromRoom() {
    PhotonManager& photon = PhotonManager::getInstance();
    const PhotonQuizSnapshot snapshot = photon.getQuizSnapshot();
    if (snapshot.questions.empty()) {
        if (snapshot.phase == 4) {
            if (!_loadingQuiz) _loadTimeout = 20.f;
            _loadingQuiz = true;
            _statusMsg = "Loading match questions...";
            showQuestionLoadingDialog();
            return false;
        }
        if (snapshot.phase == 3) {
            _loadingQuiz = false;
            _state = State::GAME_OVER;
            _statusMsg = "No questions available";
            showErrorNotice("Questions Unavailable", "No questions are available for this match. Please try another match.");
            return true;
        }
        return false;
    }

    if (_sharedQuizData != snapshot.questions || _questions.empty()) {
        std::vector<QuizQuestionData> data;
        if (!SharedQuiz::deserialize(snapshot.questions, data)) return false;
        _questions.clear();
        for (const auto& d : data) {
            OnlineQuizQuestion q;
            q.question = d.text;
            for (int i = 0; i < 4; ++i) q.choices[i] = d.options[i];
            q.correctIndex = d.correctIndex;
            _questions.push_back(q);
        }
        _sharedQuizData = snapshot.questions;
        _score = 0;
        _correctAnswers = 0;
        _rewardGranted = false;
    }

    _loadingQuiz = false;
    _fetchingQuiz = false;
    dismissQuestionLoadingDialog();
    if (snapshot.questionIndex >= 0 && snapshot.questionIndex < (int)_questions.size()) {
        const bool newQuestion = _currentQuestion != snapshot.questionIndex;
        _currentQuestion = snapshot.questionIndex;
        if (snapshot.phase == 2 && (_state != State::QUIZ_RESULT || newQuestion)) {
            _state = State::QUIZ_RESULT;
            _correctAnswer = snapshot.correctAnswer;
            const int elapsedMs = std::max(0, photon.getServerTime() - snapshot.phaseStartedAt);
            _questionTimer = std::max(0.f, 2.f - elapsedMs / 1000.f);
        } else if (snapshot.phase == 1 && (_state != State::QUIZ_ACTIVE || newQuestion)) {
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

void PlayOnlineScene::hostStartQuiz() {
    PhotonManager& photon = PhotonManager::getInstance();
    if (!photon.isInRoom() || !photon.isHost()) return;
    if (photon.isInRoom()) photon.clearQuizState();
    _hostCategoryIndex = _quickMatchMode ? -1 : _selectedCategoryIndex;
    _quizSeed = (unsigned)std::time(nullptr) ^ (BotSim::nextRand() * 2654435761u);
    photon.publishQuizSeed(static_cast<int>(_quizSeed));
    photon.publishQuizProgress(-1, 4);
    PhotonManager::getInstance().sendQuizEvent(OnlineSync::CATEGORY, _hostCategoryIndex);
    PhotonManager::getInstance().sendQuizEvent(OnlineSync::SEED, (int)_quizSeed);
    beginQuizLoad();
}


void PlayOnlineScene::onPhotonQuizEvent(int playerNr, nByte eventCode, int data) {
    const bool fromMaster = PhotonManager::getInstance().isMasterPlayer(playerNr);
    if (eventCode != QuizEvent::ANSWER && !fromMaster) return;
    switch (eventCode) {
        case OnlineSync::CATEGORY:
            _hostCategoryIndex = data;   // host's chosen category index (-1 = mix)
            break;
        case OnlineSync::SEED:
            _quizSeed = (unsigned)data;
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
                showQuestionLoadingDialog();
                syncQuizFromRoom();
            }
            break;
        case QuizEvent::QUESTION:
            if (!syncQuizFromRoom()) _pendingQuestionIndex = data;
            else if (data >= 0 && data < (int)_questions.size() &&
                     (_state != State::QUIZ_ACTIVE || _currentQuestion != data))
                startQuestion(data);
            break;
        case QuizEvent::ANSWER:
            if (data / 4 != _currentQuestion) break;
            LOGD("Player %d answered: %d", playerNr, data);
            _answeredNrs.insert(playerNr);   // wait for everyone before revealing
            break;
        case QuizEvent::RESULT:
            if (!syncQuizFromRoom()) break;
            if (data / 4 != _currentQuestion) break;
            _correctAnswer = data % 4;
            _state = State::QUIZ_RESULT;
            if (_selectedAnswer == _correctAnswer) {
                _correctAnswers++;
                _score += 10;
                _pendingAudio = AssetManager::getAudioPath("audios/correct.mp3");
            } else {
                _pendingAudio = AssetManager::getAudioPath("audios/wrong.mp3") + "|action:vibrate_wrong";
            }
            _statusMsg.clear();
            _questionTimer = 2.f;
            break;
        case QuizEvent::RESET:
            _state = State::GAME_OVER;
            _statusMsg = "Quiz Complete! Score: " + std::to_string(_score);
            break;
        case QuizEvent::COUNTDOWN:
            _gameStarting = true;
            _countdownTimer = (float)std::max(1, data);
            _statusMsg = "Starting in " + std::to_string((int)_countdownTimer);
            break;
        default:
            break;
    }
}


void PlayOnlineScene::startQuestion(int index) {
    if (_questions.empty()) return;
    if (index >= (int)_questions.size()) {
        _state = State::GAME_OVER;
        _statusMsg = _questions.empty()
                     ? "No questions available"
                     : "Quiz Complete! Score: " + std::to_string(_score);
        awardSessionRewards();
        _questions.clear();   // destroy questions when the game is over
        if (_isHost) {
            PhotonManager::getInstance().publishQuizProgress(index, 3, -1);
            PhotonManager::getInstance().sendQuizEvent(QuizEvent::RESET, 0);
        }
        return;
    }
    _currentQuestion = index;
    _selectedAnswer = -1;
    _correctAnswer = -1;
    _questionTimer = kQuestionTimer;
    _state = State::QUIZ_ACTIVE;
    _statusMsg = "Question " + std::to_string(index + 1) + " - Answer!";

    scheduleBotAnswers();
    updateAnswerLayout();

    const bool authority = _isHost;
    if (_isHost) PhotonManager::getInstance().publishQuizProgress(index, 1);
    if (authority) {
        PhotonManager::getInstance().sendQuizEvent(QuizEvent::QUESTION, index);
    }
    LOGD("Question %d started", index + 1);
}


void PlayOnlineScene::finishQuestion(int correctIdx) {
    _correctAnswer = correctIdx;
    if (_selectedAnswer == correctIdx) {
        _correctAnswers++;
        _score += 10;
        _pendingAudio = AssetManager::getAudioPath("audios/correct.mp3");
    } else {
        _pendingAudio = AssetManager::getAudioPath("audios/wrong.mp3") + "|action:vibrate_wrong";
    }
    _state = State::QUIZ_RESULT;
    _statusMsg.clear();
    _questionTimer = 2.f;

    const bool authority = _isHost;
    if (_isHost) PhotonManager::getInstance().publishQuizProgress(
            _currentQuestion, 2, correctIdx);
    if (authority) {
        PhotonManager::getInstance().sendQuizEvent(
                QuizEvent::RESULT, _currentQuestion * 4 + correctIdx);
    }
}






int PlayOnlineScene::displayPlayerCount() const {
    return std::max(_playerCount, (int)_players.size());
}


void PlayOnlineScene::resetGame() {
    _currentQuestion = 0;
    _selectedAnswer = -1;
    _correctAnswer = -1;
    _score = 0;
    _correctAnswers = 0;
    _rewardGranted = false;
    _gameStarting = false;
    _countdownTimer = 0.f;
    _answeredNrs.clear();
    _botAnswerAt.clear();
    _botAnswerChoice.clear();
    _botGame = false;
    _loadingQuiz = false;
    _pendingQuestionIndex = -1;
    _questions.clear();
    _sharedQuizData.clear();
    // Drop bot players; keep only real participants.
    _players.erase(std::remove_if(_players.begin(), _players.end(),
                                  [](const PlayerInfo& p) { return BotSim::isBot(p.playerNr); }),
                   _players.end());
}


void PlayOnlineScene::awardSessionRewards() {
    if (_rewardGranted) return;
    _rewardGranted = true;
    int correct = std::max(0, std::min(_correctAnswers, 5));
    bool won     = correct >= 3;
    int coins    = correct * 15;
    int gems     = 0;
    if (won)          { coins += 100; gems += 2; }
    if (correct == 5) { coins += 200; gems += 5; }
    _lastCoinsEarned = coins;
    _lastGemsEarned  = gems;
    if (!ProfileManager::getInstance().isLoggedIn()) return;
    Currency_awardQuizProgress(correct, 5, won, _score);
    if (coins > 0) Currency_award(0, coins);
    if (gems  > 0) Currency_award(1, gems);
}





void PlayOnlineScene::addQuizPanel(std::vector<RenderCommand>& cmds) const {
    if (_currentQuestion >= static_cast<int>(_questions.size())) return;
    const OnlineQuizQuestion& q = _questions[_currentQuestion];
    const bool reveal = (_state == State::QUIZ_RESULT);
    const QuizGeom g = quizGeom();
    const float pad = _W * 0.016f;
    const float fontSz = _H * 0.030f;
    const float lineH = fontSz * 1.4f;

    addQuizPanelBox(cmds, g.lx, g.py, g.lw, g.ph, _H);

    const float timerFrac = std::max(0.f, std::min(1.f, _questionTimer / kQuestionTimer));
    const unsigned int timerColor = timerFrac > 0.60f ? 0xFF27AE60
                                  : timerFrac > 0.30f ? 0xFFE67E22 : 0xFFE74C3C;
    addLabel(cmds, std::to_string(static_cast<int>(_questionTimer) + 1) + "s",
             g.timerX - pad * 0.5f, g.py, g.timerW + pad, g.titleH,
             0xFFFFFFFF, static_cast<int>(_H * 0.032f), true, 'C');
    addLabel(cmds, "Q" + std::to_string(_currentQuestion + 1) + "/" + std::to_string(_questions.size()),
             g.contentX, g.py, g.contentW * 0.45f, g.titleH,
             0xFFFFFFFF, static_cast<int>(_H * 0.040f), true, 'L');
    addLabel(cmds, "Score " + std::to_string(_score),
             g.contentX + g.contentW * 0.45f, g.py, g.contentW * 0.55f, g.titleH,
             0xFFFFD700, static_cast<int>(_H * 0.032f), true, 'R');

    const float barTop = g.qY;
    const float barH = g.py + g.ph - pad - barTop;
    RenderCommand track;
    track.type = RenderCommand::RECT;
    track.x = g.timerX; track.y = barTop; track.w = g.timerW; track.h = barH;
    track.color = 0xFF703A20; track.cornerRadius = static_cast<int>(g.timerW * 0.5f);
    cmds.push_back(track);
    const float fillH = std::max(g.timerW, barH * timerFrac);
    RenderCommand fill;
    fill.type = RenderCommand::RECT;
    fill.x = g.timerX; fill.y = barTop + barH - fillH; fill.w = g.timerW; fill.h = fillH;
    fill.color = timerColor; fill.cornerRadius = static_cast<int>(g.timerW * 0.5f);
    cmds.push_back(fill);

    const float qH = _questionCardH > 0.f ? _questionCardH : _H * 0.18f;
    RenderCommand qborder;
    qborder.type = RenderCommand::RECT;
    qborder.x = g.contentX - 2.f; qborder.y = g.qY - 2.f;
    qborder.w = g.contentW + 4.f; qborder.h = qH + 4.f;
    qborder.color = 0xFF562A16; qborder.cornerRadius = static_cast<int>(_H * 0.012f);
    cmds.push_back(qborder);
    RenderCommand qcard;
    qcard.type = RenderCommand::RECT;
    qcard.x = g.contentX; qcard.y = g.qY; qcard.w = g.contentW; qcard.h = qH;
    qcard.color = 0xFF703A20; qcard.cornerRadius = static_cast<int>(_H * 0.010f);
    cmds.push_back(qcard);

    const float textX = g.contentX + _W * 0.015f;
    const float textW = g.contentW - _W * 0.03f;
    const auto questionLines = wrapText(q.question, fontSz, textW);
    const float questionTextH = static_cast<float>(questionLines.size()) * lineH;
    const float questionTextY = g.qY + (qH - questionTextH) * 0.5f;
    for (size_t i = 0; i < questionLines.size(); ++i) {
        addLabel(cmds, questionLines[i], textX, questionTextY + i * lineH,
                 textW, lineH, 0xFFFFFFFF, static_cast<int>(fontSz), true, 'C');
    }

    const char letters[4] = {'A', 'B', 'C', 'D'};
    for (int i = 0; i < 4; ++i) {
        const Rect& b = _answerBtns[i].bounds;
        unsigned int color, badgeColor;
        if (reveal) {
            if (i == _correctAnswer) color = 0xFF27AE60, badgeColor = 0xFF1E8449;
            else if (i == _selectedAnswer) color = 0xFFC0392B, badgeColor = 0xFF922B21;
            else color = 0x66462414, badgeColor = 0x22FFFFFF;
        } else if (i == _selectedAnswer) {
            color = 0xFFF1C40F; badgeColor = 0xCCFFFFFF;
        } else {
            color = 0xFF5E2E18; badgeColor = 0x55F4C468;
        }

        RenderCommand answer;
        answer.type = RenderCommand::RECT;
        answer.x = b.x; answer.y = b.y; answer.w = b.w; answer.h = b.h;
        answer.color = color; answer.cornerRadius = _answerBtns[i].cornerRadius;
        answer.shadow = !reveal; answer.shadowDy = 4; answer.shadowBlur = 10;
        answer.shadowColor = 0x44000000;
        cmds.push_back(answer);

        const float badge = b.h * 0.62f;
        const float badgeX = b.x + b.h * 0.20f;
        const float badgeY = b.y + (b.h - badge) * 0.5f;
        RenderCommand badgeBg;
        badgeBg.type = RenderCommand::RECT;
        badgeBg.x = badgeX; badgeBg.y = badgeY; badgeBg.w = badge; badgeBg.h = badge;
        badgeBg.color = badgeColor; badgeBg.cornerRadius = static_cast<int>(badge * 0.28f);
        cmds.push_back(badgeBg);
        addLabel(cmds, std::string(1, letters[i]), badgeX, badgeY, badge, badge,
                 (i == _selectedAnswer && !reveal) ? 0xFF222222 : 0xFFFFFFFF,
                 static_cast<int>(badge * 0.62f), true, 'C');

        const float choiceX = badgeX + badge + b.w * 0.03f;
        const float choiceW = b.x + b.w - choiceX - b.h * 0.15f;
        const unsigned int textColor = (i == _selectedAnswer && !reveal) ? 0xFF1A1A1A : 0xFFFFFFFF;
        const auto choiceLines = wrapText(q.choices[i], fontSz, choiceW);
        const float choiceTextH = static_cast<float>(choiceLines.size()) * lineH;
        const float choiceTextY = b.y + (b.h - choiceTextH) * 0.5f;
        for (size_t li = 0; li < choiceLines.size(); ++li) {
            addLabel(cmds, choiceLines[li], choiceX, choiceTextY + li * lineH,
                     choiceW, lineH, textColor, static_cast<int>(fontSz), true, 'L');
        }
    }

    addPlayerColumn(cmds);
}



void PlayOnlineScene::addPlayerColumn(std::vector<RenderCommand>& cmds) const {
    const QuizGeom g = quizGeom();
    const float pad = _W * 0.016f;
    addQuizPanelBox(cmds, g.rx, g.py, g.rw, g.ph, _H);
    addLabel(cmds, "Players " + std::to_string(_answeredNrs.size()) + "/" +
                   std::to_string(displayPlayerCount()),
             g.rx, g.py, g.rw, g.titleH, 0xFFFFFFFF,
             static_cast<int>(_H * 0.034f), true, 'C');

    const bool reveal = (_state == State::QUIZ_RESULT);
    const float startY = g.qY;
    const float gapY = _H * 0.014f;
    const float availableH = g.py + g.ph - pad - startY;
    const float cardH = std::min(_H * 0.150f, (availableH - 3.f * gapY) / 4.f);
    const int slots = std::max(2, std::min(4, displayPlayerCount()));

    for (int i = 0; i < slots; ++i) {
        const PlayerInfo* player = i < static_cast<int>(_players.size()) ? &_players[i] : nullptr;
        const float y = startY + i * (cardH + gapY);
        const bool isLocal = player && player->playerNr == _localPlayerNr;
        const bool answered = player && _answeredNrs.count(player->playerNr) > 0;

        RenderCommand card;
        card.type = RenderCommand::RECT;
        card.x = g.playersX; card.y = y; card.w = g.playersW; card.h = cardH;
        card.color = !player ? 0x55462414 : (isLocal ? 0xFF8A4A1E : 0xFF703A20);
        card.cornerRadius = static_cast<int>(cardH * 0.20f);
        card.shadow = player != nullptr;
        cmds.push_back(card);

        if (player) {
            RenderCommand accent;
            accent.type = RenderCommand::RECT;
            accent.x = g.playersX; accent.y = y; accent.w = g.playersW * 0.025f; accent.h = cardH;
            accent.color = answered ? 0xFF27AE60 : 0xFFE67E22;
            accent.cornerRadius = static_cast<int>(cardH * 0.20f);
            cmds.push_back(accent);
        }

        const float avatarSize = cardH * 0.52f;
        const float avatarX = g.playersX + g.playersW * 0.06f;
        const float avatarY = y + (cardH - avatarSize) * 0.5f;
        RenderCommand avatarBg;
        avatarBg.type = RenderCommand::RECT;
        avatarBg.x = avatarX; avatarBg.y = avatarY;
        avatarBg.w = avatarSize; avatarBg.h = avatarSize;
        avatarBg.color = player ? 0xFFF4C468 : 0x33FFFFFF;
        avatarBg.cornerRadius = static_cast<int>(avatarSize * 0.5f);
        cmds.push_back(avatarBg);

        if (!player) {
            addLabel(cmds, "Waiting...", avatarX + avatarSize + g.playersW * 0.05f,
                     y, g.playersW * 0.55f, cardH, 0xCCFFE8D0,
                     static_cast<int>(_H * 0.024f), true, 'L');
            continue;
        }

        RenderCommand avatar;
        const std::string source = AvatarUtil::resolvePlayerSource(player->avatarUrl, isLocal);
        AvatarUtil::fillAvatarImage(avatar, source, avatarX, avatarY, avatarSize);
        cmds.push_back(avatar);

        const float infoX = avatarX + avatarSize + g.playersW * 0.05f;
        const float infoW = g.playersX + g.playersW - infoX - g.playersW * 0.04f;
        addLabel(cmds, isLocal ? (player->name + " (You)") : player->name,
                 infoX, y + cardH * 0.08f, infoW, cardH * 0.32f,
                 isLocal ? 0xFFFFD700 : 0xFFFFFFFF,
                 static_cast<int>(_H * 0.026f), true, 'L');
        const std::string status = answered ? (reveal ? "Locked in" : "Answered") : "Thinking...";
        const unsigned int statusColor = answered ? 0xFF2ECC71 : 0xFFFFC890;
        addLabel(cmds, status, infoX, y + cardH * 0.42f, infoW, cardH * 0.26f,
                 statusColor, static_cast<int>(_H * 0.022f), true, 'L');
        const int shownScore = isLocal ? _score : player->score;
        addLabel(cmds, std::to_string(shownScore), infoX, y + cardH * 0.68f,
                 infoW, cardH * 0.28f, 0xFFFFD700,
                 static_cast<int>(_H * 0.030f), true, 'L');
    }
}




void PlayOnlineScene::addResultPanel(std::vector<RenderCommand>& cmds) const {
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
