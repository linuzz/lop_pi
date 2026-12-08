#pragma once

#include "override_border.h"

#include <wx/dc.h>
#include <wx/font.h>
#include <wx/string.h>

namespace lop {

// The Override GPS frame and label over a whole canvas, in the DC path
// (no OpenGL) and in the OpenGL path (desktop compatibility profile, or
// OpenGL ES 2 on Android).
void DrawOverrideDC(wxDC& dc, int width, int height, int thickness, ChartScheme scheme, const wxFont& font,
                    const wxString& label, double scale);
void DrawOverrideGL(int width, int height, int thickness, ChartScheme scheme, const wxFont& font,
                    const wxString& label, double scale);

}  // namespace lop
