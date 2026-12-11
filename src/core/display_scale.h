#pragma once

#include <algorithm>
#include <cmath>
#include <string>

namespace lop {

// Tamanhos em pixel do plugin foram pensados para o desktop a 96 dpi.
// No Android o OpenCPN desenha em pixels físicos (o SM-S938B tem ~17,7 px/mm)
// e o FromDIP do wxQt 3.1.0 não escala nada. A escala leva um tamanho do
// desktop ao mesmo tamanho físico na tela do aparelho. No desktop vale 1.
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

// O OpenCPN Android informa a largura física (PlugInGetDisplaySizeMM) da
// orientação em que mediu; não está confirmado se ela acompanha a rotação.
// Usa a largura atual; se a densidade sair do que telas reais têm
// (3 a 30 px/mm), tenta o lado menor, que é a largura em retrato.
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

// Arredonda e nunca zera um tamanho que não era zero.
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

// Milímetros na tela em pixels: o dedo precisa de alvos de alguns milímetros,
// não de pixels do desktop. A escala é a de TouchScaleFromDisplay.
inline double TouchPx(double mm, double scale) {
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    const double m = std::isfinite(mm) && mm > 0.0 ? mm : 0.0;
    return m * kDesktopPxPerMm * s;
}

inline int TouchPxInt(double mm, double scale) {
    const double px = TouchPx(mm, scale);
    return px <= 0.0 ? 0 : std::max(1, static_cast<int>(std::lround(px)));
}

// Tamanhos dos controles do painel no toque (Android e tablet).
constexpr double kTouchCheckMm = 7.0;  // LOP: every control at least 7 mm (cycle 001 AC8)
constexpr double kTouchButtonMm = 9.0;
constexpr double kTouchScrollBarMm = 8.0;
constexpr double kTouchFieldMm = 18.0;

struct TouchSizes {
    int check = 0;       // lado da caixa de marcar
    int button = 0;      // altura mínima e lado dos botões − e +
    int scroll_bar = 0;  // largura da barra de rolagem
    int field = 0;       // largura mínima do campo numérico
};

inline TouchSizes TouchSizesFor(double scale) {
    TouchSizes out;
    out.check = TouchPxInt(kTouchCheckMm, scale);
    out.button = TouchPxInt(kTouchButtonMm, scale);
    out.scroll_bar = TouchPxInt(kTouchScrollBarMm, scale);
    out.field = TouchPxInt(kTouchFieldMm, scale);
    return out;
}

// Folha de estilo do Qt para o painel no toque. O wxQt 3.1.0 desenha caixa,
// setas e barra no tamanho do desktop (menos de 1 mm no aparelho).
inline std::string TouchStyleSheet(const TouchSizes& sizes) {
    const std::string check = std::to_string(sizes.check);
    const std::string button = std::to_string(sizes.button);
    const std::string bar = std::to_string(sizes.scroll_bar);
    return "QCheckBox::indicator { width: " + check + "px; height: " + check + "px; }\n"
           "QPushButton { min-height: " + button + "px; }\n"
           "QScrollBar:vertical { width: " + bar + "px; }\n"
           "QScrollBar::handle:vertical { min-height: " + button + "px; }\n";
}

// Retângulo simples em pixels de tela, Y para baixo.
struct PxRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int Right() const { return x + width; }
    int Bottom() const { return y + height; }
};

// Painel do Android: largura toda da área útil, preso embaixo, com no
// máximo a fração pedida da altura (o resto da carta continua visível) e
// pelo menos a altura mínima, se couber. Em paisagem e no tablet vale a
// mesma regra; o conteúdo rola dentro do painel.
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

}  // namespace lop
