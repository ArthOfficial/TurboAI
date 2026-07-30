# Natural Turbo Chat Update Design

## Goal

Make TurboAI behave like a normal coding conversation while preserving the
user's original Turbo C++ source. It must remain a small native Win32 program
that runs on Windows 7, Windows 10, and Windows 11 without a browser runtime
or an extra end-user install.

## User interaction

The default global hotkeys are `Ctrl+Alt+W` to show or hide the Turbo panel and
`Ctrl+Alt+S` to show Settings. Pressing the panel hotkey a second time hides the
panel but leaves TurboAI and any active request running. `Esc` hides the panel;
the Cancel button is the explicit way to cancel a request.

The panel uses ordinary Win32 controls, with no animated or browser-based UI:

1. A `Turbo` heading and the selected source-file name.
2. `File...` to choose the current main `.CPP` file from the panel and
   `Settings` to manage the API key and hotkeys.
3. A two-value selector: `Plan` and `Fix`.
4. A short multi-line request field with Send and Cancel buttons.
5. A larger read-only `Turbo response` field and a one-line status message.

The Copy button is removed. Turbo's displayed reply is the source of truth for
the current answer, and file-writing requests are saved automatically below
the selected source.

## Natural request behavior

Every completed Gemini reply is displayed in the `Turbo response` field.
`Plan` prompts for planning, explanation, and beginner-friendly suggestions;
`Fix` prompts for diagnosis and repair suggestions. Neither mode forces a
source-file mutation by itself.

Turbo decides whether to add a reply to the selected source based on the user's
request. Requests that explicitly ask Turbo to create, write, add, fix, edit,
or save code are file-writing requests. Explanations, reviews, and ordinary
questions stay in the response field unless the user explicitly asks for the
answer to be written to the file. This matches a normal assistant: it replies
by default and changes a file only when asked to do so.

The Gemini system instruction requires a small first-line destination marker
that TurboAI removes before showing the response:

```
TURBO_DESTINATION: RESPONSE
```

or

```
TURBO_DESTINATION: COMMENT
```

Gemini's remaining text is the full visible response. If the marker is absent
or invalid, TurboAI treats it as `RESPONSE`; it never writes a source file by
default. This is intentionally a simple line protocol instead of fragile
nested JSON.

For a `COMMENT` result, TurboAI preserves the original program and writes the
latest response below it in a compiler-safe block:

```cpp
/* ===== Turbo =====
[full Turbo response]
===== Turbo ===== */
```

The source comment says only `Turbo`, never `AI`. Before saving, TurboAI removes
only its preceding Turbo block and appends the latest one, keeping the file as
the user's original code followed by one current Turbo response. It creates a
timestamped backup before any write. If Gemini's response contains `*/`, the
saved comment escapes that delimiter so it cannot break compilation; the
response box still shows Gemini's exact original reply.

The request field clears only after Gemini returns a valid successful reply.
It remains unchanged after cancellation or any error.

## Gemini and error handling

TurboAI stops requesting a JSON response body. It reads Gemini's normal text
candidate, extracts the destination marker, and keeps the remaining text.
This accepts normal explanations and code instead of reporting a valid answer
as unreadable.

TurboAI reads the HTTP status before interpreting a body and exposes a direct,
actionable status in the panel and `TurboAI.log`:

- Windows networking/DNS/connect/send/receive failures: connection or internet
  error, including the Windows error text where available.
- HTTP 400: request rejected.
- HTTP 401/403: invalid, blocked, or unauthorized API key.
- HTTP 404: configured Gemini model is unavailable.
- HTTP 429: Gemini quota or rate limit exceeded.
- HTTP 5xx: Gemini service failure.
- Empty/malformed successful response: unexpected Gemini response.

Logs must never contain the API key or the complete source code. They record
the request lifecycle, HTTP status, marker decision, source append success,
backup path, and Windows error details.

## Configuration and compatibility

The selected source-file path can be changed from both Settings and the panel's
`File...` button, and is saved in `TurboAI.ini` next to the executable. Existing
user-configured hotkeys still work; new installs default to `Ctrl+Alt+W` and
`Ctrl+Alt+S`.

The update uses the existing static x86 MSVC build, classic Win32 controls,
WinHTTP, and clipboard-free UI. All APIs remain available on Windows 7.

## Tests

Automated tests will cover: default hotkey parsing; `Ctrl+Alt` hotkey parsing;
destination-marker parsing; fallback to response-only for absent/invalid
markers; HTTP error classification; preparation of a compiler-safe Turbo
comment; replacement of an existing Turbo comment while preserving the user's
program; and existing configuration/source regression tests.

