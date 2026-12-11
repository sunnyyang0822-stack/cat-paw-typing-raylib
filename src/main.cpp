#include "CatPreview.hpp"
#include "CustomPractice.hpp"
#include "PracticeAudio.hpp"
#include "PracticeData.hpp"
#include "QuestionSource.hpp"
#include "TypingRound.hpp"
#include "UiMotion.hpp"
#include "WinInput.hpp"
#include "WindowsPracticeImport.hpp"
#include "raylib.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <future>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr int kWidth = 1120;
constexpr int kHeight = 760;
constexpr int kCenter = kWidth / 2;
constexpr int kPreviewTop = 59;
constexpr int kPreviewBottom = 393;
constexpr int kBeginnerPreviewBottom = 373;
constexpr int kCardLeft = 46;
constexpr int kCardWidth = kWidth - 2 * kCardLeft;
constexpr int kKeyboardTop = 346;
constexpr int kExerciseTop = 534;
constexpr int kExerciseHeight = 198;
constexpr int kMistakesTop = 296;
constexpr std::size_t kErrorsPerPage = 3;
constexpr Rectangle kRestartButton{842, 91, 232, 56};
constexpr Rectangle kMistakePracticeButton{74, 625, 229, 46};
constexpr Rectangle kReportButton{317, 625, 195, 46};
constexpr Rectangle kReportPrev{734, 625, 100, 46};
constexpr Rectangle kReportNext{946, 625, 100, 46};
constexpr char kPreferredFont[] = "yezigongchangkuailexingqiuti.ttf";

enum class Page { Home, Chinese, English, Custom, Mine, Settings };
constexpr std::array kEntries{u8"中文打字练习", u8"英文打字练习", u8"自定义练习文本", u8"我的", u8"设置"};
constexpr std::array kEntryMotion{
    MotionButton::HomeChinese, MotionButton::HomeEnglish, MotionButton::HomeCustom,
    MotionButton::HomeMine, MotionButton::HomeSettings,
};
constexpr std::array kModeMotion{MotionButton::Beginner, MotionButton::Paragraph};
constexpr int kEntryCount = static_cast<int>(kEntries.size());
constexpr const char* kCats[]{u8"黑猫", u8"暹罗猫", u8"橘白虎斑「黄粽子」"};
constexpr Rectangle kHomeButton{243, 12, 160, 34};
enum class SettingsTab { Appearance, Input, Sound };
enum class MineTab { Queue, Rhythm };

constexpr Color kInk{31, 40, 30, 255};
constexpr Color kGreen{34, 83, 65, 255};
constexpr Color kLightGreen{221, 232, 212, 255};
constexpr Color kMuted{73, 75, 57, 255};
constexpr Color kWall{248, 234, 204, 255};
constexpr Color kPaper{255, 246, 225, 255};
constexpr Color kCream{255, 250, 236, 255};
constexpr Color kLine{202, 180, 142, 255};
constexpr Color kSoftLine{217, 202, 172, 255};
constexpr Color kDesk{241, 224, 188, 255};
constexpr Color kGreenHover{47, 104, 80, 255};
constexpr Color kOrange{190, 101, 48, 255};
constexpr Color kError{175, 50, 36, 255};
constexpr Color kErrorPaper{255, 226, 208, 255};
constexpr float kSmallText = 21;
constexpr float kButtonText = 26;
constexpr float kHeadingText = 42;

struct ParagraphPosition {
    float x;
    float width;
    std::size_t row;
};

struct RoundPlan {
    RoundMode mode = RoundMode::Beginner;
    std::vector<const Question*> questions;
    std::vector<std::size_t> questionStarts;
    std::vector<ParagraphPosition> paragraphPositions;
    int paragraphTextSize = 0;
    float paragraphRowHeight = 0;

    std::size_t QuestionIndex(std::size_t position) const {
        const auto nextStart = std::upper_bound(questionStarts.begin(), questionStarts.end(), position);
        const auto nextIndex = nextStart - questionStarts.begin();
        return static_cast<std::size_t>(nextIndex - 1);
    }
};

enum class CaseSwitch { None, Uppercase, Lowercase };

struct KeyHint {
    char physical = '\0';
    CaseSwitch caseSwitch = CaseSwitch::None;
    bool shift = false;
};

struct PinyinHint {
    std::string letters;
    char next = '\0';
    bool chooseCandidate = false;
    bool unexpected = false;
};

constexpr float kTextSpacing = 1.0f;

float LabelWidth(const Font& font, const char* text, float size) {
    return MeasureTextEx(font, text, size, kTextSpacing).x;
}

void DrawLabel(const Font& font, const char* text, float x, float y, float size, Color color) {
    DrawTextEx(font, text, {std::round(x), std::round(y)}, size, kTextSpacing, color);
}

void DrawSurface(Rectangle bounds, Color fill, Color border, float stroke = 1.5f) {
    DrawRectangleRec(bounds, border);
    DrawRectangleRec({bounds.x + stroke, bounds.y + stroke, bounds.width - 2 * stroke,
                      bounds.height - 2 * stroke}, fill);
}

void DrawRoom(const Font& font, const TypingRound* session, float timerOpacity) {
    DrawLabel(font, u8"猫爪打字练习", 46, 17, 28, kGreen);
    if (session && session->Started()) {
        const char* timer = TextFormat(u8"用时  %.2f s", session->ElapsedSeconds());
        constexpr float size = 22;
        DrawLabel(font, timer, kWidth - 46 - LabelWidth(font, timer, size), 21, size, Fade(kGreen, timerOpacity));
    }
    DrawLine(46, 53, kWidth - 46, 53, kLine);
}

Rectangle ChoiceButton(int index) {
    constexpr Rectangle buttons[]{
        {206, 470, 346, 78}, {568, 470, 346, 78},
        {206, 565, 264, 50}, {486, 565, 206, 50}, {708, 565, 206, 50},
    };
    return buttons[index];
}

Rectangle ModeButton(int index) {
    return {288.0f + index * 284, 507, 260, 66};
}

enum class ButtonStyle { Secondary, Primary };

void DrawButton(const Font& font, Rectangle bounds, const char* label, Vector2 mouse,
                bool selected = false, bool enabled = true, ButtonStyle style = ButtonStyle::Secondary,
                const ButtonMotion* motion = nullptr, MotionButton id = MotionButton::None) {
    const bool hovered = enabled && CheckCollisionPointRec(mouse, bounds);
    const bool active = selected || hovered;
    const bool primary = enabled && style == ButtonStyle::Primary;
    const Color fill = primary ? (hovered ? kGreenHover : kGreen) :
                       active ? kLightGreen : enabled ? kCream : kPaper;
    const bool outlined = enabled && motion && motion->PressedOutline(id);
    if (enabled && motion) bounds = ShiftDown(bounds, motion->SurfaceOffset(id));
    DrawSurface(bounds, fill, outlined ? kOrange : primary || active ? kGreen : enabled ? kLine : kSoftLine,
                outlined ? 3 : active ? 2 : 1.5f);
    const float size = bounds.height >= 70 ? 36 : bounds.height > 40 ? kButtonText : kSmallText;
    DrawLabel(font, label, bounds.x + (bounds.width - LabelWidth(font, label, size)) / 2,
              bounds.y + (bounds.height - size) / 2, size, primary ? kCream : enabled ? kInk : kMuted);
}

void DrawCentered(const Font& font, const char* text, int y, float size, Color color) {
    DrawLabel(font, text, kCenter - LabelWidth(font, text, size) / 2, y, size, color);
}

constexpr int kKeyRowHeight = 34;
constexpr int kKeyGap = 4;

void DrawKey(const Font& font, const char* label, int x, int y, int width, int height, bool target) {
    DrawRectangle(x, y + 2, width, height, target ? kGreenHover : kLine);
    DrawSurface({static_cast<float>(x), static_cast<float>(y), static_cast<float>(width),
                 static_cast<float>(height)}, target ? kGreen : kCream, target ? kGreen : kSoftLine, 1);
    const std::string_view text(label);
    const bool shortLabel = text.size() <= 2 || (text.size() == 3 && text[1] == ' ');
    int fontSize = shortLabel ? 22 : 18;
    while (fontSize > 10 && LabelWidth(font, label, fontSize) > width - 8) {
        --fontSize;
    }
    DrawLabel(font, label, x + (width - LabelWidth(font, label, fontSize)) / 2,
              y + (height - fontSize) / 2, fontSize, target ? kCream : kInk);
}

struct Key {
    const char* label;
    float units = 1;
};

bool IsTargetKey(std::string_view label, KeyHint hint) {
    if (hint.caseSwitch != CaseSwitch::None) return label == "Caps Lock";
    if (hint.shift && (label == "Left Shift" || label == "Right Shift")) {
        constexpr std::string_view leftHand = "`12345";
        const bool useRightShift = leftHand.find(hint.physical) != std::string_view::npos;
        return label == (useRightShift ? "Right Shift" : "Left Shift");
    }
    if (label == "Space") return hint.physical == ' ';
    return (label.size() <= 2 || (label.size() == 3 && label[1] == ' ')) && label.front() == hint.physical;
}

