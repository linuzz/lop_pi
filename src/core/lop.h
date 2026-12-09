#pragma once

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

bool ValidBearing(double degrees);  // 0 <= b < 360
bool ValidRange(double nm);         // 0 < r <= 1000

enum class LopStatus { Ready, NeedsObject, NeedsSecondMark, SameMarks, NeedsValue, BadValue };
LopStatus CheckLop(const Lop& lop);

enum class FixStatus { Ok, TooFewLops, Parallel, NoCrossing };

struct Fix {
    FixStatus status = FixStatus::TooFewLops;
    LatLon at;
    double time_s = 0;  // the later of the two LOP times (see FixFromLops)
    int first = -1;     // indices in `lops` of the two LOPs used
    int second = -1;
};

// Fix where the last two ready LOPs cross (methods 4-7, pp. 126-127). Its
// time is the later LOP time: with the usual order of observation (slowest
// changing first) that is the fastest-changing LOP, the book's rule (p. 141;
// the rule worked out from the geometry is for cycle 004). The
// ship is on the observer's side of a bearing's object, so a crossing beyond
// the object is dropped. Of two crossings (a range with a bearing or a range),
// the one nearest `nearest_to` wins: the EP, or the screen centre with no EP
// (p. 124). Maths on a Mercator plane local to the objects, where rhumb
// bearings are straight; range crossings are then refined on the true rhumb
// distance to well under 0.01'.
Fix FixFromLops(const std::vector<Lop>& lops, LatLon nearest_to);

// Points to draw a ready LOP: a bearing from its object out to `length_nm`
// on the ship's side, a full range circle, a transit through both marks and
// `length_nm` past each. Empty if the LOP is not ready.
std::vector<LatLon> LopTrace(const Lop& lop, double length_nm);

// A LOP time typed by hand: "14:32", "14.32", "1432" or "9:05". Minutes
// since midnight in `minutes`; hours 0-23, minutes 0-59.
bool ParseClock(const std::string& text, int& minutes);

}  // namespace lop
