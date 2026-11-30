#include "ClackCompanion.hpp"
#include "TypingSession.hpp"
#include "raylib.h"

#include <optional>
#include <string_view>

namespace {
constexpr int kWidth = 960;
constexpr int kHeight = 638;
constexpr int kCenter = kWidth / 2;
constexpr int kCardTop = 412;
constexpr int kCardHeight = 187;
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

void DrawExercise(const TypingSession& session, int top) {
    DrawRectangle(46, top, 868, kCardHeight, kPaper);
    DrawRectangleLines(46, top, 868, kCardHeight, {202, 180, 142, 255});
    DrawText("Type the sentence", 72, top + 20, 22, kInk);
    DrawText(TextFormat("%d / %d", static_cast<int>(session.Next()),
                        static_cast<int>(session.Sentence().size())), 828, top + 21, 18, kMuted);

    constexpr float cellWidth = 48;
    constexpr float cellGap = 7;
    const float stripWidth = session.Sentence().size() * (cellWidth + cellGap) - cellGap;
    for (std::size_t index = 0; index < session.Sentence().size(); ++index) {
        const bool current = index == session.Next();
        const bool done = index < session.Next();
        const bool wrong = current && session.Incorrect();
        const float x = (kWidth - stripWidth) / 2 + index * (cellWidth + cellGap);
        const Rectangle cell{x, static_cast<float>(top + 61), cellWidth, 55};
        const Color accent = wrong ? kError : kGreen;
        DrawRectangleRec(cell, done ? kLightGreen : Color{246, 233, 202, 255});
        if (current) {
            DrawRectangleLinesEx(cell, 3, accent);
        }

        const char character = session.Sentence()[index];
        if (character == ' ') {
            const float spaceY = cell.y + 36;
            DrawLineEx({x + 15, spaceY}, {x + 33, spaceY}, 2, current ? accent : kMuted);
        } else {
            const char glyph[]{character, '\0'};
            const int glyphWidth = MeasureText(glyph, 32);
            DrawText(glyph, static_cast<int>(x + (cellWidth - glyphWidth) / 2), top + 71, 32,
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
    DrawText(hint, 72, top + 146, 18, hintColor);
}
}  // namespace

int main(int argc, char* argv[]) {
    const bool practiceOnly = argc > 1 && std::string_view(argv[1]) == "--practice-only";
    InitWindow(kWidth, kHeight, "Cat Paw Typing");
    SetTargetFPS(60);

    {
        TypingSession session(kSentence);
        std::optional<ClackCompanion> companion;
        if (!practiceOnly) {
            companion.emplace();
        }
        const int exerciseTop = practiceOnly ? (kHeight - kCardHeight) / 2 : kCardTop;

        while (!WindowShouldClose()) {
            for (int character = GetCharPressed(); character != 0; character = GetCharPressed()) {
                session.Submit(character);
            }
            if (companion) {
                companion->Update(GetWindowHandle());
            }

            BeginDrawing();
            DrawRoom();
            if (companion && !companion->Ready()) {
                const char* status = companion->Starting()
                    ? "Starting Clack-Clack..."
                    : "Clack-Clack is unavailable. See the README.";
                DrawText(status, kCenter - MeasureText(status, 18) / 2, 220, 18, kMuted);
            }
            DrawExercise(session, exerciseTop);
            EndDrawing();
        }
    }

    CloseWindow();
    return 0;
}
