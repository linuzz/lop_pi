#pragma once

#include "dr.h"

namespace lop {

// Fixes are taken every 10 to 30 minutes (Miguens Vol. I p. 136): a shorter
// run gives a current too sensitive to the fix's own error to offer to DR.
constexpr double kMinCurrentRunS = 600.0;

enum class CurrentStatus {
    Ok,            // offered to DR
    NoRun,         // run not positive or not a number: nothing to show
    RunTooShort,   // shown, not offered
    DriftTooHigh,  // shown, not offered (drift above kMaxDriftKn)
};

struct CurrentFix {
    CurrentStatus status = CurrentStatus::NoRun;
    double set_deg = 0;   // total current, [0, 360)
    double drift_kn = 0;
    double run_s = 0;
};

// Current from a fix compared with the EP for the same time ("Confronto do
// Ponto Observado e do Ponto Estimado", Miguens Vol. I pp. 135-136; current
// triangle pp. 159-165). The EP already holds the set/drift in force over the
// run, so the EP->fix vector divided by the run is what that set/drift missed;
// the result is their sum, the total current that replaces the typed one.
// With set/drift 0 it is the EP->fix vector itself.
CurrentFix CurrentFromFix(LatLon ep, LatLon fix, double run_s, double set_deg, double drift_kn);

}  // namespace lop
