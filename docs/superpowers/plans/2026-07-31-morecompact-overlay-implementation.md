# Morecompact Overlay Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a smaller, darker TurboAI overlay that raises itself over normal Turbo C++ windows and package it separately in `morecompact`.

**Architecture:** Keep the overlay geometry in `OverlayLayout`, where unit tests can verify the compact and expanded rectangles. Keep native colour, transparency, and topmost activation behavior in `main.cpp`, because it owns the Win32 window. Reuse the existing package script with its output-directory parameter so `updatedapp` is not replaced.

**Tech Stack:** C++14, static x86 MSVC runtime, Win32 API, common controls, CTest, PowerShell/IExpress packaging.

## Global Constraints

- Support Windows 7, Windows 10, and Windows 11 with `_WIN32_WINNT=0x0601`.
- Use only native Win32/common-controls code; add no runtime dependency.
- Preserve `Ctrl+Alt+W` show/hide and `Ctrl+Alt+S` Settings hotkeys.
- Preserve `updatedapp`; create only the new `morecompact` output folder.
- Retain vertical-only wrapped request and response scrolling.
- Do not save overlay position; every show starts compact at the default bottom-right position.

---

### Task 1: Define and test the smaller geometry

**Files:**
- Modify: `tests/overlay_layout_tests.cpp`
- Modify: `src/ui/OverlayLayout.cpp`

**Interfaces:**
- Consumes: `turboai::OverlayLayout turboai::CalculateOverlayLayout(bool expanded)`.
- Produces: a 360 by 150 compact layout and a 360 by 340 expanded layout with a 210-pixel response rectangle.

- [ ] **Step 1: Write the failing layout test**

```cpp
TEST(OverlayLayout, CompactPanelPlacesStatusBeforeModeIn150Pixels) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(false);
    ASSERT_EQ(layout.width, 360);
    ASSERT_EQ(layout.height, 150);
    ASSERT_EQ(layout.response.height, 34);
    ASSERT_EQ(layout.status.y, layout.mode.y + 1);
    ASSERT_TRUE(layout.status.x < layout.mode.x);
    ASSERT_TRUE(layout.cancel.x + layout.cancel.width <= layout.width - 8);
}

TEST(OverlayLayout, ExpandedPanelRetainsFullResponseHeight) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(true);
    ASSERT_EQ(layout.width, 360);
    ASSERT_EQ(layout.height, 340);
    ASSERT_EQ(layout.response.height, 210);
}
```

- [ ] **Step 2: Run the test to verify it fails**

Run:

```powershell
cmake --build --preset win32-release --target turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
```

Expected: the previous 420-pixel layout assertions fail.

- [ ] **Step 3: Implement the layout values**

Use these compact rectangles in `CalculateOverlayLayout(false)`:

```cpp
layout.width = 360;
layout.height = 150;
layout.title = {8, 4, 48, 20};
layout.sourcePath = {60, 4, 230, 20};
layout.headerTools = {300, 2, 52, 24};
layout.responseCaption = {8, 28, 150, 18};
layout.expand = {326, 26, 26, 20};
layout.response = {8, 47, 344, 34};
layout.prompt = {8, 87, 344, 23};
layout.status = {8, 116, 104, 20};
layout.mode = {116, 115, 76, 100};
layout.send = {296, 115, 26, 24};
layout.cancel = {326, 115, 26, 24};
```

Use the same header values and a 360 by 340 expanded layout with
`response = {8, 47, 344, 210}`, `prompt = {8, 264, 344, 28}`, and the final
status/mode/button row at y=299.

- [ ] **Step 4: Run the focused layout suite**

Run:

```powershell
cmake --build --preset win32-release --target turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
```

Expected: all layout and existing project tests pass.

- [ ] **Step 5: Commit the geometry change**

```powershell
git add tests/overlay_layout_tests.cpp src/ui/OverlayLayout.cpp
git commit -m "feat: shrink morecompact overlay layout"
```

### Task 2: Apply subdued native styling and foreground activation

**Files:**
- Modify: `src/main.cpp`
- Modify: `README.txt`

