#include "ui/OverlayPlacement.h"

namespace turboai {

OverlayPosition CalculateOverlayPosition(const RECT& workingArea, int width, int) {
    return OverlayPosition{workingArea.right - width - 12, workingArea.top + 80};
}

}  // namespace turboai
