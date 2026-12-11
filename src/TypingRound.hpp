#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

inline constexpr std::uint64_t kBucketMs = 1000;
using RhythmBuckets = std::map<std::uint64_t, std::size_t>;

enum class InputResult { Ignored, Incorrect, Correct };

struct TypingError {
    char32_t expected;
    char32_t typed;
    std::size_t count;
};

class TypingRound {
public:
    using Clock = std::chrono::steady_clock;

    explicit TypingRound(std::u32string targetText)
        : targetText_(std::move(targetText)), typedText_(targetText_.size(), U'\0') {}

    InputResult Submit(char32_t character,
                       Clock::time_point now = Clock::now()) {
        if (Complete()) return InputResult::Ignored;

        const char32_t expected = targetText_[pos_];
        const bool expectedNewline = character == U'\n' && expected == U'\n';
        const bool control = character < U' ' || (character >= 0x7f && character <= 0x9f);
        const bool invalidUnicode = (character >= 0xd800 && character <= 0xdfff) ||
                                    character > 0x10ffff;
        if ((control && !expectedNewline) || invalidUnicode) {
            return InputResult::Ignored;
        }

        if (!startedAt_) {
            startedAt_ = now;
        }
        ++inputCount_;
        typedText_[pos_] = character;

        const bool matches = character == expected;
        if (matches) {
            ++correctCount_;
            const auto elapsedMs = ElapsedMs(now);
            const auto bucket = elapsedMs / kBucketMs;
            ++rhythm_[bucket];
        } else {
            ++errors_[{expected, character}];
        }

        ++pos_;
        if (Complete()) {
            finishedAt_ = now;
        }
        return matches ? InputResult::Correct : InputResult::Incorrect;
    }

    void Backspace() {
        if (!Complete() && pos_ > 0) {
            typedText_[--pos_] = U'\0';
        }
    }

    void Reset() {
        pos_ = 0;
        inputCount_ = 0;
        correctCount_ = 0;
        std::fill(typedText_.begin(), typedText_.end(), U'\0');
        errors_.clear();
        rhythm_.clear();
        startedAt_.reset();
        finishedAt_.reset();
    }

    const std::u32string& TargetText() const { return targetText_; }
    std::size_t Position() const { return pos_; }
    std::size_t InputCount() const { return inputCount_; }
    std::size_t CorrectCount() const { return correctCount_; }
    char32_t LastCharacter() const { return pos_ > 0 ? typedText_[pos_ - 1] : U'\0'; }
    bool Incorrect() const { return pos_ > 0 && IncorrectAt(pos_ - 1); }
    bool IncorrectAt(std::size_t index) const { return index < pos_ && typedText_[index] != targetText_[index]; }
    const RhythmBuckets& Rhythm() const { return rhythm_; }
    std::uint64_t DurationMs() const {
        return finishedAt_ ? ElapsedMs(*finishedAt_) : 0;
    }
    bool Started() const { return startedAt_.has_value(); }
    bool Complete() const { return pos_ == targetText_.size(); }

    std::vector<TypingError> Errors() const {
        std::vector<TypingError> records;
        records.reserve(errors_.size());
        for (const auto& [characters, count] : errors_) {
            records.push_back({characters.first, characters.second, count});
        }
        return records;
    }

    std::vector<TypingError> MostCommonErrors(std::size_t limit) const {
        auto ranked = Errors();
        std::sort(ranked.begin(), ranked.end(), [](const TypingError& a, const TypingError& b) {
            if (a.count != b.count) return a.count > b.count;
            return std::tie(a.expected, a.typed) < std::tie(b.expected, b.typed);
        });
        ranked.resize(std::min(limit, ranked.size()));
        return ranked;
    }

    double Accuracy() const {
        return inputCount_ == 0 ? 0.0 : 100.0 * correctCount_ / inputCount_;
    }

    double ElapsedSeconds() const {
        if (!startedAt_) {
            return 0.0;
        }
        const auto end = finishedAt_ ? *finishedAt_ : Clock::now();
        return std::chrono::duration<double>(end - *startedAt_).count();
    }

private:
    std::uint64_t ElapsedMs(Clock::time_point now) const {
        const auto elapsed = now - *startedAt_;
        return std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
    }

    std::u32string targetText_;
    std::vector<char32_t> typedText_;
    std::size_t pos_ = 0;
    std::size_t inputCount_ = 0;
    std::size_t correctCount_ = 0;
    std::map<std::pair<char32_t, char32_t>, std::size_t> errors_;
    RhythmBuckets rhythm_;
    std::optional<Clock::time_point> startedAt_;
    std::optional<Clock::time_point> finishedAt_;
};
