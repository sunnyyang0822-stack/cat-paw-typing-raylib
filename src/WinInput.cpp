#include "WinInput.hpp"

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <imm.h>

#include <vector>

namespace {
constexpr UINT_PTR kInputSubclass = 1;

LRESULT CALLBACK InputWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                 UINT_PTR, DWORD_PTR ref) {
    auto& input = *reinterpret_cast<WinInput*>(ref);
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

WinInput::WinInput(void* window) : gameWindow_(window) {
    SetWindowSubclass(static_cast<HWND>(gameWindow_), InputWindowProc, kInputSubclass,
                      reinterpret_cast<DWORD_PTR>(this));
}

WinInput::~WinInput() {
    // Restore only a layout the game selected in per-window input mode.
    LeaveChinese();
    RemoveWindowSubclass(static_cast<HWND>(gameWindow_), InputWindowProc, kInputSubclass);
}

bool WinInput::CapsLockOn() {
    return (GetKeyState(VK_CAPITAL) & 1) != 0;
}

PracticeFileSelection WinInput::SelectPracticeFile() const {
    std::wstring path(32768, L'\0');
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = static_cast<HWND>(gameWindow_);
    dialog.lpstrFilter =
        L"Practice files\0*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.heic;*.pdf;*.docx;*.doc;*.txt\0"
        L"Photos\0*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.heic\0"
        L"PDF (*.pdf)\0*.pdf\0Word (*.docx;*.doc)\0*.docx;*.doc\0UTF-8 (*.txt)\0*.txt\0";
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = static_cast<DWORD>(path.size());
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_SHAREAWARE;
    if (!GetOpenFileNameW(&dialog)) return {{}, CommDlgExtendedError() != 0};
    return {std::filesystem::path(path.c_str()), false};
}

void WinInput::EnterChinese() {
    chinesePractice_ = true;
    ClearPinyin();
    // A shared layout also applies to other apps. Leave that choice to Windows.
    if (!UsesWindowInputLayout() || GetForegroundWindow() != gameWindow_) {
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
            layoutBeforeSwitch_ = current;
            selectedChineseLayout_ = layout;
            return;
        }
    }
}

void WinInput::LeaveChinese() {
    CancelComposition();
    ClearCandidateCaret();
    chinesePractice_ = false;
    if (layoutBeforeSwitch_ && UsesWindowInputLayout() && GetForegroundWindow() == gameWindow_ &&
        GetKeyboardLayout(0) == selectedChineseLayout_) {
        ActivateKeyboardLayout(static_cast<HKL>(layoutBeforeSwitch_), 0);
    }
    layoutBeforeSwitch_ = nullptr;
    selectedChineseLayout_ = nullptr;
}

void WinInput::CancelComposition() {
    if (composing_ || !observedPinyin_.empty()) {
        const auto window = static_cast<HWND>(gameWindow_);
        if (const HIMC context = ImmGetContext(window)) {
            ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
            ImmReleaseContext(window, context);
        }
    }
    ClearPinyin();
}

void WinInput::ClearPinyin() {
    composing_ = false;
    pinyin_.clear();
    observedPinyin_.clear();
}

void WinInput::ObservePinyinKey(unsigned int key) {
    if (key >= 'A' && key <= 'Z') {
        if (observedPinyin_.size() < 128) observedPinyin_.push_back(static_cast<char>(key - 'A' + 'a'));
    } else if (key == VK_BACK && !observedPinyin_.empty()) {
        observedPinyin_.pop_back();
    } else if (key == VK_ESCAPE) {
        ClearPinyin();
    }
}

void WinInput::ReadComposition() {
    const auto window = static_cast<HWND>(gameWindow_);
    const HIMC context = ImmGetContext(window);
    if (!context) return;
    // Prefer the reading string when an IME displays converted characters in its composition.
    for (const DWORD index : {GCS_COMPREADSTR, GCS_COMPSTR}) {
        const LONG bytes = ImmGetCompositionStringW(context, index, nullptr, 0);
        if (bytes <= 0) continue;
        std::wstring reading(bytes / sizeof(wchar_t), L'\0');
        if (ImmGetCompositionStringW(context, index, reading.data(), bytes) != bytes) continue;
        std::string letters;
        bool valid = true;
        for (const wchar_t ch : reading) {
            if (ch >= L'a' && ch <= L'z') letters.push_back(static_cast<char>(ch));
            else if (ch >= L'A' && ch <= L'Z') letters.push_back(static_cast<char>(ch - L'A' + 'a'));
            else if (ch == L'ü' || ch == L'Ü') letters.push_back('v');
            else if (ch != L' ' && ch != L'\'' && ch != L'’') { valid = false; break; }
        }
        if (valid && !letters.empty()) {
            pinyin_ = std::move(letters);
            ImmReleaseContext(window, context);
            return;
        }
    }
    pinyin_.clear();
    ImmReleaseContext(window, context);
}

