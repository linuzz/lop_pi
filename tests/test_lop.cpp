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

void ThreeBearings() {
    // Method 8, three bearings (Miguens Vol. I PDF pp. 127-128, 142): exact
    // crossing has no triangle of uncertainty.
    const lop::LatLon a = From(kShip, 10, 5);
    const lop::LatLon b = From(kShip, 80, 6);
    const lop::LatLon c = From(kShip, 145, 4);
    const lop::Fix exact = lop::FixFromLops({Bearing(a, 10), Bearing(b, 80), Bearing(c, 145)}, kShip);
    CHECK(exact.status == lop::FixStatus::Ok);
    CHECK_NEAR(Miles(exact.at, kShip), 0, kTol);
    CHECK(exact.first == 0 && exact.second == 1 && exact.third == 2);
    CHECK(!exact.has_triangle);
    CHECK(!exact.large_triangle);
    CHECK(!exact.poor_cut);
    CHECK(lop::NearestTriangleVertex(exact, kShip) == -1);

    // Small triangle of uncertainty (<= 0.5 NM): centroid returned, no large warning.
    const lop::Fix small = lop::FixFromLops({Bearing(a, 10), Bearing(b, 80), Bearing(c, 148)}, kShip);
    CHECK(small.status == lop::FixStatus::Ok);
    CHECK(small.has_triangle);
    CHECK(!small.large_triangle);
    CHECK(small.triangle_size_nm > 0.05 && small.triangle_size_nm <= lop::kLargeTriangleNm);
    for (int i = 0; i < 3; ++i) {
        const lop::LatLon danger = From(small.triangle_vertices[i], 45, 0.01);
        CHECK(lop::NearestTriangleVertex(small, danger) == i);
    }

    // Large triangle (> 0.5 NM) triggers large_triangle flag.
    const lop::Fix large = lop::FixFromLops({Bearing(a, 10), Bearing(b, 80), Bearing(c, 154)}, kShip);
    CHECK(large.status == lop::FixStatus::Ok);
    CHECK(large.has_triangle);
    CHECK(large.large_triangle);
    CHECK(large.triangle_size_nm > lop::kLargeTriangleNm);

    // Mixed 3 LOPs: B+B+R and T+B+B.
    ExpectFix({Bearing(a, 10), Bearing(b, 80), Range(c, 4)}, kShip, kShip);
    ExpectFix({Transit(From(kShip, 300, 2), From(kShip, 300, 3)), Bearing(a, 10), Bearing(b, 80)}, kShip, kShip);

    // More than 3 ready LOPs uses the last 3 ready ones.
    const lop::LatLon d = From(kShip, 210, 5);
    const lop::LatLon e = From(kShip, 280, 6);
    const lop::Fix five = lop::FixFromLops(
        {Bearing(d, 210), Bearing(e, 280), Bearing(a, 10), Bearing(b, 80), Bearing(c, 145)}, kShip);
    CHECK(five.status == lop::FixStatus::Ok);
    CHECK(five.first == 2 && five.second == 3 && five.third == 4);

    // Unfinished 3rd LOP is skipped; 2 ready LOPs still fix.
    lop::Lop empty;
    const lop::Fix two_ready = lop::FixFromLops({Bearing(a, 10), Bearing(b, 80), empty}, kShip);
    CHECK(two_ready.status == lop::FixStatus::Ok);
    CHECK(two_ready.third == -1);

    // Parallel 3rd bearing fails with Parallel.
    const lop::Fix par = lop::FixFromLops({Bearing(a, 10), Bearing(b, 80), Bearing(From(kShip, 190, 4), 10)}, kShip);
    CHECK(par.status == lop::FixStatus::Parallel);

    // Poor cut (< 30 deg or > 150 deg) sets poor_cut on 2-LOP and 3-LOP fixes.
    const lop::Fix sharp2 = lop::FixFromLops({Bearing(a, 10), Bearing(From(kShip, 30, 5), 30)}, kShip);
    CHECK(sharp2.status == lop::FixStatus::Ok && sharp2.poor_cut && sharp2.min_cut_deg < lop::kPoorCutDeg);
    const lop::Fix obtuse2 = lop::FixFromLops({Bearing(a, 10), Bearing(From(kShip, 175, 5), 175)}, kShip);
    CHECK(obtuse2.status == lop::FixStatus::Ok && obtuse2.poor_cut && obtuse2.min_cut_deg < lop::kPoorCutDeg);
    const lop::Fix sharp3 =
        lop::FixFromLops({Bearing(a, 10), Bearing(From(kShip, 30, 5), 30), Bearing(c, 145)}, kShip);
    CHECK(sharp3.status == lop::FixStatus::Ok && sharp3.poor_cut && sharp3.min_cut_deg < lop::kPoorCutDeg);

    // NearestTriangleVertex at antimeridian and 70 N.
    for (const lop::LatLon& s : {lop::LatLon{-17.5, 179.98}, lop::LatLon{70.0, 20.0}}) {
        const lop::Fix f = lop::FixFromLops(
            {Bearing(From(s, 10, 5), 10), Bearing(From(s, 80, 6), 80), Bearing(From(s, 145, 4), 148)}, s);
        CHECK(f.status == lop::FixStatus::Ok && f.has_triangle);
        for (int i = 0; i < 3; ++i) {
            CHECK(lop::NearestTriangleVertex(f, f.triangle_vertices[i]) == i);
        }
    }
}

