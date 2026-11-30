#include "Cat.hpp"
#include "TypingSession.hpp"

namespace {
constexpr int kWidth = 960;
constexpr int kHeight = 560;
constexpr int kFloor = 287;
constexpr int kStart = 123;
constexpr int kStride = 62;
constexpr char kSentence[] = "a cat naps.";
constexpr int kWindowCenter = kStart + (sizeof(kSentence) - 1) * kStride;

constexpr Color kInk{44, 53, 42, 255};
constexpr Color kGreen{34, 83, 65, 255};
constexpr Color kLightGreen{221, 232, 212, 255};
constexpr Color kMuted{91, 92, 72, 255};
constexpr Color kWall{248, 234, 204, 255};
constexpr Color kPaper{255, 246, 225, 255};
constexpr Color kOrange{186, 86, 52, 255};
constexpr Color kError{175, 50, 36, 255};

void DrawRoom() {
    ClearBackground(kWall);
    DrawText("CAT PAW TYPING", 46, 26, 18, kGreen);
    DrawLine(46, 53, 914, 53, {199, 178, 138, 255});

    const int left = kWindowCenter - 89;
    DrawRectangle(left - 7, 70, 192, 210, {181, 148, 99, 255});
    DrawRectangle(left, 70, 178, 210, kGreen);
    BeginScissorMode(left + 9, 79, 160, 201);
    DrawRectangle(left + 9, 79, 160, 201, {220, 230, 201, 255});
    DrawCircle(left + 125, 126, 23, {239, 178, 84, 255});
    DrawEllipse(left + 62, 257, 103, 54, {156, 180, 138, 255});
    DrawEllipse(left + 165, 262, 99, 50, {110, 151, 124, 255});
    EndScissorMode();
    DrawLineEx({static_cast<float>(kWindowCenter), 78}, {static_cast<float>(kWindowCenter), 280}, 5, kGreen);
    DrawRectangle(left, 163, 178, 5, kGreen);

    DrawRectangle(46, kFloor - 5, 868, 17, {207, 152, 100, 255});
    DrawRectangle(46, kFloor - 5, 868, 3, {233, 190, 136, 255});
    DrawRectangle(46, kFloor + 12, 868, 4, {165, 102, 65, 255});
}

void DrawExercise(const TypingSession& session) {
    DrawRectangle(46, 329, 868, 187, kPaper);
    DrawRectangleLines(46, 329, 868, 187, {202, 180, 142, 255});
    DrawText("Type the sentence", 72, 349, 22, kInk);
    DrawText(TextFormat("%d / %d", static_cast<int>(session.Next()),
                        static_cast<int>(session.Sentence().size())), 828, 350, 18, kMuted);

    constexpr float cellWidth = 48;
    constexpr float cellGap = 7;
    const float stripWidth = session.Sentence().size() * (cellWidth + cellGap) - cellGap;
    for (std::size_t index = 0; index < session.Sentence().size(); ++index) {
        const bool current = index == session.Next();
        const bool done = index < session.Next();
        const bool wrong = current && session.Incorrect();
        const float x = (kWidth - stripWidth) / 2 + index * (cellWidth + cellGap);
        const Rectangle cell{x, 390, cellWidth, 55};
        const Color accent = wrong ? kError : kGreen;
        DrawRectangleRec(cell, done ? kLightGreen : Color{246, 233, 202, 255});
        if (current) {
            DrawRectangleLinesEx(cell, 3, accent);
        }

        const char character = session.Sentence()[index];
        if (character == ' ') {
            DrawLineEx({x + 15, 426}, {x + 33, 426}, 2, current ? accent : kMuted);
        } else {
            const char glyph[]{character, '\0'};
            const int glyphWidth = MeasureText(glyph, 32);
            DrawText(glyph, static_cast<int>(x + (cellWidth - glyphWidth) / 2), 400, 32,
                     current ? accent : kInk);
        }
    }

    const char* hint = "Each correct character moves the cat one step.";
    Color hintColor = kMuted;
    if (session.Complete()) {
        hint = "Sentence complete!";
        hintColor = kGreen;
    } else if (session.Incorrect()) {
        hint = "Try the highlighted character again.";
        hintColor = kError;
    } else if (session.Sentence()[session.Next()] == ' ') {
        hint = "Press Space.";
        hintColor = kGreen;
    }
    DrawText(hint, 72, 475, 18, hintColor);
    DrawRectangle(46, 532, 30, 3, kOrange);
}
}  // namespace

int main() {
    InitWindow(kWidth, kHeight, "Cat Paw Typing");
    SetTargetFPS(60);

    TypingSession session(kSentence);
    Cat cat(kStart, kFloor - 1, kStride);

    while (!WindowShouldClose()) {
        for (int character = GetCharPressed(); character != 0; character = GetCharPressed()) {
            if (session.Submit(character) == InputResult::Correct) {
                cat.Step();
            }
        }

        BeginDrawing();
        DrawRoom();
        cat.Draw();
        DrawExercise(session);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
