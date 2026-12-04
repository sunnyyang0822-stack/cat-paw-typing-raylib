#include "PracticeProfile.hpp"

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
    return value >= 0x20 && value <= 0x10ffff &&
           !(value >= 0x7f && value <= 0x9f) && !(value >= 0xd800 && value <= 0xdfff);
}
}  // namespace

PracticeProfile::PracticeProfile() {
    if (const auto* local = _wgetenv(L"LOCALAPPDATA"); local && *local) {
        path_ = std::filesystem::path(local) / L"CatPawTyping" / L"practice-profile.txt";
    }
    readFailed_ = !Read(queue_);
}

std::vector<ReviewEntry> PracticeProfile::QueueFor(PracticeLanguage language) const {
    std::vector<ReviewEntry> ranked;
    for (const auto& [key, entry] : queue_) {
        if (key.first == language) ranked.push_back(entry);
    }
    std::sort(ranked.begin(), ranked.end(), [](const ReviewEntry& a, const ReviewEntry& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.character < b.character;
    });
    return ranked;
}

bool PracticeProfile::Read(ReviewQueue& queue) const {
    if (path_.empty()) return false;
    std::ifstream input(path_);
    if (!input) {
        // A missing file is the normal state before the first completed round.
        return errno == ENOENT;
    }

    std::string line;
    if (!std::getline(input, line) || line != "CATPAW_PROFILE 1") return false;
    ReviewQueue loaded;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        char kind = '\0';
        int language = -1;
        unsigned int character = 0;
        std::size_t priority = 0;
        unsigned int cleanRounds = 0;
        if (!(row >> kind >> language >> character) || kind != 'Q' ||
            (language != 0 && language != 1) || !ValidCharacter(character) ||
            (row >> std::ws).peek() == '-' || !(row >> priority >> cleanRounds) ||
            priority == 0 || cleanRounds >= kCleanRoundsToReduce || !(row >> std::ws).eof()) {
            return false;
        }
        const auto target = static_cast<char32_t>(character);
        const auto key = std::make_pair(static_cast<PracticeLanguage>(language), target);
        if (!loaded.emplace(key, ReviewEntry{target, priority, cleanRounds}).second) return false;
    }
    if (input.bad() || !input.eof()) return false;
    queue = std::move(loaded);
    return true;
}

bool PracticeProfile::Save(const ReviewQueue& queue) const {
    auto temp = path_;
    temp += L".tmp";
    std::ofstream output(temp, std::ios::trunc);
    output << "CATPAW_PROFILE 1\n";
    for (const auto& [key, entry] : queue) {
        output << 'Q' << ' ' << static_cast<int>(key.first) << ' '
               << static_cast<unsigned int>(entry.character) << ' '
               << entry.priority << ' ' << entry.cleanRounds << '\n';
    }
    output.close();
    return output && MoveFileExW(temp.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

void PracticeProfile::RecordCompletion(PracticeLanguage language, const TypingSession& session, bool queueReview) {
    saveFailed_ = true;
    if (path_.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(path_.parent_path(), error);
    if (error) return;
    auto lockPath = path_;
    lockPath += L".lock";
    const ProfileLock lock(lockPath);
    if (!lock.Locked()) return;

    ReviewQueue updated;
    readFailed_ = !Read(updated);
    if (readFailed_) return;

    std::map<char32_t, std::size_t> misses;
    for (const auto& mistake : session.Errors()) misses[mistake.expected] += mistake.count;
    for (const auto& [character, count] : misses) {
        auto& entry = updated.try_emplace({language, character}, ReviewEntry{character, 0, 0}).first->second;
        entry.priority += std::min(count, std::numeric_limits<std::size_t>::max() - entry.priority);
        entry.cleanRounds = 0;
    }

    if (queueReview) {
        for (auto it = updated.begin(); it != updated.end();) {
            auto& [key, entry] = *it;
            const bool clean = key.first == language && !misses.count(entry.character) &&
                               session.Sentence().find(entry.character) != std::u32string::npos;
            if (clean && ++entry.cleanRounds == kCleanRoundsToReduce) {
                entry.cleanRounds = 0;
                if (--entry.priority == 0) {
                    it = updated.erase(it);
                    continue;
                }
            }
            ++it;
        }
    }

    if (Save(updated)) {
        queue_ = std::move(updated);
        saveFailed_ = false;
    }
}