void DrawKeyRow(const Font& font, int left, int y, int unit, std::initializer_list<Key> keys, KeyHint hint) {
    int x = left;
    for (const Key& key : keys) {
        const int width = std::lround(unit * key.units);
        DrawKey(font, key.label, x, y, width - kKeyGap, kKeyRowHeight - kKeyGap,
                IsTargetKey(key.label, hint));
        x += width;
    }
}

void DrawKeyboardGuide(const Font& font, int top, KeyHint hint = {}) {
    constexpr int mainUnit = 64;
    constexpr int fullWidth = 15 * mainUnit - kKeyGap;
    constexpr int main = (kWidth - fullWidth) / 2;
    DrawSurface({kCardLeft, static_cast<float>(top - 10), kCardWidth, 188}, kDesk, kLine);
    const int numbers = top;
    const int upper = numbers + kKeyRowHeight;
    const int home = upper + kKeyRowHeight;
    const int lower = home + kKeyRowHeight;
    const int bottom = lower + kKeyRowHeight;

    DrawKeyRow(font, main, numbers, mainUnit,
               {{"` ~"}, {"1 !"}, {"2 @"}, {"3 #"}, {"4 $"}, {"5 %"}, {"6 ^"}, {"7 &"},
                {"8 *"}, {"9 ("}, {"0 )"}, {"- _"}, {"= +"}, {"Backspace", 2}}, hint);
    DrawKeyRow(font, main, upper, mainUnit,
               {{"Tab", 1.5f}, {"Q"}, {"W"}, {"E"}, {"R"}, {"T"}, {"Y"}, {"U"}, {"I"},
                {"O"}, {"P"}, {"[{"}, {"]}"}, {"\\|", 1.5f}}, hint);
    DrawKeyRow(font, main, home, mainUnit,
               {{"Caps Lock", 1.75f}, {"A"}, {"S"}, {"D"}, {"F"}, {"G"}, {"H"}, {"J"},
                {"K"}, {"L"}, {";:"}, {"'\""}, {"Enter", 2.25f}}, hint);
    DrawKeyRow(font, main, lower, mainUnit,
               {{"Left Shift", 2.25f}, {"Z"}, {"X"}, {"C"}, {"V"}, {"B"}, {"N"}, {"M"},
                {",<"}, {".>"}, {"/?"}, {"Right Shift", 2.75f}}, hint);
    DrawKeyRow(font, main, bottom, mainUnit,
               {{"Ctrl", 1.25f}, {"Win", 1.25f}, {"Alt", 1.25f}, {"Space", 6.25f},
                {"Alt", 1.25f}, {"Win", 1.25f}, {"Menu", 1.25f}, {"Ctrl", 1.25f}}, hint);
}

void DrawCard(int top, int height) {
    DrawSurface({kCardLeft, static_cast<float>(top), kCardWidth, static_cast<float>(height)}, kPaper, kLine);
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
            const Font font = LoadFontEx(path.c_str(), 64, characters, count);
            if (font.texture.id != GetFontDefault().texture.id) {
                SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
                return font;
            }
        }
    }
    return GetFontDefault();
}

bool FontHasCharacter(const Font& font, int character) {
    const auto index = GetGlyphIndex(font, character);
    return font.glyphs[index].value == character && font.recs[index].width > 0;
}

class PracticeGlyphs {
public:
    ~PracticeGlyphs() {
        UnloadFont(preferred_);
        UnloadFont(fallback_);
    }

    void Update(const std::vector<int>& characters) {
        if (std::includes(loaded_.begin(), loaded_.end(), characters.begin(), characters.end())) return;
        UnloadFont(preferred_);
        UnloadFont(fallback_);
        loaded_ = characters;
        auto requested = characters;
        requested.push_back('?');
        preferred_ = LoadWindowsFont({kPreferredFont}, requested.data(), static_cast<int>(requested.size()));
        requested.erase(std::remove_if(requested.begin(), requested.end(),
                                       [&](int cp) { return cp != '?' && FontHasCharacter(preferred_, cp); }),
                        requested.end());
        fallback_ = requested.size() > 1 ? LoadWindowsFont({"Deng.ttf", "simhei.ttf"},
                                                           requested.data(), static_cast<int>(requested.size()))
                                         : GetFontDefault();
    }

    const Font& For(const Font& base, char32_t character) const {
        const auto codepoint = static_cast<int>(character);
        if (!std::binary_search(loaded_.begin(), loaded_.end(), codepoint)) return base;
        return FontHasCharacter(preferred_, codepoint) ? preferred_ : fallback_;
    }

private:
    Font preferred_ = GetFontDefault();
    Font fallback_ = GetFontDefault();
    std::vector<int> loaded_;
};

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
        U"音色音量段落轴青试听会隐藏按键内容音频设备不可用原版录音未安装"
        U"错键分析应实际本轮没有错键练我的易错本轮全对当前语言题库暂无匹配"
        U"新手入门段落练习返回模式页第句累计有效输入选词请在候选中退格修正"
        U"拼音推荐查看全部错题常见错误上一页下一页完整错题明细继续更正大小写当前开关住"
        U"自定义文本正文导入本地文件开始滚动阅读换行读取失败格式无效无法录入保留上次已导入预览选择字符第个里含窗改并照片核取照识别此缺耗组支持更先获：、"
        U"复习队列记录读取失败保存失败尚无优先级连续"
        U"完成有错题的练习后会在这里看到记录"
        U"节奏暂无练习历史完成一轮练习后即可查看上一轮下一轮共第"
        U"每秒正确提交字符数练习时间秒前一段后一段·也可";
    const auto addCharacters = [&](std::u32string_view text) {
        for (const char32_t character : text) {
            const int codepoint = static_cast<int>(character);
            if (std::find(characters.begin(), characters.end(), codepoint) == characters.end()) {
                characters.push_back(codepoint);
            }
        }
    };
    addCharacters(chinese);
    for (const auto& question : kChineseShorts) addCharacters(question.text);
    for (const auto& question : kChineseParagraphs) addCharacters(question.text);
    std::sort(characters.begin(), characters.end());
    return characters;
}

void DrawCharacter(const Font& font, char32_t character, Rectangle cell, int fontSize, Color color) {
    if (character == U'↵') {
        const int x = static_cast<int>(cell.x + cell.width / 2);
        const int y = static_cast<int>(cell.y + cell.height / 2);
        DrawLine(x + 6, y - 6, x + 6, y + 4, color);
        DrawLine(x - 6, y + 4, x + 6, y + 4, color);
        DrawLine(x - 6, y + 4, x - 2, y, color);
        DrawLine(x - 6, y + 4, x - 2, y + 8, color);
        return;
    }
    if (character == ' ') {
        const int markWidth = std::clamp(static_cast<int>(cell.width) - 2, 4, 22);
        const int x = static_cast<int>(cell.x + (cell.width - markWidth) / 2);
        const int y = static_cast<int>(cell.y + cell.height / 2);
        DrawRectangle(x, y, 2, 8, color);
        DrawRectangle(x + markWidth - 2, y, 2, 8, color);
        DrawRectangle(x, y + 6, markWidth, 2, color);
        return;
    }

    int bytes = 0;
    const auto codepoint = static_cast<int>(character);
    const char* glyph = FontHasCharacter(font, codepoint) ? CodepointToUTF8(codepoint, &bytes) : "?";
    const float x = cell.x + (cell.width - LabelWidth(font, glyph, fontSize)) / 2;
    const float y = cell.y + (cell.height - fontSize) / 2;
    DrawLabel(font, glyph, x, y, fontSize, color);
}

constexpr Rectangle kMineTabs[]{{176, 70, 132, 36}, {320, 70, 132, 36}};
constexpr std::size_t kQueuePageSize = 7;
constexpr Rectangle kQueueLanguages[]{{76, 170, 104, 34}, {191, 170, 104, 34}};
constexpr Rectangle kQueuePrev{741, 639, 93, 34};
constexpr Rectangle kQueueNext{945, 639, 93, 34};

