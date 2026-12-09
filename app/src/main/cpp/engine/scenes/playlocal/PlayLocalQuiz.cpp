#include "PlayLocal.h"
#include "PlayLocalInternal.h"
#include "engine/core/QuizManager.h"
#include "engine/utils/AssetManager.h"
#include "data/profile.h"
#include "jni/currency.h"
#include "engine/core/CurrencyFx.h"
#include "jni/quiz.h"
#include <algorithm>
#include <random>
#include <chrono>
#include <ctime>
#include <cstdio>
#include <cstdint>
#include <android/log.h>

#define LOG_TAG "PlayLocalScene"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

namespace {
constexpr float kCountdownDuration = 3.f;
constexpr float kResultDisplayTime = 2.f;
}

void PlayLocalScene::setupQuestions() {
    _questions.clear();

    // PHASE 6: Load real questions from QuizManager (populated by Firebase).
    QuizManager& qm = QuizManager::getInstance();
    if (qm.hasData()) {
        auto data = qm.getQuestionsForCategory(_selectedCategoryId, 5);
        for (const auto& d : data) {
            LocalQuizQuestion q;
            q.question     = d.text;
            q.choices[0]   = d.options[0];
            q.choices[1]   = d.options[1];
            q.choices[2]   = d.options[2];
            q.choices[3]   = d.options[3];
            q.correctIndex = d.correctIndex;
            q.explanation  = d.explanation;
            _questions.push_back(q);
        }
        return;
    }

    LOGD("QuizManager empty; Local Play is waiting for Firestore questions");
}

void PlayLocalScene::loadRandomQuestions() {
    _selectedQuestions.clear();
    setupQuestions();
    if (_questions.empty()) {
        _totalQuestions = 0;
        return;
    }

    // Create list of indices
    std::vector<int> indices(_questions.size());
    for (int i = 0; i < (int)_questions.size(); i++) {
        indices[i] = i;
    }

    // Shuffle
    unsigned seed = std::chrono::system_clock::now().time_since_epoch().count();
    std::shuffle(indices.begin(), indices.end(), std::default_random_engine(seed));

    // Select random questions
    int numToTake = std::min(_totalQuestions, (int)_questions.size());
    for (int i = 0; i < numToTake; i++) {
        _selectedQuestions.push_back(indices[i]);
    }

    _totalQuestions = (int)_selectedQuestions.size();
    LOGD("Loaded %d random questions", _totalQuestions);
}

void PlayLocalScene::startGame(GameMode mode) {
    _currentMode = mode;
    _playerScore = 0;
    _opponentScore = 0;
    _questionsAnswered = 0;
    _correctAnswers = 0;
    _rewardGranted = false;
    _livesRemaining = 3;
    _comboStreak = 0;

    loadRandomQuestions();
    if (_selectedQuestions.empty()) {
        _state = GameState::MENU;
        LOGD("Cannot start Local Play; no Firestore questions loaded");
        return;
    }
    startCountdown();
}

void PlayLocalScene::startDailySprint() {
    _currentMode = GameMode::DAILY_SPRINT;
    _playerScore = _opponentScore = _questionsAnswered = _correctAnswers = 0;
    _currentQuestion = 0;
    _rewardGranted = false;
    _dailyDateKey.clear();
    _selectedQuestions.clear();

    const std::time_t now = std::time(nullptr);
    std::tm utc{};
    gmtime_r(&now, &utc);
    char date[16] = {};
    std::strftime(date, sizeof(date), "%Y%m%d", &utc);
    _dailyDateKey = date;
    _dailyBestScore = Quiz_getDailySprintBest(_dailyDateKey);
    const unsigned seed = static_cast<unsigned>(std::stoul(_dailyDateKey));

    setupQuestions();
    const auto categories = QuizManager::getInstance().getSortedCategoryIds();
    std::vector<QuizQuestionData> daily;
    _dailyCategoryName = "Mixed";
    if (!categories.empty()) {
        const long long epochDay = static_cast<long long>(now) / 86400LL;
        const size_t categoryIndex = static_cast<size_t>(epochDay % categories.size());
        _dailyCategoryName = categories[categoryIndex];
        daily = QuizManager::getInstance().selectFromCategoryBySeed(_dailyCategoryName, 5, seed);
    }
    if (daily.size() < 5) {
        daily = QuizManager::getInstance().selectMixedBySeed(5, seed);
        _dailyCategoryName = "Mixed";
    }
    _questions.clear();
    for (const auto& d : daily) {
        LocalQuizQuestion q;
        q.question = d.text;
        for (int i = 0; i < 4; ++i) q.choices[i] = d.options[i];
        q.correctIndex = d.correctIndex;
        q.explanation = d.explanation;
        _questions.push_back(q);
    }
    _selectedQuestions.clear();
    for (int i = 0; i < static_cast<int>(_questions.size()); ++i) _selectedQuestions.push_back(i);
    _totalQuestions = static_cast<int>(_selectedQuestions.size());
    if (_totalQuestions == 0) {
        _currentMode = GameMode::NONE;
        _state = GameState::MENU;
        return;
    }
    _livesRemaining = 3;
    _comboStreak = 0;
    startCountdown();
}

void PlayLocalScene::startCountdown() {
    _state = GameState::COUNTDOWN;
    _countdownTimer = kCountdownDuration;
    LOGD("Starting countdown for mode: %d", (int)_currentMode);
}

