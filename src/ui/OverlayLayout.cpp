#include "ui/OverlayLayout.h"

namespace turboai {

OverlayLayout CalculateOverlayLayout(bool expanded) {
    const int responseHeight = expanded ? 210 : 70;
    const int responseGrowth = responseHeight - 70;

    OverlayLayout layout = {};
    layout.width = 420;
    layout.height = 260 + responseGrowth;
    layout.expandedResponseHeight = 210;
    layout.title = {10, 8, 50, 20};
    layout.sourcePath = {64, 8, 195, 20};
    layout.changeSource = {263, 6, 58, 24};
    layout.settings = {325, 6, 85, 24};
    layout.responseCaption = {10, 35, 170, 18};
    layout.expand = {342, 32, 68, 24};
    layout.response = {10, 57, 400, responseHeight};
    layout.prompt = {10, 135 + responseGrowth, 400, 35};
    layout.mode = {10, 178 + responseGrowth, 102, 100};
    layout.send = {244, 178 + responseGrowth, 80, 24};
    layout.cancel = {328, 178 + responseGrowth, 82, 24};
    layout.status = {10, 209 + responseGrowth, 400, 40};
    return layout;
}

}  // namespace turboai
