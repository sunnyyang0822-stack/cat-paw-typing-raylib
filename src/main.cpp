#include "ClackCompanion.hpp"
#include "TypingSession.hpp"
#include "raylib.h"

namespace {
constexpr int kWidth = 960;
constexpr int kHeight = 638;
constexpr int kCenter = kWidth / 2;
constexpr int kCardTop = 412;
constexpr char kSentence[] = "a cat naps.";

constexpr Color kInk{44, 53, 42, 255};
constexpr Color kGreen{34, 83, 65, 255};
constexpr Color kLightGreen{221, 232, 212, 255};
constexpr Color kMuted{91, 92, 72, 255};
constexpr Color kWall{248, 234, 204, 255};
constexpr Color kPaper{255, 246, 225, 255};
constexpr Color kError{175, 50, 36, 255};

void DrawRoom() {
    ClearBackground(kWall);
    DrawText("CAT PAW TYPING", 46, 26, 18, kGreen);
    DrawLine(46, 53, 914, 53, {199, 178, 138, 255});
}

void DrawExercise(const TypingSession& session) {
    DrawRectangle(46, kCardTop, 868, 187, kPaper);
    DrawRectangleLines(46, kCardTop, 868, 187, {202, 180, 142, 255});
    DrawText("Type the sentence", 72, kCardTop + 20, 22, kInk);
    DrawText(TextFormat("%d / %d", static_cast<int>(session.Next()),
                        static_cast<int>(session.Sentence().size())), 828, kCardTop + 21, 18, kMuted);

    constexpr float cellWidth = 48;
    constexpr float cellGap = 7;
    const float stripWidth = session.Sentence().size() * (cellWidth + cellGap) - cellGap;
    for (std::size_t index = 0; index < session.Sentence().size(); ++index) {
        const bool current = index == session.Next();
        const bool done = index < session.Next();
        const bool wrong = current && session.Incorrect();
        const float x = (kWidth - stripWidth) / 2 + index * (cellWidth + cellGap);
        const Rectangle cell{x, kCardTop + 61, cellWidth, 55};
        const Color accent = wrong ? kError : kGreen;
        DrawRectangleRec(cell, done ? kLightGreen : Color{246, 233, 202, 255});
        if (current) {
            DrawRectangleLinesEx(cell, 3, accent);
        }

        const char character = session.Sentence()[index];
        if (character == ' ') {
            DrawLineEx({x + 15, kCardTop + 97}, {x + 33, kCardTop + 97}, 2, current ? accent : kMuted);
        } else {
            const char glyph[]{character, '\0'};
            const int glyphWidth = MeasureText(glyph, 32);
            DrawText(glyph, static_cast<int>(x + (cellWidth - glyphWidth) / 2), kCardTop + 71, 32,
                     current ? accent : kInk);
        }
    }

    const char* hint = "Type the highlighted character.";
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
    DrawText(hint, 72, kCardTop + 146, 18, hintColor);
}
}  // namespace

int main() {
    InitWindow(kWidth, kHeight, "Cat Paw Typing");
    SetTargetFPS(60);

    {
        TypingSession session(kSentence);
        ClackCompanion companion;

        while (!WindowShouldClose()) {
            for (int character = GetCharPressed(); character != 0; character = GetCharPressed()) {
                session.Submit(character);
            }
            companion.Update(GetWindowHandle());

            BeginDrawing();
            DrawRoom();
            if (!companion.Ready()) {
                const char* status = companion.Starting()
                    ? "Starting Clack-Clack..."
                    : "Clack-Clack is unavailable. See the README.";
                DrawText(status, kCenter - MeasureText(status, 18) / 2, 220, 18, kMuted);
            }
            DrawExercise(session);
            EndDrawing();
        }
    }

    CloseWindow();
    return 0;
}
