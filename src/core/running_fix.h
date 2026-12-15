#pragma once

#include <cstddef>
#include <vector>

#include "dr.h"
#include "lop.h"

namespace lop {

// Running fix (LOP transferred), Miguens Vol. I PDF pp. 174-178, printed
// pp. 172-176, Figs. 6.1-6.7 (methods 10-11).

// LOPs this far apart in time make a running fix (owner, 2026-12-15).
constexpr double kRunningFixMinS = 120.0;
// Two bearings whose tapped objects are this close are to the same object,
// so any time between them makes a running fix (owner, 2026-12-15; ~93 m).
constexpr double kSameObjectNm = 0.05;
// Above 30 min the run's errors make the fix unreliable (PDF pp. 174-175).
constexpr double kLongRunS = 1800.0;
// Motion history kept: 6 h at one sample a second fits in the cap.
constexpr double kMotionKeepS = 6.0 * 3600.0;
constexpr std::size_t kMotionMaxSamples = 25000;

// Recent ground vectors of the ship, each in force until the next: the DR
// legs between course, speed and current changes (Figs. 6.4, 6.5, 6.7).
class MotionLog {
public:
    // `ground` is in force from `time_s` on. `known` is false while DR is
    // off; that time then uses the caller's fallback vector.
    void Record(double time_s, GroundVector ground, bool known);
    void Clear();
    std::size_t size() const { return m_samples.size(); }
    // `from` moved by the ship's run over [t0, t1], leg by leg.
    LatLon Advance(LatLon from, double t0, double t1, GroundVector fallback) const;
    // Sum of the legs over [t0, t1], in NM.
    double DistanceRun(double t0, double t1, GroundVector fallback) const;

private:
    struct Sample {
        double time_s = 0;
        GroundVector ground;
        bool known = false;
    };
    struct Leg {
        double course_deg = 0;
        double distance_nm = 0;
    };
    std::vector<Leg> Legs(double t0, double t1, GroundVector fallback) const;

    std::vector<Sample> m_samples;  // time ascending
};

// None: simultaneous fix, nothing moved. NoMotion: a running fix is due, but
// the ship's run is not known.
enum class TransferStatus { None, Ok, NoMotion };

struct LopTransfer {
    TransferStatus status = TransferStatus::None;
    double time_s = 0;           // latest time of the used LOPs
    double interval_s = 0;       // latest minus earliest time of the used LOPs
    bool long_interval = false;  // interval_s > kLongRunS
    double run_nm = 0;           // ship's run over the interval; 0 unless Ok
    std::vector<Lop> lops;       // copy of the input; moved LOPs are at time_s
    std::vector<int> moved;      // indices in `lops` of the moved LOPs
};

// Takes the same last two or three ready LOPs as FixFromLops and, for a
// running fix, moves each earlier one by the ship's run up to the latest
// time (PDF p. 174, printed p. 172, Figs. 6.1-6.2): its reference points
// move, its bearing or range stays. FixFromLops on `lops` then gives the fix.
// When `log` holds no run for the interval, `fallback` is used for all of it.
LopTransfer TransferLops(const std::vector<Lop>& lops, const MotionLog& log, GroundVector fallback);

}  // namespace lop
