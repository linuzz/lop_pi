#include "running_fix.h"

#include <algorithm>
#include <cmath>

namespace lop {
namespace {

// Vectors this close are one leg, so steady motion stores one sample.
constexpr double kSameCourseDeg = 0.5;
constexpr double kSameSpeedKn = 0.05;
// A clock that steps back by more than this starts a new history.
constexpr double kClockSlackS = 5.0;
// A shorter run than this is no motion (about 2 m).
constexpr double kMinRunNm = 0.001;

GroundVector Clean(GroundVector ground) {
    if (!std::isfinite(ground.cog_deg) || !std::isfinite(ground.sog_kn) || ground.cog_deg < 0 ||
        ground.sog_kn < 0) {
        return {};
    }
    return ground;
}

bool SameVector(GroundVector a, GroundVector b) {
    const double turn = std::fabs(NormalizeLongitude(a.cog_deg - b.cog_deg));
    return turn <= kSameCourseDeg && std::fabs(a.sog_kn - b.sog_kn) <= kSameSpeedKn;
}

}  // namespace

void MotionLog::Record(double time_s, GroundVector ground, bool known) {
    if (!std::isfinite(time_s)) {
        return;
    }
    const Sample sample{time_s, known ? Clean(ground) : GroundVector{}, known};
    if (!m_samples.empty() && time_s < m_samples.back().time_s - kClockSlackS) {
        Clear();  // the clock went back: the old times mean nothing now
    }
    if (m_samples.empty()) {
        m_samples.push_back(sample);
        return;
    }
    Sample& last = m_samples.back();
    if (last.known != sample.known || !SameVector(last.ground, sample.ground)) {
        if (time_s <= last.time_s) {
            last.ground = sample.ground;
            last.known = sample.known;
        } else {
            m_samples.push_back(sample);
        }
    }
    // Drop what is older than the window, but keep the sample in force at its
    // start; then keep to the cap.
    const double window_start = time_s - kMotionKeepS;
    std::size_t drop = 0;
    while (drop + 1 < m_samples.size() && m_samples[drop + 1].time_s <= window_start) {
        ++drop;
    }
    if (m_samples.size() - drop > kMotionMaxSamples) {
        drop = m_samples.size() - kMotionMaxSamples;
    }
    m_samples.erase(m_samples.begin(), m_samples.begin() + static_cast<std::ptrdiff_t>(drop));
}

void MotionLog::Clear() { m_samples.clear(); }

std::vector<MotionLog::Leg> MotionLog::Legs(double t0, double t1, GroundVector fallback) const {
    std::vector<Leg> legs;
    if (!std::isfinite(t0) || !std::isfinite(t1) || t1 <= t0) {
        return legs;
    }
    const GroundVector other = Clean(fallback);
    auto add = [&legs](GroundVector ground, double seconds) {
        if (seconds > 0 && ground.sog_kn > 0) {
            legs.push_back({ground.cog_deg, ground.sog_kn * seconds / 3600.0});
        }
    };
    // Before the first sample the motion is not recorded.
    const double first = m_samples.empty() ? t1 : m_samples.front().time_s;
    add(other, std::min(t1, first) - t0);
    for (std::size_t i = 0; i < m_samples.size(); ++i) {
        const double from = std::max(t0, m_samples[i].time_s);
        const double to = i + 1 < m_samples.size() ? std::min(t1, m_samples[i + 1].time_s) : t1;
        add(m_samples[i].known ? m_samples[i].ground : other, to - from);
    }
    return legs;
}

LatLon MotionLog::Advance(LatLon from, double t0, double t1, GroundVector fallback) const {
    LatLon at = from;
    for (const Leg& leg : Legs(t0, t1, fallback)) {
        at = RhumbDestination(at, leg.course_deg, leg.distance_nm);
    }
    return at;
}

double MotionLog::DistanceRun(double t0, double t1, GroundVector fallback) const {
    double total = 0;
    for (const Leg& leg : Legs(t0, t1, fallback)) {
        total += leg.distance_nm;
    }
    return total;
}

LopTransfer TransferLops(const std::vector<Lop>& lops, const MotionLog& log, GroundVector fallback) {
    LopTransfer out;
    out.lops = lops;
    // The same pick as FixFromLops: the last three ready LOPs.
    std::vector<std::size_t> used;
    for (std::size_t i = lops.size(); i > 0 && used.size() < 3; --i) {
        if (CheckLop(lops[i - 1]) == LopStatus::Ready) {
            used.push_back(i - 1);
        }
    }
    if (used.size() < 2) {
        return out;
    }
    std::reverse(used.begin(), used.end());

    double earliest = lops[used.front()].time_s;
    double latest = earliest;
    for (const std::size_t i : used) {
        earliest = std::min(earliest, lops[i].time_s);
        latest = std::max(latest, lops[i].time_s);
    }
    out.time_s = latest;
    out.interval_s = latest - earliest;
    out.long_interval = out.interval_s > kLongRunS;

    bool running = out.interval_s >= kRunningFixMinS;
    for (std::size_t a = 0; a < used.size() && !running; ++a) {
        for (std::size_t b = a + 1; b < used.size() && !running; ++b) {
            const Lop& one = lops[used[a]];
            const Lop& two = lops[used[b]];
            running = one.type == LopType::Bearing && two.type == LopType::Bearing &&
                      one.time_s != two.time_s &&
                      RhumbInverse(one.object, two.object).distance_nm <= kSameObjectNm;
        }
    }
    if (!running) {
        return out;
    }
    // DR ran with no speed typed: the history holds no run, so the motion in
    // force now stands for the whole interval.
    const MotionLog none;
    const MotionLog& run = log.DistanceRun(earliest, latest, fallback) < kMinRunNm ? none : log;
    const double run_nm = run.DistanceRun(earliest, latest, fallback);
    if (run_nm < kMinRunNm) {
        out.status = TransferStatus::NoMotion;
        return out;
    }
    out.status = TransferStatus::Ok;
    out.run_nm = run_nm;
    for (const std::size_t i : used) {
        Lop& line = out.lops[i];
        if (line.time_s >= latest) {
            continue;
        }
        line.object = run.Advance(line.object, line.time_s, latest, fallback);
        if (line.has_object2) {
            line.object2 = run.Advance(line.object2, line.time_s, latest, fallback);
        }
        line.time_s = latest;
        out.moved.push_back(static_cast<int>(i));
    }
    return out;
}

}  // namespace lop
