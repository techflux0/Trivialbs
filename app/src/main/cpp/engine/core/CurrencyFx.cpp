#include "CurrencyFx.h"
#include "engine/ui/UIFonts.h"
#include "ImGuiManager.h"
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <cstdio>

CurrencyFx& CurrencyFx::getInstance() {
    static CurrencyFx instance;
    return instance;
}

void CurrencyFx::ensureTextures() {
    if (_texLoaded) return;
    ImGuiManager& mgr = ImGuiManager::getInstance();
    if (!mgr.isInitialized()) return;
    // NOTE: in this project ic_gold.png is the COIN art and ic_coin.png is the GEM art.
    _coinTex = mgr.loadTexture("images/ic_gold.png");
    _gemTex  = mgr.loadTexture("images/ic_coin.png");
    _texLoaded = true;
}

void CurrencyFx::setTarget(int kind, float x, float y) {
    if (kind == 0) { _coinTX = x; _coinTY = y; }
    else           { _gemTX  = x; _gemTY  = y; }
}

static float frand(float lo, float hi) {
    return lo + (hi - lo) * ((float)(std::rand() % 1000) / 1000.f);
}

void CurrencyFx::burst(int kind, float fromX, float fromY, int count) {
    ensureTextures();

    float ex = (kind == 0) ? _coinTX : _gemTX;
    float ey = (kind == 0) ? _coinTY : _gemTY;
    if (ex < 0.f || ey < 0.f) {            // no target yet → fall up off-screen
        ex = fromX;
        ey = fromY - _dispH * 0.4f;
    }

    const float size = std::max(24.f, _dispH * 0.05f);
    count = std::max(1, std::min(count, 40));

    for (int i = 0; i < count; ++i) {
        Particle p;
        p.kind = kind;

        // Every particle starts exactly at the tap; the bezier arc provides
        // the spread as the reward travels toward the currency bar.
        p.sx = fromX;
        p.sy = fromY;
        p.ex = ex;
        p.ey = ey;

        // Control point: lifted above the higher of start/end, scattered sideways.
        p.cx = (p.sx + ex) * 0.5f + frand(-80.f, 80.f);
        p.cy = std::min(p.sy, ey) - frand(60.f, 180.f);

        p.t     = -(float)i * 0.035f;       // small stagger so they stream out
        p.speed = 1.f / frand(0.55f, 0.95f);
        p.size  = size * frand(0.8f, 1.15f);
        _particles.push_back(p);
    }
}

void CurrencyFx::requestBurst(int kind, int count) {
    if (count <= 0) return;
    if (kind == 0) _queuedCoin.fetch_add(count, std::memory_order_relaxed);
    else           _queuedGem.fetch_add(count, std::memory_order_relaxed);
}

void CurrencyFx::setQueuedBurstOrigin(float x, float y) {
    _queuedSourceX.store(x, std::memory_order_relaxed);
    _queuedSourceY.store(y, std::memory_order_relaxed);
}

void CurrencyFx::toast(const std::string& text, float x, float y, ImU32 color) {
    Toast t;
    t.text = text;
    t.x = x; t.y = y;
    t.life = t.maxLife = 1.4f;
    t.color = color;
    _toasts.push_back(t);
}

void CurrencyFx::requestXpAward(int xpAdded, int levelsGained, int level,
                                int currentXp, int xpToNextLevel) {
    if (xpAdded <= 0) return;
    std::lock_guard<std::mutex> lock(_eventMutex);
    _pendingEvents.push_back({0, xpAdded, levelsGained, level, currentXp, xpToNextLevel});
}

void CurrencyFx::requestLeaderboardOvertake(int placesPassed, int newRank) {
    if (placesPassed <= 0 || newRank <= 0) return;
    std::lock_guard<std::mutex> lock(_eventMutex);
    PendingEvent event;
    event.type = 1;
    event.amount = placesPassed;
    event.level = newRank;
    _pendingEvents.push_back(event);
}

