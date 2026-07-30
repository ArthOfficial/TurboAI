# TurboAI Phase 1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a portable native Win32 application that uses Gemini to analyze or safely rewrite a manually selected Turbo C++ source file.

**Architecture:** A thin Win32 shell owns the message loop, global hotkeys, overlay, and settings windows. `ApplicationController` coordinates independent Configuration, SourceDocument, AI Client, and Logger modules; CPU/network work happens off the UI thread and returns through posted messages. Tests use a small in-tree test runner and fake HTTP transport, so neither a browser nor a network API key is needed to validate the core behavior.

**Tech Stack:** C++14; Win32 and common controls; WinHTTP; CMake 3.21+; Visual Studio 2019 Win32 toolset; CTest; Inno Setup for the optional installer.

## Global Constraints

- Build a native 32-bit executable for Windows 7 SP1, Windows 10, and Windows 11.
- Compile with Visual Studio 2019 C++14 and static `/MT` runtime; target `_WIN32_WINNT=0x0601`.
- Depend only on Windows system DLLs; do not add Electron, Node.js, Chromium, embedded browsers, background services, or third-party runtime DLLs.
- Keep source files focused, UI work on the UI thread, and network work asynchronous.
- Store user configuration in plain-text `TurboAI.ini` next to the executable; never commit API keys, logs, backups, or output packages.
- Use `Ctrl + Shift + 5` as the default overlay hotkey and `Ctrl + Shift + 4` as the default settings hotkey.
- Users manually select the current `.CPP` or `.H` file. Auto-applied revisions replace that same file only after a timestamped sibling backup succeeds.
- Every generated edit must update the first source line to `// Turbo: <past-tense status>` and must not add a TurboAI `cout` line.
- Gemini requests must demand classic Turbo C++ compatibility and reject C++11-and-newer syntax unless the user disables compatibility.

---

## File Structure

| Path | Responsibility |
| --- | --- |
| `CMakeLists.txt` | Win32 application/test targets, compiler flags, Windows system library linking, and package metadata. |
| `CMakePresets.json` | Repeatable Win32 Debug and Release configure/build/test paths. |
| `src/common/Text.h/.cpp` | UTF-8/UTF-16 conversion, trim, case-insensitive matching, and safe JSON string escaping. |
| `src/config/AppConfig.h` | Configuration data model and default values. |
| `src/config/ConfigStore.h/.cpp` | Load/save/validate portable INI configuration. |
| `src/logging/Logger.h/.cpp` | Thread-safe bounded log writer that omits source and secret data. |
| `src/source/SourceDocument.h/.cpp` | Source validation, `// Turbo:` status update, backups, and atomic replacement. |
| `src/hotkey/Hotkey.h/.cpp` | Hotkey parsing plus Win32 global registration lifecycle. |
| `src/ai/Json.h/.cpp` | Small JSON reader/writer for Gemini requests/responses. |
| `src/ai/HttpTransport.h` | Testable HTTP request/response/transport interface. |
| `src/ai/WinHttpTransport.h/.cpp` | Cancelable WinHTTP POST implementation. |
| `src/ai/GeminiClient.h/.cpp` | Gemini request construction, response extraction, worker lifecycle, and cancellation. |
| `src/app/ApplicationController.h/.cpp` | Coordinates source, AI, configuration, UI callbacks, and result states. |
| `src/ui/OverlayWindow.h/.cpp` | Compact right-side overlay UI and keyboard-only action handling. |
| `src/ui/SettingsWindow.h/.cpp` | Settings UI for key, source file, model, compatibility, auto-apply, and hotkeys. |
| `src/main.cpp` | Application startup, common-controls initialization, message loop, and clean shutdown. |
| `tests/TestHarness.h/.cpp` | Dependency-free test registration, assertions, and runner. |
| `tests/*_tests.cpp` | Focused unit and controller tests. |
| `installer/TurboAI.iss` | Optional Inno Setup installer definition using the release directory only. |
| `scripts/package.ps1` | Produces a portable ZIP and invokes Inno Setup when `ISCC.exe` is installed. |
| `README.md` | Build, portable use, configuration, backup recovery, and VM test instructions. |

## Task 1: Build system, test harness, and portable configuration

