#include "Splash.h"
#include "UIFonts.h"
#include "engine/imgui/imgui.h"
#include "engine/core/ImGuiManager.h"
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace ttt {
    namespace {

        inline float clamp01(float v)                  { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
        inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
        inline float uiScale(float W, float H)         { float m = W < H ? W : H; return m / 720.f; }

        const char* kTips[] = {
                "Read each question fully before you tap an answer.",
                "Answering fast earns more points, but accuracy comes first.",
                "Use a hint when you are stuck instead of guessing blindly.",
                "Rule out the answers you know are wrong first.",
                "Do not overthink it, your first instinct is often right.",
                "Keep your winning streak alive to beat your best streak.",
                "Try different categories to learn more and level up faster.",
                "Sign in with Play Games to keep your progress safe.",
                "Every game you play earns EXP and takes you to the next level.",
                "Missed a question? Remember the answer and get it right next time."
        };
        const int kTipCount = (int)(sizeof(kTips) / sizeof(kTips[0]));

        int pickTip() {
            static int s_tip = -1;
            if (s_tip < 0) {
                std::srand((unsigned)std::time(nullptr));
                s_tip = std::rand() % kTipCount;
            }
            return s_tip;
        }

        float textWidth(ImFont* font, float size, const char* text) {
            return font->CalcTextSizeA(size, FLT_MAX, 0.f, text).x;
        }

        void drawBold(ImDrawList* dl, ImFont* font, float size, ImVec2 p, ImU32 col, const char* text) {
            dl->AddText(font, size, ImVec2(p.x + 1.5f, p.y + 2.5f), IM_COL32(0, 0, 0, 140), text);
            dl->AddText(font, size, p, col, text);
            dl->AddText(font, size, ImVec2(p.x + 0.8f, p.y), col, text);
        }

        void drawBoldCentered(ImDrawList* dl, ImFont* font, float size, float cx, float y, ImU32 col, const char* text) {
            float w = textWidth(font, size, text);
            drawBold(dl, font, size, ImVec2(cx - w * 0.5f, y), col, text);
        }

        std::vector<std::string> wrapText(ImFont* font, float size, const std::string& text, float maxW) {
            std::vector<std::string> lines;
            std::string line;
            size_t p = 0;
            while (p < text.size()) {
                size_t sp = text.find(' ', p);
                if (sp == std::string::npos) sp = text.size();
                std::string word = text.substr(p, sp - p);
                std::string trial = line.empty() ? word : line + " " + word;
                if (!line.empty() && textWidth(font, size, trial.c_str()) > maxW) {
                    lines.push_back(line);
                    line = word;
                } else {
                    line = trial;
                }
                p = sp + 1;
            }
            if (!line.empty()) lines.push_back(line);
            return lines;
        }

        void ellipseArc(std::vector<ImVec2>& out, ImVec2 c, float rx, float ry, float rot,
                        float t0, float t1, int n) {
            out.clear();
            const float cr = std::cos(rot), sr = std::sin(rot);
            for (int i = 0; i <= n; ++i) {
                float t = t0 + (t1 - t0) * (float)i / (float)n;
                float x = std::cos(t) * rx;
                float y = std::sin(t) * ry;
                out.push_back(ImVec2(c.x + x * cr - y * sr, c.y + x * sr + y * cr));
            }
        }

        void drawPlanet(ImDrawList* dl, ImVec2 c, float r, ImU32 base, ImU32 shade, bool ring, ImU32 ringCol) {
            const float kPi = 3.14159265f;
            std::vector<ImVec2> pts;
            if (ring) {
                ellipseArc(pts, c, r * 1.85f, r * 0.50f, -0.35f, kPi, kPi * 2.f, 40);
                dl->AddPolyline(pts.data(), (int)pts.size(), ringCol, r * 0.16f, ImDrawFlags_None);
            }
            dl->AddCircleFilled(c, r, base, 40);
            dl->AddCircleFilled({c.x + r * 0.22f, c.y + r * 0.22f}, r * 0.78f, shade, 40);
            dl->AddCircleFilled({c.x - r * 0.35f, c.y - r * 0.35f}, r * 0.30f, IM_COL32(255, 255, 255, 50), 24);
            if (ring) {
                ellipseArc(pts, c, r * 1.85f, r * 0.50f, -0.35f, 0.f, kPi, 40);
                dl->AddPolyline(pts.data(), (int)pts.size(), ringCol, r * 0.16f, ImDrawFlags_None);
            }
        }

        void drawEarth(ImDrawList* dl, ImVec2 c, float r) {
            dl->AddCircleFilled(c, r, IM_COL32(58, 130, 210, 235), 40);
            dl->AddCircleFilled({c.x - r * 0.25f, c.y - r * 0.15f}, r * 0.34f, IM_COL32(70, 170, 90, 235), 24);
            dl->AddCircleFilled({c.x + r * 0.30f, c.y + r * 0.30f}, r * 0.26f, IM_COL32(70, 170, 90, 235), 24);
            dl->AddCircleFilled({c.x + r * 0.15f, c.y - r * 0.40f}, r * 0.16f, IM_COL32(90, 190, 110, 235), 20);
            dl->AddCircleFilled({c.x + r * 0.22f, c.y + r * 0.22f}, r * 0.78f, IM_COL32(0, 0, 0, 40), 40);
            dl->AddCircleFilled({c.x - r * 0.35f, c.y - r * 0.35f}, r * 0.28f, IM_COL32(255, 255, 255, 55), 24);
        }

        void drawAtom(ImDrawList* dl, ImVec2 c, float r, float time) {
            const float kPi = 3.14159265f;
            std::vector<ImVec2> pts;
            for (int i = 0; i < 3; ++i) {
                float rot = kPi * (float)i / 3.f;
                ellipseArc(pts, c, r, r * 0.38f, rot, 0.f, kPi * 2.f, 48);
                dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(255, 214, 140, 150), r * 0.07f, ImDrawFlags_None);
                float t = time * (1.2f + 0.4f * (float)i) + (float)i * 2.f;
                float x = std::cos(t) * r;
                float y = std::sin(t) * r * 0.38f;
                float cr = std::cos(rot), sr = std::sin(rot);
                dl->AddCircleFilled({c.x + x * cr - y * sr, c.y + x * sr + y * cr}, r * 0.10f,
                                    IM_COL32(255, 236, 170, 220), 12);
            }
            dl->AddCircleFilled(c, r * 0.17f, IM_COL32(255, 190, 90, 240), 20);
        }

        void drawSymbol(ImDrawList* dl, ImFont* font, float size, ImVec2 c, const char* text, int alpha) {
            ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.f, text);
            ImVec2 p(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f);
            dl->AddText(font, size, {p.x + 1.f, p.y + 2.f}, IM_COL32(0, 0, 0, alpha / 2), text);
            dl->AddText(font, size, p, IM_COL32(255, 222, 160, alpha), text);
            dl->AddText(font, size, {p.x + 0.7f, p.y}, IM_COL32(255, 222, 160, alpha), text);
        }

        void drawBackground(ImDrawList* dl, float W, float H, float time) {
            dl->AddRectFilledMultiColor({0.f, 0.f}, {W, H},
                                        IM_COL32(58, 22, 14, 255), IM_COL32(58, 22, 14, 255),
                                        IM_COL32(150, 78, 40, 255), IM_COL32(150, 78, 40, 255));

            float pulse = 0.5f + 0.5f * std::sin(time * 1.2f);
            for (int i = 0; i < 5; ++i) {
                float r = H * (0.55f - i * 0.09f) + 12.f * pulse;
                dl->AddCircleFilled({W * 0.5f, H * 0.36f}, r, IM_COL32(210, 110, 50, 14), 64);
            }

            const int kBokeh = 26;
            for (int i = 0; i < kBokeh; ++i) {
                float hx = std::sin((float)i * 12.9898f) * 43758.5453f;
                float hy = std::sin((float)i * 78.2330f) * 12543.1234f;
                float fx = hx - std::floor(hx);
                float fy = hy - std::floor(hy);
                float drift = std::fmod(fy + time * 0.015f * (0.5f + fx), 1.0f);
                float tw = 0.5f + 0.5f * std::sin(time * (0.8f + fx * 1.6f) + (float)i);
                float r = 4.f + fx * 14.f;
                dl->AddCircleFilled({fx * W, drift * H * 0.75f}, r,
                                    IM_COL32(255, 190, 110, (int)(10.f + 34.f * tw)), 16);
            }

            dl->AddRectFilledMultiColor({0.f, H * 0.72f}, {W, H},
                                        IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0),
                                        IM_COL32(20, 8, 4, 190), IM_COL32(20, 8, 4, 190));
        }

        void drawDecorations(ImDrawList* dl, ImFont* font, float baseSize, float W, float H, float s, float time) {
            auto fl = [&](float phase, float amp) { return std::sin(time * 0.8f + phase) * amp * s; };
            auto at = [&](float fx, float fy, float phase) {
                return ImVec2(W * fx + fl(phase + 1.f, 3.f), H * fy + fl(phase, 6.f));
            };

            float pr = H * 0.034f;
            drawPlanet(dl, at(0.17f, 0.10f, 0.f), pr, IM_COL32(222, 178, 96, 235), IM_COL32(120, 70, 30, 120),
                       true, IM_COL32(246, 214, 150, 210));
            drawEarth(dl, at(0.10f, 0.46f, 1.4f), pr * 0.85f);
            drawPlanet(dl, at(0.87f, 0.69f, 2.6f), pr * 0.75f, IM_COL32(214, 84, 52, 235), IM_COL32(90, 24, 14, 120),
                       false, 0);
            drawPlanet(dl, at(0.84f, 0.20f, 3.8f), pr * 0.55f, IM_COL32(120, 150, 220, 235), IM_COL32(30, 40, 90, 120),
                       false, 0);
            drawAtom(dl, at(0.88f, 0.45f, 4.9f), H * 0.036f, time);

            float fs = baseSize * 1.55f;
            float fsSmall = baseSize * 1.25f;
            drawSymbol(dl, font, fs,      at(0.80f, 0.08f, 0.3f),  "H2O",      55);
            drawSymbol(dl, font, fs,      at(0.52f, 0.14f, 1.1f),  "E=mc2",    50);
            drawSymbol(dl, font, fs,      at(0.13f, 0.22f, 2.0f),  "01101",    50);
            drawSymbol(dl, font, fs,      at(0.80f, 0.31f, 2.9f),  "</>",      50);
            drawSymbol(dl, font, fsSmall, at(0.22f, 0.53f, 3.4f),  "a2+b2=c2", 45);
            drawSymbol(dl, font, fs,      at(0.80f, 0.54f, 4.2f),  "NaCl",     50);
            drawSymbol(dl, font, fs,      at(0.15f, 0.70f, 5.1f),  "{ }",      50);
            drawSymbol(dl, font, fsSmall, at(0.50f, 0.715f, 5.8f), "10110",    40);
            drawSymbol(dl, font, fs,      at(0.12f, 0.88f, 6.4f),  "pi=3.14",  50);
            drawSymbol(dl, font, fs,      at(0.88f, 0.88f, 7.0f),  "CO2",      50);
            drawSymbol(dl, font, fs,      at(0.30f, 0.07f, 7.7f),  "x+y=z",    45);
        }

        void drawTitleBadge(ImDrawList* dl, ImFont* font, float baseSize, float W, float cy, float s, float time) {
            float badgeW = clampf(W * 0.66f, 260.f, 760.f);
            float badgeH = 84.f * s;
            float x0 = (W - badgeW) * 0.5f;
            float y0 = cy - badgeH * 0.5f;
            float rad = badgeH * 0.5f;

            float glow = 0.5f + 0.5f * std::sin(time * 1.8f);
            dl->AddRectFilled({x0 - 6.f, y0 - 4.f}, {x0 + badgeW + 6.f, y0 + badgeH + 8.f},
                              IM_COL32(255, 190, 80, (int)(26 + 26 * glow)), rad + 6.f);
            dl->AddRectFilled({x0, y0 + 5.f}, {x0 + badgeW, y0 + badgeH + 5.f}, IM_COL32(0, 0, 0, 120), rad);
            dl->AddRectFilled({x0, y0}, {x0 + badgeW, y0 + badgeH}, IM_COL32(244, 196, 104, 255), rad);
            dl->AddRectFilled({x0 + 5.f, y0 + 5.f}, {x0 + badgeW - 5.f, y0 + badgeH - 5.f},
                              IM_COL32(186, 98, 28, 255), rad - 4.f);
            dl->AddRectFilledMultiColor({x0 + 9.f, y0 + 9.f}, {x0 + badgeW - 9.f, y0 + badgeH * 0.5f},
                                        IM_COL32(236, 150, 50, 255), IM_COL32(236, 150, 50, 255),
                                        IM_COL32(206, 112, 32, 255), IM_COL32(206, 112, 32, 255));
            dl->AddRect({x0 + 9.f, y0 + 9.f}, {x0 + badgeW - 9.f, y0 + badgeH - 9.f},
                        IM_COL32(120, 56, 14, 255), rad - 8.f, 0, 2.f);

            const char* titleStr = "Trivia Pro 2";
            float fs = baseSize * 2.0f;
            float tw = textWidth(font, fs, titleStr);
            float th = font->CalcTextSizeA(fs, FLT_MAX, 0.f, titleStr).y;
            float tx = (W - tw) * 0.5f;
            float ty = cy - th * 0.5f;
            dl->AddText(font, fs, {tx + 2.f, ty + 3.f}, IM_COL32(90, 36, 6, 255), titleStr);
            dl->AddText(font, fs, {tx, ty}, IM_COL32(255, 226, 90, 255), titleStr);
            dl->AddText(font, fs, {tx + 0.9f, ty}, IM_COL32(255, 226, 90, 255), titleStr);
        }

        void drawFooter(ImDrawList* dl, ImFont* font, float baseSize, float W, float H, float s) {
            float cx = W * 0.5f;

            float fsBrand = baseSize * 1.15f;
            float fsSub = baseSize * 0.85f;

            const char* brand = "LinByte";
            const char* sub = "Play Games";

            ImVec2 bsz = font->CalcTextSizeA(fsBrand, FLT_MAX, 0.f, brand);
            ImVec2 ssz = font->CalcTextSizeA(fsSub, FLT_MAX, 0.f, sub);

            float iconSz = ssz.y * 0.75f;
            float gapX = 6.f * s;
            float gapY = 3.f * s;
            float rowH = iconSz > ssz.y ? iconSz : ssz.y;
            float blockH = bsz.y + gapY + rowH;

            float top = H - blockH - H * 0.035f;

            drawBold(dl, font, fsBrand, {cx - bsz.x * 0.5f, top}, IM_COL32(255, 255, 255, 255), brand);

            float rowW = iconSz + gapX + ssz.x;
            float rx = cx - rowW * 0.5f;
            float ry = top + bsz.y + gapY + (rowH - iconSz) * 0.5f;

            const ImTextureID playGamesTex = ImGuiManager::getInstance().loadTexture("images/play_games.png");
            if (playGamesTex) {
                dl->AddImage(playGamesTex, {rx, ry}, {rx + iconSz, ry + iconSz});
            } else {
                dl->AddRectFilled({rx, ry}, {rx + iconSz, ry + iconSz}, IM_COL32(255, 255, 255, 255), iconSz * 0.22f);
                dl->AddTriangleFilled({rx + iconSz * 0.36f, ry + iconSz * 0.24f},
                                      {rx + iconSz * 0.36f, ry + iconSz * 0.76f},
                                      {rx + iconSz * 0.78f, ry + iconSz * 0.50f},
                                      IM_COL32(110, 52, 24, 255));
            }

            drawBold(dl, font, fsSub, {rx + iconSz + gapX, top + bsz.y + gapY + (rowH - ssz.y) * 0.5f},
                     IM_COL32(255, 255, 255, 255), sub);
        }

    }

    void drawSplash(float time, int width, int height, float progress) {
        float W = (float)width, H = (float)height;
        float s = uiScale(W, H);

        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        drawBackground(bg, W, H, time);
        drawDecorations(bg, ImGui::GetFont(), UIFonts::px(UIFonts::kBody), W, H, s, time);

        ImGui::SetNextWindowPos({0.f, 0.f}, ImGuiCond_Always);
        ImGui::SetNextWindowSize({W, H}, ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
        ImGui::Begin("##splash", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove     | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImFont* font = ImGui::GetFont();
        float baseSize = UIFonts::px(UIFonts::kBody);

        float badgeCy = H * 0.30f;
        drawTitleBadge(dl, font, baseSize, W, badgeCy, s, time);

        {
            const char* full = "LinByte Studios";
            int total = (int)strlen(full);
            const float startDelay = 0.30f;
            const float charsPerSec = 16.0f;
            int shown = (int)clampf((time - startDelay) * charsPerSec, 0.f, (float)total);
            bool typing = shown < total;

            char buf[64];
            memcpy(buf, full, (size_t)shown);
            buf[shown] = '\0';
            if (typing && std::fmod(time * 3.0f, 1.0f) < 0.5f) {
                buf[shown] = '_';
                buf[shown + 1] = '\0';
            }

            float fs = baseSize * 1.15f;
            float fullW = textWidth(font, fs, full);
            drawBold(dl, font, fs, {(W - fullW) * 0.5f, badgeCy + 84.f * s * 0.5f + 22.f * s},
                     IM_COL32(255, 226, 150, 255), buf);
        }

        static float s_shown = 0.f;
        float target = clamp01(progress);
        if (target < s_shown - 0.20f) s_shown = target;
        s_shown += (target - s_shown) * 0.12f;
        if (target >= 0.999f && s_shown > 0.995f) s_shown = 1.f;
        float prog = s_shown;

        float barW = clampf(W * 0.46f, 260.f, 680.f);
        float barH = 16.f * s;
        float barX = (W - barW) * 0.5f;
        float barY = H * 0.60f;
        dl->AddRectFilled({barX, barY + 3.f}, {barX + barW, barY + barH + 3.f}, IM_COL32(0, 0, 0, 110), barH * 0.5f);
        dl->AddRectFilled({barX, barY}, {barX + barW, barY + barH}, IM_COL32(60, 28, 16, 255), barH * 0.5f);
        if (prog > 0.f) {
            float fw = barW * prog;
            if (fw < barH) fw = barH;
            dl->AddRectFilled({barX, barY}, {barX + fw, barY + barH}, IM_COL32(255, 196, 70, 255), barH * 0.5f);
            dl->AddRectFilled({barX + 2.f, barY + 2.f}, {barX + fw - 2.f, barY + barH * 0.5f},
                              IM_COL32(255, 232, 140, 150), barH * 0.5f);
        }
        dl->AddRect({barX, barY}, {barX + barW, barY + barH}, IM_COL32(244, 196, 104, 255), barH * 0.5f, 0, 2.f);

        char load[48];
        snprintf(load, sizeof(load), "Loading  %d%%", (int)(prog * 100.f));
        drawBoldCentered(dl, font, baseSize * 1.25f, W * 0.5f, barY + barH + 14.f * s,
                         IM_COL32(255, 255, 255, 255), load);

        {
            std::string tip = std::string("Tip: ") + kTips[pickTip()];
            float fs = baseSize * 0.85f;
            float maxW = W * 0.74f;
            std::vector<std::string> lines = wrapText(font, fs, tip, maxW);
            float lineH = font->CalcTextSizeA(fs, FLT_MAX, 0.f, "Ag").y * 1.15f;
            float blockH = lineH * (float)lines.size();

            float widest = 0.f;
            for (const std::string& l : lines) {
                float lw = textWidth(font, fs, l.c_str());
                if (lw > widest) widest = lw;
            }

            float padX = 10.f * s;
            float padY = 5.f * s;
            float boxW = widest + padX * 2.f;
            float boxH = blockH + padY * 2.f;
            float bx = (W - boxW) * 0.5f;
            float by = H * 0.775f;
            float br = 8.f * s;

            dl->AddRectFilled({bx, by}, {bx + boxW, by + boxH}, IM_COL32(30, 12, 6, 120), br);
            dl->AddRect({bx, by}, {bx + boxW, by + boxH}, IM_COL32(244, 196, 104, 90), br, 0, 1.f);

            float y = by + padY;
            for (const std::string& l : lines) {
                drawBoldCentered(dl, font, fs, W * 0.5f, y, IM_COL32(255, 255, 255, 255), l.c_str());
                y += lineH;
            }
        }

        drawFooter(dl, font, baseSize, W, H, s);

        ImGui::End();
        ImGui::PopStyleColor();
    }

}