void DrawQueue(const Font& font, const PracticeData& profile, PracticeLanguage language,
               const std::vector<ReviewEntry>& queue, std::size_t page, Vector2 mouse) {
    DrawButton(font, kQueueLanguages[0], u8"中文", mouse, language == PracticeLanguage::Chinese);
    DrawButton(font, kQueueLanguages[1], u8"英文", mouse, language == PracticeLanguage::English);
    if (queue.empty()) {
        if (!profile.ReadFailed()) {
            DrawLabel(font, u8"尚无复习记录", 76, 246, 24, kMuted);
            DrawLabel(font, u8"完成有错题的练习后，会在这里看到记录。", 76, 283, 20, kMuted);
        }
        return;
    }
    DrawLabel(font, u8"应输入", 86, 248, 21, kMuted);
    DrawLabel(font, u8"优先级", 438, 248, 21, kMuted);
    DrawLabel(font, u8"连续正确复习", 736, 248, 21, kMuted);
    const std::size_t first = page * kQueuePageSize;
    const std::size_t last = std::min(queue.size(), first + kQueuePageSize);
    for (std::size_t index = first; index < last; ++index) {
        const auto& entry = queue[index];
        const int y = 279 + static_cast<int>(index - first) * 48;
        DrawLine(76, y, 1038, y, {202, 180, 142, 255});
        const int codepoint = static_cast<int>(entry.character);
        if (entry.character == U'\n') {
            DrawLabel(font, u8"换行", 86, y + 12, 23, kInk);
        } else if (entry.character != U' ' && !FontHasCharacter(font, codepoint)) {
            DrawLabel(font, TextFormat("U+%04X", static_cast<unsigned int>(entry.character)), 86, y + 12, 23, kInk);
        } else {
            DrawCharacter(font, entry.character, {82, static_cast<float>(y + 6), 46, 36}, 25, kInk);
            if (entry.character == U' ') DrawLabel(font, u8"空格", 133, y + 14, 19, kMuted);
        }
        DrawLabel(font, TextFormat("%zu", entry.priority), 438, y + 10, 25, kGreen);
        DrawLabel(font, TextFormat("%u / 2", entry.cleanRounds), 736, y + 12, 22, kInk);
    }
    const std::size_t pages = (queue.size() - 1) / kQueuePageSize + 1;
    if (pages > 1) {
        DrawButton(font, kQueuePrev, u8"上一页", mouse, false, page > 0);
        DrawLabel(font, TextFormat("%zu / %zu", page + 1, pages), 855, 647, 20, kMuted);
        DrawButton(font, kQueueNext, u8"下一页", mouse, false, page + 1 < pages);
    }
}

constexpr Rectangle kOlderRound{828, 146, 97, 34};
constexpr Rectangle kNewerRound{941, 146, 97, 34};
constexpr Rectangle kEarlierBuckets{745, 642, 97, 34};
constexpr Rectangle kLaterBuckets{941, 642, 97, 34};
constexpr std::uint64_t kChartPageSize = 24;

std::uint64_t LastRhythmBucket(const PracticeRoundSummary& round) {
    return round.durationMs / kBucketMs;
}

void DrawRhythmChart(const Font& font, const PracticeRoundSummary& round, std::uint64_t page) {
    constexpr Rectangle chart{147, 272, 866, 298};
    const auto first = page * kChartPageSize;
    const auto bucketCount = LastRhythmBucket(round) + 1;
    const auto visible = std::min(kChartPageSize, bucketCount - first);
    const float width = chart.width / static_cast<float>(visible);
    float peak = 1;
    for (const auto& [bucket, count] : round.correctByBucket) {
        peak = std::max(peak, static_cast<float>(count));
    }
    const float step = std::ceil(peak / 4);
    const int ticks = static_cast<int>(std::ceil(peak / step));
    const float scale = chart.height / (ticks * step);

    DrawLabel(font, u8"每秒正确提交字符数", 76, 232, 21, kMuted);
    const float bottom = chart.y + chart.height;
    for (int tick = 0; tick <= ticks; ++tick) {
        const float value = tick * step;
        const float y = bottom - value * scale;
        DrawLine(chart.x, y, chart.x + chart.width, y, tick == 0 ? kMuted : kLightGreen);
        const char* label = TextFormat("%.0f", static_cast<double>(value));
        DrawLabel(font, label, chart.x - 12 - LabelWidth(font, label, 18), y - 9, 18, kMuted);
    }
    DrawLine(chart.x, chart.y, chart.x, bottom, kMuted);

    const float barWidth = std::min(78.0f, width * 0.72f);
    auto bar = round.correctByBucket.lower_bound(first);
    for (; bar != round.correctByBucket.end() && bar->first < first + visible; ++bar) {
        const float center = chart.x + (bar->first - first + 0.5f) * width;
        const float height = scale * bar->second;
        const float y = bottom - height;
        DrawRectangleRec({center - barWidth / 2, y, barWidth, height}, kGreen);
        if (visible <= 8) {
            const char* label = TextFormat("%zu", bar->second);
            DrawLabel(font, label, center - LabelWidth(font, label, 18) / 2, y - 21, 18, kGreen);
        }
    }

    const std::uint64_t stride = visible <= 8 ? 1 : 4;
    for (std::uint64_t index = 0; index <= visible; ++index) {
        if (index != visible && index % stride) continue;
        if (index + stride > visible && index != visible && index != 0) continue;
        const float x = chart.x + index * width;
        DrawLine(x, bottom, x, bottom + 6, kMuted);
        const char* label = TextFormat("%llu", static_cast<unsigned long long>(first + index));
        DrawLabel(font, label, x - LabelWidth(font, label, 18) / 2, bottom + 11, 18, kMuted);
    }
    DrawCentered(font, u8"练习时间 (秒)", 608, 21, kMuted);
}

void DrawRhythm(const Font& font, const PracticeData& profile, std::size_t back,
                std::uint64_t page, Vector2 mouse) {
    const auto& history = profile.History();
    if (history.empty()) {
        if (!profile.ReadFailed()) {
            DrawLabel(font, u8"暂无练习历史", 76, 246, 24, kMuted);
            DrawLabel(font, u8"完成一轮练习后即可查看练习节奏。", 76, 283, 20, kMuted);
        }
        return;
    }
    const std::size_t index = history.size() - 1 - back;
    const auto& round = history[index];
    const char* language = round.language == PracticeLanguage::Chinese ? u8"中文" : u8"英文";
    const char* modes[]{u8"新手入门", u8"段落练习", u8"易错键复习"};
    DrawLabel(font, TextFormat(u8"第 %zu 轮 / 共 %zu 轮    %s · %s", index + 1, history.size(),
                              language, modes[static_cast<int>(round.mode)]), 76, 145, 26, kInk);
    DrawLabel(font, TextFormat(u8"用时 %.2f s    正确次数 / 有效输入  %zu / %zu",
                              round.durationMs / 1000.0, round.correctCount, round.inputCount), 76, 187, 21, kMuted);
    DrawButton(font, kOlderRound, u8"上一轮", mouse, false, index > 0);
    DrawButton(font, kNewerRound, u8"下一轮", mouse, false, back > 0);
    DrawRhythmChart(font, round, page);
    const auto lastPage = LastRhythmBucket(round) / kChartPageSize;
    if (lastPage > 0) {
        DrawButton(font, kEarlierBuckets, u8"前一段", mouse, false, page > 0);
        DrawButton(font, kLaterBuckets, u8"后一段", mouse, false, page < lastPage);
        DrawLabel(font, TextFormat("%llu / %llu", static_cast<unsigned long long>(page + 1),
                                  static_cast<unsigned long long>(lastPage + 1)), 854, 650, 19, kMuted);
    }
}

void DrawArrow(int x, int y, Color color) {
    DrawLine(x, y, x + 24, y, color);
    DrawLine(x + 24, y, x + 18, y - 5, color);
    DrawLine(x + 24, y, x + 18, y + 5, color);
}

void DrawErrorCharacter(const Font& font, const PracticeGlyphs& glyphs, char32_t character, int x, int y) {
    if (character == U'\n') character = U'↵';
    const Rectangle box{static_cast<float>(x), static_cast<float>(y), 42, 34};
    DrawRectangleRec(box, {246, 233, 202, 255});
    DrawCharacter(glyphs.For(font, character), character, box, 25, kInk);
    if (character == U' ') DrawLabel(font, u8"空格", x + 49, y + 7, 19, kMuted);
}

void DrawResultMetric(const Font& font, int x, const char* label, const char* value) {
    DrawLabel(font, label, x, 194, 24, kMuted);
    float size = 50;
    while (LabelWidth(font, value, size) > 302) --size;
    DrawLabel(font, value, x, 249 - size / 2, size, kGreen);
}

