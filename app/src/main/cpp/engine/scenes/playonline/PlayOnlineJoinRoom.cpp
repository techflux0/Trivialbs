#include "PlayOnline.h"
#include "engine/ui/UIFonts.h"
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

namespace {
    void drawBoldText(ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
        dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
        dl->AddText(p, col, text);
        dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
    }
}

void PlayOnlineScene::addJoinRoomOption(std::vector<RenderCommand>& cmds) const {
    addLobbyOption(cmds, _joinRoomButton, "Enter a 6-digit room code");
}

void PlayOnlineScene::addJoinRoomPanel(std::vector<RenderCommand>& cmds) const {
    int dots = (int)(_loadingAnimTime * 2.f) % 4;

    addLabel(cmds, "Waiting for Players" + std::string(dots, '.'),
             0, _H * 0.155f, _W, _H * 0.06f,
             0xFFFFFFFF, (int)(_H * 0.045f), true, 'C');

    float slotW  = _W * 0.56f;
    float slotH  = _H * 0.125f;
    float slotX  = (_W - slotW) / 2.f;
    float slotGY = _H * 0.018f;
    float sY     = _H * 0.235f;

    RenderCommand panel;
    panel.type = RenderCommand::RECT;
    panel.x = slotX - _W * 0.02f; panel.y = sY - _H * 0.015f;
    panel.w = slotW + _W * 0.04f;
    panel.h = kMaxPlayers * slotH + (kMaxPlayers - 1) * slotGY + _H * 0.03f;
    panel.color = 0xFF783818; panel.cornerRadius = (int)(_H * 0.014f);
    panel.shadow = true;
    cmds.push_back(panel);

    for (int i = 0; i < kMaxPlayers; ++i) {
        const PlayerInfo* p = (i < (int)_players.size()) ? &_players[i] : nullptr;
        float y    = sY + i * (slotH + slotGY);
        bool local = p && p->playerNr == _localPlayerNr;

        RenderCommand bg;
        bg.type = RenderCommand::RECT;
        bg.x = slotX; bg.y = y; bg.w = slotW; bg.h = slotH;
        bg.color = p ? (local ? 0xFF8A4A1E : 0xFF703A20) : 0x55462414;
        bg.cornerRadius = (int)(slotH * 0.24f);
        cmds.push_back(bg);

        float av  = slotH * 0.70f;
        float avX = slotX + _W * 0.02f;
        float avY = y + (slotH - av) / 2.f;
        RenderCommand avBg;
        avBg.type = RenderCommand::RECT;
        avBg.x = avX; avBg.y = avY; avBg.w = av; avBg.h = av;
        avBg.color = p ? 0xFFF4C468 : 0x33FFFFFF; avBg.cornerRadius = (int)(av * 0.5f);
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
                     0xFF462414, (int)(lb * 0.55f), true, 'C');

            float infoX = avX + av + _W * 0.02f;
            float infoW = slotW - av - _W * 0.06f;
            addLabel(cmds, p->name, infoX, y + slotH * 0.14f, infoW, slotH * 0.40f,
                     local ? 0xFFFFD700 : 0xFFFFFFFF, (int)(_H * 0.030f), true, 'L');
            addLabel(cmds, local ? "You" : "Ready", infoX, y + slotH * 0.56f, infoW, slotH * 0.30f,
                     0xFF2ECC71, (int)(_H * 0.024f), true, 'L');
        } else {
            addLabel(cmds, "Searching" + std::string(dots, '.'),
                     avX + av + _W * 0.02f, y, slotW * 0.6f, slotH,
                     0xCCFFE8D0, (int)(_H * 0.026f), true, 'L');
        }
    }

    std::string hint = _isHost ? "Press START QUIZ when ready."
                               : "Waiting for host to start the quiz...";
    float hintY = sY + kMaxPlayers * (slotH + slotGY) + _H * 0.012f;
    addLabel(cmds, hint, _W * 0.05f, std::min(hintY, _H * 0.855f), _W * 0.9f, _H * 0.048f,
             0xFFFFFFFF, (int)(_H * 0.026f), true, 'C');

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
    if (showLoading) {
        showLoading("Joining Room...", "Connecting to the room. Please wait.",
                    [this]() { exitToHome(); });
    }
}