void CurrencyFx::update(float dt) {
    if (dt <= 0.f) dt = 0.016f;

    // Keep screen dims current even on idle frames (render() may early-out).
    ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x > 0.f) { _dispW = io.DisplaySize.x; _dispH = io.DisplaySize.y; }

    std::vector<PendingEvent> events;
    {
        std::lock_guard<std::mutex> lock(_eventMutex);
        events.swap(_pendingEvents);
    }
    for (const PendingEvent& event : events) {
        if (event.type == 0) {
            _xpAdded = event.amount;
            _xpLevel = event.level;
            _xpCurrent = event.currentXp;
            _xpRequired = std::max(1, event.xpToNext);
            _xpFromRatio = event.levels > 0 ? 0.f :
                    std::clamp((float)(event.currentXp - event.amount) / (float)_xpRequired, 0.f, 1.f);
            _xpAnim = 0.f;
            _xpLife = event.levels > 0 ? 3.8f : 2.4f;
            if (event.levels > 0) {
                _levelUpLevel = event.level;
                _levelUpCount = event.levels;
                _levelUpLife = 3.0f;
                static const ImU32 colors[] = {
                    IM_COL32(255, 211, 75, 255), IM_COL32(255, 117, 80, 255),
                    IM_COL32(105, 218, 255, 255), IM_COL32(196, 135, 255, 255),
                    IM_COL32(112, 239, 153, 255)
                };
                for (int i = 0; i < 76; ++i) {
                    Confetti p;
                    p.x = _dispW * 0.5f + frand(-_dispW * 0.34f, _dispW * 0.34f);
                    p.y = -frand(0.f, _dispH * 0.22f);
                    p.vx = frand(-_dispW * 0.12f, _dispW * 0.12f);
                    p.vy = frand(_dispH * 0.22f, _dispH * 0.52f);
                    p.rotation = frand(0.f, 6.28f);
                    p.size = frand(7.f, 15.f);
                    p.life = frand(1.7f, 3.2f);
                    p.color = colors[i % (sizeof(colors) / sizeof(colors[0]))];
                    _confetti.push_back(p);
                }
            }
        } else {
            _rankPlaces = event.amount;
            _rankValue = event.level;
            _rankLife = 2.4f;
        }
    }

    // Drain any cross-thread burst requests (from JNI billing callbacks).
    int qc = _queuedCoin.exchange(0, std::memory_order_relaxed);
    int qg = _queuedGem.exchange(0, std::memory_order_relaxed);
    if (qc > 0 || qg > 0) {
        const float queuedX = _queuedSourceX.exchange(-1.f, std::memory_order_relaxed);
        const float queuedY = _queuedSourceY.exchange(-1.f, std::memory_order_relaxed);
        const float fromX = queuedX >= 0.f ? queuedX : _dispW * 0.5f;
        const float fromY = queuedY >= 0.f ? queuedY : _dispH * 0.5f;
        if (qc > 0) burst(0, fromX, fromY, qc);
        if (qg > 0) burst(1, fromX, fromY, qg);
    }

    for (auto it = _particles.begin(); it != _particles.end();) {
        it->t += dt * it->speed;
        if (it->t >= 1.12f) {                       // landed (with a little fade tail)
            if (it->kind == 0) _coinPulse = 1.f;
            else               _gemPulse  = 1.f;
            it = _particles.erase(it);
        } else {
            ++it;
        }
    }

    _coinPulse = std::max(0.f, _coinPulse - dt * 2.5f);
    _gemPulse  = std::max(0.f, _gemPulse  - dt * 2.5f);

    for (auto it = _toasts.begin(); it != _toasts.end();) {
        it->life -= dt;
        if (it->life <= 0.f) it = _toasts.erase(it);
        else                 ++it;
    }
    _xpLife = std::max(0.f, _xpLife - dt);
    _xpAnim = std::min(1.f, _xpAnim + dt * 2.8f);
    _levelUpLife = std::max(0.f, _levelUpLife - dt);
    _rankLife = std::max(0.f, _rankLife - dt);
    for (auto it = _confetti.begin(); it != _confetti.end();) {
        it->life -= dt;
        it->x += it->vx * dt;
        it->y += it->vy * dt;
        it->vy += _dispH * 0.40f * dt;
        it->rotation += dt * 7.f;
        if (it->life <= 0.f || it->y > _dispH + 40.f) it = _confetti.erase(it);
        else ++it;
    }
}

