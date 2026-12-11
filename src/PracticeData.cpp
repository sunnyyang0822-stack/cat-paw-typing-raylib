#include "PracticeData.hpp"

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>

namespace {
constexpr unsigned int kCleanRoundsToReduce = 2;

class ProfileLock {
public:
    explicit ProfileLock(const std::filesystem::path& path)
        : handle_(CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr)) {
        OVERLAPPED offset{};
        locked_ = handle_ != INVALID_HANDLE_VALUE &&
                  LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &offset);
    }

    ~ProfileLock() {
        if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
    }

    ProfileLock(const ProfileLock&) = delete;
    ProfileLock& operator=(const ProfileLock&) = delete;
    bool Locked() const { return locked_; }

private:
    HANDLE handle_;
    bool locked_;
};

bool ValidCharacter(unsigned int value) {
    if (value == U'\n') return true;
    return value >= 0x20 && value <= 0x10ffff &&
           !(value >= 0x7f && value <= 0x9f) && !(value >= 0xd800 && value <= 0xdfff);
}
template<class Integer>
bool ReadUnsigned(std::istringstream& row, Integer& value) {
    const int next = (row >> std::ws).peek();
    return next >= '0' && next <= '9' && static_cast<bool>(row >> value);
}

bool ReadRound(std::istringstream& row, PracticeRoundSummary& round) {
    unsigned int language = 0, mode = 0;
    if (!ReadUnsigned(row, language) || language > static_cast<unsigned int>(PracticeLanguage::English) ||
        !ReadUnsigned(row, mode) || mode > static_cast<unsigned int>(RoundMode::Mistakes) ||
        !ReadUnsigned(row, round.durationMs) || !ReadUnsigned(row, round.inputCount) ||
        !ReadUnsigned(row, round.correctCount) || round.inputCount == 0 || round.correctCount > round.inputCount) {
        return false;
    }
    round.language = static_cast<PracticeLanguage>(language);
    round.mode = static_cast<RoundMode>(mode);
    const auto lastBucket = round.durationMs / kBucketMs;
    auto remaining = round.correctCount;
    while (!(row >> std::ws).eof()) {
        std::uint64_t index = 0;
        std::size_t count = 0;
        if (!ReadUnsigned(row, index) || index > lastBucket || !ReadUnsigned(row, count) ||
            count == 0 || count > remaining || !round.correctByBucket.emplace(index, count).second) {
            return false;
        }
        remaining -= count;
    }
    return remaining == 0;
}
}  // namespace

PracticeData::PracticeData() {
    if (const auto* local = _wgetenv(L"LOCALAPPDATA"); local && *local) {
        savePath_ = std::filesystem::path(local) / L"CatPawTyping" / L"practice-profile.txt";
    }
    readFailed_ = !Read(data_);
}

std::vector<ReviewEntry> PracticeData::QueueFor(PracticeLanguage language) const {
    std::vector<ReviewEntry> ranked;
    for (const auto& [key, entry] : data_.queue) {
        if (key.first == language) ranked.push_back(entry);
    }
    std::sort(ranked.begin(), ranked.end(), [](const ReviewEntry& a, const ReviewEntry& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.character < b.character;
    });
    return ranked;
}

bool PracticeData::Read(Data& data) const {
    if (savePath_.empty()) return false;
    std::ifstream input(savePath_);
    if (!input) {
        // A missing file is the normal state before the first completed round.
        return errno == ENOENT;
    }

    std::string line;
    if (!std::getline(input, line)) return false;
    const bool hasHistory = line == "CATPAW_PROFILE 2";
    if (!hasHistory && line != "CATPAW_PROFILE 1") return false;
    Data loaded;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        char kind = '\0';
        if (!(row >> kind)) return false;
        if (kind == 'R' && hasHistory) {
            PracticeRoundSummary round{};
            if (!ReadRound(row, round)) return false;
            loaded.history.push_back(std::move(round));
            continue;
        }
        unsigned int language = 0, character = 0;
        std::size_t priority = 0;
        unsigned int cleanRounds = 0;
        if (kind != 'Q' || !ReadUnsigned(row, language) || language > 1 ||
            !ReadUnsigned(row, character) || !ValidCharacter(character) ||
            !ReadUnsigned(row, priority) || priority == 0 ||
            !ReadUnsigned(row, cleanRounds) || cleanRounds >= kCleanRoundsToReduce ||
            !(row >> std::ws).eof()) {
            return false;
        }
        const auto target = static_cast<char32_t>(character);
        const auto key = std::make_pair(static_cast<PracticeLanguage>(language), target);
        if (!loaded.queue.emplace(key, ReviewEntry{target, priority, cleanRounds}).second) return false;
    }
    if (input.bad() || !input.eof()) return false;
    data = std::move(loaded);
    return true;
}

bool PracticeData::Save(const Data& data) const {
    auto temp = savePath_;
    temp += L".tmp";
    std::ofstream output(temp, std::ios::trunc);
    output << "CATPAW_PROFILE 2\n";
    for (const auto& [key, entry] : data.queue) {
        output << 'Q' << ' ' << static_cast<int>(key.first) << ' '
               << static_cast<unsigned int>(entry.character) << ' '
               << entry.priority << ' ' << entry.cleanRounds << '\n';
    }
    for (const auto& round : data.history) {
        output << 'R' << ' ' << static_cast<int>(round.language) << ' ' << static_cast<int>(round.mode)
               << ' ' << round.durationMs << ' ' << round.inputCount << ' ' << round.correctCount;
        for (const auto& [bucket, count] : round.correctByBucket) output << ' ' << bucket << ' ' << count;
        output << '\n';
    }
    output.close();
    return output && MoveFileExW(temp.c_str(), savePath_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

void PracticeData::RecordCompletion(PracticeLanguage language,
                                    RoundMode mode,
                                    const TypingRound& session) {
    saveFailed_ = true;
    if (savePath_.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(savePath_.parent_path(), error);
    if (error) return;
    auto lockPath = savePath_;
    lockPath += L".lock";
    const ProfileLock lock(lockPath);
    if (!lock.Locked()) return;

    Data updated;
    readFailed_ = !Read(updated);
    if (readFailed_) return;

    std::map<char32_t, std::size_t> misses;
    for (const auto& mistake : session.Errors()) misses[mistake.expected] += mistake.count;
    for (const auto& [character, count] : misses) {
        auto& entry = updated.queue.try_emplace({language, character}, ReviewEntry{character, 0, 0}).first->second;
        entry.priority += std::min(count, std::numeric_limits<std::size_t>::max() - entry.priority);
        entry.cleanRounds = 0;
    }

    if (mode == RoundMode::Mistakes) {
        for (auto it = updated.queue.begin(); it != updated.queue.end();) {
            auto& [key, entry] = *it;
            const bool clean = key.first == language && !misses.count(entry.character) &&
                               session.TargetText().find(entry.character) != std::u32string::npos;
            if (clean && ++entry.cleanRounds == kCleanRoundsToReduce) {
                entry.cleanRounds = 0;
                if (--entry.priority == 0) {
                    it = updated.queue.erase(it);
                    continue;
                }
            }
            ++it;
        }
    }

    PracticeRoundSummary summary{
        language, mode, session.DurationMs(), session.InputCount(), session.CorrectCount(), session.Rhythm()
    };
    updated.history.push_back(std::move(summary));
    if (Save(updated)) {
        data_ = std::move(updated);
        saveFailed_ = false;
    }
}
