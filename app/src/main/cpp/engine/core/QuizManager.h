//
// Created by Flux on 10/06/2026.
//

#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <algorithm>
#include <random>
#include <chrono>

struct QuizQuestionData {
    std::string id;
    std::string categoryId;
    std::string text;
    std::string options[4];
    int         correctIndex = 0;
    std::string explanation;
    std::string hint;
};

class QuizManager {
public:
    static QuizManager& getInstance() {
        static QuizManager inst;
        return inst;
    }


    void clear() {
        std::lock_guard<std::mutex> g(_m);
        _categories.clear();
        _allQuestions.clear();
        _isLoaded = false;
        _lastError.clear();
    }

    void addQuestion(const std::string& catId, const std::string& qId,
                     const std::string& text,
                     const std::string& opt0, const std::string& opt1,
                     const std::string& opt2, const std::string& opt3,
                     int correctIndex,
                     const std::string& explanation, const std::string& hint) {
        std::lock_guard<std::mutex> g(_m);
        QuizQuestionData q;
        q.id           = qId;
        q.categoryId   = catId;
        q.text         = text;
        q.options[0]   = opt0;
        q.options[1]   = opt1;
        q.options[2]   = opt2;
        q.options[3]   = opt3;
        q.correctIndex = correctIndex;
        q.explanation  = explanation;
        q.hint         = hint;
        _categories[catId].push_back(q);
        _allQuestions.push_back(q);
    }

    void setLoaded(bool loaded) {
        std::lock_guard<std::mutex> g(_m);
        _isLoaded = loaded;
        if (loaded) _lastError.clear();
    }

    void setError(const std::string& err) {
        std::lock_guard<std::mutex> g(_m);
        _lastError = err;
    }


    bool isLoaded()  const { std::lock_guard<std::mutex> g(_m); return _isLoaded;        }
    bool hasData()   const { std::lock_guard<std::mutex> g(_m); return !_allQuestions.empty(); }
    std::string getError() const { std::lock_guard<std::mutex> g(_m); return _lastError; }

    /** Returns a random sample (up to `count`) from a specific category.
     *  Falls back to the full pool if the category has fewer than `count` questions. */
    std::vector<QuizQuestionData> getQuestionsForCategory(
            const std::string& catId, int count = 10) const {
        std::lock_guard<std::mutex> g(_m);
        const std::vector<QuizQuestionData>* pool = nullptr;
        if (!catId.empty()) {
            auto it = _categories.find(catId);
            if (it != _categories.end() && !it->second.empty())
                pool = &it->second;
        }
        if (!pool || pool->empty()) pool = &_allQuestions;
        if (pool->empty()) return {};

        std::vector<QuizQuestionData> sample = *pool;
        unsigned seed = static_cast<unsigned>(
                std::chrono::steady_clock::now().time_since_epoch().count());
        std::shuffle(sample.begin(), sample.end(), std::default_random_engine(seed));
        if ((int)sample.size() > count) sample.resize(count);
        return sample;
    }

    /** Returns all questions across all categories (shuffled). */
    std::vector<QuizQuestionData> getRandomQuestions(int count = 15) const {
        return getQuestionsForCategory("", count);
    }

    std::vector<QuizQuestionData> getOrderedQuestions(int count = 15) const {
        std::lock_guard<std::mutex> g(_m);
        std::vector<QuizQuestionData> ordered = _allQuestions;
        std::sort(ordered.begin(), ordered.end(),
                  [](const QuizQuestionData& a, const QuizQuestionData& b) {
                      if (a.categoryId != b.categoryId) return a.categoryId < b.categoryId;
                      if (a.id != b.id) return a.id < b.id;
                      return a.text < b.text;
                  });
        if ((int)ordered.size() > count) ordered.resize(count);
        return ordered;
    }

    std::vector<std::string> getCategoryIds() const {
        std::lock_guard<std::mutex> g(_m);
        std::vector<std::string> ids;
        ids.reserve(_categories.size());
        for (const auto& kv : _categories) ids.push_back(kv.first);
        return ids;
    }