void CurrencyFx::render() {
    if (_particles.empty() && _toasts.empty() && _confetti.empty() && _coinPulse <= 0.f &&
        _gemPulse <= 0.f && _xpLife <= 0.f && _levelUpLife <= 0.f && _rankLife <= 0.f)
        return;

    ensureTextures();
    ImGuiIO& io = ImGui::GetIO();
    _dispW = io.DisplaySize.x;
    _dispH = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    for (const auto& p : _confetti) {
        const float fade = std::clamp(std::min(p.life, 0.55f) / 0.55f, 0.f, 1.f);
        const ImU32 color = (p.color & 0x00FFFFFF) | ((ImU32)(fade * 255.f) << 24);
        const ImVec2 center(p.x, p.y);
        const float halfW = p.size * 0.5f;
        const float halfH = p.size * 0.8f;
        const float c = std::cos(p.rotation), s = std::sin(p.rotation);
        ImVec2 pts[4];
        const float xs[4] = {-halfW, halfW, halfW, -halfW};
        const float ys[4] = {-halfH, -halfH, halfH, halfH};
        for (int i = 0; i < 4; ++i)
            pts[i] = ImVec2(center.x + xs[i] * c - ys[i] * s,
                            center.y + xs[i] * s + ys[i] * c);
        dl->AddConvexPolyFilled(pts, 4, color);
    }

    if (_xpLife > 0.f && _levelUpLife <= 0.f) {
        const float fade = std::min(1.f, _xpLife / 0.35f);
        const float w = _dispW * 0.58f, h = _dispH * 0.105f;
        const ImVec2 min((_dispW - w) * 0.5f, _dispH * 0.64f);
        const ImVec2 max(min.x + w, min.y + h);
        dl->AddRectFilled(min, max, IM_COL32(27, 28, 45, (int)(225.f * fade)), h * 0.22f);
        dl->AddRect(min, max, IM_COL32(255, 211, 75, (int)(220.f * fade)), h * 0.22f, 0, 2.f);
        char xpText[64];
        snprintf(xpText, sizeof(xpText), "+%d XP   ·   LEVEL %d", _xpAdded, _xpLevel);
        const float fontSize = UIFonts::px(22.f);
        ImVec2 size = ImGui::GetFont()->CalcTextSizeA(fontSize, _dispW, 0.f, xpText);
        dl->AddText(nullptr, fontSize, ImVec2((_dispW - size.x) * 0.5f, min.y + h * 0.12f),
                    IM_COL32(255, 229, 143, (int)(255.f * fade)), xpText);
        const ImVec2 barMin(min.x + w * 0.08f, min.y + h * 0.65f);
        const ImVec2 barMax(min.x + w * 0.92f, min.y + h * 0.82f);
        dl->AddRectFilled(barMin, barMax, IM_COL32(255, 255, 255, (int)(42.f * fade)), 6.f);
        const float target = std::clamp((float)_xpCurrent / (float)_xpRequired, 0.f, 1.f);
        const float ease = 1.f - (1.f - _xpAnim) * (1.f - _xpAnim);
        const float ratio = _xpFromRatio + (target - _xpFromRatio) * ease;
        dl->AddRectFilled(barMin, ImVec2(barMin.x + (barMax.x - barMin.x) * ratio, barMax.y),
                          IM_COL32(255, 196, 65, (int)(255.f * fade)), 6.f);
    }

    if (_rankLife > 0.f) {
        const float fade = std::min(1.f, _rankLife / 0.35f);
        const float w = _dispW * 0.64f, h = _dispH * 0.075f;
        const ImVec2 min((_dispW - w) * 0.5f, _dispH * 0.17f);
        const ImVec2 max(min.x + w, min.y + h);
        dl->AddRectFilled(min, max, IM_COL32(18, 42, 63, (int)(232.f * fade)), h * 0.3f);
        dl->AddRect(min, max, IM_COL32(80, 211, 255, (int)(230.f * fade)), h * 0.3f, 0, 2.f);
        char rankText[96];
        if (_rankValue == 1) snprintf(rankText, sizeof(rankText), "YOU'RE #1!   PASSED %d PLAYER%s", _rankPlaces, _rankPlaces == 1 ? "" : "S");
        else snprintf(rankText, sizeof(rankText), "OVERTAKE!   PASSED %d PLAYER%s   NOW #%d", _rankPlaces, _rankPlaces == 1 ? "" : "S", _rankValue);
        const float fontSize = UIFonts::px(21.f);
        ImVec2 size = ImGui::GetFont()->CalcTextSizeA(fontSize, w * 0.92f, 0.f, rankText);
        dl->AddText(nullptr, fontSize, ImVec2((_dispW - size.x) * 0.5f, min.y + (h - size.y) * 0.5f),
                    IM_COL32(157, 237, 255, (int)(255.f * fade)), rankText);
    }

    if (_levelUpLife > 0.f) {
        const float progress = 1.f - _levelUpLife / 3.0f;
        const float fade = std::min(1.f, std::min(_levelUpLife / 0.25f, (1.f - progress) / 0.12f));
        const float scale = 0.88f + 0.12f * std::min(1.f, progress * 8.f);
        const float w = _dispW * 0.70f * scale, h = _dispH * 0.28f * scale;
        const ImVec2 min((_dispW - w) * 0.5f, (_dispH - h) * 0.46f);
        const ImVec2 max(min.x + w, min.y + h);
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(_dispW, _dispH), IM_COL32(8, 10, 24, (int)(78.f * fade)));
        dl->AddRectFilled(min, max, IM_COL32(41, 30, 54, (int)(245.f * fade)), h * 0.12f);
        dl->AddRect(min, max, IM_COL32(255, 211, 75, (int)(255.f * fade)), h * 0.12f, 0, 4.f);
        const char* headline = "LEVEL UP!";
        float headlineFont = UIFonts::px(43.f);
        ImVec2 headlineSize = ImGui::GetFont()->CalcTextSizeA(headlineFont, w, 0.f, headline);
        dl->AddText(nullptr, headlineFont, ImVec2((_dispW - headlineSize.x) * 0.5f, min.y + h * 0.18f),
                    IM_COL32(255, 221, 116, (int)(255.f * fade)), headline);
        char levelText[64];
        snprintf(levelText, sizeof(levelText), "LEVEL %d", _levelUpLevel);
        float levelFont = UIFonts::px(54.f);
        ImVec2 levelSize = ImGui::GetFont()->CalcTextSizeA(levelFont, w, 0.f, levelText);
        dl->AddText(nullptr, levelFont, ImVec2((_dispW - levelSize.x) * 0.5f, min.y + h * 0.42f),
                    IM_COL32(255, 255, 255, (int)(255.f * fade)), levelText);
        if (_levelUpCount > 1) {
            char countText[64];
            snprintf(countText, sizeof(countText), "%d LEVELS GAINED", _levelUpCount);
            float countFont = UIFonts::px(19.f);
            ImVec2 countSize = ImGui::GetFont()->CalcTextSizeA(countFont, w, 0.f, countText);
            dl->AddText(nullptr, countFont, ImVec2((_dispW - countSize.x) * 0.5f, min.y + h * 0.74f),
                        IM_COL32(212, 194, 231, (int)(255.f * fade)), countText);
        }
    }

    // ── Flying coins / gems ───────────────────────────────────────────────
    for (const auto& p : _particles) {
        if (p.t < 0.f) continue;                    // still in its stagger delay
        float tt = std::min(p.t, 1.f);
        float e  = 1.f - (1.f - tt) * (1.f - tt);   // ease-out
        float u  = 1.f - e;

        float x = u * u * p.sx + 2.f * u * e * p.cx + e * e * p.ex;
        float y = u * u * p.sy + 2.f * u * e * p.cy + e * e * p.ey;
        float sz = p.size * (1.f - 0.35f * e);

        float vis = (p.t < 0.85f) ? 1.f : std::max(0.f, 1.f - (p.t - 0.85f) / 0.27f);
        ImU32 col = IM_COL32(255, 255, 255, (int)(vis * 255.f));

        ImTextureID tex = (p.kind == 0) ? _coinTex : _gemTex;
        if (tex) {
            dl->AddImage(tex, ImVec2(x - sz * 0.5f, y - sz * 0.5f),
                         ImVec2(x + sz * 0.5f, y + sz * 0.5f),
                         ImVec2(0, 0), ImVec2(1, 1), col);
        } else {
            ImU32 fc = (p.kind == 0) ? IM_COL32(255, 215, 0, (int)(vis * 255.f))
                                     : IM_COL32(120, 200, 255, (int)(vis * 255.f));
            dl->AddCircleFilled(ImVec2(x, y), sz * 0.5f, fc);
        }
    }

    // ── Landing ripple on the bar slot ────────────────────────────────────
    auto drawPulse = [&](float a, float tx, float ty, ImU32 ringClr) {
        if (a <= 0.f || tx < 0.f) return;
        float r = _dispH * 0.035f * (1.3f - a);
        ImU32 c = (ringClr & 0x00FFFFFF) | ((ImU32)(a * 180.f) << 24);
        dl->AddCircle(ImVec2(tx, ty), r, c, 28, 3.f);
    };
    drawPulse(_coinPulse, _coinTX, _coinTY, IM_COL32(255, 215, 0, 255));
    drawPulse(_gemPulse,  _gemTX,  _gemTY,  IM_COL32(120, 200, 255, 255));

    // ── Floating toast text ───────────────────────────────────────────────
    for (const auto& t : _toasts) {
        float a    = std::clamp(t.life / t.maxLife, 0.f, 1.f);
        float rise = (1.f - a) * 46.f;
        ImU32 col  = (t.color & 0x00FFFFFF) | ((ImU32)(a * 255.f) << 24);
        ImU32 shd  = (ImU32)(a * 200.f) << 24;       // black shadow

        ImVec2 ts = ImGui::CalcTextSize(t.text.c_str());
        ImVec2 at(t.x - ts.x * 0.5f, t.y - rise);
        dl->AddText(ImVec2(at.x + 1.5f, at.y + 1.5f), shd, t.text.c_str());
        dl->AddText(at, col, t.text.c_str());
    }
}
