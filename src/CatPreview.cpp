#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "CatPreview.hpp"

#include <windows.h>
#include <dwmapi.h>
#include <uiautomationclient.h>
#include <oleauto.h>

#include <algorithm>
#include <array>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <regex>
#include <string_view>
#include <vector>

namespace {
namespace fs = std::filesystem;

constexpr std::array<std::string_view, 3> kBreedNames{"black", "siamese", "huangzongzi"};

enum class SettingPage { General, Input, Privacy };
struct OriginalSetting {
    std::string_view key;
    const wchar_t* label;
    const wchar_t* english;
    SettingPage page = SettingPage::General;
};

constexpr OriginalSetting kOriginalSettings[]{
    {"breed", L"breed", L""},
    {"handoverAnimation", L"交换动画", L"Handover animation"},
    {"duelVoice", L"对峙配音", L"Duel voice"},
    {"reducedMotion", L"减少动态效果", L"Reduce motion"},
    {"paused", L"暂停键鼠同步", L"Pause keyboard and mouse sync", SettingPage::Input},
    {"showKeyBubbles", L"按键气泡", L"Key bubbles", SettingPage::Input},
    {"showKeyLabels", L"键帽刻字", L"Keycap labels", SettingPage::Input},
    {"privacyMode", L"隐私模式", L"Privacy mode", SettingPage::Privacy},
};
static_assert(std::size(kOriginalSettings) == static_cast<int>(CatSetting::Count));

template<std::size_t N>
void ReadChoice(const std::array<std::string_view, N>& options, std::string_view value, int& destination) {
    const auto found = std::find(options.begin(), options.end(), value);
    if (found != options.end()) destination = static_cast<int>(found - options.begin());
}

fs::path ClackSettingsPath() {
    std::array<wchar_t, 32768> value{};
    const DWORD length = GetEnvironmentVariableW(L"APPDATA", value.data(), value.size());
    if (length == 0 || length >= value.size()) {
        return {};
    }
    return fs::path(value.data()) / L"dev.mossling.companion" / L"settings.json";
}

std::string ReadSettings(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

struct PetSearch {
    DWORD processId;
    HWND window = nullptr;
};

bool WindowBelongsTo(HWND window, DWORD processId) {
    DWORD owner = 0;
    GetWindowThreadProcessId(window, &owner);
    return owner == processId;
}

BOOL CALLBACK FindSettingsWindow(HWND window, LPARAM parameter) {
    auto& search = *reinterpret_cast<PetSearch*>(parameter);
    wchar_t title[64]{};
    if (WindowBelongsTo(window, search.processId) && IsWindowVisible(window) &&
        GetWindowTextW(window, title, 64) && std::wcsncmp(title, L"Clack Clack ", 12) == 0) {
        search.window = window;
        return FALSE;
    }
    return TRUE;
}

HWND FindTrayWindow(HWND parent, DWORD processId) {
    HWND window = nullptr;
    while ((window = FindWindowExW(parent, window, L"tray_icon_app", nullptr))) {
        if (WindowBelongsTo(window, processId)) {
            return window;
        }
    }
    return nullptr;
}

void ParkSettings(HWND settings) {
    RECT bounds{};
    if (GetWindowRect(settings, &bounds)) {
        const int left = GetSystemMetrics(SM_XVIRTUALSCREEN) - (bounds.right - bounds.left) - 32;
        const int top = GetSystemMetrics(SM_YVIRTUALSCREEN);
        if (bounds.left != left || bounds.top != top) {
            SetWindowPos(settings, nullptr, left, top, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
        }
    }
}

void CALLBACK OnSettingsShown(HWINEVENTHOOK, DWORD, HWND window, LONG object, LONG child,
                              DWORD, DWORD) {
    wchar_t title[64]{};
    if (window && object == OBJID_WINDOW && child == CHILDID_SELF &&
        GetWindowTextW(window, title, 64) && std::wcsncmp(title, L"Clack Clack ", 12) == 0) {
        ParkSettings(window);
    }
}

struct ReleaseCom {
    void operator()(IUnknown* object) const { object->Release(); }
};

template<class T>
using Com = std::unique_ptr<T, ReleaseCom>;

Com<IUIAutomationElement> FindControl(IUIAutomation* ui, IUIAutomationElement* root,
                                     PROPERTYID property, const wchar_t* text, CONTROLTYPEID type) {
    VARIANT value{};
    value.vt = VT_BSTR;
    value.bstrVal = SysAllocString(text);
    IUIAutomationCondition* nameRaw = nullptr;
    const HRESULT result = ui->CreatePropertyCondition(property, value, &nameRaw);
    VariantClear(&value);
    const Com<IUIAutomationCondition> name(nameRaw);
    if (FAILED(result)) return {};

    value.vt = VT_I4;
    value.lVal = type;
    IUIAutomationCondition* typeRaw = nullptr;
    ui->CreatePropertyCondition(UIA_ControlTypePropertyId, value, &typeRaw);
    const Com<IUIAutomationCondition> typeCondition(typeRaw);
    if (!typeCondition) return {};
    IUIAutomationCondition* bothRaw = nullptr;
    ui->CreateAndCondition(name.get(), typeCondition.get(), &bothRaw);
    const Com<IUIAutomationCondition> both(bothRaw);
    if (!both) return {};
    IUIAutomationElement* element = nullptr;
    root->FindFirst(TreeScope_Descendants, both.get(), &element);
    return Com<IUIAutomationElement>(element);
}

template<class T>
Com<T> ReadPattern(IUIAutomationElement* element, PATTERNID id) {
    T* pattern = nullptr;
    if (element) {
        element->GetCurrentPatternAs(id, __uuidof(T), reinterpret_cast<void**>(&pattern));
    }
    return Com<T>(pattern);
}

bool Invoke(IUIAutomationElement* element) {
    const auto invoke = ReadPattern<IUIAutomationInvokePattern>(element, UIA_InvokePatternId);
    return invoke && SUCCEEDED(invoke->Invoke());
}

bool SelectOption(IUIAutomation* ui, IUIAutomationElement* root, const wchar_t* id, int index) {
    const auto combo = FindControl(ui, root, UIA_AutomationIdPropertyId, id, UIA_ComboBoxControlTypeId);
    const auto dropdown = ReadPattern<IUIAutomationExpandCollapsePattern>(combo.get(), UIA_ExpandCollapsePatternId);
    if (!dropdown) return false;
    ExpandCollapseState state{};
    dropdown->get_CurrentExpandCollapseState(&state);
    if (state != ExpandCollapseState_Expanded && FAILED(dropdown->Expand())) return false;
    VARIANT type{};
    type.vt = VT_I4;
    type.lVal = UIA_ListItemControlTypeId;
    IUIAutomationCondition* conditionRaw = nullptr;
    ui->CreatePropertyCondition(UIA_ControlTypePropertyId, type, &conditionRaw);
    const Com<IUIAutomationCondition> condition(conditionRaw);
    if (!condition) return false;
    IUIAutomationElementArray* listRaw = nullptr;
    root->FindAll(TreeScope_Descendants, condition.get(), &listRaw);
    const Com<IUIAutomationElementArray> list(listRaw);
    int count = 0;
    if (!list || FAILED(list->get_Length(&count)) || count != 3) {
        return false;
    }
    IUIAutomationElement* itemRaw = nullptr;
    list->GetElement(index, &itemRaw);
    const Com<IUIAutomationElement> item(itemRaw);
    return Invoke(item.get());
}

bool ApplyPreference(HWND window, CatSetting setting, int value) {
    IUIAutomation* uiRaw = nullptr;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IUIAutomation, reinterpret_cast<void**>(&uiRaw)))) return false;
    const Com<IUIAutomation> ui(uiRaw);
    IUIAutomationElement* rootRaw = nullptr;
    if (FAILED(ui->ElementFromHandle(window, &rootRaw))) return false;
    const Com<IUIAutomationElement> root(rootRaw);
    const auto& entry = kOriginalSettings[static_cast<int>(setting)];
    if (entry.page != SettingPage::General) {
        const bool input = entry.page == SettingPage::Input;
        auto tab = FindControl(ui.get(), root.get(), UIA_NamePropertyId,
                               input ? L"键鼠同步" : L"隐私与权限", UIA_ButtonControlTypeId);
        if (!tab) tab = FindControl(ui.get(), root.get(), UIA_NamePropertyId,
                                    input ? L"Keyboard & Mouse" : L"Privacy & Permissions", UIA_ButtonControlTypeId);
        Invoke(tab.get());
    }
    if (setting == CatSetting::Breed) {
        return SelectOption(ui.get(), root.get(), entry.label, value);
    }
    auto control = FindControl(ui.get(), root.get(), UIA_NamePropertyId, entry.label, UIA_ButtonControlTypeId);
    if (!control) control = FindControl(ui.get(), root.get(), UIA_NamePropertyId, entry.english, UIA_ButtonControlTypeId);
    const auto toggle = ReadPattern<IUIAutomationTogglePattern>(control.get(), UIA_TogglePatternId);
    ToggleState state{};
    return toggle && SUCCEEDED(toggle->get_CurrentToggleState(&state)) &&
           ((state == ToggleState_On) == (value != 0) || SUCCEEDED(toggle->Toggle()));
}

