#pragma once
//
// PopupKit - drawing helpers shared by Unity-style popups: chunky 3D buttons that
// squash while pressed, progress bars, and procedural icons (flame, chest) so the
// UI needs no extra art. Everything draws into an ImDrawList with a master alpha,
// so a popup can fade in/out as a whole.
//
#include <algorithm>
#include <cmath>
#include <string>

#include "PopupMotion.h"
#include "UIFonts.h"
#include "engine/imgui/imgui.h"

namespace PopupKit {

struct Palette { ImU32 face, lip, hi; };

inline Palette green() { return {IM_COL32(46, 204, 113, 255), IM_COL32(24, 140, 74, 255),  IM_COL32(130, 235, 170, 255)}; }
inline Palette blue()  { return {IM_COL32(52, 152, 219, 255), IM_COL32(30, 100, 160, 255), IM_COL32(120, 200, 250, 255)}; }
inline Palette red()   { return {IM_COL32(231, 76, 60, 255),  IM_COL32(150, 40, 30, 255),  IM_COL32(255, 140, 125, 255)}; }
inline Palette gold()  { return {IM_COL32(250, 190, 40, 255), IM_COL32(176, 118, 10, 255), IM_COL32(255, 230, 140, 255)}; }
inline Palette gray()  { return {IM_COL32(120, 112, 108, 255), IM_COL32(78, 72, 68, 255),  IM_COL32(160, 152, 148, 255)}; }

inline ImU32 withAlpha(ImU32 color, float alpha) {
    const int a = static_cast<int>(((color >> IM_COL32_A_SHIFT) & 0xFF) * PopupMotion::clamp01(alpha));
    return (color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a) << IM_COL32_A_SHIFT);
}

// Chunky button. Returns true on release (like ImGui::Button). `press` is the
// caller-owned smoothed pressed state (0..1) so each button keeps its own spring.
inline bool button(ImDrawList* dl, const char* id, ImVec2 pos, ImVec2 size, const std::string& label,
                   ImFont* font, float fontPx, const Palette& palette, float& press, float dt,
                   float alpha, bool enabled = true, bool inputReady = true) {
    const float s = UIFonts::scale();
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    const bool released = ImGui::InvisibleButton("##b", size);
    const bool down = enabled && inputReady && ImGui::IsItemActive();
    ImGui::PopID();

    press = PopupMotion::approach(press, down ? 1.f : 0.f, dt, 22.f);
    const float squash = 1.f - 0.07f * press;
    const float depth  = 6.f * s;
    const ImVec2 c(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f);
    const float bw = size.x * squash, bh = (size.y - depth) * squash;
    const float drop = depth * 0.6f * press;
    const float lip = depth * (1.f - 0.6f * press);
    const ImVec2 f0(c.x - bw * 0.5f, c.y - depth * 0.5f - bh * 0.5f + drop);
    const ImVec2 f1(c.x + bw * 0.5f, c.y - depth * 0.5f + bh * 0.5f + drop);
    const float r = 14.f * s;

    dl->AddRectFilled(ImVec2(f0.x, f0.y + lip), ImVec2(f1.x, f1.y + lip), withAlpha(palette.lip, alpha), r);
    dl->AddRectFilled(f0, f1, withAlpha(palette.face, alpha), r);
    dl->AddRectFilled(ImVec2(f0.x + 3.f * s, f0.y + 3.f * s), ImVec2(f1.x - 3.f * s, (f0.y + f1.y) * 0.5f),
                      withAlpha(IM_COL32(255, 255, 255, 46), alpha), r - 3.f * s, ImDrawFlags_RoundCornersTop);
    dl->AddRect(f0, f1, withAlpha(palette.hi, alpha * 0.55f), r, 0, 1.5f * s);

    const ImVec2 ts = font->CalcTextSizeA(fontPx, FLT_MAX, 0.f, label.c_str());
    const ImVec2 tp(c.x - ts.x * 0.5f, (f0.y + f1.y) * 0.5f - ts.y * 0.5f);
    dl->AddText(font, fontPx, ImVec2(tp.x + 1.f * s, tp.y + 2.f * s), withAlpha(IM_COL32(0, 0, 0, 110), alpha), label.c_str());
    dl->AddText(font, fontPx, tp, withAlpha(IM_COL32(255, 255, 255, enabled ? 255 : 170), alpha), label.c_str());
    return enabled && inputReady && released;
}

