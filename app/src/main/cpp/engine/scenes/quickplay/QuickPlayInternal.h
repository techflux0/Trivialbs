#pragma once

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace QuickPlayDetail {

inline std::vector<std::string> wrapText(const std::string& text, float fontSize, float maxWidth) {
    std::vector<std::string> lines;
    if (text.empty()) {
        lines.emplace_back();
        return lines;
    }
    if (maxWidth <= 0.f || fontSize <= 0.f) {
        lines.push_back(text);
        return lines;
    }

    const int maxChars = std::max(4, static_cast<int>(maxWidth / (fontSize * 0.52f)));
    size_t start = 0;
    while (start < text.size()) {
        if (static_cast<int>(text.size() - start) <= maxChars) {
            lines.push_back(text.substr(start));
            break;
        }
        const size_t breakAt = start + maxChars;
        const size_t space = text.rfind(' ', breakAt);
        if (space == std::string::npos || space <= start) {
            lines.push_back(text.substr(start, maxChars));
            start += maxChars;
        } else {
            lines.push_back(text.substr(start, space - start));
            start = space + 1;
        }
    }
    if (lines.empty()) lines.push_back(text);
    return lines;
}

inline std::string fallbackGuestName(int playerNr) {
    return "Player " + std::to_string(std::max(1, std::abs(playerNr)));
}

} // namespace QuickPlayDetail

namespace QuickPlayEvent {
constexpr nByte START_GAME = 51;
constexpr nByte QUESTION = 52;
constexpr nByte ANSWER = 53;
constexpr nByte RESULT = 54;
constexpr nByte NEXT_QUESTION = 55;
} // namespace QuickPlayEvent
