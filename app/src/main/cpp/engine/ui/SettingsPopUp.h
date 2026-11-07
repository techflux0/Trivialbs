#pragma once

#include "engine/core/Types.h"
#include "engine/imgui/imgui.h"
#include <functional>
#include <string>

class SettingsPopup {
public:
    bool isVisible = false;

    std::function<void()> onClose;
    std::function<void()> onCredits;

    // Callbacks so Kotlin SettingsManager can be notified immediately
    std::function<void(bool)> onMusicChanged;
    std::function<void(bool)> onSoundChanged;
    std::function<void(bool)> onNotificationsChanged;
    std::function<void(bool)> onVibrationChanged;
    std::function<void(bool)> onShowHintsChanged;

    void init(float screenW, float screenH);
    void setAppInfo(const std::string& gameName, const std::string& versionName);
    void show();
    void hide();
    void update(float dt);

    // Returns audio path or action token (same convention as Shop/Profile)
    std::string renderImGui();

    // Accessors
    bool getSound()         const { return _sound;         }
    bool getMusic()         const { return _music;         }
    bool getVibration()     const { return _vibration;     }
    bool getNotifications() const { return _notifications; }
    bool getShowHints()     const { return _showHints;     }

    // Setters - called by JNI when Kotlin pushes persisted values at startup
    void setSound(bool v)         { _sound         = v; }
    void setMusic(bool v)         { _music         = v; }
    void setVibration(bool v)     { _vibration     = v; }
    void setNotifications(bool v) { _notifications = v; }
    void setShowHints(bool v)     { _showHints     = v; }

private:
    float _W            = 0.f;
    float _H            = 0.f;
    float _animProgress = 0.f;
    float _bgAlpha      = 0.f;
    float _currentScale = 0.9f;
    bool  _isClosing    = false;
    float _scrollY      = 0.f;
    std::string _gameName = "Trivia Pro";
    std::string _versionName = "";

    bool _sound         = true;
    bool _music         = true;
    bool _vibration     = true;
    bool _notifications = true;
    bool _showHints     = true;

    ImFont* _titleFont = nullptr;
    ImFont* _rowFont   = nullptr;
    ImFont* _btnFont   = nullptr;

    bool        _texturesLoaded = false;
    ImTextureID _closeTex       = (ImTextureID)0;
    ImTextureID _soundTex       = (ImTextureID)0;
    ImTextureID _musicTex       = (ImTextureID)0;
    ImTextureID _hapticTex      = (ImTextureID)0;
    ImTextureID _bellTex        = (ImTextureID)0;
    ImTextureID _playGamesTex   = (ImTextureID)0;

    void ensureTextures();
    bool renderToggleRow(ImDrawList* dl,
                         float rowX, float rowY, float rowW, float rowH,
                         const char* label, bool& value, ImTextureID icon);
};
