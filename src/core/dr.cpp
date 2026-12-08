#include "dr.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace lop {
namespace {

constexpr double kDeg = kPi / 180.0;

double ClampLatitude(double lat) { return std::max(-kMaxLatitude, std::min(kMaxLatitude, lat)); }

// Isometric (Mercator) latitude of phi, in radians.
double Isometric(double phi) { return std::log(std::tan(kPi / 4.0 + phi / 2.0)); }

// Ratio between a change of latitude and the matching change of isometric
// latitude; on an east-west course it is the cosine of the latitude.
double SailingRatio(double phi1, double phi2) {
    const double dpsi = Isometric(phi2) - Isometric(phi1);
    if (std::fabs(dpsi) > 1e-12) {
        return (phi2 - phi1) / dpsi;
    }
    return std::cos(phi1);
}

std::string Trimmed(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

bool ParseAngle(const std::string& text, bool latitude, double& out) {
    const char positive = latitude ? 'N' : 'E';
    const char negative = latitude ? 'S' : 'W';
    const double limit = latitude ? 90.0 : 180.0;
    int hemisphere = 0;
    bool minus = false;
    std::string cleaned;
    for (const char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        const char upper = static_cast<char>(std::toupper(u));
        if (upper == positive || upper == negative) {
            if (hemisphere != 0) {
                return false;
            }
            hemisphere = upper == positive ? 1 : -1;
            cleaned += ' ';
        } else if (c == '-') {
            if (minus) {
                return false;
            }
            minus = true;
            cleaned += ' ';
        } else if (c == ',') {
            cleaned += '.';
        } else if (u >= 0x80 || c == '\'' || c == '"' || std::isspace(u)) {
            cleaned += ' ';  // degree sign, primes and spaces separate fields
        } else if (std::isdigit(u) || c == '.' || c == '+') {
            cleaned += c;
        } else {
            return false;
        }
    }
    if (minus && hemisphere != 0) {
        return false;
    }
    std::vector<double> parts;
    size_t index = 0;
    while (index < cleaned.size()) {
        while (index < cleaned.size() && cleaned[index] == ' ') {
            ++index;
        }
        if (index >= cleaned.size()) {
            break;
        }
        size_t next = cleaned.find(' ', index);
        if (next == std::string::npos) {
            next = cleaned.size();
        }
        double value = 0;
        if (!ParseDecimal(cleaned.substr(index, next - index), value) || value < 0) {
            return false;
        }
        parts.push_back(value);
        index = next;
    }
    if (parts.empty() || parts.size() > 3) {
        return false;
    }
    double degrees = parts[0];
    if (parts.size() >= 2) {
        if (degrees != std::floor(degrees) || parts[1] >= 60.0) {
            return false;
        }
        degrees += parts[1] / 60.0;
    }
    if (parts.size() == 3) {
        if (parts[1] != std::floor(parts[1]) || parts[2] >= 60.0) {
            return false;
        }
        degrees += parts[2] / 3600.0;
    }
    if (minus || hemisphere < 0) {
        degrees = -degrees;
    }
    if (!(std::fabs(degrees) <= limit)) {
        return false;
    }
    out = degrees;
    return true;
}

std::string FormatAngle(double value, int degree_digits, char positive, char negative) {
    const double magnitude = std::fabs(value);
    // Round to thousandths of a minute first, so 59.9996' carries into the degree.
    const long long thousandths = std::llround(magnitude * 60.0 * 1000.0);
    const long long degrees = thousandths / 60000;
    const double minutes = static_cast<double>(thousandths % 60000) / 1000.0;
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%0*lld\xC2\xB0%06.3f'%c", degree_digits, degrees, minutes,
                  value < 0 ? negative : positive);
    return buffer;
}

}  // namespace

double NormalizeBearing(double degrees) {
    double out = std::fmod(degrees, 360.0);
    if (out < 0) {
        out += 360.0;
    }
    return out >= 360.0 ? 0.0 : out;
}

double NormalizeLongitude(double degrees) {
    double out = std::fmod(degrees + 180.0, 360.0);
    if (out < 0) {
        out += 360.0;
    }
    return out - 180.0;
}

