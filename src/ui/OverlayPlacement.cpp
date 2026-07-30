#include "ui/OverlayPlacement.h"

namespace turboai {

OverlayPosition CalculateOverlayPosition(const RECT& workingArea, int width, int height) {
    return OverlayPosition{workingArea.right - width - 12, workingArea.bottom - height - 12};
}

}  // namespace turboai
