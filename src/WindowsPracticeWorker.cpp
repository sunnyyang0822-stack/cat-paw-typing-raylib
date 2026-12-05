#include "WindowsPracticeImport.hpp"

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <cwctype>
#include <vector>

namespace {
constexpr wchar_t kImportWorkerArgument[] = L"--practice-import-worker";

class Handle {
public:
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    explicit Handle(HANDLE initial = nullptr) : value(initial) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    HANDLE value;
};

bool WriteBytes(HANDLE output, const void* data, std::size_t size) {
    auto* next = static_cast<const char*>(data);
    while (size) {
        const auto step = static_cast<DWORD>(std::min<std::size_t>(size, 65536));
        DWORD written = 0;
        if (!WriteFile(output, next, step, &written, nullptr) || !written) return false;
        next += written;
        size -= written;
    }
    return true;
}

PracticeImport ImportPdfInWorker(const std::filesystem::path& path, PracticeLanguage language,
                                 const std::atomic_bool& cancelled) {
    const PracticeImport error{PracticeImportStatus::ReadFailed, {}, true};
    std::wstring executable(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (!length || length == executable.size()) return error;
    executable.resize(length);
    std::wstring command = L"\"" + executable + L"\" " + kImportWorkerArgument + L" \"" + path.wstring() +
                           (language == PracticeLanguage::Chinese ? L"\" zh" : L"\" en");

    SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    Handle reader;
    Handle writer;
    if (!CreatePipe(&reader.value, &writer.value, &inheritable, 0) ||
        !SetHandleInformation(reader.value, HANDLE_FLAG_INHERIT, 0)) return error;
    Handle nullDevice;
    nullDevice.value = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nullDevice.value == INVALID_HANDLE_VALUE) return error;

    // Pass only the output pipe and NUL handles to the helper.
    SIZE_T attributeSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
    std::vector<unsigned char> memory(attributeSize);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(memory.data());
    if (!InitializeProcThreadAttributeList(attributes, 1, 0, &attributeSize)) return error;
    HANDLE inherited[]{writer.value, nullDevice.value};
    const bool hasHandles = UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                                      inherited, sizeof(inherited), nullptr, nullptr);

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = nullDevice.value;
    startup.StartupInfo.hStdOutput = writer.value;
    startup.StartupInfo.hStdError = nullDevice.value;
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION child{};
    const bool started = hasHandles && CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                                                      CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                                      nullptr, &startup.StartupInfo, &child);
    DeleteProcThreadAttributeList(attributes);
    if (!started) return error;
    Handle childProcess;
    childProcess.value = child.hProcess;
    CloseHandle(child.hThread);
    CloseHandle(writer.value);
    writer.value = nullptr;

    std::string bytes;
    for (;;) {
        if (cancelled.load()) {
            TerminateProcess(childProcess.value, 1);
            return error;
        }
        DWORD available = 0;
        if (!PeekNamedPipe(reader.value, nullptr, 0, nullptr, &available, nullptr)) {
            if (GetLastError() != ERROR_BROKEN_PIPE) return error;
            break;
        }
        if (!available) {
            Sleep(12);
            continue;
        }
        char buffer[4096];
        DWORD size = 0;
        if (!ReadFile(reader.value, buffer, std::min<DWORD>(available, sizeof buffer), &size, nullptr)) return error;
        bytes.append(buffer, size);
    }
    if (bytes.empty() || (bytes.size() - 1) % sizeof(char32_t) != 0) return error;
    const auto status = static_cast<unsigned char>(bytes.front());
    if (status > static_cast<unsigned>(PracticeImportStatus::MissingOcrLanguage)) return error;
    std::u32string text((bytes.size() - 1) / sizeof(char32_t), U'\0');
    if (!text.empty()) std::memcpy(text.data(), bytes.data() + 1, text.size() * sizeof(char32_t));
    return {static_cast<PracticeImportStatus>(status), std::move(text), true};
}
}  // namespace

PracticeImport ImportPracticePreview(const std::filesystem::path& path, PracticeLanguage language,
                                     const std::atomic_bool& cancelled) {
    std::wstring extension = path.extension().wstring();
    for (auto& letter : extension) letter = static_cast<wchar_t>(std::towlower(letter));
    // The Windows PDF renderer loads Direct3D. Keep its lifetime separate from raylib's graphics context.
    return extension == L".pdf" ? ImportPdfInWorker(path, language, cancelled) : ImportPracticeFile(path, language);
}

std::optional<int> RunPracticeImportWorker() {
    int count = 0;
    auto** args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return std::nullopt;
    if (count < 2 || std::wstring_view(args[1]) != kImportWorkerArgument) {
        LocalFree(args);
        return std::nullopt;
    }
    if (count != 4) {
        LocalFree(args);
        return 1;
    }
    const std::filesystem::path path(args[2]);
    const auto language = std::wstring_view(args[3]) == L"zh" ? PracticeLanguage::Chinese : PracticeLanguage::English;
    LocalFree(args);
    const auto result = ImportPracticeFile(path, language);
    const Handle output{GetStdHandle(STD_OUTPUT_HANDLE)};
    const auto status = static_cast<unsigned char>(result.status);
    return WriteBytes(output.value, &status, sizeof status) &&
           WriteBytes(output.value, result.text.data(), result.text.size() * sizeof(char32_t)) ? 0 : 1;
}
