#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace lop {

// The Override GPS reminder: a yellow frame on all four sides of every chart
// canvas plus a label at the top centre. Owner: "if the position is
// overridden by this plugin, it should be obvious to the user."

enum class ChartScheme { Day, Dusk, Night };

struct Rgb {
    unsigned char r = 0;
    unsigned char g = 0;
    unsigned char b = 0;
};

struct BorderColours {
    Rgb frame;       // the four bars
    Rgb label_fill;  // label box
    Rgb label_text;
};

// Yellow by day; a darker yellow at dusk and night so the frame stays obvious
// without spoiling night vision.
inline BorderColours BorderColoursFor(ChartScheme scheme) {
    switch (scheme) {
        case ChartScheme::Night:
            return {{120, 96, 0}, {24, 20, 0}, {150, 120, 0}};
        case ChartScheme::Dusk:
            return {{204, 163, 0}, {40, 32, 0}, {230, 190, 40}};
        case ChartScheme::Day:
        default:
            return {{255, 214, 0}, {255, 214, 0}, {20, 20, 20}};
    }
}

constexpr double kBorderDip = 6.0;  // desktop, device-independent pixels
constexpr double kBorderMm = 1.5;   // Android, on the glass

// Frame thickness in pixels: 6 DIP on desktop (times the content scale),
// 1.5 mm on a touch screen (px_per_mm from the display). Never under 3 px and
// never over a tenth of the smaller canvas side.
inline int BorderThicknessPx(int width, int height, bool touch, double content_scale, double px_per_mm) {
    double px = touch ? kBorderMm * px_per_mm : kBorderDip * content_scale;
    if (!std::isfinite(px)) {
        px = kBorderDip;
    }
    const int limit = std::max(3, std::min(width, height) / 10);
    return std::max(3, std::min(limit, static_cast<int>(std::lround(px))));
}

struct PxBox {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

// Top, bottom, left, right bars; the side bars fill the gap between the top
// and bottom ones, so no pixel is painted twice (alpha stays even).
inline std::array<PxBox, 4> BorderBoxes(int width, int height, int thickness) {
    const int t = std::max(0, std::min(thickness, std::min(width, height) / 2));
    const int inner = std::max(0, height - 2 * t);
    return {{{0, 0, width, t}, {0, height - t, width, t}, {0, t, t, inner}, {width - t, t, t, inner}}};
}

// Top-left corner of the label box: centred, just inside the top bar.
inline PxBox LabelBox(int width, int thickness, int label_w, int label_h) {
    return {std::max(0, (width - label_w) / 2), thickness + std::max(2, thickness / 2), label_w, label_h};
}

}  // namespace lop
