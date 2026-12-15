#include "display_scale.h"
#include "test_support.h"
#include "touch_input.h"

#include <cstdint>

namespace {

void RepeatTapGuard() {
    lop::RepeatGuard guard;
    constexpr std::uintptr_t kCtrlA = 0x1001;
    constexpr std::uintptr_t kCtrlB = 0x1002;

    // First tap always passes.
    CHECK(!lop::IsRepeatedTap(guard, kCtrlA, 1000));
    // Burst repeats within the 350 ms sliding window are suppressed.
    CHECK(lop::IsRepeatedTap(guard, kCtrlA, 1200));
    CHECK(lop::IsRepeatedTap(guard, kCtrlA, 1450));
    // Tap at or beyond the window passes again.
    CHECK(!lop::IsRepeatedTap(guard, kCtrlA, 1800));
    // Different control or null control is never treated as a repeat.
    CHECK(!lop::IsRepeatedTap(guard, kCtrlB, 1900));
    CHECK(!lop::IsRepeatedTap(guard, 0, 2000));
    CHECK(!lop::IsRepeatedTap(guard, 0, 2100));
}

void ScrollBoundsAndClamping() {
    // Content shorter than or equal to viewport requires no scrolling.
    CHECK(lop::ScrollMaxUnits(500, 934, 75) == 0);
    CHECK(lop::ScrollMaxUnits(934, 934, 75) == 0);

    // Content taller than viewport rounds up cleanly.
    CHECK(lop::ScrollMaxUnits(1980, 934, 75) == 14);
    CHECK(lop::ScrollMaxUnits(1000, 850, 75) == 2);
    CHECK(lop::ScrollMaxUnits(851, 850, 75) == 1);

    // Zero or negative dimensions return 0 without divide-by-zero.
    CHECK(lop::ScrollMaxUnits(0, 934, 75) == 0);
    CHECK(lop::ScrollMaxUnits(-100, 934, 75) == 0);
    CHECK(lop::ScrollMaxUnits(1980, 0, 75) == 0);
    CHECK(lop::ScrollMaxUnits(1980, -10, 75) == 0);
    CHECK(lop::ScrollMaxUnits(1980, 934, 0) == 0);
    CHECK(lop::ScrollMaxUnits(1980, 934, -5) == 0);

    // ClampScrollUnit handles negatives, in-range, overflow, and max_y <= 0.
    CHECK(lop::ClampScrollUnit(-1, 14) == 0);
    CHECK(lop::ClampScrollUnit(-100, 14) == 0);
    CHECK(lop::ClampScrollUnit(0, 14) == 0);
    CHECK(lop::ClampScrollUnit(7, 14) == 7);
    CHECK(lop::ClampScrollUnit(14, 14) == 14);
    CHECK(lop::ClampScrollUnit(15, 14) == 14);
    CHECK(lop::ClampScrollUnit(999, 14) == 14);
    CHECK(lop::ClampScrollUnit(5, 0) == 0);
    CHECK(lop::ClampScrollUnit(5, -3) == 0);
    CHECK(lop::ClampScrollUnit(-2, 0) == 0);
}

void ScrollSteps() {
    // Line step: ~1/4 viewport with floor >= 2 units.
    CHECK(lop::TouchScrollLineStep(934, 75) == 3);
    CHECK(lop::TouchScrollLineStep(200, 75) == 2);
    CHECK(lop::TouchScrollLineStep(50, 75) == 2);
    CHECK(lop::TouchScrollLineStep(0, 75) == 0);
    CHECK(lop::TouchScrollLineStep(-100, 75) == 0);
    CHECK(lop::TouchScrollLineStep(934, 0) == 0);
    CHECK(lop::TouchScrollLineStep(934, -10) == 0);

    // Page step: ~4/5 viewport with floor >= 1 unit.
    CHECK(lop::TouchScrollPageStep(934, 75) == 9);
    CHECK(lop::TouchScrollPageStep(50, 75) == 1);
    CHECK(lop::TouchScrollPageStep(0, 75) == 0);
    CHECK(lop::TouchScrollPageStep(-100, 75) == 0);
    CHECK(lop::TouchScrollPageStep(934, 0) == 0);
    CHECK(lop::TouchScrollPageStep(934, -10) == 0);
}

void ScrollTargets() {
    constexpr int kVirtual = 1980;
    constexpr int kViewport = 934;
    constexpr int kUnit = 75;
    constexpr int kMaxY = 14;

    // Up at top stays 0.
    CHECK(lop::StepScrollTarget(0, -1, 3, kMaxY) == 0);
    CHECK(lop::ScrollLineTarget(0, -1, kVirtual, kViewport, kUnit) == 0);
    CHECK(lop::ScrollPageTarget(0, -1, kVirtual, kViewport, kUnit) == 0);

    // Down past bottom clamps at max_y.
    CHECK(lop::StepScrollTarget(10, 1, 9, kMaxY) == kMaxY);
    CHECK(lop::ScrollLineTarget(12, 1, kVirtual, kViewport, kUnit) == kMaxY);
    CHECK(lop::ScrollPageTarget(10, 1, kVirtual, kViewport, kUnit) == kMaxY);

    // Normal forward and backward steps.
    CHECK(lop::StepScrollTarget(0, 1, 3, kMaxY) == 3);
    CHECK(lop::ScrollLineTarget(3, 1, kVirtual, kViewport, kUnit) == 6);
    CHECK(lop::ScrollLineTarget(6, -1, kVirtual, kViewport, kUnit) == 3);
    CHECK(lop::ScrollPageTarget(0, 1, kVirtual, kViewport, kUnit) == 9);
    CHECK(lop::ScrollPageTarget(9, -1, kVirtual, kViewport, kUnit) == 0);

    // Content shorter than viewport (max_y = 0) returns 0 for both directions.
    CHECK(lop::StepScrollTarget(0, 1, 3, 0) == 0);
    CHECK(lop::StepScrollTarget(5, -1, 3, 0) == 0);
    CHECK(lop::ScrollLineTarget(0, 1, 500, kViewport, kUnit) == 0);
    CHECK(lop::ScrollLineTarget(0, -1, 500, kViewport, kUnit) == 0);
    CHECK(lop::ScrollPageTarget(0, 1, 500, kViewport, kUnit) == 0);
    CHECK(lop::ScrollPageTarget(0, -1, 500, kViewport, kUnit) == 0);

    // Zero or negative viewport/unit returns 0 without divide-by-zero.
    CHECK(lop::ScrollLineTarget(5, 1, kVirtual, 0, kUnit) == 0);
    CHECK(lop::ScrollLineTarget(5, 1, kVirtual, kViewport, 0) == 0);
    CHECK(lop::ScrollLineTarget(5, -1, kVirtual, -10, -5) == 0);
    CHECK(lop::ScrollPageTarget(5, 1, kVirtual, 0, kUnit) == 0);
    CHECK(lop::ScrollPageTarget(5, 1, kVirtual, kViewport, 0) == 0);
    CHECK(lop::ScrollPageTarget(5, -1, kVirtual, -10, -5) == 0);

    // Out-of-range initial current_y is clamped safely before stepping.
    CHECK(lop::StepScrollTarget(-5, 1, 3, kMaxY) == 3);
    CHECK(lop::StepScrollTarget(-5, -1, 3, kMaxY) == 0);
    CHECK(lop::StepScrollTarget(50, -1, 3, kMaxY) == 11);
    CHECK(lop::StepScrollTarget(50, 1, 3, kMaxY) == kMaxY);
    CHECK(lop::ScrollLineTarget(-4, 1, kVirtual, kViewport, kUnit) == 3);
    CHECK(lop::ScrollLineTarget(99, -1, kVirtual, kViewport, kUnit) == 11);
    CHECK(lop::ScrollPageTarget(-4, 1, kVirtual, kViewport, kUnit) == 9);
    CHECK(lop::ScrollPageTarget(99, -1, kVirtual, kViewport, kUnit) == 5);

    // Zero direction or non-positive step keeps clamped current_y.
    CHECK(lop::StepScrollTarget(5, 0, 3, kMaxY) == 5);
    CHECK(lop::StepScrollTarget(5, 1, 0, kMaxY) == 5);
}

void WrapWidthHysteresis() {
    constexpr int kMinValid = 80;
    constexpr int kMinWrap = 160;
    constexpr int kHyst = 140;

    // Pre-layout widths below min_valid_px are ignored.
    CHECK(lop::NextWrapWidth(840, 40, kMinValid, kMinWrap, kHyst) == 840);
    CHECK(lop::NextWrapWidth(840, 79, kMinValid, kMinWrap, kHyst) == 840);
    CHECK(lop::NextWrapWidth(0, 40, kMinValid, kMinWrap, kHyst) == 0);

    // Zero or negative available_px keeps current_wrap (or 0 when current_wrap <= 0).
    CHECK(lop::NextWrapWidth(840, 0, kMinValid, kMinWrap, kHyst) == 840);
    CHECK(lop::NextWrapWidth(840, -50, kMinValid, kMinWrap, kHyst) == 840);
    CHECK(lop::NextWrapWidth(0, 0, kMinValid, kMinWrap, kHyst) == 0);
    CHECK(lop::NextWrapWidth(-10, -5, kMinValid, kMinWrap, kHyst) == 0);

    // Initial current_wrap <= 0 adopts available_px, floored at min_wrap_px.
    CHECK(lop::NextWrapWidth(0, 980, kMinValid, kMinWrap, kHyst) == 980);
    CHECK(lop::NextWrapWidth(-1, 100, kMinValid, kMinWrap, kHyst) == kMinWrap);

    // Narrowing applies immediately and respects min_wrap_px floor.
    CHECK(lop::NextWrapWidth(980, 840, kMinValid, kMinWrap, kHyst) == 840);
    CHECK(lop::NextWrapWidth(980, 100, kMinValid, kMinWrap, kHyst) == kMinWrap);

    // Widening within hysteresis keeps current_wrap; 980 -> 840 -> 980 -> 840 converges without oscillation.
    int wrap = 0;
    wrap = lop::NextWrapWidth(wrap, 980, kMinValid, kMinWrap, kHyst);
    CHECK(wrap == 980);
    wrap = lop::NextWrapWidth(wrap, 840, kMinValid, kMinWrap, kHyst);
    CHECK(wrap == 840);
    wrap = lop::NextWrapWidth(wrap, 980, kMinValid, kMinWrap, kHyst);
    CHECK(wrap == 840);
    wrap = lop::NextWrapWidth(wrap, 840, kMinValid, kMinWrap, kHyst);
    CHECK(wrap == 840);
    wrap = lop::NextWrapWidth(wrap, 980, kMinValid, kMinWrap, kHyst);
    CHECK(wrap == 840);

    // Widening beyond hysteresis adopts the new width.
    CHECK(lop::NextWrapWidth(840, 981, kMinValid, kMinWrap, kHyst) == 981);
    CHECK(lop::NextWrapWidth(840, 1900, kMinValid, kMinWrap, kHyst) == 1900);
}

void SwipeScrollTracking() {
    lop::TouchSwipeState swipe;
    int target = -1;

    // Inactive swipe returns false.
    CHECK(!lop::UpdateTouchSwipe(swipe, 450, 40, 10, 100, target));
    CHECK(!lop::EndTouchSwipe(swipe));

    // Tap (motion below slop) does not enter drag and EndTouchSwipe returns false.
    lop::BeginTouchSwipe(swipe, 500, 20);
    CHECK(!lop::UpdateTouchSwipe(swipe, 461, 40, 10, 100, target));
    CHECK(!lop::UpdateTouchSwipe(swipe, 539, 40, 10, 100, target));
    CHECK(!lop::EndTouchSwipe(swipe));
    CHECK(!swipe.active);

    // Crossing slop starts drag at current scroll_y without jumping.
    lop::BeginTouchSwipe(swipe, 500, 20);
    CHECK(lop::UpdateTouchSwipe(swipe, 460, 40, 10, 100, target));
    CHECK(target == 20);
    CHECK(swipe.dragging);

    // Dragging finger upward scrolls down; reversing downward scrolls up.
    CHECK(lop::UpdateTouchSwipe(swipe, 410, 40, 10, 100, target));
    CHECK(target == 25);
    CHECK(lop::UpdateTouchSwipe(swipe, 510, 40, 10, 100, target));
    CHECK(target == 15);

    // Clamps to [0, max_y].
    CHECK(lop::UpdateTouchSwipe(swipe, 900, 40, 10, 100, target));
    CHECK(target == 0);
    CHECK(lop::UpdateTouchSwipe(swipe, -2000, 40, 10, 100, target));
    CHECK(target == 100);

    // EndTouchSwipe returns true after drag and resets state cleanly.
    CHECK(lop::EndTouchSwipe(swipe));
    CHECK(!lop::EndTouchSwipe(swipe));
    CHECK(!lop::UpdateTouchSwipe(swipe, 400, 40, 10, 100, target));

    // Zero or negative unit_px / max_y returns false without divide-by-zero.
    lop::BeginTouchSwipe(swipe, 500, 20);
    CHECK(!lop::UpdateTouchSwipe(swipe, 400, 40, 0, 100, target));
    CHECK(!lop::UpdateTouchSwipe(swipe, 400, 40, -5, 100, target));
    CHECK(!lop::UpdateTouchSwipe(swipe, 400, 40, 10, 0, target));
    CHECK(!lop::UpdateTouchSwipe(swipe, 400, 40, 10, -2, target));
    CHECK(!lop::EndTouchSwipe(swipe));
}

void DesktopScrollSizing() {
    // Content fits on screen: aligns height to scroll_unit without scrollbar width.
    const lop::ScrollBoxSize fits = lop::DesktopScrollMinSize(320, 610, 1800, 900, 16, 17);
    CHECK(fits.width == 320);
    CHECK(fits.height == 624);
    CHECK(!fits.needs_vscroll);

    // Content taller than max_h: clamps height and reserves vertical scrollbar width.
    const lop::ScrollBoxSize tall = lop::DesktopScrollMinSize(320, 950, 1800, 900, 16, 17);
    CHECK(tall.width == 337);
    CHECK(tall.height == 900);
    CHECK(tall.needs_vscroll);

    // Borderline case where aligned_h > max_h (898 -> 912 > 900): triggers scrollbar room.
    const lop::ScrollBoxSize edge = lop::DesktopScrollMinSize(320, 898, 1800, 900, 16, 17);
    CHECK(edge.width == 337);
    CHECK(edge.height == 900);
    CHECK(edge.needs_vscroll);

    // Width never exceeds max_w even with scrollbar added.
    const lop::ScrollBoxSize capped = lop::DesktopScrollMinSize(320, 600, 330, 500, 16, 17);
    CHECK(capped.width == 330);
    CHECK(capped.height == 500);
    CHECK(capped.needs_vscroll);

    // Zero or non-positive bounds stay safe without divide-by-zero or negatives.
    const lop::ScrollBoxSize empty = lop::DesktopScrollMinSize(0, 0, 0, 0, 0, -5);
    CHECK(empty.width == 0);
    CHECK(empty.height == 0);
    CHECK(!empty.needs_vscroll);
}

}  // namespace

void RunTouchTests() {
    RepeatTapGuard();
    ScrollBoundsAndClamping();
    ScrollSteps();
    ScrollTargets();
    WrapWidthHysteresis();
    SwipeScrollTracking();
    DesktopScrollSizing();
}
