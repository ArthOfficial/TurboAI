#pragma once

#include <windows.h>

#include <string>

namespace turboai {

struct Hotkey {
    UINT modifiers = 0;
    UINT virtualKey = 0;

    static bool Parse(const std::wstring& text, Hotkey& result);
};

}  // namespace turboai
