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

static std::string onlineGuestName(int playerNr) {
    return "Player " + std::to_string(std::max(1, std::abs(playerNr)));
}

void PlayOnlineScene::setupServers() {
    _servers.clear();
    _servers.push_back({"Default", "default"});
    _servers.push_back({"Europe", "eu"});
    _servers.push_back({"USA East", "us"});
    _servers.push_back({"USA West", "usw"});
    _servers.push_back({"Asia", "asia"});
    _servers.push_back({"Japan", "jp"});
    _servers.push_back({"Australia", "au"});
    _servers.push_back({"India", "in"});
    _servers.push_back({"South America", "sa"});
}


void PlayOnlineScene::setServerRegion(int regionIndex) {
    if (regionIndex >= 0 && regionIndex < (int)_servers.size()) {
        _selectedServerIndex = regionIndex;
        _showServerDropdown = false;
        _serverButton.label = _servers[regionIndex].name;

        PhotonManager::getInstance().disconnect();
        _state = State::CONNECTING;
        _statusMsg = "Connecting to " + _servers[regionIndex].name + "...";
        PhotonManager::getInstance().connect();
        LOGD("Server changed to: %s", _servers[regionIndex].name.c_str());
    }
}


void PlayOnlineScene::exitToHome() {
    LOGD("Exiting to home screen");
    PhotonManager::getInstance().disconnect();
    if (onBack) onBack();
}


void PlayOnlineScene::returnToLobby() {
    PhotonManager::getInstance().leaveRoom();
    resetGame();
    _state = State::LOBBY;
    _roomCode.clear();
    _localPlayerNr = 0;
    _playerCount = 0;
    _players.clear();
    _isHost = false;
    _quickMatchMode = false;
    _botGame = false;
    _matchmakingTimer = 0.f;
    _gameStarting = false;
    _countdownTimer = 0.f;
    _showJoinDialog = false;
    _showServerDropdown = false;
    _statusMsg = "Choose Quick Match, Create Room, or Join Room";
    LOGD("Returned to Play Online menu");
}




void PlayOnlineScene::onPhotonConnected(const std::string& region) {
    _state = State::LOBBY;
    _statusMsg = "Connected to " + region;
    LOGD("Connected to region: %s", region.c_str());
}


void PlayOnlineScene::onPhotonDisconnected() {
    _state = State::CONNECTING;
    _statusMsg = "Disconnected. Reconnecting...";
    _roomCode.clear();
    _playerCount = 0;
    _players.clear();
    _gameStarting = false;
    _countdownTimer = 0.f;
    _quickMatchMode = false;
    _botGame = false;
    _answeredNrs.clear();
    PhotonManager::getInstance().connect();
}


void PlayOnlineScene::onPhotonRoomJoined(const std::string& code, int playerNr) {
    _state = State::WAITING_ROOM;
    _roomCode = code;
    _localPlayerNr = playerNr;
    _isHost = PhotonManager::getInstance().isHost();
    _playerCount = PhotonManager::getInstance().getPlayerCount();
    syncPlayersFromPhoton();
    addPlayer(playerNr);
    _gameStarting = false;
    _countdownTimer = 0.f;
    _statusMsg = _isHost ? "You are HOST" : "Joined room - waiting for host";
    syncQuizFromRoom();
    LOGD("Room joined: %s | playerNr=%d | isHost=%d", code.c_str(), playerNr, _isHost ? 1 : 0);
}


void PlayOnlineScene::onPhotonPlayerJoined(int playerNr, const std::string& name) {
    _playerCount = PhotonManager::getInstance().getPlayerCount();
    syncPlayersFromPhoton();
    std::string avatar;
    for (const auto& player : PhotonManager::getInstance().getPlayers()) {
        if (player.playerNr == playerNr) {
            avatar = player.avatarUrl;
            break;
        }
    }
    addPlayer(playerNr, name, avatar);
    _pendingAudio = AssetManager::getAudioPath("audios/joined.mp3");
    std::string displayName = name.empty() ? onlineGuestName(playerNr) : name;
    _statusMsg = displayName + " joined (" + std::to_string(_playerCount) + "/4)";
    if (!_quickMatchMode && _state == State::WAITING_ROOM && _isHost && _playerCount >= 2) {
        _gameStarting = true;
        _countdownTimer = 15.f;
        PhotonManager::getInstance().sendQuizEvent(QuizEvent::COUNTDOWN, 15);
    }
    LOGD("Player joined: %d | total=%d", playerNr, _playerCount);
}


