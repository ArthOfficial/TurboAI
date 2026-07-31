#include "ai/GeminiProtocol.h"
#include "common/Text.h"
#include "config/ConfigStore.h"
#include "hotkey/Hotkey.h"
#include "logging/Logger.h"
#include "source/SourceDocument.h"
#include "ui/OverlayLayout.h"
#include "ui/OverlayPlacement.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <winhttp.h>

#include <atomic>
#include <fstream>
#include <mutex>
#include <memory>
#include <thread>

namespace {

const UINT kOverlayHotkeyId = 1001;
const UINT kSettingsHotkeyId = 1002;
const UINT kAiComplete = WM_APP + 10;
const int kMode = 10, kPrompt = 11, kSend = 12, kOpenSettings = 13, kCancel = 14, kStatus = 15;
const int kResponse = 16, kSourceInfo = 17, kChooseFile = 18;
const int kApiKey = 20, kModel = 21, kSourcePath = 22, kBrowse = 23, kOverlayKey = 24, kSettingsKey = 25;
const int kCompatibility = 26, kSaveSettings = 27;
const int kTitle = 28, kResponseCaption = 29, kExpand = 30;
const int kHeaderToolbar = 31;
const COLORREF kOverlayBackground = RGB(43, 46, 51);
const COLORREF kEditBackground = RGB(34, 37, 42);
const COLORREF kOverlayText = RGB(222, 225, 230);

struct AiResponse {
    bool ok = false;
    bool cancelled = false;
    bool sourceAttempted = false;
    bool sourceApplied = false;
    turboai::ReplyDestination destination = turboai::ReplyDestination::Response;
    std::string text;
    std::wstring message;
    std::wstring backupPath;
};

struct Application {
    HINSTANCE instance = nullptr;
    HWND mainWindow = nullptr;
    HWND overlay = nullptr;
    HWND settings = nullptr;
    turboai::AppConfig config;
    std::wstring iniPath;
    std::unique_ptr<turboai::Logger> logger;
    HANDLE instanceMutex = nullptr;
    UINT showOverlayMessage = 0;
    std::atomic<bool> cancelled{false};
    std::thread worker;
    bool responseExpanded = false;
    HFONT codeFont = nullptr;
    HBRUSH overlayBrush = nullptr;
    HBRUSH editBrush = nullptr;
};

Application g_app;

void Log(const std::wstring& message) {
    if (g_app.logger) g_app.logger->Write(message);
}

std::wstring ModuleDirectory() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring result(path);
    const std::wstring::size_type slash = result.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : result.substr(0, slash);
}

std::wstring SystemError(DWORD code) {
    wchar_t message[256] = {};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                   message, static_cast<DWORD>(_countof(message)), nullptr);
    return std::wstring(message);
}

std::wstring ControlText(HWND window, int id) {
    HWND control = GetDlgItem(window, id);
    const int length = GetWindowTextLengthW(control);
    std::wstring value(length, L'\0');
    if (length > 0) GetWindowTextW(control, &value[0], length + 1);
    return value;
}

void SetStatus(const std::wstring& message) {
    Log(message);
    if (g_app.overlay) SetWindowTextW(GetDlgItem(g_app.overlay, kStatus), message.c_str());
}

std::string JsonEscape(const std::string& value) {
    std::string result;
    for (std::string::const_iterator it = value.begin(); it != value.end(); ++it) {
        switch (*it) {
        case '\\': result += "\\\\"; break;
        case '"': result += "\\\""; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default: result += *it; break;
        }
    }
    return result;
}

bool ReadFileUtf8(const std::wstring& path, std::string& content, std::wstring& error) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { error = L"Cannot open the selected source file."; return false; }
    LARGE_INTEGER size = {};
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 2 * 1024 * 1024) {
        CloseHandle(file); error = L"Source file must be between 1 byte and 2 MB."; return false;
    }
    content.resize(static_cast<std::size_t>(size.QuadPart));
    DWORD read = 0;
    const BOOL ok = ReadFile(file, &content[0], static_cast<DWORD>(content.size()), &read, nullptr);
    CloseHandle(file);
    if (!ok || read != content.size()) { error = L"Cannot read the selected source file."; return false; }
    return true;
}

