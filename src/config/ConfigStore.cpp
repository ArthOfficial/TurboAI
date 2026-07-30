#include "config/ConfigStore.h"

#include <windows.h>

#include <vector>

namespace turboai {
namespace {

const wchar_t* const kSection = L"TurboAI";

bool ToBool(const std::wstring& value, bool fallback) {
    if (value == L"1") {
        return true;
    }
    if (value == L"0") {
        return false;
    }
    return fallback;
}

}  // namespace

ConfigStore::ConfigStore(const std::wstring& iniPath) : iniPath_(iniPath) {
}

AppConfig ConfigStore::Load() const {
    AppConfig config;
    config.apiKey = ReadString(L"ApiKey", L"");
    config.model = ReadString(L"Model", config.model);
    config.selectedSourcePath = ReadString(L"SelectedSourcePath", L"");
    config.overlayHotkey = ReadString(L"OverlayHotkey", config.overlayHotkey);
    config.settingsHotkey = ReadString(L"SettingsHotkey", config.settingsHotkey);
    config.turboCompatibility = ToBool(ReadString(L"TurboCompatibility", L"1"), true);
    config.autoApply = ToBool(ReadString(L"AutoApply", L"1"), true);
    if (config.overlayHotkey == L"Ctrl+Shift+5" && config.settingsHotkey == L"Ctrl+Shift+4") {
        config.overlayHotkey = L"Ctrl+Alt+W";
        config.settingsHotkey = L"Ctrl+Alt+S";
    }
    return config;
}

bool ConfigStore::Save(const AppConfig& config) const {
    return WriteString(L"ApiKey", config.apiKey) &&
           WriteString(L"Model", config.model) &&
           WriteString(L"SelectedSourcePath", config.selectedSourcePath) &&
           WriteString(L"OverlayHotkey", config.overlayHotkey) &&
           WriteString(L"SettingsHotkey", config.settingsHotkey) &&
           WriteString(L"TurboCompatibility", config.turboCompatibility ? L"1" : L"0") &&
           WriteString(L"AutoApply", config.autoApply ? L"1" : L"0");
}

std::wstring ConfigStore::ReadString(const wchar_t* key, const std::wstring& fallback) const {
    std::vector<wchar_t> buffer(8192, L'\0');
    const DWORD copied = GetPrivateProfileStringW(kSection, key, fallback.c_str(),
                                                  &buffer[0], static_cast<DWORD>(buffer.size()),
                                                  iniPath_.c_str());
    return std::wstring(&buffer[0], copied);
}

bool ConfigStore::WriteString(const wchar_t* key, const std::wstring& value) const {
    return WritePrivateProfileStringW(kSection, key, value.c_str(), iniPath_.c_str()) != FALSE;
}

}  // namespace turboai
