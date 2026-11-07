#include "PhotonManager.h"
#include "Common-cpp/inc/ValueObject.h"
#include "Common-cpp/inc/Containers/Hashtable.h"
#include "LoadBalancing-cpp/inc/Enums/PeerStates.h"
#include "LoadBalancing-cpp/inc/Player.h"
#include "data/profile.h"
#include <android/log.h>
#include <string>

#define LOG_TAG "PhotonManager"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static const char* const PHOTON_APP_ID      = "9c4de93c-0c2f-4657-9845-070b7c5a86c6";
static const char* const PHOTON_APP_VERSION = "1.0";

namespace EG = ExitGames;


PhotonManager& PhotonManager::getInstance() {
    static PhotonManager instance;
    return instance;
}

PhotonManager::PhotonManager()
        : mpClient(nullptr), mIsHost(false) {
    EG::LoadBalancing::ClientConstructOptions opts;
    mpClient = new EG::LoadBalancing::Client(
            *this,
            EG::Common::JString(PHOTON_APP_ID),
            EG::Common::JString(PHOTON_APP_VERSION),
            opts
    );
    LOGD("PhotonManager created");
}

PhotonManager::~PhotonManager() {
    delete mpClient;
    mpClient = nullptr;
}


void PhotonManager::connect() {
    if (!mpClient) return;
    LOGD("Connecting to Photon Cloud...");
    mpClient->connect();
}

void PhotonManager::disconnect() {
    if (!mpClient) return;
    mpClient->disconnect();
}

void PhotonManager::leaveRoom() {
    if (!mpClient || !mpClient->getIsInGameRoom()) return;
    LOGD("Leaving Photon room: %s", mRoomCode.c_str());
    mpClient->opLeaveRoom(false);
}

void PhotonManager::service() {
    if (!mpClient) return;
    mpClient->service();
}

void PhotonManager::createRoom(const std::string& roomCode) {
    if (!mpClient) return;
    mRoomCode = roomCode;
    mIsHost   = true;

    EG::LoadBalancing::RoomOptions opts;
    opts.setMaxPlayers(4);
    opts.setIsVisible(true);
    opts.setIsOpen(true);

    EG::Common::JString jCode(roomCode.c_str());
    LOGD("Creating room: %s", roomCode.c_str());
    mpClient->opCreateRoom(jCode, opts);
}

void PhotonManager::joinRoom(const std::string& roomCode) {
    if (!mpClient) return;
    mRoomCode = roomCode;
    mIsHost   = false;
    EG::Common::JString jCode(roomCode.c_str());
    LOGD("Joining room: %s", roomCode.c_str());
    mpClient->opJoinRoom(jCode);
}

void PhotonManager::joinRandomOrCreate() {
    if (!mpClient) return;
    mIsHost = true;
    EG::LoadBalancing::RoomOptions opts;
    opts.setMaxPlayers(4);
    LOGD("Join random or create room");
    mpClient->opJoinRandomOrCreateRoom(EG::Common::JString(), opts);
}

void PhotonManager::setLocalPlayerName(const std::string& name) {
    if (!mpClient || name.empty()) return;
    mpClient->getLocalPlayer().setName(EG::Common::JString(name.c_str()));
}

void PhotonManager::setLocalPlayerAvatarUrl(const std::string& avatarUrl) {
    if (!mpClient) return;
    EG::Common::Hashtable props;
    props.put(EG::Common::JString(L"avatarUrl"), EG::Common::JString(avatarUrl.c_str()));
    mpClient->getLocalPlayer().mergeCustomProperties(props);
}

void PhotonManager::sendQuizEvent(nByte eventCode, int data) {
    if (!mpClient || !mpClient->getIsInGameRoom()) return;
    mpClient->opRaiseEvent(true, data, eventCode);
}

bool PhotonManager::publishQuizQuestions(const std::string& serializedQuestions) {
    if (!mpClient || !mpClient->getIsInGameRoom() || !isHost() || serializedQuestions.empty())
        return false;
    EG::Common::Hashtable changes;
    changes.put(EG::Common::JString(L"quizData"),
                EG::Common::JString(serializedQuestions.c_str()));
    EG::Common::Hashtable expected;
    expected.put(EG::Common::JString(L"quizData"), EG::Common::JString(L""));
    return mpClient->getCurrentlyJoinedRoom().mergeCustomProperties(changes, expected);
}