**Files:**
- Create: `CMakeLists.txt`, `CMakePresets.json`, `.gitignore`
- Create: `src/common/Text.h`, `src/common/Text.cpp`
- Create: `src/config/AppConfig.h`, `src/config/ConfigStore.h`, `src/config/ConfigStore.cpp`
- Create: `src/logging/Logger.h`, `src/logging/Logger.cpp`
- Create: `tests/TestHarness.h`, `tests/TestHarness.cpp`, `tests/test_main.cpp`, `tests/config_tests.cpp`

**Interfaces:**
- Produces `turboai::AppConfig`, `turboai::ConfigStore`, `turboai::Logger`, `turboai::ToUtf8`, and `turboai::FromUtf8`.
- Later tasks consume `ConfigStore::Load`, `ConfigStore::Save`, and `AppConfig::IsUsableForRequests`.

- [ ] **Step 1: Create a test-only harness and write the failing configuration test.**

```cpp
TEST(ConfigStore, SavesAndLoadsPortableSettings) {
    const std::wstring iniPath = TestTempPath(L"config.ini");
    turboai::AppConfig expected;
    expected.apiKey = L"test-key";
    expected.model = L"gemini-3.6-flash";
    expected.selectedSourcePath = L"E:\\TurboC++\\SAMPLE.CPP";
    expected.overlayHotkey = L"Ctrl+Shift+5";
    expected.settingsHotkey = L"Ctrl+Shift+4";
    expected.autoApply = true;

    ASSERT_TRUE(turboai::ConfigStore(iniPath).Save(expected));
    const turboai::AppConfig actual = turboai::ConfigStore(iniPath).Load();
    ASSERT_EQ(actual.apiKey, expected.apiKey);
    ASSERT_EQ(actual.selectedSourcePath, expected.selectedSourcePath);
    ASSERT_TRUE(actual.autoApply);
}
```

- [ ] **Step 2: Configure and run the focused test to verify it fails because `ConfigStore` does not exist.**

Run: `cmake --preset win32-debug; cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure -R ConfigStore`

Expected: compilation fails with a missing `src/config/ConfigStore.h` or undefined `turboai::ConfigStore` error.

- [ ] **Step 3: Implement the minimal configuration API and CMake target.**

```cpp
struct AppConfig {
    std::wstring apiKey;
    std::wstring model = L"gemini-3.6-flash";
    std::wstring selectedSourcePath;
    std::wstring overlayHotkey = L"Ctrl+Shift+5";
    std::wstring settingsHotkey = L"Ctrl+Shift+4";
    bool turboCompatibility = true;
    bool autoApply = true;

    bool IsUsableForRequests() const;
};

class ConfigStore {
public:
    explicit ConfigStore(std::wstring iniPath);
    AppConfig Load() const;
    bool Save(const AppConfig& config) const;
private:
    std::wstring iniPath_;
};
```

Use `GetPrivateProfileStringW` and `WritePrivateProfileStringW`; encode booleans as `1` or `0`. In `CMakeLists.txt`, set C++14, `/MT`, `_WIN32_WINNT=0x0601`, `UNICODE`, `WIN32_LEAN_AND_MEAN`, and add a `turboai_tests` CTest target before adding the application target.

- [ ] **Step 4: Implement UTF conversion and a bounded logger, then extend the test with default and unusable configuration cases.**

```cpp
TEST(AppConfig, RequiresKeyAndSourceForEditing) {
    turboai::AppConfig config;
    ASSERT_FALSE(config.IsUsableForRequests());
    config.apiKey = L"key";
    config.selectedSourcePath = L"E:\\TurboC++\\SAMPLE.CPP";
    ASSERT_TRUE(config.IsUsableForRequests());
}
```

The logger writes timestamp/severity/message only, retains the newest 512 KiB by rotating `TurboAI.log`, and exposes `void Write(LogLevel, const std::wstring&)`. Do not pass API keys or source text to it.

