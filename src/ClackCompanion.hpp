#pragma once

class ClackCompanion {
public:
    ClackCompanion();
    ~ClackCompanion();
    ClackCompanion(const ClackCompanion&) = delete;
    ClackCompanion& operator=(const ClackCompanion&) = delete;

    void Update(void* gameWindow);
    bool Ready() const { return thumbnail_ != nullptr; }
    bool Starting() const;

private:
    void* process_ = nullptr;
    void* window_ = nullptr;
    void* thumbnail_ = nullptr;
    int originalX_ = 0;
    int originalY_ = 0;
};
