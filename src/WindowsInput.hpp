#pragma once

#include <filesystem>
#include <string>

struct PracticeFileSelection {
    std::filesystem::path path;
    bool failed = false;
};

class WindowsInput {
public:
    explicit WindowsInput(void* window);
    ~WindowsInput();
    WindowsInput(const WindowsInput&) = delete;
    WindowsInput& operator=(const WindowsInput&) = delete;

    void EnterChinese();
    void LeaveChinese();
    static bool CapsLockOn();
    PracticeFileSelection SelectPracticeFile() const;
    bool BlocksCommands() const { return composing_ || !observedPinyin_.empty() || imeActivity_; }
    const std::string& Pinyin() const { return pinyin_.empty() ? observedPinyin_ : pinyin_; }
    int KeyPresses() const { return keyPresses_; }
    void EndFrame() { imeActivity_ = false; keyPresses_ = 0; }
    void PlaceCandidates(int x, int top, int bottom);
    void ObserveMessage(unsigned int message, unsigned long long parameter, unsigned long long flags);

private:
    void CancelComposition();
    void ReadComposition();
    void ObservePinyinKey(unsigned int key);
    void ClearPinyin();

    void* window_;
    void* previousLayout_ = nullptr;
    void* chineseLayout_ = nullptr;
    bool composing_ = false;
    bool imeActivity_ = false;
    bool chinesePractice_ = false;
    std::string pinyin_;
    std::string observedPinyin_;
    int keyPresses_ = 0;
    int candidateX_ = 0;
    int candidateTop_ = 0;
    int candidateBottom_ = 0;
};
