#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace lop {

struct DashPt {
    double x = 0;
    double y = 0;
};

// Most dashes one line gives, whatever its length.
constexpr std::size_t kMaxDashes = 2048;

// Cuts a pixel polyline into dashes, each a two-point line, for a canvas of
// `width` x `height` grown by `margin` on each side. The pattern runs on
// across the vertices; a dash over a vertex comes as two pieces. Needed
// because OpenGL ES 2 has no line stipple.
std::vector<std::array<DashPt, 2>> DashPolyline(const std::vector<DashPt>& line, double dash_px, double gap_px,
                                                double width, double height, double margin);

}  // namespace lop
