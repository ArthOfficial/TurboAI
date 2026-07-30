#include "TestHarness.h"

#include "ui/OverlayPlacement.h"

TEST(OverlayPlacement, PinsPanelToRightSideOfWorkingArea) {
    RECT workArea = {0, 0, 1920, 1080};
    const turboai::OverlayPosition position = turboai::CalculateOverlayPosition(workArea, 390, 315);
    ASSERT_EQ(position.x, 1518);
    ASSERT_EQ(position.y, 753);
}

TEST(OverlayPlacement, PreservesNegativeMonitorCoordinates) {
    RECT workArea = {-1920, 40, 0, 1040};
    const turboai::OverlayPosition position = turboai::CalculateOverlayPosition(workArea, 390, 315);
    ASSERT_EQ(position.x, -402);
    ASSERT_EQ(position.y, 713);
}
