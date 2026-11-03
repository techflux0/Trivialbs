#pragma once
#include "engine/core/Button.h"
#include "engine/network/PhotonManager.h"
#include "engine/models/PlayerInfo.h"
#include "engine/scenes/BotSim.h"
#include <functional>
#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>

struct QuizQuestion {
    std::string question;
    std::string choices[4];
    int correctIndex;
};

class QuickPlayScreen {
public:
    std::function<void(const std::string&)> onNavigate;
    std::function<void(const std::string& title, const std::string& message,
                       std::function<void(bool)> callback)> showDialog;
    std::function<void(const std::string& title, const std::string& message,
                       std::function<void()> onCancel)> showLoading;
    std::function<void(const std::string& title, const std::string& message,
                       const std::string& buttonLabel,
                       std::function<void(bool)> callback)> showNotice;
    std::function<void()> dismissDialog;

    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);
    void reset();

    std::string onTouch(float tx, float ty);
    std::string onTouchDown(float tx, float ty);
    std::string onTouchUp(float tx, float ty);
    void onRoomCode(const std::string& code);
    void setCategory(const std::string& categoryId) { _selectedCategoryId = categoryId; }

    std::string getPendingAudio();

    std::vector<RenderCommand> getRenderCommands() const;

private:
    enum class State {
        CONNECTING,
        MATCHMAKING,
        QUIZ_ACTIVE,
        QUIZ_RESULT,
        GAME_OVER
    };

    static constexpr float kQuestionTimer = 15.f;
    static constexpr int kMaxPlayers = 4;

    float _matchmakingTimer = 0.f;
    bool _timerStarted = false;

    float _W = 0, _H = 0;
    State _state = State::CONNECTING;
    bool _isVisible = true;
    bool _isHost = false;
    int _localPlayerNr = 0;
    std::string _localDisplayName;
    std::string _selectedCategoryId;
    std::string _statusMsg;
    int _score = 0;
    int _correctAnswers = 0;
    bool _rewardGranted = false;
    int _lastCoinsEarned = 0;
    int _lastGemsEarned  = 0;
    bool _gameStarting = false;
    float _countdownTimer = 0.f;

    // Queued audio path for sounds triggered outside touch handlers
    std::string _pendingAudio;

    std::vector<QuizQuestion> _questions;
    std::string _sharedQuizData;
    std::vector<PlayerInfo> _players;

    int _currentQuestion = 0;
    int _totalQuestions = 0;
    int _selectedAnswer = -1;
    int _correctAnswer = -1;
    float _questionTimer = 0.f;
    float _loadingAnimTime = 0.f;
    float _questionCardH = 0.f;

    // Fresh, seeded question loading. The authority (host / bot match) picks a
    // random seed and broadcasts it so every client builds the identical mix.
    unsigned _quizSeed = 0;
    bool  _loadingQuiz = false;        // true while waiting for a fresh fetch
    bool  _fetchingQuiz = false;       // true only on the current room master
    bool  _loadingDialogActive = false;
    float _loadTimeout = 0.f;          // proceed with whatever we have if this hits 0
    int   _pendingQuestionIndex = -1;  // QUESTION event received while still loading

    Button _btnBack;
    Button _answerBtns[4];

    // Bots fill the room so a match always starts quickly.
    bool _botGame = false;
    std::unordered_set<int> _answeredNrs;          // players (real+bot) who answered
    std::unordered_map<int, float> _botAnswerAt;   // botNr -> seconds into the question
    std::unordered_map<int, int>   _botAnswerChoice;

    void beginBotMatch();
    void scheduleBotAnswers();
    void serviceBots();
    bool everyoneAnswered() const;

    void setupQuestions();
    void updateAnswerLayout();
    void beginQuizLoad();          // kick off fresh fetch + show loading
    bool buildSeededQuestions();  // build and publish the authoritative match set
    bool syncQuizFromRoom();
    void setupButtons();
    void setupPhotonCallbacks();
    void startMatchmaking();
    void showLoadingDialog(const std::string& title, const std::string& message);
    void dismissLoadingDialog();
    void startQuiz();
    void startQuestion(int index);
    void finishQuestion(int correctIdx);
    void addPlayer(int playerNr, const std::string& name = "", const std::string& avatarUrl = "");
    void removePlayer(int playerNr);
    void exitToHome();
    void requestBack();
    void leaveCurrentMatch();
    void awardSessionRewards();

    void onPhotonConnected(const std::string& region);
    void onPhotonDisconnected();
    void onPhotonRoomJoined(const std::string& code, int playerNr);
    void onPhotonPlayerJoined(int playerNr, const std::string& name);
    void onPhotonPlayerLeft(int playerNr);
    void onPhotonQuizEvent(int playerNr, nByte eventCode, int data);
    void onPhotonError(int code, const std::string& msg);

    void addStatusBar(std::vector<RenderCommand>& cmds) const;
    void addLoadingScreen(std::vector<RenderCommand>& cmds) const;
    void addMatchmakingPanel(std::vector<RenderCommand>& cmds) const;
    void addQuizPanel(std::vector<RenderCommand>& cmds) const;
    void addPlayerColumn(std::vector<RenderCommand>& cmds) const;
    void addResultPanel(std::vector<RenderCommand>& cmds) const;
    void addStyledButton(std::vector<RenderCommand>& cmds, const Button& btn) const;
    void addLabel(std::vector<RenderCommand>& cmds,
                  const std::string& text, float x, float y, float w, float h,
                  unsigned int color, int size, bool bold, char align = 'C') const;
};
