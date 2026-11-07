//
// Created by Flux on 10/06/2026.
//

#pragma once
#include <string>
#include <vector>
#include <mutex>

struct LeaderboardEntry1 {
    int         rank;
    std::string uid;
    std::string name;
    int         score;
    int         level;
    int         wins;
    int         losses;
    int         totalGames;
    std::string photoUrl;
};

class LeaderboardManager {
public:
    static LeaderboardManager& getInstance() {
        static LeaderboardManager inst;
        return inst;
    }

    // Called by JNI (Leaderboard.cpp)
    void clear() {
        std::lock_guard<std::mutex> g(_m);
        _entries.clear();
        _isLoaded = false;
        _lastError.clear();
    }

    void addEntry(int rank, const std::string& uid, const std::string& name,
                  int score, int level, int wins, int losses, int totalGames,
                  const std::string& photoUrl) {
        std::lock_guard<std::mutex> g(_m);
        _entries.push_back({rank, uid, name, score, level, wins, losses, totalGames, photoUrl});
    }

    void setLoaded(bool loaded) {
        std::lock_guard<std::mutex> g(_m);
        _isLoaded = loaded;
    }

    void setError(const std::string& err) {
        std::lock_guard<std::mutex> g(_m);
        _lastError = err;
        _isLoaded  = true;
    }

    std::vector<LeaderboardEntry1> getEntries() const {
        std::lock_guard<std::mutex> g(_m);
        return _entries;
    }

    bool        isLoaded()   const { std::lock_guard<std::mutex> g(_m); return _isLoaded;   }
    std::string getError()   const { std::lock_guard<std::mutex> g(_m); return _lastError;  }
    bool        hasEntries() const { std::lock_guard<std::mutex> g(_m); return !_entries.empty(); }

private:
    LeaderboardManager() = default;
    LeaderboardManager(const LeaderboardManager&) = delete;
    LeaderboardManager& operator=(const LeaderboardManager&) = delete;

    mutable std::mutex             _m;
    std::vector<LeaderboardEntry1>  _entries;
    bool                           _isLoaded  = false;
    std::string                    _lastError;
};

