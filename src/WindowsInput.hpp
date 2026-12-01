#pragma once

class WindowsInput {
public:
    explicit WindowsInput(void* window);
    ~WindowsInput();
    WindowsInput(const WindowsInput&) = delete;
    WindowsInput& operator=(const WindowsInput&) = delete;

    void EnterChinese();
    void LeaveChinese();
    bool BlocksCommands() const { return composing_ || imeActivity_; }
    int KeyPresses() const { return keyPresses_; }
    void EndFrame() { imeActivity_ = false; keyPresses_ = 0; }
    void PlaceCandidates(int x, int top, int bottom);
    void ObserveMessage(unsigned int message, unsigned long long parameter, unsigned long long flags);

private:
    void CancelComposition();

    void* window_;
    void* previousLayout_ = nullptr;
    void* chineseLayout_ = nullptr;
    bool composing_ = false;
    bool imeActivity_ = false;
    int keyPresses_ = 0;
    int candidateX_ = 0;
    int candidateTop_ = 0;
    int candidateBottom_ = 0;
};
