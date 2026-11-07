#pragma once
#include <string>
#include <mutex>

class ProfileManager {
public:
    static ProfileManager& getInstance() {
        static ProfileManager instance;
        return instance;
    }

    void updateFromJson(const std::string& json);
    void updateProgress(int level, int xp, int xpToNext, int totalGames,
                        int wins, int bestStreak);
    void setLoggedIn(bool loggedIn, const std::string& name = "", const std::string& uid = "");

    bool isLoggedIn() const { return _isLoggedIn; }
    std::string getPlayerName() const { return _playerName; }
    std::string getPhotoUrl() const { return _photoUrl; }
    std::string getUid() const { return _uid; }
    int getLevel() const { return _level; }
    int getExp() const { return _exp; }
    int getMaxExp() const { return _maxExp; }
    int getCoins() const { return _coins; }
    int getGems() const { return _gems; }
    int getTotalGames() const { return _totalGames; }
    int getTotalWins() const { return _totalWins; }
    int getBestStreak() const { return _bestStreak; }
    int getGlobalRank() const { return _globalRank; }

    void addCoins(int amount);
    void addGems(int amount);
    void addExp(int amount);
    void updateStats(bool isWin);

private:
    ProfileManager() = default;
    ProfileManager(const ProfileManager&) = delete;
    ProfileManager& operator=(const ProfileManager&) = delete;

    mutable std::mutex _mutex;

    bool _isLoggedIn = false;
    std::string _uid;
    std::string _playerName = "GUEST";
    std::string _photoUrl;
    int _level = 1;
    int _exp = 0;
    int _maxExp = 1000;
    int _coins = 500;
    int _gems = 10;
    int _totalGames = 0;
    int _totalWins = 0;
    int _bestStreak = 0;
    int _currentStreak = 0;
    int _globalRank = 0;

    void checkLevelUp();
};
