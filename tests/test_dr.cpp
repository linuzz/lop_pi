#include "dr.h"
#include "test_support.h"

#include <cmath>

namespace {

constexpr double kHour = 3600.0;

// North and east components (NM) of a rhumb leg.
void Components(lop::LatLon a, lop::LatLon b, double& north, double& east) {
    const lop::RhumbLeg leg = lop::RhumbInverse(a, b);
    north = leg.distance_nm * std::cos(leg.course_deg * lop::kPi / 180.0);
    east = leg.distance_nm * std::sin(leg.course_deg * lop::kPi / 180.0);
}

void BookPlotting() {
    // Miguens Vol. I p. 156, Figure 5.5 extract: departure at 0800 6 M west of
    // Farol Rasa, R 090 15 kn; 0900 10 kn; 1000 R 145 15 kn; 1030 R 075 20 kn;
    // EP at 1115. Worked by hand (plane sailing, NM):
    //   090 x 15.0 = E 15.0000
    //   090 x 10.0 = E 10.0000
    //   145 x  7.5 = S 6.1437, E 4.3018
    //   075 x 15.0 = N 3.8823, E 14.4889
    //   total      = S 2.2614, E 43.7907
    const lop::LatLon start{-23.065, -43.2534};
    lop::DeadReckoner dr;
    dr.Start(start, 8 * kHour);
    struct Leg {
        double until_h;
        double hdg;
        double stw;
    };
    const Leg legs[] = {{9, 90, 15}, {10, 90, 10}, {10.5, 145, 15}, {11.25, 75, 20}};
    double north = 0;
    double east = 0;
    lop::LatLon previous = start;
    for (const Leg& leg : legs) {
        dr.Advance(leg.until_h * kHour, {leg.hdg, leg.stw, 0, 0});
        double n = 0;
        double e = 0;
        Components(previous, dr.position(), n, e);
        north += n;
        east += e;
        previous = dr.position();
    }
    CHECK_NEAR(north, -2.2614, 0.01);
    CHECK_NEAR(east, 43.7907, 0.01);
    // Change of latitude is exact on a rhumb line: 2.2614' south.
    CHECK_NEAR((dr.position().lat - start.lat) * 60.0, -2.2614, 0.01);
    CHECK_NEAR(dr.time(), 11.25 * kHour, 1e-9);
}

void CurrentTriangle() {
    // p. 159: ground vector = surface vector + current vector.
    // R 000 10 kn with current 090 2 kn: Rfd = atan(2/10) = 011.31, velfd = 10.198.
    const lop::GroundVector ground = lop::GroundTrack({0, 10, 90, 2});
    CHECK_NEAR(ground.cog_deg, 11.3099, 0.001);
    CHECK_NEAR(ground.sog_kn, 10.1980, 0.001);
    // Head current that cancels the ship: no ground motion.
    const lop::GroundVector still = lop::GroundTrack({45, 3, 225, 3});
    CHECK_NEAR(still.sog_kn, 0.0, 1e-9);

    // One hour with that current: 10.198 NM on 011.31.
    lop::DeadReckoner dr;
    dr.Start({10, 20}, 0);
    dr.Advance(kHour, {0, 10, 90, 2});
    const lop::RhumbLeg leg = lop::RhumbInverse({10, 20}, dr.position());
    CHECK_NEAR(leg.distance_nm, 10.1980, 0.01);
    CHECK_NEAR(leg.course_deg, 11.3099, 0.01);
}

void StillAndClock() {
    lop::DeadReckoner dr;
    CHECK(!dr.started());
    dr.Advance(100, {90, 10, 0, 0});  // not started: nothing happens
    CHECK(!dr.started());

    dr.Start({-23, -43}, 1000);
    dr.Advance(2000, {90, 0, 0, 0});  // STW 0: stays put
    CHECK_NEAR(dr.position().lat, -23, 1e-12);
    CHECK_NEAR(dr.position().lon, -43, 1e-12);

    dr.Advance(1500, {90, 10, 0, 0});  // clock back: no move, new time base
    CHECK_NEAR(dr.position().lon, -43, 1e-12);
    CHECK_NEAR(dr.time(), 1500, 1e-12);

    // A long gap (sleep, Android paused) is caught up from the timestamps.
    dr.Advance(1500 + 6 * kHour, {0, 10, 0, 0});
    CHECK_NEAR((dr.position().lat + 23) * 60.0, 60.0, 0.01);
}

void WrapAndClamp() {
    // Antimeridian: east across 180 comes back as west longitude.
    lop::DeadReckoner dr;
    dr.Start({0, 179.9}, 0);
    dr.Advance(kHour, {90, 12, 0, 0});  // 12 NM east at the equator = 0.2 deg
    CHECK_NEAR(dr.position().lon, -179.9, 1e-6);
    CHECK_NEAR(dr.position().lat, 0, 1e-9);
    const lop::RhumbLeg back = lop::RhumbInverse({0, 179.9}, dr.position());
    CHECK_NEAR(back.distance_nm, 12, 1e-6);
    CHECK_NEAR(back.course_deg, 90, 1e-6);

    // Near the pole the latitude stops at the clamp and stays finite.
    lop::DeadReckoner polar;
    polar.Start({89.5, 10}, 0);
    polar.Advance(10 * kHour, {0, 20, 0, 0});
    CHECK(polar.position().lat <= lop::kMaxLatitude + 1e-12);
    CHECK(std::isfinite(polar.position().lon));
    polar.Start({95, 400}, 0);
    CHECK_NEAR(polar.position().lat, lop::kMaxLatitude, 1e-12);
    CHECK_NEAR(polar.position().lon, 40, 1e-9);

    CHECK_NEAR(lop::NormalizeBearing(-10), 350, 1e-12);
    CHECK_NEAR(lop::NormalizeBearing(720), 0, 1e-12);
    CHECK_NEAR(lop::NormalizeLongitude(190), -170, 1e-12);
    CHECK_NEAR(lop::NormalizeLongitude(-180), -180, 1e-12);
}

void InputRules() {
    double v = -1;
    CHECK(lop::ParseDecimal("12.5", v) && v == 12.5);
    CHECK(lop::ParseDecimal(" 12,5 ", v) && v == 12.5);
    v = 7;
    CHECK(!lop::ParseDecimal("", v) && v == 7);
    CHECK(!lop::ParseDecimal("1.2.3", v));
    CHECK(!lop::ParseDecimal("12kn", v));
    CHECK(!lop::ParseDecimal("1e3", v));
    CHECK(lop::ValidHeading(0) && lop::ValidHeading(359.9) && !lop::ValidHeading(360) && !lop::ValidHeading(-1));
    CHECK(lop::ValidStw(0) && lop::ValidStw(60) && !lop::ValidStw(60.1) && !lop::ValidStw(-0.1));
    CHECK(lop::ValidDrift(10) && !lop::ValidDrift(10.5));

    double lat = 0;
    CHECK(lop::ParseLatitude("23 05.2 S", lat));
    CHECK_NEAR(lat, -(23 + 5.2 / 60), 1e-12);
    CHECK(lop::ParseLatitude("23\xC2\xB0" "05,2'S", lat));
    CHECK_NEAR(lat, -(23 + 5.2 / 60), 1e-12);
    CHECK(lop::ParseLatitude("S 23 05 12", lat));
    CHECK_NEAR(lat, -(23 + 5.0 / 60 + 12.0 / 3600), 1e-12);
    CHECK(lop::ParseLatitude("-23.0867", lat));
    CHECK_NEAR(lat, -23.0867, 1e-12);
    CHECK(lop::ParseLatitude("n 10", lat) && lat == 10);
    lat = 5;
    CHECK(!lop::ParseLatitude("91", lat) && lat == 5);
    CHECK(!lop::ParseLatitude("-23 05 S", lat));
    CHECK(!lop::ParseLatitude("23 60 S", lat));
    CHECK(!lop::ParseLatitude("23.5 10 S", lat));
    CHECK(!lop::ParseLatitude("23 05 E", lat));
    CHECK(!lop::ParseLatitude("abc", lat));
    double lon = 0;
    CHECK(lop::ParseLongitude("043 10.1 W", lon));
    CHECK_NEAR(lon, -(43 + 10.1 / 60), 1e-12);
    CHECK(lop::ParseLongitude("179.5E", lon) && lon == 179.5);
    CHECK(!lop::ParseLongitude("181", lon));

    CHECK(lop::FormatLatitude(-(23 + 5.2 / 60)) == "23\xC2\xB0" "05.200'S");
    CHECK(lop::FormatLongitude(-(43 + 10.1 / 60)) == "043\xC2\xB0" "10.100'W");
    CHECK(lop::FormatLatitude(10.99999999) == "11\xC2\xB0" "00.000'N");  // minute carry
}

}  // namespace

void RunDrTests() {
    BookPlotting();
    CurrentTriangle();
    StillAndClock();
    WrapAndClamp();
    InputRules();
}
