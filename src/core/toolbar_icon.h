#pragma once

#include <string>

namespace lop {

// Toolbar icon in the NavTools brand: an opaque 34x34 plate under the
// "LOP" letters, filled shapes only (nanosvg on wxWidgets 3.2 and the
// Android build draw it the same way). Letter strokes are 2.5 units wide,
// cap height 11.1-20.9 like the NavTools "ERBL" icon, so both match at 16 px.
// Holes use fill-rule="evenodd".
extern const char kLopGlyphPath[];

// Plate and glyph colours per state, as in NavTools:
// normal #282828 / #B4B4B4, rollover #282828 / #FFFFFF,
// toggled #898989 / #FFFFFF. Dusk and night only darken the plate.
std::string LopIconSvg(const char* plate, const char* glyph);

// True where the glyph covers the point (x, y) of the 32x32 view box: the
// same shapes as kLopGlyphPath, for the Plugin Manager bitmap drawn without
// an SVG renderer.
bool LopGlyphCovers(double x, double y);

}  // namespace lop
