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
    LOGD("PlayOnline: loading fresh questions (seed=%u, cat=%d)", _quizSeed, _hostCategoryIndex);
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
            return false;
        }
        if (snapshot.phase == 3) {
            _loadingQuiz = false;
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
    Currency_awardQuizProgress(correct, 5, won);
    if (coins > 0) Currency_award(0, coins);
    if (gems  > 0) Currency_award(1, gems);
}





void PlayOnlineScene::addQuizPanel(std::vector<RenderCommand>& cmds) const {
    if (_currentQuestion >= (int)_questions.size()) return;
    const OnlineQuizQuestion& q = _questions[_currentQuestion];
    const bool reveal = (_state == State::QUIZ_RESULT);

    const float leftX = _W * 0.035f;
    const float leftW = _W * 0.575f;

    // ── Top bar: question index + countdown timer bar + score ─────────────────
    float tbY = _H * 0.145f;
    float tbH = _H * 0.052f;

    addLabel(cmds, "Q" + std::to_string(_currentQuestion + 1) + "/" + std::to_string((int)_questions.size()),
             leftX, tbY, leftW * 0.18f, tbH, 0xFFBBBBBB, (int)(_H * 0.026f), true, 'L');

    float barX = leftX + leftW * 0.20f;
    float barW = leftW * 0.62f;
    float timerFrac = std::max(0.f, _questionTimer / kQuestionTimer);
    unsigned int timerColor = timerFrac > 0.5f ? 0xFF27AE60 : timerFrac > 0.25f ? 0xFFE67E22 : 0xFFE74C3C;
    int barRad = (int)(tbH * 0.5f);

    RenderCommand barBg;
    barBg.type = RenderCommand::RECT;
    barBg.x = barX; barBg.y = tbY; barBg.w = barW; barBg.h = tbH;
    barBg.color = 0x33FFFFFF; barBg.cornerRadius = barRad;
    cmds.push_back(barBg);

    RenderCommand barFill;
    barFill.type = RenderCommand::RECT;
    barFill.x = barX; barFill.y = tbY; barFill.w = std::max(tbH, barW * timerFrac); barFill.h = tbH;
    barFill.color = timerColor; barFill.cornerRadius = barRad;
    cmds.push_back(barFill);

    addLabel(cmds, std::to_string((int)_questionTimer + 1) + "s", barX, tbY, barW, tbH,
             0xFFFFFFFF, (int)(tbH * 0.55f), true, 'C');

    addLabel(cmds, "Score " + std::to_string(_score), barX + barW + leftW * 0.02f, tbY,
             leftW * 0.16f, tbH, 0xFFFFD700, (int)(_H * 0.026f), true, 'R');

    // ── Question card (height sized to fit wrapped question text) ─────────────
    float qY = _H * 0.210f;
    float qH = _questionCardH > 0 ? _questionCardH : _H * 0.230f;
    RenderCommand qcard;
    qcard.type = RenderCommand::RECT;
    qcard.x = leftX; qcard.y = qY; qcard.w = leftW; qcard.h = qH;
    qcard.color = 0xFF16213E; qcard.cornerRadius = (int)(_H * 0.022f); qcard.shadow = true;
    cmds.push_back(qcard);

    RenderCommand qaccent;
    qaccent.type = RenderCommand::RECT;
    qaccent.x = leftX; qaccent.y = qY; qaccent.w = leftW * 0.018f; qaccent.h = qH;
    qaccent.color = 0xFFFFD700; qaccent.cornerRadius = (int)(_H * 0.022f);
    cmds.push_back(qaccent);

    {
        float fontSz = _H * 0.024f;
        float lineH  = fontSz * 1.42f;
        float textX  = leftX + leftW * 0.06f;
        float textW  = leftW * 0.82f;
        auto  lines  = wrapText(q.question, fontSz, textW);
        float totalH = (float)lines.size() * lineH;
        float textY  = qY + (qH - totalH) * 0.5f;
        for (size_t li = 0; li < lines.size(); li++)
            addLabel(cmds, lines[li], textX, textY + li * lineH,
                     textW, lineH, 0xFFFFFFFF, (int)fontSz, true, 'C');
    }

    // ── Answer buttons (vertical, left column) with A–D badges + result colors ─
    const char letters[4] = {'A', 'B', 'C', 'D'};
    for (int i = 0; i < 4; i++) {
        const Rect& b = _answerBtns[i].bounds;

        unsigned int color, badgeColor;
        if (reveal) {
            if (i == _correctAnswer)      { color = 0xFF27AE60; badgeColor = 0xFF1E8449; }
            else if (i == _selectedAnswer){ color = 0xFFC0392B; badgeColor = 0xFF922B21; }
            else                          { color = 0x33203A5A; badgeColor = 0x22FFFFFF; }
        } else if (i == _selectedAnswer)  { color = 0xFFF1C40F; badgeColor = 0xCCFFFFFF; }
        else                              { color = _answerBtns[i].bgColor; badgeColor = 0x33FFFFFF; }

        RenderCommand ab;
        ab.type = RenderCommand::RECT;
        ab.x = b.x; ab.y = b.y; ab.w = b.w; ab.h = b.h;
        ab.color = color; ab.cornerRadius = _answerBtns[i].cornerRadius;
        ab.shadow = !reveal;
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
        float fontSz  = _H * 0.024f;
        float lineH   = fontSz * 1.42f;
        auto  clines  = wrapText(q.choices[i], fontSz, textW);
        float totalCH = (float)clines.size() * lineH;
        float cTextY  = b.y + (b.h - totalCH) * 0.5f;
        for (size_t li = 0; li < clines.size(); li++)
            addLabel(cmds, clines[li], textX, cTextY + li * lineH,
                     textW, lineH, textColor, (int)fontSz, true, 'L');
    }

    addPlayerColumn(cmds);
}



