#include "lop.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace lop {
namespace {

constexpr double kDeg = kPi / 180.0;
// Gap or overlap (NM) under which two curves are taken as touching.
constexpr double kTouchNm = 0.001;

double Isometric(double phi) { return std::log(std::tan(kPi / 4.0 + phi / 2.0)); }

double Clamp(double lat) { return std::max(-kMaxLatitude, std::min(kMaxLatitude, lat)); }

struct Vec {
    double x = 0;
    double y = 0;
};

Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }
Vec operator*(Vec a, double k) { return {a.x * k, a.y * k}; }
double Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
double Cross(Vec a, Vec b) { return a.x * b.y - a.y * b.x; }
double Length(Vec a) { return std::hypot(a.x, a.y); }

// Mercator plane scaled to NM at the origin latitude: x east, y north. A rhumb
// line is straight; its direction for course c is (sin c, cos c).
class Plane {
public:
    explicit Plane(LatLon origin)
        : m_lat0(Clamp(origin.lat)), m_lon0(origin.lon), m_psi0(Isometric(m_lat0 * kDeg)),
          m_k(kEarthRadiusNm * std::cos(m_lat0 * kDeg)) {}

    Vec To(LatLon p) const {
        const double dlon = NormalizeLongitude(p.lon - m_lon0) * kDeg;
        return {m_k * dlon, m_k * (Isometric(Clamp(p.lat) * kDeg) - m_psi0)};
    }

    LatLon From(Vec v) const {
        const double psi = m_psi0 + v.y / m_k;
        const double phi = 2.0 * std::atan(std::exp(psi)) - kPi / 2.0;
        return {phi / kDeg, NormalizeLongitude(m_lon0 + v.x / m_k / kDeg)};
    }

    // NM on the ground per plane unit at latitude lat is cos(lat) / cos(lat0),
    // so a range of r NM around an object at lat is r * cos(lat0) / cos(lat).
    double RadiusAt(LatLon center, double nm) const {
        return nm * std::cos(m_lat0 * kDeg) / std::cos(Clamp(center.lat) * kDeg);
    }

    double CosOrigin() const { return std::cos(m_lat0 * kDeg); }

private:
    double m_lat0;
    double m_lon0;
    double m_psi0;
    double m_k;
};

Vec Direction(double course_deg) { return {std::sin(course_deg * kDeg), std::cos(course_deg * kDeg)}; }

// A LOP on the plane: a line (point p, unit direction d) or a circle (centre
// p, radius r). For a bearing, d points from the object towards the ship.
struct Curve {
    bool circle = false;
    bool ray = false;  // bearing: only the ship's side of p counts
    Vec p;
    Vec d;
    double r = 0;
};

Curve ToCurve(const Plane& plane, const Lop& lop) {
    Curve c;
    c.p = plane.To(lop.object);
    switch (lop.type) {
        case LopType::Bearing:
            c.ray = true;
            c.d = Direction(lop.value + 180.0);
            break;
        case LopType::Range:
            c.circle = true;
            c.r = plane.RadiusAt(lop.object, lop.value);
            break;
        case LopType::Transit: {
            const Vec along = plane.To(lop.object2) - c.p;
            c.d = along * (1.0 / Length(along));
            break;
        }
    }
    return c;
}

bool LineLine(const Curve& a, const Curve& b, std::vector<Vec>& out) {
    const double sine = Cross(a.d, b.d);
    if (std::fabs(sine) < std::sin(kMinCutDeg * kDeg)) {
        return false;
    }
    out.push_back(a.p + a.d * (Cross(b.p - a.p, b.d) / sine));
    return true;
}

void LineCircle(const Curve& line, const Curve& circle, std::vector<Vec>& out) {
    const Vec f = line.p - circle.p;
    const double b = Dot(f, line.d);
    const double disc = b * b - (Dot(f, f) - circle.r * circle.r);
    // Distance from the centre to the line, compared with the radius.
    const double miss = std::sqrt(std::max(0.0, Dot(f, f) - b * b)) - circle.r;
    if (miss > kTouchNm) {
        return;
    }
    if (disc <= 0 || miss > -kTouchNm) {
        out.push_back(line.p + line.d * (-b));  // tangent
        return;
    }
    const double root = std::sqrt(disc);
    out.push_back(line.p + line.d * (-b - root));
    out.push_back(line.p + line.d * (-b + root));
}