bool PhotonManager::publishQuizSeed(int seed) {
    if (!mpClient || !mpClient->getIsInGameRoom() || !isHost()) return false;
    EG::Common::Hashtable changes;
    changes.put(EG::Common::JString(L"quizSeed"), seed);
    return mpClient->getCurrentlyJoinedRoom().mergeCustomProperties(changes);
}

bool PhotonManager::publishQuizProgress(int questionIndex, int phase, int correctAnswer) {
    if (!mpClient || !mpClient->getIsInGameRoom() || !isHost()) return false;
    EG::Common::Hashtable changes;
    changes.put(EG::Common::JString(L"quizIndex"), questionIndex);
    changes.put(EG::Common::JString(L"quizPhase"), phase);
    changes.put(EG::Common::JString(L"quizCorrect"), correctAnswer);
    changes.put(EG::Common::JString(L"quizPhaseAt"), mpClient->getServerTime());
    return mpClient->getCurrentlyJoinedRoom().mergeCustomProperties(changes);
}

bool PhotonManager::clearQuizState() {
    if (!mpClient || !mpClient->getIsInGameRoom() || !isHost()) return false;
    EG::Common::Hashtable changes;
    changes.put(EG::Common::JString(L"quizData"), EG::Common::JString(L""));
    changes.put(EG::Common::JString(L"quizIndex"), -1);
    changes.put(EG::Common::JString(L"quizPhase"), 0);
    changes.put(EG::Common::JString(L"quizCorrect"), -1);
    changes.put(EG::Common::JString(L"quizPhaseAt"), 0);
    changes.put(EG::Common::JString(L"quizSeed"), 0);
    return mpClient->getCurrentlyJoinedRoom().mergeCustomProperties(changes);
}

PhotonQuizSnapshot PhotonManager::getQuizSnapshot() const {
    PhotonQuizSnapshot snapshot;
    if (!mpClient || !mpClient->getIsInGameRoom()) return snapshot;
    const auto& props = mpClient->getCurrentlyJoinedRoom().getCustomProperties();
    const auto* data = props.getValue(EG::Common::JString(L"quizData"));
    if (data) {
        EG::Common::ANSIString value(
                EG::Common::ValueObject<EG::Common::JString>(data).getDataCopy());
        if (value.cstr()) snapshot.questions = value.cstr();
    }
    const auto* index = props.getValue(EG::Common::JString(L"quizIndex"));
    if (index) snapshot.questionIndex =
            EG::Common::ValueObject<int>(index).getDataCopy();
    const auto* phase = props.getValue(EG::Common::JString(L"quizPhase"));
    if (phase) snapshot.phase = EG::Common::ValueObject<int>(phase).getDataCopy();
    const auto* correct = props.getValue(EG::Common::JString(L"quizCorrect"));
    if (correct) snapshot.correctAnswer =
            EG::Common::ValueObject<int>(correct).getDataCopy();
    const auto* phaseAt = props.getValue(EG::Common::JString(L"quizPhaseAt"));
    if (phaseAt) snapshot.phaseStartedAt =
            EG::Common::ValueObject<int>(phaseAt).getDataCopy();
    const auto* seed = props.getValue(EG::Common::JString(L"quizSeed"));
    if (seed) snapshot.quizSeed = EG::Common::ValueObject<int>(seed).getDataCopy();
    return snapshot;
}

int PhotonManager::getServerTime() const {
    return mpClient ? mpClient->getServerTime() : 0;
}

int PhotonManager::getState() const {
    if (!mpClient) return EG::LoadBalancing::PeerStates::Disconnected;
    return mpClient->getState();
}

bool PhotonManager::isInRoom() const {
    if (!mpClient) return false;
    return mpClient->getIsInGameRoom();
}

bool PhotonManager::isHost() const {
    return mpClient && mpClient->getIsInGameRoom() &&
           mpClient->getCurrentlyJoinedRoom().getMasterClientID() ==
                   mpClient->getLocalPlayer().getNumber();
}

int PhotonManager::getPlayerCount() const {
    if (!mpClient || !mpClient->getIsInGameRoom()) return 0;
    return mpClient->getCurrentlyJoinedRoom().getPlayerCount();
}

std::string PhotonManager::getRoomCode() const {
    return mRoomCode;
}

