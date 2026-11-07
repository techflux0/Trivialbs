#include "ConfirmationDialog.h"

#include "engine/core/ImGuiManager.h"
#include "engine/imgui/imgui.h"
#include "engine/utils/AssetManager.h"
#include "engine/ui/LottieLoader.h"
#include "PopupMotion.h"

#include <algorithm>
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

void ConfirmationDialog::update(float dt) {
    if (!_visible) return;
    const float step = std::max(0.f, dt) * 7.f;
    if (_isClosing) {
        _animProgress = std::max(0.f, _animProgress - step);
        if (_animProgress <= 0.f) {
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
    } else {
        _animProgress = std::min(1.f, _animProgress + step);
    }
}

std::string ConfirmationDialog::render() {
    if (!_visible) return "";

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float scale = PopupMotion::scale(_animProgress);
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    bg->AddRectFilled(ImVec2(0, 0), display,
                       IM_COL32(0, 0, 0, static_cast<int>(185.f * PopupMotion::easeOutCubic(_animProgress))));

    const float dialogW = std::min(display.x * 0.72f, display.y * 0.90f) * scale;

    const float titleH = dialogW * 0.15f;
    const float textH = dialogW * 0.45f;
    const float sectionGap = dialogW * 0.03f;
    const float buttonW = dialogW * 0.34f;
    const float buttonH = dialogW * 0.11f;
    const float gap = dialogW * 0.056f;
    const float bottomPad = dialogW * 0.04f;

    const float insetL = dialogW * 0.054f;
    const float insetR = dialogW * 0.946f;
    const float insetT = titleH;
    const float insetB = insetT + textH;
    const float buttonY = insetB + sectionGap;
    const float dialogH = buttonY + buttonH + bottomPad;

    const ImVec2 pos((display.x - dialogW) * 0.5f,
                     (display.y - dialogH) * 0.5f + PopupMotion::slideY(_animProgress, display.y * 0.025f));

    constexpr float rounding = 10.f;
    const float shadowOffset = dialogH * 0.02f;
    for (int i = 4; i >= 1; --i) {
        const float grow = static_cast<float>(i) * 5.f;
        const int alpha = 26 - i * 4;
        bg->AddRectFilled(
                ImVec2(pos.x - grow, pos.y - grow + shadowOffset),
                ImVec2(pos.x + dialogW + grow, pos.y + dialogH + grow + shadowOffset),
                IM_COL32(0, 0, 0, alpha), rounding + grow);
    }

    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(dialogW, dialogH), ImGuiCond_Always);
    constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(163, 81, 37, 255));
    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(120, 56, 24, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, rounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 3.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 18.f);

    auto wrapLines = [](const std::string& text, float maxW) {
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
                    if (!line.empty() && ImGui::CalcTextSize(trial.c_str()).x > maxW) {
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
    };

    auto drawBoldText = [](ImDrawList* dl, ImVec2 p, const char* text, ImU32 col) {
        dl->AddText(ImVec2(p.x + 1.f, p.y + 2.f), IM_COL32(0, 0, 0, 120), text);
        dl->AddText(p, col, text);
        dl->AddText(ImVec2(p.x + 0.8f, p.y), col, text);
    };

    std::string audio;
    ImGui::Begin("##confirm_dialog", nullptr, flags);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos();

    drawList->AddRect(ImVec2(wp.x + 4.f, wp.y + 4.f),
                      ImVec2(wp.x + dialogW - 4.f, wp.y + dialogH - 4.f),
                      IM_COL32(205, 120, 65, 110), rounding - 3.f, 0, 1.5f);

    drawList->AddRectFilled(ImVec2(wp.x + insetL, wp.y + insetT),
                            ImVec2(wp.x + insetR, wp.y + insetB),
                            IM_COL32(112, 58, 32, 255), 4.f);
    drawList->AddRect(ImVec2(wp.x + insetL, wp.y + insetT),
                      ImVec2(wp.x + insetR, wp.y + insetB),
                      IM_COL32(86, 42, 22, 255), 4.f, 0, 1.5f);

    ImGui::SetWindowFontScale(1.3f * scale);
    {
        const ImVec2 ts = ImGui::CalcTextSize(_title.c_str());
        drawBoldText(drawList,
                     ImVec2(wp.x + (dialogW - ts.x) * 0.5f,
                            wp.y + (insetT - ts.y) * 0.5f),
                     _title.c_str(), IM_COL32(255, 255, 255, 255));
    }

    if (_loading) {
        const float spinnerSize = std::min(dialogW * 0.22f, textH * 0.38f);
        const float spinnerX = wp.x + (dialogW - spinnerSize) * 0.5f;
        const float spinnerY = wp.y + insetT + textH * 0.06f;
        const auto spinner = LottieLoader::getInstance().getRenderCommands(
                spinnerX, spinnerY, spinnerSize, spinnerSize);
        for (const RenderCommand& cmd : spinner) {
            if (cmd.type != RenderCommand::RECT) continue;
            if (cmd.shadow) {
                drawList->AddRectFilled(
                        ImVec2(cmd.x + cmd.shadowDx, cmd.y + cmd.shadowDy),
                        ImVec2(cmd.x + cmd.shadowDx + cmd.w, cmd.y + cmd.shadowDy + cmd.h),
                        cmd.shadowColor,
                        static_cast<float>(cmd.cornerRadius) + cmd.shadowBlur * 0.12f);
            }
            drawList->AddRectFilled(ImVec2(cmd.x, cmd.y), ImVec2(cmd.x + cmd.w, cmd.y + cmd.h),
                                    cmd.color, static_cast<float>(cmd.cornerRadius));
        }
    }

    ImGui::SetWindowFontScale(1.15f * scale);
    {
        const float maxW = (insetR - insetL) * 0.84f;
        const std::vector<std::string> lines = wrapLines(_message, maxW);
        const float lineH = ImGui::GetTextLineHeight() * 1.2f;
        const float blockH = lineH * static_cast<float>(lines.size());
        const float messageAreaH = _progressMode ? textH * 0.62f : (insetB - insetT);
        float y = _loading
                  ? wp.y + insetT + textH * 0.58f + (textH * 0.36f - blockH) * 0.5f
                  : wp.y + insetT + (messageAreaH - blockH) * 0.5f;
        for (const std::string& l : lines) {
            if (!l.empty()) {
                const ImVec2 ts = ImGui::CalcTextSize(l.c_str());
                drawBoldText(drawList, ImVec2(wp.x + (dialogW - ts.x) * 0.5f, y),
                             l.c_str(), IM_COL32(255, 255, 255, 255));
            }
            y += lineH;
        }

        if (_progressMode) {
            const float barX = wp.x + dialogW * 0.14f;
            const float barW = dialogW * 0.72f;
            const float barH = std::max(8.f, dialogW * 0.025f);
            const float barY = wp.y + insetT + textH * 0.70f;
            const float radius = barH * 0.5f;
            drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW, barY + barH),
                                    IM_COL32(70, 36, 20, 255), radius);
            const float fillW = barW * _progress;
            if (fillW > 0.f) {
                drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + fillW, barY + barH),
                                        IM_COL32(255, 205, 72, 255), radius);
            }
            ImGui::SetWindowFontScale(0.95f * scale);
            const ImVec2 labelSize = ImGui::CalcTextSize(_progressLabel.c_str());
            drawBoldText(drawList,
                         ImVec2(wp.x + (dialogW - labelSize.x) * 0.5f,
                                barY + barH + textH * 0.055f),
                         _progressLabel.c_str(), IM_COL32(255, 231, 190, 255));
        }
    }
    ImGui::SetWindowFontScale(1.f);

    ImGui::SetCursorPos(ImVec2(_singleButton ? (dialogW - buttonW) * 0.5f
                                             : (dialogW - buttonW * 2.f - gap) * 0.5f,
                               buttonY));

    auto drawButtonShadow = [&](ImVec2 size) {
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        const float offset = size.y * 0.16f;
        for (int i = 3; i >= 1; --i) {
            const float grow = static_cast<float>(i) * 2.5f;
            const int alpha = 70 - i * 18;
            drawList->AddRectFilled(
                    ImVec2(cursor.x - grow, cursor.y + offset),
                    ImVec2(cursor.x + size.x + grow, cursor.y + size.y + offset + grow),
                    IM_COL32(0, 0, 0, alpha), 18.f + grow);
        }
    };

    if (!_singleButton) {
        drawButtonShadow(ImVec2(buttonW, buttonH));
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(52, 152, 219, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(72, 172, 239, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(32, 132, 199, 255));
        if (ImGui::Button(_cancelLabel.c_str(), ImVec2(buttonW, buttonH)) && !_isClosing) {
            auto callback = _callback;
            const bool selected = _choiceNotice;
            dismiss();
            if (callback) callback(selected);
            audio = AssetManager::getAudioPath("audios/click.mp3");
        }
        ImGui::PopStyleColor(3);
        ImGui::SameLine(0.f, gap);
    }

    drawButtonShadow(ImVec2(buttonW, buttonH));
    if (_confirmButtonGreen) {
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(46, 204, 113, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(66, 224, 133, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(36, 184, 93, 255));
    } else if (_singleButton || _confirmButtonBlue) {
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(52, 152, 219, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(72, 172, 239, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(32, 132, 199, 255));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(231, 76, 60, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(241, 96, 80, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(211, 56, 40, 255));
    }
    if (ImGui::Button(_confirmLabel.c_str(), ImVec2(buttonW, buttonH)) && !_isClosing) {
        if (_loading) {
            auto cancel = _cancelCallback;
            dismiss();
            if (cancel) cancel();
        } else {
            auto callback = _callback;
            const bool selected = !_choiceNotice;
            dismiss();
            if (callback) callback(selected);
        }
        audio = AssetManager::getAudioPath("audios/click.mp3");
    }
    ImGui::PopStyleColor(3);

    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);

    return audio;
}
