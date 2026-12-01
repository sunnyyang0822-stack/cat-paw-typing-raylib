#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

enum class InputResult { Ignored, Incorrect, Correct };

class TypingSession {
public:
    explicit TypingSession(std::u32string sentence) : sentence_(std::move(sentence)) {}

    InputResult Submit(char32_t character) {
        if (Complete() || character < U' ' || (character >= 0x7f && character <= 0x9f) ||
            (character >= 0xd800 && character <= 0xdfff) || character > 0x10ffff) {
            return InputResult::Ignored;
        }

        const auto now = Clock::now();
        if (!startedAt_) {
            startedAt_ = now;
        }
        ++attempts_;
        if (character != sentence_[next_]) {
            lastCharacter_ = character;
            incorrect_ = true;
        }
        if (incorrect_) {
            return InputResult::Incorrect;
        }
        lastCharacter_ = character;
        ++next_;
        if (Complete()) {
            finishedAt_ = now;
        }
        return InputResult::Correct;
    }

    void Backspace() {
        if (incorrect_) {
            lastCharacter_ = '\0';
            incorrect_ = false;
        }
    }

    void Reset() {
        next_ = 0;
        attempts_ = 0;
        lastCharacter_ = '\0';
        incorrect_ = false;
        startedAt_.reset();
        finishedAt_.reset();
    }

    const std::u32string& Sentence() const { return sentence_; }
    std::size_t Next() const { return next_; }
    std::size_t Attempts() const { return attempts_; }
    char32_t LastCharacter() const { return lastCharacter_; }
    bool Incorrect() const { return incorrect_; }
    bool Started() const { return startedAt_.has_value(); }
    bool Complete() const { return next_ == sentence_.size(); }

    double Accuracy() const {
        return attempts_ == 0 ? 0.0 : 100.0 * next_ / attempts_;
    }

    double ElapsedSeconds() const {
        if (!startedAt_) {
            return 0.0;
        }
        const auto end = finishedAt_ ? *finishedAt_ : Clock::now();
        return std::chrono::duration<double>(end - *startedAt_).count();
    }

private:
    using Clock = std::chrono::steady_clock;

    std::u32string sentence_;
    std::size_t next_ = 0;
    std::size_t attempts_ = 0;
    char32_t lastCharacter_ = U'\0';
    bool incorrect_ = false;
    std::optional<Clock::time_point> startedAt_;
    std::optional<Clock::time_point> finishedAt_;
};
