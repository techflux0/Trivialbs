#pragma once
#include "engine/core/Button.h"
#include <functional>
#include <string>
#include <vector>

struct LocalQuizQuestion {
    std::string question;
    std::string choices[4];
    int correctIndex;
    std::string explanation;
};

class PlayLocalScene {
public:
    std::function<void()> onBack;
    std::function<void(const std::string& title, const std::string& message,
                       std::function<void(bool)> callback)> showDialog;

    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);

    std::string onTouch(float tx, float ty);
    std::string onTouchDown(float tx, float ty);
    std::string onTouchUp(float tx, float ty);
    void setCategory(const std::string& categoryId) { _selectedCategoryId = categoryId; }
    std::string getPendingAudio();

    std::vector<RenderCommand> getRenderCommands() const;

private:
    enum class GameMode {
        NONE,
        ONE_VS_ONE,
        SURVIVAL,
        DAILY_SPRINT
    };

    enum class GameState {
        MENU,
        COUNTDOWN,
        QUIZ_ACTIVE,
        QUIZ_RESULT,
        GAME_OVER,
        REVIEW_ANSWERS
    };

    float _W = 0, _H = 0;
    bool _isVisible = false;
    GameMode _currentMode = GameMode::NONE;
    GameState _state = GameState::MENU;

    std::vector<LocalQuizQuestion> _questions;
    std::vector<int> _selectedQuestions;
    std::string _selectedCategoryId;
    int _currentQuestion = 0;
    int _selectedAnswer = -1;
    int _correctAnswer = -1;
    int _playerScore = 0;
    int _opponentScore = 0;
    int _totalQuestions = 5;
    int _questionsAnswered = 0;
    int _correctAnswers = 0;
    bool _rewardGranted = false;
    int _lastCoinsEarned = 0;
    int _lastGemsEarned  = 0;
    std::string _pendingAudio;
    float _questionTimer = 0.f;
    float _questionCardH = 0.f;
    float _countdownTimer = 0.f;
    float _resultTimer = 0.f;

    // Survival mode specific
    int _livesRemaining = 3;
    int _comboStreak = 0;

    // UI Buttons
    Button _backButton;
    Button _oneVsOneButton;
    Button _survivalButton;
    Button _dailySprintButton;
    Button _answerBtns[4];
    Button _nextRoundButton;
    Button _replayButton;
    Button _reviewButton;
    Button _doneButton;
    std::string _dailyDateKey;
    std::string _dailyCategoryName = "Mixed";
    int _dailyBestScore = 0;

    // Animation
    float _animProgress = 0.f;
    float _pulseAnim = 0.f;

    void setupQuestions();
    void updateAnswerLayout();
    void loadRandomQuestions();
    void startGame(GameMode mode);
    void startCountdown();
    void startQuestion();
    void checkAnswer(int answerIndex);
    void nextQuestion();
    void endGame();
    void resetGame();
    void awardSessionRewards();
    void startDailySprint();

    void addModeTile(std::vector<RenderCommand>& cmds, const Button& btn,
                     const std::string& title, const std::string& description) const;
    void addStyledButton(std::vector<RenderCommand>& cmds, const Button& btn) const;
    void addLabel(std::vector<RenderCommand>& cmds, const std::string& text,
                  float x, float y, float w, float h, unsigned int color,
                  int size, bool bold, char align = 'C') const;
};
