#include "ClackCompanion.hpp"
#include "PracticeAudio.hpp"
#include "TypingSession.hpp"
#include "WindowsInput.hpp"
#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr int kWidth = 1120;
constexpr int kHeight = 760;
constexpr int kCenter = kWidth / 2;
constexpr int kPreviewTop = 59;
constexpr int kKeyboardTop = 393;
constexpr int kCardTop = 574;
constexpr int kCardLeft = 46;
constexpr int kCardWidth = kWidth - 2 * kCardLeft;
constexpr int kCardHeight = 166;
constexpr char32_t kEnglishSentence[] = U"Can cats nap?";
constexpr char32_t kChineseSentence[] = U"你好，小猫。";
constexpr char kRestartHint[] = u8"按 Enter 再练一轮";
constexpr char kPreferredFont[] = "yezigongchangkuailexingqiuti.ttf";

enum class Page { Home, Chinese, English, Settings };
constexpr const char* kEntries[]{u8"中文打字练习", u8"英文打字练习", u8"设置"};
constexpr const char* kCats[]{u8"黑猫", u8"暹罗猫", u8"橘白虎斑「黄粽子」"};
constexpr Rectangle kHomeButton{243, 12, 160, 34};
enum class SettingsTab { Appearance, Input, Sound };

constexpr Color kInk{44, 53, 42, 255};
constexpr Color kGreen{34, 83, 65, 255};
constexpr Color kLightGreen{221, 232, 212, 255};
constexpr Color kMuted{91, 92, 72, 255};
constexpr Color kWall{248, 234, 204, 255};
constexpr Color kPaper{255, 246, 225, 255};
constexpr Color kError{175, 50, 36, 255};

constexpr float kTextSpacing = 1.0f;

float LabelWidth(const Font& font, const char* text, float size) {
    return MeasureTextEx(font, text, size, kTextSpacing).x;
}

void DrawLabel(const Font& font, const char* text, float x, float y, float size, Color color) {
    DrawTextEx(font, text, {x, y}, size, kTextSpacing, color);
}

void DrawRoom(const Font& font, const TypingSession* session) {
    DrawLabel(font, u8"猫爪打字练习", 46, 17, 28, kGreen);
    if (session && session->Started()) {
        const char* timer = TextFormat(u8"用时  %.2f s", session->ElapsedSeconds());
        constexpr float size = 22;
        DrawLabel(font, timer, kWidth - 46 - LabelWidth(font, timer, size), 21, size, kGreen);
    }
    DrawLine(46, 53, kWidth - 46, 53, {199, 178, 138, 255});
}

Rectangle ChoiceButton(int index) {
    constexpr float width = 260;
    constexpr float gap = 23;
    return {(kWidth - 3 * width - 2 * gap) / 2 + index * (width + gap), 507, width, 66};
}

void DrawButton(const Font& font, Rectangle bounds, const char* label, Vector2 mouse,
                bool selected = false, bool enabled = true) {
    const bool active = selected || (enabled && CheckCollisionPointRec(mouse, bounds));
    DrawRectangleRec(bounds, active ? kLightGreen : kPaper);
    DrawRectangleLinesEx(bounds, active ? 2 : 1, active ? kGreen : kMuted);
    const float size = bounds.height > 40 ? 28 : 21;
    DrawLabel(font, label, bounds.x + (bounds.width - LabelWidth(font, label, size)) / 2,
              bounds.y + (bounds.height - size) / 2, size, enabled ? kInk : kMuted);
}

void DrawCentered(const Font& font, const char* text, int y, float size, Color color) {
    DrawLabel(font, text, kCenter - LabelWidth(font, text, size) / 2, y, size, color);
}

constexpr int kKeyRowHeight = 34;
constexpr int kKeyGap = 4;