void DrawResults(const Font& font,
                 const PracticeGlyphs& glyphs,
                 const TypingRound& session,
                 const std::vector<TypingError>& errors,
                 const ReviewSource& mistakePractice,
                 Vector2 mouse,
                 bool fullReport,
                 std::size_t reportPage,
                 const ButtonMotion& motion) {
    DrawRectangle(kCardLeft, 91, 36, 3, kOrange);
    DrawLabel(font, u8"本轮完成", kCardLeft, 102, kHeadingText, kInk);
    DrawButton(font, kRestartButton, u8"再练一轮", mouse, false, true, ButtonStyle::Primary,
               &motion, MotionButton::Restart);
    const char* restartHint = u8"也可按 Enter";
    DrawLabel(font, restartHint, kRestartButton.x + (kRestartButton.width - LabelWidth(font, restartHint, kSmallText)) / 2,
              150, kSmallText, kMuted);

    DrawCard(181, 103);
    DrawResultMetric(font, 74, u8"用时", TextFormat("%.2f s", session.ElapsedSeconds()));
    DrawResultMetric(font, 408, u8"正确率", TextFormat("%.1f%%", session.Accuracy()));
    const char* inputCounts = TextFormat("%zu / %zu", session.CorrectCount(), session.InputCount());
    DrawResultMetric(font, 742, u8"正确次数 / 有效输入", inputCounts);
    DrawLine(380, 198, 380, 267, kSoftLine);
    DrawLine(714, 198, 714, 267, kSoftLine);

    DrawCard(kMistakesTop, 404);
    DrawLabel(font, fullReport ? u8"完整错题明细" : u8"错键分析", 74, 315, 32, kInk);
    const bool canPracticeMistakes = mistakePractice.HasQuestion();
    DrawLine(74, 608, 1046, 608, kSoftLine);
    DrawButton(font, kMistakePracticeButton, u8"练我的易错键", mouse, false, canPracticeMistakes);
    if (!canPracticeMistakes && mistakePractice.HasErrors()) {
        DrawLabel(font, u8"当前语言题库暂无匹配", 74, 672, 20, kMuted);
    }

    if (errors.empty()) {
        DrawLabel(font, u8"本轮没有错键", 74, 378, kButtonText, kGreen);
        return;
    }
    constexpr int expectedX = 90;
    constexpr int arrowX = 386;
    constexpr int typedX = 500;
    constexpr int countX = 922;
    DrawRectangle(74, 368, 972, 34, kDesk);
    DrawLabel(font, u8"应输入", expectedX, 375, kSmallText, kMuted);
    DrawLabel(font, u8"实际输入", typedX, 375, kSmallText, kMuted);
    DrawLabel(font, u8"次数", countX, 375, kSmallText, kMuted);
    const std::size_t first = reportPage * kErrorsPerPage;
    const std::size_t count = std::min(kErrorsPerPage, errors.size() - first);
    for (std::size_t index = 0; index < count; ++index) {
        const auto& error = errors[first + index];
        const int y = 416 + static_cast<int>(index) * 54;
        DrawErrorCharacter(font, glyphs, error.expected, expectedX, y);
        DrawArrow(arrowX, y + 17, kMuted);
        DrawErrorCharacter(font, glyphs, error.typed, typedX, y);
        DrawLabel(font, TextFormat("%zu", error.count), countX, y + 3, 29, kError);
        DrawLine(74, y + 43, 1046, y + 43, kSoftLine);
    }
    DrawButton(font, kReportButton, fullReport ? u8"常见错误" : u8"查看全部错题", mouse);
    if (fullReport) {
        const std::size_t pages = (errors.size() + kErrorsPerPage - 1) / kErrorsPerPage;
        DrawButton(font, kReportPrev, u8"上一页", mouse, false, reportPage > 0);
        const char* position = TextFormat("%zu / %zu", reportPage + 1, pages);
        DrawLabel(font, position, 890 - LabelWidth(font, position, kSmallText) / 2, 637, kSmallText, kMuted);
        DrawButton(font, kReportNext, u8"下一页", mouse, false, reportPage + 1 < pages);
    }
}

Rectangle LetterCell(const Question& question, std::size_t index, int top) {
    const auto length = question.text.size();
    const bool chinese = question.language == PracticeLanguage::Chinese;
    const float maxWidth = kCardWidth - 52.0f;
    const float width = std::min(maxWidth, length * (chinese ? 58.0f : 60.0f) - 6);
    const float gap = std::min(6.0f, width / length / 5);
    const float step = (width + gap) / length;
    return {(kWidth - width) / 2 + index * step, static_cast<float>(top + 51), step - gap, 54};
}

KeyHint ExpectedKey(char32_t character, bool showShift = false) {
    if (character == U'，') character = U',';
    if (character == U'。') character = U'.';
    if (character == U'？') character = U'?';
    if (character == U'！') character = U'!';
    if (character >= U'a' && character <= U'z') return {static_cast<char>(character - U'a' + 'A')};
    constexpr std::string_view shifted = "~!@#$%^&*()_+{}|:\"<>?";
    constexpr std::string_view physical = "`1234567890-=[]\\;',./";
    if (character > 127) return {};
    const auto index = shifted.find(static_cast<char>(character));
    if (index != std::string_view::npos) return {physical[index], CaseSwitch::None, showShift};
    return {static_cast<char>(character)};
}

KeyHint EnglishKeyHint(std::u32string_view remaining, bool capsLockOn) {
    constexpr std::u32string_view uppercase = U"ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    constexpr std::u32string_view lowercase = U"abcdefghijklmnopqrstuvwxyz";
    const char32_t character = remaining.front();
    const auto hint = ExpectedKey(character, true);
    if (hint.shift) return hint;
    if (!capsLockOn && uppercase.find(character) != std::u32string_view::npos) {
        return {'\0', CaseSwitch::Uppercase};
    }
    if (capsLockOn) {
        // Allow switching back before the space or punctuation after a capital.
        for (const char32_t upcoming : remaining) {
            if (uppercase.find(upcoming) != std::u32string_view::npos) break;
            if (lowercase.find(upcoming) != std::u32string_view::npos) return {'\0', CaseSwitch::Lowercase};
        }
    }
    return hint;
}

PinyinHint NextPinyin(const Question& question, std::size_t position, std::string_view composition) {
    for (const auto& span : question.pinyin) {
        if (position < span.offset || position >= span.offset + span.target.size()) continue;
        auto syllables = span.syllables;
        for (std::size_t index = span.offset; index < position; ++index) {
            syllables.remove_prefix(syllables.find(' ') + 1);
        }
        PinyinHint hint;
        for (const char ch : syllables) {
            if (ch != ' ') hint.letters.push_back(ch);
        }
        std::size_t matching = 0;
        while (matching < composition.size() && matching < hint.letters.size() &&
               composition[matching] == hint.letters[matching]) ++matching;
        hint.unexpected = matching < composition.size();
        hint.chooseCandidate = !hint.unexpected && matching == hint.letters.size();
        if (matching < hint.letters.size()) hint.next = hint.letters[matching];
        return hint;
    }
    return {};
}

void DrawExercise(const Font& font,
                  const Font& wrongFont,
                  const TypingRound& session,
                  const RoundPlan& plan,
                  std::size_t questionIndex,
                  const PinyinHint& pinyin,
                  KeyHint keyHint,
                  bool capsLockOn,
                  int top) {
    const auto& question = *plan.questions[questionIndex];
    const auto questionStart = plan.questionStarts[questionIndex];
    const auto questionPos = session.Position() - questionStart;
    DrawCard(top, kExerciseHeight);
    const char* modeLabel = plan.mode == RoundMode::Mistakes ? u8"易错键练习" : u8"新手入门";
    const char* title = TextFormat(u8"%s  第 %zu / %zu 句", modeLabel, questionIndex + 1, plan.questions.size());
    DrawLabel(font, title, 72, top + 12, 29, kInk);
    const char* progress = TextFormat(u8"%zu / %zu    有效输入 %zu",
                                      questionPos, question.text.size(), session.InputCount());
    DrawLabel(font, progress, kWidth - 72 - LabelWidth(font, progress, kSmallText), top + 17, kSmallText, kMuted);
    const bool chinese = question.language == PracticeLanguage::Chinese;
    if (!chinese) {
        const char* status = capsLockOn ? u8"Caps Lock 开  大写" : u8"Caps Lock 关  小写";
        const float x = kCenter - LabelWidth(font, status, 23) / 2;
        DrawLabel(font, status, x, top + 11, 23, kInk);
    }

    for (std::size_t index = 0; index < question.text.size(); ++index) {
        const bool current = index == questionPos;
        const bool done = index < questionPos;
        const bool wrong = done && session.IncorrectAt(questionStart + index);
        const Rectangle cell = LetterCell(question, index, top);
        const Color accent = wrong ? kError : kGreen;
        const Color fill = wrong ? kErrorPaper : done ? kLightGreen : current ? kCream : kWall;
        DrawSurface(cell, fill, current ? kGreen : kSoftLine, current ? 3 : 1);
        if (done) DrawRectangleRec({cell.x + 1, cell.y + cell.height - 4, cell.width - 2, 3}, accent);

        DrawCharacter(font, question.text[index], cell, std::min(38, static_cast<int>(cell.width)),
                      done || current ? accent : kMuted);
        if (wrong && index + 1 == questionPos && session.LastCharacter()) {
            const Rectangle typed{cell.x, cell.y + cell.height + 4, cell.width, 33};
            DrawSurface(typed, kErrorPaper, kError, 2);
            DrawCharacter(wrongFont, session.LastCharacter(), typed, 26, kError);
        }
    }

    const char* hint = session.Complete() ? u8"本轮完成" :
                       question.text[questionPos] == U' ' ? u8"按 Space 输入空格" : u8"输入高亮字符";
    if (!pinyin.letters.empty()) {
        hint = TextFormat(u8"推荐拼音 %s", pinyin.letters.c_str());
        if (pinyin.chooseCandidate) hint = u8"请在输入法候选中选词";
        if (pinyin.unexpected) hint = TextFormat(u8"请退格修正拼音  %s", pinyin.letters.c_str());
    } else if (keyHint.caseSwitch == CaseSwitch::Uppercase) {
        hint = u8"按 Caps Lock 切换到大写";
    } else if (keyHint.caseSwitch == CaseSwitch::Lowercase) {
        hint = u8"按 Caps Lock 切回小写";
    } else if (keyHint.shift) {
        hint = TextFormat(u8"按住 Shift，再按 %c", keyHint.physical);
    } else if (!session.Complete() && session.Incorrect()) {
        hint = u8"继续输入，或按 Backspace 更正上一格";
    }
    const Color hintColor = keyHint.caseSwitch != CaseSwitch::None || keyHint.shift ? kGreen :
                            (session.Incorrect() || pinyin.unexpected ? kError : kMuted);
    // The Chinese guidance stays above the system candidate window.
    if (chinese) DrawCentered(font, hint, top + 15, 24, hintColor);
    else DrawLabel(font, hint, 72, top + 162, 24, hintColor);
    DrawLine(72, top + 153, kWidth - 72, top + 153, kSoftLine);
    const char* ime = chinese ? u8"Win+Space  切换到中文输入法" : u8"Win+Space  切换到英文输入";
    DrawLabel(font, ime, kWidth - 72 - LabelWidth(font, ime, kSmallText), top + 164, kSmallText, kMuted);
}

