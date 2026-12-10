#include "current_fix.h"
#include "test_support.h"

namespace {

constexpr double kHalfHour = 1800.0;

// Fix `nm` miles from the EP along `course`.
lop::LatLon Away(lop::LatLon ep, double course, double nm) { return lop::RhumbDestination(ep, course, nm); }

void ZeroVector() {
    const lop::LatLon ep{-23.0, -43.0};
    const lop::CurrentFix c = lop::CurrentFromFix(ep, ep, kHalfHour, 0, 0);
    CHECK(c.status == lop::CurrentStatus::Ok);
    CHECK_NEAR(c.set_deg, 0.0, 1e-9);
    CHECK_NEAR(c.drift_kn, 0.0, 1e-9);
    CHECK_NEAR(c.run_s, kHalfHour, 1e-9);
}

void Cardinals() {
    // 1 NM in 30 min is 2 kn, set toward the fix.
    const lop::LatLon ep{-23.0, -43.0};
    const double courses[] = {0, 90, 180, 270};
    for (double course : courses) {
        const lop::CurrentFix c = lop::CurrentFromFix(ep, Away(ep, course, 1.0), kHalfHour, 0, 0);
        CHECK(c.status == lop::CurrentStatus::Ok);
        CHECK_NEAR(c.set_deg, course, 0.01);
        CHECK_NEAR(c.drift_kn, 2.0, 0.001);
    }
}

void TotalWithSetDriftInForce() {
    // Set 090 1 kn in force; the fix lies 0.5 NM north of the EP after 30 min,
    // a residual of 000 1 kn: total 045 1.414 kn.
    const lop::LatLon ep{-23.0, -43.0};
    const lop::CurrentFix c = lop::CurrentFromFix(ep, Away(ep, 0, 0.5), kHalfHour, 90, 1);
    CHECK(c.status == lop::CurrentStatus::Ok);
    CHECK_NEAR(c.set_deg, 45.0, 0.01);
    CHECK_NEAR(c.drift_kn, std::sqrt(2.0), 0.001);
    // Fix = EP: the set/drift in force was right, the total is that same value.
    const lop::CurrentFix same = lop::CurrentFromFix(ep, ep, kHalfHour, 90, 1);
    CHECK_NEAR(same.set_deg, 90.0, 1e-6);
    CHECK_NEAR(same.drift_kn, 1.0, 1e-9);
}

void Antimeridian() {
    // EP just west of 180, fix 1 NM east across it.
    const lop::LatLon ep{10.0, 179.999};
    const lop::LatLon fix = Away(ep, 90, 1.0);
    CHECK(fix.lon < 0);
    const lop::CurrentFix c = lop::CurrentFromFix(ep, fix, kHalfHour, 0, 0);
    CHECK_NEAR(c.set_deg, 90.0, 0.01);
    CHECK_NEAR(c.drift_kn, 2.0, 0.001);
}

void HighLatitude() {
    const lop::LatLon ep{70.0, 20.0};
    const lop::CurrentFix c = lop::CurrentFromFix(ep, Away(ep, 225, 1.5), kHalfHour, 0, 0);
    CHECK_NEAR(c.set_deg, 225.0, 0.01);
    CHECK_NEAR(c.drift_kn, 3.0, 0.001);
}

void NotOffered() {
    const lop::LatLon ep{-23.0, -43.0};
    // Run under 2 min: values shown, not offered.
    const lop::CurrentFix short_run = lop::CurrentFromFix(ep, Away(ep, 0, 0.01), 119.0, 0, 0);
    CHECK(short_run.status == lop::CurrentStatus::RunTooShort);
    CHECK_NEAR(short_run.drift_kn, 0.01 * 3600.0 / 119.0, 0.001);
    // 2 min exactly: offered (0.01 NM in 120 s is 0.3 kn).
    CHECK_NEAR(lop::kMinCurrentRunS, 120.0, 1e-9);
    const lop::CurrentFix two_min = lop::CurrentFromFix(ep, Away(ep, 0, 0.01), 120.0, 0, 0);
    CHECK(two_min.status == lop::CurrentStatus::Ok);
    CHECK_NEAR(two_min.drift_kn, 0.3, 0.001);
    // Drift above 10 kn: 6 NM in 30 min is 12 kn.
    const lop::CurrentFix fast = lop::CurrentFromFix(ep, Away(ep, 0, 6.0), kHalfHour, 0, 0);
    CHECK(fast.status == lop::CurrentStatus::DriftTooHigh);
    CHECK_NEAR(fast.drift_kn, 12.0, 0.001);
    // No run: fix before DR start, fix in the future, NaN.
    CHECK(lop::CurrentFromFix(ep, ep, 0, 0, 0).status == lop::CurrentStatus::NoRun);
    CHECK(lop::CurrentFromFix(ep, ep, -60, 0, 0).status == lop::CurrentStatus::NoRun);
    CHECK(lop::CurrentFromFix(ep, ep, std::nan(""), 0, 0).status == lop::CurrentStatus::NoRun);
}

}  // namespace

void RunCurrentFixTests() {
    ZeroVector();
    Cardinals();
    TotalWithSetDriftInForce();
    Antimeridian();
    HighLatitude();
    NotOffered();
}
