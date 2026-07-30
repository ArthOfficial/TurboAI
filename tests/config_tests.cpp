#include "TestHarness.h"

#include "config/AppConfig.h"
#include "config/ConfigStore.h"

#include <windows.h>

namespace {

std::wstring TestIniPath() {
    wchar_t directory[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, directory);
    return std::wstring(directory) + L"TurboAI-config-test.ini";
}

}  // namespace

TEST(ConfigStore, SavesAndLoadsPortableSettings) {
    const std::wstring iniPath = TestIniPath();
    DeleteFileW(iniPath.c_str());

    turboai::AppConfig expected;
    expected.apiKey = L"test-key";
    expected.model = L"gemini-3.6-flash";
    expected.selectedSourcePath = L"E:\\TurboC++\\SAMPLE.CPP";
    expected.overlayHotkey = L"Ctrl+Shift+5";
    expected.settingsHotkey = L"Ctrl+Shift+4";
    expected.autoApply = true;

    ASSERT_TRUE(turboai::ConfigStore(iniPath).Save(expected));
    const turboai::AppConfig actual = turboai::ConfigStore(iniPath).Load();
    ASSERT_EQ(actual.apiKey, expected.apiKey);
    ASSERT_EQ(actual.model, expected.model);
    ASSERT_EQ(actual.selectedSourcePath, expected.selectedSourcePath);
    ASSERT_TRUE(actual.autoApply);

    DeleteFileW(iniPath.c_str());
}

TEST(AppConfig, RequiresKeyAndSourceForRequests) {
    turboai::AppConfig config;
    ASSERT_FALSE(config.IsUsableForRequests());

    config.apiKey = L"key";
    config.selectedSourcePath = L"E:\\TurboC++\\SAMPLE.CPP";
    ASSERT_TRUE(config.IsUsableForRequests());
}

TEST(AppConfig, UsesReachableTurboDefaults) {
    const turboai::AppConfig config;
    ASSERT_EQ(config.overlayHotkey, std::wstring(L"Ctrl+Alt+W"));
    ASSERT_EQ(config.settingsHotkey, std::wstring(L"Ctrl+Alt+S"));
}

TEST(ConfigStore, MigratesOnlyThePreviousDefaultHotkeys) {
    const std::wstring iniPath = TestIniPath();
    DeleteFileW(iniPath.c_str());

    turboai::AppConfig legacy;
    legacy.overlayHotkey = L"Ctrl+Shift+5";
    legacy.settingsHotkey = L"Ctrl+Shift+4";
    ASSERT_TRUE(turboai::ConfigStore(iniPath).Save(legacy));

    const turboai::AppConfig migrated = turboai::ConfigStore(iniPath).Load();
    ASSERT_EQ(migrated.overlayHotkey, std::wstring(L"Ctrl+Alt+W"));
    ASSERT_EQ(migrated.settingsHotkey, std::wstring(L"Ctrl+Alt+S"));

    DeleteFileW(iniPath.c_str());
}

TEST(ConfigStore, KeepsCustomHotkeys) {
    const std::wstring iniPath = TestIniPath();
    DeleteFileW(iniPath.c_str());

    turboai::AppConfig custom;
    custom.overlayHotkey = L"Ctrl+Alt+K";
    custom.settingsHotkey = L"Ctrl+Alt+L";
    ASSERT_TRUE(turboai::ConfigStore(iniPath).Save(custom));

    const turboai::AppConfig loaded = turboai::ConfigStore(iniPath).Load();
    ASSERT_EQ(loaded.overlayHotkey, custom.overlayHotkey);
    ASSERT_EQ(loaded.settingsHotkey, custom.settingsHotkey);

    DeleteFileW(iniPath.c_str());
}
