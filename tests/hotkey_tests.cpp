#include "TestHarness.h"

#include "hotkey/Hotkey.h"

TEST(Hotkey, ParsesCtrlShiftFive) {
    turboai::Hotkey key;
    ASSERT_TRUE(turboai::Hotkey::Parse(L"Ctrl+Shift+5", key));
    ASSERT_EQ(key.modifiers, static_cast<UINT>(MOD_CONTROL | MOD_SHIFT));
    ASSERT_EQ(key.virtualKey, static_cast<UINT>('5'));
}

TEST(Hotkey, ParsesCtrlAltDefaults) {
    turboai::Hotkey key;
    ASSERT_TRUE(turboai::Hotkey::Parse(L"Ctrl+Alt+W", key));
    ASSERT_EQ(key.modifiers, static_cast<UINT>(MOD_CONTROL | MOD_ALT));
    ASSERT_EQ(key.virtualKey, static_cast<UINT>('W'));
}

TEST(Hotkey, RejectsIncompleteAndReservedCombinations) {
    turboai::Hotkey key;
    ASSERT_FALSE(turboai::Hotkey::Parse(L"Ctrl+Shift", key));
    ASSERT_FALSE(turboai::Hotkey::Parse(L"Win+L", key));
}