AiResponse CallGemini(const turboai::AppConfig& config, int mode, const std::string& source,
                      const std::string& prompt) {
    AiResponse result;
    const char* modes[] = {"Plan", "Fix"};
    if (mode < 0 || mode > 1) {
        mode = 0;
    }
    Log(L"Gemini request started: " + turboai::FromUtf8(modes[mode]) + L".");
    const std::string instruction = config.turboCompatibility
        ? "You are Turbo. Follow the user's actual request and keep generated code compatible with classic Turbo C++: no C++11 syntax, modern STL, or unsupported headers. "
        : "You are Turbo. Follow the user's actual request and generate compatible C++ when code is requested. ";
    const std::string destinationRule =
        "Start every reply with exactly one line: TURBO_DESTINATION: COMMENT if the user explicitly asks to create, write, add, fix, edit, or save code in the selected source file; otherwise start with TURBO_DESTINATION: RESPONSE. After that first line, write the normal helpful reply. Do not mention this marker in the reply. For COMMENT, return only one complete, simple beginner Turbo C++ program: no explanation, headings, Markdown fences, backticks, or using namespace std. Its first lines must be exactly #include<iostream.h>, then #include<conio.h>, then void main(), then {, then clrscr();.";
    const std::string request = "{\"systemInstruction\":{\"parts\":[{\"text\":\"" + JsonEscape(instruction) +
        JsonEscape(destinationRule) + "\"}]},\"contents\":[{\"parts\":[{\"text\":\"Mode: " + modes[mode] + "\\nUser request: " +
        JsonEscape(prompt) + "\\nSource file:\\n" + JsonEscape(source) +
        "\"}]}]}";

    HINTERNET session = WinHttpOpen(L"TurboAI/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        result.message = L"Cannot start the Windows network client. " + SystemError(GetLastError());
        Log(result.message);
        return result;
    }
    WinHttpSetTimeouts(session, 5000, 5000, 10000, 60000);
    HINTERNET connection = WinHttpConnect(session, L"generativelanguage.googleapis.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection) {
        result.message = L"Cannot reach Gemini. Check the internet connection. " + SystemError(GetLastError());
        WinHttpCloseHandle(session);
        Log(result.message);
        return result;
    }
    const std::wstring target = L"/v1beta/models/" + config.model + L":generateContent";
    HINTERNET requestHandle = WinHttpOpenRequest(connection, L"POST", target.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!requestHandle) {
        result.message = L"Cannot prepare the Gemini request. " + SystemError(GetLastError());
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        Log(result.message);
        return result;
    }
    const std::wstring headers = L"Content-Type: application/json\r\nx-goog-api-key: " + config.apiKey + L"\r\n";
    if (!WinHttpSendRequest(requestHandle, headers.c_str(), static_cast<DWORD>(headers.size()),
                            const_cast<char*>(request.data()), static_cast<DWORD>(request.size()),
                            static_cast<DWORD>(request.size()), 0)) {
        result.message = L"Cannot send the Gemini request. Check the internet connection. " + SystemError(GetLastError());
        WinHttpCloseHandle(requestHandle);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        Log(result.message);
        return result;
    }
    if (!WinHttpReceiveResponse(requestHandle, nullptr)) {
        result.message = L"Gemini did not respond. Check the internet connection. " + SystemError(GetLastError());
        WinHttpCloseHandle(requestHandle);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        Log(result.message);
        return result;
    }
    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (!WinHttpQueryHeaders(requestHandle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
        result.message = L"Cannot read Gemini response status. " + SystemError(GetLastError());
        WinHttpCloseHandle(requestHandle);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        Log(result.message);
        return result;
    }
    std::string response;
    bool readOk = true;
    DWORD readError = ERROR_SUCCESS;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(requestHandle, &available)) {
            readOk = false;
            readError = GetLastError();
            break;
        }
        if (available == 0) break;
        const std::size_t previous = response.size();
        response.resize(previous + available);
        DWORD read = 0;
        if (!WinHttpReadData(requestHandle, &response[previous], available, &read)) {
            readOk = false;
            readError = GetLastError();
            break;
        }
        response.resize(previous + read);
    }
    WinHttpCloseHandle(requestHandle);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    if (g_app.cancelled.load()) { result.cancelled = true; Log(L"Gemini request cancelled before result was applied."); return result; }
    if (!readOk) {
        result.message = L"Gemini response was interrupted. Check the internet connection. " + SystemError(readError);
        Log(result.message);
        return result;
    }
    Log(L"Gemini HTTP status: " + std::to_wstring(statusCode) + L".");
    if (statusCode < 200 || statusCode > 299) {
        result.message = turboai::DescribeGeminiHttpFailure(statusCode, response);
        Log(result.message);
        return result;
    }
    const turboai::GeminiReply reply = turboai::ParseGeminiReply(response);
    if (!reply.valid) {
        result.message = reply.error.empty() ? L"Gemini returned an unexpected response." : reply.error;
        Log(result.message);
        return result;
    }
    result.ok = true;
    result.destination = reply.destination;
    result.text = reply.text;
    Log(L"Gemini response received. Destination: " +
        std::wstring(reply.destination == turboai::ReplyDestination::Comment ? L"comment" : L"response") + L".");
    return result;
}