void DrawKey(const Font& font, const char* label, int x, int y, int width, int height, bool highlighted) {
    DrawRectangle(x, y, width, height, highlighted ? Color{255, 226, 208, 255} : kPaper);
    DrawRectangleLines(x, y, width, height, highlighted ? kError : Color{202, 180, 142, 255});
    const std::string_view text(label);
    const bool shortLabel = text.size() <= 2 || (text.size() == 3 && text[1] == ' ');
    int fontSize = shortLabel ? 22 : 18;
    while (fontSize > 10 && LabelWidth(font, label, fontSize) > width - 8) {
        --fontSize;
    }
    DrawLabel(font, label, x + (width - LabelWidth(font, label, fontSize)) / 2,
              y + (height - fontSize) / 2, fontSize, highlighted ? kError : kInk);
}

struct Key {
    const char* label;
    float units = 1;
    bool highlighted = false;
};

void DrawKeyRow(const Font& font, int left, int y, int unit, std::initializer_list<Key> keys) {
    int x = left;
    for (const Key& key : keys) {
        const int width = std::lround(unit * key.units);
        DrawKey(font, key.label, x, y, width - kKeyGap, kKeyRowHeight - kKeyGap, key.highlighted);
        x += width;
    }
}

void DrawKeyboardGuide(const Font& font, int top, bool needsBackspace) {
    constexpr int mainUnit = 64;
    constexpr int fullWidth = 15 * mainUnit - kKeyGap;
    constexpr int main = (kWidth - fullWidth) / 2;
    const int numbers = top;
    const int upper = numbers + kKeyRowHeight;
    const int home = upper + kKeyRowHeight;
    const int lower = home + kKeyRowHeight;
    const int bottom = lower + kKeyRowHeight;

    DrawKeyRow(font, main, numbers, mainUnit,
               {{"` ~"}, {"1 !"}, {"2 @"}, {"3 #"}, {"4 $"}, {"5 %"}, {"6 ^"}, {"7 &"},
                {"8 *"}, {"9 ("}, {"0 )"}, {"- _"}, {"= +"}, {"Backspace", 2, needsBackspace}});
    DrawKeyRow(font, main, upper, mainUnit,
               {{"Tab", 1.5f}, {"Q"}, {"W"}, {"E"}, {"R"}, {"T"}, {"Y"}, {"U"}, {"I"},
                {"O"}, {"P"}, {"[{"}, {"]}"}, {"\\|", 1.5f}});
    DrawKeyRow(font, main, home, mainUnit,
               {{"Caps Lock", 1.75f}, {"A"}, {"S"}, {"D"}, {"F"}, {"G"}, {"H"}, {"J"},
                {"K"}, {"L"}, {";:"}, {"'\""}, {"Enter", 2.25f}});
    DrawKeyRow(font, main, lower, mainUnit,
               {{"Shift", 2.25f}, {"Z"}, {"X"}, {"C"}, {"V"}, {"B"}, {"N"}, {"M"},
                {",<"}, {".>"}, {"/?"}, {"Shift", 2.75f}});
    DrawKeyRow(font, main, bottom, mainUnit,
               {{"Ctrl", 1.25f}, {"Win", 1.25f}, {"Alt", 1.25f}, {"Space", 6.25f},
                {"Alt", 1.25f}, {"Win", 1.25f}, {"Menu", 1.25f}, {"Ctrl", 1.25f}});
}

void DrawCard(int top) {
    DrawRectangle(kCardLeft, top, kCardWidth, kCardHeight, kPaper);
    DrawRectangleLines(kCardLeft, top, kCardWidth, kCardHeight, {202, 180, 142, 255});
}

Font LoadWindowsFont(std::initializer_list<const char*> names, int* characters = nullptr, int count = 0) {
    const char* localFolder = std::getenv("LOCALAPPDATA");
    const char* windowsFolder = std::getenv("WINDIR");
    const std::string folders[]{
        localFolder ? std::string(localFolder) + "/Microsoft/Windows/Fonts/" : "",
        windowsFolder ? std::string(windowsFolder) + "/Fonts/" : "",
    };
    for (const char* name : names) {
        for (const auto& folder : folders) {
            if (folder.empty()) {
                continue;
            }
            const std::string path = folder + name;
            if (!FileExists(path.c_str())) {
                continue;
            }
            const Font font = LoadFontEx(path.c_str(), 48, characters, count);
            if (font.texture.id != GetFontDefault().texture.id) {
                SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
                return font;
            }
        }
    }
    return GetFontDefault();
}

