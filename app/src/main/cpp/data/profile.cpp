#include "data/profile.h"
#include <android/log.h>
#include <algorithm>
#include <cstdio>

#define LOG_TAG "ProfileManager"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

static std::string normalizePhotoUrl(std::string url) {
    size_t pos = 0;
    while ((pos = url.find("u003d", pos)) != std::string::npos) {
        url.replace(pos, 5, "=");
        pos += 1;
    }
    pos = 0;
    while ((pos = url.find("u0026", pos)) != std::string::npos) {
        url.replace(pos, 5, "&");
        pos += 1;
    }
    return url;
}

void ProfileManager::updateFromJson(const std::string& json) {
    std::lock_guard<std::mutex> lock(_mutex);

    if (json.find("signedOut") != std::string::npos) {
        _isLoggedIn = false;
        _playerName = "GUEST";
        _photoUrl = "";
        _uid = "";
        LOGD("User signed out");
        return;
    }

    auto parseString = [&json](const char* key) -> std::string {
        std::string search = std::string("\"") + key + "\":";
        size_t pos = json.find(search);
        if (pos == std::string::npos) return "";
        pos += search.length();
        while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
        if (pos >= json.length()) return "";
        if (json.compare(pos, 4, "null") == 0) return "";
        if (json[pos] != '"') return "";
        pos++;

        std::string out;
        while (pos < json.length()) {
            char c = json[pos++];
            if (c == '"') break;
            if (c == '\\' && pos < json.length()) {
                char e = json[pos++];
                if (e == '"' || e == '\\' || e == '/') out += e;
                else if (e == 'n') out += '\n';
                else if (e == 'r') out += '\r';
                else if (e == 't') out += '\t';
                else if (e == 'u' && pos + 4 <= json.length()) {
                    char hex[5] = {json[pos], json[pos+1], json[pos+2], json[pos+3], 0};
                    pos += 4;
                    unsigned int code = 0;
                    if (sscanf(hex, "%x", &code) == 1 && code <= 0x7F)
                        out += static_cast<char>(code);
                } else out += e;
            } else {
                out += c;
            }
        }
        return out;
    };

    auto parseInt = [&json](const char* key) -> int {
        std::string search = std::string("\"") + key + "\":";
        size_t pos = json.find(search);
        if (pos == std::string::npos) return -1;
        pos += search.length();
        while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
        std::string num;
        while (pos < json.length() && (isdigit(json[pos]) || json[pos] == '-')) {
            num += json[pos++];
        }
        return num.empty() ? -1 : std::stoi(num);
    };

    std::string uid = parseString("uid");
    if (!uid.empty()) {
        _uid = uid;
        _isLoggedIn = true;
    }

    std::string name = parseString("username");
    if (name.empty()) name = parseString("displayName");
    if (!name.empty()) _playerName = name;

    std::string photoUrl = parseString("photoUrl");
    if (photoUrl.empty()) photoUrl = parseString("avatarUrl");
    if (!photoUrl.empty()) _photoUrl = normalizePhotoUrl(photoUrl);

    int level = parseInt("level");
    if (level > 0) _level = level;

    int exp = parseInt("xp");
    if (exp >= 0) _exp = exp;

    int maxExp = parseInt("xpToNextLevel");
    if (maxExp > 0) _maxExp = maxExp;

    int coins = parseInt("coins");
    if (coins >= 0) _coins = coins;

    int gems = parseInt("gems");
    if (gems >= 0) _gems = gems;

    int totalGames = parseInt("totalGames");
    if (totalGames >= 0) _totalGames = totalGames;

    int wins = parseInt("wins");
    if (wins >= 0) _totalWins = wins;

    int streak = parseInt("bestStreak");
    if (streak >= 0) _bestStreak = streak;

    int currentStreak = parseInt("currentStreak");
    if (currentStreak >= 0) _currentStreak = currentStreak;

    int rank = parseInt("globalRank");
    if (rank >= 0) _globalRank = rank;

    LOGD("Profile updated: name=%s photoPresent=%d level=%d coins=%d gems=%d loggedIn=%d",
         _playerName.c_str(), _photoUrl.empty() ? 0 : 1, _level, _coins, _gems, _isLoggedIn ? 1 : 0);
}

void ProfileManager::setLoggedIn(bool loggedIn, const std::string& name, const std::string& uid) {
    std::lock_guard<std::mutex> lock(_mutex);
    _isLoggedIn = loggedIn;
    if (loggedIn) {
        if (!name.empty()) _playerName = name;
        if (!uid.empty()) _uid = uid;
    } else {
        _playerName = "GUEST";
        _photoUrl = "";
        _uid = "";
    }
}

void ProfileManager::updateProgress(int level, int xp, int xpToNext, int totalGames,
                                   int wins, int bestStreak) {
    std::lock_guard<std::mutex> lock(_mutex);
    _level = std::max(1, level);
    _exp = std::max(0, xp);
    _maxExp = std::max(100, xpToNext);
    _totalGames = std::max(0, totalGames);
    _totalWins = std::max(0, wins);
    _bestStreak = std::max(0, bestStreak);
}

void ProfileManager::addCoins(int amount) {
    std::lock_guard<std::mutex> lock(_mutex);
    _coins += amount;
    if (_coins < 0) _coins = 0;   // clamp – never go negative
}

void ProfileManager::addGems(int amount) {
    std::lock_guard<std::mutex> lock(_mutex);
    _gems += amount;
    if (_gems < 0) _gems = 0;
}

void ProfileManager::addExp(int amount) {
    std::lock_guard<std::mutex> lock(_mutex);
    _exp += amount;
    checkLevelUp();
}

void ProfileManager::updateStats(bool isWin) {
    std::lock_guard<std::mutex> lock(_mutex);
    _totalGames++;
    if (isWin) {
        _totalWins++;
        _currentStreak++;
        if (_currentStreak > _bestStreak) _bestStreak = _currentStreak;
    } else {
        _currentStreak = 0;
    }
}

void ProfileManager::checkLevelUp() {
    while (_exp >= _maxExp) {
        _exp -= _maxExp;
        _level++;
        _maxExp = static_cast<int>(_maxExp * 1.2f);
        LOGD("Level up! Now level %d", _level);
    }
}
