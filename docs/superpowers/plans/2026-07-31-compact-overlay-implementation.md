# Compact Overlay Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (- [ ]) syntax for tracking.

**Goal:** Deliver a small, low-noise TurboAI overlay that always opens compact, has a temporary expandable response panel, preserves formatted-code scrolling, and is released in an updatedapp folder.

**Architecture:** Add a pure ui/OverlayLayout calculator so the compact and expanded Win32 control geometry is deterministic and unit-tested. main.cpp will create the existing native controls once, apply those rectangles, and reset temporary expansion whenever the overlay is shown. The packaging script will accept an output directory and create the requested runnable artifacts there.

**Tech Stack:** C++14, native Win32 controls, CMake/CTest, PowerShell, static 32-bit MSVC build.

## Global Constraints

- Support Windows 7, Windows 10, and Windows 11 with _WIN32_WINNT=0x0601.
- Use only native C++ and Win32: no Electron, Node.js, Chromium, browser runtime, service, or new runtime dependency.
- Keep Ctrl+Alt+W, Ctrl+Alt+S, Esc, source choosing, AI requests, cancellation, logging, and source append behaviour unchanged.
- Every overlay display begins in fixed compact mode. Expanded response state is temporary and is never stored in TurboAI.ini.
- Both multiline boxes must retain visible tabs, indentation, line breaks, operators, and long code lines through horizontal and vertical scrolling without word wrapping.
- Build a static x86 release. The final updatedapp folder must contain TurboAI.exe, TurboAI-portable.zip, TurboAI-Setup.exe, and README.txt.

---

## File Structure

- Create: src/ui/OverlayLayout.h — public rectangle data and CalculateOverlayLayout(bool).
- Create: src/ui/OverlayLayout.cpp — fixed compact/expanded geometry only; no HWND or application state.
- Create: tests/overlay_layout_tests.cpp — pure geometry regression tests.
- Modify: CMakeLists.txt — add the new UI calculator and test file to their targets.
- Modify: src/main.cpp — create/move controls, reset compact state, add Expand, scrolling styles, path ellipsis, and fixed-width font.
- Modify: scripts/package.ps1 — package to an explicit release output folder and validate it.
- Modify: README.txt — explain compact display, Expand, Change, and scrolling.

### Task 1: Add a tested compact/expanded layout model

**Files:**
- Create: src/ui/OverlayLayout.h
- Create: src/ui/OverlayLayout.cpp
- Create: tests/overlay_layout_tests.cpp
- Modify: CMakeLists.txt

**Interfaces:**
- Consumes: bool expanded.
- Produces: turboai::OverlayLayout CalculateOverlayLayout(bool expanded).

- [ ] **Step 1: Write the failing geometry tests**

~~~cpp
#include "TestHarness.h"
#include "ui/OverlayLayout.h"

TEST(OverlayLayout, CompactPanelIsSmallAndContainsEveryControl) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(false);
    ASSERT_EQ(layout.width, 420);
    ASSERT_EQ(layout.height, 260);
    ASSERT_TRUE(layout.response.height < layout.expandedResponseHeight);
    ASSERT_TRUE(layout.status.y + layout.status.height <= layout.height);
    ASSERT_TRUE(layout.sourcePath.x > layout.title.x + layout.title.width);
}

TEST(OverlayLayout, ExpandedPanelOnlyGrowsForTheResponseArea) {
    const turboai::OverlayLayout compact = turboai::CalculateOverlayLayout(false);
    const turboai::OverlayLayout expanded = turboai::CalculateOverlayLayout(true);
    ASSERT_EQ(expanded.width, compact.width);
    ASSERT_EQ(expanded.response.x, compact.response.x);
    ASSERT_EQ(expanded.response.width, compact.response.width);
    ASSERT_TRUE(expanded.response.height > compact.response.height);
    ASSERT_TRUE(expanded.height > compact.height);
}
~~~

- [ ] **Step 2: Run the test target to prove the test is initially missing**

