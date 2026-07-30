# Natural Turbo Chat Update Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Update TurboAI into a natural two-mode assistant that shows every Gemini reply, writes only requested output to a safe Turbo comment beneath the selected source, and reports actionable network/API errors.

**Architecture:** Keep the Win32 UI in `src/main.cpp`, move response-protocol and HTTP-status interpretation into testable AI modules, and move safe appended-comment behavior into `SourceDocument`. The UI consumes structured request results, updates the response/status controls on the main thread, and leaves original user code untouched.

**Tech Stack:** C++14, Win32, WinHTTP, static MSVC x86 runtime, CMake/CTest.

## Global Constraints

- Target Windows 7, Windows 10, and Windows 11 with `_WIN32_WINNT=0x0601`.
- Use native Win32 controls only; no Electron, Node.js, Chromium, embedded browser, service, or third-party runtime.
- Keep the x86 executable statically linked and portable.
- Default hotkeys are exactly `Ctrl+Alt+W` and `Ctrl+Alt+S`.
- Never log an API key or full source code.
- Preserve the original user program; write only a compiler-safe comment headed `Turbo`, never `AI`.
- Do not clear the request box until a successful Gemini response has been processed.

---

### Task 1: Add testable hotkey, Gemini-text, and HTTP-error behavior

**Files:**
- Modify: `src/config/AppConfig.h`
- Modify: `src/hotkey/Hotkey.cpp`
- Create: `src/ai/GeminiProtocol.h`
- Create: `src/ai/GeminiProtocol.cpp`
- Create: `tests/gemini_protocol_tests.cpp`
- Modify: `tests/hotkey_tests.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces `turboai::GeminiReply ParseGeminiReply(const std::string& responseBody)`.
- Produces `std::wstring DescribeGeminiHttpFailure(DWORD statusCode, const std::string& responseBody)`.
- Produces `turboai::ReplyDestination` with `Response` and `Comment` values.
- Existing consumers continue using `turboai::Hotkey::Parse`.

- [ ] **Step 1: Write failing protocol and hotkey tests**

```cpp
TEST(Hotkey, ParsesCtrlAltDefaults) {
    turboai::Hotkey key;
    ASSERT_TRUE(turboai::Hotkey::Parse(L"Ctrl+Alt+W", key));
    ASSERT_EQ(key.modifiers, static_cast<UINT>(MOD_CONTROL | MOD_ALT));
    ASSERT_EQ(key.virtualKey, static_cast<UINT>('W'));
}

TEST(GeminiProtocol, ReadsNormalCandidateAndCommentMarker) {
    const std::string body =
        "{\\"candidates\\":[{\\"content\\":{\\"parts\\":[{\\"text\\":"
        "\\"TURBO_DESTINATION: COMMENT\\\\ncout << 1;\\"}]}}]}";
    const turboai::GeminiReply reply = turboai::ParseGeminiReply(body);
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.destination, turboai::ReplyDestination::Comment);
    ASSERT_EQ(reply.text, std::string("cout << 1;"));
}
```

- [ ] **Step 2: Run the test target and verify the new tests fail**

Run: `cmake --build --preset win32-debug --target turboai_tests && out\\build\\win32-debug\\turboai_tests.exe`

Expected: compile failure because `GeminiProtocol.h` and the protocol interfaces do not exist.

- [ ] **Step 3: Implement the smallest protocol module**

Create a JSON-string reader that decodes Gemini's `candidates[0].content.parts[0].text` value, then remove one first-line `TURBO_DESTINATION: RESPONSE` or `TURBO_DESTINATION: COMMENT` marker. An absent or unrecognized marker returns a valid response-only reply. Map HTTP status codes 400, 401/403, 404, 429, and 5xx to the messages specified in the design; read a safe `error.message` when available.

Change `AppConfig` defaults to:

```cpp
std::wstring overlayHotkey = L"Ctrl+Alt+W";
std::wstring settingsHotkey = L"Ctrl+Alt+S";
```

- [ ] **Step 4: Extend tests for response fallback and status classification**

```cpp
TEST(GeminiProtocol, DefaultsUnknownMarkerToResponse) {
    const turboai::GeminiReply reply =
        turboai::InterpretTurboText("TURBO_DESTINATION: UNKNOWN\\nExplain this.");
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.destination, turboai::ReplyDestination::Response);
    ASSERT_EQ(reply.text, std::string("TURBO_DESTINATION: UNKNOWN\\nExplain this."));
}

