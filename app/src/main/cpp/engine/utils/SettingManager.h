#pragma once
// PHASE 2 – Native settings singleton.
// Kotlin SettingsManager.kt owns persistence (SharedPreferences).
// This class holds the live in-process copy that C++ code reads.
#include <string>
#include <mutex>

class SettingsManager {
public:
    static SettingsManager& getInstance() {
        static SettingsManager inst;
        return inst;
    }

    // Called by JNI Settings.cpp when Kotlin pushes a change
    void setMusic(bool v)         { std::lock_guard<std::mutex> g(_m); _music         = v; }
    void setSound(bool v)         { std::lock_guard<std::mutex> g(_m); _sound         = v; }
    void setNotifications(bool v) { std::lock_guard<std::mutex> g(_m); _notifications = v; }
    void setVibration(bool v)     { std::lock_guard<std::mutex> g(_m); _vibration     = v; }
    void setShowHints(bool v)     { std::lock_guard<std::mutex> g(_m); _showHints     = v; }
    void setLanguage(const std::string& l) { std::lock_guard<std::mutex> g(_m); _language = l; }
    void setGraphics(int q)       { std::lock_guard<std::mutex> g(_m); _graphics      = q; }

    bool        isMusic()         const { std::lock_guard<std::mutex> g(_m); return _music;         }
    bool        isSound()         const { std::lock_guard<std::mutex> g(_m); return _sound;         }
    bool        isNotifications() const { std::lock_guard<std::mutex> g(_m); return _notifications; }
    bool        isVibration()     const { std::lock_guard<std::mutex> g(_m); return _vibration;     }
    bool        isShowHints()     const { std::lock_guard<std::mutex> g(_m); return _showHints;     }
    std::string getLanguage()     const { std::lock_guard<std::mutex> g(_m); return _language;      }
    int         getGraphics()     const { std::lock_guard<std::mutex> g(_m); return _graphics;      }

private:
    SettingsManager() = default;
    SettingsManager(const SettingsManager&) = delete;
    SettingsManager& operator=(const SettingsManager&) = delete;

    mutable std::mutex _m;
    bool        _music         = true;
    bool        _sound         = true;
    bool        _notifications = true;
    bool        _vibration     = true;
    bool        _showHints     = true;
    std::string _language      = "en";
    int         _graphics      = 1;    // 0=low 1=medium 2=high
};

// ── C++ → Kotlin persistence (implemented in jni/Settings.cpp) ───────────
// Call these from SettingsPopup callbacks to persist a user toggle change.
void Settings_saveMusic        (bool v);
void Settings_saveSound        (bool v);
void Settings_saveNotifications(bool v);
void Settings_saveVibration    (bool v);
void Settings_saveShowHints    (bool v);