LatLon RhumbDestination(LatLon from, double course_deg, double distance_nm) {
    const double theta = course_deg * kDeg;
    const double delta = distance_nm / kEarthRadiusNm;
    const double phi1 = ClampLatitude(from.lat) * kDeg;
    const double phi2 = ClampLatitude(from.lat + delta * std::cos(theta) / kDeg) * kDeg;
    const double dlambda = delta * std::sin(theta) / SailingRatio(phi1, phi2);
    return {phi2 / kDeg, NormalizeLongitude(from.lon + dlambda / kDeg)};
}

RhumbLeg RhumbInverse(LatLon from, LatLon to) {
    const double phi1 = from.lat * kDeg;
    const double phi2 = to.lat * kDeg;
    const double dlambda = NormalizeLongitude(to.lon - from.lon) * kDeg;
    const double dpsi = Isometric(phi2) - Isometric(phi1);
    const double q = SailingRatio(phi1, phi2);
    RhumbLeg leg;
    leg.course_deg = NormalizeBearing(std::atan2(dlambda, dpsi) / kDeg);
    leg.distance_nm = std::hypot(phi2 - phi1, q * dlambda) * kEarthRadiusNm;
    return leg;
}

GroundVector GroundTrack(const Motion& motion) {
    const double north = motion.stw_kn * std::cos(motion.hdg_deg * kDeg) +
                         motion.drift_kn * std::cos(motion.set_deg * kDeg);
    const double east = motion.stw_kn * std::sin(motion.hdg_deg * kDeg) +
                        motion.drift_kn * std::sin(motion.set_deg * kDeg);
    GroundVector ground;
    ground.sog_kn = std::hypot(north, east);
    ground.cog_deg = ground.sog_kn > 1e-9 ? NormalizeBearing(std::atan2(east, north) / kDeg) : 0.0;
    return ground;
}

void DeadReckoner::Start(LatLon at, double time_s) {
    m_started = true;
    m_start = {ClampLatitude(at.lat), NormalizeLongitude(at.lon)};
    m_position = m_start;
    m_start_time = time_s;
    m_time = time_s;
}

void DeadReckoner::Clear() { *this = DeadReckoner(); }

void DeadReckoner::Advance(double time_s, const Motion& motion) {
    if (!m_started) {
        return;
    }
    const double elapsed_s = time_s - m_time;
    m_time = time_s;
    if (!(elapsed_s > 0)) {
        return;  // clock went back or stood still: keep the position
    }
    const GroundVector ground = GroundTrack(motion);
    if (ground.sog_kn <= 0) {
        return;
    }
    m_position = RhumbDestination(m_position, ground.cog_deg, ground.sog_kn * elapsed_s / 3600.0);
}

bool ParseDecimal(const std::string& text, double& out) {
    std::string value = Trimmed(text);
    if (value.empty()) {
        return false;
    }
    std::replace(value.begin(), value.end(), ',', '.');
    if (std::count(value.begin(), value.end(), '.') > 1) {
        return false;
    }
    for (const char c : value) {
        if (!std::isdigit(static_cast<unsigned char>(c)) && c != '.' && c != '-' && c != '+') {
            return false;
        }
    }
    char* end = nullptr;
    const double parsed = std::strtod(value.c_str(), &end);
    if (end != value.c_str() + value.size() || !std::isfinite(parsed)) {
        return false;
    }
    out = parsed;
    return true;
}

bool ValidHeading(double degrees) { return degrees >= 0.0 && degrees < 360.0; }
bool ValidStw(double knots) { return knots >= 0.0 && knots <= kMaxStwKn; }
bool ValidDrift(double knots) { return knots >= 0.0 && knots <= kMaxDriftKn; }

bool ParseLatitude(const std::string& text, double& out) { return ParseAngle(text, true, out); }
bool ParseLongitude(const std::string& text, double& out) { return ParseAngle(text, false, out); }

std::string FormatLatitude(double lat) { return FormatAngle(lat, 2, 'N', 'S'); }
std::string FormatLongitude(double lon) { return FormatAngle(lon, 3, 'E', 'W'); }

}  // namespace lop