Run:

~~~powershell
cmake --build --preset win32-release --target turboai_tests
~~~

Expected: compilation fails because ui/OverlayLayout.h and CalculateOverlayLayout do not exist.

- [ ] **Step 3: Implement the pure layout interface and geometry**

~~~cpp
// src/ui/OverlayLayout.h
namespace turboai {
struct OverlayRect { int x; int y; int width; int height; };
struct OverlayLayout {
    int width;
    int height;
    int expandedResponseHeight;
    OverlayRect title, sourcePath, changeSource, settings;
    OverlayRect responseCaption, expand, response;
    OverlayRect prompt, mode, send, cancel, status;
};
OverlayLayout CalculateOverlayLayout(bool expanded);
}
~~~

Implement compact 420-by-260 geometry: header with TurboAI/path/Change/Settings, 70-pixel response, 36-pixel request, mode plus Send/Cancel, and bottom status. For expanded=true retain 420-pixel width and increase the response and panel to roughly 400 pixels, moving only controls below the response. Add OverlayLayout.cpp to TurboAI and turboai_tests; add overlay_layout_tests.cpp to turboai_tests.

- [ ] **Step 4: Run the complete automated suite**

Run:

~~~powershell
cmake --build --preset win32-release --target turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
~~~

Expected: every existing test and both new layout tests pass.

- [ ] **Step 5: Commit the isolated layout unit**

~~~powershell
git add CMakeLists.txt src/ui/OverlayLayout.h src/ui/OverlayLayout.cpp tests/overlay_layout_tests.cpp
git commit -m "feat: add compact overlay layout model"
~~~

### Task 2: Integrate compact UI, scrolling, and temporary Expand

**Files:**
- Modify: src/main.cpp:22-40 — control IDs, bool responseExpanded, and owned HFONT.
- Modify: src/main.cpp:304-380 — handle Change/Expand commands and reset compact mode in ShowOverlay.
- Modify: src/main.cpp:424-530 — create controls and use the layout model.

**Interfaces:**
- Consumes: turboai::OverlayLayout CalculateOverlayLayout(bool expanded) and CalculateOverlayPosition.
- Produces: void ApplyOverlayLayout(bool expanded) and void SetOverlayResponseExpanded(bool expanded) in main.cpp.

- [ ] **Step 1: Add the acceptance checklist**

Use this exact manual verification list after implementation:

~~~text
1. Ctrl+Alt+W opens a 420x260 compact panel on the right edge.
2. The selected path appears beside TurboAI and Change opens the source picker.
3. Expand enlarges the response; Collapse returns to compact.
4. Hide then show resets compact even after Expand was used.
5. Request and response retain indentation and expose vertical/horizontal scrollbars.
6. Ctrl+Alt+S and Esc retain their existing behaviour.
~~~

- [ ] **Step 2: Create and position the compact controls**

Add IDs for title, response caption, and Expand. Create all child controls once, then call ApplyOverlayLayout to MoveWindow each one using CalculateOverlayLayout. Set the source-path static control to SS_PATHELLIPSIS | SS_LEFTNOWORDWRAP and rename File... to Change. ApplyOverlayLayout must update the Expand caption to Expand or Collapse and call SetWindowPos with HWND_TOPMOST, CalculateOverlayPosition, and the layout dimensions.

- [ ] **Step 3: Make code text scroll without compacting or wrapping**

Create both multiline edit controls with:

~~~cpp
ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL
~~~

Keep ES_READONLY on the response and WS_TABSTOP on the request. Create a Consolas fixed-width HFONT, send it with WM_SETFONT to both edit controls, and DeleteObject it in WM_DESTROY. Do not change the text passed to SetDlgItemTextW.

- [ ] **Step 4: Reset compact mode on every panel display**

~~~cpp
void SetOverlayResponseExpanded(bool expanded) {
    g_app.responseExpanded = expanded;
    ApplyOverlayLayout(expanded);
}