- [ ] **Step 5: Run all configuration tests and build the test target.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure`

Expected: all configuration tests pass with zero failures.

- [ ] **Step 6: Commit the foundation.**

```powershell
git add CMakeLists.txt CMakePresets.json .gitignore src/common src/config src/logging tests
git commit -m "feat: add portable configuration foundation"
```

## Task 2: Source validation, status comments, backups, and atomic replacement

**Files:**
- Create: `src/source/SourceDocument.h`, `src/source/SourceDocument.cpp`
- Create: `tests/source_document_tests.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes `turboai::Logger` and `turboai::AppConfig::selectedSourcePath`.
- Produces `turboai::SourceDocument::Load`, `Validate`, `PrepareEditedSource`, and `ApplyRevision`.

- [ ] **Step 1: Write failing tests for valid Turbo C++ source and status replacement.**

```cpp
TEST(SourceDocument, ReplacesExistingTurboStatusWithoutChangingProgramOutput) {
    const std::string source =
        "// Turbo: Fixed old problem\n"
        "#include<iostream.h>\nvoid main() { cout << \"OK\"; }\n";
    const std::string actual = turboai::SourceDocument::PrepareEditedSource(
        source, "Fixed missing semicolon");
    ASSERT_TRUE(StartsWith(actual, "// Turbo: Fixed missing semicolon\n"));
    ASSERT_TRUE(Contains(actual, "cout << \\\"OK\\\";"));
    ASSERT_FALSE(Contains(actual, "cout << \\\"Turbo:"));
}

TEST(SourceDocument, RejectsReplyWithUnbalancedBraces) {
    const auto result = turboai::SourceDocument::Validate(
        "#include<iostream.h>\nvoid main() { cout << 1; \n");
    ASSERT_FALSE(result.valid);
    ASSERT_EQ(result.message, std::string("Unbalanced braces."));
}
```

- [ ] **Step 2: Run the source tests and verify compilation fails because `SourceDocument` is missing.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure -R SourceDocument`

Expected: compilation fails with missing `src/source/SourceDocument.h`.

- [ ] **Step 3: Implement a lexical validator and deterministic status insertion.**

```cpp
struct SourceValidationResult {
    bool valid;
    std::string message;
};

struct AppliedRevision {
    bool applied;
    std::wstring backupPath;
    std::wstring error;
};

