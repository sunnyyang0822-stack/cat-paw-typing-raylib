#pragma once

#include "PracticeBank.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>

inline bool IsPracticeCharacter(PracticeLanguage language, char32_t character) {
    if (language == PracticeLanguage::English) return character >= U' ' && character <= U'~';
    const bool han = (character >= 0x3400 && character <= 0x9fff) ||
                     (character >= 0xf900 && character <= 0xfaff) ||
                     (character >= 0x20000 && character <= 0x323af);
    const bool punctuation = (character >= 0x3001 && character <= 0x303f) ||
                             (character >= 0xff01 && character <= 0xff0f) ||
                             (character >= 0xff1a && character <= 0xff20) ||
                             (character >= 0xff3b && character <= 0xff40) ||
                             (character >= 0xff5b && character <= 0xff65) ||
                             (character >= 0x2010 && character <= 0x2027) ||
                             (character >= U'!' && character <= U'/') ||
                             (character >= U':' && character <= U'@') ||
                             (character >= U'[' && character <= U'\x60') ||
                             (character >= U'{' && character <= U'~');
    return han || punctuation;
}

inline bool IsCustomCharacter(char32_t character) {
    return character == U'\n' || IsPracticeCharacter(PracticeLanguage::English, character) ||
           IsPracticeCharacter(PracticeLanguage::Chinese, character);
}

inline PracticeLanguage CustomPracticeLanguage(std::u32string_view text) {
    for (const auto character : text) {
        if (character > 0x7f && IsCustomCharacter(character)) return PracticeLanguage::Chinese;
    }
    return PracticeLanguage::English;
}

enum class TextLoadResult { Loaded, InvalidUtf8, ReadFailed };

inline TextLoadResult DecodePracticeText(std::string_view bytes, std::u32string& text) {
    if (bytes.substr(0, 3) == "\xef\xbb\xbf") bytes.remove_prefix(3);
    std::u32string decoded;
    for (std::size_t index = 0; index < bytes.size();) {
        const auto lead = static_cast<unsigned char>(bytes[index++]);
        char32_t character = lead;
        int remaining = 0;
        char32_t minimum = 0;
        if (lead >= 0xc2 && lead <= 0xdf) {
            remaining = 1;
            minimum = 0x80;
            character = lead & 0x1f;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            remaining = 2;
            minimum = 0x800;
            character = lead & 0x0f;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            remaining = 3;
            minimum = 0x10000;
            character = lead & 0x07;
        } else if (lead >= 0x80) {
            return TextLoadResult::InvalidUtf8;
        }
        while (remaining-- > 0) {
            if (index == bytes.size()) return TextLoadResult::InvalidUtf8;
            const auto continuation = static_cast<unsigned char>(bytes[index++]);
            if ((continuation & 0xc0) != 0x80) return TextLoadResult::InvalidUtf8;
            character = (character << 6) | (continuation & 0x3f);
        }
        if (character < minimum || character > 0x10ffff ||
            (character >= 0xd800 && character <= 0xdfff)) return TextLoadResult::InvalidUtf8;
        if (character == U'\r') {
            if (index < bytes.size() && bytes[index] == '\n') ++index;
            character = U'\n';
        }
        decoded.push_back(character);
    }
    text = std::move(decoded);
    return TextLoadResult::Loaded;
}

inline TextLoadResult ReadPracticeText(const std::filesystem::path& path, std::u32string& text) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return TextLoadResult::ReadFailed;
    std::string bytes;
    char buffer[4096];
    while (file.read(buffer, sizeof buffer)) bytes.append(buffer, sizeof buffer);
    if (file.bad() || !file.eof()) return TextLoadResult::ReadFailed;
    bytes.append(buffer, static_cast<std::size_t>(file.gcount()));
    return DecodePracticeText(bytes, text);
}

inline bool IsPracticeWhitespace(char32_t character) {
    return (character >= 0x09 && character <= 0x0d) || character == U' ' ||
           character == 0x85 || character == 0xa0 || character == 0x1680 ||
           (character >= 0x2000 && character <= 0x200a) || character == 0x2028 ||
           character == 0x2029 || character == 0x202f || character == 0x205f || character == 0x3000;
}
