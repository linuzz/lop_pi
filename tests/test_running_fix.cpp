#include "dash_line.h"
#include "running_fix.h"
#include "test_support.h"

#include <array>
#include <cmath>
#include <vector>

// Methods 10-11, Miguens Vol. I PDF pp. 174-178, printed pp. 172-176. As in
// test_lop.cpp, each case is hand-built geometry mirroring its figure: own
// ship S1 at t1 runs to S2 at t2, the objects are placed from S1, and the fix
// must come back to S2 within 0.01 NM.

namespace {

constexpr double kTol = 0.01;  // NM
const lop::LatLon kShip{-22.95, -43.15};  // off Rio de Janeiro

double Miles(lop::LatLon a, lop::LatLon b) { return lop::RhumbInverse(a, b).distance_nm; }

lop::LatLon From(lop::LatLon at, double course, double nm) { return lop::RhumbDestination(at, course, nm); }

lop::Lop Bearing(lop::LatLon object, double bearing, double time_s) {
    lop::Lop l;
    l.type = lop::LopType::Bearing;
    l.has_object = true;
    l.object = object;
    l.has_value = true;
    l.value = bearing;
    l.time_s = time_s;
    return l;
}

// The bearing of `object` as seen from `ship`.
lop::Lop Sight(lop::LatLon ship, lop::LatLon object, double time_s) {
    return Bearing(object, lop::RhumbInverse(ship, object).course_deg, time_s);
}

lop::Lop Range(lop::LatLon object, double nm, double time_s) {
    lop::Lop l = Bearing(object, nm, time_s);
    l.type = lop::LopType::Range;
    return l;
}

lop::Lop Transit(lop::LatLon a, lop::LatLon b, double time_s) {
    lop::Lop l;
    l.type = lop::LopType::Transit;
    l.has_object = true;
    l.object = a;
    l.has_object2 = true;
    l.object2 = b;
    l.time_s = time_s;
    return l;
}

// The running fix must be at `ship`, at the time of the latest LOP.
void CheckFixAt(const lop::LopTransfer& t, lop::LatLon ship, double time_s) {
    CHECK(t.status == lop::TransferStatus::Ok);
    CHECK_NEAR(t.time_s, time_s, 1e-9);
    const lop::Fix fix = lop::FixFromLops(t.lops, ship, {0, 10});
    CHECK(fix.status == lop::FixStatus::Ok);
    CHECK_NEAR(Miles(fix.at, ship), 0, kTol);
    CHECK_NEAR(fix.time_s, time_s, 1e-9);
}

void MotionLegs() {
    // T1: nothing recorded, so the fallback vector runs the whole hour.
    lop::MotionLog empty;
    CHECK_NEAR(Miles(empty.Advance(kShip, 0, 3600, {90, 10}), From(kShip, 90, 10)), 0, kTol);
    CHECK_NEAR(empty.DistanceRun(0, 3600, {90, 10}), 10, 1e-9);
    CHECK_NEAR(Miles(empty.Advance(kShip, 3600, 3600, {90, 10}), kShip), 0, 1e-9);
    CHECK_NEAR(empty.DistanceRun(3600, 0, {90, 10}), 0, 1e-9);

    // T2: a course change on the way (Fig. 6.4).
    lop::MotionLog turn;
    turn.Record(0, {0, 6}, true);
    turn.Record(1800, {90, 6}, true);
    CHECK_NEAR(Miles(turn.Advance(kShip, 0, 3600, {}), From(From(kShip, 0, 3), 90, 3)), 0, kTol);
    CHECK_NEAR(turn.DistanceRun(0, 3600, {}), 6, 1e-9);
    // Only the part of each leg inside the interval counts.
    CHECK_NEAR(Miles(turn.Advance(kShip, 900, 2700, {}), From(From(kShip, 0, 1.5), 90, 1.5)), 0, kTol);

    // T3: DR starts on the way; before that the fallback applies.
    lop::MotionLog late;
    late.Record(0, {45, 99}, false);
    late.Record(600, {0, 12}, true);
    CHECK_NEAR(Miles(late.Advance(kShip, 0, 1200, {90, 6}), From(From(kShip, 90, 1), 0, 2)), 0, kTol);
    CHECK_NEAR(late.DistanceRun(0, 1200, {90, 6}), 3, 1e-9);
}

void MotionLogBounds() {
    // T4: the history stays bounded, at one sample a second and faster.
    lop::MotionLog log;
    for (int i = 0; i < 30000; ++i) {
        log.Record(i, {i % 2 ? 0.0 : 90.0, 10}, true);
    }
    CHECK(log.size() <= lop::kMotionMaxSamples);
    CHECK(log.size() <= static_cast<std::size_t>(lop::kMotionKeepS) + 2);
    log.Record(29999 - 10, {0, 10}, true);  // the clock went back
    CHECK(log.size() == 1);

    lop::MotionLog fast;
    for (int i = 0; i < 25100; ++i) {
        fast.Record(i * 0.25, {i % 2 ? 0.0 : 90.0, 10}, true);
    }
    CHECK(fast.size() == lop::kMotionMaxSamples);

    // The sample in force at the start of the window stays.
    lop::MotionLog old;
    old.Record(0, {0, 6}, true);
    old.Record(25000, {90, 6}, true);
    CHECK(old.size() == 2);
    old.Record(25000 + lop::kMotionKeepS, {180, 6}, true);
    CHECK(old.size() == 2);

    // Equal vectors are one sample, across north too.
    lop::MotionLog steady;
    steady.Record(0, {359.8, 6}, true);
    steady.Record(1, {0.1, 6.02}, true);
    CHECK(steady.size() == 1);
    // A small step back corrects the last vector.
    steady.Record(10, {90, 6}, true);
    steady.Record(8, {180, 6}, true);
    CHECK(steady.size() == 2);
    CHECK_NEAR(Miles(steady.Advance(kShip, 10, 610, {}), From(kShip, 180, 1)), 0, kTol);

    // Bad input is no motion, never a NaN position.
    lop::MotionLog bad;
    bad.Record(0, {NAN, 6}, true);
    bad.Record(NAN, {0, 6}, true);
    CHECK(bad.size() == 1);
    CHECK_NEAR(bad.DistanceRun(0, 3600, {0, 6}), 0, 1e-9);
    CHECK_NEAR(bad.DistanceRun(-3600, 0, {0, NAN}), 0, 1e-9);
}

void SameObject() {
    // T5: method 10, two bearings to one object 30 min apart (Figs. 6.1-6.3).
    const lop::GroundVector ground{0, 10};
    const lop::LatLon s2 = From(kShip, 0, 5);
    const lop::LatLon farol = From(kShip, 45, 6);
    const lop::MotionLog none;
    const lop::LopTransfer t =
        lop::TransferLops({Sight(kShip, farol, 0), Sight(s2, farol, 1800)}, none, ground);
    CheckFixAt(t, s2, 1800);
    CHECK_NEAR(t.interval_s, 1800, 1e-9);
    CHECK(!t.long_interval);
    CHECK_NEAR(t.run_nm, 5, 1e-9);
    CHECK(t.moved == std::vector<int>{0});

    // T8: the same with a current (Fig. 6.5).
    const lop::GroundVector set = lop::GroundTrack({0, 10, 90, 2});
    const lop::LatLon drifted = From(kShip, set.cog_deg, set.sog_kn * 0.5);
    CheckFixAt(lop::TransferLops({Sight(kShip, farol, 0), Sight(drifted, farol, 1800)}, none, set), drifted,
               1800);

    // T6: one minute apart. The same object, tapped twice, is a running fix;
    // two objects are a simultaneous one.
    const lop::LatLon near_tap = From(farol, 90, 0.04);
    const lop::LatLon other = From(farol, 90, 0.2);
    CHECK(lop::TransferLops({Bearing(farol, 45, 0), Bearing(near_tap, 46, 60)}, none, ground).status ==
          lop::TransferStatus::Ok);
    const lop::LopTransfer apart =
        lop::TransferLops({Bearing(farol, 45, 0), Bearing(other, 46, 60)}, none, ground);
    CHECK(apart.status == lop::TransferStatus::None);
    CHECK(apart.moved.empty());
    // The same time is never a running fix.
    CHECK(lop::TransferLops({Bearing(farol, 45, 60), Bearing(farol, 46, 60)}, none, ground).status ==
          lop::TransferStatus::None);
}

void DifferentObjects() {
    const lop::GroundVector ground{0, 10};
    const lop::MotionLog none;
    const lop::LatLon s2 = From(kShip, 0, 5);
    const lop::LatLon a = From(kShip, 60, 4);
    const lop::LatLon b = From(s2, 320, 4);
    const lop::LatLon c = From(s2, 200, 5);

    // T7: the limit between simultaneous and running.
    CHECK(lop::TransferLops({Sight(kShip, a, 0), Sight(s2, b, 119)}, none, ground).status ==
          lop::TransferStatus::None);
    CHECK(lop::TransferLops({Sight(kShip, a, 0), Sight(s2, b, 120)}, none, ground).status ==
          lop::TransferStatus::Ok);

    // T9: a range (Fig. 6.2) and a transit are transferred too.
    CheckFixAt(lop::TransferLops({Range(From(kShip, 90, 4), 4, 0), Sight(s2, From(s2, 100, 3), 1800)}, none,
                                 ground),
               s2, 1800);
    const lop::Lop transit = Transit(From(kShip, 20, 3), From(kShip, 20, 6), 0);
    const lop::LopTransfer moved = lop::TransferLops({transit, Sight(s2, b, 1800)}, none, ground);
    CheckFixAt(moved, s2, 1800);
    CHECK_NEAR(Miles(moved.lops[0].object, transit.object), 5, kTol);
    CHECK_NEAR(Miles(moved.lops[0].object2, transit.object2), 5, kTol);

    // T10: method 11 with three LOPs, only one of them earlier, and a course
    // change on the way (Figs. 6.6-6.7).
    lop::MotionLog log;
    log.Record(0, {0, 6}, true);
    log.Record(900, {90, 6}, true);
    const lop::LatLon turned = From(From(kShip, 0, 1.5), 90, 1.5);
    const std::vector<lop::Lop> three{Sight(kShip, a, 0), Sight(turned, b, 1800), Sight(turned, c, 1800)};
    const lop::LopTransfer t = lop::TransferLops(three, log, {});
    CheckFixAt(t, turned, 1800);
    CHECK(t.moved == std::vector<int>{0});
    // A small bearing error opens the triangle of uncertainty.
    std::vector<lop::Lop> off = three;
    off[0].value += 0.3;
    const lop::Fix fix = lop::FixFromLops(lop::TransferLops(off, log, {}).lops, turned);
    CHECK(fix.status == lop::FixStatus::Ok);
    CHECK(fix.has_triangle);
    CHECK(lop::NearestTriangleVertex(fix, a) >= 0);

    // T11: the rows may be in any order, and an unfinished LOP is skipped.
    lop::Lop unfinished;
    unfinished.time_s = 5000;
    const lop::LopTransfer reversed =
        lop::TransferLops({Sight(s2, b, 1800), Sight(kShip, a, 0), unfinished}, none, ground);
    CheckFixAt(reversed, s2, 1800);
    CHECK(reversed.moved == std::vector<int>{1});
    CHECK(reversed.lops.size() == 3);
    CHECK(lop::TransferLops({Sight(kShip, a, 0), unfinished}, none, ground).status ==
          lop::TransferStatus::None);

    // T15: the transferred line may come out parallel to the later one.
    const lop::LopTransfer parallel =
        lop::TransferLops({Bearing(a, 45, 0), Bearing(b, 45, 1800)}, none, ground);
    CHECK(parallel.status == lop::TransferStatus::Ok);
    CHECK(lop::FixFromLops(parallel.lops, s2).status == lop::FixStatus::Parallel);
}

void EdgesOfTheChart() {
    const lop::MotionLog none;
    // T12: across 180 degrees.
    const lop::LatLon west{10, 179.95};
    const lop::LatLon over = From(west, 90, 6);
    CHECK(over.lon < 0);
    CheckFixAt(lop::TransferLops({Sight(west, From(west, 20, 4), 0), Sight(over, From(over, 290, 4), 2160)}, none,
                                 {90, 10}),
               over, 2160);
    // At 70 north.
    const lop::LatLon north{70, 20};
    const lop::LatLon run = From(north, 90, 2);
    CheckFixAt(lop::TransferLops({Sight(north, From(north, 30, 2), 0), Sight(run, From(run, 300, 2), 720)}, none,
                                 {90, 10}),
               run, 720);
}

void Warnings() {
    const lop::MotionLog none;
    const lop::LatLon a = From(kShip, 60, 4);
    const lop::LatLon b = From(kShip, 320, 4);
    const auto after = [&](double seconds, lop::GroundVector ground) {
        return lop::TransferLops({Bearing(a, 60, 0), Bearing(b, 320, seconds)}, none, ground);
    };
    // T13: low accuracy above 30 min, without blocking the fix.
    CHECK(!after(1800, {0, 10}).long_interval);
    CHECK(after(1860, {0, 10}).long_interval);
    const lop::LopTransfer hours = after(5 * 3600, {0, 10});
    CHECK(hours.status == lop::TransferStatus::Ok);
    CHECK(hours.long_interval);

    // T14: no speed, no run.
    const lop::LopTransfer still = after(600, {});
    CHECK(still.status == lop::TransferStatus::NoMotion);
    CHECK(still.moved.empty());
    CHECK_NEAR(still.run_nm, 0, 1e-9);
    CHECK_NEAR(Miles(still.lops[0].object, a), 0, 1e-9);
    CHECK_NEAR(still.lops[0].time_s, 0, 1e-9);

    // T18: DR ran with no speed. Still no run; then a speed typed after the
    // LOPs stands for the whole interval.
    lop::MotionLog stopped;
    stopped.Record(0, {}, true);
    const lop::LatLon s2 = From(kShip, 0, 5);
    const std::vector<lop::Lop> two{Sight(kShip, a, 0), Sight(s2, From(s2, 320, 4), 1800)};
    CHECK(lop::TransferLops(two, stopped, {}).status == lop::TransferStatus::NoMotion);
    stopped.Record(2000, {0, 10}, true);
    CheckFixAt(lop::TransferLops(two, stopped, {0, 10}), s2, 1800);
    // A recorded run is kept, whatever the motion now.
    lop::MotionLog ran;
    ran.Record(0, {0, 10}, true);
    ran.Record(2000, {90, 20}, true);
    CheckFixAt(lop::TransferLops(two, ran, {90, 20}), s2, 1800);

    // T19: the ship ran for only a part of the interval, then stopped: the
    // run reported is the recorded one.
    lop::MotionLog part;
    part.Record(0, {}, true);
    part.Record(1500, {0, 12}, true);
    part.Record(1620, {}, true);
    const lop::LopTransfer little = lop::TransferLops(two, part, {});
    CHECK(little.status == lop::TransferStatus::Ok);
    CHECK_NEAR(little.run_nm, 0.4, 1e-9);
}

double DashLength(const std::array<lop::DashPt, 2>& dash) {
    return std::hypot(dash[1].x - dash[0].x, dash[1].y - dash[0].y);
}

void Dashes() {
    // T16: the transferred LOP's dashes.
    const auto plain = lop::DashPolyline({{0, 10}, {160, 10}}, 12, 8, 200, 100, 0);
    CHECK(plain.size() == 8);
    for (const auto& dash : plain) {
        CHECK_NEAR(DashLength(dash), 12, 1e-9);
    }
    // The pattern runs on across a vertex: the dash 40-52 comes in two.
    const auto bent = lop::DashPolyline({{0, 10}, {45, 10}, {45, 55}}, 12, 8, 200, 100, 0);
    CHECK(bent.size() == 6);
    if (bent.size() == 6) {
        CHECK_NEAR(DashLength(bent[2]) + DashLength(bent[3]), 12, 1e-9);
    }
    // Off-screen length gives no dashes.
    const auto far_out = lop::DashPolyline({{-1e5, 10}, {1e5, 10}}, 12, 8, 100, 100, 0);
    CHECK(!far_out.empty());
    CHECK(far_out.size() <= 7);
    for (const auto& dash : far_out) {
        for (const lop::DashPt& p : dash) {
            CHECK(p.x >= -1e-6 && p.x <= 100 + 1e-6);
            CHECK_NEAR(p.y, 10, 1e-6);
        }
    }
    CHECK(lop::DashPolyline({{-50, -50}, {200, -50}}, 12, 8, 100, 100, 0).empty());
    CHECK(lop::DashPolyline({{0, 10}, {1e6, 10}}, 1, 1, 1e6, 100, 0).size() == lop::kMaxDashes);
    // No dash goes over a point off the projection.
    const auto broken = lop::DashPolyline({{0, 10}, {20, 10}, {NAN, NAN}, {60, 10}, {80, 10}}, 12, 8, 100, 100, 0);
    CHECK(broken.size() == 2);
    for (const auto& dash : broken) {
        CHECK(dash[1].x <= 20 || dash[0].x >= 60);
    }
    CHECK(lop::DashPolyline({{0, 10}, {160, 10}}, 0, 8, 200, 100, 0).empty());
    CHECK(lop::DashPolyline({}, 12, 8, 200, 100, 0).empty());
}

}  // namespace

void RunRunningFixTests() {
    Dashes();
    MotionLegs();
    MotionLogBounds();
    SameObject();
    DifferentObjects();
    EdgesOfTheChart();
    Warnings();
}
