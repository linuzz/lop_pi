#pragma once

#include <string>

namespace lop {

// Toolbar icon: the IMO MSC.1/Circ.1609 "Line of Position" (LOP) icon, a
// circle with "LOP" and a rising arrow, in the NavTools colours on an
// opaque 34x34 plate. Filled shapes only (nanosvg on wxWidgets 3.2 and the
// Android build draw it the same way); holes use fill-rule="evenodd".
extern const char kLopGlyphPath[];

// Plate and glyph colours per state, as in NavTools:
// normal #282828 / #B4B4B4, rollover #282828 / #FFFFFF,
// toggled #898989 / #FFFFFF. Dusk and night only darken the plate.
std::string LopIconSvg(const char* plate, const char* glyph);

// True where the glyph covers the point (x, y) of the 32x32 view box: the
// same shapes as kLopGlyphPath, for the Plugin Manager bitmap drawn without
// an SVG renderer.
bool LopGlyphCovers(double x, double y);

// Panel buttons for lines of position, same plate and glyph rules:
// B (bearing: a line to an object), R (range: a circle round an object),
// T (transit: two marks in line above the line), Fix (the fix mark: record
// the fix; with Override GPS, own ship goes there too).
enum class LopButton { Bearing = 0, Range = 1, Transit = 2, Fix = 3 };
const char* LopButtonPath(LopButton which);
std::string LopButtonSvg(LopButton which, const char* plate, const char* glyph);

// The manual fix symbol for the chart mark: a dot in a circle (plotting
// convention; neither INT 1 nor MSC.1/Circ.1609 has one), no plate, so the
// chart shows around it. Same nanosvg rules.
extern const char kFixMarkPath[];
std::string FixMarkSvg(const char* colour);

}  // namespace lop
