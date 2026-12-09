#include "ConfirmationDialog.h"

#include "engine/core/ImGuiManager.h"
#include "engine/imgui/imgui.h"
#include "engine/utils/AssetManager.h"
#include "engine/ui/LottieLoader.h"
#include "PopupMotion.h"
#include "UIFonts.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

void ConfirmationDialog::show(const std::string& title, const std::string& message,
                              std::function<void(bool)> callback,
                              const std::string& confirmLabel,
                              const std::string& cancelLabel) {
    _visible = true;
    _isClosing = false;
    _animProgress = 0.f;
    _press[0] = _press[1] = 0.f;
    _title = title;
    _message = message;
    _confirmLabel = confirmLabel;
    _cancelLabel = cancelLabel;
    _singleButton = false;
    _loading = false;
    _choiceNotice = false;
    _confirmButtonBlue = false;
    _confirmButtonGreen = false;
    _progressMode = false;
    _progressLabel.clear();
    _callback = std::move(callback);
    _cancelCallback = nullptr;
}

void ConfirmationDialog::showNotice(const std::string& title, const std::string& message,
                                    const std::string& buttonLabel,
                                    std::function<void(bool)> callback) {
    _visible = true;
    _isClosing = false;
    _animProgress = 0.f;
    _press[0] = _press[1] = 0.f;
    _title = title;
    _message = message;
    _confirmLabel = buttonLabel;
    _cancelLabel.clear();
    _singleButton = true;
    _loading = false;
    _choiceNotice = false;
    _confirmButtonBlue = false;
    _confirmButtonGreen = false;
    _progressMode = false;
    _progressLabel.clear();
    _callback = std::move(callback);
    _cancelCallback = nullptr;
}

void ConfirmationDialog::showProgress(const std::string& title, const std::string& message,
                                      float progress, const std::string& progressLabel,
                                      const std::string& buttonLabel) {
    _visible = true;
    _isClosing = false;
    _animProgress = 0.f;
    _press[0] = _press[1] = 0.f;
    _title = title;
    _message = message;
    _confirmLabel = buttonLabel;
    _cancelLabel.clear();
    _singleButton = true;
    _loading = false;
    _choiceNotice = false;
    _confirmButtonBlue = false;
    _confirmButtonGreen = false;
    _progressMode = true;
    _progress = std::clamp(progress, 0.f, 1.f);
    _progressLabel = progressLabel;
    _callback = nullptr;
    _cancelCallback = nullptr;
}

void ConfirmationDialog::showLoading(const std::string& title, const std::string& message,
                                     const std::string& cancelLabel,
                                     std::function<void()> onCancel) {
    _visible = true;
    _isClosing = false;
    _animProgress = 0.f;
    _press[0] = _press[1] = 0.f;
    _title = title;
    _message = message;
    _confirmLabel = cancelLabel;
    _cancelLabel.clear();
    _singleButton = true;
    _loading = true;
    _choiceNotice = false;
    _confirmButtonBlue = false;
    _confirmButtonGreen = false;
    _progressMode = false;
    _progressLabel.clear();
    _callback = nullptr;
    _cancelCallback = std::move(onCancel);
}

void ConfirmationDialog::showChoiceNotice(const std::string& title, const std::string& message,
                                          const std::string& leftButtonLabel,
                                          const std::string& rightButtonLabel,
                                          std::function<void(bool)> callback) {
    _visible = true;
    _isClosing = false;
    _animProgress = 0.f;
    _press[0] = _press[1] = 0.f;
    _title = title;
    _message = message;
    _cancelLabel = leftButtonLabel;
    _confirmLabel = rightButtonLabel;
    _singleButton = false;
    _loading = false;
    _choiceNotice = true;
    _confirmButtonBlue = true;
    _confirmButtonGreen = true;
    _progressMode = false;
    _progressLabel.clear();
    _callback = std::move(callback);
    _cancelCallback = nullptr;
}