BOOL CALLBACK FindPetWindow(HWND window, LPARAM parameter) {
    auto& search = *reinterpret_cast<PetSearch*>(parameter);
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);

    wchar_t title[32]{};
    if (processId != search.processId ||
        !GetWindowTextW(window, title, 32) || std::wcscmp(title, L"Clack Clack") != 0) {
        return TRUE;
    }
    search.window = window;
    return FALSE;
}

HWND CreateCloakedOwner() {
    const auto owner = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"",
                                       WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!owner) return nullptr;
    const BOOL cloak = TRUE;
    if (FAILED(DwmSetWindowAttribute(owner, DWMWA_CLOAK, &cloak, sizeof(cloak)))) {
        DestroyWindow(owner);
        return nullptr;
    }
    ShowWindow(owner, SW_SHOWNOACTIVATE);
    return owner;
}

bool AttachToCloakedOwner(HWND pet, HWND owner) {
    // The foreign window inherits its owner's cloak and remains a DWM thumbnail source.
    if (GetWindow(pet, GW_OWNER) != owner) {
        SetWindowLongPtrW(pet, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
    }
    DWORD cloaked = 0;
    return GetWindow(pet, GW_OWNER) == owner &&
           SUCCEEDED(DwmGetWindowAttribute(pet, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked;
}
}  // namespace

DesktopWorkArea GetDesktopWorkArea() {
    // Match the pixel coordinates raylib uses after creating its Windows window.
    SetProcessDPIAware();
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor)) {
        const RECT& work = monitor.rcWork;
        return {work.left, work.top, work.right - work.left, work.bottom - work.top};
    }
    return {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
}

CatPreview::CatPreview(bool startPet) {
    ReadPreferences();
    if (startPet) Start();
}

void CatPreview::ReadPreferences() {
    static const std::regex field(R"json("([a-zA-Z]+)"\s*:\s*(?:"([a-zA-Z0-9-]+)"|(true|false)))json");
    const std::string document = ReadSettings(ClackSettingsPath());
    for (std::sregex_iterator next(document.begin(), document.end(), field), end; next != end; ++next) {
        const auto& match = *next;
        const auto key = match[1].str();
        const auto item = std::find_if(std::begin(kOriginalSettings), std::end(kOriginalSettings),
                                       [&](const OriginalSetting& setting) { return setting.key == key; });
        if (item == std::end(kOriginalSettings)) continue;
        const int index = static_cast<int>(item - std::begin(kOriginalSettings));
        const auto setting = static_cast<CatSetting>(index);
        const auto value = match[2].str();
        if (setting == CatSetting::Breed) ReadChoice(kBreedNames, value, preferences_[index]);
        else if (match[3].matched) preferences_[index] = match[3] == "true";
    }
}

void CatPreview::Start() {
    std::array<wchar_t, 32768> buffer{};
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), buffer.size());
    if (length == 0 || length >= buffer.size()) {
        return;
    }
    const fs::path build = fs::path(buffer.data()).parent_path().parent_path();
    const fs::path folder = build / L"clack-clack" / L"original";
    const fs::path exe = folder / L"clack-clack.exe";
    gameWindow_ = CreateCloakedOwner();
    if (!gameWindow_) return;

    std::unique_ptr<void, decltype(&CloseHandle)> job(CreateJobObjectW(nullptr, nullptr), CloseHandle);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        return;
    }

    // Assign the job at creation, before Clack-Clack can launch its WebView2 processes.
    SIZE_T bytes = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
    if (!bytes) return;
    std::vector<BYTE> storage(bytes);
    const auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(attributes, 1, 0, &bytes)) return;

    HANDLE jobHandle = job.get();
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESHOWWINDOW;
    startup.StartupInfo.wShowWindow = SW_HIDE;
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION info{};
    const bool started = UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST,
                                                  &jobHandle, sizeof(jobHandle), nullptr, nullptr) &&
                         CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, EXTENDED_STARTUPINFO_PRESENT,
                                        nullptr, folder.c_str(), &startup.StartupInfo, &info);
    DeleteProcThreadAttributeList(attributes);
    if (started) {
        CloseHandle(info.hThread);
        catJob_ = job.release();
        catProcess_ = info.hProcess;
    }
}

