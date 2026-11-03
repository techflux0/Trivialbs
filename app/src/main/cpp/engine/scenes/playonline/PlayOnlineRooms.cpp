#include "PlayOnline.h"
#include "engine/core/QuizManager.h"
#include "engine/network/SharedQuiz.h"
#include "jni/quiz.h"
#include "engine/input/InputManager.h"
#include "engine/utils/AssetManager.h"
#include "engine/utils/AvatarUtil.h"
#include "data/profile.h"
#include "engine/imgui/imgui.h"
#include "engine/imgui/misc/cpp/imgui_stdlib.h"
#include "jni/currency.h"
#include <cmath>
#include <algorithm>
#include <random>
#include <chrono>
#include <ctime>
#include <utility>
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

        _switchingRegion = true;
        PhotonManager::getInstance().disconnect();
        _state = State::CONNECTING;
        _statusMsg = "Connecting to " + _servers[regionIndex].name + "...";
        _errorNoticeActive = false;
        if (showLoading) {
            showLoading("Connecting...", "Connecting to " + _servers[regionIndex].name + ".",
                        [this]() { exitToHome(); });
        }
        PhotonManager::getInstance().connect();
        LOGD("Server changed to: %s", _servers[regionIndex].name.c_str());
    }
}


void PlayOnlineScene::exitToHome() {
    LOGD("Exiting to home screen");
    hide();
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
    if (!_isVisible) return;
    _switchingRegion = false;
    _state = State::LOBBY;
    _statusMsg = "Connected to " + region;
    _errorNoticeActive = false;
    _questionLoadingDialog = false;
    if (dismissDialog) dismissDialog();
    LOGD("Connected to region: %s", region.c_str());
}


void PlayOnlineScene::onPhotonDisconnected() {
    if (_switchingRegion) {
        _switchingRegion = false;
        return;
    }
    if (!_isVisible) return;
    _state = State::CONNECTING;
    _statusMsg = "Disconnected. Reconnecting...";
    _errorNoticeActive = false;
    _questionLoadingDialog = false;
    _loadingQuiz = false;
    _fetchingQuiz = false;
    _roomCode.clear();
    _playerCount = 0;
    _players.clear();
    _gameStarting = false;
    _countdownTimer = 0.f;
    _quickMatchMode = false;
    _botGame = false;
    _answeredNrs.clear();
    if (showLoading) {
        showLoading("Reconnecting...", "The connection was lost. Reconnecting to online play.",
                    [this]() { exitToHome(); });
    }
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
    if (!_quickMatchMode && !_questionLoadingDialog && dismissDialog) dismissDialog();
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
    LOGE("Photon error %d: %s", code, msg.c_str());

    std::string title = "Online Play Error";
    std::string message = msg.empty() ? "Something went wrong. Please try again." : msg;

    if (code == EG::LoadBalancing::ErrorCode::ApplicationLayer::GAME_DOES_NOT_EXIST) {
        title = "Room Doesn't Exist";
        message = "We couldn't find a room with that code. Check the code and try again.";
    } else if (code == EG::LoadBalancing::ErrorCode::ApplicationLayer::GAME_FULL) {
        title = "Room Is Full";
        message = "This room has no open player slots.";
    } else if (code == EG::LoadBalancing::ErrorCode::ApplicationLayer::GAME_CLOSED) {
        title = "Room Is Closed";
        message = "The host has closed this room. Try another room code.";
    } else if (code == EG::LoadBalancing::ErrorCode::ApplicationLayer::NO_MATCH_FOUND) {
        title = "No Match Found";
        message = "We couldn't find a match right now. Please try again.";
    }

    if (_state == State::CONNECTING) {
        showErrorNotice("Connection Failed",
                        "We couldn't connect to online play. Check your connection and try again.",
                        "Back to Home", [this]() { exitToHome(); });
        return;
    }

    if (_state == State::LOBBY)
        _statusMsg = "Choose Quick Match, Create Room, or Join Room";

    showErrorNotice(title, message);
}

void PlayOnlineScene::showErrorNotice(const std::string& title, const std::string& message,
                                      const std::string& buttonLabel,
                                      std::function<void()> afterDismiss) {
    _questionLoadingDialog = false;
    if (_errorNoticeActive) return;
    _errorNoticeActive = true;
    auto dismissed = [this, afterDismiss = std::move(afterDismiss)](bool) {
        _errorNoticeActive = false;
        if (afterDismiss) afterDismiss();
    };
    if (showNotice) {
        showNotice(title, message, buttonLabel, std::move(dismissed));
    } else if (showDialog) {
        showDialog(title, message, std::move(dismissed));
    } else {
        _errorNoticeActive = false;
    }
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
        if (p.name.empty() || p.name == "Player") p.name = onlineGuestName(playerNr);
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






void PlayOnlineScene::addServerDropdown(std::vector<RenderCommand>& cmds) const {
    float dropX = _serverButton.bounds.x;
    float dropY = _serverButton.bounds.y + _serverButton.bounds.h + _H * 0.01f;
    float dropW = _serverButton.bounds.w;
    float itemH = _H * 0.055f;
    float totalH = itemH * _servers.size();
    float edge = std::max(2.f, _H * 0.004f);
    int rad = (int)(_H * 0.012f);

    RenderCommand frame;
    frame.type = RenderCommand::RECT;
    frame.x = dropX - edge; frame.y = dropY - edge;
    frame.w = dropW + edge * 2.f; frame.h = totalH + edge * 2.f;
    frame.color = 0xFF783818;
    frame.cornerRadius = rad;
    frame.shadow = true; frame.shadowDy = 8; frame.shadowBlur = 16; frame.shadowColor = 0x88000000;
    cmds.push_back(frame);

    RenderCommand bg;
    bg.type = RenderCommand::RECT;
    bg.x = dropX; bg.y = dropY; bg.w = dropW; bg.h = totalH;
    bg.color = 0xFF703A20;
    bg.cornerRadius = std::max(0, rad - (int)edge);
    cmds.push_back(bg);

    for (int i = 0; i < (int)_servers.size(); i++) {
        bool selected = (i == _selectedServerIndex);
        if (selected) {
            RenderCommand hl;
            hl.type = RenderCommand::RECT;
            hl.x = dropX + edge; hl.y = dropY + i * itemH + edge * 0.5f;
            hl.w = dropW - edge * 2.f; hl.h = itemH - edge;
            hl.color = 0xFF8A4A1E;
            hl.cornerRadius = (int)(itemH * 0.25f);
            cmds.push_back(hl);
        }
        unsigned int color = selected ? 0xFFFFD700 : 0xFFFFFFFF;
        addLabel(cmds, _servers[i].name, dropX, dropY + i * itemH, dropW, itemH,
                 color, (int)(_H * 0.026f), true, 'C');
    }
}

