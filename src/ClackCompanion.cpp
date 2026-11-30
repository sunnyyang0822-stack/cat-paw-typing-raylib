#include "ClackCompanion.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>

#include <array>
#include <cwchar>
#include <filesystem>

namespace {
struct PetSearch {
    DWORD processId;
    HWND window = nullptr;
};

BOOL CALLBACK FindPetWindow(HWND window, LPARAM parameter) {
    auto& search = *reinterpret_cast<PetSearch*>(parameter);
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);

    wchar_t title[32]{};
    if (processId != search.processId || !IsWindowVisible(window) ||
        !GetWindowTextW(window, title, 32) || std::wcscmp(title, L"Clack Clack") != 0) {
        return TRUE;
    }
    search.window = window;
    return FALSE;
}
}  // namespace

ClackCompanion::ClackCompanion() {
    std::array<wchar_t, 32768> buffer{};
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), buffer.size());
    if (length == 0 || length >= buffer.size()) {
        return;
    }
    namespace fs = std::filesystem;
    const fs::path build = fs::path(buffer.data()).parent_path().parent_path();
    const fs::path folder = build / L"clack-clack" / L"original";
    const fs::path exe = folder / L"clack-clack.exe";

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION info{};
    if (CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, 0,
                       nullptr, folder.c_str(), &startup, &info)) {
        CloseHandle(info.hThread);
        process_ = info.hProcess;
    }
}

ClackCompanion::~ClackCompanion() {
    if (thumbnail_) {
        DwmUnregisterThumbnail(thumbnail_);
    }
    if (!process_) {
        return;
    }
    if (window_) {
        const auto pet = static_cast<HWND>(window_);
        SetWindowPos(pet, nullptr, originalX_, originalY_, 0, 0,
                     SWP_HIDEWINDOW | SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER);
        PostMessageW(pet, WM_CLOSE, 0, 0);
    }
    if (WaitForSingleObject(process_, 450) == WAIT_TIMEOUT) {
        TerminateProcess(process_, 0);
        WaitForSingleObject(process_, 1000);
    }
    CloseHandle(process_);
}

bool ClackCompanion::Starting() const {
    return process_ && !thumbnail_ && WaitForSingleObject(process_, 0) == WAIT_TIMEOUT;
}

void ClackCompanion::Update(void* gameWindow) {
    const auto game = static_cast<HWND>(gameWindow);
    if (!game || !process_) {
        return;
    }
    if (WaitForSingleObject(process_, 0) != WAIT_TIMEOUT ||
        (window_ && !IsWindow(static_cast<HWND>(window_)))) {
        if (thumbnail_) {
            DwmUnregisterThumbnail(thumbnail_);
            thumbnail_ = nullptr;
        }
        window_ = nullptr;
        return;
    }

    if (!thumbnail_) {
        PetSearch search{GetProcessId(process_)};
        EnumWindows(FindPetWindow, reinterpret_cast<LPARAM>(&search));
        RECT initial{};
        if (!search.window || !GetWindowRect(search.window, &initial)) {
            return;
        }
        HTHUMBNAIL thumbnail = nullptr;
        if (FAILED(DwmRegisterThumbnail(game, search.window, &thumbnail))) {
            return;
        }
        window_ = search.window;
        thumbnail_ = thumbnail;
        originalX_ = initial.left;
        originalY_ = initial.top;
        if (GetForegroundWindow() == search.window) {
            SetForegroundWindow(game);
        }
    }

    const auto pet = static_cast<HWND>(window_);
    RECT client{};
    POINT gameOrigin{};
    SIZE sourceSize{};
    if (!GetClientRect(game, &client) || !ClientToScreen(game, &gameOrigin) ||
        FAILED(DwmQueryThumbnailSourceSize(thumbnail_, &sourceSize)) ||
        sourceSize.cx <= 0 || sourceSize.cy <= 0) {
        return;
    }

    DWM_THUMBNAIL_PROPERTIES properties{};
    properties.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_RECTSOURCE | DWM_TNP_VISIBLE;
    properties.fVisible = !IsIconic(game);
    properties.rcSource = {sourceSize.cx * 7 / 100, sourceSize.cy * 32 / 100,
                           sourceSize.cx * 74 / 100, sourceSize.cy * 96 / 100};
    const auto cropWidth = properties.rcSource.right - properties.rcSource.left;
    const auto cropHeight = properties.rcSource.bottom - properties.rcSource.top;
    const int height = MulDiv(325, client.right, 960);
    const int width = MulDiv(height, cropWidth, cropHeight);
    const int left = (client.right - width) / 2;
    const int top = MulDiv(62, client.right, 960);
    properties.rcDestination = {left, top, left + width, top + height};
    if (!properties.fVisible) {
        if (IsWindowVisible(pet)) {
            ShowWindow(pet, SW_HIDE);
        }
    } else {
        // Align the original canvas with its preview so global mouse coordinates
        // reach both sides of the cat. The game covers the original window.
        const int x = gameOrigin.x + client.right / 2 -
                      (properties.rcSource.left + properties.rcSource.right) / 2;
        const int y = gameOrigin.y + top + height / 2 -
                      (properties.rcSource.top + properties.rcSource.bottom) / 2;
        RECT native{};
        if (!GetWindowRect(pet, &native) || native.left != x || native.top != y ||
            GetWindow(pet, GW_HWNDPREV) != game || !IsWindowVisible(pet)) {
            if (GetWindowLongPtrW(pet, GWL_EXSTYLE) & WS_EX_TOPMOST) {
                SetWindowPos(pet, HWND_NOTOPMOST, 0, 0, 0, 0,
                             SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
            }
            SetWindowPos(pet, game, x, y, 0, 0, SWP_NOACTIVATE | SWP_NOSIZE | SWP_SHOWWINDOW);
        }
    }
    DwmUpdateThumbnailProperties(thumbnail_, &properties);
}
