#pragma once

#include "PracticeBank.hpp"
#include "TypingSession.hpp"

#include <filesystem>
#include <map>
#include <string_view>
#include <vector>

struct ReviewEntry {
    char32_t character;
    std::size_t priority;
    unsigned int cleanRounds;
};

class PracticeProfile {
public:
    PracticeProfile();

    std::vector<ReviewEntry> QueueFor(PracticeLanguage language) const;
    bool ReadFailed() const { return readFailed_; }
    bool SaveFailed() const { return saveFailed_; }
    void RecordCompletion(PracticeLanguage language, const TypingSession& session, bool queueReview);

private:
    using ReviewQueue = std::map<std::pair<PracticeLanguage, char32_t>, ReviewEntry>;

    bool Read(ReviewQueue& queue) const;
    bool Save(const ReviewQueue& queue) const;

    std::filesystem::path path_;
    ReviewQueue queue_;
    bool readFailed_ = false;
    bool saveFailed_ = false;
};
