#include "toolbar_icon.h"

namespace lop {

// L at x 3-10, O at 11.5-20, P at 21.5-29; the O and the P bowl have
// rectangular counters so every part stays at least 2.5 units wide.
const char kLopGlyphPath[] =
    "M3 11.1H5.5V18.4H10V20.9H3Z "
    "M11.5 11.1H20V20.9H11.5Z M14 13.6V18.4H17.5V13.6Z "
    "M21.5 11.1H29V17.9H24V20.9H21.5Z M24 13.6V15.4H26.5V13.6Z";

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

namespace {

struct Box {
    double x0, y0, x1, y1;
    bool Has(double x, double y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

}  // namespace

bool LopGlyphCovers(double x, double y) {
    // L: stem and foot.
    if (Box{3, 11.1, 5.5, 20.9}.Has(x, y) || Box{3, 18.4, 10, 20.9}.Has(x, y)) {
        return true;
    }
    // O: outer box minus the counter.
    if (Box{11.5, 11.1, 20, 20.9}.Has(x, y) && !Box{14, 13.6, 17.5, 18.4}.Has(x, y)) {
        return true;
    }
    // P: stem, then the bowl minus its counter.
    if (Box{21.5, 11.1, 24, 20.9}.Has(x, y)) {
        return true;
    }
    return Box{21.5, 11.1, 29, 17.9}.Has(x, y) && !Box{24, 13.6, 26.5, 15.4}.Has(x, y);
}

}  // namespace lop
