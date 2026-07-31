#include "TestHarness.h"

#include "ui/OverlayLayout.h"

TEST(OverlayLayout, CompactPanelIsUltraCompactAndHasNoStatusGap) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(false);
    ASSERT_EQ(layout.width, 420);
    ASSERT_EQ(layout.height, 210);
    ASSERT_EQ(layout.response.height, 45);
    ASSERT_EQ(layout.status.height, 20);
    ASSERT_TRUE(layout.status.y + layout.status.height <= layout.height - 10);
    ASSERT_TRUE(layout.headerTools.x + layout.headerTools.width <= layout.width - 10);
}

TEST(OverlayLayout, ExpandedPanelKeepsExistingResponseHeight) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(true);
    ASSERT_EQ(layout.width, 420);
    ASSERT_EQ(layout.height, 400);
    ASSERT_EQ(layout.response.height, 210);
    ASSERT_EQ(layout.status.height, 40);
}