std::vector<PhotonPlayerSnapshot> PhotonManager::getPlayers() const {
    std::vector<PhotonPlayerSnapshot> players;
    if (!mpClient || !mpClient->getIsInGameRoom()) return players;

    const auto& roomPlayers = mpClient->getCurrentlyJoinedRoom().getPlayers();
    players.reserve(roomPlayers.getSize());
    for (unsigned int i = 0; i < roomPlayers.getSize(); ++i) {
        const auto* player = roomPlayers[i];
        if (!player) continue;
        EG::Common::ANSIString ansiName(player->getName());
        PhotonPlayerSnapshot snap;
        snap.playerNr = player->getNumber();
        snap.name = ansiName.cstr() ? std::string(ansiName.cstr()) : "";
        const auto& props = player->getCustomProperties();
        const EG::Common::Object* avatarObj = props.getValue(EG::Common::JString(L"avatarUrl"));
        if (avatarObj) {
            EG::Common::ANSIString avatar(EG::Common::ValueObject<EG::Common::JString>(avatarObj).getDataCopy());
            snap.avatarUrl = avatar.cstr() ? std::string(avatar.cstr()) : "";
        }
        players.push_back(snap);
    }
    return players;
}

// ── Listener callbacks ────────────────────────────────────────────────────

void PhotonManager::debugReturn(int debugLevel, const EG::Common::JString& string) {
    EG::Common::ANSIString ansi(string);
    LOGD("[Photon][%d] %s", debugLevel, ansi.cstr());
}

void PhotonManager::connectionErrorReturn(int errorCode) {
    LOGE("connectionErrorReturn: %d", errorCode);
    if (onError) onError(errorCode, "Connection error");
}

void PhotonManager::clientErrorReturn(int errorCode) {
    LOGE("clientErrorReturn: %d", errorCode);
    if (onError) onError(errorCode, "Client error");
}

void PhotonManager::warningReturn(int warningCode) {
    LOGD("warningReturn: %d", warningCode);
}

void PhotonManager::serverErrorReturn(int errorCode) {
    LOGE("serverErrorReturn: %d", errorCode);
    if (onError) onError(errorCode, "Server error");
}

void PhotonManager::connectReturn(int errorCode,
                                  const EG::Common::JString& errorString,
                                  const EG::Common::JString& region,
                                  const EG::Common::JString& cluster) {
    if (errorCode == 0) {
        EG::Common::ANSIString ansiRegion(region);
        LOGD("Connected to region: %s", ansiRegion.cstr());
        ProfileManager& profile = ProfileManager::getInstance();
        const std::string playerName = profile.isLoggedIn()
                ? profile.getPlayerName() : std::string("Guest");
        if (!playerName.empty()) setLocalPlayerName(playerName);
        setLocalPlayerAvatarUrl(profile.getPhotoUrl());
        if (onConnected) onConnected(std::string(ansiRegion.cstr()));
    } else {
        EG::Common::ANSIString ansiErr(errorString);
        LOGE("Connect failed: %s", ansiErr.cstr());
        if (onError) onError(errorCode, std::string(ansiErr.cstr()));
    }
}

void PhotonManager::disconnectReturn() {
    LOGD("Disconnected from Photon");
    mRoomCode.clear();
    mIsHost = false;
    if (onDisconnected) onDisconnected();
}

void PhotonManager::createRoomReturn(int localPlayerNr,
                                     const EG::Common::Hashtable&,
                                     const EG::Common::Hashtable&,
                                     int errorCode,
                                     const EG::Common::JString& errorString) {
    if (errorCode == 0) {
        EG::Common::ANSIString ansiCode(mpClient->getCurrentlyJoinedRoom().getName());
        mRoomCode = std::string(ansiCode.cstr());
        mIsHost   = true;
        LOGD("Room created: %s  playerNr=%d", mRoomCode.c_str(), localPlayerNr);
        if (onRoomJoined) onRoomJoined(mRoomCode, localPlayerNr);
    } else {
        EG::Common::ANSIString ansiErr(errorString);
        LOGE("createRoom failed: %s", ansiErr.cstr());
        if (onError) onError(errorCode, std::string(ansiErr.cstr()));
    }
}