constexpr std::size_t kParagraphRows = 8;
constexpr int kParagraphCardTop = 66;
constexpr float kParagraphLeft = kCardLeft + 16.0f;
constexpr float kParagraphWidth = kWidth - 2 * kParagraphLeft;
constexpr float kParagraphTextTop = 112;
constexpr int kParagraphCardBottom = kHeight - 20;
constexpr float kParagraphTextBottom = kParagraphCardBottom - 16;

bool IsProportionalCharacter(char32_t character, PracticeLanguage language, bool mixed) {
    return mixed ? IsPracticeCharacter(PracticeLanguage::English, character) : language == PracticeLanguage::English;
}

float ParagraphAdvance(const Font& font, char32_t character, PracticeLanguage language, int textSize, bool mixed) {
    if (!IsProportionalCharacter(character, language, mixed) && character != U'\n') return textSize * 0.84f;
    if (character == U'\n') return textSize * 0.65f;
    int bytes = 0;
    const char* glyph = CodepointToUTF8(static_cast<int>(character), &bytes);
    return LabelWidth(font, glyph, textSize) + 0.5f;
}

std::vector<ParagraphPosition> WrapParagraph(const Font& font, std::u32string_view text,
                                            PracticeLanguage language, int textSize, bool mixed = false) {
    std::vector<ParagraphPosition> positions;
    positions.reserve(text.size());
    std::size_t row = 0;
    float x = 0;
    for (std::size_t index = 0; index < text.size(); ++index) {
        const auto inWord = [=](char32_t ch) {
            return ch != U' ' && ch != U'\n' && IsProportionalCharacter(ch, language, mixed);
        };
        if (x > 0 && index != 0 && !inWord(text[index - 1]) && inWord(text[index])) {
            float wordWidth = 0;
            for (std::size_t letter = index; letter < text.size() && inWord(text[letter]); ++letter) {
                wordWidth += ParagraphAdvance(font, text[letter], language, textSize, mixed);
            }
            if (x + wordWidth > kParagraphWidth && (!mixed || wordWidth <= kParagraphWidth)) {
                ++row;
                x = 0;
            }
        }
        const float width = ParagraphAdvance(font, text[index], language, textSize, mixed);
        const std::u32string_view closingPunctuation = U"，。！？；：、」）";
        const bool keepPunctuation = (mixed || language == PracticeLanguage::Chinese) && index + 1 < text.size() &&
                                     closingPunctuation.find(text[index + 1]) != std::u32string_view::npos;
        const float wrapWidth = keepPunctuation ? width * 2 : width;
        if (x + wrapWidth > kParagraphWidth) {
            ++row;
            x = 0;
        }
        positions.push_back({x, width, row});
        x += width;
        if (text[index] == U'\n') {
            ++row;
            x = 0;
        }
    }
    return positions;
}

void AlignParagraphRows(std::u32string_view text, PracticeLanguage language,
                        std::vector<ParagraphPosition>& positions) {
    const bool english = language == PracticeLanguage::English;
    for (std::size_t first = 0; first < positions.size();) {
        std::size_t end = first + 1;
        while (end < positions.size() && positions[end].row == positions[first].row) ++end;
        if (end == positions.size()) break;
        if (text[end - 1] == U'\n') {
            first = end;
            continue;
        }

        std::size_t contentEnd = end;
        while (contentEnd > first && text[contentEnd - 1] == U' ') --contentEnd;
        const std::size_t gaps = english ? std::count(text.begin() + first, text.begin() + contentEnd, U' ')
                                         : (contentEnd > first ? contentEnd - first - 1 : 0);
        if (gaps) {
            const auto& last = positions[end - 1];
            const float extra = std::max(0.0f, kParagraphWidth - last.x - last.width) / gaps;
            float offset = 0;
            for (std::size_t index = first; index < end; ++index) {
                positions[index].x += offset;
                if (english && index < contentEnd && text[index] == U' ') {
                    positions[index].width += extra;
                    offset += extra;
                } else if (!english && index + 1 < contentEnd) {
                    offset += extra;
                }
            }
        }
        first = end;
    }
}

void FitParagraph(const Font& font, std::u32string_view text, PracticeLanguage language, RoundPlan& plan) {
    const bool custom = plan.questions.front()->id == kCustomQuestionId;
    const int maxSize = custom ? 34 : language == PracticeLanguage::English ? 40 : 38;
    const int minSize = custom ? maxSize : 24;
    for (int size = maxSize; size >= minSize; size -= 2) {
        plan.paragraphPositions = WrapParagraph(font, text, language, size, custom);
        plan.paragraphTextSize = size;
        const auto rows = plan.paragraphPositions.back().row + 1;
        if (rows <= kParagraphRows) break;
    }
    const auto rows = std::min(kParagraphRows, plan.paragraphPositions.back().row + 1);
    const float cellHeight = plan.paragraphTextSize + 8.0f;
    plan.paragraphRowHeight = custom ? cellHeight + 12 :
                              rows > 1 ? (kParagraphTextBottom - kParagraphTextTop - cellHeight) / (rows - 1) :
                                         cellHeight;
    if (!custom) AlignParagraphRows(text, language, plan.paragraphPositions);
}

std::size_t FirstParagraphRow(const RoundPlan& plan, std::size_t current) {
    const auto row = plan.paragraphPositions[current].row;
    return row >= kParagraphRows ? row - kParagraphRows + 1 : 0;
}

std::size_t IndexAtRow(const std::vector<ParagraphPosition>& positions, std::size_t row) {
    const auto entry = std::lower_bound(positions.begin(), positions.end(), row,
                                       [](const auto& cell, std::size_t row) { return cell.row < row; });
    return static_cast<std::size_t>(entry - positions.begin());
}

Rectangle ParagraphCell(const RoundPlan& plan, std::size_t index, std::size_t current) {
    const auto cell = plan.paragraphPositions[index];
    const std::size_t firstRow = FirstParagraphRow(plan, current);
    const auto visibleRow = static_cast<int>(cell.row) - static_cast<int>(firstRow);
    const float height = plan.paragraphTextSize + 8.0f;
    return {kParagraphLeft + cell.x, kParagraphTextTop + visibleRow * plan.paragraphRowHeight, cell.width, height};
}

void DrawParagraph(const Font& font, const PracticeGlyphs& glyphs,
                   const TypingRound& session, const RoundPlan& plan) {
    DrawCard(kParagraphCardTop, kParagraphCardBottom - kParagraphCardTop);
    DrawLabel(font, u8"段落练习", kParagraphLeft, kParagraphCardTop + 10, 28, kInk);
    const auto next = session.Position();
    const auto& text = session.TargetText();
    const auto anchor = std::min(next, text.size() - 1);
    const bool english = plan.questions.front()->language == PracticeLanguage::English;
    const bool custom = plan.questions.front()->id == kCustomQuestionId;
    const auto firstRow = FirstParagraphRow(plan, anchor);
    const auto first = IndexAtRow(plan.paragraphPositions, firstRow);
    const auto end = IndexAtRow(plan.paragraphPositions, firstRow + kParagraphRows);
    for (std::size_t index = first; index < end; ++index) {
        const Rectangle cell = ParagraphCell(plan, index, anchor);
        const bool current = index == next;
        const Color color = index < next ? (session.IncorrectAt(index) ? kError : kGreen) : kInk;
        if ((custom || english) && text[index] == U' ') {
            if (custom) {
                if (current) DrawRectangleLinesEx(cell, 2, kGreen);
                if (index < next) {
                    DrawRectangleRec({cell.x + 1, cell.y + cell.height * 0.72f,
                                      std::max(2.0f, cell.width - 2), 2}, color);
                }
            } else if (current || (index < next && session.IncorrectAt(index))) {
                DrawRectangleRec(cell, current ? kLightGreen : Color{255, 226, 208, 255});
            }
            continue;
        }
        if (current) DrawRectangleLinesEx(cell, 2, kGreen);
        const auto character = text[index] == U'\n' ? U'↵' : text[index];
        if (IsProportionalCharacter(character, plan.questions.front()->language, custom) && character != U'↵') {
            int bytes = 0;
            const char* glyph = CodepointToUTF8(static_cast<int>(character), &bytes);
            DrawLabel(font, glyph, cell.x, cell.y + (cell.height - plan.paragraphTextSize) / 2,
                      plan.paragraphTextSize, color);
        } else {
            DrawCharacter(glyphs.For(font, character), character, cell, plan.paragraphTextSize, color);
        }
    }
}