std::string PlayOnlineScene::renderJoinRoomPopup() {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    bg->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 185));

    float dialogW = std::min(_W * 0.56f, _H * 1.05f);
    float dialogH = _H * 0.74f;
    constexpr float rounding = 10.f;
    ImGui::SetNextWindowPos(ImVec2((_W - dialogW) * 0.5f, (_H - dialogH) * 0.5f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(dialogW, dialogH), ImGuiCond_Always);

    ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(163, 81, 37, 255));
    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(120, 56, 24, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, rounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 3.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.f);

    std::string audio;
    ImGui::Begin("##join_room_popup", nullptr, flags);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win = ImGui::GetWindowPos();

    dl->AddRect(ImVec2(win.x + 4.f, win.y + 4.f),
                ImVec2(win.x + dialogW - 4.f, win.y + dialogH - 4.f),
                IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

    const float insetL = dialogW * 0.04f;
    const float insetR = dialogW * 0.96f;
    const float insetT = dialogH * 0.14f;
    const float insetB = dialogH * 0.83f;
    dl->AddRectFilled(ImVec2(win.x + insetL, win.y + insetT),
                      ImVec2(win.x + insetR, win.y + insetB),
                      IM_COL32(112, 58, 32, 255), 4.f);
    dl->AddRect(ImVec2(win.x + insetL, win.y + insetT),
                ImVec2(win.x + insetR, win.y + insetB),
                IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);

    ImGui::PushFont(UIFonts::subtitle());   // constant size, no per-window scaling
    {
        const char* title = "Join Room";
        ImVec2 ts = ImGui::CalcTextSize(title);
        drawBoldText(dl, ImVec2(win.x + (dialogW - ts.x) * 0.5f,
                                win.y + (insetT - ts.y) * 0.5f),
                     title, IM_COL32(255, 255, 255, 255));
    }

    float slotW = dialogW * 0.095f;
    float slotH = dialogH * 0.105f;
    float slotGap = dialogW * 0.018f;
    float startX = (dialogW - slotW * 6.f - slotGap * 5.f) * 0.5f;
    float slotY = dialogH * 0.17f;
    for (int i = 0; i < 6; ++i) {
        float x = startX + i * (slotW + slotGap);
        dl->AddRectFilled(ImVec2(win.x + x, win.y + slotY),
                          ImVec2(win.x + x + slotW, win.y + slotY + slotH),
                          IM_COL32(86, 42, 22, 255), 8.f);
        dl->AddRect(ImVec2(win.x + x, win.y + slotY),
                    ImVec2(win.x + x + slotW, win.y + slotY + slotH),
                    IM_COL32(244, 196, 104, 200), 8.f, 0, 1.5f);
        if (i < (int)_joinInput.size()) {
            char ch[2] = {_joinInput[(size_t)i], 0};
            ImVec2 sz = ImGui::CalcTextSize(ch);
            drawBoldText(dl, ImVec2(win.x + x + (slotW - sz.x) * 0.5f,
                                    win.y + slotY + (slotH - sz.y) * 0.5f),
                         ch, IM_COL32(255, 255, 255, 255));
        }
    }
    ImGui::PopFont();

    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(94, 46, 24, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(122, 62, 32, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(70, 34, 18, 255));
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
    ImGui::PushFont(UIFonts::heading());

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
    ImGui::PopStyleColor(4);

    float btnW = dialogW * 0.30f;
    float btnH = dialogH * 0.10f;
    float gap = dialogW * 0.08f;
    ImGui::SetCursorPos(ImVec2((dialogW - btnW * 2.f - gap) * 0.5f, dialogH * 0.86f));

    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(52, 152, 219, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(72, 172, 239, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(32, 132, 199, 255));
    if (ImGui::Button("CANCEL", ImVec2(btnW, btnH))) {
        _showJoinDialog = false;
        _joinInput.clear();
        audio = AssetManager::getAudioPath("audios/click.mp3");
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine(0.f, gap);
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(39, 174, 96, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(59, 194, 116, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(29, 154, 76, 255));
    if (ImGui::Button("JOIN", ImVec2(btnW, btnH))) {
        if (_joinInput.size() == 6) {
            PhotonManager::getInstance().joinRoom(_joinInput);
            _statusMsg = "Joining room...";
            _showJoinDialog = false;
            _joinInput.clear();
            if (showLoading) {
                showLoading("Joining Room...", "Connecting to the room. Please wait.",
                            [this]() { exitToHome(); });
            }
        } else {
            showErrorNotice("Room Code Required", "Enter all 6 characters of the room code.");
        }
        audio = AssetManager::getAudioPath("audios/click.mp3");
    }
    ImGui::PopStyleColor(4);
    ImGui::PopFont();

    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
    return audio;
}

void PlayOnlineScene::codePanel(const std::string &code) {

}
