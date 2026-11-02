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
    // The callback receives true for the left button and false for the right.
    void showChoiceNotice(const std::string& title, const std::string& message,
                          const std::string& leftButtonLabel,
                          const std::string& rightButtonLabel,
                          std::function<void(bool)> callback);
    void dismiss();

    bool isVisible() const { return _visible; }
    std::string render();

private:
    bool _visible = false;
    std::string _title;
    std::string _message;
    std::string _confirmLabel = "Exit";
    std::string _cancelLabel = "Cancel";
    bool _singleButton = false;
    bool _choiceNotice = false;
    bool _confirmButtonBlue = false;
    bool _confirmButtonGreen = false;
    std::function<void(bool)> _callback;
};
