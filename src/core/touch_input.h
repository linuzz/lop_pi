#pragma once

#include <cstdint>
#include <limits>

namespace lop {

// Android (OpenCPN 5.14, wxQt 3.1.0): a single tap on the panel arrives as
// two or more clicks in under half a second (SM-S938B log: the same checkbox
// toggled four times in 0.54 s). A checkbox checked and unchecked itself, and
// a toggle button reverted to its previous state. This guard passes only the
// first click for each control in a rapid burst.
struct RepeatGuard {
    std::uintptr_t last_control = 0;
    long long last_ms = -1;
};

// 350 ms: repeats in one burst arrive 140-340 ms apart; two intentional
// taps on the same button arrived 420 ms apart (1.0.16 log).
constexpr long long kTouchRepeatWindowMs = 350;

// Returns true when the tap repeats the same control and must be discarded.
// The window slides with each repeat so an entire burst counts as one tap.
inline bool IsRepeatedTap(RepeatGuard& guard, std::uintptr_t control, long long now_ms,
                          long long window_ms = kTouchRepeatWindowMs) {
    const long long elapsed = now_ms - guard.last_ms;
    const bool repeat = guard.last_ms >= 0 && control != 0 && control == guard.last_control && elapsed >= 0 &&
                        elapsed < window_ms;
    guard.last_control = control;
    guard.last_ms = now_ms;
    return repeat;
}

// Maximum vertical scroll position in scroll units for a virtual height,
// visible viewport height, and pixels-per-unit scroll rate.
// Returns 0 when content fits or any dimension is non-positive.
inline int ScrollMaxUnits(int virtual_px, int viewport_px, int unit_px) {
    if (unit_px <= 0 || viewport_px <= 0 || virtual_px <= viewport_px) {
        return 0;
    }
    const long long excess = static_cast<long long>(virtual_px) - viewport_px;
    const long long units = (excess + unit_px - 1) / unit_px;
    if (units <= 0) {
        return 0;
    }
    const long long max_int = static_cast<long long>(std::numeric_limits<int>::max());
    return static_cast<int>(units > max_int ? max_int : units);
}

// Clamp a vertical scroll position (in scroll units) into [0, max_y].
inline int ClampScrollUnit(int pos, int max_y) {
    if (max_y <= 0 || pos <= 0) {
        return 0;
    }
    return pos > max_y ? max_y : pos;
}

// Touch line-scroll increment (~1/4 viewport height, at least 2 units).
// Returns 0 when viewport or scroll unit is non-positive.
inline int TouchScrollLineStep(int viewport_px, int unit_px) {
    if (viewport_px <= 0 || unit_px <= 0) {
        return 0;
    }
    const long long num = static_cast<long long>(viewport_px) + 2LL * unit_px;
    const long long den = 4LL * unit_px;
    const long long step = num / den;
    if (step < 2) {
        return 2;
    }
    const long long max_int = static_cast<long long>(std::numeric_limits<int>::max());
    return static_cast<int>(step > max_int ? max_int : step);
}

// Touch page-scroll increment (~4/5 viewport height, at least 1 unit).
// Returns 0 when viewport or scroll unit is non-positive.
inline int TouchScrollPageStep(int viewport_px, int unit_px) {
    if (viewport_px <= 0 || unit_px <= 0) {
        return 0;
    }
    const long long num = static_cast<long long>(viewport_px) * 4LL;
    const long long den = static_cast<long long>(unit_px) * 5LL;
    const long long step = num / den;
    if (step < 1) {
        return 1;
    }
    const long long max_int = static_cast<long long>(std::numeric_limits<int>::max());
    return static_cast<int>(step > max_int ? max_int : step);
}

// Apply a signed scroll step (direction < 0 up, > 0 down) and clamp to [0, max_y].
inline int StepScrollTarget(int current_y, int direction, int step_units, int max_y) {
    if (max_y <= 0) {
        return 0;
    }
    const int base = ClampScrollUnit(current_y, max_y);
    if (direction == 0 || step_units <= 0) {
        return base;
    }
    const long long delta =
        direction > 0 ? static_cast<long long>(step_units) : -static_cast<long long>(step_units);
    const long long next = static_cast<long long>(base) + delta;
    if (next <= 0) {
        return 0;
    }
    return next > max_y ? max_y : static_cast<int>(next);
}

// Next vertical scroll position for a touch line step, clamped to [0, max_y].
inline int ScrollLineTarget(int current_y, int direction, int virtual_px, int viewport_px, int unit_px) {
    const int max_y = ScrollMaxUnits(virtual_px, viewport_px, unit_px);
    const int step = TouchScrollLineStep(viewport_px, unit_px);
    return StepScrollTarget(current_y, direction, step, max_y);
}

// Next vertical scroll position for a touch page step, clamped to [0, max_y].
inline int ScrollPageTarget(int current_y, int direction, int virtual_px, int viewport_px, int unit_px) {
    const int max_y = ScrollMaxUnits(virtual_px, viewport_px, unit_px);
    const int step = TouchScrollPageStep(viewport_px, unit_px);
    return StepScrollTarget(current_y, direction, step, max_y);
}

// Tracks vertical finger-swipe scrolling inside a scrollable panel.
struct TouchSwipeState {
    bool active = false;
    bool dragging = false;
    int start_y = 0;
    int anchor_y = 0;
    int start_scroll_y = 0;
    int last_scroll_y = 0;
};

inline void BeginTouchSwipe(TouchSwipeState& state, int pointer_y, int scroll_y) {
    state.active = true;
    state.dragging = false;
    state.start_y = pointer_y;
    state.anchor_y = pointer_y;
    state.start_scroll_y = scroll_y;
    state.last_scroll_y = scroll_y;
}

// Advances a finger-swipe gesture and writes the clamped scroll target (in
// scroll units) when past slop_px. Returns true once dragging starts.
inline bool UpdateTouchSwipe(TouchSwipeState& state, int pointer_y, int slop_px, int unit_px, int max_y,
                             int& out_target_y) {
    if (!state.active || unit_px <= 0 || max_y <= 0) {
        return false;
    }
    if (!state.dragging) {
        const long long slop = slop_px > 0 ? static_cast<long long>(slop_px) : 1LL;
        const long long moved = static_cast<long long>(state.start_y) - pointer_y;
        const long long abs_moved = moved < 0 ? -moved : moved;
        if (abs_moved < slop) {
            return false;
        }
        state.dragging = true;
        state.anchor_y = pointer_y;
        state.start_scroll_y = ClampScrollUnit(state.start_scroll_y, max_y);
    }
    const long long delta_px = static_cast<long long>(state.anchor_y) - pointer_y;
    const long long half = static_cast<long long>(unit_px) / 2LL;
    const long long delta_units =
        delta_px >= 0 ? (delta_px + half) / unit_px : -((-delta_px + half) / unit_px);
    const long long raw_target = static_cast<long long>(state.start_scroll_y) + delta_units;
    int clamped = 0;
    if (raw_target > 0) {
        clamped = raw_target > max_y ? max_y : static_cast<int>(raw_target);
    }
    state.last_scroll_y = clamped;
    out_target_y = clamped;
    return true;
}

// Finishes a swipe gesture and returns true if it scrolled (crossed slop).
inline bool EndTouchSwipe(TouchSwipeState& state) {
    const bool was_dragging = state.active && state.dragging;
    state = TouchSwipeState{};
    return was_dragging;
}

}  // namespace lop