void StartRequest() {
    if (g_app.worker.joinable()) { SetStatus(L"A request is already running."); return; }
    if (!g_app.config.IsUsableForRequests()) { SetStatus(L"Open Settings and enter an API key and source file."); return; }
    std::string source; std::wstring error;
    if (!ReadFileUtf8(g_app.config.selectedSourcePath, source, error)) { SetStatus(error); return; }
    const int mode = ComboBox_GetCurSel(GetDlgItem(g_app.overlay, kMode));
    const std::string prompt = turboai::ToUtf8(ControlText(g_app.overlay, kPrompt));
    if (prompt.empty()) { SetStatus(L"Type a request first."); return; }
    const turboai::AppConfig config = g_app.config;
    g_app.cancelled.store(false); EnableWindow(GetDlgItem(g_app.overlay, kSend), FALSE); SetStatus(L"Working...");
    g_app.worker = std::thread([config, source, prompt, mode]() {
        AiResponse* response = new AiResponse(CallGemini(config, mode, source, prompt));
        if (response->ok && response->destination == turboai::ReplyDestination::Comment && !g_app.cancelled.load()) {
            response->sourceAttempted = true;
            const turboai::AppliedRevision applied = turboai::SourceDocument::ApplyTurboComment(
                config.selectedSourcePath, source, response->text);
            response->sourceApplied = applied.applied;
            response->backupPath = applied.backupPath;
            if (!applied.applied) {
                response->message = applied.error;
                Log(L"Turbo comment could not be saved: " + applied.error);
            } else {
                Log(L"Turbo comment saved. Backup created: " + applied.backupPath);
            }
        }
        PostMessageW(g_app.mainWindow, kAiComplete, 0, reinterpret_cast<LPARAM>(response));
    });
}

void CancelRequest() {
    if (!g_app.worker.joinable()) { SetStatus(L"No request is running."); return; }
    g_app.cancelled.store(true);
    SetStatus(L"Cancelled. The source file was not changed.");
}

bool RegisterKeys() {
    UnregisterHotKey(g_app.mainWindow, kOverlayHotkeyId); UnregisterHotKey(g_app.mainWindow, kSettingsHotkeyId);
    turboai::Hotkey overlay, settings;
    if (!turboai::Hotkey::Parse(g_app.config.overlayHotkey, overlay) ||
        !turboai::Hotkey::Parse(g_app.config.settingsHotkey, settings) ||
        (overlay.modifiers == settings.modifiers && overlay.virtualKey == settings.virtualKey)) {
        Log(L"Hotkey registration failed: invalid or duplicate configured hotkeys.");
        return false;
    }
    if (!RegisterHotKey(g_app.mainWindow, kOverlayHotkeyId, overlay.modifiers, overlay.virtualKey)) {
        Log(L"Overlay hotkey registration failed. Windows error: " + std::to_wstring(GetLastError()));
        return false;
    }
    if (!RegisterHotKey(g_app.mainWindow, kSettingsHotkeyId, settings.modifiers, settings.virtualKey)) {
        Log(L"Settings hotkey registration failed. Windows error: " + std::to_wstring(GetLastError()));
        UnregisterHotKey(g_app.mainWindow, kOverlayHotkeyId);
        return false;
    }
    Log(L"Global hotkeys registered.");
    return true;
}

void ShowSettings();
void ShowOverlay();

bool ChooseSourceFile(HWND owner, std::wstring& selectedPath) {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW dialog = {};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = L"C++ source\0*.cpp;*.cxx;*.cc;*.h\0All files\0*.*\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = MAX_PATH;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&dialog)) {
        return false;
    }
    selectedPath = path;
    return true;
}

void HideOverlay() {
    if (g_app.overlay && IsWindowVisible(g_app.overlay)) {
        ShowWindow(g_app.overlay, SW_HIDE);
        Log(L"Overlay hidden.");
    }
}

