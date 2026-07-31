# Morecompact overlay design

## Goal

Produce a separate, smaller TurboAI release in `morecompact` without changing
the already-tested files in `updatedapp`.

## Compact interface

- The normal panel is 360 by 150 pixels.
- It uses a charcoal background with light text and a modest transparency level
  so it is less visually distracting while remaining readable on Windows 7,
  Windows 10, and Windows 11.
- The title, selected-file path, folder icon, and settings icon remain in a
  single header row.
- The response remains scrollable and expandable. Compact mode shows a short
  response area; expanded mode keeps the existing 210-pixel response height.
- The request field is one short row. The status text appears immediately
  before the Plan/Fix selector, followed by the send and cancel icons.
- Long text wraps and only vertical scrollbars are shown.

## Visibility and hotkeys

- `Ctrl+Alt+W` continues to show or hide the overlay. `Ctrl+Alt+S` continues to
  open Settings.
- Showing the overlay raises it to the topmost z-order, activates it, and gives
  the request field keyboard focus. It therefore appears over normal Turbo C++
  windows instead of leaving TurboAI behind them.
- A DOS or exclusive full-screen host can still prevent a normal Windows
  overlay from appearing above it; this is outside the control of a native
  desktop overlay.

## Release and verification

- Build and test the same static x86 executable.
- Package the new executable, portable ZIP, setup executable, and README in
  `morecompact`; keep `updatedapp` intact.
- Verify the release package contains no API key or temporary installer files.
