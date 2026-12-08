#include "test_support.h"
#include "toolbar_icon.h"

#include <fstream>
#include <sstream>
#include <string>

namespace {

std::string ReadData(const char* name) {
    std::ifstream file(std::string(LOP_SOURCE_DIR) + "/data/" + name);
    std::stringstream text;
    text << file.rdbuf();
    std::string out = text.str();
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
        out.pop_back();
    }
    return out;
}

}  // namespace

void RunIconTests() {
    const std::string normal = lop::LopIconSvg("#282828", "#B4B4B4");
    // nanosvg-safe: filled shapes on an opaque plate, nothing else.
    CHECK(normal.find("<rect x=\"-1\" y=\"-1\" width=\"34\" height=\"34\" fill=\"#282828\"/>") != std::string::npos);
    CHECK(normal.find("fill=\"#B4B4B4\"") != std::string::npos);
    CHECK(normal.find("fill-rule=\"evenodd\"") != std::string::npos);
    for (const char* banned : {"stroke", "<text", "<style", "style=", "Gradient", "filter", "mask", "clipPath", "<use"}) {
        CHECK(normal.find(banned) == std::string::npos);
    }
    // LOP buttons: grey plate and glyph, the same nanosvg-safe rules.
    for (lop::LopButton which : {lop::LopButton::Bearing, lop::LopButton::Range, lop::LopButton::Transit,
                                 lop::LopButton::Fix}) {
        const std::string svg = lop::LopButtonSvg(which, "#282828", "#B4B4B4");
        CHECK(svg.find("fill=\"#282828\"") != std::string::npos);
        CHECK(svg.find("fill=\"#B4B4B4\"") != std::string::npos);
        CHECK(svg.find("fill-rule=\"evenodd\"") != std::string::npos);
        CHECK(svg.find(lop::LopButtonPath(which)) != std::string::npos);
        for (const char* banned :
             {"stroke", "<text", "<style", "style=", "Gradient", "filter", "mask", "clipPath", "<use"}) {
            CHECK(svg.find(banned) == std::string::npos);
        }
    }
    // Chart mark for a fix: the symbol alone, no plate.
    const std::string mark = lop::FixMarkSvg("#B000B0");
    CHECK(mark.find("fill=\"#B000B0\"") != std::string::npos);
    CHECK(mark.find("<rect") == std::string::npos);
    CHECK(mark.find(lop::kFixMarkPath) != std::string::npos);
    for (const char* banned : {"stroke", "<text", "<style", "style=", "Gradient", "filter", "mask", "clipPath", "<use"}) {
        CHECK(mark.find(banned) == std::string::npos);
    }
    // The shipped SVGs are the same drawing as the one written at run time.
    CHECK(ReadData("toolbar.svg") == normal);
    CHECK(ReadData("toolbar_rollover.svg") == lop::LopIconSvg("#282828", "#FFFFFF"));
    CHECK(ReadData("toolbar_toggled.svg") == lop::LopIconSvg("#898989", "#FFFFFF"));
    // The bitmap shapes match the path (MSC.1/Circ.1609 LOP icon).
    CHECK(lop::LopGlyphCovers(16, 1.5));     // ring, top
    CHECK(lop::LopGlyphCovers(1.5, 16));     // ring, left
    CHECK(!lop::LopGlyphCovers(16, 3.5));    // inside the ring, above the letters
    CHECK(!lop::LopGlyphCovers(0.5, 0.5));   // plate corner, outside the ring
    CHECK(lop::LopGlyphCovers(8.5, 10));     // L stem
    CHECK(lop::LopGlyphCovers(10.5, 13.5));  // L foot
    CHECK(!lop::LopGlyphCovers(10.5, 9));    // beside the L
    CHECK(lop::LopGlyphCovers(13, 10));      // O left side
    CHECK(!lop::LopGlyphCovers(15, 10));     // O counter
    CHECK(lop::LopGlyphCovers(20, 14));      // P stem foot
    CHECK(!lop::LopGlyphCovers(21.5, 9));    // P counter
    CHECK(!lop::LopGlyphCovers(23, 13.5));   // under the P bowl
    CHECK(lop::LopGlyphCovers(12, 22));      // arrow shaft
    CHECK(lop::LopGlyphCovers(25, 18.5));    // arrow head
    CHECK(!lop::LopGlyphCovers(12, 19));     // between letters and arrow
    CHECK(!lop::LopGlyphCovers(16, 27));     // under the arrow
}