CatPreview::~CatPreview() {
    Stop();
}

void CatPreview::Stop() {
    if (settingsHook_) {
        UnhookWinEvent(static_cast<HWINEVENTHOOK>(settingsHook_));
        settingsHook_ = nullptr;
    }
    if (thumbnail_) {
        DwmUnregisterThumbnail(thumbnail_);
        thumbnail_ = nullptr;
    }
    if (catProcess_ && catWindow_) {
        const auto pet = static_cast<HWND>(catWindow_);
        DWORD owner = 0;
        GetWindowThreadProcessId(pet, &owner);
        if (owner && owner == GetProcessId(catProcess_)) {
            ShowWindowAsync(pet, SW_HIDE);
            if (PostMessageW(pet, WM_CLOSE, 0, 0)) WaitForSingleObject(catProcess_, 450);
        }
    }
    if (catJob_) {
        CloseHandle(catJob_);
        catJob_ = nullptr;
    }
    if (catProcess_) {
        WaitForSingleObject(catProcess_, 1000);
        CloseHandle(catProcess_);
    }
    if (gameWindow_) {
        DestroyWindow(static_cast<HWND>(gameWindow_));
        gameWindow_ = nullptr;
    }
    catWindow_ = nullptr;
    catProcess_ = nullptr;
}

