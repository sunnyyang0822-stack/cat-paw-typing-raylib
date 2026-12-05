#pragma once

#include "PracticeBank.hpp"
#include "TypingSession.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class SentenceProvider {
public:
    virtual ~SentenceProvider() = default;
    virtual const PracticePrompt* NextSentence() = 0;
};

class FixedSentenceProvider final : public SentenceProvider {
public:
    FixedSentenceProvider(PromptBank bank, std::size_t start, std::size_t count) {
        count = std::min(count, bank.size);
        for (std::size_t index = 0; index < count; ++index) {
            prompts_.push_back(&bank.begin[(start + index) % bank.size]);
        }
    }

    explicit FixedSentenceProvider(std::vector<const PracticePrompt*> prompts) : prompts_(std::move(prompts)) {}

    const PracticePrompt* NextSentence() override {
        return next_ < prompts_.size() ? prompts_[next_++] : nullptr;
    }

private:
    std::vector<const PracticePrompt*> prompts_;
    std::size_t next_ = 0;
};

inline constexpr std::string_view kCustomPromptId = "custom";

// Keep the prompt and its text at stable addresses for the round and its replays.
class CustomSentenceProvider final : public SentenceProvider {
public:
    CustomSentenceProvider(PracticeLanguage language, std::u32string text)
        : text_(std::move(text)), prompt_{kCustomPromptId, language, text_} {}
    CustomSentenceProvider(const CustomSentenceProvider&) = delete;
    CustomSentenceProvider& operator=(const CustomSentenceProvider&) = delete;

    const PracticePrompt* NextSentence() override {
        if (delivered_) return nullptr;
        delivered_ = true;
        return &prompt_;
    }

private:
    const std::u32string text_;
    const PracticePrompt prompt_;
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

class MistakeSentenceProvider final : public SentenceProvider {
public:
    MistakeSentenceProvider(PracticeLanguage language, const std::vector<TypingError>& errors)
        : MistakeSentenceProvider(language, TopMistakeTargets(errors)) {}

    MistakeSentenceProvider(PracticeLanguage language, const std::vector<MistakeTarget>& ranked)
        : hasErrors_(!ranked.empty()) {
        const auto bank = BankFor(language, RoundMode::Mistakes);
        std::array<bool, 3> bestCoverage{};
        for (std::size_t entry = 0; entry < bank.size; ++entry) {
            const auto& candidate = bank.begin[entry];
            std::array<bool, 3> coverage{};
            for (std::size_t index = 0; index < std::min(ranked.size(), coverage.size()); ++index) {
                coverage[index] = candidate.text.find(ranked[index].character) != std::u32string_view::npos;
            }
            // Compare the first target before the second and third.
            // Equal coverage keeps the earlier sentence in the bank.
            if (coverage > bestCoverage) {
                bestCoverage = coverage;
                prompt_ = &candidate;
            }
        }
    }

    bool HasErrors() const { return hasErrors_; }
    bool HasSentence() const { return prompt_ != nullptr; }

    const PracticePrompt* NextSentence() override {
        if (delivered_) return nullptr;
        delivered_ = true;
        return prompt_;
    }

private:
    bool hasErrors_;
    const PracticePrompt* prompt_ = nullptr;
    bool delivered_ = false;
};