void ToggleOverlay() {
    if (g_app.overlay && IsWindowVisible(g_app.overlay)) {
        HideOverlay();
    } else {
        ShowOverlay();
    }
}

void ChooseOverlaySource() {
    std::wstring selectedPath;
    if (!ChooseSourceFile(g_app.overlay, selectedPath)) {
        return;
    }
    g_app.config.selectedSourcePath = selectedPath;
    if (!turboai::ConfigStore(g_app.iniPath).Save(g_app.config)) {
        SetStatus(L"Source selected, but settings could not be saved.");
        return;
    }
    SetDlgItemTextW(g_app.overlay, kSourceInfo, selectedPath.c_str());
    SetStatus(L"Source file selected.");
    Log(L"Selected source file changed from the Turbo panel.");
}

RECT OverlayWorkingArea() {
    MONITORINFO monitor = {};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromWindow(g_app.overlay, MONITOR_DEFAULTTONEAREST), &monitor)) {
        return monitor.rcWork;
    }
    Log(L"GetMonitorInfo failed: " + SystemError(GetLastError()));
    RECT fallback = {};
    fallback.right = GetSystemMetrics(SM_CXSCREEN);
    fallback.bottom = GetSystemMetrics(SM_CYSCREEN);
    return fallback;
}

void MoveOverlayControl(int id, const turboai::OverlayRect& bounds) {
    HWND control = GetDlgItem(g_app.overlay, id);
    if (control) MoveWindow(control, bounds.x, bounds.y, bounds.width, bounds.height, TRUE);
}

LRESULT CALLBACK HeaderStaticSubclassProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                          UINT_PTR, DWORD_PTR) {
    if (message == WM_NCHITTEST) return HTTRANSPARENT;
    return DefSubclassProc(window, message, wParam, lParam);
}

HWND CreateHeaderToolbar(HWND parent, const turboai::OverlayRect& bounds) {
    HWND toolbar = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_NORESIZE |
            CCS_NOPARENTALIGN | CCS_NODIVIDER,
        bounds.x, bounds.y, bounds.width, bounds.height, parent,
        reinterpret_cast<HMENU>(kHeaderToolbar), g_app.instance, nullptr);
    if (!toolbar) return nullptr;

    SendMessageW(toolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    TBADDBITMAP bitmap = {HINST_COMMCTRL, IDB_STD_SMALL_COLOR};
    SendMessageW(toolbar, TB_ADDBITMAP, 0, reinterpret_cast<LPARAM>(&bitmap));
    TBBUTTON buttons[2] = {};
    buttons[0].iBitmap = STD_FILEOPEN;
    buttons[0].idCommand = kChooseFile;
    buttons[0].fsState = TBSTATE_ENABLED;
    buttons[0].fsStyle = TBSTYLE_BUTTON;
    buttons[1].iBitmap = STD_PROPERTIES;
    buttons[1].idCommand = kOpenSettings;
    buttons[1].fsState = TBSTATE_ENABLED;
    buttons[1].fsStyle = TBSTYLE_BUTTON;
    SendMessageW(toolbar, TB_ADDBUTTONS, _countof(buttons), reinterpret_cast<LPARAM>(buttons));
    return toolbar;
}

void ApplyOverlayLayout(bool expanded, bool showWindow) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(expanded);
    const turboai::OverlayPosition position = turboai::CalculateOverlayPosition(
        OverlayWorkingArea(), layout.width, layout.height);
    UINT flags = SWP_NOOWNERZORDER;
    if (showWindow) flags |= SWP_SHOWWINDOW;
    else flags |= SWP_NOACTIVATE;
    if (!SetWindowPos(g_app.overlay, HWND_TOPMOST, position.x, position.y,
                       layout.width, layout.height, flags)) {
        Log(L"SetWindowPos failed: " + SystemError(GetLastError()));
    }
    if (showWindow) BringWindowToTop(g_app.overlay);
    MoveOverlayControl(kTitle, layout.title);
    MoveOverlayControl(kSourceInfo, layout.sourcePath);
    MoveOverlayControl(kHeaderToolbar, layout.headerTools);
    MoveOverlayControl(kResponseCaption, layout.responseCaption);
    MoveOverlayControl(kExpand, layout.expand);
    MoveOverlayControl(kResponse, layout.response);
    MoveOverlayControl(kPrompt, layout.prompt);
    MoveOverlayControl(kMode, layout.mode);
    MoveOverlayControl(kSend, layout.send);
    MoveOverlayControl(kCancel, layout.cancel);
    MoveOverlayControl(kStatus, layout.status);
    SetWindowTextW(GetDlgItem(g_app.overlay, kExpand), expanded ? L"-" : L"+");
}