void CatPreview::SetPreference(CatSetting setting, int value) {
    if (!Ready() || settingsStatus_ == SettingChange::Applying ||
        Preference(setting) == value) return;
    requestedSetting_ = setting;
    requestedValue_ = value;
    commandSent_ = false;
    settingsStatus_ = SettingChange::Applying;
    settingsDeadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    const DWORD processId = GetProcessId(catProcess_);
    PetSearch search{processId};
    EnumWindows(FindSettingsWindow, reinterpret_cast<LPARAM>(&search));
    if (search.window) {
        settingsWindow_ = search.window;
        ParkSettings(search.window);
        return;
    }
    settingsHook_ = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, nullptr,
                                   OnSettingsShown, processId, 0, WINEVENT_OUTOFCONTEXT);
    HWND tray = FindTrayWindow(nullptr, processId);
    if (!tray) {
        tray = FindTrayWindow(HWND_MESSAGE, processId);
    }
    // Clack-Clack 0.2.35's native tray menu has Settings at command 1001.
    constexpr WPARAM kOriginalSettingsCommand = 1001;
    if (!tray || !PostMessageW(tray, WM_COMMAND, kOriginalSettingsCommand, 0)) {
        settingsDeadline_ = std::chrono::steady_clock::now();
    }
}

void CatPreview::UpdateSettings(void* gameWindow) {
    if (settingsStatus_ != SettingChange::Applying) return;
    const auto game = static_cast<HWND>(gameWindow);
    if (!settingsWindow_) {
        PetSearch search{GetProcessId(catProcess_)};
        EnumWindows(FindSettingsWindow, reinterpret_cast<LPARAM>(&search));
        settingsWindow_ = search.window;
    }
    const auto settings = static_cast<HWND>(settingsWindow_);
    if (settings) {
        ParkSettings(settings);
        if (GetForegroundWindow() == settings) SetForegroundWindow(game);
    }
    const bool applied = Preference(requestedSetting_) == requestedValue_;
    if (applied || std::chrono::steady_clock::now() >= settingsDeadline_) {
        settingsStatus_ = applied ? SettingChange::Idle : SettingChange::Failed;
        if (settings) PostMessageW(settings, WM_CLOSE, 0, 0);
        settingsWindow_ = nullptr;
        if (settingsHook_) {
            UnhookWinEvent(static_cast<HWINEVENTHOOK>(settingsHook_));
            settingsHook_ = nullptr;
        }
    } else if (settings && !commandSent_) {
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(initialized) || initialized == RPC_E_CHANGED_MODE) {
            commandSent_ = ApplyPreference(settings, requestedSetting_, requestedValue_);
        }
        if (SUCCEEDED(initialized)) CoUninitialize();
    }
}