    /** Categories in a stable ascending order. Networked clients use the index
     *  into this list to agree on the host's chosen category (a single int). */
    std::vector<std::string> getSortedCategoryIds() const {
        std::lock_guard<std::mutex> g(_m);
        std::vector<std::string> ids;
        ids.reserve(_categories.size());
        for (const auto& kv : _categories)
            if (!kv.second.empty()) ids.push_back(kv.first);
        std::sort(ids.begin(), ids.end());
        return ids;
    }

    /** A fresh mix of `count` questions, each from a DIFFERENT randomly chosen
     *  category, fully determined by `seed`. Two clients with the same pool and
     *  seed build the identical set (keeps networked matches in sync while still
     *  varying every game). Tops up from the global pool if there aren't enough
     *  distinct categories. */
    std::vector<QuizQuestionData> selectMixedBySeed(int count, unsigned seed) const {
        std::lock_guard<std::mutex> g(_m);
        if (_allQuestions.empty()) return {};

        std::vector<std::string> cats;
        cats.reserve(_categories.size());
        for (const auto& kv : _categories)
            if (!kv.second.empty()) cats.push_back(kv.first);
        std::sort(cats.begin(), cats.end());

        std::mt19937 rng(seed);
        std::shuffle(cats.begin(), cats.end(), rng);

        std::vector<QuizQuestionData> out;
        std::unordered_set<std::string> used;

        for (const auto& cat : cats) {
            if ((int)out.size() >= count) break;
            auto it = _categories.find(cat);
            if (it == _categories.end() || it->second.empty()) continue;
            std::vector<QuizQuestionData> qs = it->second;
            std::sort(qs.begin(), qs.end(),
                      [](const QuizQuestionData& a, const QuizQuestionData& b){ return a.id < b.id; });
            std::shuffle(qs.begin(), qs.end(), rng);
            out.push_back(qs.front());
            used.insert(cat + "/" + qs.front().id);
        }

        if ((int)out.size() < count) {
            std::vector<QuizQuestionData> pool = _allQuestions;
            std::sort(pool.begin(), pool.end(),
                      [](const QuizQuestionData& a, const QuizQuestionData& b){
                          if (a.categoryId != b.categoryId) return a.categoryId < b.categoryId;
                          return a.id < b.id;
                      });
            std::shuffle(pool.begin(), pool.end(), rng);
            for (const auto& q : pool) {
                if ((int)out.size() >= count) break;
                if (used.insert(q.categoryId + "/" + q.id).second)
                    out.push_back(q);
            }
        }
        if ((int)out.size() > count) out.resize(count);
        return out;
    }

    /** A fresh set of `count` questions from a SINGLE category, determined by
     *  `seed`. Returns empty if the category is unknown/empty (caller falls
     *  back to the mixed selection). */
    std::vector<QuizQuestionData> selectFromCategoryBySeed(
            const std::string& catId, int count, unsigned seed) const {
        std::lock_guard<std::mutex> g(_m);
        auto it = _categories.find(catId);
        if (it == _categories.end() || it->second.empty()) return {};
        std::vector<QuizQuestionData> qs = it->second;
        std::sort(qs.begin(), qs.end(),
                  [](const QuizQuestionData& a, const QuizQuestionData& b){ return a.id < b.id; });
        std::mt19937 rng(seed);
        std::shuffle(qs.begin(), qs.end(), rng);
        if ((int)qs.size() > count) qs.resize(count);
        return qs;
    }

    int getTotalQuestions() const {
        std::lock_guard<std::mutex> g(_m);
        return static_cast<int>(_allQuestions.size());
    }

private:
    QuizManager() = default;
    QuizManager(const QuizManager&) = delete;
    QuizManager& operator=(const QuizManager&) = delete;

    mutable std::mutex _m;
    std::unordered_map<std::string, std::vector<QuizQuestionData>> _categories;
    std::vector<QuizQuestionData> _allQuestions;
    bool        _isLoaded  = false;
    std::string _lastError;
};

