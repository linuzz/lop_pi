#include "nmea_out.h"
#include "test_support.h"

#include <string>

namespace {

bool ChecksumValid(const std::string& sentence) {
    const size_t star = sentence.rfind('*');
    if (sentence.empty() || sentence[0] != '$' || star == std::string::npos || star + 3 != sentence.size()) {
        return false;
    }
    return lop::NmeaChecksum(sentence.substr(1, star - 1)) == sentence.substr(star + 1);
}

}  // namespace

void RunNmeaTests() {
    // 2026-12-08 14:05:09 UTC and a leap day.
    const lop::UtcTime t = lop::UtcFromEpoch(1796738709.7);
    CHECK(t.year == 2026 && t.month == 12 && t.day == 8);
    CHECK(t.hour == 14 && t.minute == 5 && t.second == 9);
    const lop::UtcTime leap = lop::UtcFromEpoch(1709251199);
    CHECK(leap.year == 2024 && leap.month == 2 && leap.day == 29 && leap.hour == 23 && leap.second == 59);
    const lop::UtcTime epoch = lop::UtcFromEpoch(0);
    CHECK(epoch.year == 1970 && epoch.month == 1 && epoch.day == 1);

    const lop::LatLon here{-(23 + 5.2 / 60), -(43 + 10.1 / 60)};
    // Checksums worked by hand (XOR of the body).
    const std::string rmc = lop::BuildRmc(here, 6.5, 45, t, lop::FixKind::Estimated);
    CHECK(rmc == "$GPRMC,140509.00,A,2305.2000,S,04310.1000,W,6.5,45.0,081226,,,E*60");
    const std::string gga = lop::BuildGga(here, t, lop::FixKind::Estimated);
    CHECK(gga == "$GPGGA,140509.00,2305.2000,S,04310.1000,W,6,00,,,M,,M,,*72");
    CHECK(ChecksumValid(rmc) && ChecksumValid(gga));

    // Manual position: mode M and GGA quality 7, still valid sentences.
    const std::string rmc_m = lop::BuildRmc(here, 0, 0, t, lop::FixKind::Manual);
    const std::string gga_m = lop::BuildGga(here, t, lop::FixKind::Manual);
    CHECK(rmc_m.find(",,,M*") != std::string::npos && ChecksumValid(rmc_m));
    CHECK(gga_m.find(",W,7,00,") != std::string::npos && ChecksumValid(gga_m));
    CHECK(rmc_m.find(",A,") != std::string::npos);  // status A: OpenCPN drops V

    // Hemispheres, minute carry and three-digit longitude.
    const std::string ne = lop::BuildGga({10.99999999, 5.5}, t, lop::FixKind::Estimated);
    CHECK(ne.find(",1100.0000,N,00530.0000,E,") != std::string::npos);
    const std::string course = lop::BuildRmc({0, 0}, 3, -10, t, lop::FixKind::Estimated);
    CHECK(course.find(",3.0,350.0,") != std::string::npos);
}