void SetOverlayResponseExpanded(bool expanded) {
    g_app.responseExpanded = expanded;
    ApplyOverlayLayout(expanded, IsWindowVisible(g_app.overlay) != FALSE);
}

LRESULT CALLBACK OverlayProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN) {
        HDC deviceContext = reinterpret_cast<HDC>(wParam);
        SetTextColor(deviceContext, kOverlayText);
        SetBkColor(deviceContext, kOverlayBackground);
        return reinterpret_cast<LRESULT>(g_app.overlayBrush);
    }
    if (message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX) {
        HDC deviceContext = reinterpret_cast<HDC>(wParam);
        SetTextColor(deviceContext, kOverlayText);
        SetBkColor(deviceContext, kEditBackground);
        return reinterpret_cast<LRESULT>(g_app.editBrush);
    }
    if (message == WM_NCHITTEST) {
        POINT point = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(window, &point);
        const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(g_app.responseExpanded);
        if (point.y >= 0 && point.y < 30 && point.x >= 0 && point.x < layout.headerTools.x) {
            return HTCAPTION;
        }
    }
    if (message == WM_COMMAND) {
        const int id = LOWORD(wParam);
        if (id == kSend) StartRequest();
        else if (id == kOpenSettings) ShowSettings();
        else if (id == kCancel) CancelRequest();
        else if (id == kChooseFile) ChooseOverlaySource();
        else if (id == kExpand) SetOverlayResponseExpanded(!g_app.responseExpanded);
        return 0;
    }
    if (message == WM_KEYDOWN && wParam == VK_ESCAPE) { HideOverlay(); return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

void ShowOverlay() {
    SetWindowTextW(GetDlgItem(g_app.overlay, kSourceInfo), g_app.config.selectedSourcePath.empty() ?
        L"Choose a .CPP file" : g_app.config.selectedSourcePath.c_str());
    g_app.responseExpanded = false;
    ApplyOverlayLayout(false, true);
    BringWindowToTop(g_app.overlay);
    if (!SetForegroundWindow(g_app.overlay)) Log(L"SetForegroundWindow did not activate the overlay.");
    SetFocus(GetDlgItem(g_app.overlay, kPrompt));
    Log(std::wstring(L"Overlay shown in compact mode; visible=") +
        (IsWindowVisible(g_app.overlay) ? L"yes" : L"no") + L".");
}

void SaveSettings() {
    turboai::AppConfig next = g_app.config;
    next.apiKey = ControlText(g_app.settings, kApiKey); next.model = ControlText(g_app.settings, kModel);
    next.selectedSourcePath = ControlText(g_app.settings, kSourcePath); next.overlayHotkey = ControlText(g_app.settings, kOverlayKey);
    next.settingsHotkey = ControlText(g_app.settings, kSettingsKey);
    next.turboCompatibility = IsDlgButtonChecked(g_app.settings, kCompatibility) == BST_CHECKED;
    turboai::Hotkey first, second;
    if (!next.selectedSourcePath.empty() && GetFileAttributesW(next.selectedSourcePath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(g_app.settings, L"Select an existing .CPP or .H file.", L"TurboAI", MB_ICONWARNING); return;
    }
    if (!turboai::Hotkey::Parse(next.overlayHotkey, first) || !turboai::Hotkey::Parse(next.settingsHotkey, second)) {
        MessageBoxW(g_app.settings, L"Use a hotkey such as Ctrl+Alt+W.", L"TurboAI", MB_ICONWARNING); return;
    }
    g_app.config = next;
    if (!turboai::ConfigStore(g_app.iniPath).Save(g_app.config)) {
        MessageBoxW(g_app.settings, L"TurboAI could not save its settings file.", L"TurboAI", MB_ICONWARNING);
        return;
    }
    SetDlgItemTextW(g_app.overlay, kSourceInfo, g_app.config.selectedSourcePath.empty() ?
        L"Select a .CPP file with Change" : g_app.config.selectedSourcePath.c_str());
    const bool registered = RegisterKeys();
    ShowWindow(g_app.settings, SW_HIDE); SetStatus(L"Settings saved.");
    if (!registered) SetStatus(L"Settings saved. Open panel works, but another app is using one of the hotkeys.");
}

LRESULT CALLBACK SettingsProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_COMMAND) {
        if (LOWORD(wParam) == kBrowse) {
            std::wstring selectedPath;
            if (ChooseSourceFile(window, selectedPath)) SetDlgItemTextW(window, kSourcePath, selectedPath.c_str());
        } else if (LOWORD(wParam) == kSaveSettings) SaveSettings();
        return 0;
    }
    if (message == WM_CLOSE) { ShowWindow(window, SW_HIDE); return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

void Label(HWND parent, const wchar_t* text, int x, int y) { CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, 105, 20, parent, nullptr, g_app.instance, nullptr); }
HWND Edit(HWND parent, int id, int x, int y, int width, const std::wstring& text, bool password = false) {
    HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | (password ? ES_PASSWORD : 0), x, y, width, 23, parent, reinterpret_cast<HMENU>(id), g_app.instance, nullptr); return edit;
}

