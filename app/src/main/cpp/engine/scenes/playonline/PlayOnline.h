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

struct OnlineQuizQuestion {
    std::string question;
    std::string choices[4];
    int correctIndex;
};

struct ServerRegion {
    std::string name;
    std::string code;
};

class PlayOnlineScene {
public:
    std::function<void()> onBack;
    std::function<void(const std::string& title, const std::string& message,
                       std::function<void(bool)> callback)> showDialog;
    std::function<void(const std::string& title, const std::string& message,
                       const std::string& buttonLabel,
                       std::function<void(bool)> callback)> showNotice;
    std::function<void(const std::string& title, const std::string& message,
                       std::function<void()> onCancel)> showLoading;
    std::function<void()> dismissDialog;

    void init(float screenW, float screenH);
    void show();
    void hide();
    void update(float dt);

    std::string onTouch(float tx, float ty);
    std::string onTouchDown(float tx, float ty);
    std::string onTouchUp(float tx, float ty);
    void onRoomCode(const std::string& code);
    void codePanel(const std::string& code);
    void setServerRegion(int regionIndex);
    void onJoinInput(const std::string& text);
    void setCategory(const std::string& categoryId) { _selectedCategoryId = categoryId; }
    std::string renderImGui();
    bool hasPopup() const { return _showJoinDialog || _showCategoryPicker; }

    std::vector<RenderCommand> getRenderCommands() const;

private:
    struct QuizGeom {
        float lx, lw, rx, rw, py, ph, titleH, timerX, timerW;
        float contentX, contentW, playersX, playersW, qY;
    };

    enum class State {
        CONNECTING,
        LOBBY,
        WAITING_ROOM,
        QUIZ_ACTIVE,
        QUIZ_RESULT,
        GAME_OVER
    };

    static constexpr float kQuestionTimer = 15.f;
    static constexpr int kMaxPlayers = 4;
    static constexpr float kQuickMatchWait = 30.f;   // wait before filling with bots

    // Quick Match (auto-start, bot-filled) vs Create/Join Room (manual) flow.
    bool _quickMatchMode = false;
    bool _botGame = false;
    float _matchmakingTimer = 0.f;
    std::unordered_set<int> _answeredNrs;
    std::unordered_map<int, float> _botAnswerAt;
    std::unordered_map<int, int>   _botAnswerChoice;

    float _W = 0, _H = 0;
    State _state = State::CONNECTING;
    bool _isVisible = true;
    bool _isHost = false;
    int _localPlayerNr = 0;
    int _playerCount = 0;
    int _selectedServerIndex = 0;
    bool _showServerDropdown = false;
    bool _showJoinDialog = false;
    bool _gameStarting = false;
    float _countdownTimer = 0.f;

    std::string _statusMsg;
    std::string _roomCode;
    std::string _joinInput;
    std::string _selectedCategoryId;
    std::string _pendingAudio;
    int _currentQuestion = 0;
    int _selectedAnswer = -1;
    int _correctAnswer = -1;
    float _questionTimer = 0.f;
    float _questionCardH = 0.f;
    int _score = 0;
    int _correctAnswers = 0;
    bool _rewardGranted = false;
    int _lastCoinsEarned = 0;
    int _lastGemsEarned  = 0;

    float _loadingAnimTime = 0.f;
    float _lottieFrame = 0.f;

    // Fresh, seeded question loading + host category selection.
    unsigned _quizSeed = 0;
    bool  _loadingQuiz = false;
    bool  _fetchingQuiz = false;
    bool  _questionLoadingDialog = false;
    float _loadTimeout = 0.f;
    int   _pendingQuestionIndex = -1;
    int   _hostCategoryIndex = -1;        // category for THIS match (-1 = random mix)
    int   _selectedCategoryIndex = -1;    // host's lobby choice (-1 = random mix)
    bool  _showCategoryPicker = false;
    bool  _errorNoticeActive = false;
    bool  _switchingRegion = false;
    std::vector<std::string> _categoryIds;

    std::vector<OnlineQuizQuestion> _questions;
    std::string _sharedQuizData;
    std::vector<ServerRegion> _servers;
    std::vector<PlayerInfo> _players;

    Button _backButton;
    Button _quickMatchButton;
    Button _createRoomButton;
    Button _joinRoomButton;
    Button _copyRoomCodeButton;
    Button _startQuizButton;
    Button _serverButton;
    Button _categoryButton;
    Button _answerBtns[4];

    void setupQuestions();
    void updateAnswerLayout();
    void beginQuizLoad();
    bool buildSeededQuestions();
    bool syncQuizFromRoom();
    void hostStartQuiz();
    void refreshCategoryList();
    void setupPhotonCallbacks();
    void setupButtons();
    void setupServers();
    void exitToHome();
    void returnToLobby();
    void resetGame();
    void awardSessionRewards();
    void addPlayer(int playerNr, const std::string& name = "", const std::string& avatarUrl = "");
    void removePlayer(int playerNr);
    void syncPlayersFromPhoton();

    void onPhotonConnected(const std::string& region);
    void onPhotonDisconnected();
    void onPhotonRoomJoined(const std::string& code, int playerNr);
    void onPhotonPlayerJoined(int playerNr, const std::string& name);
    void onPhotonPlayerLeft(int playerNr);
    void onPhotonQuizEvent(int playerNr, nByte eventCode, int data);
    void onPhotonError(int code, const std::string& msg);
    void showQuestionLoadingDialog();
    void dismissQuestionLoadingDialog();
    void showErrorNotice(const std::string& title, const std::string& message,
                         const std::string& buttonLabel = "OK",
                         std::function<void()> afterDismiss = {});

    void startQuestion(int index);
    void finishQuestion(int correctIdx);

    void beginQuickMatchBots();
    void scheduleBotAnswers();
    void serviceBots();
    bool everyoneAnswered() const;
    int  displayPlayerCount() const;
    QuizGeom quizGeom() const;

    void addStatusBar(std::vector<RenderCommand>& cmds) const;
    void addLobbyPanel(std::vector<RenderCommand>& cmds) const;
    void addLobbyOption(std::vector<RenderCommand>& cmds, const Button& btn,
                        const std::string& subtitle) const;
    void addQuickMatchOption(std::vector<RenderCommand>& cmds) const;
    void addCreateRoomOption(std::vector<RenderCommand>& cmds) const;
    void addJoinRoomOption(std::vector<RenderCommand>& cmds) const;
    void addQuickMatchPanel(std::vector<RenderCommand>& cmds) const;
    void addCreateRoomPanel(std::vector<RenderCommand>& cmds) const;
    void addJoinRoomPanel(std::vector<RenderCommand>& cmds) const;
    void addQuizPanel(std::vector<RenderCommand>& cmds) const;
    void addPlayerColumn(std::vector<RenderCommand>& cmds) const;
    void addResultPanel(std::vector<RenderCommand>& cmds) const;
    void addServerDropdown(std::vector<RenderCommand>& cmds) const;
    void addCategoryButton(std::vector<RenderCommand>& cmds) const;
    std::string renderCategoryPicker();   // ImGui popup; returns audio
    std::string renderJoinRoomPopup();
    void addLottieAnimation(std::vector<RenderCommand>& cmds, float x, float y, float w, float h) const;

    void addStyledButton(std::vector<RenderCommand>& cmds, const Button& btn) const;
    void addLabel(std::vector<RenderCommand>& cmds,
                  const std::string& text, float x, float y, float w, float h,
                  unsigned int color, int size, bool bold, char align = 'C') const;
};
