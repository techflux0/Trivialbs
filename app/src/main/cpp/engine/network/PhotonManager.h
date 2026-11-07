#pragma once

#include "LoadBalancing-cpp/inc/Client.h"
#include "LoadBalancing-cpp/inc/Listener.h"
#include <functional>
#include <string>
#include <vector>

namespace EG = ExitGames;

struct PhotonPlayerSnapshot {
    int playerNr = 0;
    std::string name;
    std::string avatarUrl;
};

struct PhotonQuizSnapshot {
    std::string questions;
    int questionIndex = -1;
    int phase = 0; // 0 waiting, 1 active, 2 result, 3 finished
    int correctAnswer = -1;
    int phaseStartedAt = 0;
    int quizSeed = 0;
};

namespace QuizEvent {
    static const nByte QUESTION = 1;
    static const nByte ANSWER   = 2;
    static const nByte RESULT   = 3;
    static const nByte RESET    = 4;
    static const nByte COUNTDOWN = 5;
}

class PhotonManager : public EG::LoadBalancing::Listener {
public:
    static PhotonManager& getInstance();

    void connect();
    void disconnect();
    void leaveRoom();
    void service();

    void createRoom(const std::string& roomCode);
    void joinRoom(const std::string& roomCode);
    void joinRandomOrCreate();
    void setLocalPlayerName(const std::string& name);
    void setLocalPlayerAvatarUrl(const std::string& avatarUrl);

    void sendQuizEvent(nByte eventCode, int data);
    bool publishQuizQuestions(const std::string& serializedQuestions);
    bool publishQuizSeed(int seed);
    bool publishQuizProgress(int questionIndex, int phase, int correctAnswer = -1);
    bool clearQuizState();
    PhotonQuizSnapshot getQuizSnapshot() const;
    int getServerTime() const;

    int         getState()       const;
    bool        isInRoom()       const;
    bool        isHost()         const;
    bool        isMasterPlayer(int playerNr) const;
    int         getPlayerCount() const;
    std::string getRoomCode()    const;
    std::vector<PhotonPlayerSnapshot> getPlayers() const;

    std::function<void(const std::string& region)>                    onConnected;
    std::function<void()>                                             onDisconnected;
    std::function<void(const std::string& roomCode, int playerNr)>   onRoomJoined;
    std::function<void(int playerNr, const std::string& name)>        onPlayerJoined;
    std::function<void(int playerNr, const std::string& name, const std::string& avatarUrl)> onPlayerUpdated;
    std::function<void(int playerNr)>                                 onPlayerLeft;
    std::function<void(int playerNr, nByte eventCode, int data)>      onQuizEvent;
    std::function<void()>                                             onRoomQuizStateChanged;
    std::function<void(int errorCode, const std::string& msg)>        onError;

private:
    PhotonManager();
    ~PhotonManager();
    PhotonManager(const PhotonManager&) = delete;
    PhotonManager& operator=(const PhotonManager&) = delete;

    EG::LoadBalancing::Client* mpClient;
    std::string mRoomCode;
    bool mIsHost;

    // ExitGames::LoadBalancing::Listener interface
    void debugReturn(int debugLevel, const EG::Common::JString& string) override;
    void connectionErrorReturn(int errorCode) override;
    void clientErrorReturn(int errorCode) override;
    void warningReturn(int warningCode) override;
    void serverErrorReturn(int errorCode) override;
    void joinRoomEventAction(int playerNr,
                             const EG::Common::JVector<int>& playernrs,
                             const EG::LoadBalancing::Player& player) override;
    void leaveRoomEventAction(int playerNr, bool isInactive) override;
    void customEventAction(int playerNr, nByte eventCode,
                           const EG::Common::Object& eventContent) override;
    void connectReturn(int errorCode,
                       const EG::Common::JString& errorString,
                       const EG::Common::JString& region,
                       const EG::Common::JString& cluster) override;
    void disconnectReturn() override;
    void createRoomReturn(int localPlayerNr,
                          const EG::Common::Hashtable& roomProperties,
                          const EG::Common::Hashtable& playerProperties,
                          int errorCode,
                          const EG::Common::JString& errorString) override;
    void joinRoomReturn(int localPlayerNr,
                        const EG::Common::Hashtable& roomProperties,
                        const EG::Common::Hashtable& playerProperties,
                        int errorCode,
                        const EG::Common::JString& errorString) override;
    void joinRandomOrCreateRoomReturn(int localPlayerNr,
                                      const EG::Common::Hashtable& roomProperties,
                                      const EG::Common::Hashtable& playerProperties,
                                      int errorCode,
                                      const EG::Common::JString& errorString) override;
    void leaveRoomReturn(int errorCode,
                         const EG::Common::JString& errorString) override;
    void onRoomPropertiesChange(const EG::Common::Hashtable& changes) override;
    void onPlayerPropertiesChange(int playerNr, const EG::Common::Hashtable& changes) override;
    void onMasterClientChanged(int id, int oldID) override;
};
