#include "CurrencyFx.h"
#include "ImGuiManager.h"
#include <cmath>
#include <cstdlib>
#include <algorithm>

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

void CurrencyFx::update(float dt) {
    if (dt <= 0.f) dt = 0.016f;

    // Keep screen dims current even on idle frames (render() may early-out).
    ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x > 0.f) { _dispW = io.DisplaySize.x; _dispH = io.DisplaySize.y; }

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
}

void CurrencyFx::render() {
    if (_particles.empty() && _toasts.empty() && _coinPulse <= 0.f && _gemPulse <= 0.f)
        return;

    ensureTextures();
    ImGuiIO& io = ImGui::GetIO();
    _dispW = io.DisplaySize.x;
    _dispH = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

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
