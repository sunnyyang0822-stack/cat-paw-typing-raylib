#pragma once

#include <array>
#include <chrono>

struct DesktopWorkArea {
    int x;
    int y;
    int width;
    int height;
};

DesktopWorkArea GetDesktopWorkArea();

enum class CatBreed { Black, Siamese, Huangzongzi };
enum class CatSetting {
    Breed, Handover, DuelVoice, ReducedMotion, Paused, KeyBubbles, KeyLabels, Privacy, Count
};
enum class SettingChange { Idle, Applying, Failed };

class CatPreview {
public:
    explicit CatPreview(bool startPet = true);
    ~CatPreview();
    CatPreview(const CatPreview&) = delete;
    CatPreview& operator=(const CatPreview&) = delete;

    void Update(void* gameWindow, int previewTop, int previewHeight, bool showPreview, unsigned char opacity = 255);
    bool Ready() const { return thumbnail_ != nullptr; }
    bool Starting() const;
    int Preference(CatSetting setting) const { return preferences_[static_cast<int>(setting)]; }
    SettingChange SettingsStatus() const { return settingsStatus_; }
    void SetPreference(CatSetting setting, int value);

private:
    void Start();
    void Stop();
    void ReadPreferences();
    void UpdateSettings(void* gameWindow);
    std::array<int, static_cast<int>(CatSetting::Count)> preferences_{
        0, 1, 1, 0, 0, 1, 1, 0
    };
    std::chrono::steady_clock::time_point nextSettingsRead_{};
    void* catJob_ = nullptr;
    void* catProcess_ = nullptr;
    void* gameWindow_ = nullptr;
    void* catWindow_ = nullptr;
    void* thumbnail_ = nullptr;
    std::array<long, 8> thumbnailRects_{};
    unsigned char thumbnailOpacity_ = 255;
    bool thumbnailVisible_ = false;
    void* settingsWindow_ = nullptr;
    void* settingsHook_ = nullptr;
    CatSetting requestedSetting_ = CatSetting::Breed;
    int requestedValue_ = 0;
    SettingChange settingsStatus_ = SettingChange::Idle;
    bool commandSent_ = false;
    std::chrono::steady_clock::time_point settingsDeadline_{};
};
