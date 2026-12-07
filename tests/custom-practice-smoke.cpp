#include "../src/CustomPractice.hpp"
#include "../src/SentenceProvider.hpp"
#include "../src/WindowsPracticeImport.hpp"

#include <algorithm>
#include <cassert>
#include <filesystem>

namespace {
void CheckOcrFixtures(const std::filesystem::path& directory) {
    const std::u32string clean = U"你好，where are you?\n今天下雨。小猫在家！";
    const std::u32string tilted = U"小猫，welcome home!\nPlease type: ABC 123.";
    const auto check = [&](const char* name, std::u32string_view expected) {
        const auto imported = ImportPracticeFile(directory / name);
        assert(imported.status == PracticeImportStatus::Loaded && imported.recognized);
        assert(imported.text == expected);
        assert(std::all_of(imported.text.begin(), imported.text.end(), IsCustomCharacter));
    };
    check("mixed-tilted.jpg", tilted);
    check("mixed-scanned.pdf", clean + U"\n" + tilted);
    check("mixed-clean.png", clean);
    check("english-text-layer.pdf", U"Can cats nap? Yes, they can.\nPlease type: ABC 123.");
    assert(ImportPracticeFile(directory / "blank-scan.png").status == PracticeImportStatus::Empty);
}
}

int main(int argc, char** argv) {
    std::u32string text = U"unchanged";
    assert(DecodePracticeText("\xef\xbb\xbf" "A\r\nB\rC\nD", text) == TextLoadResult::Loaded);
    assert(text == U"A\nB\nC\nD");
    for (const char* invalid : {"\xc0\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe4\xb8", "\x80"}) {
        assert(DecodePracticeText(invalid, text) == TextLoadResult::InvalidUtf8);
        assert(text == U"A\nB\nC\nD");
    }
    assert(IsPracticeWhitespace(U'\u3000'));
    assert(IsCustomCharacter(U'，'));
    assert(IsCustomCharacter(U' '));
    assert(IsCustomCharacter(U'猫'));
    assert(!IsCustomCharacter(U'🙂'));
    assert(!IsCustomCharacter(U'\t'));
    assert(!IsCustomCharacter(U'\u00b7'));

    assert(CustomPracticeLanguage(U"Hi, 猫!") == PracticeLanguage::Chinese);
    assert(CustomPracticeLanguage(U"Hi, cat!") == PracticeLanguage::English);
    assert(DecodePracticeText("A  cat", text) == TextLoadResult::Loaded && text == U"A  cat");

    const std::filesystem::path fixture("tests/fixtures/issue-13-zh.txt");
    const auto imported = ImportPracticeFile(fixture);
    assert(imported.status == PracticeImportStatus::Loaded);
    assert(imported.text == U"你好，\n小猫。");
    assert(ReadPracticeText(fixture / "missing.txt", text) == TextLoadResult::ReadFailed);

    std::u32string draft = U"A\nB";
    CustomSentenceProvider custom(PracticeLanguage::English, draft);
    const auto* prompt = custom.NextSentence();
    assert(custom.NextSentence() == nullptr);
    draft.assign(2048, U'x');
    FixedSentenceProvider replay({prompt});
    assert(replay.NextSentence()->text == U"A\nB");

    TypingSession session{std::u32string(prompt->text)};
    assert(session.Submit(U'\n') == InputResult::Ignored);
    assert(session.Submit(U'X') == InputResult::Incorrect);
    session.Backspace();
    assert(session.Submit(U'A') == InputResult::Correct);
    assert(session.Submit(U'\n') == InputResult::Correct);
    assert(session.Submit(U'x') == InputResult::Incorrect && session.Complete());
    assert(session.Attempts() == 4 && session.Correct() == 2);
    assert(session.Errors().size() == 2);
    session.Reset();
    assert(!session.Started() && session.Next() == 0 && session.Sentence() == U"A\nB");

    if (argc > 1) CheckOcrFixtures(std::filesystem::u8path(argv[1]));
}
