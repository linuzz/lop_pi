#pragma once

#include <string>

namespace lop {

struct LatLon {
    double lat = 0;  // degrees, + north
    double lon = 0;  // degrees, + east
};

constexpr double kPi = 3.14159265358979323846;
// Sphere with one nautical mile per minute of arc: R = 180 * 60 / pi NM.
constexpr double kEarthRadiusNm = 180.0 * 60.0 / kPi;
// DR never goes past this latitude; Mercator sailing breaks down at the pole.
constexpr double kMaxLatitude = 89.9;

double NormalizeBearing(double degrees);    // [0, 360)
double NormalizeLongitude(double degrees);  // [-180, 180)

// Mercator (rhumb-line) sailing on the sphere above.
LatLon RhumbDestination(LatLon from, double course_deg, double distance_nm);

struct RhumbLeg {
    double course_deg = 0;
    double distance_nm = 0;
};
RhumbLeg RhumbInverse(LatLon from, LatLon to);

// What moves the ship: heading and STW (surface vector) plus set and drift
// (current vector).
struct Motion {
    double hdg_deg = 0;
    double stw_kn = 0;
    double set_deg = 0;
    double drift_kn = 0;
};

struct GroundVector {
    double cog_deg = 0;
    double sog_kn = 0;
};

// Current triangle, Miguens Vol. I pp. 157-159: the ground vector (Rfd, velfd)
// is the surface vector (RN, velN) plus the current vector (Rcor, velcor).
GroundVector GroundTrack(const Motion& motion);

// Dead reckoning from a start point. Each Advance moves the position by the
// ground vector over the time since the last call, so a change of heading or
// speed starts a new leg from the current position (pp. 155-157). Time is in
// seconds on any monotonic or UTC clock; a gap (sleep, Android paused) is
// caught up in one leg on the next call; a clock that goes back only resets
// the time base.
class DeadReckoner {
public:
    void Start(LatLon at, double time_s);
    void Clear();
    bool started() const { return m_started; }
    void Advance(double time_s, const Motion& motion);
    LatLon position() const { return m_position; }
    LatLon start() const { return m_start; }
    double start_time() const { return m_start_time; }
    double time() const { return m_time; }

private:
    bool m_started = false;
    LatLon m_start;
    LatLon m_position;
    double m_start_time = 0;
    double m_time = 0;
};

// Panel input rules. A rejected value leaves the last valid one in force.
constexpr double kMaxStwKn = 60.0;
constexpr double kMaxDriftKn = 10.0;

// "12.5" and "12,5" are the same number; anything else in the text fails.
bool ParseDecimal(const std::string& text, double& out);
bool ValidHeading(double degrees);  // 0 <= h < 360, also for the set
bool ValidStw(double knots);        // 0 <= stw <= 60
bool ValidDrift(double knots);      // 0 <= drift <= 10

// Latitude / longitude typed as decimal degrees ("-23.0867") or degrees,
// minutes and optional seconds with a hemisphere letter ("23 05.2 S",
// "23°05,2'S", "S 23 05 12"). A sign and a letter together fail.
bool ParseLatitude(const std::string& text, double& out);
bool ParseLongitude(const std::string& text, double& out);
// "23°05.200'S", "043°10.100'W" (UTF-8 degree sign).
std::string FormatLatitude(double lat);
std::string FormatLongitude(double lon);

}  // namespace lop
