#include "TestHarness.h"

#include "ui/OverlayLayout.h"

TEST(OverlayLayout, CompactPanelIsSmallAndContainsEveryControl) {
    const turboai::OverlayLayout layout = turboai::CalculateOverlayLayout(false);
    ASSERT_EQ(layout.width, 420);
    ASSERT_EQ(layout.height, 260);
    ASSERT_TRUE(layout.response.height < layout.expandedResponseHeight);
    ASSERT_TRUE(layout.status.y + layout.status.height <= layout.height);
    ASSERT_TRUE(layout.sourcePath.x > layout.title.x + layout.title.width);
}

TEST(OverlayLayout, ExpandedPanelOnlyGrowsForTheResponseArea) {
    const turboai::OverlayLayout compact = turboai::CalculateOverlayLayout(false);
    const turboai::OverlayLayout expanded = turboai::CalculateOverlayLayout(true);
    ASSERT_EQ(expanded.width, compact.width);
    ASSERT_EQ(expanded.response.x, compact.response.x);
    ASSERT_EQ(expanded.response.width, compact.response.width);
    ASSERT_TRUE(expanded.response.height > compact.response.height);
    ASSERT_TRUE(expanded.height > compact.height);
}