TEST(GeminiProtocol, ExplainsQuotaFailure) {
    ASSERT_TRUE(turboai::DescribeGeminiHttpFailure(429, "").find(L"quota") != std::wstring::npos);
}
```

- [ ] **Step 5: Run all tests and commit**

Run: `cmake --build --preset win32-debug --target turboai_tests && ctest --test-dir out\\build\\win32-debug --output-on-failure`

Expected: all tests pass.

```powershell
git add src/config/AppConfig.h src/hotkey/Hotkey.cpp src/ai/GeminiProtocol.h src/ai/GeminiProtocol.cpp tests/gemini_protocol_tests.cpp tests/hotkey_tests.cpp CMakeLists.txt
git commit -m "feat: add natural Gemini response protocol"
```

### Task 2: Safely replace the latest Turbo comment without replacing user code

**Files:**
- Modify: `src/source/SourceDocument.h`
- Modify: `src/source/SourceDocument.cpp`
- Modify: `tests/source_document_tests.cpp`

**Interfaces:**
- Produces `std::string SourceDocument::PrepareTurboComment(const std::string& source, const std::string& reply)`.
- Produces `AppliedRevision SourceDocument::ApplyTurboComment(const std::wstring& sourcePath, const std::string& source, const std::string& reply)`.
- The existing backup and atomic-replace implementation remains the write mechanism.

- [ ] **Step 1: Write failing source preservation tests**

```cpp
TEST(SourceDocument, AppendsCompilerSafeTurboComment) {
    const std::string source = "#include<iostream.h>\\nvoid main() {}\\n";
    const std::string result = turboai::SourceDocument::PrepareTurboComment(source, "cout << 1;");
    ASSERT_TRUE(Contains(result, "void main() {}"));
    ASSERT_TRUE(Contains(result, "/* ===== Turbo =====\\ncout << 1;\\n===== Turbo ===== */"));
}

TEST(SourceDocument, ReplacesOnlyPreviousTurboComment) {
    const std::string source =
        "#include<iostream.h>\\nvoid main() {}\\n/* ===== Turbo =====\\nold\\n===== Turbo ===== */\\n";
    const std::string result = turboai::SourceDocument::PrepareTurboComment(source, "new");
    ASSERT_FALSE(Contains(result, "\\nold\\n"));
    ASSERT_TRUE(Contains(result, "\\nnew\\n"));
    ASSERT_TRUE(Contains(result, "void main() {}"));
}
```

- [ ] **Step 2: Run the test target and verify the tests fail**

Run: `cmake --build --preset win32-debug --target turboai_tests && out\\build\\win32-debug\\turboai_tests.exe`

Expected: compile failure because `PrepareTurboComment` does not exist.

- [ ] **Step 3: Implement comment preparation and atomic write**

Remove a trailing block delimited exactly by `/* ===== Turbo =====` and `===== Turbo ===== */`, preserve everything preceding it, normalize trailing newlines, escape every `*/` inside the saved reply as `* /`, and append the Turbo block. Validate the remaining original program before writing, copy a timestamped backup, then reuse `ReplaceFileW`.

- [ ] **Step 4: Add a delimiter-safety regression test and run all tests**

```cpp
TEST(SourceDocument, EscapesCommentTerminatorInsideTurboReply) {
    const std::string result = turboai::SourceDocument::PrepareTurboComment(
        "void main() {}\\n", "/* example */");
    ASSERT_TRUE(Contains(result, "/* example * /"));
}
```

Run: `ctest --test-dir out\\build\\win32-debug --output-on-failure`

Expected: all tests pass.

- [ ] **Step 5: Commit**

```powershell
git add src/source/SourceDocument.h src/source/SourceDocument.cpp tests/source_document_tests.cpp
git commit -m "feat: append safe Turbo source comments"
```

### Task 3: Replace fragile Gemini JSON handling and surface actionable failures

**Files:**
- Modify: `src/main.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `CallGemini` consumes `turboai::GeminiReply` and returns the visible reply text plus its destination.
- `AiResponse` includes `turboai::ReplyDestination destination` and the full reply text.
- `StartRequest` applies a comment only when `destination == ReplyDestination::Comment`.

- [ ] **Step 1: Write a failing protocol test for a normal non-JSON Turbo answer**

```cpp
TEST(GeminiProtocol, KeepsNormalExplanationWithoutMarker) {
    const turboai::GeminiReply reply =
        turboai::InterpretTurboText("This loop reads one number at a time.");
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.destination, turboai::ReplyDestination::Response);
    ASSERT_EQ(reply.text, std::string("This loop reads one number at a time."));
}
```

- [ ] **Step 2: Verify the test fails, then add it to the target**

Run: `cmake --build --preset win32-debug --target turboai_tests && out\\build\\win32-debug\\turboai_tests.exe`

Expected: the new behavior is absent before the protocol implementation is completed.

- [ ] **Step 3: Update the WinHTTP call path**

Remove `responseMimeType: application/json` and the old `status/source` response contract. Ask Gemini for normal text preceded by the destination marker, instructing it to choose COMMENT only for explicit file-changing user requests. Query `WINHTTP_QUERY_STATUS_CODE` after receiving headers. On failed Windows HTTP calls, include `SystemError(GetLastError())`; on a non-2xx HTTP response, call `DescribeGeminiHttpFailure`. Log HTTP status and destination only, never headers, API key, prompt, or source body.

