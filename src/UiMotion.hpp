#pragma once

#include "raylib.h"

#include <algorithm>
#include <cmath>

inline Rectangle ShiftDown(Rectangle bounds, float pixels) {
    bounds.y += pixels;
    return bounds;
}

inline float MotionProgress(double now, double started, double duration) {
    return static_cast<float>(std::clamp((now - started) / duration, 0.0, 1.0));
}

inline float EaseOutCubic(float progress) {
    const float remaining = 1 - progress;
    return 1 - remaining * remaining * remaining;
}

enum class MotionButton {
    None, HomeChinese, HomeEnglish, HomeCustom, HomeMine, HomeSettings,
    Beginner, Paragraph, StartCustom, Restart,
};

class ButtonMotion {
public:
    void BeginFrame(double now, Vector2 mouse, bool reduced) {
        now_ = now;
        mouse_ = mouse;
        reduced_ = reduced;
        const bool focused = IsWindowFocused();
        pressed_ = focused && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        released_ = focused && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        if (!focused || (!released_ && !IsMouseButtonDown(MOUSE_BUTTON_LEFT))) held_ = MotionButton::None;
    }

    bool Interact(MotionButton button, Rectangle bounds, bool enabled = true) {
        const bool inside = enabled && CheckCollisionPointRec(mouse_, bounds);
        if (pressed_ && inside) {
            held_ = button;
            returning_ = MotionButton::None;
        }
        if (held_ != button || (inside && !released_)) return false;
        held_ = MotionButton::None;
        returning_ = enabled ? button : MotionButton::None;
        releasedAt_ = now_;
        return inside && released_;
    }

    void ResetPress() {
        held_ = MotionButton::None;
        returning_ = MotionButton::None;
    }

    bool PressedOutline(MotionButton button) const {
        return reduced_ && button != MotionButton::None && held_ == button;
    }

    float SurfaceOffset(MotionButton button) const {
        if (reduced_ || button == MotionButton::None) return 0;
        if (held_ == button) return 2;
        if (returning_ != button) return 0;
        return 2 * (1 - EaseOutCubic(MotionProgress(now_, releasedAt_, 0.120)));
    }

    void ConfirmPrimary(Rectangle bounds) {
        outline_ = bounds;
        confirmedAt_ = now_;
    }

    void DrawClickOutline(Color color) const {
        const float progress = MotionProgress(now_, confirmedAt_, 0.140);
        if (progress >= 1) return;
        DrawRectangleLinesEx({outline_.x - 3, outline_.y - 3, outline_.width + 6, outline_.height + 6},
                             2, reduced_ ? color : Fade(color, 1 - progress));
    }

private:
    Vector2 mouse_{};
    double now_ = 0;
    double releasedAt_ = 0;
    double confirmedAt_ = -1;
    Rectangle outline_{};
    MotionButton held_ = MotionButton::None;
    MotionButton returning_ = MotionButton::None;
    bool pressed_ = false;
    bool released_ = false;
    bool reduced_ = false;
};

class ResultsMotion {
public:
    void Start(double now) { started_ = now; }
    void Reset() { started_ = -1; }

    void Update(double now, bool reduced) {
        constexpr double feedbackDuration = 0.100;
        constexpr double crossfadeDuration = 0.170;
        opacity = reduced ? 1 : MotionProgress(now, started_ + feedbackDuration, crossfadeDuration);
        offset = 8 * (1 - EaseOutCubic(opacity));
    }

    float opacity = 1;
    float offset = 0;

private:
    double started_ = -1;
};
