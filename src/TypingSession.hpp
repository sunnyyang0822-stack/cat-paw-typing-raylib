#pragma once

#include <cstddef>
#include <string>
#include <utility>

enum class InputResult { Ignored, Incorrect, Correct };

class TypingSession {
public:
    explicit TypingSession(std::string sentence) : sentence_(std::move(sentence)) {}

    InputResult Submit(int character) {
        if (Complete() || character < ' ' || character > '~') {
            return InputResult::Ignored;
        }
        lastCharacter_ = static_cast<char>(character);
        incorrect_ = lastCharacter_ != sentence_[next_];
        if (incorrect_) {
            return InputResult::Incorrect;
        }
        ++next_;
        return InputResult::Correct;
    }

    const std::string& Sentence() const { return sentence_; }
    std::size_t Next() const { return next_; }
    char LastCharacter() const { return lastCharacter_; }
    bool Incorrect() const { return incorrect_; }
    bool Complete() const { return next_ == sentence_.size(); }

private:
    std::string sentence_;
    std::size_t next_ = 0;
    char lastCharacter_ = '\0';
    bool incorrect_ = false;
};
