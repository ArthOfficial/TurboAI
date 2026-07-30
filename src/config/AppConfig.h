#pragma once

#include <string>

namespace turboai {

struct AppConfig {
    std::wstring apiKey;
    std::wstring model = L"gemini-3.6-flash";
    std::wstring selectedSourcePath;
    std::wstring overlayHotkey = L"Ctrl+Shift+5";
    std::wstring settingsHotkey = L"Ctrl+Shift+4";
    bool turboCompatibility = true;
    bool autoApply = true;

    bool IsUsableForRequests() const {
        return !apiKey.empty() && !selectedSourcePath.empty();
    }
};

}  // namespace turboai