std::vector<int> InterfaceCharacters() {
    std::vector<int> characters;
    for (int codepoint = ' '; codepoint <= '~'; ++codepoint) {
        characters.push_back(codepoint);
    }
    // The font atlas only needs the characters that appear in this interface.
    constexpr char32_t chinese[] =
        U"猫爪打字练习中文英文设置返回主界面黑暹罗橘白虎斑「黄粽子」"
        U"用时本轮完成正确率次数有效输入按再一你好，小。"
        U"当前选择正在启动换已保存失败请重试等候就绪"
        U"独立模式下桌宠不可用未能启动请查阅说明或通过原版托盘菜单"
        U"切换到文法使用拼音选择候选词输高亮符空格删除错再"
        U"外观与动效猫咪品种交换动画对峙配音开启关闭无法打开减少动态效果正在应用"
        U"键鼠与隐私声音按键气泡暂停键鼠同步键帽刻字隐私模式键盘敲击声"
        U"音色音量段落轴青试听会隐藏按键内容音频设备不可用原版录音未安装";
    for (const char32_t character : chinese) {
        if (character && std::find(characters.begin(), characters.end(), character) == characters.end()) {
            characters.push_back(character);
        }
    }
    return characters;
}

void DrawResults(const Font& font, const TypingSession& session, int top) {
    DrawCard(top);
    DrawLabel(font, u8"本轮完成", 72, top + 14, 25, kInk);

    const int timeX = 72;
    const int accuracyX = timeX + kCardWidth / 3;
    const int inputsX = accuracyX + kCardWidth / 3;
    DrawLabel(font, u8"用时", timeX, top + 52, 21, kMuted);
    DrawLabel(font, u8"正确率", accuracyX, top + 52, 21, kMuted);
    DrawLabel(font, u8"正确次数 / 有效输入", inputsX, top + 52, 21, kMuted);
    DrawLabel(font, TextFormat("%.2f s", session.ElapsedSeconds()), timeX, top + 76, 30, kGreen);
    DrawLabel(font, TextFormat("%.1f%%", session.Accuracy()), accuracyX, top + 76, 30, kGreen);
    DrawLabel(font, TextFormat("%d / %d", static_cast<int>(session.Next()),
                              static_cast<int>(session.Attempts())), inputsX, top + 76, 30, kGreen);

    DrawLabel(font, kRestartHint, 72, top + 120, 24, kGreen);
}

bool IsPracticeCharacter(Page page, int character) {
    if (page == Page::English) {
        return character >= ' ' && character <= '~';
    }
    const bool han = (character >= 0x3400 && character <= 0x9fff) ||
                     (character >= 0xf900 && character <= 0xfaff) ||
                     (character >= 0x20000 && character <= 0x323af);
    const bool punctuation = (character >= 0x3001 && character <= 0x303f) ||
                             (character >= 0xff01 && character <= 0xff0f) ||
                             (character >= 0xff1a && character <= 0xff20) ||
                             (character >= 0xff3b && character <= 0xff40) ||
                             (character >= 0xff5b && character <= 0xff65) ||
                             (character >= 0x2010 && character <= 0x2027) ||
                             (character >= '!' && character <= '/') ||
                             (character >= ':' && character <= '@') ||
                             (character >= '[' && character <= '`') ||
                             (character >= '{' && character <= '~');
    return han || punctuation;
}

