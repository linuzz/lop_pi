#include "dash_line.h"

#include <algorithm>
#include <cmath>

namespace lop {
namespace {

// A longer segment is not a real chart line, and has no pixel precision left.
constexpr double kMaxSegmentPx = 1e12;

// One Liang-Barsky edge: keeps the part [t0, t1] of the segment where
// p * t <= q. False when nothing is left.
bool ClipEdge(double p, double q, double& t0, double& t1) {
    if (p == 0) {
        return q >= 0;
    }
    const double t = q / p;
    if (p < 0) {
        t0 = std::max(t0, t);
    } else {
        t1 = std::min(t1, t);
    }
    return t0 < t1;
}

}  // namespace

std::vector<std::array<DashPt, 2>> DashPolyline(const std::vector<DashPt>& line, double dash_px, double gap_px,
                                                double width, double height, double margin) {
    std::vector<std::array<DashPt, 2>> out;
    const double period = dash_px + gap_px;
    if (!(dash_px > 0) || !(gap_px >= 0) || !std::isfinite(period)) {
        return out;
    }
    double phase = 0;  // where in the pattern the segment starts, [0, period)
    for (std::size_t i = 1; i < line.size(); ++i) {
        const DashPt a = line[i - 1];
        const DashPt b = line[i];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double length = std::hypot(dx, dy);
        if (!(length > 0) || !(length <= kMaxSegmentPx)) {
            continue;  // also skips non-finite points
        }
        double t0 = 0;
        double t1 = 1;
        if (ClipEdge(-dx, a.x + margin, t0, t1) && ClipEdge(dx, width + margin - a.x, t0, t1) &&
            ClipEdge(-dy, a.y + margin, t0, t1) && ClipEdge(dy, height + margin - a.y, t0, t1)) {
            // Distances along the pattern; the first dash comes from a
            // division, so off-screen length costs no loop.
            const double from = phase + t0 * length;
            const double to = phase + t1 * length;
            for (double k = std::floor(from / period); k * period < to; k += 1) {
                const double start = std::max(k * period, from);
                const double end = std::min(k * period + dash_px, to);
                if (end <= start) {
                    continue;  // only the gap is in view
                }
                const double s = (start - phase) / length;
                const double e = (end - phase) / length;
                out.push_back({DashPt{a.x + s * dx, a.y + s * dy}, DashPt{a.x + e * dx, a.y + e * dy}});
                if (out.size() >= kMaxDashes) {
                    return out;
                }
            }
        }
        phase = std::fmod(phase + length, period);
    }
    return out;
}

}  // namespace lop
