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

inline constexpr std::uint64_t kRhythmBucketMilliseconds = 1000;
using RhythmBuckets = std::map<std::uint64_t, std::size_t>;

enum class InputResult { Ignored, Incorrect, Correct };

struct TypingError {
    char32_t expected;
    char32_t typed;
    std::size_t count;
};

class TypingSession {
public:
    using Clock = std::chrono::steady_clock;

    explicit TypingSession(std::u32string sentence)
        : sentence_(std::move(sentence)), typed_(sentence_.size(), U'\0') {}

    InputResult Submit(char32_t character, Clock::time_point now = Clock::now()) {
        if (Complete()) return InputResult::Ignored;
        const char32_t expected = sentence_[next_];
        if ((character < U' ' && !(character == U'\n' && expected == U'\n')) ||
            (character >= 0x7f && character <= 0x9f) ||
            (character >= 0xd800 && character <= 0xdfff) || character > 0x10ffff) {
            return InputResult::Ignored;
        }
        if (!startedAt_) {
            startedAt_ = now;
        }
        ++attempts_;
        const bool matches = character == expected;
        typed_[next_] = character;
        if (matches) {
            ++correct_;
            ++rhythm_[MillisecondsSinceStart(now) / kRhythmBucketMilliseconds];
        } else {
            ++errors_[{expected, character}];
        }
        ++next_;
        if (Complete()) {
            finishedAt_ = now;
        }
        return matches ? InputResult::Correct : InputResult::Incorrect;
    }

    void Backspace() {
        if (!Complete() && next_ > 0) {
            typed_[--next_] = U'\0';
        }
    }

    void Reset() {
        next_ = 0;
        attempts_ = 0;
        correct_ = 0;
        std::fill(typed_.begin(), typed_.end(), U'\0');
        errors_.clear();
        rhythm_.clear();
        startedAt_.reset();
        finishedAt_.reset();
    }

    const std::u32string& Sentence() const { return sentence_; }
    std::size_t Next() const { return next_; }
    std::size_t Attempts() const { return attempts_; }
    std::size_t Correct() const { return correct_; }
    char32_t LastCharacter() const { return next_ > 0 ? typed_[next_ - 1] : U'\0'; }
    bool Incorrect() const { return next_ > 0 && IncorrectAt(next_ - 1); }
    bool IncorrectAt(std::size_t index) const { return index < next_ && typed_[index] != sentence_[index]; }
    const RhythmBuckets& Rhythm() const { return rhythm_; }
    std::uint64_t DurationMilliseconds() const {
        return finishedAt_ ? MillisecondsSinceStart(*finishedAt_) : 0;
    }
    bool Started() const { return startedAt_.has_value(); }
    bool Complete() const { return next_ == sentence_.size(); }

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
        return attempts_ == 0 ? 0.0 : 100.0 * correct_ / attempts_;
    }

    double ElapsedSeconds() const {
        if (!startedAt_) {
            return 0.0;
        }
        const auto end = finishedAt_ ? *finishedAt_ : Clock::now();
        return std::chrono::duration<double>(end - *startedAt_).count();
    }

private:
    std::uint64_t MillisecondsSinceStart(Clock::time_point now) const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - *startedAt_).count();
    }

    std::u32string sentence_;
    std::vector<char32_t> typed_;
    std::size_t next_ = 0;
    std::size_t attempts_ = 0;
    std::size_t correct_ = 0;
    std::map<std::pair<char32_t, char32_t>, std::size_t> errors_;
    RhythmBuckets rhythm_;
    std::optional<Clock::time_point> startedAt_;
    std::optional<Clock::time_point> finishedAt_;
};
