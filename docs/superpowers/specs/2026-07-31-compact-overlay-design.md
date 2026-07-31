# Compact Overlay Design

## Goal

Make TurboAI less distracting while retaining keyboard-first access to the
selected source file, the current conversation, and settings. The native Win32
overlay must stay small by default on Windows 7, Windows 10, and Windows 11.

## Layout and sizing

The overlay is a fixed compact panel of approximately 420 by 285 pixels. It
always uses this compact layout whenever it is shown, including after it was
expanded during a previous use. TurboAI does not persist the expanded state or
a user-chosen panel size.

The top row contains the `TurboAI` heading, the selected `.CPP` path, a
`Change` button, and `Settings`. The path uses a path-ellipsis static control
so a long path remains recognisable without crowding the controls; `Change`
opens the existing file picker.

The response section is intentionally short in compact mode. Its `Expand`
button changes only the visible response area, increasing the panel to roughly
the former 410-pixel height for the current display. Pressing it again returns
to compact size. Showing the overlay again always returns it to compact size.

The request field is shorter than the current field. `Plan` and `Fix` remain
available in the lower row with the Send action. The one-line status remains at
the bottom, with no visual decoration or animation.

## Text behaviour

Both the request and response boxes are multiline native edit controls with:

- vertical scrolling for long conversations;
- horizontal scrolling and wrapping disabled, so long code lines, indentation,
  tabs, operators, and string literals retain their visible shape;
- a fixed-width Windows font for code clarity; and
- keyboard focus and standard keyboard scrolling.

The response remains read-only. The request stays editable and is small by
default to keep attention on the active editor rather than TurboAI.

## Implementation boundaries

`main.cpp` owns the current small Win32 UI. The update will add one expand
control and a focused layout helper that positions the existing controls for
compact and expanded states. It will not add a browser runtime, graphics
library, background service, or a persisted UI-size configuration.

`ShowOverlay` will select compact layout before positioning and showing the
panel. The expand command will resize/reposition the existing overlay near the
right side of the active working area without changing its window ownership or
hotkey behaviour.

## Error handling and verification

The existing request, cancellation, and status behaviour remains unchanged.
The response continues to be displayed even when source writing fails.

Verification will include the current automated test suite, a 32-bit release
build, a manual compact/expand/compact check, source-path truncation with a
long path, and preservation of formatted multi-line code while vertically and
horizontally scrolling. The portable ZIP and setup EXE will be regenerated
only after this verification succeeds.
