TurboAI
=======

TurboAI is a small native Windows helper for Turbo C++ source files.

Portable use
------------
1. Extract TurboAI-portable.zip anywhere, including E:\TurboC++.
2. Run TurboAI.exe.
3. Confirm the successful startup popup.
4. Press Ctrl+Alt+S to open Settings and enter a Google AI Studio Gemini API key.
5. Choose the current main .CPP file in Settings or with the Change button in Turbo.
6. Press Ctrl+Alt+W to show or hide the right-side Turbo panel.

Turbo opens in a small compact layout for easy focus on your editor. Use Expand
above the response only when you need more reading space; it always returns to
compact when Turbo opens again. The request and response boxes scroll both
vertically and horizontally without wrapping code, so indentation and long C++
lines stay readable.

Default hotkeys
---------------
Ctrl+Alt+W    Show or hide Turbo
Ctrl+Alt+S    Open Settings
Esc           Hide Turbo without closing it

Turbo conversation
-----------------
Turbo has Plan and Fix modes. Write a normal request such as "explain this
program" or "write a beginner calculator that takes input". Every successful
reply appears in the Turbo response box.

If the request explicitly asks to create, write, add, fix, edit, or save code
in the selected file, Turbo saves the latest reply below the original program:

/* ===== Turbo =====
[Turbo reply]
===== Turbo ===== */

The original program is never replaced. The next saved Turbo reply replaces
only Turbo's preceding comment. A timestamped .turboai-*.bak backup is created
before every write. Reopen or reload the source in Turbo C++ before compiling.

TurboAI.ini is stored next to TurboAI.exe. It contains the API key in plain
text so that the portable folder can move to another computer. Keep the folder
private.

TurboAI.log is stored next to TurboAI.exe. It records startup, hotkeys, network
and Gemini error details, response status, and backup paths. It never records
the API key or your complete source code.

No Node.js, browser runtime, or separate service is installed.