void DrawCharacter(const Font& font, char32_t character, Rectangle cell, int fontSize, Color color) {
    if (character == ' ') {
        constexpr int markWidth = 22;
        const int x = static_cast<int>(cell.x + (cell.width - markWidth) / 2);
        const int y = static_cast<int>(cell.y + cell.height / 2);
        DrawRectangle(x, y, 2, 8, color);
        DrawRectangle(x + markWidth - 2, y, 2, 8, color);
        DrawRectangle(x, y + 6, markWidth, 2, color);
        return;
    }

    int bytes = 0;
    const char* glyph = CodepointToUTF8(static_cast<int>(character), &bytes);
    const float x = cell.x + (cell.width - LabelWidth(font, glyph, fontSize)) / 2;
    const float y = cell.y + (cell.height - fontSize) / 2;
    DrawLabel(font, glyph, x, y, fontSize, color);
}

constexpr float kCellWidth = 48;
constexpr float kCellGap = 7;

Rectangle LetterCell(const TypingSession& session, std::size_t index, int top) {
    const float width = session.Sentence().size() * (kCellWidth + kCellGap) - kCellGap;
    return {(kWidth - width) / 2 + index * (kCellWidth + kCellGap),
            static_cast<float>(top + 43), kCellWidth, 49};
}

void DrawExercise(const Font& font, const Font& wrongFont, const TypingSession& session, Page page, int top) {
    DrawCard(top);
    DrawLabel(font, kEntries[page == Page::Chinese ? 0 : 1], 72, top + 11, 25, kInk);
    const char* progress = TextFormat("%d / %d", static_cast<int>(session.Next()),
                                     static_cast<int>(session.Sentence().size()));
    DrawLabel(font, progress, kWidth - 72 - LabelWidth(font, progress, 18), top + 15, 18, kMuted);

    for (std::size_t index = 0; index < session.Sentence().size(); ++index) {
        const bool current = index == session.Next();
        const bool done = index < session.Next();
        const bool wrong = current && session.Incorrect();
        const Rectangle cell = LetterCell(session, index, top);
        const Color accent = wrong ? kError : kGreen;
        DrawRectangleRec(cell, done ? kLightGreen : Color{246, 233, 202, 255});
        if (current) {
            DrawRectangleLinesEx(cell, 3, accent);
        }

        DrawCharacter(font, session.Sentence()[index], cell, 32, current ? accent : kInk);
        if (wrong) {
            const Rectangle typed{cell.x, cell.y + cell.height + 4, cell.width, 33};
            DrawRectangleRec(typed, {255, 226, 208, 255});
            DrawRectangleLinesEx(typed, 2, kError);
            DrawCharacter(wrongFont, session.LastCharacter(), typed, 26, kError);
        }
    }

    const char* hint = session.Sentence()[session.Next()] == U' ' ? u8"按 Space 输入空格" : u8"输入高亮字符";
    if (page == Page::Chinese) hint = u8"使用拼音，选择候选词";
    if (session.Incorrect()) hint = u8"按 Backspace 删除错字，再输入";
    DrawLabel(font, hint, 72, top + 134, 22, session.Incorrect() ? kError : kMuted);
    const char* ime = page == Page::Chinese ? u8"Win+Space  切换到中文输入法" : u8"Win+Space  切换到英文输入";
    DrawLabel(font, ime, kWidth - 72 - LabelWidth(font, ime, 20), top + 135, 20, kMuted);
}

Camera2D FitLayout(int width, int height) {
    const float scale = std::min(static_cast<float>(width) / kWidth,
                                 static_cast<float>(height) / kHeight);
    const Vector2 offset{(width - kWidth * scale) / 2, (height - kHeight * scale) / 2};
    return {offset, {}, 0, scale};
}

struct SettingsRow {
    CatSetting setting;
    const char* label;
};

constexpr SettingsRow kAppearanceRows[]{
    {CatSetting::Breed, u8"猫咪品种"},
    {CatSetting::Handover, u8"交换动画"},
    {CatSetting::DuelVoice, u8"对峙配音"},
    {CatSetting::ReducedMotion, u8"减少动态效果"},
};
constexpr SettingsRow kInputRows[]{
    {CatSetting::KeyBubbles, u8"按键气泡"},
    {CatSetting::KeyLabels, u8"键帽刻字"},
    {CatSetting::Paused, u8"暂停键鼠同步"},
    {CatSetting::Privacy, u8"隐私模式"},
};