void ThreeRanges() {
    // Method 9, two or three ranges (Miguens Vol. I PDF pp. 124, 127-128).
    const lop::LatLon a = From(kShip, 0, 4);
    const lop::LatLon b = From(kShip, 90, 4);
    const lop::LatLon c = From(kShip, 225, 5);
    const lop::LatLon false_cross = From(kShip, 45, 4.0 * std::sqrt(2.0));

    // With 2 ranges and EP right on the false crossing, EP picks false_cross.
    ExpectFix({Range(a, 4), Range(b, 4)}, false_cross, false_cross);
    // Adding the 3rd range resolves ambiguity even when EP sits on false_cross.
    ExpectFix({Range(a, 4), Range(b, 4), Range(c, 5)}, false_cross, kShip);

    // Slightly perturbed 3rd range produces a small triangle near kShip.
    const lop::Fix tri = lop::FixFromLops({Range(a, 4), Range(b, 4), Range(c, 5.15)}, false_cross);
    CHECK(tri.status == lop::FixStatus::Ok && tri.has_triangle);
    CHECK(Miles(tri.at, kShip) < 0.3);

    // Collinear 3-range centres produce two symmetric zero-diameter crossings; EP breaks the tie.
    const lop::LatLon base = From(kShip, 0, 3.0);
    const lop::LatLon mirror = From(base, 0, 3.0);
    const std::vector<lop::Lop> collinear = {
        Range(base, 3.0), Range(From(base, 90, 4.0), 5.0), Range(From(base, 270, 4.0), 5.0)};
    ExpectFix(collinear, From(kShip, 180, 0.5), kShip);
    ExpectFix(collinear, From(mirror, 0, 0.5), mirror);

    // Non-crossing 3rd range yields NoCrossing.
    const lop::Fix no_cross = lop::FixFromLops({Range(a, 4), Range(b, 4), Range(c, 0.5)}, kShip);
    CHECK(no_cross.status == lop::FixStatus::NoCrossing);

    // Antimeridian and 70 N.
    for (const lop::LatLon& s : {lop::LatLon{-17.5, 179.98}, lop::LatLon{70.0, 20.0}}) {
        ExpectFix({Range(From(s, 0, 4), 4), Range(From(s, 90, 4), 4), Range(From(s, 225, 5), 5)}, s, s);
    }
}

void FastestLopFixTime() {
    // Miguens Vol. I PDF pp. 143-144 (printed pp. 141-142): fix time is the
    // fastest-changing LOP when moving.
    const lop::GroundVector north{0.0, 10.0};
    const lop::LatLon beam = From(kShip, 90, 5);
    const lop::LatLon bow = From(kShip, 10, 5);

    // Beam bearing (fastest) at t=1000 beats bow bearing at t=1060.
    const lop::Fix bb = lop::FixFromLops({Bearing(beam, 90, 1000), Bearing(bow, 10, 1060)}, kShip, north);
    CHECK(bb.status == lop::FixStatus::Ok);
    CHECK_NEAR(bb.time_s, 1000, 1e-9);

    // Beam transit at t=1000 beats near-bow transit at t=1060.
    const lop::Fix tt = lop::FixFromLops(
        {Transit(From(kShip, 90, 2), From(kShip, 90, 3), 1000),
         Transit(From(kShip, 5, 2), From(kShip, 5, 3), 1060)},
        kShip, north);
    CHECK(tt.status == lop::FixStatus::Ok);
    CHECK_NEAR(tt.time_s, 1000, 1e-9);

    // Bow range at t=1000 beats near-beam range at t=1060.
    const lop::Fix rr = lop::FixFromLops(
        {Range(From(kShip, 0, 4), 4, 1000), Range(From(kShip, 80, 4), 4, 1060)}, kShip, north);
    CHECK(rr.status == lop::FixStatus::Ok);
    CHECK_NEAR(rr.time_s, 1000, 1e-9);

    // Mixed bearing + range at 030 deg: range rate 10*cos(30) > bearing rate 10*sin(30).
    const lop::LatLon obj30 = From(kShip, 30, 4);
    const lop::Fix br = lop::FixFromLops({Bearing(obj30, 30, 1000), Range(obj30, 4, 1060)}, kShip, north);
    CHECK(br.status == lop::FixStatus::Ok);
    CHECK_NEAR(br.time_s, 1060, 1e-9);

    // 3-LOP simultaneous fix picks fastest of all three.
    const lop::Fix tri = lop::FixFromLops(
        {Bearing(bow, 10, 1000), Bearing(From(kShip, 85, 6), 85, 1030), Bearing(From(kShip, 170, 4), 170, 1060)},
        kShip, north);
    CHECK(tri.status == lop::FixStatus::Ok);
    CHECK_NEAR(tri.time_s, 1030, 1e-9);

    // Stationary ship (SOG == 0) falls back to latest time.
    const lop::Fix still = lop::FixFromLops({Bearing(beam, 90, 1000), Bearing(bow, 10, 1060)}, kShip, {0.0, 0.0});
    CHECK_NEAR(still.time_s, 1060, 1e-9);

    // Tied rates (045 and 315 on COG 000) fall back to latest time.
    const lop::Fix tied = lop::FixFromLops(
        {Bearing(From(kShip, 45, 5), 45, 1000), Bearing(From(kShip, 315, 5), 315, 1060)}, kShip, north);
    CHECK_NEAR(tied.time_s, 1060, 1e-9);
}

}  // namespace

void RunLopTests() {
    Clock();
    SingleLops();
    Pairs();
    HandWorked();
    EdgeCases();
    FarPlaces();
    ThreeBearings();
    ThreeRanges();
    FastestLopFixTime();
}
