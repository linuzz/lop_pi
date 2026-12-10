#include "current_fix.h"

#include <cmath>

namespace lop {
namespace {

constexpr double kDeg = kPi / 180.0;

}  // namespace

CurrentFix CurrentFromFix(LatLon ep, LatLon fix, double run_s, double set_deg, double drift_kn) {
    CurrentFix out;
    if (!std::isfinite(run_s) || !(run_s > 0)) {
        return out;  // NoRun
    }
    out.run_s = run_s;
    // Residual current: EP->fix over the run (rhumb line, so it holds across
    // the antimeridian and at high latitude).
    const RhumbLeg leg = RhumbInverse(ep, fix);
    const double hours = run_s / 3600.0;
    const double north = leg.distance_nm * std::cos(leg.course_deg * kDeg) / hours +
                         drift_kn * std::cos(set_deg * kDeg);
    const double east = leg.distance_nm * std::sin(leg.course_deg * kDeg) / hours +
                        drift_kn * std::sin(set_deg * kDeg);
    out.drift_kn = std::hypot(north, east);
    out.set_deg = out.drift_kn > 1e-9 ? NormalizeBearing(std::atan2(east, north) / kDeg) : 0.0;
    if (run_s < kMinCurrentRunS) {
        out.status = CurrentStatus::RunTooShort;
    } else if (!ValidDrift(out.drift_kn)) {
        out.status = CurrentStatus::DriftTooHigh;
    } else {
        out.status = CurrentStatus::Ok;
    }
    return out;
}

}  // namespace lop