void DrawSettingRow(const Font& font, ClackCompanion& companion, const SettingsRow& row, float y,
                    Vector2 mouse, bool clicked, bool enabled) {
    const int current = companion.Preference(row.setting);
    DrawLine(174, y - 3, 946, y - 3, Color{202, 180, 142, 255});
    DrawLabel(font, row.label, 174, y + 5, 24, kInk);
    const auto button = [&](Rectangle box, const char* label, CatSetting setting, int value,
                            bool selected = false, bool available = true) {
        DrawButton(font, box, label, mouse, selected, enabled && available);
        if (enabled && available && clicked && CheckCollisionPointRec(mouse, box)) {
            companion.SetPreference(setting, value);
        }
    };
    if (row.setting == CatSetting::Breed) {
        const Rectangle boxes[]{{450, y, 112, 31}, {573, y, 121, 31}, {705, y, 239, 31}};
        for (int index = 0; index < 3; ++index) {
            button(boxes[index], kCats[index], row.setting, index, current == index);
        }
    } else {
        button({813, y, 131, 31}, current ? u8"开启" : u8"关闭", row.setting, !current, current != 0);
    }
}

void DrawSoundRows(const Font& font, PracticeAudio& audio, float top, Vector2 mouse, bool clicked) {
    auto options = audio.Options();
    const auto button = [&](Rectangle box, const char* label, bool selected = false, bool enabled = true) {
        DrawButton(font, box, label, mouse, selected, enabled);
        return clicked && enabled && CheckCollisionPointRec(mouse, box);
    };
    const char* labels[]{u8"键盘敲击声", u8"键盘音色", u8"键盘音量"};
    for (int row = 0; row < 3; ++row) {
        const float y = top + 36 * row;
        DrawLine(174, y - 3, 946, y - 3, Color{202, 180, 142, 255});
        DrawLabel(font, labels[row], 174, y + 5, 24, kInk);
    }
    bool changed = false;
    if (button({813, top, 131, 31}, options.enabled ? u8"开启" : u8"关闭", options.enabled)) {
        options.enabled = !options.enabled;
        changed = true;
    }
    const float toneY = top + 36;
    const char* tones[]{u8"MX Clear 段落轴", u8"MX Blue 青轴"};
    for (int index = 0; index < 2; ++index) {
        if (button({558.0f + index * 166, toneY, 156, 31}, tones[index], options.tone == index) &&
            options.tone != index) {
            options.tone = index;
            changed = true;
        }
    }
    if (button({884, toneY, 60, 31}, u8"试听", false, audio.Ready() && options.volume > 0)) {
        audio.Play(true);
    }
    const float volumeY = top + 72;
    const char* volume = TextFormat("%d%%", options.volume);
    DrawLabel(font, volume, 868 - LabelWidth(font, volume, 22) / 2, volumeY + 5, 22, kGreen);
    if (button({790, volumeY, 40, 31}, "-", false, options.volume > 0)) {
        options.volume = std::max(0, options.volume - 10);
        changed = true;
    } else if (button({904, volumeY, 40, 31}, "+", false, options.volume < 100)) {
        options.volume = std::min(100, options.volume + 10);
        changed = true;
    }
    if (changed) audio.SetOptions(options);
}