void ShowSettings() {
    if (!g_app.settings) {
        g_app.settings = CreateWindowExW(WS_EX_APPWINDOW, L"TurboAISettings", L"TurboAI Settings", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
            CW_USEDEFAULT, CW_USEDEFAULT, 520, 295, nullptr, nullptr, g_app.instance, nullptr);
        Label(g_app.settings, L"Gemini API key", 15, 20); Edit(g_app.settings, kApiKey, 125, 18, 360, g_app.config.apiKey, true);
        Label(g_app.settings, L"Model", 15, 55); Edit(g_app.settings, kModel, 125, 53, 360, g_app.config.model);
        Label(g_app.settings, L"Source file", 15, 90); Edit(g_app.settings, kSourcePath, 125, 88, 280, g_app.config.selectedSourcePath);
        CreateWindowW(L"BUTTON", L"Browse...", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 415, 88, 70, 23, g_app.settings, reinterpret_cast<HMENU>(kBrowse), g_app.instance, nullptr);
        Label(g_app.settings, L"Turbo hotkey", 15, 125); Edit(g_app.settings, kOverlayKey, 125, 123, 150, g_app.config.overlayHotkey);
        Label(g_app.settings, L"Settings hotkey", 15, 160); Edit(g_app.settings, kSettingsKey, 125, 158, 150, g_app.config.settingsHotkey);
        CreateWindowW(L"BUTTON", L"Turbo C++ compatibility", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 125, 195, 220, 22, g_app.settings, reinterpret_cast<HMENU>(kCompatibility), g_app.instance, nullptr);
        CreateWindowW(L"BUTTON", L"Save", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 395, 235, 90, 28, g_app.settings, reinterpret_cast<HMENU>(kSaveSettings), g_app.instance, nullptr);
    }
    SetDlgItemTextW(g_app.settings, kApiKey, g_app.config.apiKey.c_str()); SetDlgItemTextW(g_app.settings, kModel, g_app.config.model.c_str());
    SetDlgItemTextW(g_app.settings, kSourcePath, g_app.config.selectedSourcePath.c_str()); SetDlgItemTextW(g_app.settings, kOverlayKey, g_app.config.overlayHotkey.c_str()); SetDlgItemTextW(g_app.settings, kSettingsKey, g_app.config.settingsHotkey.c_str());
    CheckDlgButton(g_app.settings, kCompatibility, g_app.config.turboCompatibility ? BST_CHECKED : BST_UNCHECKED);
    ShowWindow(g_app.settings, SW_SHOW); SetForegroundWindow(g_app.settings);
}

