#pragma once

#include "override_border.h"

#include <wx/dc.h>
#include <wx/font.h>
#include <wx/string.h>

#include <array>
#include <vector>

namespace lop {

// The Override GPS frame and label over a whole canvas, in the DC path
// (no OpenGL) and in the OpenGL path (desktop compatibility profile, or
// OpenGL ES 2 on Android).
void DrawOverrideDC(wxDC& dc, int width, int height, int thickness, ChartScheme scheme, const wxFont& font,
                    const wxString& label, double scale);
void DrawOverrideGL(int width, int height, int thickness, ChartScheme scheme, const wxFont& font,
                    const wxString& label, double scale);

// Lines of position and the fix, in canvas pixels. Lines are polylines;
// marks are tapped objects; the fix is a dot in a circle (a plotting
// convention, Bowditch). Checked in 0.3.0: INT 1 (Carta 12.000, 5th ed.
// 2022) and MSC.1/Circ.1609 have no symbol for a fix, EP, DR or plotted LOP
// (README "Chart marks"), so these stay as they are.
struct LopPx {
    double x = 0;
    double y = 0;
};
struct LopOverlay {
    std::vector<std::vector<LopPx>> lines;
    std::vector<LopPx> marks;
    bool has_triangle = false;
    std::array<LopPx, 3> triangle{};
    bool has_fix = false;
    LopPx fix;
};
void DrawLopsDC(wxDC& dc, const LopOverlay& overlay, ChartScheme scheme, double scale);
void DrawLopsGL(int width, int height, const LopOverlay& overlay, ChartScheme scheme, double scale);

}  // namespace lop
