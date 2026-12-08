#pragma once

#include "dr.h"

#include <string>

namespace lop {

struct UtcTime {
    int year = 1970;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;
};

// UTC calendar time of a Unix time (whole seconds, floor).
UtcTime UtcFromEpoch(double seconds);

// What the fed position is: an estimate (DR/EP, mode E, GGA quality 6) or a
// position the navigator set by hand and that is not moving (mode M, GGA 7).
// OpenCPN 5.12/5.14 accept both (only N and S modes are rejected).
enum class FixKind { Estimated, Manual };

// XOR of every character between '$' and '*', two upper-case hex digits.
std::string NmeaChecksum(const std::string& body);

// Full sentences, "$GP...*hh" without the trailing CR LF. Talker GP keeps the
// OpenCPN priority keys "virtual:0;GPRMC" / "virtual:0;GPGGA" predictable.
std::string BuildRmc(LatLon position, double sog_kn, double cog_deg, const UtcTime& utc, FixKind kind);
std::string BuildGga(LatLon position, const UtcTime& utc, FixKind kind);

}  // namespace lop