LRESULT CALLBACK MainProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == g_app.showOverlayMessage) { ShowOverlay(); return 0; }
    if (message == WM_HOTKEY) {
        Log(L"Global hotkey received: " + std::to_wstring(wParam));
        if (wParam == kOverlayHotkeyId) ToggleOverlay(); else if (wParam == kSettingsHotkeyId) ShowSettings();
        return 0;
    }
    if (message == kAiComplete) {
        AiResponse* response = reinterpret_cast<AiResponse*>(lParam);
        if (g_app.worker.joinable()) g_app.worker.join(); EnableWindow(GetDlgItem(g_app.overlay, kSend), TRUE);
        if (response->cancelled) {
            SetStatus(L"Cancelled. The source file was not changed.");
        } else if (!response->ok) {
            if (!response->text.empty()) SetDlgItemTextW(g_app.overlay, kResponse, turboai::FromUtf8(response->text).c_str());
            SetStatus(response->message.empty() ? L"Request failed." : response->message);
        } else {
            SetDlgItemTextW(g_app.overlay, kResponse, turboai::FromUtf8(response->text).c_str());
            SetDlgItemTextW(g_app.overlay, kPrompt, L"");
            if (response->destination == turboai::ReplyDestination::Comment) {
                if (response->sourceApplied) {
                    SetStatus(L"Turbo: Reply written below the source. Backup: " + response->backupPath);
                } else {
                    SetStatus(L"Turbo: Reply received, but it could not be written. " + response->message);
                }
            } else {
                SetStatus(L"Turbo: Response ready.");
            }
        }
        Log(response->ok ? L"Turbo request completed." : L"Turbo request finished with an error.");
        delete response; return 0;
    }
    if (message == WM_DESTROY) {
        Log(L"Application closing.");
        g_app.cancelled.store(true);
        if (g_app.worker.joinable()) g_app.worker.join();
        if (g_app.codeFont) DeleteObject(g_app.codeFont);
        if (g_app.editBrush) DeleteObject(g_app.editBrush);
        if (g_app.overlayBrush) DeleteObject(g_app.overlayBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

}  // namespace

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    g_app.instance = instance;
    g_app.showOverlayMessage = RegisterWindowMessageW(L"TurboAI.ShowOverlay.v1");
    g_app.instanceMutex = CreateMutexW(nullptr, TRUE, L"Local\\TurboAI.SingleInstance.v1");
    if (g_app.instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND running = FindWindowW(L"TurboAIMain", nullptr);
        if (running) PostMessageW(running, g_app.showOverlayMessage, 0, 0);
        CloseHandle(g_app.instanceMutex);
        return 0;
    }
    g_app.iniPath = ModuleDirectory() + L"\\TurboAI.ini";
    g_app.logger.reset(new turboai::Logger(ModuleDirectory() + L"\\TurboAI.log"));
    Log(L"Application started.");
    g_app.config = turboai::ConfigStore(g_app.iniPath).Load();
    Log(g_app.config.apiKey.empty() ? L"Configuration loaded: API key is not set." : L"Configuration loaded: API key is set.");
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES}; InitCommonControlsEx(&controls);
    g_app.overlayBrush = CreateSolidBrush(kOverlayBackground);
    g_app.editBrush = CreateSolidBrush(kEditBackground);
    WNDCLASSW mainClass = {}; mainClass.hInstance = instance; mainClass.lpfnWndProc = MainProc; mainClass.lpszClassName = L"TurboAIMain"; RegisterClassW(&mainClass);
    WNDCLASSW overlayClass = {}; overlayClass.hInstance = instance; overlayClass.lpfnWndProc = OverlayProc; overlayClass.hCursor = LoadCursor(nullptr, IDC_ARROW); overlayClass.hbrBackground = g_app.overlayBrush; overlayClass.lpszClassName = L"TurboAIOverlay"; RegisterClassW(&overlayClass);
    WNDCLASSW settingsClass = overlayClass; settingsClass.lpfnWndProc = SettingsProc; settingsClass.lpszClassName = L"TurboAISettings"; RegisterClassW(&settingsClass);
    g_app.mainWindow = CreateWindowW(L"TurboAIMain", L"TurboAI", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    g_app.overlay = CreateWindowExW(WS_EX_TOPMOST | WS_EX_APPWINDOW | WS_EX_LAYERED, L"TurboAIOverlay", L"TurboAI", WS_POPUP | WS_BORDER,
        0, 0, 360, 150, nullptr, nullptr, instance, nullptr);
    SetLayeredWindowAttributes(g_app.overlay, 0, 232, LWA_ALPHA);
    const turboai::OverlayLayout compactLayout = turboai::CalculateOverlayLayout(false);
    HWND titleControl = CreateWindowW(L"STATIC", L"TurboAI", WS_CHILD | WS_VISIBLE, compactLayout.title.x, compactLayout.title.y,
        compactLayout.title.width, compactLayout.title.height, g_app.overlay, reinterpret_cast<HMENU>(kTitle), instance, nullptr);
    HWND sourceControl = CreateWindowW(L"STATIC", L"Choose a .CPP file", WS_CHILD | WS_VISIBLE | SS_LEFTNOWORDWRAP | SS_PATHELLIPSIS,
        compactLayout.sourcePath.x, compactLayout.sourcePath.y, compactLayout.sourcePath.width, compactLayout.sourcePath.height,
        g_app.overlay, reinterpret_cast<HMENU>(kSourceInfo), instance, nullptr);
    SetWindowSubclass(titleControl, HeaderStaticSubclassProc, kTitle, 0);
    SetWindowSubclass(sourceControl, HeaderStaticSubclassProc, kSourceInfo, 0);
    CreateHeaderToolbar(g_app.overlay, compactLayout.headerTools);
    HWND modeControl = CreateWindowW(WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
        compactLayout.mode.x, compactLayout.mode.y, compactLayout.mode.width, compactLayout.mode.height,
        g_app.overlay, reinterpret_cast<HMENU>(kMode), instance, nullptr);
    ComboBox_AddString(modeControl, L"Plan");
    ComboBox_AddString(modeControl, L"Fix");
    ComboBox_SetCurSel(modeControl, 0);
    HWND promptControl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
        ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL, compactLayout.prompt.x,
        compactLayout.prompt.y, compactLayout.prompt.width, compactLayout.prompt.height, g_app.overlay,
        reinterpret_cast<HMENU>(kPrompt), instance, nullptr);
    CreateWindowW(L"BUTTON", L">", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, compactLayout.send.x,
        compactLayout.send.y, compactLayout.send.width, compactLayout.send.height, g_app.overlay,
        reinterpret_cast<HMENU>(kSend), instance, nullptr);
    CreateWindowW(L"BUTTON", L"x", WS_CHILD | WS_VISIBLE | WS_TABSTOP, compactLayout.cancel.x,
        compactLayout.cancel.y, compactLayout.cancel.width, compactLayout.cancel.height, g_app.overlay,
        reinterpret_cast<HMENU>(kCancel), instance, nullptr);
    CreateWindowW(L"STATIC", L"Turbo response", WS_CHILD | WS_VISIBLE, compactLayout.responseCaption.x,
        compactLayout.responseCaption.y, compactLayout.responseCaption.width, compactLayout.responseCaption.height,
        g_app.overlay, reinterpret_cast<HMENU>(kResponseCaption), instance, nullptr);
    CreateWindowW(L"BUTTON", L"+", WS_CHILD | WS_VISIBLE | WS_TABSTOP, compactLayout.expand.x,
        compactLayout.expand.y, compactLayout.expand.width, compactLayout.expand.height, g_app.overlay,
        reinterpret_cast<HMENU>(kExpand), instance, nullptr);
    HWND responseControl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE |
        ES_AUTOVSCROLL | WS_VSCROLL | ES_READONLY, compactLayout.response.x,
        compactLayout.response.y, compactLayout.response.width, compactLayout.response.height, g_app.overlay,
        reinterpret_cast<HMENU>(kResponse), instance, nullptr);
    CreateWindowW(L"STATIC", L"Ready.", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_ENDELLIPSIS, compactLayout.status.x,
        compactLayout.status.y, compactLayout.status.width, compactLayout.status.height, g_app.overlay,
        reinterpret_cast<HMENU>(kStatus), instance, nullptr);
    g_app.codeFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (g_app.codeFont) {
        SendMessageW(promptControl, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.codeFont), TRUE);
        SendMessageW(responseControl, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.codeFont), TRUE);
    }
    const bool hotkeysRegistered = RegisterKeys();
    if (!hotkeysRegistered) {
        Log(L"Startup did not complete because global hotkeys were unavailable.");
        MessageBoxW(nullptr, L"TurboAI started, but another app is using one of its hotkeys.\nOpen Settings after changing the conflict.",
                    L"TurboAI", MB_OK | MB_ICONWARNING);
    } else {
        Log(L"Startup completed successfully. Waiting for a global hotkey.");
        MessageBoxW(nullptr, L"TurboAI started successfully.\n\nPress Ctrl+Alt+W to show or hide Turbo.\nPress Ctrl+Alt+S for Settings.",
                    L"TurboAI", MB_OK | MB_ICONINFORMATION);
    }
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE &&
            g_app.overlay && IsWindowVisible(g_app.overlay) &&
            (message.hwnd == g_app.overlay || IsChild(g_app.overlay, message.hwnd))) {
            HideOverlay();
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (g_app.instanceMutex) CloseHandle(g_app.instanceMutex);
    return 0;
}