inline void progressBar(ImDrawList* dl, ImVec2 pos, ImVec2 size, float fraction, ImU32 fill, float alpha) {
    fraction = PopupMotion::clamp01(fraction);
    const float r = size.y * 0.5f;
    dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), withAlpha(IM_COL32(58, 30, 16, 255), alpha), r);
    const float w = size.x * fraction;
    if (w > size.y * 0.6f) {
        dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + size.y), withAlpha(fill, alpha), r);
        dl->AddRectFilled(ImVec2(pos.x + 2.f, pos.y + 2.f), ImVec2(pos.x + w - 2.f, pos.y + size.y * 0.48f),
                          withAlpha(IM_COL32(255, 255, 255, 60), alpha), r);
    } else if (w > 1.f) {
        dl->AddRectFilled(pos, ImVec2(pos.x + std::max(w, size.y * 0.6f), pos.y + size.y), withAlpha(fill, alpha), r);
    }
    dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), withAlpha(IM_COL32(0, 0, 0, 90), alpha), r, 0, 1.2f);
}

// Teardrop flame = round belly + pointed tip (outer orange, inner yellow).
// `flicker` in [0,1] sways the tip. Built from a circle and a triangle so it is
// always convex and renders cleanly at any size.
inline void flame(ImDrawList* dl, ImVec2 center, float size, float flicker, float alpha, bool lit = true) {
    auto draw = [&](float scale, float yShift, ImU32 color) {
        const float radius = size * 0.30f * scale;
        const float belly  = center.y + size * 0.12f * scale + yShift;
        const float sway   = (flicker - 0.5f) * size * 0.18f * scale;
        const ImVec2 tip(center.x + sway, center.y - size * 0.52f * scale + yShift);
        dl->AddCircleFilled(ImVec2(center.x, belly), radius, color, 24);
        dl->AddTriangleFilled(ImVec2(center.x - radius * 0.93f, belly - radius * 0.30f),
                              ImVec2(center.x + radius * 0.93f, belly - radius * 0.30f), tip, color);
    };
    if (lit) {
        draw(1.00f, 0.f,            withAlpha(IM_COL32(255, 112, 30, 255), alpha));
        draw(0.58f, size * 0.10f,   withAlpha(IM_COL32(255, 214, 70, 255), alpha));
    } else {
        draw(1.00f, 0.f,            withAlpha(IM_COL32(110, 100, 96, 255), alpha));
    }
}

// Treasure chest. `open` in [0,1] lifts the lid; `shake` wiggles it (ready state).
inline void chest(ImDrawList* dl, ImVec2 center, float size, float open, float shake, float alpha) {
    const float w = size, h = size * 0.62f;
    const float x0 = center.x - w * 0.5f + shake, y0 = center.y - h * 0.1f;
    const ImU32 wood = withAlpha(IM_COL32(150, 84, 38, 255), alpha);
    const ImU32 woodDark = withAlpha(IM_COL32(104, 54, 24, 255), alpha);
    const ImU32 goldC = withAlpha(IM_COL32(255, 205, 64, 255), alpha);
    const float r = size * 0.08f;

    if (open > 0.f) {   // glow spilling out of the opening
        dl->AddCircleFilled(ImVec2(center.x + shake, y0), size * (0.35f + 0.35f * open),
                            withAlpha(IM_COL32(255, 230, 120, 120), alpha * open), 28);
    }
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h * 0.62f), wood, r, ImDrawFlags_RoundCornersBottom);
    dl->AddRectFilled(ImVec2(x0, y0 + h * 0.20f), ImVec2(x0 + w, y0 + h * 0.30f), woodDark);
    dl->AddRectFilled(ImVec2(x0 + w * 0.44f, y0), ImVec2(x0 + w * 0.56f, y0 + h * 0.62f), goldC);

    const float lift = open * size * 0.30f;
    const float ly1 = y0 - lift, ly0 = ly1 - h * 0.42f;
    dl->AddRectFilled(ImVec2(x0 - w * 0.02f, ly0), ImVec2(x0 + w * 1.02f, ly1 + h * 0.06f), woodDark, r * 1.4f, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled(ImVec2(x0 + w * 0.44f, ly0), ImVec2(x0 + w * 0.56f, ly1 + h * 0.06f), goldC);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h * 0.62f), withAlpha(IM_COL32(60, 28, 12, 255), alpha), r, ImDrawFlags_RoundCornersBottom, 2.f);
    dl->AddCircleFilled(ImVec2(x0 + w * 0.5f, y0 + h * 0.10f), size * 0.07f, goldC, 14);
}

} // namespace PopupKit
