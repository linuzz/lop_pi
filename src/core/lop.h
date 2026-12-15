#pragma once

#include <array>
#include <string>
#include <vector>

#include "dr.h"

namespace lop {

// Lines of position (LOP), Miguens Vol. I pp. 122-127 (methods 1-7).
enum class LopType {
    Bearing,  // true bearing from the ship to a charted object (p. 122)
    Range,    // distance from the ship to a charted object (p. 124)
    Transit,  // two charted marks seen in line (pp. 122-123)
};

// Where the measurement came from. Radar bearings and ranges plot the same
// way (method 25); later cycles use the tag for fix-quality warnings.
enum class LopSource { Visual, Radar };

struct Lop {
    LopType type = LopType::Bearing;
    LopSource source = LopSource::Visual;
    double time_s = 0;  // UTC epoch seconds
    bool has_object = false;
    LatLon object;  // the object (B, R) or the first mark (T)
    bool has_object2 = false;
    LatLon object2;  // the second mark (T only)
    bool has_value = false;
    double value = 0;  // bearing in degrees (B) or range in NM (R); unused for T
};

// Transit marks closer than this are taken as one point (about 9 m).
constexpr double kMinTransitNm = 0.005;
// Lines closer than this angle give no fix (p. 126: cut as near 90 deg as
// possible; under 1 deg the crossing is meaningless).
constexpr double kMinCutDeg = 1.0;
// Triangle of uncertainty above this max side gets a re-fix warning (Miguens
// Vol. I PDF p. 128, printed p. 126; PDF p. 142, printed p. 140).
constexpr double kLargeTriangleNm = 0.5;
// Crossing cut sharper than 30 deg (or > 150 deg) gets a poor-cut warning
// (Miguens Vol. I PDF p. 128, printed p. 126).
constexpr double kPoorCutDeg = 30.0;

bool ValidBearing(double degrees);  // 0 <= b < 360
bool ValidRange(double nm);         // 0 < r <= 1000

enum class LopStatus { Ready, NeedsObject, NeedsSecondMark, SameMarks, NeedsValue, BadValue };
LopStatus CheckLop(const Lop& lop);

enum class FixStatus { Ok, TooFewLops, Parallel, NoCrossing };

struct Fix {
    FixStatus status = FixStatus::TooFewLops;
    LatLon at;
    double time_s = 0;  // fastest-changing LOP time (or latest if stationary/tied)
    int first = -1;     // indices in `lops` of the LOPs used (oldest to newest)
    int second = -1;
    int third = -1;
    bool has_triangle = false;
    std::array<LatLon, 3> triangle_vertices{};
    double triangle_size_nm = 0.0;
    bool large_triangle = false;
    double min_cut_deg = 90.0;
    bool poor_cut = false;
};

// Fix where the last two or three ready LOPs cross (methods 4-9, Miguens
// Vol. I PDF pp. 124-128, 142-144; printed pp. 122-126, 140-142). With 3
// ready LOPs, solves pairwise crossings, picks the consistent triple with the
// smallest triangle diameter (`nearest_to` breaks ties), and returns the
// centroid and triangle vertices. With `ground.sog_kn > 0`, fix time is the
// LOP with largest perpendicular shift speed |v . n_hat|; otherwise the
// latest LOP time.
Fix FixFromLops(const std::vector<Lop>& lops, LatLon nearest_to, GroundVector ground = {});

// Index (0..2) of the triangle vertex nearest `danger`, or -1 if `!fix.has_triangle`.
int NearestTriangleVertex(const Fix& fix, LatLon danger);

// Points to draw a ready LOP: a bearing from its object out to `length_nm`
// on the ship's side, a full range circle, a transit through both marks and
// `length_nm` past each. Empty if the LOP is not ready.
std::vector<LatLon> LopTrace(const Lop& lop, double length_nm);

// A LOP time typed by hand: "14:32", "14.32", "1432" or "9:05". Minutes
// since midnight in `minutes`; hours 0-23, minutes 0-59.
bool ParseClock(const std::string& text, int& minutes);

}  // namespace lop
