# TurboAI Phase 1 Design

## Purpose

TurboAI is a small native Windows companion for Turbo C++ and simple code editors. It calls the Gemini API to analyze or revise a selected source file while preserving Turbo C++ compatibility. It is designed for personal, portable use from `E:\TurboC++`, without installing a runtime, browser, Node.js, or a background service.

This document defines the first usable release. Later releases may add editor-specific automation, diffs, history, plugins, and offline models, but they are intentionally outside this phase.

## Decisions

| Topic | Decision |
| --- | --- |
| Supported operating systems | Windows 7 SP1, Windows 10, and Windows 11; 32-bit and 64-bit editions. |
| Application type | Native Win32 desktop application, compiled as a 32-bit executable. |
| Delivery | Both a portable ZIP and an optional installer; both contain the same self-contained executable. |
| User runtime | Static C++ runtime; only Windows system DLLs are used. No Electron, Node.js, Chromium, embedded browser, or service. |
| Build target | Visual Studio 2019 C++ toolset, C++14, static `/MT` runtime, and Win32 APIs available on Windows 7. |
| Configuration | Plain-text `TurboAI.ini` next to `TurboAI.exe`, by user request, so the folder moves between computers. |
| API key | Editable from Settings and stored in `TurboAI.ini`. The UI warns that the portable key is readable by anyone with access to the folder. |
| Source selection | The user manually chooses the active `.CPP`/`.H` file or project folder. TurboAI does not modify Turbo C++'s executable or attempt to read its unsaved internal buffer. |
| Applying edits | AI revisions automatically replace the selected source file. TurboAI creates a timestamped backup before every write. |
| Status | TurboAI inserts or updates a first-line source comment such as `// Turbo: Fixed missing semicolon and corrected output.` It never adds a `cout` status message solely for TurboAI. |

## User experience

TurboAI starts as a normal, single foreground application that owns its global hotkeys but displays no main window. It has no tray process and performs no network work until the user asks.

- `Ctrl + Shift + 5` shows or hides a compact, keyboard-first panel aligned to the right side of the active monitor.
- `Esc` immediately hides the panel and cancels a request if one is active.
- `Ctrl + Shift + 4` opens Settings.
- Settings contains the Gemini API key, model name, source-file/project selection, `auto_apply` preference, and editable hotkeys.
- The panel provides Analyze, Explain, Fix, Generate, Improve, and Ask AI. Arrow keys and Enter select actions; Tab moves through editable controls.
- In this phase, Fix, Generate, and Improve can rewrite the selected source file. Analyze, Explain, and Ask AI present text but do not alter the source.

The user selects the current Turbo C++ file explicitly in Settings or through a file picker in the panel. This is deliberate: Turbo C++ has no trustworthy cross-process API for retrieving its active, possibly unsaved source buffer. The selected path is remembered in the portable configuration.

## Source update flow

1. The user chooses a source file and requests an action.
2. TurboAI reads the UTF-8/ANSI source from disk and rejects empty, missing, or oversized files with a clear message.
3. The AI Client sends the complete source and action to Gemini on a worker thread.
4. Gemini returns a full replacement source and a short past-tense status. For example: `Fixed missing semicolon and corrected output statement.`
5. TurboAI checks that the returned source has balanced braces and contains a plausible `main` function. This is a guardrail, not a compiler replacement.
6. TurboAI updates the first status comment to `// Turbo: <status>`, writes a timestamped sibling backup, then atomically replaces the selected source file.
7. The panel reports the file, backup path, and status. The user reopens or reloads the file in Turbo C++ before compiling.

The app must not append executable code after the final closing brace: that would make most C++ programs invalid. It receives and applies a complete revised source file instead, which lets the model change declarations, functions, and the `main` body safely.

## Architecture

Each module has a small interface and is independent of unrelated implementation details.

