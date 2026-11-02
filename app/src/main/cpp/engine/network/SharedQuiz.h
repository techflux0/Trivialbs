#pragma once

#include "engine/core/QuizManager.h"
#include <string>
#include <vector>

// Length-prefixed fields keep arbitrary UTF-8 question text, punctuation and
// delimiters intact when the authoritative set is stored in Photon room data.
namespace SharedQuiz {

inline void appendField(std::string& out, const std::string& value) {
    out += std::to_string(value.size());
    out += ':';
    out += value;
}

inline std::string serialize(const std::vector<QuizQuestionData>& questions) {
    std::string out = "TRIVIA1|" + std::to_string(questions.size()) + '|';
    for (const auto& q : questions) {
        appendField(out, q.id);
        appendField(out, q.categoryId);
        appendField(out, q.text);
        for (const auto& option : q.options) appendField(out, option);
        appendField(out, std::to_string(q.correctIndex));
        appendField(out, q.explanation);
        appendField(out, q.hint);
    }
    return out;
}

inline bool readField(const std::string& data, size_t& pos, std::string& value) {
    const size_t colon = data.find(':', pos);
    if (colon == std::string::npos) return false;
    size_t length = 0;
    try {
        length = static_cast<size_t>(std::stoull(data.substr(pos, colon - pos)));
    } catch (...) {
        return false;
    }
    pos = colon + 1;
    if (length > data.size() - pos) return false;
    value.assign(data, pos, length);
    pos += length;
    return true;
}

inline bool deserialize(const std::string& data, std::vector<QuizQuestionData>& questions) {
    questions.clear();
    if (data.compare(0, 8, "TRIVIA1|") != 0) return false;
    size_t pos = 8;
    const size_t end = data.find('|', pos);
    if (end == std::string::npos) return false;
    size_t count = 0;
    try {
        count = static_cast<size_t>(std::stoull(data.substr(pos, end - pos)));
    } catch (...) {
        return false;
    }
    if (count == 0 || count > 100) return false;
    pos = end + 1;
    questions.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        QuizQuestionData q;
        std::string correct;
        if (!readField(data, pos, q.id) || !readField(data, pos, q.categoryId) ||
            !readField(data, pos, q.text)) return questions.clear(), false;
        for (auto& option : q.options)
            if (!readField(data, pos, option)) return questions.clear(), false;
        if (!readField(data, pos, correct) || !readField(data, pos, q.explanation) ||
            !readField(data, pos, q.hint)) return questions.clear(), false;
        try {
            q.correctIndex = std::stoi(correct);
        } catch (...) {
            questions.clear();
            return false;
        }
        if (q.correctIndex < 0 || q.correctIndex > 3) {
            questions.clear();
            return false;
        }
        questions.push_back(std::move(q));
    }
    if (pos != data.size()) {
        questions.clear();
        return false;
    }
    return true;
}

} // namespace SharedQuiz