void PlayOnlineScene::onPhotonPlayerLeft(int playerNr) {
    _playerCount = PhotonManager::getInstance().getPlayerCount();
    removePlayer(playerNr);
    _pendingAudio = AssetManager::getAudioPath("audios/joined.mp3");
    _statusMsg = onlineGuestName(playerNr) + " left (" + std::to_string(_playerCount) + "/4)";
    if (_state == State::WAITING_ROOM) {
        _gameStarting = false;
        _countdownTimer = 0.f;
    }
}


void PlayOnlineScene::onPhotonError(int code, const std::string& msg) {
    _statusMsg = "Error: " + msg;
    LOGE("Photon error %d: %s", code, msg.c_str());
}


void PlayOnlineScene::syncPlayersFromPhoton() {
    for (const auto& player : PhotonManager::getInstance().getPlayers()) {
        addPlayer(player.playerNr, player.name, player.avatarUrl);
    }
}


void PlayOnlineScene::addPlayer(int playerNr, const std::string& name, const std::string& avatarUrl) {
    if (playerNr <= 0) return;
    for (auto& p : _players) {
        if (p.playerNr == playerNr) {
            if (!name.empty()) p.name = name;
            if (!avatarUrl.empty()) p.avatarUrl = AvatarUtil::normalizePhotoUrl(avatarUrl);
            return;
        }
    }
    PlayerInfo p;
    p.playerNr = playerNr;
    if (playerNr == _localPlayerNr) {
        p.name = ProfileManager::getInstance().getPlayerName();
        if (p.name.empty() || p.name == "GUEST") p.name = onlineGuestName(playerNr);
        p.level = ProfileManager::getInstance().isLoggedIn() ? ProfileManager::getInstance().getLevel() : 1;
        p.avatarUrl = AvatarUtil::normalizePhotoUrl(ProfileManager::getInstance().getPhotoUrl());
    } else {
        p.name = name.empty() ? onlineGuestName(playerNr) : name;
        p.level = 1;
        p.avatarUrl = AvatarUtil::normalizePhotoUrl(avatarUrl);
    }
    _players.push_back(p);
    std::sort(_players.begin(), _players.end(),
              [](const PlayerInfo& a, const PlayerInfo& b) { return a.playerNr < b.playerNr; });
}


void PlayOnlineScene::removePlayer(int playerNr) {
    _players.erase(std::remove_if(_players.begin(), _players.end(),
                                  [playerNr](const PlayerInfo& p) { return p.playerNr == playerNr; }),
                   _players.end());
}






void PlayOnlineScene::addLoadingScreen(std::vector<RenderCommand>& cmds) const {
    float centerX = _W * 0.5f;
    float centerY = _H * 0.4f;
    float animSize = std::min(_W, _H) * 0.25f;

    auto lottieCmds = LottieLoader::getInstance().getRenderCommands(
            centerX - animSize * 0.5f,
            centerY - animSize * 0.5f,
            animSize,
            animSize
    );

    cmds.insert(cmds.end(), lottieCmds.begin(), lottieCmds.end());

    std::string loadingText = _loadingQuiz ? "Loading questions" : "Connecting";
    int dotCount = (int)(_loadingAnimTime * 2.f) % 4;
    loadingText += std::string(dotCount, '.');

    addLabel(cmds, loadingText, 0, centerY + animSize * 0.6f, _W, _H * 0.06f,
             0xFFFFFFFF, (int)(_H * 0.035f), true, 'C');
}






void PlayOnlineScene::addServerDropdown(std::vector<RenderCommand>& cmds) const {
    float dropX = _serverButton.bounds.x;
    float dropY = _serverButton.bounds.y + _serverButton.bounds.h + _H * 0.01f;
    float dropW = _serverButton.bounds.w;
    float itemH = _H * 0.055f;

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = dropX;
    bg.y = dropY;
    bg.w = dropW;
    bg.h = itemH * _servers.size();
    bg.color = 0xFF2C3E50;
    bg.cornerRadius = 8;
    bg.shadow = true;
    cmds.push_back(bg);

    for (int i = 0; i < (int)_servers.size(); i++) {
        unsigned int color = (i == _selectedServerIndex) ? 0xFFFFD700 : 0xFFFFFFFF;
        addLabel(cmds, _servers[i].name, dropX, dropY + i * itemH, dropW, itemH,
                 color, (int)(_H * 0.022f), (i == _selectedServerIndex), 'C');
    }
}

