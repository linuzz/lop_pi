#include "nmea_out.h"

#include <cmath>
#include <cstdio>

namespace lop {
namespace {

// "ddmm.mmmm,N" or "dddmm.mmmm,E", rounded on the ten-thousandth of a minute
// so 59.99996' carries into the degree.
std::string NmeaAngle(double value, int degree_digits, char positive, char negative) {
    const long long units = std::llround(std::fabs(value) * 60.0 * 10000.0);
    const long long degrees = units / 600000;
    const double minutes = static_cast<double>(units % 600000) / 10000.0;
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%0*lld%07.4f,%c", degree_digits, degrees, minutes,
                  value < 0 ? negative : positive);
    return buffer;
}

std::string Clock(const UtcTime& utc) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%02d%02d%02d.00", utc.hour, utc.minute, utc.second);
    return buffer;
}

std::string Sentence(const std::string& body) { return "$" + body + "*" + NmeaChecksum(body); }

}  // namespace

UtcTime UtcFromEpoch(double seconds) {
    const long long total = static_cast<long long>(std::floor(seconds));
    long long days = total / 86400;
    long long rest = total % 86400;
    if (rest < 0) {
        rest += 86400;
        --days;
    }
    UtcTime utc;
    utc.hour = static_cast<int>(rest / 3600);
    utc.minute = static_cast<int>(rest % 3600 / 60);
    utc.second = static_cast<int>(rest % 60);
    // Civil date from days since 1970-01-01 (H. Hinnant's days_from_civil inverse).
    const long long z = days + 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const long long doe = z - era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    utc.day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    utc.month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    utc.year = static_cast<int>(yoe + era * 400 + (utc.month <= 2 ? 1 : 0));
    return utc;
}

std::string NmeaChecksum(const std::string& body) {
    unsigned char sum = 0;
    for (const char c : body) {
        sum = static_cast<unsigned char>(sum ^ static_cast<unsigned char>(c));
    }
    char buffer[3];
    std::snprintf(buffer, sizeof(buffer), "%02X", static_cast<unsigned>(sum));
    return buffer;
}

std::string BuildRmc(LatLon position, double sog_kn, double cog_deg, const UtcTime& utc, FixKind kind) {
    char motion[32];
    std::snprintf(motion, sizeof(motion), "%.1f,%.1f", std::fabs(sog_kn), NormalizeBearing(cog_deg));
    char date[16];
    std::snprintf(date, sizeof(date), "%02d%02d%02d", utc.day % 100, utc.month % 100, utc.year % 100);
    // Fields: time, status A, lat, lon, SOG, COG, date, magnetic variation
    // (empty, empty), mode indicator (NMEA 2.3).
    const std::string body = "GPRMC," + Clock(utc) + ",A," + NmeaAngle(position.lat, 2, 'N', 'S') + "," +
                             NmeaAngle(position.lon, 3, 'E', 'W') + "," + motion + "," + date + ",,," +
                             (kind == FixKind::Manual ? "M" : "E");
    return Sentence(body);
}

std::string BuildGga(LatLon position, const UtcTime& utc, FixKind kind) {
    // Fields: time, lat, lon, quality (6 estimated, 7 manual), satellites,
    // HDOP, altitude M, geoid separation M, DGPS age, DGPS station.
    const std::string body = "GPGGA," + Clock(utc) + "," + NmeaAngle(position.lat, 2, 'N', 'S') + "," +
                             NmeaAngle(position.lon, 3, 'E', 'W') + "," + (kind == FixKind::Manual ? "7" : "6") +
                             ",00,,,M,,M,,";
    return Sentence(body);
}

}  // namespace lop