| Module | Responsibility | Depends on |
| --- | --- | --- |
| Overlay UI | Win32 panel, settings window, keyboard focus, request/result display. | Hotkey Manager, Configuration, application service interfaces. |
| Hotkey Manager | Registers, unregisters, and validates global hotkeys. | Win32 only. |
| AI Client | Builds Gemini requests, uses WinHTTP asynchronously, parses replies, cancels active requests. | Configuration, Logger, lightweight JSON code. |
| Editor Integration | Selects files, reads source, validates replies, creates backups, atomically applies replacements. | Logger, filesystem/Win32 only. |
| Configuration | Loads, validates, and saves portable INI settings beside the EXE. | Win32 profile APIs or a small INI reader. |
| Logger | Appends bounded diagnostic messages to `TurboAI.log` beside the EXE; API keys and source content are never logged. | Win32 only. |

The UI never makes HTTP calls or writes source files directly. It posts work to the AI Client and Editor Integration services, then receives completion messages on the UI thread. This keeps hotkey response and `Esc` hiding responsive.

## Gemini contract

TurboAI uses the Gemini REST `generateContent` endpoint over WinHTTP. The selected model is configurable, with an inexpensive Flash model as the default. The request includes a system instruction that requires classic Turbo C++ output:

- Use syntax accepted by Turbo C++.
- Prefer headers such as `iostream.h` and `conio.h` when appropriate.
- Do not use C++11-or-newer syntax, modern standard headers, or modern STL unless the user explicitly turns off compatibility.
- Preserve the program intent and return a complete compilable source file.

For edit actions, the model is requested to produce a structured result with `status` and `source` fields. TurboAI validates the returned JSON before writing. Network cancellation closes the request handle from a synchronized cancellation path; completion is ignored if its request identifier is no longer current.

The Gemini API provides the REST `generateContent` endpoint, system instructions, and structured JSON output required by this contract. See the official [GenerateContent reference](https://ai.google.dev/api/generate-content) and [structured output guide](https://ai.google.dev/gemini-api/docs/generate-content/structured-output).

## Error handling and recovery

- Invalid or missing API key: show the API error without exposing the key.
- Offline network, TLS failure, quota limit, or malformed reply: leave the selected source unchanged and show a concise error.
- Cancel: stop the active request and leave the source unchanged.
- Invalid returned source: do not write it; retain the response only in memory for an error explanation.
- Failed replacement: keep the original file and report the OS error.
- Compiler error after an AI edit: the panel exposes the timestamped backup path so the user can restore it. Automatic compilation is not part of phase 1.

## Performance requirements

- Process startup target: under 100 ms on typical supported hardware, excluding first disk/cache effects.
- Idle memory target: under 50 MB.
- No polling, telemetry, automatic network calls, or always-running helper processes.
- The hidden state owns only a small window/message loop and global hotkey registrations.
- The UI is classic Win32 with simple drawing and no animation framework.

## Test strategy and phased delivery

Phase 1 is implemented in small, working slices using test-first development:

1. **Foundation:** CMake build, Win32 executable, portable configuration, logging, and small command-line/unit tests for configuration and source-status updates.
2. **Local workflow:** file selection, backup/atomic replacement, source validation, hotkeys, and the right-side panel without network access.
3. **Gemini workflow:** asynchronous WinHTTP client, cancellation, structured reply parsing, and UI result handling. Live API testing requires a user-provided key.
4. **Packaging:** build the portable ZIP and the optional Inno Setup installer, verify both on a clean Windows VM, and publish tagged source/releases.

Tests cover configuration round trips, hotkey validation, source validation, status-comment update, backup path generation, response parsing, and cancellation state transitions. Integration tests use fake local transports; no API key appears in source control or tests. A manual VM checklist verifies startup, hotkeys, portability, settings persistence, source replacement, recovery, and Gemini access.

## Packaging and repository

The repository is private and named `TurboAI`. It contains source, tests, build instructions, an installer script, and packaging scripts. Release output is ignored by Git:

- `TurboAI-portable.zip`: extract anywhere, including `E:\TurboC++`, then run `TurboAI.exe`.
- `TurboAI-Setup.exe`: optional installer that copies the same application files and provides uninstall metadata. It installs no prerequisite runtime.

`TurboAI.ini`, logs, API keys, backups, build products, and release artifacts are excluded from Git.

## Deferred work

The following remain explicit future phases: source diffs and selective application, active-buffer editor integration, multiple editor adapters, conversation history, prompt templates, offline models, plug-ins, and automatic compile/run integration.
