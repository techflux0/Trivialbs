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

void PlayOnlineScene::addJoinRoomOption(std::vector<RenderCommand>& cmds) const {
    addLobbyOption(cmds, _joinRoomButton, "Enter a 6-digit room code");
}

void PlayOnlineScene::addJoinRoomPanel(std::vector<RenderCommand>& cmds) const {
    int dots = (int)(_loadingAnimTime * 2.f) % 4;

        // ── Create / Join Room: mirrors QuickPlay's matchmaking lobby exactly ────
        // (no room-code bar) plus the online-only host hint + START QUIZ button.
        addLabel(cmds, "WAITING FOR PLAYERS" + std::string(dots, '.'),
                 0, _H * 0.155f, _W, _H * 0.06f,
                 0xFFFFD700, (int)(_H * 0.045f), true, 'C');

        float slotW  = _W * 0.56f;
        float slotH  = _H * 0.125f;
        float slotX  = (_W - slotW) / 2.f;
        float slotGY = _H * 0.018f;
        float sY     = _H * 0.235f;

        for (int i = 0; i < kMaxPlayers; ++i) {
            const PlayerInfo* p = (i < (int)_players.size()) ? &_players[i] : nullptr;
            float y    = sY + i * (slotH + slotGY);
            bool local = p && p->playerNr == _localPlayerNr;

            RenderCommand bg;
            bg.type = RenderCommand::RECT;
            bg.x = slotX; bg.y = y; bg.w = slotW; bg.h = slotH;
            bg.color = p ? (local ? 0xFF2A2A4A : 0xFF1A1A3A) : 0x55202040;
            bg.cornerRadius = (int)(slotH * 0.24f); bg.shadow = p != nullptr;
            cmds.push_back(bg);

            float av  = slotH * 0.70f;
            float avX = slotX + _W * 0.02f;
            float avY = y + (slotH - av) / 2.f;
            RenderCommand avBg;
            avBg.type = RenderCommand::RECT;
            avBg.x = avX; avBg.y = avY; avBg.w = av; avBg.h = av;
            avBg.color = p ? 0xFF3498DB : 0x33FFFFFF; avBg.cornerRadius = (int)(av * 0.5f);
            cmds.push_back(avBg);

            if (p) {
                RenderCommand avatar;
                AvatarUtil::fillAvatarImage(avatar,
                    AvatarUtil::resolvePlayerSource(p->avatarUrl, local), avX, avY, av);
                cmds.push_back(avatar);

                float lb = av * 0.42f;
                float bx = avX + av - lb * 0.55f, by = avY + av - lb * 0.55f;
                RenderCommand badge;
                badge.type = RenderCommand::RECT;
                badge.x = bx; badge.y = by; badge.w = lb; badge.h = lb;
                badge.color = 0xFFFFD700; badge.cornerRadius = (int)(lb * 0.5f);
                cmds.push_back(badge);
                addLabel(cmds, std::to_string(p->level), bx, by, lb, lb,
                         0xFF0F0F2F, (int)(lb * 0.55f), true, 'C');

                float infoX = avX + av + _W * 0.02f;
                float infoW = slotW - av - _W * 0.06f;
                addLabel(cmds, p->name, infoX, y + slotH * 0.14f, infoW, slotH * 0.40f,
                         local ? 0xFFFFD700 : 0xFFFFFFFF, (int)(_H * 0.028f), true, 'L');
                addLabel(cmds, local ? "You" : "Ready", infoX, y + slotH * 0.56f, infoW, slotH * 0.30f,
                         0xFF27AE60, (int)(_H * 0.021f), false, 'L');
            } else {
                addLabel(cmds, "Searching" + std::string(dots, '.'),
                         avX + av + _W * 0.02f, y, slotW * 0.6f, slotH,
                         0x99FFFFFF, (int)(_H * 0.024f), false, 'L');
            }
        }

        std::string hint = _isHost ? "Press START QUIZ when ready."
                                   : "Waiting for host to start the quiz...";
        float hintY = sY + kMaxPlayers * (slotH + slotGY) + _H * 0.012f;
        addLabel(cmds, hint, _W * 0.05f, std::min(hintY, _H * 0.855f), _W * 0.9f, _H * 0.048f,
                 0xBBFFFFFF, (int)(_H * 0.024f), false, 'C');

        if (_isHost && _playerCount >= 1 && !_gameStarting) {
            addStyledButton(cmds, _startQuizButton);
        }
    
}



void PlayOnlineScene::onJoinInput(const std::string& text) {
    if (text.length() <= 6) {
        _joinInput = text;
    }
}



void PlayOnlineScene::onRoomCode(const std::string& code) {
    if (code.empty()) return;
    LOGD("User entered room code: %s", code.c_str());
    PhotonManager::getInstance().joinRoom(code);
    _statusMsg = "Joining room " + code + "...";
}

