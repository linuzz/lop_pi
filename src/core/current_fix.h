#pragma once

#include "dr.h"

namespace lop {

// Miguens Vol. I p. 136 advises fixes every 10 to 30 minutes. The owner
// chose 2 min (0.3.1) for faster checks: a short run makes the current
// sensitive to the fix's own error (0.05 NM in 2 min = 1.5 kn).
constexpr double kMinCurrentRunS = 120.0;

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
