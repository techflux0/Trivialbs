#include "GoalsPopup.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>

#include "PopupKit.h"
#include "PopupMotion.h"
#include "UIFonts.h"
#include "engine/core/CurrencyFx.h"
#include "engine/core/Engagement.h"
#include "engine/imgui/imgui.h"
#include "data/profile.h"

using PopupKit::withAlpha;

void GoalsPopup::show() {
    isVisible = true;
    _closing  = false;
    _anim     = 0.f;
    _reveal   = Reveal{};
    for (float& p : _press) p = 0.f;
}

void GoalsPopup::hide() {
    if (!isVisible) return;
    _closing = true;
}

std::string GoalsPopup::renderImGui() {
    if (!isVisible) return "";

    ImGuiIO& io = ImGui::GetIO();
    const float dt = std::min(std::max(io.DeltaTime, 0.f), 0.05f);
    _clock += dt;

    if (_closing) {
        _anim = std::max(0.f, _anim - dt * PopupMotion::kCloseSpeed);
        if (_anim <= 0.f) { isVisible = false; _closing = false; return ""; }
    } else {
        _anim = std::min(1.f, _anim + dt * PopupMotion::kOpenSpeed);
    }

    const ImVec2 display = io.DisplaySize;
    const float  s  = UIFonts::scale();
    const float  sc = PopupMotion::scale(_anim, _closing);
    const float  a  = PopupMotion::alpha(_anim, _closing);
    const bool   inputReady = !_closing && _anim > 0.6f;
    const bool   loggedIn   = ProfileManager::getInstance().isLoggedIn();

    ImFont* titleFont = UIFonts::title();
    ImFont* headFont  = UIFonts::heading();
    ImFont* bodyFont  = UIFonts::body();
    ImFont* btnFont   = UIFonts::button();
    ImFont* capFont   = UIFonts::caption();
    const float titlePx = UIFonts::px(UIFonts::kTitle);
    const float headPx  = UIFonts::px(UIFonts::kHeading);
    const float bodyPx  = UIFonts::px(UIFonts::kBody);
    const float btnPx   = UIFonts::px(UIFonts::kButton);
    const float capPx   = UIFonts::px(UIFonts::kCaption);

    const Engagement::Snapshot snap = Engagement::get().snapshot();

    // ── Panel geometry (design units are 720p pixels; fonts stay constant) ──
    const float panelW = std::min(display.x * 0.92f, 820.f * s);
    const float panelH = std::min(display.y * 0.94f, 650.f * s);
    const ImVec2 center(display.x * 0.5f, display.y * 0.5f + PopupMotion::slideY(_anim, 20.f * s));
    const float w = panelW * sc, h = panelH * sc;
    const ImVec2 pMin(center.x - w * 0.5f, center.y - h * 0.5f);
    const ImVec2 pMax(center.x + w * 0.5f, center.y + h * 0.5f);
    // panel-local (unscaled design) -> screen, scaling about the centre
    auto P = [&](float x, float y) {
        return ImVec2(center.x + (x - panelW * 0.5f) * sc, center.y + (y - panelH * 0.5f) * sc);
    };

    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    bg->AddRectFilled(ImVec2(0, 0), display,
                      IM_COL32(0, 0, 0, static_cast<int>(190.f * PopupMotion::easeOutCubic(_anim))));
    for (int i = 6; i >= 1; --i) {
        const float grow = i * 5.f * s;
        bg->AddRectFilled(ImVec2(pMin.x - grow, pMin.y - grow + 10.f * s),
                          ImVec2(pMax.x + grow, pMax.y + grow + 10.f * s),
                          IM_COL32(0, 0, 0, static_cast<int>(a * (34 - i * 4))), 16.f * s + grow);
    }

    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(display, ImGuiCond_Always);
    constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoBackground;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);

    std::string audio;
    ImGui::Begin("##goals_popup", nullptr, flags);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool revealing = _reveal.active;

    const float headerH = 78.f * s;

    // Panel body.
    const float round = 18.f * s * sc;
    dl->AddRectFilled(pMin, pMax, withAlpha(IM_COL32(163, 81, 37, 255), a), round);
    dl->AddRectFilled(pMin, P(panelW, headerH), withAlpha(IM_COL32(190, 100, 48, 255), a), round, ImDrawFlags_RoundCornersTop);
    dl->AddRect(pMin, pMax, withAlpha(IM_COL32(110, 50, 20, 255), a), round, 0, 3.f * s);
    dl->AddRect(ImVec2(pMin.x + 5.f * s, pMin.y + 5.f * s), ImVec2(pMax.x - 5.f * s, pMax.y - 5.f * s),
                withAlpha(IM_COL32(230, 150, 90, 90), a), round - 3.f * s, 0, 1.5f * s);

    auto text = [&](ImFont* font, float px, ImVec2 pos, ImU32 color, const std::string& str, bool shadow = true) {
        if (shadow) dl->AddText(font, px, ImVec2(pos.x + 1.f * s, pos.y + 2.f * s), withAlpha(IM_COL32(0, 0, 0, 120), a), str.c_str());
        dl->AddText(font, px, pos, withAlpha(color, a), str.c_str());
    };
    auto textSize = [&](ImFont* font, float px, const std::string& str) {
        return font->CalcTextSizeA(px, FLT_MAX, 0.f, str.c_str());
    };

    // ── Header: title, streak pill, close ────────────────────────────────────
    {
        const std::string title = "DAILY GOALS";
        const ImVec2 ts = textSize(titleFont, titlePx, title);
        text(titleFont, titlePx, P((panelW - ts.x) * 0.5f, (headerH - ts.y) * 0.5f), IM_COL32(255, 255, 255, 255), title);

        // Streak pill (left)
        const bool lit = snap.streak > 0;
        const float pillW = 170.f * s, pillH = 46.f * s;
        const ImVec2 p0 = P(22.f * s, (headerH - pillH) * 0.5f), p1 = P(22.f * s + pillW, (headerH + pillH) * 0.5f);
        dl->AddRectFilled(p0, p1, withAlpha(IM_COL32(84, 40, 20, 255), a), (p1.y - p0.y) * 0.5f);
        const float flicker = 0.5f + 0.5f * std::sin(_clock * 9.f);
        PopupKit::flame(dl, ImVec2(p0.x + 26.f * s * sc, (p0.y + p1.y) * 0.5f), 38.f * s * sc, flicker, a, lit);
        const std::string label = std::to_string(snap.streak) + (snap.streak == 1 ? " day" : " days");
        const ImVec2 ls = textSize(btnFont, btnPx, label);
        text(btnFont, btnPx, ImVec2(p0.x + 52.f * s * sc, (p0.y + p1.y) * 0.5f - ls.y * 0.5f),
             lit ? IM_COL32(255, 214, 110, 255) : IM_COL32(200, 188, 180, 255), label);

        // Close button (round X)
        const float cd = 54.f * s;
        const ImVec2 c0 = P(panelW - 22.f * s - cd, (headerH - cd) * 0.5f);
        ImGui::SetCursorScreenPos(c0);
        ImGui::PushID("close");
        const bool closed = ImGui::InvisibleButton("##x", ImVec2(cd * sc, cd * sc));
        const bool down = inputReady && !revealing && ImGui::IsItemActive();
        ImGui::PopID();
        _press[0] = PopupMotion::approach(_press[0], down ? 1.f : 0.f, dt, 22.f);
        const float cs = (1.f - 0.10f * _press[0]) * cd * sc;
        const ImVec2 cc(c0.x + cd * sc * 0.5f, c0.y + cd * sc * 0.5f);
        dl->AddCircleFilled(ImVec2(cc.x, cc.y + 3.f * s), cs * 0.5f, withAlpha(IM_COL32(120, 36, 28, 255), a), 28);
        dl->AddCircleFilled(cc, cs * 0.5f, withAlpha(IM_COL32(231, 76, 60, 255), a), 28);
        const float k = cs * 0.17f;
        dl->AddLine(ImVec2(cc.x - k, cc.y - k), ImVec2(cc.x + k, cc.y + k), withAlpha(IM_COL32(255, 255, 255, 255), a), 4.f * s * sc);
        dl->AddLine(ImVec2(cc.x + k, cc.y - k), ImVec2(cc.x - k, cc.y + k), withAlpha(IM_COL32(255, 255, 255, 255), a), 4.f * s * sc);
        if (closed && inputReady && !revealing) { hide(); audio = "audios/click.mp3"; }
    }

    // ── Lucky Chest card ─────────────────────────────────────────────────────
    const float pad = 22.f * s;
    float y = headerH + 14.f * s;
    {
        const float cardH = 146.f * s;
        const ImVec2 c0 = P(pad, y), c1 = P(panelW - pad, y + cardH);
        dl->AddRectFilled(c0, c1, withAlpha(IM_COL32(112, 58, 32, 255), a), 12.f * s * sc);
        dl->AddRect(c0, c1, withAlpha(snap.chestReady ? IM_COL32(255, 214, 90, 255) : IM_COL32(86, 42, 22, 255), a),
                    12.f * s * sc, 0, (snap.chestReady ? 3.f : 1.5f) * s);

        const float shake = snap.chestReady ? std::sin(_clock * 26.f) * 3.f * s * sc * (0.5f + 0.5f * std::sin(_clock * 3.f)) : 0.f;
        const ImVec2 chestC = P(pad + 92.f * s, y + cardH * 0.54f);
        PopupKit::chest(dl, chestC, 112.f * s * sc, 0.f, shake, a);

        const float tx = pad + 190.f * s;
        text(headFont, headPx, P(tx, y + 14.f * s), IM_COL32(255, 233, 160, 255), "LUCKY CHEST");

        // 3 progress pips
        const float pipW = 66.f * s, pipH = 18.f * s, pipGap = 10.f * s;
        for (int i = 0; i < Engagement::kChestTarget; ++i) {
            const ImVec2 q0 = P(tx + i * (pipW + pipGap), y + 62.f * s);
            const bool filled = i < snap.chestProgress;
            PopupKit::progressBar(dl, q0, ImVec2(pipW * sc, pipH * sc), filled ? 1.f : 0.f, IM_COL32(255, 205, 72, 255), a);
        }
        std::string sub = snap.chestReady ? "Ready! Tap OPEN" : "Finish a match to fill it";
        if (!snap.chestReady && snap.streakBonus > 0.f)
            sub += "  (+" + std::to_string(static_cast<int>(snap.streakBonus * 100.f + 0.5f)) + "% streak)";
        text(capFont, capPx, P(tx, y + 96.f * s), IM_COL32(255, 231, 190, 255), sub, false);

        const bool can = snap.chestReady && loggedIn;
        const ImVec2 bSize(190.f * s * sc, 70.f * s * sc);
        const ImVec2 bPos = P(panelW - pad - 190.f * s - 14.f * s, y + (cardH - 70.f * s) * 0.5f);
        const float pulse = can ? 1.f + 0.03f * std::sin(_clock * 6.f) : 1.f;
        (void)pulse;
        if (PopupKit::button(dl, "chest", bPos, bSize, snap.chestReady ? "OPEN" : std::to_string(snap.chestProgress) + "/" + std::to_string(Engagement::kChestTarget),
                             btnFont, btnPx * 1.1f, can ? PopupKit::gold() : PopupKit::gray(), _press[1], dt, a,
                             can, inputReady && !revealing)) {
            const Engagement::Reward reward = Engagement::get().openChest();
            if (reward.ok) {
                _reveal = Reveal{true, 0.f, reward.coins, reward.gems, reward.tier};
                audio = "audios/correct.mp3";
                CurrencyFx::getInstance().burst(0, display.x * 0.5f, display.y * 0.5f, reward.tier == 2 ? 40 : 22);
                if (reward.gems > 0) CurrencyFx::getInstance().burst(1, display.x * 0.5f, display.y * 0.5f, 8);
            }
        }
        y += cardH + 14.f * s;
    }

    // ── Goal rows ────────────────────────────────────────────────────────────
    for (int i = 0; i < Engagement::kQuestCount; ++i) {
        const Engagement::Quest& q = snap.quests[i];
        const float rowH = 92.f * s;
        const ImVec2 r0 = P(pad, y), r1 = P(panelW - pad, y + rowH);
        dl->AddRectFilled(r0, r1, withAlpha(IM_COL32(112, 58, 32, 255), a), 12.f * s * sc);
        const bool ready = q.complete() && !q.claimed;
        dl->AddRect(r0, r1, withAlpha(ready ? IM_COL32(120, 235, 160, 255) : IM_COL32(86, 42, 22, 255), a),
                    12.f * s * sc, 0, (ready ? 3.f : 1.5f) * s);

        text(bodyFont, bodyPx, P(pad + 18.f * s, y + 10.f * s),
             q.claimed ? IM_COL32(190, 178, 170, 255) : IM_COL32(255, 255, 255, 255), Engagement::describe(q));

        const float barW = (panelW - pad * 2.f) * 0.46f;
        PopupKit::progressBar(dl, P(pad + 18.f * s, y + 56.f * s), ImVec2(barW * sc, 18.f * s * sc),
                              static_cast<float>(q.progress) / static_cast<float>(std::max(1, q.target)),
                              q.complete() ? IM_COL32(94, 226, 140, 255) : IM_COL32(255, 205, 72, 255), a);
        const std::string frac = std::to_string(q.progress) + "/" + std::to_string(q.target);
        text(capFont, capPx, P(pad + 18.f * s + barW + 12.f * s, y + 54.f * s), IM_COL32(255, 231, 190, 255), frac, false);

        std::string reward = "+" + std::to_string(q.coins);
        const ImVec2 rs = textSize(btnFont, btnPx, reward);
        const float rx = panelW - pad - 180.f * s - 30.f * s - rs.x - 28.f * s;
        dl->AddCircleFilled(P(rx + 10.f * s, y + rowH * 0.5f), 11.f * s * sc, withAlpha(IM_COL32(255, 205, 64, 255), a), 16);
        dl->AddCircle(P(rx + 10.f * s, y + rowH * 0.5f), 11.f * s * sc, withAlpha(IM_COL32(176, 118, 10, 255), a), 16, 2.f);
        text(btnFont, btnPx, P(rx + 28.f * s, y + rowH * 0.5f - rs.y * 0.5f - (q.gems ? 12.f * s : 0.f)),
             IM_COL32(255, 233, 160, 255), reward, false);
        if (q.gems > 0) {
            const std::string g = "+" + std::to_string(q.gems) + " gem";
            text(capFont, capPx, P(rx + 28.f * s, y + rowH * 0.5f + 8.f * s), IM_COL32(150, 220, 255, 255), g, false);
        }

        const bool done = q.claimed;
        const std::string label = done ? "DONE" : (q.complete() ? "CLAIM" : "...");
        const bool can = ready && loggedIn;
        PopupKit::Palette pal = done ? PopupKit::gray() : (can ? PopupKit::green() : PopupKit::gray());
        const ImVec2 bSize(180.f * s * sc, 62.f * s * sc);
        const ImVec2 bPos = P(panelW - pad - 180.f * s - 14.f * s, y + (rowH - 62.f * s) * 0.5f);
        if (PopupKit::button(dl, (std::string("goal") + std::to_string(i)).c_str(), bPos, bSize, label, btnFont, btnPx,
                             pal, _press[2 + i], dt, a, can, inputReady && !revealing)) {
            const Engagement::Reward r = Engagement::get().claimQuest(i);
            if (r.ok) {
                audio = "audios/correct.mp3";
                const ImVec2 at = ImVec2(bPos.x + bSize.x * 0.5f, bPos.y + bSize.y * 0.5f);
                CurrencyFx::getInstance().burst(0, at.x, at.y, 14);
                if (r.gems > 0) CurrencyFx::getInstance().burst(1, at.x, at.y, 5);
            }
        }
        y += rowH + 10.f * s;
    }

    if (!loggedIn) {
        const std::string hint = "Sign in to claim your rewards";
        const ImVec2 hs = textSize(capFont, capPx, hint);
        text(capFont, capPx, P((panelW - hs.x) * 0.5f, panelH - 30.f * s), IM_COL32(255, 200, 190, 255), hint, false);
    }

    // ── Chest reveal overlay ─────────────────────────────────────────────────
    if (_reveal.active) {
        _reveal.t += dt;
        const float t = _reveal.t;
        const float fadeIn = PopupMotion::clamp01(t * 6.f);
        dl->AddRectFilled(pMin, pMax, withAlpha(IM_COL32(20, 10, 6, 215), a * fadeIn), round);
        const ImVec2 mid = P(panelW * 0.5f, panelH * 0.40f);
        const float open = PopupMotion::easeOutBack(PopupMotion::clamp01((t - 0.15f) / 0.45f), 2.2f);
        const float bob = std::sin(t * 5.f) * 4.f * s;
        PopupKit::chest(dl, ImVec2(mid.x, mid.y + bob), 190.f * s * sc, std::min(open, 1.15f), 0.f, a * fadeIn);

        const float count = PopupMotion::easeOutCubic(PopupMotion::clamp01((t - 0.5f) / 1.1f));
        const std::string coins = "+" + std::to_string(static_cast<int>(_reveal.coins * count)) + " coins";
        const ImVec2 cs = textSize(UIFonts::display(), UIFonts::px(UIFonts::kDisplay), coins);
        const float pop = 1.f + 0.10f * std::sin(PopupMotion::clamp01((t - 0.5f) / 1.1f) * 3.14159f);
        (void)pop;
        if (t > 0.5f) {
            text(UIFonts::display(), UIFonts::px(UIFonts::kDisplay), P(panelW * 0.5f - cs.x / (2.f * sc), panelH * 0.66f),
                 _reveal.tier == 2 ? IM_COL32(255, 120, 220, 255) : IM_COL32(255, 221, 110, 255), coins);
            if (_reveal.gems > 0) {
                const std::string gems = "+" + std::to_string(_reveal.gems) + " gems";
                const ImVec2 gs = textSize(headFont, headPx, gems);
                text(headFont, headPx, P(panelW * 0.5f - gs.x / (2.f * sc), panelH * 0.80f), IM_COL32(150, 220, 255, 255), gems);
            }
            if (_reveal.tier == 2) {
                const std::string jp = "JACKPOT!";
                const ImVec2 js = textSize(titleFont, titlePx, jp);
                text(titleFont, titlePx, P(panelW * 0.5f - js.x / (2.f * sc), panelH * 0.54f - 10.f * s), IM_COL32(255, 255, 255, 255), jp);
            }
        }
        ImGui::SetCursorScreenPos(pMin);
        ImGui::InvisibleButton("##reveal_dismiss", ImVec2(pMax.x - pMin.x, pMax.y - pMin.y));
        if (t > 1.2f && ImGui::IsItemDeactivated()) { _reveal.active = false; audio = "audios/click.mp3"; }
        if (t > 6.0f) _reveal.active = false;
    }

    ImGui::End();
    ImGui::PopStyleVar(2);
    return audio;
}
