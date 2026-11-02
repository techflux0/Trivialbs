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

void PlayOnlineScene::addQuickMatchOption(std::vector<RenderCommand>& cmds) const {
    addLobbyOption(cmds, _quickMatchButton, "Auto-match - starts instantly");
}

void PlayOnlineScene::addQuickMatchPanel(std::vector<RenderCommand>& cmds) const {
    float cY = _H * 0.16f;
    int dots = (int)(_loadingAnimTime * 2.f) % 4;

        // ── Quick Match: mirrors QuickPlay's matchmaking panel ───────────────────
        addLabel(cmds, "FINDING MATCH" + std::string(dots, '.'),
                 0, cY + _H * 0.01f, _W, _H * 0.06f,
                 0xFFFFD700, (int)(_H * 0.045f), true, 'C');

        std::string sub = _botGame ? "Get ready!"
                         : "Starting in " + std::to_string(std::max(0, (int)_matchmakingTimer + 1)) + "s";
        addLabel(cmds, sub, 0, cY + _H * 0.08f, _W, _H * 0.04f,
                 0xFFCCCCCC, (int)(_H * 0.026f), false, 'C');

        float slotW  = _W * 0.56f;
        float slotH  = _H * 0.125f;
        float slotX  = (_W - slotW) / 2.f;
        float slotGY = _H * 0.018f;
        float sY     = cY + _H * 0.135f;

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

    
}



void PlayOnlineScene::beginQuickMatchBots() {
    PhotonManager& photon = PhotonManager::getInstance();
    if (!photon.isInRoom() || !photon.isHost()) {
        _matchmakingTimer = 1.f;
        return;
    }
    if (_localPlayerNr <= 0) _localPlayerNr = 1;
    addPlayer(_localPlayerNr);

    // Fill the remaining slots with bots so the room is full (3 bots when alone).
    int botCount = kMaxPlayers - (int)_players.size();
    if (botCount > 0) {
        auto bots = BotSim::spawnBots(botCount, -1);
        for (auto& b : bots) _players.push_back(b);
    }
    _botGame = true;
    _playerCount = (int)_players.size();

    LOGD("Quick Match starting with %zu players (bots filled)", _players.size());
    hostStartQuiz();   // mixed category, fresh seeded questions
}



void PlayOnlineScene::scheduleBotAnswers() {
    _answeredNrs.clear();
    _botAnswerAt.clear();
    _botAnswerChoice.clear();
    for (const auto& p : _players) {
        if (!BotSim::isBot(p.playerNr)) continue;
        _botAnswerAt[p.playerNr]     = BotSim::randFloat(1.5f, std::min(kQuestionTimer - 1.f, 10.f));
        _botAnswerChoice[p.playerNr] = BotSim::randRange(0, 3);
    }
}



void PlayOnlineScene::serviceBots() {
    if (_currentQuestion >= (int)_questions.size()) return;
    const int correct = _questions[_currentQuestion].correctIndex;
    const float elapsed = kQuestionTimer - _questionTimer;
    for (auto& p : _players) {
        if (!BotSim::isBot(p.playerNr)) continue;
        if (_answeredNrs.count(p.playerNr)) continue;
        auto it = _botAnswerAt.find(p.playerNr);
        if (it == _botAnswerAt.end() || elapsed < it->second) continue;
        _answeredNrs.insert(p.playerNr);
        if (_botAnswerChoice[p.playerNr] == correct) p.score += 10;
    }
}



bool PlayOnlineScene::everyoneAnswered() const {
    const int total = std::max(_playerCount, (int)_players.size());
    return total > 0 && (int)_answeredNrs.size() >= total;
}