void PhotonManager::joinRoomReturn(int localPlayerNr,
                                   const EG::Common::Hashtable&,
                                   const EG::Common::Hashtable&,
                                   int errorCode,
                                   const EG::Common::JString& errorString) {
    if (errorCode == 0) {
        EG::Common::ANSIString ansiCode(mpClient->getCurrentlyJoinedRoom().getName());
        mRoomCode = std::string(ansiCode.cstr());
        mIsHost   = (mpClient->getCurrentlyJoinedRoom().getMasterClientID()
                     == mpClient->getLocalPlayer().getNumber());
        LOGD("Joined room: %s  playerNr=%d  isHost=%d",
             mRoomCode.c_str(), localPlayerNr, mIsHost ? 1 : 0);
        if (onRoomJoined) onRoomJoined(mRoomCode, localPlayerNr);
    } else {
        EG::Common::ANSIString ansiErr(errorString);
        LOGE("joinRoom failed: %s", ansiErr.cstr());
        if (onError) onError(errorCode, std::string(ansiErr.cstr()));
    }
}

void PhotonManager::joinRandomOrCreateRoomReturn(int localPlayerNr,
                                                 const EG::Common::Hashtable&,
                                                 const EG::Common::Hashtable&,
                                                 int errorCode,
                                                 const EG::Common::JString& errorString) {
    if (errorCode == 0) {
        EG::Common::ANSIString ansiCode(mpClient->getCurrentlyJoinedRoom().getName());
        mRoomCode = std::string(ansiCode.cstr());
        mIsHost   = (mpClient->getCurrentlyJoinedRoom().getMasterClientID()
                     == mpClient->getLocalPlayer().getNumber());
        LOGD("Random room joined/created: %s  playerNr=%d  isHost=%d",
             mRoomCode.c_str(), localPlayerNr, mIsHost ? 1 : 0);
        if (onRoomJoined) onRoomJoined(mRoomCode, localPlayerNr);
    } else {
        EG::Common::ANSIString ansiErr(errorString);
        LOGE("joinRandomOrCreate failed: %s", ansiErr.cstr());
        if (onError) onError(errorCode, std::string(ansiErr.cstr()));
    }
}

void PhotonManager::joinRoomEventAction(int playerNr,
                                        const EG::Common::JVector<int>&,
                                        const EG::LoadBalancing::Player& player) {
    EG::Common::ANSIString ansiName(player.getName());
    std::string name = ansiName.cstr() ? std::string(ansiName.cstr()) : "";
    LOGD("Player %d joined room as %s", playerNr, name.c_str());
    if (onPlayerJoined) onPlayerJoined(playerNr, name);
}

void PhotonManager::leaveRoomEventAction(int playerNr, bool isInactive) {
    LOGD("Player %d left room (inactive=%d)", playerNr, isInactive ? 1 : 0);
    if (onPlayerLeft) onPlayerLeft(playerNr);
}

void PhotonManager::customEventAction(int playerNr, nByte eventCode,
                                      const EG::Common::Object& eventContent) {
    int data = EG::Common::ValueObject<int>(eventContent).getDataCopy();
    LOGD("Event from player %d  code=%d  data=%d", playerNr, (int)eventCode, data);
    if (onQuizEvent) onQuizEvent(playerNr, eventCode, data);
}

void PhotonManager::leaveRoomReturn(int errorCode, const EG::Common::JString&) {
    LOGD("leaveRoomReturn errorCode=%d", errorCode);
    mRoomCode.clear();
    mIsHost = false;
}

void PhotonManager::onPlayerPropertiesChange(
        int playerNr, const EG::Common::Hashtable&) {
    for (const auto& player : getPlayers()) {
        if (player.playerNr == playerNr) {
            LOGD("Photon player identity updated: playerNr=%d name=%s",
                 playerNr, player.name.c_str());
            if (onPlayerUpdated) onPlayerUpdated(playerNr, player.name, player.avatarUrl);
            return;
        }
    }
}

bool PhotonManager::isMasterPlayer(int playerNr) const {
    return mpClient && mpClient->getIsInGameRoom() && playerNr > 0 &&
           mpClient->getCurrentlyJoinedRoom().getMasterClientID() == playerNr;
}

void PhotonManager::onRoomPropertiesChange(const EG::Common::Hashtable&) {
    if (onRoomQuizStateChanged) onRoomQuizStateChanged();
}

void PhotonManager::onMasterClientChanged(int id, int oldID) {
    mIsHost = mpClient && id == mpClient->getLocalPlayer().getNumber();
    LOGD("Master client changed: %d -> %d (local master=%d)",
         oldID, id, mIsHost ? 1 : 0);
    if (onRoomQuizStateChanged) onRoomQuizStateChanged();
}
