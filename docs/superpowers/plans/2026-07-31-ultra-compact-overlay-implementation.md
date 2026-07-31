# Ultra-Compact Movable Overlay Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (- [ ]) syntax for tracking.

**Goal:** Make TurboAI's normal overlay much smaller, icon-driven, vertically scrollable, and draggable while preserving its existing expanded view and default placement reset.

**Architecture:** Keep ui/OverlayLayout as a pure geometry calculator and extend it with separate compact and unchanged expanded rectangles. main.cpp will replace the two top text buttons with a standard Common Controls toolbar, make the title/path hit-test transparent for caption dragging, and remove horizontal edit scrolling. No configuration field is added because drag position is deliberately temporary.

**Tech Stack:** C++14, Win32, Common Controls toolbar, CMake/CTest, PowerShell, static x86 MSVC.

## Global Constraints

- Windows 7, Windows 10, and Windows 11 support with _WIN32_WINNT=0x0601.
- Native C++/Win32 only; no browser, web runtime, new image asset, service, or end-user dependency.
- Compact overlay is 420 by 210 pixels with a 45-pixel response and 20-pixel status line.
- Expanded overlay remains 420 by 400 pixels with its existing 210-pixel response.
- Every show resets compact state and bottom-right placement. Drag location is never persisted.
- Request and response scroll vertically only; horizontal scrollbar and left/right scrolling are removed.
- Preserve Ctrl+Alt+W, Ctrl+Alt+S, Esc, Gemini, source append, logging, and source selection behaviour.
- updatedapp must be regenerated with TurboAI.exe, TurboAI-portable.zip, TurboAI-Setup.exe, and README.txt. Generated artifacts stay ignored by Git.

---

## File Structure

- Modify: src/ui/OverlayLayout.h — replace individual top text-button rectangles with one header toolbar rectangle.
- Modify: src/ui/OverlayLayout.cpp — return fixed ultra-compact rectangles and preserve expanded rectangles.
- Modify: tests/overlay_layout_tests.cpp — assert compact dimensions, no status gap, and unchanged expanded geometry.
- Modify: src/main.cpp — native toolbar icons, caption hit test, vertical-only edit styles, glyph buttons, and compact control placement.
- Modify: README.txt — describe icon controls, dragging, default reset, and vertical-only scrolling.

### Task 1: Update and test the compact layout calculator

**Files:**
- Modify: src/ui/OverlayLayout.h
- Modify: src/ui/OverlayLayout.cpp
- Modify: tests/overlay_layout_tests.cpp

**Interfaces:**
- Consumes: bool expanded.
- Produces: turboai::OverlayLayout CalculateOverlayLayout(bool expanded), with headerTools, response, prompt, mode, send, cancel, and status rectangles.

- [ ] **Step 1: Replace the compact geometry assertions**

~~~cpp
TEST(OverlayLayout, CompactPanelIsUltraCompactAndHasNoStatusGap) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(false);
    ASSERT_EQ(layout.width, 420);
    ASSERT_EQ(layout.height, 210);
    ASSERT_EQ(layout.response.height, 45);
    ASSERT_EQ(layout.status.height, 20);
    ASSERT_TRUE(layout.status.y + layout.status.height <= layout.height - 10);
    ASSERT_TRUE(layout.headerTools.x + layout.headerTools.width <= layout.width - 10);
}

TEST(OverlayLayout, ExpandedPanelKeepsExistingResponseHeight) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(true);
    ASSERT_EQ(layout.width, 420);
    ASSERT_EQ(layout.height, 400);
    ASSERT_EQ(layout.response.height, 210);
    ASSERT_EQ(layout.status.height, 40);
}
~~~

- [ ] **Step 2: Run tests to verify the current dimensions fail**

Run:

~~~powershell
cmake --build --preset win32-release --target turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
~~~

Expected: the layout assertions fail because compact mode is currently 260 pixels tall with a 70-pixel response and 40-pixel status.

- [ ] **Step 3: Implement exact compact and expanded rectangles**

Replace changeSource and settings with headerTools in OverlayLayout. For compact=false, use panel height 210, headerTools at the top-right, response height 45, short prompt, 24-pixel action row, and status ending at least 10 pixels above the bottom. For expanded=true, retain the existing 400-pixel panel, 210-pixel response, 35-pixel prompt, and 40-pixel status geometry.

- [ ] **Step 4: Run all unit tests**

Run:

~~~powershell
cmake --build --preset win32-release --target turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
~~~

Expected: all tests pass.

- [ ] **Step 5: Commit geometry**

~~~powershell
git add src/ui/OverlayLayout.h src/ui/OverlayLayout.cpp tests/overlay_layout_tests.cpp
git commit -m "feat: shrink compact overlay layout"
~~~

### Task 2: Add native icons, vertical-only scrolling, and drag behaviour

