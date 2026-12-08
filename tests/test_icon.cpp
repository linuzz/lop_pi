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
    // The shipped SVGs are the same drawing as the one written at run time.
    CHECK(ReadData("toolbar.svg") == normal);
    CHECK(ReadData("toolbar_rollover.svg") == lop::LopIconSvg("#282828", "#FFFFFF"));
    CHECK(ReadData("toolbar_toggled.svg") == lop::LopIconSvg("#898989", "#FFFFFF"));
    // The bitmap shapes match the path: stems in, counters and gaps out.
    CHECK(lop::LopGlyphCovers(4, 15));       // L stem
    CHECK(lop::LopGlyphCovers(8, 19.5));     // L foot
    CHECK(!lop::LopGlyphCovers(8, 15));      // beside the L
    CHECK(lop::LopGlyphCovers(12.5, 15));    // O left side
    CHECK(!lop::LopGlyphCovers(15.5, 16));   // O counter
    CHECK(lop::LopGlyphCovers(22.5, 20));    // P stem foot
    CHECK(!lop::LopGlyphCovers(25, 14.5));   // P counter
    CHECK(!lop::LopGlyphCovers(27, 19));     // under the P bowl
    CHECK(!lop::LopGlyphCovers(16, 5));      // above the letters
}
