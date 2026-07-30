#pragma once

#include <windows.h>

namespace turboai {

struct OverlayPosition {
    int x;
    int y;
};

OverlayPosition CalculateOverlayPosition(const RECT& workingArea, int width, int height);

}  // namespace turboai
