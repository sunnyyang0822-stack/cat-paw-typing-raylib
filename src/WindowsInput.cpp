#include "WindowsInput.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <imm.h>

#include <vector>

namespace {
constexpr UINT_PTR kInputSubclass = 1;

LRESULT CALLBACK InputWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                 UINT_PTR, DWORD_PTR ref) {
    auto& input = *reinterpret_cast<WindowsInput*>(ref);
    input.ObserveMessage(message, wParam, lParam);
    return DefSubclassProc(window, message, wParam, lParam);
}

bool IsChineseIme(HKL layout) {
    return PRIMARYLANGID(LOWORD(reinterpret_cast<ULONG_PTR>(layout))) == LANG_CHINESE &&
           ImmIsIME(layout);
}

bool UsesWindowInputLayout() {
    BOOL windowLayout = FALSE;
    return SystemParametersInfoW(SPI_GETTHREADLOCALINPUTSETTINGS, 0, &windowLayout, 0) && windowLayout;
}
}  // namespace

WindowsInput::WindowsInput(void* window) : window_(window) {
    SetWindowSubclass(static_cast<HWND>(window_), InputWindowProc, kInputSubclass,
                      reinterpret_cast<DWORD_PTR>(this));
}

WindowsInput::~WindowsInput() {
    // Windows handles the input layout after the game window loses focus.
    CancelComposition();
    RemoveWindowSubclass(static_cast<HWND>(window_), InputWindowProc, kInputSubclass);
}

void WindowsInput::EnterChinese() {
    // A shared layout also applies to other apps. Leave that choice to Windows.
    if (!UsesWindowInputLayout() || GetForegroundWindow() != window_) {
        return;
    }
    const HKL current = GetKeyboardLayout(0);
    if (IsChineseIme(current)) {
        return;
    }
    std::vector<HKL> layouts(GetKeyboardLayoutList(0, nullptr));
    if (layouts.empty()) {
        return;
    }
    const int count = GetKeyboardLayoutList(static_cast<int>(layouts.size()), layouts.data());
    for (int index = 0; index < count; ++index) {
        const HKL layout = layouts[index];
        if (IsChineseIme(layout) && ActivateKeyboardLayout(layout, 0)) {
            previousLayout_ = current;
            chineseLayout_ = layout;
            return;
        }
    }
}

void WindowsInput::LeaveChinese() {
    CancelComposition();
    if (previousLayout_ && UsesWindowInputLayout() && GetForegroundWindow() == window_ &&
        GetKeyboardLayout(0) == chineseLayout_) {
        ActivateKeyboardLayout(static_cast<HKL>(previousLayout_), 0);
    }
    previousLayout_ = nullptr;
    chineseLayout_ = nullptr;
}

void WindowsInput::CancelComposition() {
    if (composing_) {
        const auto window = static_cast<HWND>(window_);
        if (const HIMC context = ImmGetContext(window)) {
            ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
            ImmReleaseContext(window, context);
        }
    }
    composing_ = false;
}

void WindowsInput::PlaceCandidates(int x, int top, int bottom) {
    candidateX_ = x;
    candidateTop_ = top;
    candidateBottom_ = bottom;
}

void WindowsInput::ObserveMessage(unsigned int message, unsigned long long parameter, unsigned long long flags) {
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && !(flags & (1ULL << 30))) {
        ++keyPresses_;
    }
    if (message == WM_IME_STARTCOMPOSITION) {
        composing_ = true;
        // Keep Windows' own candidate list next to the current character.
        const auto window = static_cast<HWND>(window_);
        if (const HIMC context = ImmGetContext(window)) {
            COMPOSITIONFORM composition{};
            composition.dwStyle = CFS_POINT;
            composition.ptCurrentPos = {candidateX_, candidateTop_};
            ImmSetCompositionWindow(context, &composition);
            CANDIDATEFORM candidate{};
            candidate.dwStyle = CFS_EXCLUDE;
            candidate.ptCurrentPos = {candidateX_, candidateBottom_};
            candidate.rcArea = {candidateX_, candidateTop_, candidateX_ + 48, candidateBottom_};
            ImmSetCandidateWindow(context, &candidate);
            ImmReleaseContext(window, context);
        }
    }
    if (message == WM_IME_STARTCOMPOSITION || message == WM_IME_COMPOSITION ||
        message == WM_IME_ENDCOMPOSITION || message == WM_IME_CHAR ||
        (message == WM_KEYDOWN && parameter == VK_PROCESSKEY)) {
        imeActivity_ = true;
    }
    if (message == WM_IME_ENDCOMPOSITION || message == WM_KILLFOCUS ||
        message == WM_INPUTLANGCHANGE) {
        composing_ = false;
    }
}