bool CatPreview::Starting() const {
    return catProcess_ && !thumbnail_ && WaitForSingleObject(catProcess_, 0) == WAIT_TIMEOUT;
}

void CatPreview::Update(void* gameWindow, int previewTop, int previewHeight, bool showPreview,
                            unsigned char opacity) {
    const auto game = static_cast<HWND>(gameWindow);
    if (!game || !catProcess_) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now >= nextSettingsRead_) {
        ReadPreferences();
        UpdateSettings(gameWindow);
        nextSettingsRead_ = now + std::chrono::milliseconds(250);
    }
    if (WaitForSingleObject(catProcess_, 0) != WAIT_TIMEOUT ||
        (catWindow_ && !IsWindow(static_cast<HWND>(catWindow_)))) {
        if (thumbnail_) {
            DwmUnregisterThumbnail(thumbnail_);
            thumbnail_ = nullptr;
        }
        catWindow_ = nullptr;
        return;
    }

    if (!thumbnail_) {
        PetSearch search{GetProcessId(catProcess_)};
        EnumWindows(FindPetWindow, reinterpret_cast<LPARAM>(&search));
        if (!search.window) {
            return;
        }
        if (!AttachToCloakedOwner(search.window, static_cast<HWND>(gameWindow_))) {
            ShowWindowAsync(search.window, SW_HIDE);
            return;
        }
        HTHUMBNAIL thumbnail = nullptr;
        if (FAILED(DwmRegisterThumbnail(game, search.window, &thumbnail))) {
            return;
        }
        catWindow_ = search.window;
        thumbnail_ = thumbnail;
        thumbnailRects_ = {};
        thumbnailVisible_ = false;
        if (GetForegroundWindow() == search.window) {
            SetForegroundWindow(game);
        }
    }

    const auto pet = static_cast<HWND>(catWindow_);
    if (!showPreview || IsIconic(game)) {
        // A minimized window can report a zero-sized client area.
        if (IsWindowVisible(pet)) ShowWindowAsync(pet, SW_HIDE);
        if (thumbnailVisible_) {
            DWM_THUMBNAIL_PROPERTIES hidden{};
            hidden.dwFlags = DWM_TNP_VISIBLE;
            if (SUCCEEDED(DwmUpdateThumbnailProperties(thumbnail_, &hidden))) thumbnailVisible_ = false;
        }
        return;
    }
    RECT client{};
    POINT gameOrigin{};
    SIZE sourceSize{};
    if (!GetClientRect(game, &client) || !ClientToScreen(game, &gameOrigin) ||
        FAILED(DwmQueryThumbnailSourceSize(thumbnail_, &sourceSize)) ||
        sourceSize.cx <= 0 || sourceSize.cy <= 0) {
        return;
    }

    DWM_THUMBNAIL_PROPERTIES properties{};
    properties.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_RECTSOURCE | DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
    properties.fVisible = TRUE;
    properties.opacity = opacity;
    if (client.right <= 0 || previewHeight <= 0) {
        return;
    }

    // Measure the artwork at the source window's DPI so its scale does not depend
    // on the size of the surrounding transparent canvas.
    constexpr int kArtworkHeightDip = 206;
    using GetWindowDpi = UINT (WINAPI*)(HWND);
    static const auto getWindowDpi = reinterpret_cast<GetWindowDpi>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
    const int dpi = getWindowDpi ? getWindowDpi(pet) : 96;
    const int artworkHeight = MulDiv(kArtworkHeightDip, dpi > 0 ? dpi : 96, 96);
    const int previewArtworkHeight = std::max(1, MulDiv(previewHeight, 74, 100));
    const int sourceX = MulDiv(sourceSize.cx, 42, 100);
    const int sourceY = MulDiv(sourceSize.cy, 635, 1000);
    const int center = client.right / 2;
    const int middle = previewTop + previewHeight / 2;
    const int halfWidth = MulDiv(center, artworkHeight, previewArtworkHeight);
    properties.rcSource = {std::max(0, sourceX - halfWidth), std::max(0, sourceY - artworkHeight / 2),
                           std::min(static_cast<int>(sourceSize.cx), sourceX + halfWidth),
                           std::min(static_cast<int>(sourceSize.cy), sourceY + artworkHeight / 2)};
    const auto toPreview = [&](int pixels) { return MulDiv(pixels, previewArtworkHeight, artworkHeight); };
    properties.rcDestination = {center + toPreview(properties.rcSource.left - sourceX),
                                middle + toPreview(properties.rcSource.top - sourceY),
                                center + toPreview(properties.rcSource.right - sourceX),
                                middle + toPreview(properties.rcSource.bottom - sourceY)};
    // Map the preview midpoint to the source midpoint for Clack-Clack's global cursor tracking.
    const int x = gameOrigin.x + center - sourceX;
    const int y = gameOrigin.y + middle - sourceY;
    RECT native{};
    if (!GetWindowRect(pet, &native) || native.left != x || native.top != y || !IsWindowVisible(pet)) {
        SetWindowPos(pet, nullptr, x, y, 0, 0,
                     SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
    }
    const std::array<long, 8> rects{properties.rcSource.left, properties.rcSource.top,
                                   properties.rcSource.right, properties.rcSource.bottom,
                                   properties.rcDestination.left, properties.rcDestination.top,
                                   properties.rcDestination.right, properties.rcDestination.bottom};
    if ((rects != thumbnailRects_ || opacity != thumbnailOpacity_ || !thumbnailVisible_) &&
        SUCCEEDED(DwmUpdateThumbnailProperties(thumbnail_, &properties))) {
        thumbnailRects_ = rects;
        thumbnailOpacity_ = opacity;
        thumbnailVisible_ = true;
    }
}