std::string PlayOnlineScene::renderJoinRoomPopup() {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    bg->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 185));

    float dialogW = std::min(_W * 0.56f, _H * 1.05f);
    float dialogH = _H * 0.74f;
    ImGui::SetNextWindowPos(ImVec2((_W - dialogW) * 0.5f, (_H - dialogH) * 0.5f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(dialogW, dialogH), ImGuiCond_Always);

    ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(22, 24, 44, 255));
    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(255, 215, 0, 220));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.f);

    std::string audio;
    ImGui::Begin("##join_room_popup", nullptr, flags);
    ImGui::Dummy(ImVec2(1.f, dialogH * 0.06f));

    ImVec2 titleSize = ImGui::CalcTextSize("JOIN ROOM");
    ImGui::SetCursorPosX((dialogW - titleSize.x) * 0.5f);
    ImGui::TextColored(ImVec4(1.f, 0.84f, 0.f, 1.f), "JOIN ROOM");

    ImGui::Dummy(ImVec2(1.f, dialogH * 0.04f));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win = ImGui::GetWindowPos();
    float slotW = dialogW * 0.095f;
    float slotH = dialogH * 0.105f;
    float slotGap = dialogW * 0.018f;
    float startX = (dialogW - slotW * 6.f - slotGap * 5.f) * 0.5f;
    float slotY = dialogH * 0.19f;
    for (int i = 0; i < 6; ++i) {
        float x = startX + i * (slotW + slotGap);
        dl->AddRectFilled(ImVec2(win.x + x, win.y + slotY),
                          ImVec2(win.x + x + slotW, win.y + slotY + slotH),
                          IM_COL32(42, 42, 74, 255), 8.f);
        dl->AddRect(ImVec2(win.x + x, win.y + slotY),
                    ImVec2(win.x + x + slotW, win.y + slotY + slotH),
                    IM_COL32(255, 215, 0, 180), 8.f, 0, 1.5f);
        if (i < (int)_joinInput.size()) {
            char ch[2] = {_joinInput[(size_t)i], 0};
            ImVec2 sz = ImGui::CalcTextSize(ch);
            dl->AddText(ImVec2(win.x + x + (slotW - sz.x) * 0.5f,
                               win.y + slotY + (slotH - sz.y) * 0.5f),
                        IM_COL32(255, 255, 255, 255), ch);
        }
    }

    const char* keys = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    float keyW = dialogW * 0.082f;
    float keyH = dialogH * 0.085f;
    float keyGap = dialogW * 0.012f;
    float gridW = keyW * 8.f + keyGap * 7.f;
    float gridX = (dialogW - gridW) * 0.5f;
    float gridY = dialogH * 0.31f;
    for (int i = 0; keys[i] != '\0'; ++i) {
        int row = i / 8;
        int col = i % 8;
        ImGui::SetCursorPos(ImVec2(gridX + col * (keyW + keyGap), gridY + row * (keyH + keyGap)));
        char label[2] = {keys[i], 0};
        if (ImGui::Button(label, ImVec2(keyW, keyH))) {
            if (_joinInput.size() < 6) _joinInput.push_back(keys[i]);
            audio = AssetManager::getAudioPath("audios/click.mp3");
        }
    }

    ImGui::SetCursorPos(ImVec2(gridX, dialogH * 0.735f));
    if (ImGui::Button("DEL", ImVec2(keyW * 2.f + keyGap, keyH))) {
        if (!_joinInput.empty()) _joinInput.pop_back();
        audio = AssetManager::getAudioPath("audios/click.mp3");
    }
    ImGui::SameLine(0.f, keyGap);
    if (ImGui::Button("CLEAR", ImVec2(keyW * 2.5f, keyH))) {
        _joinInput.clear();
        audio = AssetManager::getAudioPath("audios/click.mp3");
    }

    ImGui::SetCursorPos(ImVec2(0, dialogH * 0.84f));
    float btnW = dialogW * 0.30f;
    float btnH = dialogH * 0.10f;
    float gap = dialogW * 0.08f;
    ImGui::SetCursorPosX((dialogW - btnW * 2.f - gap) * 0.5f);

    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(52, 152, 219, 255));
    if (ImGui::Button("CANCEL", ImVec2(btnW, btnH))) {
        _showJoinDialog = false;
        _joinInput.clear();
        audio = AssetManager::getAudioPath("audios/click.mp3");
    }
    ImGui::PopStyleColor();

    ImGui::SameLine(0.f, gap);
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(39, 174, 96, 255));
    if (ImGui::Button("JOIN", ImVec2(btnW, btnH))) {
        if (_joinInput.size() == 6) {
            PhotonManager::getInstance().joinRoom(_joinInput);
            _statusMsg = "Joining room...";
            _showJoinDialog = false;
            _joinInput.clear();
        } else {
            _statusMsg = "Enter a 6 character room code";
        }
        audio = AssetManager::getAudioPath("audios/click.mp3");
    }
    ImGui::PopStyleColor();

    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    return audio;
}

void PlayOnlineScene::codePanel(const std::string &code) {

}