- [ ] **Step 4: Apply only explicit comment results**

When a valid COMMENT reply arrives, call:

```cpp
turboai::SourceDocument::ApplyTurboComment(
    g_app.config.selectedSourcePath, source, response->text);
```

For RESPONSE replies, do not touch the source file. On a success, clear the request edit control; on error/cancel, retain it.

- [ ] **Step 5: Build and test**

Run: `cmake --build --preset win32-debug --target TurboAI turboai_tests && ctest --test-dir out\\build\\win32-debug --output-on-failure`

Expected: native app and all tests build successfully.

- [ ] **Step 6: Commit**

```powershell
git add src/main.cpp CMakeLists.txt tests/gemini_protocol_tests.cpp
git commit -m "fix: show normal Gemini replies and API errors"
```

### Task 4: Update the native panel for natural Turbo chat

**Files:**
- Modify: `src/main.cpp`
- Modify: `README.txt`

**Interfaces:**
- New panel controls are `File...`, `Turbo response`, and the two-item `Plan/Fix` selector.
- `ToggleOverlay()` shows the hidden panel or hides a visible panel without closing the process.
- `ChooseSourceFile(HWND owner, bool saveImmediately)` stores a selected path in `TurboAI.ini`.

- [ ] **Step 1: Add small, testable hotkey default coverage if not already covered**

```cpp
TEST(AppConfig, UsesReachableTurboDefaults) {
    const turboai::AppConfig config;
    ASSERT_EQ(config.overlayHotkey, std::wstring(L"Ctrl+Alt+W"));
    ASSERT_EQ(config.settingsHotkey, std::wstring(L"Ctrl+Alt+S"));
}
```

- [ ] **Step 2: Run tests and verify new coverage fails before the default change**

Run: `cmake --build --preset win32-debug --target turboai_tests && out\\build\\win32-debug\\turboai_tests.exe`

Expected: failure if defaults were not changed by Task 1.

- [ ] **Step 3: Lay out standard Win32 controls**

Resize the popup to leave a short request edit and a larger read-only response edit. Use controls labelled exactly `Turbo`, `File...`, `Settings`, `Plan`, `Fix`, `Send`, `Cancel`, `Turbo response`, and `Status`. Remove Analyze, Explain, Generate, Improve, Ask AI, and Copy. Populate the selector with Plan and Fix only.

- [ ] **Step 4: Implement source selection and overlay toggling**

The panel File button opens the existing `.cpp/.cxx/.cc/.h` file picker. A chosen file updates the configuration, saves it with `ConfigStore`, and refreshes the source label. Route `Ctrl+Alt+W` through `ToggleOverlay`; hiding does not call cancellation. Keep Cancel as the only cancellation action and make Esc hide the popup.

- [ ] **Step 5: Display results and preserve prompt on failures**

Set the response edit text to every valid reply. Status text describes saved Turbo comment plus backup path, response-only completion, cancellation, or an error. Clear the prompt only after valid completion. Confirm that response-only requests leave the selected source file byte-for-byte unchanged.

- [ ] **Step 6: Build, test, and commit**

Run: `cmake --build --preset win32-debug --target TurboAI turboai_tests && ctest --test-dir out\\build\\win32-debug --output-on-failure`

```powershell
git add src/main.cpp README.txt tests/config_tests.cpp
git commit -m "feat: add natural Plan and Fix panel"
```

### Task 5: Verify release packaging and publish current artifacts

**Files:**
- Modify: `README.txt`
- Generated: `dist/TurboAI-portable.zip`
- Generated: `dist/TurboAI-Setup.exe`

**Interfaces:**
- The portable ZIP contains only `TurboAI.exe` and `README.txt`.
- The setup EXE is rebuilt from the current x86 release executable.

- [ ] **Step 1: Update the README behavior and shortcut text**

Replace the old 4/5 hotkeys and obsolete automatic full-source replacement description with Ctrl+Alt defaults, Plan/Fix, Turbo comments, response-only behavior, and clear error-log location.

- [ ] **Step 2: Build release and package**

Run:

```powershell
cmake --build --preset win32-release --target TurboAI
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1
.\scripts\package.ps1 -VerifyOnly
```

Expected: release build succeeds, setup and ZIP are recreated, and portable verification passes.

- [ ] **Step 3: Validate the package contents**

Run:

```powershell
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead((Resolve-Path .\dist\TurboAI-portable.zip))
$zip.Entries | ForEach-Object { $_.FullName }
$zip.Dispose()
```

Expected: `README.txt` and `TurboAI.exe` only.

- [ ] **Step 4: Commit source/documentation changes and publish**

```powershell
git add README.txt
git commit -m "docs: describe natural Turbo workflow"
git push origin main
```

Expected: private GitHub `main` contains all source, tests, and documentation updates.

