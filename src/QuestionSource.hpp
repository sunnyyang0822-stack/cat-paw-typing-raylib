#pragma once

#include "PracticeBank.hpp"
#include "TypingRound.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class QuestionSource {
public:
    virtual ~QuestionSource() = default;
    virtual const Question* NextQuestion() = 0;
};

class BankSource final : public QuestionSource {
public:
    BankSource(QuestionBank bank, std::size_t start, std::size_t count) {
        count = std::min(count, bank.size);
        for (std::size_t index = 0; index < count; ++index) {
            const auto bankIndex = (start + index) % bank.size;
            questions_.push_back(&bank.begin[bankIndex]);
        }
    }

    explicit BankSource(std::vector<const Question*> questions) : questions_(std::move(questions)) {}

    const Question* NextQuestion() override {
        if (questionIndex_ == questions_.size()) return nullptr;

        const auto* question = questions_[questionIndex_];
        ++questionIndex_;
        return question;
    }

private:
    std::vector<const Question*> questions_;
    std::size_t questionIndex_ = 0;
};

inline constexpr std::string_view kCustomQuestionId = "custom";

// Keep the question and its text at stable addresses for the round and its replays.
class CustomSource final : public QuestionSource {
public:
    CustomSource(PracticeLanguage language, std::u32string text)
        : text_(std::move(text)), question_{kCustomQuestionId, language, text_} {}
    CustomSource(const CustomSource&) = delete;
    CustomSource& operator=(const CustomSource&) = delete;

    const Question* NextQuestion() override {
        if (delivered_) return nullptr;
        delivered_ = true;
        return &question_;
    }

private:
    const std::u32string text_;
    const Question question_;
    bool delivered_ = false;
};

struct MistakeTarget {
    char32_t character;
    std::size_t count;
};

inline std::vector<MistakeTarget> TopMistakeTargets(const std::vector<TypingError>& errors) {
    std::map<char32_t, std::size_t> totals;
    for (const auto& error : errors) {
        totals[error.expected] += error.count;
    }
    std::vector<MistakeTarget> ranked;
    ranked.reserve(totals.size());
    for (const auto& [character, count] : totals) {
        ranked.push_back({character, count});
    }
    std::sort(ranked.begin(), ranked.end(), [](const MistakeTarget& a, const MistakeTarget& b) {
        if (a.count != b.count) return a.count > b.count;
        return a.character < b.character;
    });
    ranked.resize(std::min<std::size_t>(3, ranked.size()));
    return ranked;
}

class ReviewSource final : public QuestionSource {
public:
    ReviewSource(PracticeLanguage language, const std::vector<TypingError>& errors)
        : hasErrors_(!errors.empty()) {
        const auto ranked = TopMistakeTargets(errors);
        const auto bank = BankFor(language, RoundMode::Mistakes);
        std::array<bool, 3> bestCoverage{};
        for (std::size_t entry = 0; entry < bank.size; ++entry) {
            const auto& candidate = bank.begin[entry];
            std::array<bool, 3> coverage{};
            for (std::size_t index = 0; index < ranked.size(); ++index) {
                const auto target = ranked[index].character;
                coverage[index] = candidate.text.find(target) != std::u32string_view::npos;
            }
            // Compare the first target before the second and third.
            // Equal coverage keeps the earlier question in the bank.
            if (coverage > bestCoverage) {
                bestCoverage = coverage;
                question_ = &candidate;
            }
        }
    }

    bool HasErrors() const { return hasErrors_; }
    bool HasQuestion() const { return question_ != nullptr; }

    const Question* NextQuestion() override {
        if (delivered_) return nullptr;
        delivered_ = true;
        return question_;
    }

private:
    bool hasErrors_;
    const Question* question_ = nullptr;
    bool delivered_ = false;
};
