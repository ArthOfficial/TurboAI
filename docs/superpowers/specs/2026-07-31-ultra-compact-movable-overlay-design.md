# Ultra-Compact Movable Overlay Design

## Goal

Make the normal TurboAI panel substantially less noticeable while retaining
the existing expanded response view, keyboard workflow, Windows 7 support,
and source-file controls.

## Compact and expanded sizes

Normal TurboAI display is a fixed 420-by-210-pixel panel. It has a 45-pixel
scrollable response box, a short multiline request box, a 24-pixel action row,
and a single 20-pixel status line. This removes the unused space below
`Ready.`.

Expand keeps its existing response height of 210 pixels and the existing
expanded panel height. Only normal compact mode becomes smaller. Every
`Ctrl+Alt+W` opening resets both compact mode and bottom-right placement.

## Icon controls

The top-right text buttons are replaced with a native Common Controls toolbar
using Windows' built-in small bitmap icons: open-folder for choosing a source
file and properties for Settings. The response button uses `+` in compact mode
and `-` in expanded mode. The action row uses `>` for Send and `x` for Cancel.

These are ordinary native Win32/Common Controls, require no bundled image,
custom font, or browser runtime, and are available on Windows 7.

## Movement

TurboAI remains a popup with no large title bar. Its `TurboAI` heading and
source-path area become a drag region; the two top-right icons remain clickable
buttons. The static header controls pass their hit test to the parent popup,
which returns `HTCAPTION` for the non-button header area so Windows performs a
normal drag. Drag position is intentionally not saved. Hiding and reopening
always places TurboAI at the default bottom-right location.

## Text and errors

Request and response controls retain their fixed-width font and vertical
up/down scrolling. Their horizontal scrollbars are removed, so long displayed
code lines wrap visually instead of requiring left/right scrolling; the text
itself, tabs, and indentation are not changed. Long status messages may be
ellipsized in the compact 20-pixel status line; the full details remain in the
response control and `TurboAI.log`.

## Verification

Tests will update compact geometry expectations while preserving the existing
expanded height. Manual checks will confirm default bottom-right reset,
dragging from the heading/path area, open-folder and settings commands, plus
and minus expansion, vertical-only scrolling, Escape, and existing global hotkeys. The
updated `updatedapp` folder will be rebuilt and its EXE, ZIP, setup, and ZIP
contents verified.
