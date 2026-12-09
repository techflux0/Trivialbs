#pragma once

#include <functional>
#include <string>

class ConfirmationDialog {
public:
    void show(const std::string& title, const std::string& message,
              std::function<void(bool)> callback,
              const std::string& confirmLabel = "Exit",
              const std::string& cancelLabel = "Cancel");
    void showNotice(const std::string& title, const std::string& message,
                    const std::string& buttonLabel,
                    std::function<void(bool)> callback);
    void showProgress(const std::string& title, const std::string& message,
                      float progress, const std::string& progressLabel,
                      const std::string& buttonLabel = "Close");
    void showLoading(const std::string& title, const std::string& message,
                     const std::string& cancelLabel,
                     std::function<void()> onCancel);
    // The callback receives true for the left button and false for the right.
    void showChoiceNotice(const std::string& title, const std::string& message,
                          const std::string& leftButtonLabel,
                          const std::string& rightButtonLabel,
                          std::function<void(bool)> callback);
    void dismiss();
    // Kept for API compatibility. The open/close animation is advanced inside
    // render() with the GL frame delta so it is not tied to the Canvas thread.
    void update(float) {}

    bool isVisible() const { return _visible; }
    std::string render();

private:
    bool _visible = false;
    bool _isClosing = false;
    float _animProgress = 0.f;
    std::string _title;
    std::string _message;
    std::string _confirmLabel = "Exit";
    std::string _cancelLabel = "Cancel";
    bool _singleButton = false;
    bool _loading = false;
    bool _choiceNotice = false;
    bool _confirmButtonBlue = false;
    bool _confirmButtonGreen = false;
    bool _progressMode = false;
    float _progress = 0.f;
    std::string _progressLabel;
    std::function<void(bool)> _callback;
    std::function<void()> _cancelCallback;
    float _press[2] = {0.f, 0.f};   // smoothed pressed state of left/right button
    void finishClose();
};
