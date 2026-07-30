#include "hotkey/Hotkey.h"

#include <algorithm>
#include <cwctype>
#include <vector>

namespace turboai {
namespace {

std::wstring Upper(const std::wstring& value) {
    std::wstring result(value);
    std::transform(result.begin(), result.end(), result.begin(), towupper);
    return result;
}

std::vector<std::wstring> Split(const std::wstring& value) {
    std::vector<std::wstring> result;
    std::wstring::size_type start = 0;
    while (start <= value.size()) {
        const std::wstring::size_type end = value.find(L'+', start);
        result.push_back(value.substr(start, end == std::wstring::npos ? end : end - start));
        if (end == std::wstring::npos) {
            break;
        }
        start = end + 1;
    }
    return result;
}

UINT ParseVirtualKey(const std::wstring& token) {
    if (token.size() == 1) {
        const wchar_t character = token[0];
        if ((character >= L'A' && character <= L'Z') || (character >= L'0' && character <= L'9')) {
            return static_cast<UINT>(character);
        }
    }
    if (token.size() >= 2 && token[0] == L'F') {
        const int functionKey = _wtoi(token.c_str() + 1);
        if (functionKey >= 1 && functionKey <= 24) {
            return VK_F1 + functionKey - 1;
        }
    }
    if (token == L"SPACE") return VK_SPACE;
    if (token == L"TAB") return VK_TAB;
    return 0;
}

}  // namespace

bool Hotkey::Parse(const std::wstring& text, Hotkey& result) {
    Hotkey parsed;
    const std::vector<std::wstring> parts = Split(Upper(text));
    if (parts.size() < 2) {
        return false;
    }
    for (std::vector<std::wstring>::const_iterator it = parts.begin(); it != parts.end(); ++it) {
        if (*it == L"CTRL" || *it == L"CONTROL") {
            if (parsed.modifiers & MOD_CONTROL) return false;
            parsed.modifiers |= MOD_CONTROL;
        } else if (*it == L"SHIFT") {
            if (parsed.modifiers & MOD_SHIFT) return false;
            parsed.modifiers |= MOD_SHIFT;
        } else if (*it == L"ALT") {
            if (parsed.modifiers & MOD_ALT) return false;
            parsed.modifiers |= MOD_ALT;
        } else if (*it == L"WIN" || *it == L"WINDOWS") {
            return false;
        } else if (parsed.virtualKey == 0) {
            parsed.virtualKey = ParseVirtualKey(*it);
            if (parsed.virtualKey == 0) return false;
        } else {
            return false;
        }
    }
    if (parsed.modifiers == 0 || parsed.virtualKey == 0) {
        return false;
    }
    result = parsed;
    return true;
}

}  // namespace turboai
