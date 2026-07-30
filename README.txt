TurboAI
=======

TurboAI is a small native Windows helper for Turbo C++ source files.

Portable use
------------
1. Extract TurboAI-portable.zip anywhere, including E:\TurboC++.
2. Run TurboAI.exe.
3. Press Ctrl+Shift+4 to open Settings.
4. Enter your Google AI Studio Gemini API key and choose the .CPP or .H file
   currently open in Turbo C++.
5. Press Ctrl+Shift+5 to open the right-side AI panel.

Default hotkeys
---------------
Ctrl+Shift+5  Show or hide the AI panel
Ctrl+Shift+4  Open Settings
Esc           Hide the panel and cancel an in-progress request

When Fix, Generate, or Improve is selected, TurboAI automatically saves the
selected file and adds a first-line comment such as:

// Turbo: Fixed missing semicolon

Before every automatic replacement it creates a timestamped .turboai-*.bak
file beside your source. Reopen or reload the source in Turbo C++ before
compiling. Restore the backup if you do not want the change.

TurboAI.ini is stored next to TurboAI.exe. It contains the API key in plain
text so that the portable folder can move to another computer. Keep the folder
private.

No Node.js, browser runtime, or separate service is installed.