**Files:**
- Modify: src/main.cpp:27-60
- Modify: src/main.cpp:350-425
- Modify: src/main.cpp:550-610

**Interfaces:**
- Consumes: OverlayLayout.headerTools and current Win32/CommCtrl APIs.
- Produces: HeaderStaticSubclassProc, CreateHeaderToolbar, and caption hit testing in OverlayProc.

- [ ] **Step 1: Add command IDs and toolbar controls**

Add kHeaderToolbar and use one TOOLBARCLASSNAMEW child at layout.headerTools. Initialise it with TB_BUTTONSTRUCTSIZE, IDB_STD_SMALL_COLOR, and these commands:

~~~cpp
TBBUTTON buttons[] = {
    {STD_FILEOPEN, kChooseFile, TBSTATE_ENABLED, TBSTYLE_BUTTON, {}, 0, 0},
    {STD_PROPERTIES, kOpenSettings, TBSTATE_ENABLED, TBSTYLE_BUTTON, {}, 0, 0}
};
~~~

The toolbar uses TBSTYLE_FLAT, TBSTYLE_TOOLTIPS, CCS_NORESIZE, CCS_NOPARENTALIGN, and CCS_NODIVIDER. It replaces only the top Change and Settings text buttons; their WM_COMMAND handlers remain unchanged.

- [ ] **Step 2: Make the title/path region a normal drag handle**

~~~cpp
LRESULT CALLBACK HeaderStaticSubclassProc(HWND window, UINT message, WPARAM wParam,
                                          LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (message == WM_NCHITTEST) return HTTRANSPARENT;
    return DefSubclassProc(window, message, wParam, lParam);
}
~~~

Use SetWindowSubclass on title and source-path controls. In OverlayProc, convert WM_NCHITTEST screen coordinates to client coordinates and return HTCAPTION only when the point is inside the top header row and left of layout.headerTools.x. Return DefWindowProcW for toolbar buttons and every other region.

- [ ] **Step 3: Use compact glyph controls and vertical-only edits**

Set Expand/Collapse captions to + and -. Set Send to > and Cancel to x. Create prompt and response with:

~~~cpp
ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL
~~~

Keep ES_READONLY on response and WS_TABSTOP on prompt; remove ES_AUTOHSCROLL and WS_HSCROLL from both. Add SS_ENDELLIPSIS to the status static control so the short status line never creates blank vertical space.

- [ ] **Step 4: Build and verify**

Run:

~~~powershell
cmake --build --preset win32-release --target TurboAI turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
~~~

Manual checks:

~~~text
1. Ctrl+Alt+W opens compact at bottom-right.
2. Drag TurboAI/path area; it moves without activating an icon.
3. Hide and Ctrl+Alt+W again; it returns bottom-right compact.
4. Folder and Properties icons still choose file/open Settings.
5. + grows the response; - restores compact.
6. Text boxes have vertical scrolling but no horizontal bar.
7. Esc, Ctrl+Alt+S, Send, and Cancel retain their functions.
~~~

- [ ] **Step 5: Commit the native UI integration**

~~~powershell
git add src/main.cpp
git commit -m "feat: add ultra-compact movable overlay"
~~~

### Task 3: Document, package, and publish the release

**Files:**
- Modify: README.txt
- Verify: updatedapp/TurboAI.exe
- Verify: updatedapp/TurboAI-portable.zip
- Verify: updatedapp/TurboAI-Setup.exe

**Interfaces:**
- Consumes: scripts/package.ps1 -OutputDirectory updatedapp.
- Produces: refreshed updatedapp release artifacts.

- [ ] **Step 1: Update compact UI instructions**

Document the open-folder icon for file selection, properties icon for Settings, +/- response control, > Send, x Cancel, title/path dragging, compact reset at each open, and vertical-only scrolling with wrapped long visible lines.

- [ ] **Step 2: Build and package**

Run:

~~~powershell
cmake --build --preset win32-release --target TurboAI turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -OutputDirectory updatedapp
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -OutputDirectory updatedapp -VerifyOnly
~~~

Expected: tests and package verification pass.

- [ ] **Step 3: Inspect package content**

Run:

~~~powershell
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path .\updatedapp\TurboAI-portable.zip))
$zip.Entries | Select-Object FullName, Length
$zip.Dispose()
Get-FileHash .\updatedapp\TurboAI.exe, .\updatedapp\TurboAI-portable.zip, .\updatedapp\TurboAI-Setup.exe -Algorithm SHA256
~~~

Expected: ZIP contains only TurboAI.exe and README.txt; all three release hashes are nonempty.

- [ ] **Step 4: Commit source documentation and push**

~~~powershell
git add README.txt
git commit -m "docs: describe ultra-compact TurboAI controls"
git push origin main
~~~

Expected: README/source/test commits are pushed; updatedapp remains ignored and local.