void DrawChoices(const Font& font, Page page, ClackCompanion* companion, PracticeAudio& audio, Vector2 mouse,
                 bool clicked, SettingsTab& tab) {
    if (page == Page::Home) {
        for (int index = 0; index < 3; ++index) {
            DrawButton(font, ChoiceButton(index), kEntries[index], mouse);
        }
        return;
    }
    const char* tabs[]{u8"外观与动效", u8"键鼠与隐私", u8"声音"};
    const Rectangle tabButtons[]{{174, 431, 151, 34}, {337, 431, 151, 34}, {500, 431, 151, 34}};
    if (clicked) {
        for (int index = 0; index < 3; ++index) {
            if (CheckCollisionPointRec(mouse, tabButtons[index])) tab = static_cast<SettingsTab>(index);
        }
    }
    const int count = tab == SettingsTab::Sound ? 3 : 4;
    const Rectangle panel{147, 412, 826, static_cast<float>(73 + count * 36)};
    DrawRectangleRec(panel, kPaper);
    DrawRectangleLinesEx(panel, 1, kMuted);
    for (int index = 0; index < 3; ++index) {
        DrawButton(font, tabButtons[index], tabs[index], mouse, tab == static_cast<SettingsTab>(index));
    }
    if (tab == SettingsTab::Sound) {
        DrawSoundRows(font, audio, 480, mouse, clicked);
        if (!audio.Ready()) {
            const char* status = audio.HasRecordings() ? u8"音频设备不可用" : u8"原版录音未安装";
            DrawLabel(font, status, 147, panel.y + panel.height + 9, 22, kError);
        }
        return;
    }
    if (!companion) {
        DrawLabel(font, u8"独立模式下桌宠不可用", 174, 507, 25, kMuted);
        return;
    }
    const bool enabled = companion->Ready() && companion->SettingsStatus() != SettingChange::Applying;
    const SettingsRow* rows = tab == SettingsTab::Appearance ? kAppearanceRows : kInputRows;
    for (int index = 0; index < count; ++index) {
        DrawSettingRow(font, *companion, rows[index], 480.0f + index * 36, mouse, clicked, enabled);
    }
    const float statusY = panel.y + panel.height + 9;
    if (companion->SettingsStatus() == SettingChange::Failed) {
        DrawLabel(font, u8"设置失败，请重试", 147, statusY, 22, kError);
    } else if (companion->SettingsStatus() == SettingChange::Applying) {
        DrawLabel(font, u8"正在应用设置", 147, statusY, 22, kMuted);
    } else if (tab == SettingsTab::Input && companion->Preference(CatSetting::Privacy)) {
        DrawLabel(font, u8"隐私模式会隐藏按键内容", 147, statusY, 22, kMuted);
    }
}
}  // namespace