void PlayOnlineScene::addPlayerColumn(std::vector<RenderCommand>& cmds) const {
    const float colX = _W * 0.655f;
    const float colW = _W * 0.31f;

    addLabel(cmds, "PLAYERS  " + std::to_string((int)_answeredNrs.size()) + "/" +
             std::to_string(displayPlayerCount()),
             colX, _H * 0.145f, colW, _H * 0.045f, 0xFFFFD700, (int)(_H * 0.028f), true, 'L');

    const bool reveal = (_state == State::QUIZ_RESULT);
    float cardH = _H * 0.135f;
    float gapY  = _H * 0.020f;
    float startY = _H * 0.215f;
    int   slots  = std::max(2, std::min(4, (int)_players.size()));

    for (int i = 0; i < slots; ++i) {
        const PlayerInfo* p = (i < (int)_players.size()) ? &_players[i] : nullptr;
        float y = startY + i * (cardH + gapY);
        const bool isLocal   = p && p->playerNr == _localPlayerNr;
        const bool answered  = p && _answeredNrs.count(p->playerNr) > 0;

        RenderCommand card;
        card.type = RenderCommand::RECT;
        card.x = colX; card.y = y; card.w = colW; card.h = cardH;
        card.color = !p ? 0x33202040 : (isLocal ? 0xFF243B55 : 0xFF16213E);
        card.cornerRadius = (int)(cardH * 0.20f);
        card.shadow = p != nullptr;
        cmds.push_back(card);

        // Left accent shows answered (green) / waiting (amber).
        if (p) {
            RenderCommand accent;
            accent.type = RenderCommand::RECT;
            accent.x = colX; accent.y = y; accent.w = colW * 0.025f; accent.h = cardH;
            accent.color = answered ? 0xFF27AE60 : 0xFFE67E22;
            accent.cornerRadius = (int)(cardH * 0.20f);
            cmds.push_back(accent);
        }

        float av = cardH * 0.58f;
        float avX = colX + colW * 0.06f;
        float avY = y + (cardH - av) * 0.5f;
        RenderCommand avBg;
        avBg.type = RenderCommand::RECT;
        avBg.x = avX; avBg.y = avY; avBg.w = av; avBg.h = av;
        avBg.color = p ? 0xFF3498DB : 0x33FFFFFF; avBg.cornerRadius = (int)(av * 0.5f);
        cmds.push_back(avBg);

        if (!p) {
            addLabel(cmds, "Waiting...", avX + av + colW * 0.05f, y, colW * 0.5f, cardH,
                     0x99FFFFFF, (int)(_H * 0.022f), false, 'L');
            continue;
        }

        RenderCommand avatar;
        const std::string source = AvatarUtil::resolvePlayerSource(p->avatarUrl, isLocal);
        AvatarUtil::fillAvatarImage(avatar, source, avX, avY, av);
        cmds.push_back(avatar);

        float infoX = avX + av + colW * 0.06f;
        float infoW = colX + colW - infoX - colW * 0.06f;
        addLabel(cmds, isLocal ? (p->name + " (You)") : p->name,
                 infoX, y + cardH * 0.16f, infoW, cardH * 0.38f,
                 isLocal ? 0xFFFFD700 : 0xFFFFFFFF, (int)(_H * 0.024f), true, 'L');

        std::string status = answered ? (reveal ? "Locked in" : "Answered") : "Thinking...";
        unsigned int statusColor = answered ? 0xFF2ECC71 : 0xFFE67E22;
        addLabel(cmds, status, infoX, y + cardH * 0.56f, infoW * 0.62f, cardH * 0.30f,
                 statusColor, (int)(_H * 0.020f), false, 'L');

        int shownScore = isLocal ? _score : p->score;
        addLabel(cmds, std::to_string(shownScore), colX + colW * 0.62f, y + cardH * 0.30f,
                 colW * 0.30f, cardH * 0.40f, 0xFFFFD700, (int)(_H * 0.034f), true, 'R');
    }
}




void PlayOnlineScene::addResultPanel(std::vector<RenderCommand>& cmds) const {
    (void)cmds;
}
