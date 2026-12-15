#pragma once

#include <algorithm>
#include <cmath>
#include <string>

namespace lop {

// Plugin pixel sizes are authored for desktop at 96 dpi. On Android, OpenCPN
// draws in physical pixels (SM-S938B is ~17.7 px/mm) and wxQt 3.1.0 FromDIP
// does not scale. This factor maps a desktop size to the same physical size
// on the device screen (1.0 on desktop).
constexpr double kDesktopPxPerMm = 96.0 / 25.4;
constexpr double kMinTouchScale = 1.0;
constexpr double kMaxTouchScale = 6.0;

inline double TouchScaleFromDisplay(int width_px, double width_mm) {
    if (width_px <= 0 || !std::isfinite(width_mm) || width_mm <= 0.0) {
        return 1.0;
    }
    const double scale = (static_cast<double>(width_px) / width_mm) / kDesktopPxPerMm;
    if (!std::isfinite(scale)) {
        return 1.0;
    }
    return std::clamp(scale, kMinTouchScale, kMaxTouchScale);
}

// OpenCPN Android reports the physical width (PlugInGetDisplaySizeMM) from
// the orientation it measured; it may not follow rotation. Use the current
// width; if the density falls outside real screen bounds (3 to 30 px/mm),
// fall back to the shorter side (portrait width).
constexpr double kMinPlausiblePxPerMm = 3.0;
constexpr double kMaxPlausiblePxPerMm = 30.0;

inline double TouchScaleFromDisplayDims(int width_px, int height_px, double width_mm) {
    if (width_px <= 0 || !std::isfinite(width_mm) || width_mm <= 0.0) {
        return 1.0;
    }
    const double current = static_cast<double>(width_px) / width_mm;
    if (current >= kMinPlausiblePxPerMm && current <= kMaxPlausiblePxPerMm) {
        return TouchScaleFromDisplay(width_px, width_mm);
    }
    const int shorter = height_px > 0 ? std::min(width_px, height_px) : width_px;
    const double portrait = static_cast<double>(shorter) / width_mm;
    if (portrait >= kMinPlausiblePxPerMm && portrait <= kMaxPlausiblePxPerMm) {
        return TouchScaleFromDisplay(shorter, width_mm);
    }
    return TouchScaleFromDisplay(width_px, width_mm);
}

// Round to pixels without collapsing a non-zero size to zero.
inline int ScalePx(int px, double scale) {
    if (px == 0) {
        return 0;
    }
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    const int scaled = static_cast<int>(std::lround(static_cast<double>(px) * s));
    if (scaled == 0) {
        return px > 0 ? 1 : -1;
    }
    return scaled;
}

inline float ScalePxF(float px, double scale) {
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    return static_cast<float>(static_cast<double>(px) * s);
}

// Convert physical millimeters on screen to pixels: touch targets need
// physical millimeters, not desktop pixels. Scale comes from TouchScaleFromDisplay.
inline double TouchPx(double mm, double scale) {
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    const double m = std::isfinite(mm) && mm > 0.0 ? mm : 0.0;
    return m * kDesktopPxPerMm * s;
}

inline int TouchPxInt(double mm, double scale) {
    const double px = TouchPx(mm, scale);
    return px <= 0.0 ? 0 : std::max(1, static_cast<int>(std::lround(px)));
}

// Panel control sizes on touch screens (Android and tablet).
constexpr double kTouchCheckMm = 7.0;  // LOP: every control at least 7 mm (cycle 001 AC8)
constexpr double kTouchButtonMm = 9.0;
constexpr double kTouchScrollBarMm = 8.0;
constexpr double kTouchFieldMm = 18.0;

struct TouchSizes {
    int check = 0;       // checkbox indicator side
    int button = 0;      // minimum button height and square button side
    int scroll_bar = 0;  // vertical scroll bar width
    int field = 0;       // minimum numeric field width
};

inline TouchSizes TouchSizesFor(double scale) {
    TouchSizes out;
    out.check = TouchPxInt(kTouchCheckMm, scale);
    out.button = TouchPxInt(kTouchButtonMm, scale);
    out.scroll_bar = TouchPxInt(kTouchScrollBarMm, scale);
    out.field = TouchPxInt(kTouchFieldMm, scale);
    return out;
}

// Qt stylesheet for the touch panel. wxQt 3.1.0 otherwise draws checkboxes,
// arrows, and scroll bars at desktop pixel sizes (under 1 mm on a phone).
inline std::string TouchStyleSheet(const TouchSizes& sizes) {
    const std::string check = std::to_string(sizes.check);
    const std::string button = std::to_string(sizes.button);
    const std::string bar = std::to_string(sizes.scroll_bar);
    return "QCheckBox::indicator { width: " + check + "px; height: " + check + "px; }\n"
           "QPushButton { min-height: " + button + "px; }\n"
           "QScrollBar:vertical { width: " + bar + "px; }\n"
           "QScrollBar::handle:vertical { min-height: " + button + "px; }\n";
}

// Simple rectangle in screen pixels, Y increasing downward.
struct PxRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int Right() const { return x + width; }
    int Bottom() const { return y + height; }
};