int main(int argc, char* argv[]) {
    const bool practiceOnly = argc > 1 && std::string_view(argv[1]) == "--practice-only";
    const auto desktop = GetDesktopWorkArea();
    const auto initial = FitLayout(std::clamp(desktop.width - 32, 1, kWidth),
                                   std::clamp(desktop.height - 64, 1, kHeight));
    const int width = std::max(1, static_cast<int>(kWidth * initial.zoom));
    const int height = std::max(1, static_cast<int>(kHeight * initial.zoom));
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(width, height, "Cat Paw Typing");
    SetWindowPosition(desktop.x + (desktop.width - width) / 2,
                      desktop.y + (desktop.height - height) / 2);
    SetWindowMinSize(std::min(width, 640), std::min(height, 435));
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    auto characters = InterfaceCharacters();
    const Font font = LoadWindowsFont({kPreferredFont, "Deng.ttf", "simhei.ttf"},
                                     characters.data(), static_cast<int>(characters.size()));
    Font wrongFont = GetFontDefault();
    int wrongGlyph = 0;
    {
        WindowsInput ime(GetWindowHandle());
        PracticeAudio audio;
        Page page = Page::Home;
        SettingsTab settingsTab = SettingsTab::Appearance;
        std::optional<TypingSession> session;
        std::optional<ClackCompanion> companion;
        if (!practiceOnly) {
            companion.emplace();
        }
        const int keyboardTop = practiceOnly ? (kHeight - (kCardTop - kKeyboardTop + kCardHeight)) / 2
                                             : kKeyboardTop;
        const int exerciseTop = keyboardTop + (kCardTop - kKeyboardTop);

        while (!WindowShouldClose()) {
            const Camera2D layout = FitLayout(GetScreenWidth(), GetScreenHeight());
            const Vector2 mouse = GetScreenToWorld2D(GetMousePosition(), layout);
            const bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            const bool settingsClicked = clicked && page == Page::Settings;
            const bool canUseCommands = !ime.BlocksCommands();
            const bool wasComplete = session && session->Complete();
            bool receivedCharacter = false;
            if (session) {
                for (int index = 0; index < ime.KeyPresses(); ++index) audio.Play();
            }
            if (session && canUseCommands && IsKeyPressed(KEY_BACKSPACE)) {
                session->Backspace();
            }
            for (int character = GetCharPressed(); character != 0; character = GetCharPressed()) {
                if (session && IsPracticeCharacter(page, character)) {
                    receivedCharacter = true;
                    session->Submit(character);
                }
            }
            if (wasComplete && canUseCommands && !receivedCharacter &&
                (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) {
                session->Reset();
            }

            if (page != Page::Home &&
                ((clicked && CheckCollisionPointRec(mouse, kHomeButton)) ||
                 (canUseCommands && !receivedCharacter && IsKeyPressed(KEY_ESCAPE)))) {
                if (page == Page::Chinese) ime.LeaveChinese();
                session.reset();
                page = Page::Home;
            } else if (clicked && page == Page::Home) {
                for (int index = 0; index < 3; ++index) {
                    if (!CheckCollisionPointRec(mouse, ChoiceButton(index))) continue;
                    page = static_cast<Page>(index + 1);
                    if (page == Page::Chinese) {
                        ime.EnterChinese();
                        session.emplace(kChineseSentence);
                    } else if (page == Page::English) {
                        session.emplace(kEnglishSentence);
                    }
                    break;
                }
            }

            if (session && !session->Complete()) {
                const Rectangle cell = LetterCell(*session, session->Next(), exerciseTop);
                const Vector2 top = GetWorldToScreen2D({cell.x, cell.y}, layout);
                const Vector2 bottom = GetWorldToScreen2D({cell.x, cell.y + cell.height}, layout);
                ime.PlaceCandidates(std::lround(top.x), std::lround(top.y), std::lround(bottom.y));
            }
            ime.EndFrame();

            const int typed = session && session->Incorrect() ? static_cast<int>(session->LastCharacter()) : 0;
            const bool needsGlyph = typed && std::find(characters.begin(), characters.end(), typed) == characters.end();
            if (needsGlyph && typed != wrongGlyph) {
                UnloadFont(wrongFont);
                wrongGlyph = typed;
                int glyphs[]{typed, '?'};
                wrongFont = LoadWindowsFont({kPreferredFont, "Deng.ttf", "simhei.ttf"}, glyphs, 2);
            }
            if (companion) {
                const int previewTop = std::lround(layout.offset.y + kPreviewTop * layout.zoom);
                const int previewBottom = std::lround(layout.offset.y + kKeyboardTop * layout.zoom);
                companion->Update(GetWindowHandle(), previewTop, previewBottom - previewTop);
            }

            BeginDrawing();
            ClearBackground(kWall);
            BeginMode2D(layout);
            DrawRoom(font, session ? &*session : nullptr);
            if (companion && !companion->Ready()) {
                const char* status = companion->Starting()
                    ? u8"桌宠正在启动"
                    : u8"桌宠未能启动，请查阅说明";
                DrawCentered(font, status, 220, 22, kMuted);
            }
            if (page != Page::Home) {
                DrawButton(font, kHomeButton, u8"返回主界面", mouse);
            }
            if (!session) {
                DrawChoices(font, page, companion ? &*companion : nullptr, audio, mouse, settingsClicked, settingsTab);
            } else {
                DrawKeyboardGuide(font, keyboardTop, session->Incorrect());
                if (session->Complete()) {
                    DrawResults(font, *session, exerciseTop);
                } else {
                    DrawExercise(font, needsGlyph ? wrongFont : font, *session, page, exerciseTop);
                }
            }
            EndMode2D();
            EndDrawing();
        }
    }

    UnloadFont(wrongFont);
    UnloadFont(font);
    CloseWindow();
    return 0;
}
