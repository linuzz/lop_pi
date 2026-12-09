#include "lop.h"
#include "test_support.h"

#include <cmath>

// Methods 1-7, Miguens Vol. I pp. 122-127. The figures there carry no
// numbers, so each case is hand-built geometry mirroring its figure: own ship
// S is fixed, the objects are placed from S by rhumb course and distance, and
// the fix must come back to S within 0.01' (0.01 NM).

namespace {

constexpr double kTol = 0.01;  // NM
const lop::LatLon kShip{-22.95, -43.15};  // off Rio de Janeiro

double Miles(lop::LatLon a, lop::LatLon b) { return lop::RhumbInverse(a, b).distance_nm; }

lop::LatLon From(lop::LatLon at, double course, double nm) { return lop::RhumbDestination(at, course, nm); }

lop::Lop Bearing(lop::LatLon object, double bearing, double time_s = 0) {
    lop::Lop l;
    l.type = lop::LopType::Bearing;
    l.has_object = true;
    l.object = object;
    l.has_value = true;
    l.value = bearing;
    l.time_s = time_s;
    return l;
}

lop::Lop Range(lop::LatLon object, double nm, double time_s = 0) {
    lop::Lop l = Bearing(object, nm, time_s);
    l.type = lop::LopType::Range;
    return l;
}

lop::Lop Transit(lop::LatLon a, lop::LatLon b, double time_s = 0) {
    lop::Lop l;
    l.type = lop::LopType::Transit;
    l.has_object = true;
    l.object = a;
    l.has_object2 = true;
    l.object2 = b;
    l.time_s = time_s;
    return l;
}

void SingleLops() {
    // Method 1, bearing line (pp. 122-123): every traced point bears 040 to
    // the object.
    const lop::LatLon farol = From(kShip, 40, 6);
    for (const lop::LatLon& p : lop::LopTrace(Bearing(farol, 40), 10)) {
        if (Miles(p, farol) > 0.01) {
            CHECK_NEAR(lop::RhumbInverse(p, farol).course_deg, 40, 1e-6);
        }
    }
    CHECK(lop::LopTrace(Bearing(farol, 40), 10).size() > 2);
    // Method 2, range circle (p. 124): every traced point is 3.5 NM off.
    for (const lop::LatLon& p : lop::LopTrace(Range(farol, 3.5), 10)) {
        CHECK_NEAR(Miles(p, farol), 3.5, 0.005);
    }
    // Method 3, transit (pp. 122-123): every traced point is in line with the
    // two marks.
    const lop::LatLon front = From(kShip, 300, 2);
    const lop::LatLon rear = From(kShip, 300, 3);
    for (const lop::LatLon& p : lop::LopTrace(Transit(front, rear), 4)) {
        if (Miles(p, front) > 0.01) {
            const double c = lop::RhumbInverse(p, front).course_deg;
            CHECK(std::fabs(c - 300) < 1e-6 || std::fabs(c - 120) < 1e-6);
        }
    }
    // One LOP does not fix the ship (p. 157).
    CHECK(lop::FixFromLops({Bearing(farol, 40)}, kShip).status == lop::FixStatus::TooFewLops);
}

void ExpectFix(const std::vector<lop::Lop>& lops, lop::LatLon nearest_to, lop::LatLon want) {
    const lop::Fix fix = lop::FixFromLops(lops, nearest_to);
    CHECK(fix.status == lop::FixStatus::Ok);
    CHECK_NEAR(Miles(fix.at, want), 0, kTol);
}

void Pairs() {
    const lop::LatLon ep = From(kShip, 200, 0.8);
    // Method 4, two bearings (p. 126, Fig. 4.9): objects at 020 and 095.
    const lop::LatLon a = From(kShip, 20, 5);
    const lop::LatLon b = From(kShip, 95, 7);
    ExpectFix({Bearing(a, 20), Bearing(b, 95)}, ep, kShip);
    // Method 5, transit + bearing (p. 126, Fig. 4.10).
    ExpectFix({Transit(From(kShip, 300, 2), From(kShip, 300, 3)), Bearing(b, 95)}, ep, kShip);
    // Method 6, bearing + range of the same object (p. 127, Fig. 4.11): the
    // crossing beyond the object is dropped, even with the EP there.
    ExpectFix({Bearing(a, 20), Range(a, 5)}, From(kShip, 20, 9), kShip);
    // Method 7, bearing of A + range of B (p. 127, Fig. 4.12): of the two
    // crossings, the one nearest the EP.
    ExpectFix({Bearing(a, 20), Range(b, 7)}, ep, kShip);
    // Same order reversed, and with a radar tag (method 25 plots alike).
    lop::Lop radar = Range(b, 7);
    radar.source = lop::LopSource::Radar;
    ExpectFix({radar, Bearing(a, 20)}, ep, kShip);
}

void HandWorked() {
    // On the equator one minute of arc is one NM both ways. Object 1' N bears
    // 000, object 1' E bears 090: the fix is 0, 0.
    ExpectFix({Bearing({1.0 / 60, 0}, 0), Bearing({0, 1.0 / 60}, 90)}, {0.01, 0.01}, {0, 0});
    // Ranges 5 and 5 from objects 8' apart on the equator cross 4' along and
    // 3' either side (3-4-5); the EP to the north picks the north one.
    ExpectFix({Range({0, 0}, 5), Range({0, 8.0 / 60}, 5)}, {0.1, 0.07}, {3.0 / 60, 4.0 / 60});
    ExpectFix({Range({0, 0}, 5), Range({0, 8.0 / 60}, 5)}, {-0.1, 0.07}, {-3.0 / 60, 4.0 / 60});
    // Tangent circles: 4 + 6 = 10' apart, one point 4' along.
    ExpectFix({Range({0, 0}, 4), Range({0, 10.0 / 60}, 6)}, {0.5, 0}, {0, 4.0 / 60});
}

void EdgeCases() {
    const lop::LatLon a = From(kShip, 45, 5);
    const lop::LatLon b = From(kShip, 45.5, 9);
    // Under 1 degree apart: no fix.
    CHECK(lop::FixFromLops({Bearing(a, 45), Bearing(b, 45.5)}, kShip).status == lop::FixStatus::Parallel);
    // Circles that miss.
    CHECK(lop::FixFromLops({Range({0, 0}, 2), Range({0, 10.0 / 60}, 3)}, {0, 0}).status ==
          lop::FixStatus::NoCrossing);
    // Bearings that cross only behind the objects.
    CHECK(lop::FixFromLops({Bearing({0, 0}, 0), Bearing({0.1, 0.1}, 270)}, {0, 0}).status ==
          lop::FixStatus::NoCrossing);
    // Input checks.
    lop::Lop t = Transit(a, a);
    CHECK(lop::CheckLop(t) == lop::LopStatus::SameMarks);
    t.has_object2 = false;
    CHECK(lop::CheckLop(t) == lop::LopStatus::NeedsSecondMark);
    CHECK(lop::CheckLop(Bearing(a, 360)) == lop::LopStatus::BadValue);
    CHECK(lop::CheckLop(Range(a, 0)) == lop::LopStatus::BadValue);
    lop::Lop empty;
    CHECK(lop::CheckLop(empty) == lop::LopStatus::NeedsObject);
    empty.has_object = true;
    CHECK(lop::CheckLop(empty) == lop::LopStatus::NeedsValue);
    // An unfinished LOP is skipped; the fix uses the last two ready ones.
    const lop::LatLon c = From(kShip, 20, 5);
    const lop::LatLon d = From(kShip, 95, 7);
    ExpectFix({Bearing(c, 20), Bearing(d, 95), empty}, kShip, kShip);
    // Fix time = the later LOP time.
    const lop::Fix fix = lop::FixFromLops({Bearing(c, 20, 1000), Bearing(d, 95, 1060)}, kShip);
    CHECK_NEAR(fix.time_s, 1060, 1e-9);
    CHECK(fix.first == 0 && fix.second == 1);
    const lop::Fix skipped = lop::FixFromLops({Bearing(c, 20), empty, Bearing(d, 95)}, kShip);
    CHECK(skipped.first == 0 && skipped.second == 2);
}

void FarPlaces() {
    // Across the antimeridian and at 70 N.
    const lop::LatLon places[] = {{-17.5, 179.98}, {70.0, 20.0}, {-0.01, -0.01}};
    for (const lop::LatLon& s : places) {
        const lop::LatLon a = From(s, 60, 4);
        const lop::LatLon b = From(s, 130, 3);
        ExpectFix({Bearing(a, 60), Bearing(b, 130)}, s, s);
        ExpectFix({Bearing(a, 60), Range(b, 3)}, s, s);
        ExpectFix({Range(a, 4), Range(b, 3)}, s, s);
    }
}

void Clock() {
    int m = -1;
    CHECK(lop::ParseClock("14:32", m) && m == 14 * 60 + 32);
    CHECK(lop::ParseClock("9:05", m) && m == 9 * 60 + 5);
    CHECK(lop::ParseClock("1432", m) && m == 14 * 60 + 32);
    CHECK(lop::ParseClock(" 14.32 ", m) && m == 14 * 60 + 32);
    CHECK(lop::ParseClock("0000", m) && m == 0);
    CHECK(!lop::ParseClock("24:00", m));
    CHECK(!lop::ParseClock("12:60", m));
    CHECK(!lop::ParseClock("12:5", m));
    CHECK(!lop::ParseClock("12", m));
    CHECK(!lop::ParseClock("1:2:3", m));
    CHECK(!lop::ParseClock("ab", m));
    CHECK(!lop::ParseClock("", m));
}

}  // namespace

void RunLopTests() {
    Clock();
    SingleLops();
    Pairs();
    HandWorked();
    EdgeCases();
    FarPlaces();
}
