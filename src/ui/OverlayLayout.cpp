#include "ui/OverlayLayout.h"

namespace turboai {

OverlayLayout CalculateOverlayLayout(bool expanded) {
    OverlayLayout layout = {};
    layout.width = 360;
    layout.expandedResponseHeight = 210;
    layout.title = {8, 4, 48, 20};
    layout.sourcePath = {60, 4, 230, 20};
    layout.headerTools = {300, 2, 52, 24};
    layout.responseCaption = {8, 28, 150, 18};
    layout.expand = {326, 26, 26, 20};

    if (expanded) {
        layout.height = 340;
        layout.response = {8, 47, 344, 210};
        layout.prompt = {8, 264, 344, 28};
        layout.status = {8, 300, 104, 20};
        layout.mode = {116, 299, 76, 100};
        layout.send = {296, 299, 26, 24};
        layout.cancel = {326, 299, 26, 24};
        return layout;
    }

    layout.height = 150;
    layout.response = {8, 47, 344, 34};
    layout.prompt = {8, 87, 344, 23};
    layout.status = {8, 116, 104, 20};
    layout.mode = {116, 115, 76, 100};
    layout.send = {296, 115, 26, 24};
    layout.cancel = {326, 115, 26, 24};
    return layout;
}

}  // namespace turboai