void CircleCircle(const Curve& a, const Curve& b, std::vector<Vec>& out) {
    const Vec ab = b.p - a.p;
    const double d = Length(ab);
    if (d < kTouchNm || d > a.r + b.r + kTouchNm || d < std::fabs(a.r - b.r) - kTouchNm) {
        return;
    }
    const Vec u = ab * (1.0 / d);
    const double along = (a.r * a.r - b.r * b.r + d * d) / (2.0 * d);
    const double h2 = a.r * a.r - along * along;
    const Vec foot = a.p + u * along;
    if (h2 <= kTouchNm * kTouchNm) {
        out.push_back(foot);  // tangent
        return;
    }
    const Vec normal{-u.y, u.x};
    const double h = std::sqrt(h2);
    out.push_back(foot + normal * h);
    out.push_back(foot - normal * h);
}

bool OnShipSide(const Curve& c, Vec q) { return !c.ray || Dot(q - c.p, c.d) >= -kTouchNm; }

// A range circle is only nearly a circle on the plane (the Mercator scale
// changes across it), which at 70 deg puts the crossing ~0.007' off. Newton
// steps on the true residuals (rhumb distance minus range; lines are exact)
// bring it under 0.0001'. A tangent crossing has no unique step and stays.
void Refine(const Plane& plane, const Curve& ca, const Curve& cb, const Lop& la, const Lop& lb, Vec& q) {
    const Curve* curves[2] = {&ca, &cb};
    const Lop* lops[2] = {&la, &lb};
    for (int step = 0; step < 3; ++step) {
        double row[2][3];
        for (int i = 0; i < 2; ++i) {
            const Curve& c = *curves[i];
            if (c.circle) {
                const LatLon at = plane.From(q);
                const Vec radial = q - c.p;
                const double len = Length(radial);
                if (len < kTouchNm) {
                    return;
                }
                // NM per plane unit at the crossing.
                const double scale = std::cos(at.lat * kDeg) / plane.CosOrigin();
                row[i][0] = scale * radial.x / len;
                row[i][1] = scale * radial.y / len;
                row[i][2] = RhumbInverse(at, lops[i]->object).distance_nm - lops[i]->value;
            } else {
                const Vec normal{-c.d.y, c.d.x};
                row[i][0] = normal.x;
                row[i][1] = normal.y;
                row[i][2] = Dot(q - c.p, normal);
            }
        }
        const double det = row[0][0] * row[1][1] - row[1][0] * row[0][1];
        if (std::fabs(det) < 1e-9) {
            return;
        }
        q.x += (-row[0][2] * row[1][1] + row[1][2] * row[0][1]) / det;
        q.y += (-row[0][0] * row[1][2] + row[1][0] * row[0][2]) / det;
    }
}

}  // namespace

bool ValidBearing(double degrees) { return std::isfinite(degrees) && degrees >= 0 && degrees < 360; }

bool ValidRange(double nm) { return std::isfinite(nm) && nm > 0 && nm <= 1000; }

LopStatus CheckLop(const Lop& lop) {
    if (!lop.has_object) {
        return LopStatus::NeedsObject;
    }
    if (lop.type == LopType::Transit) {
        if (!lop.has_object2) {
            return LopStatus::NeedsSecondMark;
        }
        return RhumbInverse(lop.object, lop.object2).distance_nm < kMinTransitNm ? LopStatus::SameMarks
                                                                                  : LopStatus::Ready;
    }
    if (!lop.has_value) {
        return LopStatus::NeedsValue;
    }
    const bool ok = lop.type == LopType::Bearing ? ValidBearing(lop.value) : ValidRange(lop.value);
    return ok ? LopStatus::Ready : LopStatus::BadValue;
}