void ConfirmationDialog::dismiss() {
    if (!_visible) return;
    _isClosing = true;
    _callback = nullptr;
    _cancelCallback = nullptr;
}

void ConfirmationDialog::finishClose() {
    _visible = false;
    _isClosing = false;
    _title.clear();
    _message.clear();
    _confirmLabel = "Exit";
    _cancelLabel = "Cancel";
    _singleButton = false;
    _loading = false;
    _choiceNotice = false;
    _confirmButtonBlue = false;
    _confirmButtonGreen = false;
    _progressMode = false;
    _progressLabel.clear();
    _cancelCallback = nullptr;
}

namespace {

struct BtnPalette { ImU32 face, lip, hi; };

BtnPalette paletteBlue()  { return {IM_COL32(52, 152, 219, 255), IM_COL32(30, 100, 160, 255), IM_COL32(120, 200, 250, 255)}; }
BtnPalette paletteGreen() { return {IM_COL32(46, 204, 113, 255), IM_COL32(24, 140, 74, 255),  IM_COL32(130, 235, 170, 255)}; }
BtnPalette paletteRed()   { return {IM_COL32(231, 76, 60, 255),  IM_COL32(150, 40, 30, 255),  IM_COL32(255, 140, 125, 255)}; }

inline ImU32 withAlpha(ImU32 col, float a) {
    const int al = static_cast<int>(((col >> IM_COL32_A_SHIFT) & 0xFF) * PopupMotion::clamp01(a));
    return (col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(al) << IM_COL32_A_SHIFT);
}

// Greedy word-wrap using an explicit font + pixel size (no window font state).
std::vector<std::string> wrapText(ImFont* font, float sizePx, const std::string& text, float maxW) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        const std::string para = text.substr(start, end - start);
        if (para.empty()) {
            lines.emplace_back();
        } else {
            std::string line;
            size_t p = 0;
            while (p < para.size()) {
                size_t sp = para.find(' ', p);
                if (sp == std::string::npos) sp = para.size();
                const std::string word = para.substr(p, sp - p);
                const std::string trial = line.empty() ? word : line + " " + word;
                if (!line.empty() &&
                    font->CalcTextSizeA(sizePx, FLT_MAX, 0.f, trial.c_str()).x > maxW) {
                    lines.push_back(line);
                    line = word;
                } else {
                    line = trial;
                }
                p = sp + 1;
            }
            if (!line.empty()) lines.push_back(line);
        }
        if (end == text.size()) break;
        start = end + 1;
    }
    return lines;
}

} // namespace

