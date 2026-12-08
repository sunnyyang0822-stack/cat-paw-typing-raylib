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
    void PlaceCandidates(int left, int top, int right, int bottom);
    void ClearCandidateCaret();
    void ObserveMessage(unsigned int message, unsigned long long parameter, unsigned long long flags);

private:
    void CancelComposition();
    void ReadComposition();
    void ObservePinyinKey(unsigned int key);
    void ClearPinyin();
    void UpdateCandidatePosition() const;

    void* window_;
    void* previousLayout_ = nullptr;
    void* chineseLayout_ = nullptr;
    bool composing_ = false;
    bool imeActivity_ = false;
    bool chinesePractice_ = false;
    std::string pinyin_;
    std::string observedPinyin_;
    int keyPresses_ = 0;
    int candidateLeft_ = 0;
    int candidateTop_ = 0;
    int candidateRight_ = 0;
    int candidateBottom_ = 0;
    int caretHeight_ = 0;
};