Fix FixFromLops(const std::vector<Lop>& lops, LatLon nearest_to) {
    Fix fix;
    const Lop* last[2] = {nullptr, nullptr};
    for (auto it = lops.rbegin(); it != lops.rend() && last[0] == nullptr; ++it) {
        if (CheckLop(*it) != LopStatus::Ready) {
            continue;
        }
        if (last[1] == nullptr) {
            last[1] = &*it;
        } else {
            last[0] = &*it;
        }
    }
    if (last[0] == nullptr) {
        return fix;
    }
    const Plane plane(last[0]->object);
    const Curve a = ToCurve(plane, *last[0]);
    const Curve b = ToCurve(plane, *last[1]);
    std::vector<Vec> points;
    if (!a.circle && !b.circle) {
        if (!LineLine(a, b, points)) {
            fix.status = FixStatus::Parallel;
            return fix;
        }
    } else if (a.circle && b.circle) {
        CircleCircle(a, b, points);
    } else {
        LineCircle(a.circle ? b : a, a.circle ? a : b, points);
    }
    const Vec target = plane.To(nearest_to);
    bool found = false;
    Vec best;
    for (const Vec& q : points) {
        if (!OnShipSide(a, q) || !OnShipSide(b, q)) {
            continue;
        }
        if (!found || Length(q - target) < Length(best - target)) {
            best = q;
            found = true;
        }
    }
    if (!found) {
        fix.status = FixStatus::NoCrossing;
        return fix;
    }
    Refine(plane, a, b, *last[0], *last[1], best);
    fix.status = FixStatus::Ok;
    fix.at = plane.From(best);
    fix.time_s = std::max(last[0]->time_s, last[1]->time_s);
    fix.first = static_cast<int>(last[0] - lops.data());
    fix.second = static_cast<int>(last[1] - lops.data());
    return fix;
}

std::vector<LatLon> LopTrace(const Lop& lop, double length_nm) {
    std::vector<LatLon> out;
    if (CheckLop(lop) != LopStatus::Ready) {
        return out;
    }
    // Several points even on straight lines, so a chart in another projection
    // still draws them close to the rhumb line.
    constexpr int kSteps = 16;
    switch (lop.type) {
        case LopType::Bearing:
            for (int i = 0; i <= kSteps; ++i) {
                out.push_back(RhumbDestination(lop.object, lop.value + 180.0, length_nm * i / kSteps));
            }
            break;
        case LopType::Range:
            for (int i = 0; i <= 72; ++i) {
                out.push_back(RhumbDestination(lop.object, i * 5.0, lop.value));
            }
            break;
        case LopType::Transit: {
            const RhumbLeg leg = RhumbInverse(lop.object, lop.object2);
            const LatLon from = RhumbDestination(lop.object, leg.course_deg + 180.0, length_nm);
            const double total = leg.distance_nm + 2.0 * length_nm;
            for (int i = 0; i <= kSteps; ++i) {
                out.push_back(RhumbDestination(from, leg.course_deg, total * i / kSteps));
            }
            break;
        }
    }
    return out;
}

bool ParseClock(const std::string& text, int& minutes) {
    std::string digits;
    int separators = 0;
    size_t separator_at = 0;
    for (char ch : text) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (std::isdigit(c)) {
            digits += ch;
        } else if (ch == ':' || ch == '.' || ch == 'h' || ch == 'H') {
            ++separators;
            separator_at = digits.size();
        } else if (!std::isspace(c)) {
            return false;
        }
    }
    if (separators > 1 || digits.empty() || digits.size() > 4) {
        return false;
    }
    std::string hh;
    std::string mm;
    if (separators == 1) {
        hh = digits.substr(0, separator_at);
        mm = digits.substr(separator_at);
        if (hh.empty() || hh.size() > 2 || mm.size() != 2) {
            return false;
        }
    } else {
        if (digits.size() < 3) {
            return false;
        }
        hh = digits.substr(0, digits.size() - 2);
        mm = digits.substr(digits.size() - 2);
    }
    const int h = std::stoi(hh);
    const int m = std::stoi(mm);
    if (h > 23 || m > 59) {
        return false;
    }
    minutes = h * 60 + m;
    return true;
}

}  // namespace lop
