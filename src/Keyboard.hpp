#pragma once

#include "raylib.h"

#include <vector>

class Keyboard {
public:
    void Update() {
        const double now = GetTime();
        const bool focused = IsWindowFocused();
        leftActive_ = false;
        rightActive_ = false;
        for (auto& row : rows_) {
            const float middle = Width(row) / 2;
            float x = 0;
            for (auto& key : row) {
                if (!focused) {
                    key.litUntil = 0;
                } else if (IsKeyPressed(key.code) || IsKeyDown(key.code)) {
                    key.litUntil = now + 0.16;
                }

                if (key.litUntil > now) {
                    if (key.code == KEY_SPACE) {
                        leftActive_ = rightActive_ = true;
                    } else if (x + KeyWidth(key) / 2 < middle) {
                        leftActive_ = true;
                    } else {
                        rightActive_ = true;
                    }
                }
                x += KeyWidth(key) + kGap;
            }
        }
    }

    bool LeftActive() const { return leftActive_; }
    bool RightActive() const { return rightActive_; }

    void Draw(int centerX, int top) const {
        constexpr float height = 27;
        const double now = GetTime();
        for (const auto& row : rows_) {
            float x = centerX - Width(row) / 2;
            for (const auto& key : row) {
                const Rectangle keycap{x, static_cast<float>(top), KeyWidth(key), height};
                const bool lit = key.litUntil > now;
                const Color normal{255, 246, 225, 255};
                const Color edge{175, 155, 117, 255};
                const Color green{34, 83, 65, 255};
                DrawRectangleRec(keycap, lit ? green : normal);
                DrawRectangleLinesEx(keycap, 1, lit ? green : edge);
                const int fontSize = 14;
                const int textX = static_cast<int>(x + (keycap.width - MeasureText(key.label, fontSize)) / 2);
                DrawText(key.label, textX, top + 6, fontSize, lit ? normal : green);
                x += keycap.width + kGap;
            }
            top += static_cast<int>(height + kGap);
        }
    }

private:
    struct Keycap {
        int code;
        const char* label;
        float units = 1;
        double litUntil = 0;
    };

    static constexpr float kGap = 5;
    static float KeyWidth(const Keycap& key) { return key.units * 42; }

    static float Width(const std::vector<Keycap>& row) {
        float width = -kGap;
        for (const auto& key : row) {
            width += KeyWidth(key) + kGap;
        }
        return width;
    }

    std::vector<Keycap> rows_[5]{
        {{KEY_GRAVE, "`"}, {KEY_ONE, "1"}, {KEY_TWO, "2"}, {KEY_THREE, "3"},
         {KEY_FOUR, "4"}, {KEY_FIVE, "5"}, {KEY_SIX, "6"}, {KEY_SEVEN, "7"},
         {KEY_EIGHT, "8"}, {KEY_NINE, "9"}, {KEY_ZERO, "0"}, {KEY_MINUS, "-"},
         {KEY_EQUAL, "="}, {KEY_BACKSPACE, "BKSP", 1.55f}},
        {{KEY_TAB, "TAB", 1.35f}, {KEY_Q, "Q"}, {KEY_W, "W"}, {KEY_E, "E"},
         {KEY_R, "R"}, {KEY_T, "T"}, {KEY_Y, "Y"}, {KEY_U, "U"}, {KEY_I, "I"},
         {KEY_O, "O"}, {KEY_P, "P"}, {KEY_LEFT_BRACKET, "["}, {KEY_RIGHT_BRACKET, "]"},
         {KEY_BACKSLASH, "\\", 1.2f}},
        {{KEY_CAPS_LOCK, "CAPS", 1.6f}, {KEY_A, "A"}, {KEY_S, "S"}, {KEY_D, "D"},
         {KEY_F, "F"}, {KEY_G, "G"}, {KEY_H, "H"}, {KEY_J, "J"}, {KEY_K, "K"},
         {KEY_L, "L"}, {KEY_SEMICOLON, ";"}, {KEY_APOSTROPHE, "'"}, {KEY_ENTER, "ENTER", 1.85f}},
        {{KEY_LEFT_SHIFT, "SHIFT", 2.13f}, {KEY_Z, "Z"}, {KEY_X, "X"}, {KEY_C, "C"},
         {KEY_V, "V"}, {KEY_B, "B"}, {KEY_N, "N"}, {KEY_M, "M"}, {KEY_COMMA, ","},
         {KEY_PERIOD, "."}, {KEY_SLASH, "/"}, {KEY_RIGHT_SHIFT, "SHIFT", 2.42f}},
        {{KEY_LEFT_CONTROL, "CTRL", 1.35f}, {KEY_LEFT_SUPER, "WIN", 1.05f},
         {KEY_LEFT_ALT, "ALT", 1.1f}, {KEY_SPACE, "SPACE", 7.3f},
         {KEY_RIGHT_ALT, "ALT", 1.1f}, {KEY_RIGHT_SUPER, "WIN", 1.05f},
         {KEY_RIGHT_CONTROL, "CTRL", 1.35f}},
    };
    bool leftActive_ = false;
    bool rightActive_ = false;
};