void WinInput::PlaceCandidates(int left, int top, int right, int bottom) {
    const bool moved = left != candidateLeft_ || top != candidateTop_ ||
                       right != candidateRight_ || bottom != candidateBottom_;
    candidateLeft_ = left;
    candidateTop_ = top;
    candidateRight_ = right;
    candidateBottom_ = bottom;
    if (chinesePractice_ && GetFocus() == gameWindow_) {
        // Some IMEs follow the native caret instead of the IMM placement forms.
        const int height = bottom - top;
        const bool recreate = caretHeight_ != height;
        if (recreate) {
            ClearCandidateCaret();
            if (CreateCaret(static_cast<HWND>(gameWindow_), nullptr, 1, height)) caretHeight_ = height;
        }
        if (caretHeight_ && (moved || recreate)) SetCaretPos(left, top);
    }
    if (moved && composing_) UpdateCandidatePosition();
}

void WinInput::ClearCandidateCaret() {
    if (!caretHeight_) return;
    DestroyCaret();
    caretHeight_ = 0;
}

void WinInput::UpdateCandidatePosition() const {
    // Keep the system candidate list clear of the entire scaled character cell.
    const auto window = static_cast<HWND>(gameWindow_);
    if (const HIMC context = ImmGetContext(window)) {
        COMPOSITIONFORM composition{};
        composition.dwStyle = CFS_POINT;
        composition.ptCurrentPos = {candidateLeft_, candidateTop_};
        ImmSetCompositionWindow(context, &composition);
        CANDIDATEFORM candidate{};
        candidate.dwStyle = CFS_EXCLUDE;
        candidate.ptCurrentPos = {candidateLeft_, candidateBottom_};
        candidate.rcArea = {candidateLeft_, candidateTop_, candidateRight_, candidateBottom_};
        ImmSetCandidateWindow(context, &candidate);
        ImmReleaseContext(window, context);
    }
}

void WinInput::ObserveMessage(unsigned int message, unsigned long long parameter, unsigned long long flags) {
    if (message == WM_KILLFOCUS) ClearCandidateCaret();
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && !(flags & (1ULL << 30))) {
        ++keyPresses_;
    }
    if (chinesePractice_ && message == WM_KEYDOWN) {
        if (parameter == VK_PROCESSKEY) {
            // Some IMEs keep the reading private (both IMM strings are empty).
            // Follow the scan code only for keys Windows passes to the IME.
            const auto scan = static_cast<UINT>((flags >> 16) & 0xff);
            ObservePinyinKey(MapVirtualKeyW(scan, MAPVK_VSC_TO_VK_EX));
        } else if (!observedPinyin_.empty() && parameter == VK_ESCAPE) {
            imeActivity_ = true;
            ClearPinyin();
        }
    }
    if (message == WM_IME_STARTCOMPOSITION) {
        composing_ = true;
        pinyin_.clear();
        UpdateCandidatePosition();
    }
    if (message == WM_IME_COMPOSITION && (flags & (GCS_COMPSTR | GCS_COMPREADSTR))) {
        composing_ = true;
        ReadComposition();
    }
    if (message == WM_IME_STARTCOMPOSITION || message == WM_IME_COMPOSITION ||
        message == WM_IME_ENDCOMPOSITION || message == WM_IME_CHAR ||
        (message == WM_IME_NOTIFY && (parameter == IMN_OPENCANDIDATE || parameter == IMN_CHANGECANDIDATE)) ||
        (message == WM_KEYDOWN && parameter == VK_PROCESSKEY)) {
        imeActivity_ = true;
    }
    if (message == WM_IME_ENDCOMPOSITION || message == WM_KILLFOCUS ||
        message == WM_INPUTLANGCHANGE) {
        ClearPinyin();
    }
}
