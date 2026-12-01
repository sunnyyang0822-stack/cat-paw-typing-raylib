#include "PracticeAudio.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
std::filesystem::path OriginalAudioDirectory() {
    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), path.size());
    if (length == 0 || length >= path.size()) return {};
    return std::filesystem::path(path.data()).parent_path().parent_path() /
           L"clack-clack" / L"original" / L"keyboard-audio";
}

SoundOptions ValidOptions(SoundOptions options) {
    options.tone = std::clamp(options.tone, 0, 1);
    options.volume = std::clamp(options.volume, 0, 100);
    return options;
}
}  // namespace

PracticeAudio::PracticeAudio() {
    if (const auto* appData = _wgetenv(L"LOCALAPPDATA")) {
        settingsPath_ = std::filesystem::path(appData) / L"CatPawTyping" / L"audio.txt";
        std::ifstream settings(settingsPath_);
        int enabled = 0, tone = 0, volume = 0;
        // Earlier builds wrote a second line for mouse sound. Only the first line is used.
        if (settings >> enabled >> tone >> volume) {
            options_ = ValidOptions({enabled != 0, tone, volume});
        }
    }

    const auto folder = OriginalAudioDirectory();
    const wchar_t* names[]{L"mx-clear.wav", L"mx-blue.wav"};
    if (folder.empty()) return;
    for (const auto* name : names) {
        if (!std::filesystem::is_regular_file(folder / name)) return;
    }
    recordingsFound_ = true;

    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    deviceOpen_ = true;
    ready_ = true;
    for (std::size_t index = 0; index < tones_.size(); ++index) {
        std::ifstream source(folder / names[index], std::ios::binary);
        const std::vector<unsigned char> clip{std::istreambuf_iterator<char>(source), {}};
        const Wave wave = LoadWaveFromMemory(".wav", clip.data(), static_cast<int>(clip.size()));
        auto& tone = tones_[index];
        if (IsWaveValid(wave)) {
            tone.sample = LoadSoundFromWave(wave);
            UnloadWave(wave);
        }
        if (IsSoundValid(tone.sample)) {
            for (auto& voice : tone.voices) voice = LoadSoundAlias(tone.sample);
        } else {
            ready_ = false;
            recordingsFound_ = false;
        }
    }
}

PracticeAudio::~PracticeAudio() {
    if (!deviceOpen_) return;
    for (auto& tone : tones_) {
        for (const auto voice : tone.voices) {
            if (IsSoundValid(voice)) UnloadSoundAlias(voice);
        }
        if (IsSoundValid(tone.sample)) UnloadSound(tone.sample);
    }
    CloseAudioDevice();
}

void PracticeAudio::SetOptions(SoundOptions options) {
    options_ = ValidOptions(options);
    if (settingsPath_.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(settingsPath_.parent_path(), error);
    if (error) return;
    std::ofstream settings(settingsPath_);
    settings << options_.enabled << ' ' << options_.tone << ' ' << options_.volume << '\n';
}

void PracticeAudio::Play(bool preview) {
    if (!ready_ || options_.volume == 0 || (!preview && !options_.enabled)) return;
    auto& tone = tones_[options_.tone];
    const Sound voice = tone.voices[tone.nextVoice];
    tone.nextVoice = (tone.nextVoice + 1) % tone.voices.size();
    if (IsSoundValid(voice)) {
        SetSoundVolume(voice, options_.volume / 100.0f);
        PlaySound(voice);
    }
}
