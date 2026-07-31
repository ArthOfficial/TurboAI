#pragma once

namespace turboai {

struct OverlayRect {
    int x;
    int y;
    int width;
    int height;
};

struct OverlayLayout {
    int width;
    int height;
    int expandedResponseHeight;
    OverlayRect title;
    OverlayRect sourcePath;
    OverlayRect changeSource;
    OverlayRect settings;
    OverlayRect responseCaption;
    OverlayRect expand;
    OverlayRect response;
    OverlayRect prompt;
    OverlayRect mode;
    OverlayRect send;
    OverlayRect cancel;
    OverlayRect status;
};

OverlayLayout CalculateOverlayLayout(bool expanded);

}  // namespace turboai