void PlayLocalScene::startQuestion() {
    if (_currentQuestion >= _totalQuestions) {
        endGame();
        return;
    }
    if (_currentQuestion < 0 || _currentQuestion >= (int)_selectedQuestions.size()) {
        endGame();
        return;
    }

    _selectedAnswer = -1;
    _correctAnswer = -1;
    _questionTimer = PlayLocalDetail::kQuestionTimeLimit;
    _state = GameState::QUIZ_ACTIVE;
    updateAnswerLayout();

    LOGD("Starting question %d of %d", _currentQuestion + 1, _totalQuestions);
}

void PlayLocalScene::checkAnswer(int answerIndex) {
    _selectedAnswer = answerIndex;
    const LocalQuizQuestion& q = _questions[_selectedQuestions[_currentQuestion]];
    _correctAnswer = q.correctIndex;

    bool isCorrect = (_selectedAnswer == _correctAnswer);

    if (isCorrect) {
        _playerScore += 10;
        if (_currentMode == GameMode::DAILY_SPRINT)
            _playerScore += std::max(0, static_cast<int>(_questionTimer));
        _correctAnswers++;
        _comboStreak++;
        _pendingAudio = AssetManager::getAudioPath("audios/correct.mp3");

        // Bonus points for combo
        if (_comboStreak >= 3) {
            _playerScore += 5;
            LOGD("Combo bonus! Streak: %d", _comboStreak);
            // Escalating feedback: the longer the streak, the hotter the colour.
            const ImU32 hot = _comboStreak >= 7 ? IM_COL32(255, 105, 220, 255)
                            : _comboStreak >= 5 ? IM_COL32(255, 150, 60, 255)
                                                : IM_COL32(255, 221, 116, 255);
            CurrencyFx::getInstance().toast("COMBO x" + std::to_string(_comboStreak) + "  +5",
                                            _W * 0.5f, _H * 0.20f, hot);
            if (_comboStreak >= 5) CurrencyFx::getInstance().burst(0, _W * 0.5f, _H * 0.5f, 8);
        }

        if (_currentMode == GameMode::SURVIVAL) {
            // Survival mode: no penalty for correct answers
            LOGD("Correct! Lives: %d, Score: %d", _livesRemaining, _playerScore);
        } else {
            // 1v1 mode: opponent gets points for wrong answers?
            LOGD("Correct! Player: %d, Opponent: %d", _playerScore, _opponentScore);
        }
    } else {
        _pendingAudio = AssetManager::getAudioPath("audios/wrong.mp3") + "|action:vibrate_wrong";
        if (_currentMode == GameMode::SURVIVAL) {
            _livesRemaining--;
            _comboStreak = 0;
            LOGD("Wrong! Lives remaining: %d", _livesRemaining);

            if (_livesRemaining <= 0) {
                endGame();
                return;
            }
        } else {
            // 1v1 mode: opponent gets points when player is wrong
            _opponentScore += 10;
            _comboStreak = 0;
            LOGD("Wrong! Player: %d, Opponent: %d", _playerScore, _opponentScore);
        }
    }

    _state = GameState::QUIZ_RESULT;
    _resultTimer = kResultDisplayTime;
    _questionsAnswered++;
}

void PlayLocalScene::nextQuestion() {
    _currentQuestion++;

    if (_currentQuestion >= _totalQuestions) {
        endGame();
    } else {
        startQuestion();
    }
}

void PlayLocalScene::endGame() {
    _state = GameState::GAME_OVER;
    awardSessionRewards();
    LOGD("Game Over! Final Score: %d", _playerScore);
}

void PlayLocalScene::awardSessionRewards() {
    if (_rewardGranted) return;
    _rewardGranted = true;
    int correct = std::max(0, _correctAnswers);
    int capped  = std::min(correct, 5);
    bool won    = (_currentMode == GameMode::SURVIVAL)
                  ? _questionsAnswered >= 3
                  : (_currentMode == GameMode::DAILY_SPRINT)
                    ? _correctAnswers >= 3
                    : _playerScore > _opponentScore;
    bool perfect = (_currentMode != GameMode::SURVIVAL) && (capped == 5);
    int coins = capped * 15;
    int gems  = 0;
    if (won)    { coins += 100; gems += 2; }
    if (perfect){ coins += 200; gems += 5; }
    _lastCoinsEarned = coins;
    _lastGemsEarned  = gems;
    if (_currentMode == GameMode::DAILY_SPRINT) {
        Quiz_saveDailySprintBest(_dailyDateKey, _playerScore);
        _dailyBestScore = std::max(_dailyBestScore, _playerScore);
    }
    const bool dailyFirstCompletion = _currentMode != GameMode::DAILY_SPRINT ||
                                      Quiz_claimDailySprintReward(_dailyDateKey);
    if (!dailyFirstCompletion) {
        _lastCoinsEarned = 0;
        _lastGemsEarned = 0;
        return;
    }
    if (!ProfileManager::getInstance().isLoggedIn()) return;
    Currency_awardQuizProgress(correct, std::max(1, _totalQuestions), won, _playerScore);
    if (coins > 0) Currency_award(0, coins);
    if (gems  > 0) Currency_award(1, gems);
}

void PlayLocalScene::resetGame() {
    _state = GameState::MENU;
    _currentMode = GameMode::NONE;
    _currentQuestion = 0;
    _playerScore = 0;
    _opponentScore = 0;
    _questionsAnswered = 0;
    _correctAnswers = 0;
    _rewardGranted = false;
    _livesRemaining = 3;
    _comboStreak = 0;
    _selectedQuestions.clear();
    _pendingAudio.clear();
}

