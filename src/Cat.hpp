#pragma once

#include "raylib.h"

#include <algorithm>
#include <initializer_list>

class Cat {
public:
    Cat(int startX, int floorY, int stride)
        : x_(startX), floorY_(floorY), stride_(stride) {}

    void Step() { x_ += stride_; }

    void Draw(Vector2 gaze, bool leftPressed, bool rightPressed) const {
        constexpr Color outline{50, 57, 65, 255};
        constexpr Color fur{116, 143, 153, 255};
        constexpr Color lightFur{203, 214, 208, 255};
        constexpr Color insideEar{216, 155, 142, 255};
        constexpr Color scarf{234, 174, 73, 255};

        DrawEllipse(x_, floorY_ + 1, 44, 7, {62, 55, 44, 40});

        DrawLineEx(At(-30, -24), At(-51, -39), 12, outline);
        DrawLineEx(At(-51, -39), At(-51, -59), 12, outline);
        DrawCircleV(At(-51, -59), 6, outline);
        DrawLineEx(At(-30, -24), At(-51, -39), 7, fur);
        DrawLineEx(At(-51, -39), At(-51, -59), 7, fur);
        DrawCircleV(At(-51, -59), 3.5f, fur);

        DrawEllipse(x_ - 7, floorY_ - 32, 32, 27, outline);
        DrawEllipse(x_ - 7, floorY_ - 33, 29, 24, fur);
        DrawEllipse(x_ + 9, floorY_ - 27, 13, 18, lightFur);

        DrawTriangle(At(-16, -70), At(10, -81), At(-16, -107), outline);
        DrawTriangle(At(13, -81), At(33, -73), At(33, -104), outline);
        DrawTriangle(At(-12, -74), At(3, -82), At(-12, -98), fur);
        DrawTriangle(At(17, -82), At(29, -77), At(29, -96), insideEar);
        DrawCircle(x_ + 9, floorY_ - 66, 28, outline);
        DrawCircle(x_ + 9, floorY_ - 67, 25, fur);
        DrawEllipse(x_ + 24, floorY_ - 57, 12, 9, lightFur);
        const float lookX = std::clamp((gaze.x - x_) / 70.0f, -2.2f, 2.2f);
        const float lookY = std::clamp((gaze.y - (floorY_ - 68)) / 65.0f, -2.2f, 2.2f);
        for (const float eyeX : {13.0f, 29.0f}) {
            DrawCircleV(At(eyeX, -68), 5, outline);
            DrawCircleV(At(eyeX, -68), 4, lightFur);
            DrawCircleV(At(eyeX + lookX, -68 + lookY), 2, outline);
        }
        DrawCircle(x_ + 33, floorY_ - 60, 2, outline);

        DrawLineEx(At(-9, -47), At(25, -42), 6, scarf);
        DrawTriangle(At(11, -43), At(19, -30), At(30, -41), scarf);

        DrawPaw(-22, leftPressed, outline, fur);
        DrawPaw(16, rightPressed, outline, lightFur);
    }

private:
    void DrawPaw(int offsetX, bool pressed, Color outline, Color fur) const {
        const int pawY = pressed ? 8 : -6;
        if (pressed) {
            DrawLineEx(At(offsetX, -23), At(offsetX, pawY), 12, outline);
            DrawLineEx(At(offsetX, -23), At(offsetX, pawY), 7, fur);
        }
        DrawEllipse(x_ + offsetX, floorY_ + pawY, 12, 6, outline);
        DrawEllipse(x_ + offsetX, floorY_ + pawY, 9, 4, fur);
    }

    Vector2 At(float offsetX, float offsetY) const {
        return {x_ + offsetX, floorY_ + offsetY};
    }

    int x_;
    int floorY_;
    int stride_;
};
