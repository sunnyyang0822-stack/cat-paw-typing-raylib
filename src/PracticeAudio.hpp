#pragma once

#include "raylib.h"

#include <array>
#include <filesystem>

struct SoundOptions {
    bool enabled = true;
    int tone = 0;
    int volume = 65;
};

class PracticeAudio {
public:
    PracticeAudio();
    ~PracticeAudio();
    PracticeAudio(const PracticeAudio&) = delete;
    PracticeAudio& operator=(const PracticeAudio&) = delete;

    bool Ready() const { return ready_; }
    bool HasRecordings() const { return recordingsFound_; }
    const SoundOptions& Options() const { return options_; }
    void SetOptions(SoundOptions options);
    void Play(bool preview = false);

private:
    static constexpr int kVoiceCount = 8;
    struct Tone {
        Sound sample{};
        std::array<Sound, kVoiceCount> voices{};
        std::size_t nextVoice = 0;
    };

    std::filesystem::path settingsPath_;
    SoundOptions options_{true, 1, 65};
    std::array<Tone, 2> tones_{};
    bool recordingsFound_ = false;
    bool deviceOpen_ = false;
    bool ready_ = false;
};