**Interfaces:**
- Consumes: the `OverlayLayout` rectangles from Task 1 and the existing `ShowOverlay()` / `ApplyOverlayLayout(bool, bool)` functions.
- Produces: a layered charcoal overlay that receives foreground activation when shown and preserves all existing hotkeys and icon commands.

- [ ] **Step 1: Build before changing Win32 behavior**

Run:

```powershell
cmake --build --preset win32-release --target TurboAI turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
```

Expected: the pre-style executable and unit suite build successfully.

- [ ] **Step 2: Add native brushes and alpha support**

Add `HBRUSH overlayBrush` and `HBRUSH editBrush` to `Application`; create them with charcoal colors before registering the overlay class. Set `overlayClass.hbrBackground` to `overlayBrush`, add `WS_EX_LAYERED` to the overlay window, and call:

```cpp
SetLayeredWindowAttributes(g_app.overlay, 0, 232, LWA_ALPHA);
```

Handle `WM_CTLCOLORSTATIC`, `WM_CTLCOLOREDIT`, and `WM_CTLCOLORBTN` in
`OverlayProc` so static text is light gray and edit controls use the darker
edit brush. Delete both brushes in the main window's `WM_DESTROY` path.

- [ ] **Step 3: Make showing activate and raise the overlay**

In `ApplyOverlayLayout`, use `SWP_NOOWNERZORDER` and apply `SWP_NOACTIVATE`
only when `showWindow` is false. When `showWindow` is true, include
`SWP_SHOWWINDOW`, call `BringWindowToTop(g_app.overlay)`, and leave
`ShowOverlay` to call `SetForegroundWindow(g_app.overlay)` before focusing the
prompt. This retains the show/hide behavior while avoiding a background overlay.

- [ ] **Step 4: Update the user instructions**

State that the smaller panel uses a dark translucent native appearance and is
raised over normal Turbo C++ windows. Keep the caveat that exclusive DOS/full
screen hosts can block normal Windows overlays.

- [ ] **Step 5: Build and manually verify the visible behavior**

Run:

```powershell
cmake --build --preset win32-release --target TurboAI turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
```

Then run `out/build/win32-release/TurboAI.exe`, leave a normal Turbo C++ window
open, press `Ctrl+Alt+W`, and verify that TurboAI is visible above it, its
request field has focus, and another `Ctrl+Alt+W` hides it.

- [ ] **Step 6: Commit the native overlay behavior**

```powershell
git add src/main.cpp README.txt
git commit -m "feat: style and raise morecompact overlay"
```

### Task 3: Build and verify the separate release folder

**Files:**
- Create: `morecompact/TurboAI.exe`
- Create: `morecompact/TurboAI-portable.zip`
- Create: `morecompact/TurboAI-Setup.exe`
- Create: `morecompact/README.txt`
- Create: `morecompact/portable/TurboAI.exe`
- Create: `morecompact/portable/README.txt`
- Modify: `.gitignore` only if `morecompact` is not already ignored with release folders.

**Interfaces:**
- Consumes: `scripts/package.ps1` parameter `-OutputDirectory` and the release executable built in Task 2.
- Produces: a standalone distribution without `TurboAI.ini`, API keys, installer staging files, or temporary CAB files.

- [ ] **Step 1: Build the static x86 release executable**

Run:

```powershell
cmake --build --preset win32-release --target TurboAI turboai_tests
ctest --test-dir out/build/win32-release --output-on-failure
```

Expected: `TurboAI.exe` and all CTest tests pass.

- [ ] **Step 2: Create and verify `morecompact`**

Run:

```powershell
.\scripts\package.ps1 -OutputDirectory morecompact
.\scripts\package.ps1 -VerifyOnly -OutputDirectory morecompact
```

Expected: the root executable, portable ZIP, setup executable, portable folder,
and README exist; no `TurboAI.ini` or temporary CAB exists.

- [ ] **Step 3: Check source cleanliness and commit release support if needed**

Run:

```powershell
git diff --check
git status --short
```

If `.gitignore` changed, commit only that source change:

```powershell
git add .gitignore
git commit -m "build: ignore morecompact release output"
```

The generated release files remain ignored.
