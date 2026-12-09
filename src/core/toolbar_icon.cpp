#include "toolbar_icon.h"

#include <cmath>
#include <cstddef>

namespace lop {

// IMO MSC.1/Circ.1609, appendix (Annex, page 19): "To plot own ship
// position manually", term "Line of Position", abbreviation "LOP". The icon
// is a circle with "LOP" in its upper half and an arrow rising to the right
// below. The circular specifies the shape only, not the colours.
//
// Ring: radius 13-15 around (16, 16). Letters: cap height 6.5-14.5, strokes
// 2 units; L at x 7.5-11.5, O at 12.5-18, P at 19-24. Arrow: shaft 2 units
// wide from (6, 23.5), head 6 units wide, tip at (27, 18). No part overlaps
// another, so fill-rule="evenodd" only cuts the ring's inside and the
// counters of O and P.
const char kLopGlyphPath[] =
    "M1 16A15 15 0 1 1 31 16A15 15 0 1 1 1 16Z M3 16A13 13 0 1 1 29 16A13 13 0 1 1 3 16Z "
    "M7.5 6.5H9.5V12.5H11.5V14.5H7.5Z "
    "M12.5 6.5H18V14.5H12.5Z M14.5 8.5V12.5H16V8.5Z "
    "M19 6.5H24V11.5H21V14.5H19Z M21 8.5V9.5H22V8.5Z "
    "M5.75 22.53L21.43 18.43L20.92 16.49L27 18L22.44 22.3L21.93 20.36L6.25 24.47Z";

std::string LopIconSvg(const char* plate, const char* glyph) {
    std::string svg =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\" viewBox=\"0 0 32 32\">"
        "<rect x=\"-1\" y=\"-1\" width=\"34\" height=\"34\" fill=\"";
    svg += plate;
    svg += "\"/><path fill=\"";
    svg += glyph;
    svg += "\" fill-rule=\"evenodd\" d=\"";
    svg += kLopGlyphPath;
    svg += "\"/></svg>";
    return svg;
}

// Each path: filled shapes that do not overlap, so evenodd only cuts rings.
const char* LopButtonPath(LopButton which) {
    switch (which) {
        case LopButton::Bearing:
            // Object (r 3.5 at 24, 8) and a 2.4-wide line from (5, 27)
            // stopping short of it.
            return "M20.5 8A3.5 3.5 0 1 1 27.5 8A3.5 3.5 0 1 1 20.5 8Z "
                   "M4.15 26.15L19.55 10.75L21.25 12.45L5.85 27.85Z";
        case LopButton::Range:
            // Ring r 11-13 round an object (r 3) at the centre.
            return "M3 16A13 13 0 1 1 29 16A13 13 0 1 1 3 16Z M5 16A11 11 0 1 1 27 16A11 11 0 1 1 5 16Z "
                   "M13 16A3 3 0 1 1 19 16A3 3 0 1 1 13 16Z";
        case LopButton::Transit:
            // Rear mark (r 3 at 16, 6), front mark (r 3 at 16, 15), and the
            // line the ship is on, below them.
            return "M13 6A3 3 0 1 1 19 6A3 3 0 1 1 13 6Z M13 15A3 3 0 1 1 19 15A3 3 0 1 1 13 15Z "
                   "M15 20H17V30H15Z";
        case LopButton::Fix:
        default:
            return kFixMarkPath;
    }
}

// Ring r 9-12 and a dot r 3.5 round (16, 16).
const char kFixMarkPath[] =
    "M4 16A12 12 0 1 1 28 16A12 12 0 1 1 4 16Z M7 16A9 9 0 1 1 25 16A9 9 0 1 1 7 16Z "
    "M12.5 16A3.5 3.5 0 1 1 19.5 16A3.5 3.5 0 1 1 12.5 16Z";

std::string FixMarkSvg(const char* colour) {
    std::string svg =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\" viewBox=\"0 0 32 32\">"
        "<path fill=\"";
    svg += colour;
    svg += "\" fill-rule=\"evenodd\" d=\"";
    svg += kFixMarkPath;
    svg += "\"/></svg>";
    return svg;
}

std::string LopButtonSvg(LopButton which, const char* plate, const char* glyph) {
    std::string svg =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\" viewBox=\"0 0 32 32\">"
        "<rect x=\"-1\" y=\"-1\" width=\"34\" height=\"34\" fill=\"";
    svg += plate;
    svg += "\"/><path fill=\"";
    svg += glyph;
    svg += "\" fill-rule=\"evenodd\" d=\"";
    svg += LopButtonPath(which);
    svg += "\"/></svg>";
    return svg;
}

namespace {

struct Box {
    double x0, y0, x1, y1;
    bool Has(double x, double y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

struct Point {
    double x, y;
};

// The arrow polygon of kLopGlyphPath, in the same order.
const Point kArrow[] = {{5.75, 22.53}, {21.43, 18.43}, {20.92, 16.49}, {27, 18},
                        {22.44, 22.3}, {21.93, 20.36}, {6.25, 24.47}};

bool InPolygon(const Point* points, std::size_t count, double x, double y) {
    bool inside = false;
    for (std::size_t i = 0, j = count - 1; i < count; j = i++) {
        const Point& a = points[i];
        const Point& b = points[j];
        if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) {
            inside = !inside;
        }
    }
    return inside;
}

}  // namespace

bool LopGlyphCovers(double x, double y) {
    // Ring.
    const double r = std::hypot(x - 16.0, y - 16.0);
    if (r >= 13.0 && r < 15.0) {
        return true;
    }
    // L: stem and foot.
    if (Box{7.5, 6.5, 9.5, 14.5}.Has(x, y) || Box{7.5, 12.5, 11.5, 14.5}.Has(x, y)) {
        return true;
    }
    // O: outer box minus the counter.
    if (Box{12.5, 6.5, 18, 14.5}.Has(x, y) && !Box{14.5, 8.5, 16, 12.5}.Has(x, y)) {
        return true;
    }
    // P: stem, then the bowl minus its counter.
    if (Box{19, 6.5, 21, 14.5}.Has(x, y)) {
        return true;
    }
    if (Box{19, 6.5, 24, 11.5}.Has(x, y) && !Box{21, 8.5, 22, 9.5}.Has(x, y)) {
        return true;
    }
    return InPolygon(kArrow, sizeof(kArrow) / sizeof(kArrow[0]), x, y);
}

}  // namespace lop
