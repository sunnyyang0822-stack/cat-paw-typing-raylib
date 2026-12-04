#pragma once

#include "PracticeBank.hpp"

#include <atomic>
#include <filesystem>
#include <optional>
#include <string>

enum class PracticeImportStatus { Loaded, Empty, InvalidUtf8, ReadFailed, Unsupported, MissingOcrLanguage };

struct PracticeImport {
    PracticeImportStatus status;
    std::u32string text;
    bool recognized = false;
};

PracticeImport ImportPracticeFile(const std::filesystem::path& path, PracticeLanguage language);
PracticeImport ImportPracticePreview(const std::filesystem::path& path, PracticeLanguage language,
                                     const std::atomic_bool& cancelled);
std::optional<int> RunPracticeImportWorker();
