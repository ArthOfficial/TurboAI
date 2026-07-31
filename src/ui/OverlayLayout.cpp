#include "ui/OverlayLayout.h"

namespace turboai {

OverlayLayout CalculateOverlayLayout(bool expanded) {
    OverlayLayout layout = {};
    layout.width = 420;
    layout.expandedResponseHeight = 210;
    layout.title = {10, 8, 50, 20};
    layout.sourcePath = {64, 8, 195, 20};
    layout.headerTools = {348, 5, 62, 24};
    layout.responseCaption = {10, 35, 170, 18};
    layout.expand = {376, 32, 34, 20};

    if (expanded) {
        layout.height = 400;
        layout.response = {10, 57, 400, 210};
        layout.prompt = {10, 275, 400, 35};
        layout.mode = {10, 318, 102, 100};
        layout.send = {244, 318, 80, 24};
        layout.cancel = {328, 318, 82, 24};
        layout.status = {10, 349, 400, 40};
        return layout;
    }

    layout.height = 210;
    layout.response = {10, 57, 400, 45};
    layout.prompt = {10, 110, 400, 28};
    layout.mode = {10, 146, 102, 100};
    layout.send = {332, 146, 36, 24};
    layout.cancel = {374, 146, 36, 24};
    layout.status = {10, 178, 400, 20};
    return layout;
}

}  // namespace turboai