constexpr Rectangle kPreviewBox{kParagraphLeft - 8, 179, kParagraphWidth + 16, 384};
constexpr Rectangle kImportText{866, 115, 192, 38};
constexpr Rectangle kStartCustom{866, 650, 192, 52};
constexpr float kFilePreviewTop = kPreviewBox.y + 10;
constexpr float kFilePreviewLine = 36;
constexpr int kFilePreviewSize = 25;
constexpr std::size_t kFilePreviewRows = 10;

struct CustomPreview {
    std::u32string text;
    std::vector<ParagraphPosition> positions;
    std::string status;
    std::size_t firstRow = 0;
    bool error = false;
    std::atomic_bool cancelled{false};
    std::future<PracticeImport> pending;

    ~CustomPreview() { cancelled.store(true); }

    bool CanStart() const { return !pending.valid() && !text.empty(); }

    void SetStatus(const char* label, bool failed = true) {
        status = label;
        error = failed;
    }

    void FinishImport(const Font& font) {
        if (!pending.valid() || pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        auto imported = pending.get();
        switch (imported.status) {
            case PracticeImportStatus::Loaded:
                text = std::move(imported.text);
                positions = WrapParagraph(font, text, PracticeLanguage::Chinese, kFilePreviewSize, true);
                firstRow = 0;
                SetStatus(imported.recognized ? u8"识别完成，请核对预览正文" : u8"已导入，请核对预览正文", false);
                break;
            case PracticeImportStatus::Empty:
                SetStatus(u8"文件未提取到正文，请重新导入");
                break;
            case PracticeImportStatus::InvalidUtf8:
                SetStatus(u8"文件含无效 UTF-8，已保留上次正文");
                break;
            case PracticeImportStatus::ReadFailed:
                SetStatus(u8"无法读取或提取文件，已保留上次正文");
                break;
            case PracticeImportStatus::Unsupported:
                SetStatus(u8"不支持此文件格式，请选择照片、PDF、Word 或 UTF-8 TXT");
                break;
            case PracticeImportStatus::MissingOcrLanguage:
                SetStatus(u8"请安装 Windows 中文或英文文字识别组件");
                break;
        }
    }

    void Import(const WinInput& ime) {
        const auto file = ime.SelectPracticeFile();
        if (file.failed) {
            SetStatus(u8"无法打开文件选择窗口");
        } else if (!file.path.empty()) {
            pending = std::async(std::launch::async, ImportPracticePreview, file.path, std::cref(cancelled));
            SetStatus(u8"正在提取文件正文", false);
        }
    }

    bool Validate() {
        if (pending.valid()) return false;
        if (text.empty()) {
            SetStatus(u8"请先导入含有正文的文件");
            return false;
        }
        const auto unsupported = std::find_if_not(text.begin(), text.end(), IsCustomCharacter);
        if (unsupported == text.end()) return true;
        const auto index = static_cast<std::size_t>(unsupported - text.begin());
        firstRow = std::min(positions[index].row, LastFirstRow());
        SetStatus(TextFormat(u8"第 %zu 个字符 U+%04X 无法录入，请更换文件",
                             index + 1, static_cast<unsigned>(*unsupported)));
        return false;
    }

    std::size_t LastFirstRow() const {
        return positions.empty() || positions.back().row < kFilePreviewRows ? 0 :
               positions.back().row - kFilePreviewRows + 1;
    }

    Rectangle Cell(std::size_t index) const {
        const auto& position = positions[index];
        return {kParagraphLeft + position.x,
                kFilePreviewTop + static_cast<float>(position.row - firstRow) * kFilePreviewLine,
                position.width, kFilePreviewLine};
    }

    void Update(const Font& font, const WinInput& ime, Vector2 mouse, bool clicked) {
        FinishImport(font);
        if (clicked && !pending.valid() && CheckCollisionPointRec(mouse, kImportText)) Import(ime);
        if (CheckCollisionPointRec(mouse, kPreviewBox)) {
            const auto scroll = static_cast<int>(GetMouseWheelMove()) * 3;
            firstRow = std::clamp(static_cast<int>(firstRow) - scroll, 0, static_cast<int>(LastFirstRow()));
        }
    }
};

void DrawCustomPreview(const Font& font, const PracticeGlyphs& glyphs,
                       const CustomPreview& preview, Vector2 mouse, const ButtonMotion& motion) {
    DrawCard(70, 662);
    DrawLabel(font, kEntries[2], kParagraphLeft, 82, 27, kInk);
    const bool ready = !preview.pending.valid();
    DrawButton(font, kImportText, u8"导入文件", mouse, false, ready);
    DrawRectangleRec(kPreviewBox, kWall);
    DrawRectangleLinesEx(kPreviewBox, 1, kMuted);
    if (preview.text.empty()) {
        DrawLabel(font, u8"导入照片、PDF、Word 或 UTF-8 TXT 后，在这里核对正文",
                  kParagraphLeft, kFilePreviewTop + 4, 23, kMuted);
    }
    const auto first = IndexAtRow(preview.positions, preview.firstRow);
    const auto end = IndexAtRow(preview.positions, preview.firstRow + kFilePreviewRows);
    for (auto index = first; index < end; ++index) {
        const auto cell = preview.Cell(index);
        const auto original = preview.text[index];
        const auto character = original == U'\n' ? U'↵' :
                               (original < U' ' || (original >= 0x7f && original <= 0x9f)) ? U'?' : original;
        const bool supported = IsCustomCharacter(original);
        if (!supported) DrawRectangleLinesEx(cell, 1, kError);
        if (character == U' ') continue;
        const Color color = supported ? kInk : kError;
        if (IsPracticeCharacter(PracticeLanguage::English, character)) {
            int bytes = 0;
            DrawLabel(font, CodepointToUTF8(static_cast<int>(character), &bytes), cell.x,
                      cell.y + (cell.height - kFilePreviewSize) / 2, kFilePreviewSize, color);
        } else {
            DrawCharacter(glyphs.For(font, character), character, cell, kFilePreviewSize, color);
        }
    }
    DrawLabel(font, u8"滚动阅读，练习时按 Enter 输入换行", kParagraphLeft, 578, 21, kMuted);
    if (!preview.status.empty()) {
        DrawLabel(font, preview.status.c_str(), kParagraphLeft, 614, 23, preview.error ? kError : kGreen);
    }
    DrawButton(font, kStartCustom, u8"开始练习", mouse, false, preview.CanStart(), ButtonStyle::Primary,
               &motion, MotionButton::StartCustom);
}


Camera2D FitLayout(int width, int height) {
    const float scale = std::min(static_cast<float>(width) / kWidth,
                                 static_cast<float>(height) / kHeight);
    const Vector2 offset{(width - kWidth * scale) / 2, (height - kHeight * scale) / 2};
    return {offset, {}, 0, scale};
}

void StartRound(const Font& font,
                QuestionSource& source,
                RoundMode mode,
                RoundPlan& plan,
                std::optional<TypingRound>& session) {
    RoundPlan nextPlan;
    nextPlan.mode = mode;
    std::u32string roundText;
    while (const auto* question = source.NextQuestion()) {
        nextPlan.questionStarts.push_back(roundText.size());
        nextPlan.questions.push_back(question);
        roundText.append(question->text);
    }
    if (roundText.empty()) return;

    if (mode == RoundMode::Paragraph) {
        const auto language = nextPlan.questions.front()->language;
        FitParagraph(font, roundText, language, nextPlan);
    }
    session.emplace(std::move(roundText));
    plan = std::move(nextPlan);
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

void DrawSettingRow(const Font& font, CatPreview& companion, const SettingsRow& row, float y,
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

void DrawChoices(const Font& font, Page page, CatPreview* companion, PracticeAudio& audio, Vector2 mouse,
                 bool clicked, SettingsTab& tab, const ButtonMotion& motion) {
    if (page == Page::Home) {
        DrawRectangle(kCenter - 18, 397, 36, 3, kOrange);
        DrawCentered(font, u8"选择练习语言", 408, kHeadingText, kInk);
        for (int index = 0; index < kEntryCount; ++index) {
            const auto style = index < 2 ? ButtonStyle::Primary : ButtonStyle::Secondary;
            DrawButton(font, ChoiceButton(index), kEntries[index], mouse, false, true, style,
                       &motion, kEntryMotion[index]);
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
    if (const auto result = RunPracticeImportWorker()) return *result;
    const bool practiceOnly = argc > 1 && std::string_view(argv[1]) == "--practice-only";
    const auto desktop = GetDesktopWorkArea();
    const auto initial = FitLayout(std::clamp(desktop.width - 32, 1, kWidth),
                                   std::clamp(desktop.height - 64, 1, kHeight));
    const int width = std::max(1, static_cast<int>(kWidth * initial.zoom));
    const int height = std::max(1, static_cast<int>(kHeight * initial.zoom));
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | (practiceOnly ? 0 : FLAG_WINDOW_ALWAYS_RUN));
    InitWindow(width, height, "Cat Paw Typing");
    SetWindowPosition(desktop.x + (desktop.width - width) / 2,
                      desktop.y + (desktop.height - height) / 2);
    SetWindowMinSize(std::min(width, 640), std::min(height, 435));
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    auto characters = InterfaceCharacters();
    const Font font = LoadWindowsFont({kPreferredFont, "Deng.ttf", "simhei.ttf"},
                                     characters.data(), static_cast<int>(characters.size()));
    characters.erase(std::remove_if(characters.begin(), characters.end(),
                                     [&](int cp) { return !FontHasCharacter(font, cp); }), characters.end());
    {
        PracticeGlyphs glyphs;
        WinInput ime(GetWindowHandle());
        PracticeAudio audio;
        PracticeData profile;
        Page page = Page::Home;
        MineTab mineTab = MineTab::Queue;
        std::size_t historyBack = 0;
        std::uint64_t chartPage = 0;
        PracticeLanguage queueLanguage = PracticeLanguage::Chinese;
        std::size_t queuePage = 0;
        SettingsTab settingsTab = SettingsTab::Appearance;
        CustomPreview preview;
        std::optional<CustomSource> customPractice;
        std::optional<TypingRound> session;
        RoundPlan round;
        std::array<std::array<std::size_t, 2>, 2> bankCursors{};
        std::optional<ReviewSource> mistakePractice;
        std::vector<TypingError> resultErrors;
        bool fullReport = false;
        std::size_t reportPage = 0;
        CatPreview companionSettings(!practiceOnly);
        auto* companion = practiceOnly ? nullptr : &companionSettings;
        ButtonMotion buttonMotion;
        ResultsMotion resultsMotion;
        const RenderTexture2D resultsLayer = LoadRenderTexture(kWidth, kHeight);
        constexpr int exerciseOffset = kExerciseTop - kKeyboardTop;
        const int keyboardTop = practiceOnly ? (kHeight - exerciseOffset - kExerciseHeight) / 2 : kKeyboardTop;
        const int exerciseTop = keyboardTop + exerciseOffset;

        while (!WindowShouldClose()) {
            const Camera2D layout = FitLayout(GetScreenWidth(), GetScreenHeight());
            const Vector2 mouse = GetScreenToWorld2D(GetMousePosition(), layout);
            const double now = GetTime();
            const bool reducedMotion = companionSettings.Preference(CatSetting::ReducedMotion) != 0;
            buttonMotion.BeginFrame(now, mouse, reducedMotion);
            resultsMotion.Update(now, reducedMotion);
            const float resultOffset = resultsLayer.id ? resultsMotion.offset : 0;
            const Vector2 resultMouse{mouse.x, mouse.y - resultOffset};
            const bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            const bool settingsClicked = clicked && page == Page::Settings;
            const Page previousPage = page;
            const bool canUseCommands = !ime.BlocksCommands();
            const bool wasComplete = session && session->Complete();
            const bool resultsVisible = wasComplete && (!resultsLayer.id || resultsMotion.opacity > 0);
            const bool hadPractice = session.has_value();
            const bool languagePage = page == Page::Chinese || page == Page::English;
            const bool custom = page == Page::Custom;
            const bool customRound = session && round.questions.front()->id == kCustomQuestionId;
            const auto language = session ? round.questions.front()->language :
                                  page == Page::Chinese ? PracticeLanguage::Chinese : PracticeLanguage::English;
            if (custom && !session) preview.Update(font, ime, mouse, clicked);
            const Rectangle restartBounds = ShiftDown(kRestartButton, resultOffset);
            const bool restartClicked = resultsVisible &&
                buttonMotion.Interact(MotionButton::Restart, restartBounds, canUseCommands);
            const bool startClicked = custom && !hadPractice &&
                buttonMotion.Interact(MotionButton::StartCustom, kStartCustom, preview.CanStart());
            bool receivedCharacter = false;
            if (session) {
                for (int index = 0; index < ime.KeyPresses(); ++index) audio.Play();
            }
            if (session && canUseCommands && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))) {
                session->Backspace();
            }
            // The characters from one input poll share a timestamp, including a Chinese IME commit.
            const auto submittedAt = TypingRound::Clock::now();
            for (int character = GetCharPressed(); character != 0; character = GetCharPressed()) {
                if (session && (customRound ? (character != '\n' && IsCustomCharacter(character)) :
                                          IsPracticeCharacter(language, character))) {
                    receivedCharacter = true;
                    session->Submit(character, submittedAt);
                }
            }
            const bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
            if (customRound && !wasComplete && !session->Complete() &&
                !receivedCharacter && canUseCommands && enter) {
                session->Submit(U'\n', submittedAt);
            }
            // Record the transition before handling navigation. Reports only read the completed round.
            if (session && session->Complete() && !wasComplete) {
                resultErrors = session->MostCommonErrors(std::numeric_limits<std::size_t>::max());
                const auto completedLanguage = round.questions.front()->language;
                mistakePractice.emplace(completedLanguage, session->Errors());
                profile.RecordCompletion(completedLanguage, round.mode, *session);
                resultsMotion.Start(now);
                resultsMotion.Update(now, reducedMotion);
                historyBack = 0;
                chartPage = 0;
            }
            if (wasComplete && canUseCommands) {
                if (resultsVisible && clicked && mistakePractice && mistakePractice->HasQuestion() &&
                    CheckCollisionPointRec(resultMouse, kMistakePracticeButton)) {
                    StartRound(font, *mistakePractice, RoundMode::Mistakes, round, session);
                } else if ((!receivedCharacter && enter) || restartClicked) {
                    if (restartClicked) buttonMotion.ConfirmPrimary(restartBounds);
                    BankSource replay(round.questions);
                    StartRound(font, replay, round.mode, round, session);
                } else if (resultsVisible && clicked && !resultErrors.empty()) {
                    if (CheckCollisionPointRec(resultMouse, kReportButton)) {
                        fullReport = !fullReport;
                        reportPage = 0;
                    } else if (fullReport && reportPage && CheckCollisionPointRec(resultMouse, kReportPrev)) {
                        --reportPage;
                    } else if (fullReport && (reportPage + 1) * kErrorsPerPage < resultErrors.size() &&
                               CheckCollisionPointRec(resultMouse, kReportNext)) {
                        ++reportPage;
                    }
                }
            }

            if (page != Page::Home &&
                ((clicked && CheckCollisionPointRec(mouse, kHomeButton)) ||
                 (canUseCommands && !receivedCharacter && IsKeyPressed(KEY_ESCAPE)))) {
                if (session) {
                    if (language == PracticeLanguage::Chinese) ime.LeaveChinese();
                    session.reset();
                    round = {};
                    customPractice.reset();
                } else {
                    page = Page::Home;
                }
            } else if (page == Page::Home) {
                for (int index = 0; index < kEntryCount; ++index) {
                    if (!buttonMotion.Interact(kEntryMotion[index], ChoiceButton(index))) continue;
                    if (index < 2) buttonMotion.ConfirmPrimary(ChoiceButton(index));
                    page = static_cast<Page>(index + 1);
                    break;
                }
            } else if (startClicked) {
                if (preview.Validate()) {
                    buttonMotion.ConfirmPrimary(kStartCustom);
                    preview.status.clear();
                    const auto customLanguage = CustomPracticeLanguage(preview.text);
                    customPractice.emplace(customLanguage, preview.text);
                    StartRound(font, *customPractice, RoundMode::Paragraph, round, session);
                    if (customLanguage == PracticeLanguage::Chinese) ime.EnterChinese();
                }
            } else if (languagePage && !hadPractice) {
                for (int index = 0; index < 2; ++index) {
                    if (!buttonMotion.Interact(kModeMotion[index], ModeButton(index))) continue;
                    const auto mode = index == 0 ? RoundMode::Beginner : RoundMode::Paragraph;
                    const auto bank = BankFor(language, mode);
                    const std::size_t count = mode == RoundMode::Beginner ? 3 : 1;
                    auto& cursor = bankCursors[static_cast<std::size_t>(language)][index];
                    BankSource source(bank, cursor, count);
                    StartRound(font, source, mode, round, session);
                    cursor = (cursor + count) % bank.size;
                    if (page == Page::Chinese) ime.EnterChinese();
                    break;
                }
            }

            std::vector<ReviewEntry> queue;
            if (page == Page::Mine && clicked) {
                if (CheckCollisionPointRec(mouse, kMineTabs[0])) mineTab = MineTab::Queue;
                if (CheckCollisionPointRec(mouse, kMineTabs[1])) mineTab = MineTab::Rhythm;
            }
            if (page == Page::Mine && mineTab == MineTab::Rhythm && clicked && !profile.History().empty()) {
                const auto& history = profile.History();
                if (historyBack + 1 < history.size() && CheckCollisionPointRec(mouse, kOlderRound)) {
                    ++historyBack;
                    chartPage = 0;
                }
                if (historyBack > 0 && CheckCollisionPointRec(mouse, kNewerRound)) {
                    --historyBack;
                    chartPage = 0;
                }
                const auto lastPage = LastRhythmBucket(history[history.size() - 1 - historyBack]) / kChartPageSize;
                if (chartPage > 0 && CheckCollisionPointRec(mouse, kEarlierBuckets)) --chartPage;
                if (chartPage < lastPage && CheckCollisionPointRec(mouse, kLaterBuckets)) ++chartPage;
            }
            if (page == Page::Mine && mineTab == MineTab::Queue) {
                if (clicked) {
                    for (int index = 0; index < 2; ++index) {
                        if (!CheckCollisionPointRec(mouse, kQueueLanguages[index])) continue;
                        queueLanguage = static_cast<PracticeLanguage>(index);
                        queuePage = 0;
                    }
                }
                queue = profile.QueueFor(queueLanguage);
                const std::size_t lastPage = queue.empty() ? 0 : (queue.size() - 1) / kQueuePageSize;
                queuePage = std::min(queuePage, lastPage);
                if (clicked && queuePage > 0 && CheckCollisionPointRec(mouse, kQueuePrev)) --queuePage;
                if (clicked && queuePage < lastPage && CheckCollisionPointRec(mouse, kQueueNext)) ++queuePage;
            }

            const bool complete = session && session->Complete();
            if (page != previousPage || hadPractice != session.has_value() || complete != wasComplete) {
                buttonMotion.ResetPress();
            }
            if (!complete) {
                resultsMotion.Reset();
                resultErrors.clear();
                mistakePractice.reset();
                fullReport = false;
                reportPage = 0;
            }
            const bool paragraph = session && round.mode == RoundMode::Paragraph;
            const float resultsOpacity = resultsLayer.id ? resultsMotion.opacity : 1;
            const bool showExercise = session && (!complete || resultsOpacity < 1);
            const float exerciseOpacity = complete ? 1 - resultsOpacity : 1;
            const bool capsLockOn = language == PracticeLanguage::English && WinInput::CapsLockOn();
            const auto questionIndex = showExercise && !paragraph ? round.QuestionIndex(session->Position()) : 0;
            PinyinHint pinyin;
            KeyHint keyHint;
            if (session && !complete) {
                const auto questionPos = session->Position() - round.questionStarts[questionIndex];
                const auto& question = *round.questions[questionIndex];
                const Rectangle cell = paragraph ? ParagraphCell(round, questionPos, questionPos) :
                                                    LetterCell(question, questionPos, exerciseTop);
                const Vector2 top = GetWorldToScreen2D({cell.x, cell.y}, layout);
                const Vector2 bottom = GetWorldToScreen2D({cell.x + cell.width, cell.y + cell.height}, layout);
                ime.PlaceCandidates(std::lround(top.x), std::lround(top.y), std::lround(bottom.x), std::lround(bottom.y));
                if (!paragraph) {
                    if (language == PracticeLanguage::Chinese) {
                        pinyin = NextPinyin(question, questionPos, ime.Pinyin());
                        if (pinyin.letters.empty()) keyHint = ExpectedKey(question.text[questionPos]);
                        else if (pinyin.next) keyHint = ExpectedKey(pinyin.next);
                    } else {
                        keyHint = EnglishKeyHint(question.text.substr(questionPos), capsLockOn);
                    }
                }
            } else {
                ime.ClearCandidateCaret();
            }
            ime.EndFrame();

            std::vector<int> extras;
            const auto addExtra = [&](char32_t character) {
                if (character <= U' ' || character == U'\ufffd') return;
                const int glyph = static_cast<int>(character);
                if (!std::binary_search(characters.begin(), characters.end(), glyph) &&
                    std::find(extras.begin(), extras.end(), glyph) == extras.end()) {
                    extras.push_back(glyph);
                }
            };
            if (complete) {
                const auto last = std::min(resultErrors.size(), (reportPage + 1) * kErrorsPerPage);
                for (auto index = reportPage * kErrorsPerPage; index < last; ++index) {
                    const auto& error = resultErrors[index];
                    addExtra(error.expected);
                    addExtra(error.typed);
                }
            }
            if (showExercise && !paragraph && session->Incorrect()) {
                addExtra(session->LastCharacter());
            }
            if (custom && !session) {
                const auto first = IndexAtRow(preview.positions, preview.firstRow);
                const auto end = IndexAtRow(preview.positions, preview.firstRow + kFilePreviewRows);
                for (auto index = first; index < end; ++index) addExtra(preview.text[index]);
            } else if (custom && paragraph && showExercise) {
                const auto anchor = std::min(session->Position(), session->TargetText().size() - 1);
                const auto row = FirstParagraphRow(round, anchor);
                const auto first = IndexAtRow(round.paragraphPositions, row);
                const auto end = IndexAtRow(round.paragraphPositions, row + kParagraphRows);
                for (auto index = first; index < end; ++index) addExtra(session->TargetText()[index]);
            }
            std::sort(extras.begin(), extras.end());
            glyphs.Update(extras);
            if (companion) {
                const int previewTop = std::lround(layout.offset.y + kPreviewTop * layout.zoom);
                const int previewLimit = session && !paragraph ? kBeginnerPreviewBottom : kPreviewBottom;
                const int previewBottom = std::lround(layout.offset.y + previewLimit * layout.zoom);
                companion->Update(GetWindowHandle(), previewTop, previewBottom - previewTop,
                                  exerciseOpacity > 0 && !paragraph && !custom && page != Page::Mine,
                                  static_cast<unsigned char>(std::lround(255 * exerciseOpacity)));
            }

            const bool animateResults = complete && resultsOpacity > 0 && resultsOpacity < 1;
            if (animateResults) {
                BeginTextureMode(resultsLayer);
                ClearBackground(kWall);
                DrawResults(font, glyphs, *session, resultErrors, *mistakePractice, resultMouse,
                            fullReport, reportPage, buttonMotion);
                EndTextureMode();
            }
            BeginDrawing();
            ClearBackground(kWall);
            BeginMode2D(layout);
            if (showExercise) {
                if (paragraph) {
                    DrawParagraph(font, glyphs, *session, round);
                } else {
                    DrawKeyboardGuide(font, keyboardTop, keyHint);
                    DrawExercise(font, glyphs.For(font, session->LastCharacter()), *session, round, questionIndex, pinyin,
                                 keyHint, capsLockOn, exerciseTop);
                }
            }
            if (animateResults) {
                // The opaque results layer blends over the finished exercise as a single surface.
                DrawTextureRec(resultsLayer.texture, {0, 0, kWidth, -kHeight},
                               {0, resultsMotion.offset}, Fade(WHITE, resultsOpacity));
            }
            DrawRoom(font, showExercise ? &*session : nullptr, exerciseOpacity);
            if (companion && !complete && !paragraph && !custom && page != Page::Mine && !companion->Ready()) {
                const char* status = companion->Starting()
                    ? u8"桌宠正在启动"
                    : u8"桌宠未能启动，请查阅说明";
                DrawCentered(font, status, 220, 22, kMuted);
            }
            if (page != Page::Home) {
                const char* back = session ? (custom ? u8"返回预览" : u8"返回模式页") : u8"返回主界面";
                DrawButton(font, kHomeButton, back, mouse);
            }
            if (!session) {
                if (page == Page::Mine) {
                    DrawLabel(font, u8"我的", 46, 72, 31, kGreen);
                    DrawButton(font, kMineTabs[0], u8"复习队列", mouse, mineTab == MineTab::Queue);
                    DrawButton(font, kMineTabs[1], u8"练习节奏", mouse, mineTab == MineTab::Rhythm);
                    DrawCard(123, 578);
                    if (mineTab == MineTab::Queue) {
                        DrawQueue(font, profile, queueLanguage, queue, queuePage, mouse);
                    } else {
                        DrawRhythm(font, profile, historyBack, chartPage, mouse);
                    }
                    if (profile.ReadFailed()) {
                        DrawLabel(font, u8"练习记录读取失败", 76, 247, 24, kError);
                    }
                    if (profile.SaveFailed()) {
                        DrawLabel(font, u8"练习记录保存失败", 76, 649, 21, kError);
                    }
                } else if (custom) {
                    DrawCustomPreview(font, glyphs, preview, mouse, buttonMotion);
                } else if (languagePage) {
                    DrawCentered(font, kEntries[language == PracticeLanguage::Chinese ? 0 : 1], 447, 31, kInk);
                    DrawButton(font, ModeButton(0), u8"新手入门", mouse, false, true,
                               ButtonStyle::Secondary, &buttonMotion, kModeMotion[0]);
                    DrawButton(font, ModeButton(1), u8"段落练习", mouse, false, true,
                               ButtonStyle::Secondary, &buttonMotion, kModeMotion[1]);
                } else {
                    DrawChoices(font, page, companion, audio, mouse, settingsClicked, settingsTab, buttonMotion);
                }
            } else if (complete && !showExercise) {
                DrawResults(font, glyphs, *session, resultErrors, *mistakePractice, mouse,
                            fullReport, reportPage, buttonMotion);
                if (profile.SaveFailed()) {
                    DrawLabel(font, u8"练习记录保存失败", 76, 718, 21, kError);
                }
            }
            buttonMotion.DrawClickOutline(kOrange);
            EndMode2D();
            EndDrawing();
        }
        // Release the IME while the game still owns focus, before the companion shuts down.
        ime.LeaveChinese();
        if (resultsLayer.id) UnloadRenderTexture(resultsLayer);
    }

    UnloadFont(font);
    CloseWindow();
    return 0;
}
