#include "TestHarness.h"

#include "ui/OverlayLayout.h"

TEST(OverlayLayout, CompactPanelPlacesStatusBeforeModeIn150Pixels) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(false);
    ASSERT_EQ(layout.width, 360);
    ASSERT_EQ(layout.height, 150);
    ASSERT_EQ(layout.response.height, 34);
    ASSERT_EQ(layout.status.height, 20);
    ASSERT_EQ(layout.status.y, layout.mode.y + 1);
    ASSERT_TRUE(layout.status.x < layout.mode.x);
    ASSERT_TRUE(layout.cancel.x + layout.cancel.width <= layout.width - 8);
    ASSERT_TRUE(layout.headerTools.x + layout.headerTools.width <= layout.width - 8);
}

TEST(OverlayLayout, ExpandedPanelRetainsFullResponseHeight) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(true);
    ASSERT_EQ(layout.width, 360);
    ASSERT_EQ(layout.height, 340);
    ASSERT_EQ(layout.response.height, 210);
    ASSERT_EQ(layout.status.height, 20);
}