std::string ConfirmationDialog::render() {
    if (!_visible) return "";

    ImGuiIO& io = ImGui::GetIO();
    const float frameDt = std::min(std::max(io.DeltaTime, 0.f), 0.05f);

    // Advance the pop animation with the real GL frame delta.
    if (_isClosing) {
        _animProgress = std::max(0.f, _animProgress - frameDt * PopupMotion::kCloseSpeed);
        if (_animProgress <= 0.f) { finishClose(); return ""; }
    } else {
        _animProgress = std::min(1.f, _animProgress + frameDt * PopupMotion::kOpenSpeed);
    }

    const ImVec2 display = io.DisplaySize;
    const float  s       = UIFonts::scale();
    const float  sc      = PopupMotion::scale(_animProgress, _isClosing);
    const float  a       = PopupMotion::alpha(_animProgress, _isClosing);

    ImFont* titleFont = UIFonts::subtitle();
    ImFont* bodyFont  = UIFonts::body();
    ImFont* btnFont   = UIFonts::heading();
    const float titlePx = UIFonts::px(UIFonts::kSubtitle);
    const float bodyPx  = UIFonts::px(UIFonts::kBody);
    const float btnPx   = UIFonts::px(UIFonts::kHeading);
    const float captionPx = UIFonts::px(UIFonts::kButton);

    // ── Layout in real pixels, derived from the (constant) font sizes ────────
    const float panelW   = std::min(display.x * 0.92f, 640.f * s);
    const float pad      = 24.f * s;
    const float titleH   = 74.f * s;
    const float textW    = panelW - pad * 2.f - 28.f * s;
    const std::vector<std::string> lines = wrapText(bodyFont, bodyPx, _message, textW);
    const float lineH    = bodyPx * 1.28f;
    float msgH           = std::max(lineH * static_cast<float>(lines.size()), 40.f * s);
    if (_loading)      msgH += 96.f * s;      // room for the spinner
    if (_progressMode) msgH += 62.f * s;      // room for the bar + label
    const float insetPad = 18.f * s;
    const float insetH   = msgH + insetPad * 2.f;
    const float btnH     = 60.f * s;
    const float btnW     = std::min(220.f * s, (panelW - pad * 2.f - 22.f * s) * 0.5f);
    const float btnGap   = 22.f * s;
    const float lipDepth = 6.f * s;
    const float panelH   = std::min(titleH + insetH + pad * 0.9f + btnH + lipDepth + pad,
                                    display.y * 0.94f);

    const ImVec2 center(display.x * 0.5f,
                        display.y * 0.5f + PopupMotion::slideY(_animProgress, 18.f * s));
    // Geometry scales about the centre; text keeps its constant pixel size.
    const float w = panelW * sc, h = panelH * sc;
    const ImVec2 pMin(center.x - w * 0.5f, center.y - h * 0.5f);
    const ImVec2 pMax(center.x + w * 0.5f, center.y + h * 0.5f);
    auto scaled = [&](float px, float py) {   // panel-local (unscaled) -> screen
        return ImVec2(center.x + (px - panelW * 0.5f) * sc, center.y + (py - panelH * 0.5f) * sc);
    };

    // Dimmed backdrop (fades with the panel).
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    bg->AddRectFilled(ImVec2(0, 0), display,
                      IM_COL32(0, 0, 0, static_cast<int>(190.f * PopupMotion::easeOutCubic(_animProgress))));

    // Soft layered drop shadow.
    for (int i = 6; i >= 1; --i) {
        const float grow = i * 5.f * s;
        bg->AddRectFilled(ImVec2(pMin.x - grow, pMin.y - grow + 10.f * s),
                          ImVec2(pMax.x + grow, pMax.y + grow + 10.f * s),
                          IM_COL32(0, 0, 0, static_cast<int>(a * (34 - i * 4))),
                          14.f * s + grow);
    }

    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(display, ImGuiCond_Always);
    constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);

    std::string audio;
    ImGui::Begin("##confirm_dialog", nullptr, flags);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    const float round = 16.f * s * sc;

    // Panel body + border + top sheen.
    dl->AddRectFilled(pMin, pMax, withAlpha(IM_COL32(163, 81, 37, 255), a), round);
    dl->AddRectFilled(pMin, ImVec2(pMax.x, pMin.y + titleH * sc),
                      withAlpha(IM_COL32(190, 100, 48, 255), a), round, ImDrawFlags_RoundCornersTop);
    dl->AddRect(pMin, pMax, withAlpha(IM_COL32(110, 50, 20, 255), a), round, 0, 3.f * s);
    dl->AddRect(ImVec2(pMin.x + 5.f * s, pMin.y + 5.f * s), ImVec2(pMax.x - 5.f * s, pMax.y - 5.f * s),
                withAlpha(IM_COL32(230, 150, 90, 90), a), round - 3.f * s, 0, 1.5f * s);

    // Title (centered in the header band).
    {
        const ImVec2 ts = titleFont->CalcTextSizeA(titlePx, FLT_MAX, 0.f, _title.c_str());
        const ImVec2 tp = scaled((panelW - ts.x) * 0.5f, (titleH - ts.y) * 0.5f);
        dl->AddText(titleFont, titlePx, ImVec2(tp.x + 1.5f * s, tp.y + 2.5f * s),
                    withAlpha(IM_COL32(0, 0, 0, 140), a), _title.c_str());
        dl->AddText(titleFont, titlePx, tp, withAlpha(IM_COL32(255, 255, 255, 255), a), _title.c_str());
    }

    // Inset message well.
    const ImVec2 wellMin = scaled(pad, titleH);
    const ImVec2 wellMax = scaled(panelW - pad, titleH + insetH);
    dl->AddRectFilled(wellMin, wellMax, withAlpha(IM_COL32(112, 58, 32, 255), a), 8.f * s * sc);
    dl->AddRect(wellMin, wellMax, withAlpha(IM_COL32(86, 42, 22, 255), a), 8.f * s * sc, 0, 1.5f * s);

    // Message text (+ spinner / progress when those modes are active).
    float y = titleH + insetPad;
    if (_loading) {
        const float spinner = 76.f * s;
        const ImVec2 sp = scaled((panelW - spinner) * 0.5f, y);
        const auto cmds = LottieLoader::getInstance().getRenderCommands(sp.x, sp.y, spinner * sc, spinner * sc);
        for (const RenderCommand& cmd : cmds) {
            if (cmd.type != RenderCommand::RECT) continue;
            dl->AddRectFilled(ImVec2(cmd.x, cmd.y), ImVec2(cmd.x + cmd.w, cmd.y + cmd.h),
                              withAlpha(cmd.color, a), static_cast<float>(cmd.cornerRadius));
        }
        y += 96.f * s;
    }
    for (const std::string& l : lines) {
        if (!l.empty()) {
            const ImVec2 ts = bodyFont->CalcTextSizeA(bodyPx, FLT_MAX, 0.f, l.c_str());
            const ImVec2 lp = scaled((panelW - ts.x) * 0.5f, y);
            dl->AddText(bodyFont, bodyPx, ImVec2(lp.x + 1.f * s, lp.y + 2.f * s),
                        withAlpha(IM_COL32(0, 0, 0, 120), a), l.c_str());
            dl->AddText(bodyFont, bodyPx, lp, withAlpha(IM_COL32(255, 255, 255, 255), a), l.c_str());
        }
        y += lineH;
    }
    if (_progressMode) {
        const float barW = (panelW - pad * 2.f) * 0.78f;
        const float barH = std::max(10.f * s, 12.f);
        const ImVec2 b0 = scaled((panelW - barW) * 0.5f, y + 8.f * s);
        const ImVec2 b1 = scaled((panelW + barW) * 0.5f, y + 8.f * s + barH);
        dl->AddRectFilled(b0, b1, withAlpha(IM_COL32(70, 36, 20, 255), a), barH);
        const float fillW = (b1.x - b0.x) * _progress;
        if (fillW > 1.f)
            dl->AddRectFilled(b0, ImVec2(b0.x + fillW, b1.y), withAlpha(IM_COL32(255, 205, 72, 255), a), barH);
        const ImVec2 ls = bodyFont->CalcTextSizeA(captionPx, FLT_MAX, 0.f, _progressLabel.c_str());
        const ImVec2 lp = scaled((panelW - ls.x) * 0.5f, y + 8.f * s + barH + 10.f * s);
        dl->AddText(bodyFont, captionPx, lp, withAlpha(IM_COL32(255, 231, 190, 255), a), _progressLabel.c_str());
    }

    // ── Buttons: chunky, squash on press, activate on release ────────────────
    const float btnY = titleH + insetH + pad * 0.9f;
    const bool  inputReady = !_isClosing && _animProgress > 0.55f;

    auto drawButton = [&](int slot, float bx, const std::string& label, BtnPalette pal) -> bool {
        const ImVec2 a0 = scaled(bx, btnY);
        const ImVec2 a1 = scaled(bx + btnW, btnY + btnH);
        ImGui::SetCursorScreenPos(a0);
        ImGui::PushID(slot);
        const bool released = ImGui::InvisibleButton("##btn", ImVec2(a1.x - a0.x, a1.y - a0.y));
        const bool clicked = inputReady && released;
        const bool down    = inputReady && ImGui::IsItemActive();
        ImGui::PopID();

        _press[slot] = PopupMotion::approach(_press[slot], down ? 1.f : 0.f, frameDt, 22.f);
        const float squash = 1.f - 0.07f * _press[slot];
        const ImVec2 c((a0.x + a1.x) * 0.5f, (a0.y + a1.y) * 0.5f);
        const float bw = (a1.x - a0.x) * squash, bh = (a1.y - a0.y) * squash;
        const float lip = lipDepth * sc * (1.f - 0.6f * _press[slot]);
        const float drop = lipDepth * sc * 0.6f * _press[slot];
        const ImVec2 f0(c.x - bw * 0.5f, c.y - bh * 0.5f + drop);
        const ImVec2 f1(c.x + bw * 0.5f, c.y + bh * 0.5f + drop);
        const float r = 14.f * s * sc;

        dl->AddRectFilled(ImVec2(f0.x, f0.y + lip), ImVec2(f1.x, f1.y + lip), withAlpha(pal.lip, a), r);
        dl->AddRectFilled(f0, f1, withAlpha(pal.face, a), r);
        dl->AddRectFilled(ImVec2(f0.x + 3.f * s, f0.y + 3.f * s), ImVec2(f1.x - 3.f * s, (f0.y + f1.y) * 0.5f),
                          withAlpha(IM_COL32(255, 255, 255, 46), a), r - 3.f * s, ImDrawFlags_RoundCornersTop);
        dl->AddRect(f0, f1, withAlpha(pal.hi, a * 0.55f), r, 0, 1.5f * s);

        const ImVec2 ts = btnFont->CalcTextSizeA(btnPx, FLT_MAX, 0.f, label.c_str());
        const ImVec2 tp(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f + drop);
        dl->AddText(btnFont, btnPx, ImVec2(tp.x + 1.f * s, tp.y + 2.f * s), withAlpha(IM_COL32(0, 0, 0, 110), a), label.c_str());
        dl->AddText(btnFont, btnPx, tp, withAlpha(IM_COL32(255, 255, 255, 255), a), label.c_str());
        return clicked;
    };

    if (!_singleButton) {
        const float leftX = (panelW - btnW * 2.f - btnGap) * 0.5f;
        if (drawButton(0, leftX, _cancelLabel, paletteBlue()) && !_isClosing) {
            auto callback = _callback;
            const bool selected = _choiceNotice;
            dismiss();
            if (callback) callback(selected);
            audio = AssetManager::getAudioPath("audios/click.mp3");
        }
        BtnPalette pal = _confirmButtonGreen ? paletteGreen()
                       : (_confirmButtonBlue ? paletteBlue() : paletteRed());
        if (drawButton(1, leftX + btnW + btnGap, _confirmLabel, pal) && !_isClosing) {
            auto callback = _callback;
            const bool selected = !_choiceNotice;
            dismiss();
            if (callback) callback(selected);
            audio = AssetManager::getAudioPath("audios/click.mp3");
        }
    } else {
        if (drawButton(1, (panelW - btnW) * 0.5f, _confirmLabel, paletteBlue()) && !_isClosing) {
            if (_loading) {
                auto cancel = _cancelCallback;
                dismiss();
                if (cancel) cancel();
            } else {
                auto callback = _callback;
                dismiss();
                if (callback) callback(true);
            }
            audio = AssetManager::getAudioPath("audios/click.mp3");
        }
    }

    ImGui::End();
    ImGui::PopStyleVar(2);
    return audio;
}
