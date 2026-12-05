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

struct PracticeRoundSummary {
    PracticeLanguage language;
    RoundMode mode;
    std::uint64_t durationMilliseconds;
    std::size_t attempts;
    std::size_t correct;
    RhythmBuckets correctByBucket;
};

class PracticeProfile {
public:
    PracticeProfile();

    std::vector<ReviewEntry> QueueFor(PracticeLanguage language) const;
    const std::vector<PracticeRoundSummary>& History() const { return data_.history; }
    bool ReadFailed() const { return readFailed_; }
    bool SaveFailed() const { return saveFailed_; }
    void RecordCompletion(PracticeLanguage language, RoundMode mode, const TypingSession& session, bool queueReview);

private:
    using ReviewQueue = std::map<std::pair<PracticeLanguage, char32_t>, ReviewEntry>;

    struct Data {
        ReviewQueue queue;
        std::vector<PracticeRoundSummary> history;
    };

    bool Read(Data& data) const;
    bool Save(const Data& data) const;

    std::filesystem::path path_;
    Data data_;
    bool readFailed_ = false;
    bool saveFailed_ = false;
};