void ShowOverlay() {
    g_app.responseExpanded = false;
    ApplyOverlayLayout(false);
    // Existing source-label update, foreground, and prompt focus remain.
}
~~~

Handle kExpand in OverlayProc by toggling responseExpanded. Do not add this value to AppConfig or ConfigStore.

- [ ] **Step 5: Build and verify UI behaviour**

Run:

~~~powershell
cmake --build --preset win32-release --target TurboAI turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
~~~

Then run out\build\win32-release\TurboAI.exe and verify the six Step 1 items. Close it normally and inspect TurboAI.log for startup and hotkey registration.

Expected: build succeeds, all tests pass, and no existing hotkey or source-selection behaviour regresses.

- [ ] **Step 6: Commit the UI integration**

~~~powershell
git add src/main.cpp
git commit -m "feat: compact TurboAI overlay"
~~~

### Task 3: Package a complete updatedapp release folder

**Files:**
- Modify: scripts/package.ps1
- Modify: README.txt

**Interfaces:**
- Consumes: out\build\win32-release\TurboAI.exe and README.txt.
- Produces: scripts\package.ps1 -OutputDirectory updatedapp.

- [ ] **Step 1: Add explicit output-directory support**

Use a parameter block equivalent to:

~~~powershell
param(
    [switch]$VerifyOnly,
    [string]$OutputDirectory = 'dist'
)
$dist = Join-Path $root $OutputDirectory
~~~

Keep the normal dist default. For updatedapp, place the release TurboAI.exe and README.txt at its root, create TurboAI-portable.zip containing only TurboAI.exe and README.txt, and create TurboAI-Setup.exe. Extend VerifyOnly to require all four root artifacts and reject TurboAI.ini from the portable folder.

- [ ] **Step 2: Update release instructions**

Document Change instead of File..., default compact launch, temporary Expand/Collapse, and vertical/horizontal non-wrapping text scrolling. Keep the existing installation, hotkey, Gemini, log, and source-comment instructions.

- [ ] **Step 3: Build and verify the requested release artifacts**

Run:

~~~powershell
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -OutputDirectory updatedapp
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -OutputDirectory updatedapp -VerifyOnly
Get-FileHash .\updatedapp\TurboAI.exe, .\updatedapp\TurboAI-portable.zip, .\updatedapp\TurboAI-Setup.exe -Algorithm SHA256
~~~

Expected: updatedapp contains a runnable EXE, portable ZIP, setup EXE, README, and nonempty SHA-256 values.

- [ ] **Step 4: Commit package support and documentation**

~~~powershell
git add scripts/package.ps1 README.txt
git commit -m "build: package compact release in updatedapp"
~~~

### Task 4: Final validation and release handoff

**Files:**
- Verify: out/build/win32-release/TurboAI.exe
- Verify: updatedapp/TurboAI.exe
- Verify: updatedapp/TurboAI-portable.zip
- Verify: updatedapp/TurboAI-Setup.exe

**Interfaces:**
- Consumes: all previous task outputs.
- Produces: a tested native release folder ready to copy, unzip, or run.

- [ ] **Step 1: Rebuild and test before handoff**

Run:

~~~powershell
cmake --build --preset win32-release --target TurboAI turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
~~~

Expected: both targets build and all tests pass.

- [ ] **Step 2: Inspect portable ZIP contents**

Run:

~~~powershell
Expand-Archive -LiteralPath .\updatedapp\TurboAI-portable.zip -DestinationPath .\out\portable-check -Force
Get-ChildItem .\out\portable-check -File | Select-Object Name, Length
~~~

Expected: only TurboAI.exe and README.txt are inside the ZIP; no API key, log, or TurboAI.ini is released.

- [ ] **Step 3: Push only source, tests, documentation, and packaging logic**

Run:

~~~powershell
git status --short
git push origin main
~~~

Expected: generated EXEs, ZIPs, logs, and INI files remain untracked and are not committed; the implementation source is pushed to the private repository.

