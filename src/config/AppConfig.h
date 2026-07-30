#pragma once

#include <string>

namespace turboai {

struct AppConfig {
    std::wstring apiKey;
    std::wstring model = L"gemini-3.6-flash";
    std::wstring selectedSourcePath;
    std::wstring overlayHotkey = L"Ctrl+Alt+W";
    std::wstring settingsHotkey = L"Ctrl+Alt+S";
    bool turboCompatibility = true;
    bool autoApply = true;

    bool IsUsableForRequests() const {
        return !apiKey.empty() && !selectedSourcePath.empty();
    }
};

}  // namespace turboai