class SourceDocument {
public:
    static SourceValidationResult Validate(const std::string& source);
    static std::string PrepareEditedSource(const std::string& source,
                                           const std::string& status);
    static AppliedRevision ApplyRevision(const std::wstring& sourcePath,
                                         const std::string& source,
                                         const std::string& status);
};
```

Count braces while ignoring strings, character literals, line comments, and block comments. Require a `main` token followed by `(`. Preserve a UTF-8 BOM if present. Replace a first-line `// Turbo:` comment or insert it before the original first source line.

- [ ] **Step 4: Add failing apply tests that use a temporary `.CPP` file.**

```cpp
TEST(SourceDocument, AppliesRevisionToSameFileAndCreatesTimestampedBackup) {
    const std::wstring sourcePath = TestTempPath(L"ACCOUNT.CPP");
    WriteUtf8File(sourcePath, "#include<iostream.h>\nvoid main() {}\n");

    const auto applied = turboai::SourceDocument::ApplyRevision(
        sourcePath, "#include<iostream.h>\nvoid main() { cout << 1; }\n", "Added output");

    ASSERT_TRUE(applied.applied);
    ASSERT_TRUE(FileExists(applied.backupPath));
    ASSERT_TRUE(Contains(ReadUtf8File(sourcePath), "// Turbo: Added output"));
}
```

- [ ] **Step 5: Implement backup and atomic replacement, then re-run all tests.**

Create `ACCOUNT.CPP.turboai-YYYYMMDD-HHMMSS.bak` with `CopyFileW`. Write the revised source to a unique sibling temporary file, flush/close it, and call `ReplaceFileW(sourcePath, tempPath, nullptr, REPLACEFILE_WRITE_THROUGH, nullptr, nullptr)`. On failure, remove only the known temporary file and leave the original plus backup intact.

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure`

Expected: all source and configuration tests pass.

- [ ] **Step 6: Commit the safe source workflow.**

```powershell
git add src/source tests/source_document_tests.cpp CMakeLists.txt
git commit -m "feat: safely apply TurboAI source revisions"
```

## Task 3: Hotkey parsing and application shell

**Files:**
- Create: `src/hotkey/Hotkey.h`, `src/hotkey/Hotkey.cpp`
- Create: `src/app/ApplicationController.h`, `src/app/ApplicationController.cpp`, `src/main.cpp`
- Create: `tests/hotkey_tests.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes `AppConfig`, `ConfigStore`, `Logger`, and `SourceDocument`.
- Produces `Hotkey::Parse`, `HotkeyManager::RegisterAll`, `ApplicationController::Run`.

- [ ] **Step 1: Write failing parsing tests for both defaults and malformed hotkeys.**

```cpp
TEST(Hotkey, ParsesCtrlShiftFive) {
    turboai::Hotkey parsed;
    ASSERT_TRUE(turboai::Hotkey::Parse(L"Ctrl+Shift+5", parsed));
    ASSERT_EQ(parsed.modifiers, static_cast<UINT>(MOD_CONTROL | MOD_SHIFT));
    ASSERT_EQ(parsed.virtualKey, static_cast<UINT>('5'));
}

TEST(Hotkey, RejectsReservedOrIncompleteCombinations) {
    turboai::Hotkey parsed;
    ASSERT_FALSE(turboai::Hotkey::Parse(L"Ctrl+Shift", parsed));
    ASSERT_FALSE(turboai::Hotkey::Parse(L"Win+L", parsed));
}
```

- [ ] **Step 2: Run the focused tests and verify the expected missing-symbol failure.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure -R Hotkey`

Expected: compilation fails because `Hotkey::Parse` is undefined.

- [ ] **Step 3: Implement parsing and native registration.**

```cpp
struct Hotkey {
    UINT modifiers = 0;
    UINT virtualKey = 0;
    static bool Parse(const std::wstring& text, Hotkey& result);
};

class HotkeyManager {
public:
    bool RegisterAll(HWND window, const AppConfig& config, std::wstring& error);
    void UnregisterAll(HWND window);
    bool IsOverlayHotkey(WPARAM id) const;
    bool IsSettingsHotkey(WPARAM id) const;
};
```

Use IDs `1001` and `1002`; call `RegisterHotKey` only after both strings parse and undo the first registration if the second one fails. `ApplicationController` loads config, initializes common controls, owns `WM_HOTKEY`, and exits cleanly on `WM_DESTROY`.

- [ ] **Step 4: Add a minimal `wWinMain` executable target and compile it.**

```cmake
add_executable(TurboAI WIN32
  src/main.cpp src/app/ApplicationController.cpp src/hotkey/Hotkey.cpp
  src/common/Text.cpp src/config/ConfigStore.cpp src/logging/Logger.cpp
  src/source/SourceDocument.cpp)
target_link_libraries(TurboAI PRIVATE comctl32 user32 shell32)
```

Run: `cmake --build --preset win32-debug --target TurboAI`

Expected: `out/build/win32-debug/TurboAI.exe` is created without additional runtime DLLs.

- [ ] **Step 5: Run all tests and manually check registration failure handling.**

Run: `ctest --test-dir out/build/win32-debug --output-on-failure; out/build/win32-debug/TurboAI.exe`

Expected: tests pass; if either hotkey is already used, the app shows a clear message and exits without leaving a registered hotkey.

- [ ] **Step 6: Commit the shell.**

```powershell
git add src/hotkey src/app src/main.cpp tests/hotkey_tests.cpp CMakeLists.txt
git commit -m "feat: add TurboAI hotkey application shell"
```

## Task 4: JSON protocol and Gemini client with fake transport tests

**Files:**
- Create: `src/ai/Json.h`, `src/ai/Json.cpp`, `src/ai/HttpTransport.h`
- Create: `src/ai/GeminiClient.h`, `src/ai/GeminiClient.cpp`
- Create: `tests/gemini_client_tests.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes `AppConfig` and `Logger`.
- Produces `GeminiClient::BuildRequestJson`, `GeminiClient::ParseEditResponse`, and a testable `IHttpTransport` boundary.

- [ ] **Step 1: Write a failing request test that asserts compatibility constraints and escaped source.**

```cpp
TEST(GeminiClient, BuildsTurboCompatibleStructuredEditRequest) {
    turboai::AppConfig config;
    config.apiKey = L"key";
    config.model = L"gemini-3.6-flash";
    config.turboCompatibility = true;
    const std::string request = turboai::GeminiClient::BuildRequestJson(
        config, turboai::AiAction::Fix,
        "#include<iostream.h>\nvoid main() { cout << \\\"x\\\"; }\n", "Fix compilation");

    ASSERT_TRUE(Contains(request, "Turbo C++"));
    ASSERT_TRUE(Contains(request, "C++11"));
    ASSERT_TRUE(Contains(request, "responseMimeType"));
    ASSERT_TRUE(Contains(request, "\\\\\"x\\\\\""));
}
```

- [ ] **Step 2: Run and observe the missing Gemini client failure.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure -R GeminiClient`

Expected: compilation fails because `GeminiClient` does not exist.

- [ ] **Step 3: Define the exact protocol and JSON boundaries.**

```cpp
enum class AiAction { Analyze, Explain, Fix, Generate, Improve, Ask };

struct HttpRequest { std::wstring url; std::wstring apiKey; std::string body; };
struct HttpResponse { DWORD statusCode = 0; std::string body; std::wstring error; };

class IHttpTransport {
public:
    virtual ~IHttpTransport() {}
    virtual HttpResponse Post(const HttpRequest& request,
                              const std::atomic<bool>& cancelled) = 0;
    virtual void Cancel() = 0;
};

struct AiEditResult { bool ok; std::string status; std::string source; std::wstring error; };
```

Build a `generateContent` request with `systemInstruction`, `contents`, and `generationConfig.responseMimeType = "application/json"`. The response schema has exactly `status` and `source` string fields. Use the editable `model` value and send the key in the `x-goog-api-key` header, never in the URL or log.

- [ ] **Step 4: Write a failing response extraction test and implement the minimal JSON parser.**

```cpp
TEST(GeminiClient, ExtractsStatusAndFullSourceFromCandidateText) {
    const std::string body =
        "{\\\"candidates\\\":[{\\\"content\\\":{\\\"parts\\\":[{\\\"text\\\":"
        "{\\\\\\\"status\\\\\\\":\\\\\\\"Fixed output\\\\\\\",\\\\\\\"source\\\\\\\":\\\\\\\"void main() {}\\\\\\\"}" 
        "}]}}]}";
    const auto result = turboai::GeminiClient::ParseEditResponse(body);
    ASSERT_TRUE(result.ok);
    ASSERT_EQ(result.status, std::string("Fixed output"));
    ASSERT_EQ(result.source, std::string("void main() {}"));
}
```

Implement a recursive JSON value parser that supports object, array, string, number, boolean, and null. Reject duplicate or absent required fields, invalid escapes, empty status/source, and responses without a candidate text part.

- [ ] **Step 5: Run all unit tests and commit the testable Gemini protocol.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure`

Expected: all tests pass without any Internet connection.

```powershell
git add src/ai/Json.* src/ai/HttpTransport.h src/ai/GeminiClient.* tests/gemini_client_tests.cpp CMakeLists.txt
git commit -m "feat: add Gemini request and response protocol"
```

## Task 5: Cancelable WinHTTP transport and asynchronous controller behavior

**Files:**
- Create: `src/ai/WinHttpTransport.h`, `src/ai/WinHttpTransport.cpp`
- Modify: `src/ai/GeminiClient.h`, `src/ai/GeminiClient.cpp`
- Modify: `src/app/ApplicationController.h`, `src/app/ApplicationController.cpp`
- Create: `tests/application_controller_tests.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes `IHttpTransport`, `SourceDocument`, and `Logger`.
- Produces `GeminiClient::Start`, `GeminiClient::Cancel`, and controller callbacks for complete/cancelled/error requests.

- [ ] **Step 1: Write a failing controller test using a blocking fake transport.**

```cpp
TEST(ApplicationController, CancelLeavesSelectedSourceUnchanged) {
    BlockingFakeTransport transport;
    turboai::ApplicationController controller(&transport, TestConfig(), NullUiCallbacks());
    WriteUtf8File(TestConfig().selectedSourcePath, "void main() {}\n");
    controller.StartEdit(turboai::AiAction::Fix, L"Fix it");
    transport.WaitUntilPostBegins();
    controller.CancelActiveRequest();
    transport.Release();
    controller.WaitForIdleForTest();
    ASSERT_EQ(ReadUtf8File(TestConfig().selectedSourcePath), std::string("void main() {}\n"));
}
```

- [ ] **Step 2: Run the test and verify the missing asynchronous methods fail.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure -R ApplicationController`

Expected: compilation fails because `StartEdit` and `CancelActiveRequest` are undefined.

- [ ] **Step 3: Implement worker lifecycle before implementing WinHTTP.**

```cpp
class GeminiClient {
public:
    using Completion = std::function<void(const AiEditResult&)>;
    void Start(const AppConfig& config, AiAction action, const std::string& source,
               const std::string& prompt, Completion completion);
    void Cancel();
    bool IsBusy() const;
private:
    std::atomic<bool> cancelled_{false};
    std::thread worker_;
    std::unique_ptr<IHttpTransport> transport_;
};
```

Require `Start` to join a completed worker before launching a new one, reject a second active request, and call completion once. The controller applies an edit only when `result.ok` is true and the request generation is still current; it posts UI notifications rather than touching controls from the worker.

- [ ] **Step 4: Implement `WinHttpTransport` and cancellation.**

Use `WinHttpOpen`, `WinHttpConnect`, `WinHttpOpenRequest`, `WinHttpSendRequest`, `WinHttpReceiveResponse`, and `WinHttpReadData` on the worker. Set secure protocol options compatible with TLS 1.2 on fully updated Windows 7. Store the current request handle behind a mutex; `Cancel` sets the atomic flag and closes that handle. Map non-2xx responses to a body-sanitized error that excludes the key and source.

- [ ] **Step 5: Link WinHTTP and run controller tests.**

```cmake
target_link_libraries(TurboAI PRIVATE winhttp comctl32 user32 shell32)
target_link_libraries(turboai_tests PRIVATE winhttp)
```

Run: `cmake --build --preset win32-debug; ctest --test-dir out/build/win32-debug --output-on-failure`

Expected: fake-transport completion, error, and cancellation tests pass; no live key is required.

- [ ] **Step 6: Commit asynchronous AI behavior.**

```powershell
git add src/ai/WinHttpTransport.* src/ai/GeminiClient.* src/app tests/application_controller_tests.cpp CMakeLists.txt
git commit -m "feat: add cancelable asynchronous Gemini requests"
```

## Task 6: Right-side overlay and keyboard-first actions

**Files:**
- Create: `src/ui/OverlayWindow.h`, `src/ui/OverlayWindow.cpp`
- Modify: `src/app/ApplicationController.h`, `src/app/ApplicationController.cpp`, `src/main.cpp`
- Create: `tests/overlay_model_tests.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes `ApplicationController` actions and callback notifications.
- Produces `OverlayWindow::Show`, `Hide`, `Toggle`, `SetBusy`, and `ShowMessage`.

- [ ] **Step 1: Write a failing test for action labels and mutation behavior.**

```cpp
TEST(OverlayModel, OnlyEditActionsRequestSourceReplacement) {
    ASSERT_FALSE(turboai::ActionChangesSource(turboai::AiAction::Analyze));
    ASSERT_FALSE(turboai::ActionChangesSource(turboai::AiAction::Ask));
    ASSERT_TRUE(turboai::ActionChangesSource(turboai::AiAction::Fix));
    ASSERT_TRUE(turboai::ActionChangesSource(turboai::AiAction::Improve));
}
```

- [ ] **Step 2: Run the focused test and observe the missing overlay model failure.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure -R OverlayModel`

Expected: compilation fails because `ActionChangesSource` is absent.

- [ ] **Step 3: Implement the compact native overlay.**

Create a borderless `WS_POPUP` topmost tool window approximately 360 pixels wide and 300 pixels high, position it against the working-area right edge with `MonitorFromWindow` and `GetMonitorInfoW`, and avoid newer DPI-only APIs. It contains a read-only selected-file label, action combobox, multiline prompt edit control, result/status text, Send button, and Cancel button. Use standard common controls only.

Keyboard handling is exact: `Esc` calls `CancelActiveRequest` when busy and hides the window; Up/Down move the action list; Tab cycles controls; Enter sends unless focus is in the multiline prompt with Ctrl held. The overlay returns focus to the previous foreground window when hidden.

- [ ] **Step 4: Implement main-window message integration and verify manually.**

Route `WM_HOTKEY` ID `1001` to `OverlayWindow::Toggle`; ID `1002` opens settings in Task 7. Route worker completions through a private `WM_APP + 10` message carrying an owned result object, free it after display, and never perform file writes in a window procedure.

Run: `cmake --build --preset win32-debug --target TurboAI; ctest --test-dir out/build/win32-debug --output-on-failure; out/build/win32-debug/TurboAI.exe`

Expected: `Ctrl+Shift+5` toggles a responsive right-side panel; `Esc` hides it instantly and CPU remains idle when no request is active.

- [ ] **Step 5: Commit the overlay.**

```powershell
git add src/ui/OverlayWindow.* src/app src/main.cpp tests/overlay_model_tests.cpp CMakeLists.txt
git commit -m "feat: add keyboard-first right-side overlay"
```

## Task 7: Settings UI and automatic selected-file workflow

**Files:**
- Create: `src/ui/SettingsWindow.h`, `src/ui/SettingsWindow.cpp`
- Modify: `src/ui/OverlayWindow.cpp`, `src/app/ApplicationController.*`, `src/main.cpp`
- Create: `tests/settings_validation_tests.cpp`
- Modify: `README.md`, `CMakeLists.txt`

**Interfaces:**
- Consumes/updates `AppConfig` through `ApplicationController::SaveSettings`.
- Produces `SettingsWindow::Show` and settings validation helpers.

- [ ] **Step 1: Write failing tests for source selection and changed hotkeys.**

```cpp
TEST(SettingsValidation, RequiresExistingCppOrHeaderFile) {
    ASSERT_FALSE(turboai::IsSupportedSourcePath(L"E:\\TurboC++\\README.TXT"));
    ASSERT_TRUE(turboai::IsSupportedSourcePath(L"E:\\TurboC++\\ACCOUNT.CPP"));
    ASSERT_TRUE(turboai::IsSupportedSourcePath(L"E:\\TurboC++\\ACCOUNT.H"));
}

TEST(SettingsValidation, RejectsDuplicateHotkeys) {
    turboai::AppConfig config = TestConfig();
    config.settingsHotkey = config.overlayHotkey;
    ASSERT_FALSE(turboai::ValidateSettings(config).valid);
}
```

- [ ] **Step 2: Run the tests and confirm validation helpers are absent.**

Run: `cmake --build --preset win32-debug --target turboai_tests; ctest --test-dir out/build/win32-debug --output-on-failure -R SettingsValidation`

Expected: compilation fails because settings validation symbols are missing.

- [ ] **Step 3: Implement settings validation and the native form.**

The form provides API key, model, selected source path, Browse button (`GetOpenFileNameW` with `*.cpp;*.cxx;*.cc;*.h` filter), Turbo compatibility checkbox, auto-apply checkbox, and both hotkeys. Save validates that the selected source exists, both hotkeys parse, hotkeys differ, and the configuration directory is writable. Save writes `TurboAI.ini`, unregisters the old hotkeys, registers the new ones, and re-registers the old pair if the new pair is unavailable.

- [ ] **Step 4: Wire the selected source label, automatic edits, and status display.**

`ApplicationController::StartEdit` reads the configured selected source each time. For Fix, Generate, and Improve it calls `SourceDocument::ApplyRevision` only when `autoApply` is true; it displays the backup path and the `// Turbo: ...` status. Analyze, Explain, and Ask send the same file source but render text only. A missing file causes a UI message and does not start a request.

- [ ] **Step 5: Run tests, then perform a local manual file-replacement check without Gemini.**

Run: `cmake --build --preset win32-debug; ctest --test-dir out/build/win32-debug --output-on-failure`

Manual check: choose a temporary `.CPP` file, save settings, restart `TurboAI.exe`, verify selection persists beside the EXE, and use the controller fake transport test to verify same-file replacement and a backup.

- [ ] **Step 6: Commit settings and documentation.**

```powershell
git add src/ui/SettingsWindow.* src/ui/OverlayWindow.cpp src/app src/main.cpp tests/settings_validation_tests.cpp README.md CMakeLists.txt
git commit -m "feat: add portable settings and file selection"
```

## Task 8: Release packaging and clean-VM verification

**Files:**
- Create: `installer/TurboAI.iss`, `scripts/package.ps1`
- Modify: `CMakeLists.txt`, `.gitignore`, `README.md`

**Interfaces:**
- Consumes a completed Release `TurboAI.exe`.
- Produces `dist/TurboAI-portable.zip` and `dist/TurboAI-Setup.exe`.

- [ ] **Step 1: Write a failing packaging verification script that expects a static executable and portable contents.**

```powershell
$portable = Join-Path $PSScriptRoot '..\dist\portable\TurboAI.exe'
if (-not (Test-Path -LiteralPath $portable)) { throw 'Portable TurboAI.exe is missing.' }
$ini = Join-Path (Split-Path $portable) 'TurboAI.ini'
if (Test-Path -LiteralPath $ini) { throw 'User-specific TurboAI.ini must not be packaged.' }
```

- [ ] **Step 2: Run it before packaging and verify it fails because the portable directory is absent.**

Run: `powershell -ExecutionPolicy Bypass -File scripts/package.ps1 -VerifyOnly`

Expected: failure stating `Portable TurboAI.exe is missing.`

- [ ] **Step 3: Implement ZIP and installer packaging.**

`package.ps1` clears only `dist/` inside the workspace, creates `dist/portable`, copies Release `TurboAI.exe` and `README.txt`, then uses `Compress-Archive` to create `TurboAI-portable.zip`. If `ISCC.exe` is found at the configured `-InnoSetupCompiler` path, call it with `installer/TurboAI.iss` to make `TurboAI-Setup.exe`; otherwise exit with a message that ZIP packaging succeeded and provide the exact `ISCC.exe` command needed.

`TurboAI.iss` installs only `TurboAI.exe` and `README.txt`, creates an optional Start Menu shortcut, writes an uninstaller, and does not fetch or install runtimes.

- [ ] **Step 4: Build release, package, and inspect imports.**

Run: `cmake --preset win32-release; cmake --build --preset win32-release; powershell -ExecutionPolicy Bypass -File scripts/package.ps1; dumpbin /dependents out/build/win32-release/TurboAI.exe`

Expected: portable ZIP exists; the executable uses Windows DLLs such as `KERNEL32.dll`, `USER32.dll`, `COMCTL32.dll`, and `WINHTTP.dll` with no Microsoft C++ runtime DLL dependency.

- [ ] **Step 5: Execute the clean-VM checklist.**

1. Extract `TurboAI-portable.zip` into `E:\TurboC++` without running an installer.
2. Start `TurboAI.exe` on Windows 7 SP1, Windows 10, and Windows 11.
3. Confirm both default hotkeys, `Esc`, Settings, saved portable `TurboAI.ini`, source selection, and source backup behavior.
4. Enter a Gemini API key, perform Analyze, then Fix on a copy of a Turbo C++ sample.
5. Reopen/reload the sample in Turbo C++, compile it, and restore the backup if the requested change is unsuitable.
6. Run `TurboAI-Setup.exe` on one VM, verify it requires no runtime installation, then uninstall it.

- [ ] **Step 6: Commit packaging and push the release-ready source.**

```powershell
git add installer scripts CMakeLists.txt .gitignore README.md
git commit -m "build: add portable and installer packaging"
git push origin main
```

## Plan Self-Review

| Design requirement | Implementing task |
| --- | --- |
| Native 32-bit Win7–11 app with static runtime | Tasks 1, 3, and 8 |
| Portable INI, editable key/hotkeys/model | Tasks 1 and 7 |
| Manual Turbo C++ file selection | Task 7 |
| Automatic same-file revisions with backups/status comments | Task 2 and Task 7 |
| Global hotkeys, Esc, right-side keyboard-first overlay | Tasks 3 and 6 |
| Gemini compatibility instruction, async request, cancellation | Tasks 4 and 5 |
| No secrets/source in logs | Task 1 and Task 5 |
| ZIP plus optional installer and VM validation | Task 8 |

The plan contains defined interfaces before their consumers, one failing test before each production behavior, full test commands, commit points, and no external runtime dependency.