// Android panel: full work-area width, anchored to the bottom, capped at the
// requested height fraction (so the chart remains visible) and at least
// min_height when it fits. Landscape and tablets follow the same rule; content
// scrolls inside the panel.
inline PxRect BottomSheetRect(const PxRect& work_area, int content_height, double max_fraction, int min_height) {
    PxRect out;
    if (work_area.width <= 0 || work_area.height <= 0) {
        return out;
    }
    const double fraction = std::isfinite(max_fraction) ? std::clamp(max_fraction, 0.1, 1.0) : 0.5;
    const int cap = std::max(1, static_cast<int>(std::lround(work_area.height * fraction)));
    const int floor_h = std::clamp(min_height, 1, work_area.height);
    int height = std::max(content_height, 1);
    height = std::min(height, cap);
    height = std::max(height, std::min(floor_h, cap));
    out.x = work_area.x;
    out.width = work_area.width;
    out.height = height;
    out.y = work_area.Bottom() - height;
    return out;
}

// Update label wrap width from available scroll-room width with hysteresis.
// Ignores pre-layout widths below min_valid_px, narrows immediately so controls
// stay clear of the scroll bar, and widens only when available width grows by
// more than widen_hysteresis_px (avoiding scroll-bar show/hide oscillation).
inline int NextWrapWidth(int current_wrap, int available_px, int min_valid_px, int min_wrap_px,
                         int widen_hysteresis_px) {
    const int min_valid = min_valid_px > 0 ? min_valid_px : 1;
    if (available_px < min_valid) {
        return current_wrap > 0 ? current_wrap : 0;
    }
    const int floor_w = min_wrap_px > 0 ? min_wrap_px : 1;
    const int target = available_px < floor_w ? floor_w : available_px;
    if (current_wrap <= 0) {
        return target;
    }
    if (target < current_wrap) {
        return target;
    }
    const int hyst = widen_hysteresis_px > 0 ? widen_hysteresis_px : 0;
    if (static_cast<long long>(target) - current_wrap > hyst) {
        return target;
    }
    return current_wrap;
}

struct ScrollBoxSize {
    int width = 0;
    int height = 0;
    bool needs_vscroll = false;
};

// Desktop scrolled-panel minimum size: keeps the full content width visible,
// aligns height up to a multiple of `scroll_unit` when it fits so wxScrolledWindow
// does not show a spurious 1-unit scroll bar, and adds `vscroll_w` to width
// whenever height is clamped to `max_height` (so the scroll bar sits beside
// controls instead of cropping them).
inline ScrollBoxSize DesktopScrollMinSize(int content_w, int content_h, int max_w, int max_h, int scroll_unit,
                                          int vscroll_w) {
    ScrollBoxSize out;
    const int cw = std::max(0, content_w);
    const int ch = std::max(0, content_h);
    const int unit = std::max(1, scroll_unit);
    const int bar = std::max(0, vscroll_w);
    const int aligned_h = ch > 0 ? ((ch + unit - 1) / unit) * unit : 0;
    const bool clamp_h = max_h > 0 && aligned_h > max_h;
    out.needs_vscroll = clamp_h;
    out.height = clamp_h ? max_h : aligned_h;
    int w = cw + (clamp_h ? bar : 0);
    if (max_w > 0 && w > max_w) {
        w = max_w;
    }
    out.width = w;
    return out;
}

}  // namespace lop
