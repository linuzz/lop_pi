#include "lop_pi.h"

#include "dash_line.h"
#include "display_scale.h"
#include "nmea_out.h"
#include "overlay_draw.h"
#include "toolbar_icon.h"

#include <wx/display.h>
#include <wx/fileconf.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/geometry.h>
#include <wx/image.h>
#include <wx/settings.h>
#include <wx/time.h>
#include <wx/datetime.h>
#include <wx/timer.h>
#include <wx/window.h>

#include "lop_i18n.h"

#include <algorithm>
#include <cmath>
#include <string>

class FeedTimer : public wxTimer {
public:
    explicit FeedTimer(lop_pi* owner) : m_owner(owner) {}
    void Notify() override {
        m_owner->OnTick();
        m_owner->RecordMotion();
    }

private:
    lop_pi* m_owner;
};

namespace {

struct ToolbarPalette {
    const char* infix;
    const char* plate;
    const char* glyph;
    const char* rollover;
    const char* toggled_plate;
    const char* toggled_glyph;
};

ToolbarPalette PaletteFor(PI_ColorScheme scheme) {
    switch (scheme) {
        case PI_GLOBAL_COLOR_SCHEME_DUSK:
            return {"dusk_", "#191919", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
        case PI_GLOBAL_COLOR_SCHEME_NIGHT:
            return {"night_", "#141414", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
        case PI_GLOBAL_COLOR_SCHEME_RGB:
        case PI_GLOBAL_COLOR_SCHEME_DAY:
        case PI_N_COLOR_SCHEMES:
        default:
            return {"", "#282828", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
    }
}

// OpenCPN caches the PNG of LoadSVG by file path only. The version and the
// scheme go into the name so a new drawing or scheme never reuses a stale PNG
// (lesson from NavTools 1.0.7).
wxString ToolbarSvgFile(const char* state) {
    return wxString::FromUTF8("lop_") + wxString::FromUTF8(LOP_VERSION) + "_" + wxString::FromUTF8(state) + ".svg";
}

wxString WriteToolbarSvg(const wxString& file_name, const char* plate, const char* glyph) {
    wxFileName file(wxFileName::GetTempDir(), file_name);
    wxFile output(file.GetFullPath(), wxFile::write);
    if (output.IsOpened()) {
        const std::string svg = lop::LopIconSvg(plate, glyph);
        output.Write(wxString::FromUTF8(svg.c_str(), svg.size()));
        output.Close();
    }
    return file.GetFullPath();
}

struct ToolbarSvgSet {
    wxString normal;
    wxString rollover;
    wxString toggled;
};

ToolbarSvgSet WriteToolbarIcons(PI_ColorScheme scheme) {
    const ToolbarPalette palette = PaletteFor(scheme);
    const std::string normal_state = std::string(palette.infix) + "normal";
    const std::string rollover_state = std::string(palette.infix) + "rollover";
    const std::string toggled_state = std::string(palette.infix) + "toggled";
    ToolbarSvgSet files;
    files.normal = WriteToolbarSvg(ToolbarSvgFile(normal_state.c_str()), palette.plate, palette.glyph);
    files.rollover = WriteToolbarSvg(ToolbarSvgFile(rollover_state.c_str()), palette.plate, palette.rollover);
    files.toggled =
        WriteToolbarSvg(ToolbarSvgFile(toggled_state.c_str()), palette.toggled_plate, palette.toggled_glyph);
    return files;
}

bool ToolbarIconsReady(const ToolbarSvgSet& files) {
    return !files.normal.empty() && wxFileName::FileExists(files.normal) && wxFileName::FileExists(files.rollover) &&
           wxFileName::FileExists(files.toggled);
}

#if defined(__OCPN__ANDROID__)
constexpr bool kTouchInput = true;
#else
constexpr bool kTouchInput = false;
#endif

// A heading older than this is stale: the typed heading takes over.
constexpr double kSensorStaleSeconds = 5.0;

lop::ChartScheme SchemeFrom(PI_ColorScheme scheme) {
    switch (scheme) {
        case PI_GLOBAL_COLOR_SCHEME_DUSK:
            return lop::ChartScheme::Dusk;
        case PI_GLOBAL_COLOR_SCHEME_NIGHT:
            return lop::ChartScheme::Night;
        case PI_GLOBAL_COLOR_SCHEME_RGB:
        case PI_GLOBAL_COLOR_SCHEME_DAY:
        case PI_N_COLOR_SCHEMES:
        default:
            return lop::ChartScheme::Day;
    }
}

constexpr const char* kConfigPath = "/PlugIns/lop_pi";

#if defined(__WXMSW__)
#define LOP_EXPORT __declspec(dllexport)
#else
#define LOP_EXPORT __attribute__((visibility("default")))
#endif

}  // namespace

extern "C" LOP_EXPORT opencpn_plugin* create_pi(void* plugin_manager) { return new lop_pi(plugin_manager); }

extern "C" LOP_EXPORT void destroy_pi(opencpn_plugin* plugin) { delete plugin; }

lop_pi::lop_pi(void* plugin_manager) : opencpn_plugin_118(plugin_manager) { EnsureLocaleCatalog(); }

lop_pi::~lop_pi() {
    if (m_timer) {
        m_timer->Stop();
    }
}

int lop_pi::Init() {
    // First of all: if OpenCPN died while Override GPS was on, give the
    // owner's comm priorities back. Override always starts off.
    m_priority.Recover(GetOCPNConfigObject());
    m_override = false;
    m_override_available = lop::PriorityOverride::Available();
    EnsureLocaleCatalog();
    LoadConfig();
    m_tool_id = InstallToolbarTool();
    m_timer = std::make_unique<FeedTimer>(this);
    m_timer->Start(1000);
    return WANTS_CONFIG | INSTALLS_TOOLBAR_TOOL | WANTS_NMEA_EVENTS | WANTS_OVERLAY_CALLBACK |
           WANTS_OPENGL_OVERLAY_CALLBACK | WANTS_MOUSE_EVENTS;
}

bool lop_pi::DeInit() {
    if (m_timer) {
        m_timer->Stop();
    }
    SetOverride(false);
    SaveConfig();
    if (m_panel) {
        // Deleted now, not with Destroy(): Destroy() only queues the delete
        // for the next idle time, and when the plugin is updated OpenCPN
        // unloads this library first, so the queued delete ran code that
        // was gone and OpenCPN crashed (owner, Win32 and Android).
        m_panel->Hide();
        delete m_panel;
        m_panel = nullptr;
    }
    if (m_tool_id >= 0) {
        RemovePlugInTool(m_tool_id);
        m_tool_id = -1;
    }
    return true;
}

int lop_pi::GetAPIVersionMajor() { return 1; }
int lop_pi::GetAPIVersionMinor() { return 18; }
int lop_pi::GetPlugInVersionMajor() { return 0; }
int lop_pi::GetPlugInVersionMinor() { return 5; }
int lop_pi::GetPlugInVersionPatch() { return 2; }
int lop_pi::GetPlugInVersionPost() { return 0; }
const char* lop_pi::GetPlugInVersionPre() { return ""; }
const char* lop_pi::GetPlugInVersionBuild() { return ""; }

// The Plugin Manager list shows this 32 px bitmap: the normal toolbar icon,
// drawn from the same shapes as the SVG.
wxBitmap* lop_pi::GetPlugInBitmap() {
    static wxBitmap* bitmap = nullptr;
    if (!bitmap) {
        // 4x4 supersampling of the glyph on the #282828 plate, glyph #B4B4B4.
        wxImage image(32, 32);
        unsigned char* rgb = image.GetData();
        for (int row = 0; row < 32; ++row) {
            for (int col = 0; col < 32; ++col) {
                int hits = 0;
                for (int sy = 0; sy < 4; ++sy) {
                    for (int sx = 0; sx < 4; ++sx) {
                        hits += lop::LopGlyphCovers(col + (sx + 0.5) / 4.0, row + (sy + 0.5) / 4.0) ? 1 : 0;
                    }
                }
                const unsigned char value = static_cast<unsigned char>(0x28 + (0xB4 - 0x28) * hits / 16);
                unsigned char* px = rgb + (row * 32 + col) * 3;
                px[0] = px[1] = px[2] = value;
            }
        }
        bitmap = new wxBitmap(image);
    }
    return bitmap;
}

wxString lop_pi::GetCommonName() { return _("LOP"); }

wxString lop_pi::GetShortDescription() { return _("Lines of position and dead reckoning for own ship"); }

wxString lop_pi::GetLongDescription() {
    wxString text = _(
        "Dead-reckons own ship by hand from the GPS position, a point tapped on the chart or a typed latitude and "
        "longitude, with heading (typed or from the heading sensor), speed through water and set and drift.\n\n"
        "The real GPS stays the default. Own ship follows the plugin only while Override GPS is checked, and a yellow "
        "border stays around the chart while it is.\n\n");
    wxString version = _("Version %s. OpenCPN API 1.18. On Windows, the DLL is Win32 for official OpenCPN 5.12.");
    version.Replace("%s", wxString::FromUTF8(LOP_VERSION));
    text += version;
    return text;
}

int lop_pi::GetToolbarToolCount() { return 1; }

void lop_pi::OnToolbarToolCallback(int) { ShowPanel(!(m_panel && m_panel->IsShown())); }

void lop_pi::ShowPanel(bool show) {
    if (show && !m_panel) {
        LopPanelValues values;
        values.heading_from_sensor = m_hdg_sensor_wanted;
        values.hdg = m_typed.hdg_deg;
        values.stw = m_typed.stw_kn;
        values.set = m_typed.set_deg;
        values.drift = m_typed.drift_kn;
        m_panel = new LopPanel(GetOCPNCanvasWindow(), this, values);
        DimeWindow(m_panel);
    }
    if (m_panel) {
        if (show) {
            m_panel->ShowState(PanelState());
            m_panel->KeepInsideWorkArea();
        }
        m_panel->Show(show);
    }
    if (!show) {
        m_set_here_armed = false;
        m_set_here_pressed = false;
        ClearLops();  // LOPs live only while the panel is open
    }
    // The toolbar button shows whether the panel is open, as in NavTools
    // (owner, 2026-12-08). The override has its own border and label.
    if (m_tool_id >= 0) {
        SetToolbarItemState(m_tool_id, show);
    }
}

void lop_pi::OnPanelClosed() { ShowPanel(false); }

void lop_pi::SetColorScheme(PI_ColorScheme scheme) {
    m_scheme = scheme;
    if (m_tool_id > 0) {
        const ToolbarSvgSet icons = WriteToolbarIcons(scheme);
        if (ToolbarIconsReady(icons)) {
            SetToolbarToolBitmapsSVG(m_tool_id, icons.normal, icons.rollover, icons.toggled);
        }
    }
    if (m_panel) {
        m_panel->RestyleIcons();  // LOP tiles follow day, dusk and night
    }
    RefreshCanvases();
}

void lop_pi::SetPositionFixEx(PlugIn_Position_Fix_Ex& pfix) {
    const double now = NowSeconds();
    if (std::isfinite(pfix.Hdt) && pfix.Hdt >= 0 && pfix.Hdt < 360.0) {
        m_sensor_hdg_valid = true;
        m_sensor_hdg = pfix.Hdt;
        m_sensor_time = now;
    }
    // While Override is on this is the plugin's own position coming back:
    // only the real GPS, before the override, may become a start point.
    // For a few seconds after Override goes off, OpenCPN may still report
    // the plugin's last position until the GPS takes over again.
    if (m_override || now - m_override_off_time < 3.0) {
        return;
    }
    if (pfix.FixTime > 0 && std::isfinite(pfix.Lat) && std::isfinite(pfix.Lon) && std::fabs(pfix.Lat) <= 90.0 &&
        std::fabs(pfix.Lon) <= 180.0 && !(pfix.Lat == 0 && pfix.Lon == 0)) {
        m_gps_valid = true;
        m_gps = {pfix.Lat, pfix.Lon};
        m_gps_time = now;
        // COG/SOG may be NaN (OpenCPN API 1.18): no back-off then (0.3.0,
        // owner authorized 2026-12-09).
        m_gps_motion_valid = std::isfinite(pfix.Cog) && std::isfinite(pfix.Sog) && pfix.Sog >= 0;
        if (m_gps_motion_valid) {
            m_gps_cog = pfix.Cog;
            m_gps_sog = pfix.Sog;
        }
    }
}

void lop_pi::OnTick() {
    const double now = NowSeconds();
    if (m_dr.started()) {
        m_dr.Advance(now, CurrentMotion(now));
    }
    if (m_override) {
        Feed(now);
    }
    OnStateChanged();
}

double lop_pi::NowSeconds() { return static_cast<double>(wxGetUTCTimeMillis().GetValue()) / 1000.0; }

bool lop_pi::HeadingFromSensor(double now) const {
    return m_hdg_sensor_wanted && m_sensor_hdg_valid && now - m_sensor_time <= kSensorStaleSeconds;
}

lop::Motion lop_pi::CurrentMotion(double now) const {
    lop::Motion motion = m_typed;
    if (HeadingFromSensor(now)) {
        motion.hdg_deg = m_sensor_hdg;
    }
    return motion;
}

bool lop_pi::StartFromGps() {
    if (!m_gps_valid) {
        return false;
    }
    StartAt(m_gps, StartSource::Gps);
    return true;
}

void lop_pi::StartAt(lop::LatLon where, StartSource source) {
    m_dr.Start(where, NowSeconds());
    m_start_source = source;
    ++m_start_serial;
    if (m_override) {
        Feed(NowSeconds());
    }
    OnStateChanged();
}

bool lop_pi::SetOverride(bool on) {
    if (on == m_override) {
        return true;
    }
    if (on) {
        if (!m_override_available || (!m_dr.started() && !StartFromGps())) {
            return false;
        }
        if (!m_priority.Engage(GetOCPNConfigObject())) {
            return false;
        }
        m_override = true;
        Feed(NowSeconds());
    } else {
        // Stop feeding first, then give the GPS its priority back.
        m_override = false;
        m_override_off_time = NowSeconds();
        m_priority.Release(GetOCPNConfigObject());
    }
    RefreshCanvases();
    OnStateChanged();
    return true;
}

void lop_pi::Feed(double now) {
    if (!m_override || !m_dr.started()) {
        return;
    }
    const lop::GroundVector ground = lop::GroundTrack(CurrentMotion(now));
    // A position set by hand that is not moving is "manual"; anything that
    // moves by DR, or that started from the GPS, is an estimate.
    const lop::FixKind kind = ground.sog_kn <= 0 && m_start_source != StartSource::Gps ? lop::FixKind::Manual
                                                                                       : lop::FixKind::Estimated;
    const lop::UtcTime utc = lop::UtcFromEpoch(now);
    const std::string rmc = lop::BuildRmc(m_dr.position(), ground.sog_kn, ground.cog_deg, utc, kind) + "\r\n";
    const std::string gga = lop::BuildGga(m_dr.position(), utc, kind) + "\r\n";
    PushNMEABuffer(wxString::FromUTF8(rmc.c_str()));
    PushNMEABuffer(wxString::FromUTF8(gga.c_str()));
}

void lop_pi::RefreshCanvases() const {
    const int count = GetCanvasCount();
    if (count <= 0) {
        RequestRefresh(GetOCPNCanvasWindow());
        return;
    }
    for (int i = 0; i < count; ++i) {
        if (wxWindow* canvas = GetCanvasByIndex(i)) {
            RequestRefresh(canvas);
        }
    }
}

wxString lop_pi::BorderLabel() const {
    const bool moving = lop::GroundTrack(CurrentMotion(NowSeconds())).sog_kn > 0;
    if (!moving && m_start_source != StartSource::Gps) {
        return _("GPS OVERRIDDEN - MANUAL");
    }
    return _("GPS OVERRIDDEN - DR");
}

wxFont lop_pi::LabelFont() const {
    wxFont font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    font.MakeBold();
    return font;
}

bool lop_pi::DrawBorder(wxDC* dc, PlugIn_ViewPort* viewport, int canvas_index) {
    if (viewport) {
        m_viewports[canvas_index] = *viewport;  // for "Set here" (no viewport getter in API 1.18)
    }
    if (!m_override || !viewport || viewport->pix_width <= 0 || viewport->pix_height <= 0) {
        return false;
    }
    const int width = viewport->pix_width;
    const int height = viewport->pix_height;
    double content_scale = 1.0;
    wxWindow* canvas = canvas_index >= 0 ? GetCanvasByIndex(canvas_index) : nullptr;
    if (canvas) {
        content_scale = canvas->GetContentScaleFactor();
    }
    double px_per_mm = 96.0 / 25.4;
    double ui_scale = 1.0;
    if (kTouchInput) {
        int display_w = 0;
        int display_h = 0;
        wxDisplaySize(&display_w, &display_h);
        const double display_mm = PlugInGetDisplaySizeMM();
        if (display_mm > 0 && display_w > 0) {
            px_per_mm = static_cast<double>(std::min(display_w, display_h)) / display_mm;
        }
        ui_scale = px_per_mm / (96.0 / 25.4);
    }
    const int thickness = lop::BorderThicknessPx(width, height, kTouchInput, content_scale, px_per_mm);
    const lop::ChartScheme scheme = SchemeFrom(m_scheme);
    if (dc) {
        lop::DrawOverrideDC(*dc, width, height, thickness, scheme, LabelFont(), BorderLabel(), ui_scale);
    } else {
        lop::DrawOverrideGL(width, height, thickness, scheme, LabelFont(), BorderLabel(), ui_scale);
    }
    return true;
}

// LOPs, tapped objects and the fix, drawn with Override GPS on or off (a fix
// with Override off is a check on the GPS).
bool lop_pi::DrawLops(wxDC* dc, PlugIn_ViewPort* viewport, int canvas_index) {
    if (m_lops.empty() || !viewport || viewport->pix_width <= 0 || viewport->pix_height <= 0) {
        return false;
    }
    auto to_px = [viewport](lop::LatLon at) {
        wxPoint2DDouble p;
        GetDoubleCanvasPixLL(viewport, &p, at.lat, at.lon);
        return lop::LopPx{p.m_x, p.m_y};
    };
    // Lines long enough to cross the screen from wherever their object is.
    double screen_nm = 20;
    if (viewport->view_scale_ppm > 0) {
        screen_nm = std::hypot(viewport->pix_width, viewport->pix_height) / viewport->view_scale_ppm / 1852.0;
    }
    const lop::LatLon centre{viewport->clat, viewport->clon};
    lop::LopOverlay overlay;
    for (const lop::Lop& line : m_lops) {
        const double to_centre = line.has_object ? lop::RhumbInverse(line.object, centre).distance_nm : 0.0;
        const double length_nm = std::max(0.5, std::min(1000.0, screen_nm + to_centre));
        const std::vector<lop::LatLon> trace = lop::LopTrace(line, length_nm);
        if (!trace.empty()) {
            std::vector<lop::LopPx> px;
            px.reserve(trace.size());
            for (const lop::LatLon& at : trace) {
                px.push_back(to_px(at));
            }
            overlay.lines.push_back(px);
        }
        if (line.has_object) {
            overlay.marks.push_back(to_px(line.object));
        }
        if (line.has_object2) {
            overlay.marks.push_back(to_px(line.object2));
        }
    }
    if (m_fix.status == lop::FixStatus::Ok) {
        if (m_fix.has_triangle) {
            overlay.has_triangle = true;
            for (int i = 0; i < 3; ++i) {
                overlay.triangle[i] = to_px(m_fix.triangle_vertices[i]);
            }
        }
        overlay.has_fix = true;
        overlay.fix = to_px(EffectiveFixAt());
    }
    double scale = 1.0;
    if (wxWindow* canvas = canvas_index >= 0 ? GetCanvasByIndex(canvas_index) : nullptr) {
        scale = canvas->GetContentScaleFactor();
    }
    if (kTouchInput) {
        scale = std::max(scale, UiScale());
    }
    // Transferred LOPs, dashed beside the solid originals (Miguens Vol. I PDF p. 174).
    if (m_transfer.status == lop::TransferStatus::Ok && m_transfer.lops.size() == m_lops.size()) {
        for (const int index : m_transfer.moved) {
            const lop::Lop& line = m_transfer.lops[index];
            const double to_centre = lop::RhumbInverse(line.object, centre).distance_nm;
            const double length_nm = std::max(0.5, std::min(1000.0, screen_nm + to_centre));
            std::vector<lop::DashPt> px;
            for (const lop::LatLon& at : lop::LopTrace(line, length_nm)) {
                const lop::LopPx p = to_px(at);
                px.push_back({p.x, p.y});
            }
            for (const auto& dash : lop::DashPolyline(px, 12 * scale, 8 * scale, viewport->pix_width,
                                                      viewport->pix_height, 32 * scale)) {
                overlay.lines.push_back({{dash[0].x, dash[0].y}, {dash[1].x, dash[1].y}});
            }
        }
    }
    if (dc) {
        lop::DrawLopsDC(*dc, overlay, SchemeFrom(m_scheme), scale);
    } else {
        lop::DrawLopsGL(viewport->pix_width, viewport->pix_height, overlay, SchemeFrom(m_scheme), scale);
    }
    return true;
}

bool lop_pi::RenderOverlay(wxDC& dc, PlugIn_ViewPort* viewport) {
    const bool lops = DrawLops(&dc, viewport, 0);
    return DrawBorder(&dc, viewport, 0) || lops;
}

bool lop_pi::RenderGLOverlay(wxGLContext*, PlugIn_ViewPort* viewport) {
    const bool lops = DrawLops(nullptr, viewport, 0);
    return DrawBorder(nullptr, viewport, 0) || lops;
}

bool lop_pi::RenderOverlayMultiCanvas(wxDC& dc, PlugIn_ViewPort* viewport, int canvas_index, int priority) {
    if (priority != OVERLAY_LEGACY && priority != -1) {
        return false;
    }
    const bool lops = DrawLops(&dc, viewport, canvas_index);
    return DrawBorder(&dc, viewport, canvas_index) || lops;
}

bool lop_pi::RenderGLOverlayMultiCanvas(wxGLContext*, PlugIn_ViewPort* viewport, int canvas_index, int priority) {
    if (priority != OVERLAY_LEGACY && priority != -1) {
        return false;
    }
    const bool lops = DrawLops(nullptr, viewport, canvas_index);
    return DrawBorder(nullptr, viewport, canvas_index) || lops;
}

bool lop_pi::OnOverride(bool on) {
    SetOverride(on);
    return m_override;
}

void lop_pi::OnStartFromGps() {
    if (!m_override) {
        StartFromGps();
    }
}

void lop_pi::OnSetHereArmed(bool armed) {
    m_set_here_armed = armed;
    m_set_here_pressed = false;
    if (armed) {
        m_danger_armed = false;
        m_danger_pressed = false;
    }
    OnStateChanged();
}

void lop_pi::OnTypedPosition(double lat, double lon) { StartAt({lat, lon}, StartSource::Typed); }

void lop_pi::OnHeadingFromSensor(bool sensor) {
    m_hdg_sensor_wanted = sensor;
    OnMotionChanged();
    OnStateChanged();
}

void lop_pi::RecordMotion() { m_motion_log.Record(NowSeconds(), FixGroundVector(), m_dr.started()); }

void lop_pi::OnMotionChanged() {
    RecordMotion();
    if (!m_lops.empty()) {
        UpdateFix();
        RefreshCanvases();
    }
}

// A new value starts a new DR leg from where the ship is now: the old
// motion is applied up to this moment first (EP at each course or speed
// change, p. 155).
void lop_pi::OnTypedHeading(double degrees) {
    OnTick();
    m_typed.hdg_deg = degrees;
    OnMotionChanged();
    OnStateChanged();
}

void lop_pi::OnStw(double knots) {
    OnTick();
    m_typed.stw_kn = knots;
    OnMotionChanged();
    OnStateChanged();
}

void lop_pi::OnSet(double degrees) {
    OnTick();
    m_typed.set_deg = degrees;
    OnMotionChanged();
    OnStateChanged();
}

void lop_pi::OnDrift(double knots) {
    OnTick();
    m_typed.drift_kn = knots;
    OnMotionChanged();
    OnStateChanged();
}

// "Set here": the next tap or click on the chart is the DR start point. The
// press and the release are both taken, so the chart does not pan.
bool lop_pi::MouseEventHook(wxMouseEvent& event) {
    if (m_danger_armed) return DangerTap(event);
    if (m_lop_armed) return LopTap(event);
    if (!m_set_here_armed) {
        return false;
    }
    if (event.LeftDown() || event.LeftDClick()) {
        m_set_here_pressed = true;
        return true;
    }
    if (!event.LeftUp() || !m_set_here_pressed) {
        return event.Dragging();
    }
    m_set_here_pressed = false;
    auto found = m_viewports.find(std::max(0, GetCanvasIndexUnderMouse()));
    if (found == m_viewports.end()) {
        found = m_viewports.begin();
    }
    if (found == m_viewports.end()) {
        return true;
    }
    double lat = 0;
    double lon = 0;
    GetCanvasLLPix(&found->second, wxPoint(event.GetX(), event.GetY()), &lat, &lon);
    m_set_here_armed = false;
    StartAt({lat, lon}, StartSource::Chart);
    return true;
}

// A chart tap while B, R or T waits for its object: the tap is the object
// (B, R) or the next mark (T). As with Set here, the press and the release
// are both taken so the chart does not pan. API 1.18 has no charted-object
// query, so the tapped point is the object.
bool lop_pi::LopTap(wxMouseEvent& event) {
    if (m_set_here_armed || m_lops.empty()) {
        // Set here was armed after B/R/T: it wins, through its own branch.
        m_lop_armed = false;
        m_lop_pressed = false;
        OnStateChanged();
        return MouseEventHook(event);
    }
    if (event.LeftDown() || event.LeftDClick()) {
        m_lop_pressed = true;
        return true;
    }
    if (!event.LeftUp() || !m_lop_pressed) {
        return event.Dragging();
    }
    m_lop_pressed = false;
    auto found = m_viewports.find(std::max(0, GetCanvasIndexUnderMouse()));
    if (found == m_viewports.end()) {
        found = m_viewports.begin();
    }
    if (found == m_viewports.end()) {
        return true;
    }
    lop::LatLon at;
    GetCanvasLLPix(&found->second, wxPoint(event.GetX(), event.GetY()), &at.lat, &at.lon);
    lop::Lop& line = m_lops.back();
    if (line.type == lop::LopType::Transit && m_lop_mark == 0) {
        line.has_object = true;
        line.object = at;
        line.has_object2 = false;
        m_lop_mark = 1;
    } else if (line.type == lop::LopType::Transit) {
        line.has_object2 = true;
        line.object2 = at;
        // Both marks on one point: stay armed for a second mark.
        m_lop_armed = lop::CheckLop(line) == lop::LopStatus::SameMarks;
    } else {
        line.has_object = true;
        line.object = at;
        m_lop_armed = false;
        m_lop_focus_row = static_cast<int>(m_lops.size()) - 1;
        ++m_lop_focus_serial;  // the panel puts the cursor in the value field
    }
    ResetDanger();
    UpdateFix();
    RefreshCanvases();
    OnStateChanged();
    return true;
}

bool lop_pi::DangerTap(wxMouseEvent& event) {
    if (m_set_here_armed || m_lop_armed || m_fix.status != lop::FixStatus::Ok || !m_fix.has_triangle) {
        m_danger_armed = false;
        m_danger_pressed = false;
        OnStateChanged();
        return MouseEventHook(event);
    }
    if (event.LeftDown() || event.LeftDClick()) {
        m_danger_pressed = true;
        return true;
    }
    if (!event.LeftUp() || !m_danger_pressed) {
        return event.Dragging();
    }
    m_danger_pressed = false;
    auto found = m_viewports.find(std::max(0, GetCanvasIndexUnderMouse()));
    if (found == m_viewports.end()) {
        found = m_viewports.begin();
    }
    if (found == m_viewports.end()) {
        return true;
    }
    lop::LatLon danger;
    GetCanvasLLPix(&found->second, wxPoint(event.GetX(), event.GetY()), &danger.lat, &danger.lon);
    m_danger_vertex = lop::NearestTriangleVertex(m_fix, danger);
    m_danger_armed = false;
    RefreshCanvases();
    OnStateChanged();
    return true;
}

void lop_pi::OnDangerToggle() {
    if (m_fix.status != lop::FixStatus::Ok || !m_fix.has_triangle) {
        ResetDanger();
        OnStateChanged();
        return;
    }
    if (m_danger_armed) {
        m_danger_armed = false;
        m_danger_pressed = false;
    } else if (m_danger_vertex >= 0) {
        m_danger_vertex = -1;
    } else {
        m_danger_armed = true;
        m_danger_pressed = false;
        m_lop_armed = false;
        m_lop_pressed = false;
        m_set_here_armed = false;
        m_set_here_pressed = false;
    }
    RefreshCanvases();
    OnStateChanged();
}

double lop_pi::UiScale() const {
    if (!kTouchInput) {
        return 1.0;
    }
    int width_px = 0;
    int height_px = 0;
    wxDisplaySize(&width_px, &height_px);
    return lop::TouchScaleFromDisplayDims(width_px, height_px, PlugInGetDisplaySizeMM());
}

void lop_pi::StartAtFix(lop::LatLon where, double time_s) {
    m_dr.Start(where, time_s);
    m_start_source = StartSource::Fix;
    ++m_start_serial;
    const double now = NowSeconds();
    m_dr.Advance(now, CurrentMotion(now));
    if (m_override) {
        Feed(now);
    }
    OnStateChanged();
}

lop::LatLon lop_pi::FixReference() const {
    if (m_dr.started()) {
        return m_dr.position();
    }
    if (m_gps_valid) {
        return m_gps;
    }
    if (!m_viewports.empty()) {
        const PlugIn_ViewPort& viewport = m_viewports.begin()->second;
        return {viewport.clat, viewport.clon};
    }
    return m_lops.empty() ? lop::LatLon{} : m_lops.back().object;
}

lop::GroundVector lop_pi::FixGroundVector() const {
    const double now = NowSeconds();
    const lop::GroundVector dr = lop::GroundTrack(CurrentMotion(now));
    if (std::isfinite(dr.sog_kn) && std::isfinite(dr.cog_deg) && dr.sog_kn > 0) {
        return dr;
    }
    if (!m_override && GpsFresh(now) && m_gps_motion_valid && std::isfinite(m_gps_sog) &&
        std::isfinite(m_gps_cog) && m_gps_sog > 0) {
        return {m_gps_cog, m_gps_sog};
    }
    return {};
}

lop::LatLon lop_pi::EffectiveFixAt() const {
    if (m_fix.status == lop::FixStatus::Ok && m_fix.has_triangle && m_danger_vertex >= 0 && m_danger_vertex < 3) {
        return m_fix.triangle_vertices[m_danger_vertex];
    }
    return m_fix.at;
}

void lop_pi::ResetDanger() {
    m_danger_vertex = -1;
    m_danger_armed = false;
    m_danger_pressed = false;
}

void lop_pi::UpdateFix() {
    const lop::GroundVector ground = FixGroundVector();
    m_transfer = lop::TransferLops(m_lops, m_motion_log, ground);
    if (m_transfer.status == lop::TransferStatus::NoMotion) {
        m_fix = lop::Fix();  // a running fix without the ship's run is no fix
    } else {
        m_fix = lop::FixFromLops(m_transfer.status == lop::TransferStatus::Ok ? m_transfer.lops : m_lops,
                                 FixReference(), ground);
    }
    if (m_fix.status != lop::FixStatus::Ok || !m_fix.has_triangle) {
        ResetDanger();
    }
}

void lop_pi::ClearLops() {
    if (m_lops.empty() && !m_lop_armed && !m_danger_armed && m_danger_vertex < 0) {
        return;
    }
    m_lops.clear();
    m_lop_armed = false;
    m_lop_pressed = false;
    m_lops_used = false;
    ResetDanger();
    ++m_lop_serial;
    UpdateFix();
    RefreshCanvases();
}

// B, R or T: a new LOP at the PC time, waiting for its object on the chart.
// An earlier one still without an object is replaced. R keeps the last
// object (bearing and range of one object, method 6) unless the chart is
// tapped.
void lop_pi::OnLopAdd(int type) {
    if (type < 0 || type > 2) {
        return;
    }
    if (m_lops_used) {
        m_lops.clear();
        m_lops_used = false;
    }
    // An unfinished last LOP (no object, or a transit with one mark) is
    // replaced.
    if (!m_lops.empty() && (!m_lops.back().has_object ||
                            (m_lops.back().type == lop::LopType::Transit && !m_lops.back().has_object2))) {
        m_lops.pop_back();
    }
    constexpr size_t kMaxLops = 8;
    if (m_lops.size() >= kMaxLops) {
        m_lops.erase(m_lops.begin());
    }
    lop::Lop line;
    line.type = static_cast<lop::LopType>(type);
    line.time_s = NowSeconds();
    if (line.type == lop::LopType::Range && !m_lops.empty() && m_lops.back().has_object &&
        m_lops.back().type != lop::LopType::Transit) {
        line.has_object = true;
        line.object = m_lops.back().object;
    }
    m_lops.push_back(line);
    m_lop_armed = true;
    m_lop_pressed = false;
    m_lop_mark = 0;
    m_set_here_armed = false;
    m_set_here_pressed = false;
    ++m_lop_serial;
    if (line.has_object) {
        m_lop_focus_row = static_cast<int>(m_lops.size()) - 1;
        ++m_lop_focus_serial;
    }
    ResetDanger();
    UpdateFix();
    RefreshCanvases();
    OnStateChanged();
}

void lop_pi::OnLopValue(int index, double value) {
    if (index < 0 || static_cast<size_t>(index) >= m_lops.size()) {
        return;
    }
    m_lops[index].has_value = true;
    m_lops[index].value = value;
    ResetDanger();
    UpdateFix();
    RefreshCanvases();
    OnStateChanged();
}

void lop_pi::OnLopTime(int index, double time_s) {
    if (index < 0 || static_cast<size_t>(index) >= m_lops.size()) {
        return;
    }
    m_lops[index].time_s = time_s;
    ResetDanger();
    UpdateFix();
    RefreshCanvases();
    OnStateChanged();
}

void lop_pi::OnLopRemove(int index) {
    if (index < 0 || static_cast<size_t>(index) >= m_lops.size()) {
        return;
    }
    if (static_cast<size_t>(index) + 1 == m_lops.size()) {
        m_lop_armed = false;
        m_lop_pressed = false;
    }
    m_lops.erase(m_lops.begin() + index);
    ++m_lop_serial;
    ResetDanger();
    UpdateFix();
    RefreshCanvases();
    OnStateChanged();
}

// Fix (⌖): the fix is recorded as a mark, with Override GPS on or off
// (owner, 2026-12-08). With Override on, own ship goes to the fix too and DR
// runs on from it; the plugin never turns Override on.
void lop_pi::OnFix() {
    m_lop_armed = false;
    m_lop_pressed = false;
    m_danger_armed = false;
    m_danger_pressed = false;
    UpdateFix();
    if (m_fix.status != lop::FixStatus::Ok) {
        OnStateChanged();
        return;
    }
    const lop::LatLon fix_at = EffectiveFixAt();
    if (IsNewFix()) {
        CaptureCurrent();  // before StartAtFix moves DR to the fix
        CaptureGpsCheck();
    }
    RecordFixMark();
    m_lops_used = true;
    if (m_override) {
        StartAtFix(fix_at, m_fix.time_s);
    }
    m_current_start_serial = m_start_serial;
    OnStateChanged();
    RefreshCanvases();
}

namespace {

wxString LopSummary(const lop::Lop& line) {
    switch (line.type) {
        case lop::LopType::Bearing:
            return wxString::Format(_("B %s"), wxString::FromCDouble(line.value, 1)) + wxString::FromUTF8("\xC2\xB0");
        case lop::LopType::Range:
            return wxString::Format(_("R %s NM"), wxString::FromCDouble(line.value, 2));
        case lop::LopType::Transit:
        default:
            return _("T");
    }
}

}  // namespace

void lop_pi::OnCurrentUsed() {
    m_current_used = true;
    OnStateChanged();
}

bool lop_pi::IsNewFix() const {
    // Same test as RecordFixMark: a second tap on the same fix is not new.
    const lop::LatLon at = EffectiveFixAt();
    return !(m_fix_recorded && m_recorded_fix.time_s == m_fix.time_s && m_recorded_fix.at.lat == at.lat &&
             m_recorded_fix.at.lon == at.lon);
}

void lop_pi::CaptureCurrent() {
    m_current = lop::CurrentFix();
    m_current_used = false;
    if (!m_dr.started()) {
        m_current_why = CurrentWhy::NoDr;
        return;
    }
    const double now = NowSeconds();
    const lop::Motion motion = CurrentMotion(now);
    m_dr.Advance(now, motion);
    const double fix_time = m_fix.time_s;
    if (fix_time <= m_dr.start_time()) {
        m_current_why = CurrentWhy::FixBeforeStart;
        return;
    }
    // LOP times are whole minutes: up to a minute ahead is still "now".
    if (fix_time > m_dr.time() + 60.0) {
        m_current_why = CurrentWhy::FixInFuture;
        return;
    }
    // EP at the fix time: the DR position taken back along the ground vector
    // by the time since the fix (constant motion assumed since then).
    const lop::GroundVector ground = lop::GroundTrack(motion);
    const double back_nm = ground.sog_kn * std::max(0.0, m_dr.time() - fix_time) / 3600.0;
    const lop::LatLon ep = back_nm > 0
                               ? lop::RhumbDestination(m_dr.position(), lop::NormalizeBearing(ground.cog_deg + 180.0),
                                                       back_nm)
                               : m_dr.position();
    m_current = lop::CurrentFromFix(ep, m_fix.at, fix_time - m_dr.start_time(), m_typed.set_deg, m_typed.drift_kn);
    switch (m_current.status) {
        case lop::CurrentStatus::Ok:
            m_current_why = CurrentWhy::Ok;
            break;
        case lop::CurrentStatus::RunTooShort:
            m_current_why = CurrentWhy::RunTooShort;
            break;
        case lop::CurrentStatus::DriftTooHigh:
            m_current_why = CurrentWhy::DriftTooHigh;
            break;
        case lop::CurrentStatus::NoRun:
        default:
            m_current_why = CurrentWhy::FixBeforeStart;
            break;
    }
}

bool lop_pi::GpsFresh(double now) const {
    // OpenCPN keeps calling with FixTime 0 when the GPS is lost, which is
    // not accepted, so the last accepted fix's age tells (m_gps_valid stays).
    return m_gps_valid && now - m_gps_time <= kSensorStaleSeconds;
}

void lop_pi::CaptureGpsCheck() {
    m_gps_check_known = false;
    if (m_override || !GpsFresh(NowSeconds())) {
        return;
    }
    // GPS position taken back to the fix time by its COG/SOG.
    lop::LatLon gps = m_gps;
    const double back_s = m_gps_time - m_fix.time_s;
    if (m_gps_motion_valid && m_gps_sog > 0 && back_s > 0) {
        gps = lop::RhumbDestination(m_gps, lop::NormalizeBearing(m_gps_cog + 180.0), m_gps_sog * back_s / 3600.0);
    }
    m_gps_check = lop::RhumbInverse(gps, m_fix.at);
    m_gps_check_known = true;
}

void lop_pi::RecordFixMark() {
    const lop::LatLon at = EffectiveFixAt();
    if (m_fix_recorded && m_recorded_fix.time_s == m_fix.time_s && m_recorded_fix.at.lat == at.lat &&
        m_recorded_fix.at.lon == at.lon) {
        return;  // same fix: a second tap adds no second mark
    }
    m_fix_recorded = true;
    m_recorded_fix = m_fix;
    m_recorded_fix.at = at;
    // Label HHMM (owner: the time shows on the mark), local PC time as on
    // the LOP rows.
    const wxString name = wxDateTime(static_cast<time_t>(m_fix.time_s)).Format("%H%M");
    // OpenCPN's own "circle" mark (owner, 2026-12-08: "the mark used for the
    // position fix, should be the \"circle\" it is already available in
    // original OpenCPN").
    PlugIn_Waypoint_Ex waypoint(at.lat, at.lon, wxString("circle"), name, GetNewGUID(), 1e9, true);
    wxString description = _("Manual fix (LOP):");
    if (m_transfer.status == lop::TransferStatus::Ok) {
        // No delta sign: OpenCPN on Windows saves the text in the ANSI code
        // page and stores it empty if one character does not fit.
        description = wxString::Format(_("Running fix (LOP, %d min):"),
                                       static_cast<int>(std::lround(m_transfer.interval_s / 60.0)));
    }
    for (const int index : {m_fix.first, m_fix.second, m_fix.third}) {
        if (index >= 0 && static_cast<size_t>(index) < m_lops.size()) {
            description += " " + LopSummary(m_lops[index]);
        }
    }
    waypoint.m_MarkDescription = description;
    waypoint.IsNameVisible = true;
    waypoint.IsVisible = true;
    AddSingleWaypointEx(&waypoint, true);
}

// OpenCPN draws its toolbar icons at 32 px times its GUI tool scale.
int lop_pi::ToolIconPx() const {
    const double factor = GetOCPNGUIToolScaleFactor_PlugIn();
    const double scale = std::isfinite(factor) && factor > 0 ? factor : 1.0;
    return std::max(16, static_cast<int>(std::lround(32.0 * scale)));
}

wxBitmap lop_pi::LopIcon(int which, int px) {
    if (which < 0 || which > 3 || px <= 0) {
        return wxBitmap();
    }
    const ToolbarPalette palette = PaletteFor(m_scheme);
    // The size is in the name too: OpenCPN caches the bitmap by file path.
    const wxString name = wxString::Format("lop_%s_button%d_%s%d.svg", wxString::FromUTF8(LOP_VERSION), which,
                                           wxString::FromUTF8(palette.infix), px);
    wxFileName file(wxFileName::GetTempDir(), name);
    wxFile output(file.GetFullPath(), wxFile::write);
    if (!output.IsOpened()) {
        return wxBitmap();
    }
    const std::string svg = lop::LopButtonSvg(static_cast<lop::LopButton>(which), palette.plate, palette.glyph);
    output.Write(wxString::FromUTF8(svg.c_str(), svg.size()));
    output.Close();
    return GetBitmapFromSVGFile(file.GetFullPath(), static_cast<unsigned int>(px), static_cast<unsigned int>(px));
}

void lop_pi::OnStateChanged() {
    if (m_panel && m_panel->IsShown()) {
        m_panel->ShowState(PanelState());
    }
}

LopPanelState lop_pi::PanelState() const {
    const double now = NowSeconds();
    LopPanelState state;
    state.override_on = m_override;
    state.override_allowed = m_override_available && (m_dr.started() || m_gps_valid);
    state.start_from_gps_allowed = !m_override && m_gps_valid;
    state.set_here_armed = m_set_here_armed;
    if (!m_override_available) {
        state.hint = _("This OpenCPN cannot give the plugin priority over the GPS (needs OpenCPN 5.12 or later).");
    } else if (!m_dr.started() && !m_gps_valid) {
        state.hint = _("No position yet: wait for the GPS, tap Set here or type a position.");
    }
    state.start_serial = m_start_serial;
    if (m_dr.started()) {
        state.start_known = true;
        state.start_lat = m_dr.start().lat;
        state.start_lon = m_dr.start().lon;
        const lop::LatLon where = m_dr.position();
        const wxString position = wxString::FromUTF8(lop::FormatLatitude(where.lat).c_str()) + "  " +
                                  wxString::FromUTF8(lop::FormatLongitude(where.lon).c_str());
        state.position_line = wxString::Format(_("DR position: %s"), position);
        const int minutes = static_cast<int>(std::max(0.0, now - m_dr.start_time()) / 60.0);
        switch (m_start_source) {
            case StartSource::Gps:
                state.source_line = wxString::Format(_("DR from GPS, %d min ago"), minutes);
                break;
            case StartSource::Chart:
                state.source_line = wxString::Format(_("DR from chart point, %d min ago"), minutes);
                break;
            case StartSource::Fix:
                state.source_line = wxString::Format(_("DR from fix, %d min ago"), minutes);
                break;
            case StartSource::Typed:
            case StartSource::None:
            default:
                state.source_line = wxString::Format(_("DR from typed position, %d min ago"), minutes);
                break;
        }
    } else {
        state.source_line = _("No DR start point");
    }
    const lop::Motion motion = CurrentMotion(now);
    const wxString hdg = wxString::FromCDouble(motion.hdg_deg, 1) + wxString::FromUTF8("°");
    if (HeadingFromSensor(now)) {
        state.heading_line = wxString::Format(_("Heading: sensor %s"), hdg);
    } else if (m_hdg_sensor_wanted) {
        state.heading_line = wxString::Format(_("Heading: typed %s (sensor missing or stale)"), hdg);
    } else {
        state.heading_line = wxString::Format(_("Heading: typed %s"), hdg);
    }
    // Lines of position.
    state.lop_serial = m_lop_serial;
    state.focus_row = m_lop_focus_row;
    state.focus_serial = m_lop_focus_serial;
    for (const lop::Lop& line : m_lops) {
        LopRowState row;
        row.type = static_cast<int>(line.type);
        if (line.has_value && line.type != lop::LopType::Transit) {
            row.value = wxString::FromCDouble(line.value, line.type == lop::LopType::Bearing ? 1 : 2);
        }
        row.time = wxDateTime(static_cast<time_t>(line.time_s)).Format("%H:%M");
        state.lops.push_back(row);
    }
    if (m_danger_armed && m_fix.status == lop::FixStatus::Ok && m_fix.has_triangle) {
        state.lop_line = _("Tap the danger on the chart");
    } else if (m_lop_armed && !m_lops.empty()) {
        const lop::Lop& last = m_lops.back();
        if (last.type != lop::LopType::Transit) {
            state.lop_line = last.has_object ? _("Tap the chart for another object, or type the value")
                                             : _("Tap the object on the chart");
        } else if (m_lop_mark == 0) {
            state.lop_line = _("Tap the first mark on the chart");
        } else if (last.has_object2) {
            state.lop_line = _("Both marks on one point: tap the second mark again");
        } else {
            state.lop_line = _("Tap the second mark on the chart");
        }
    } else if (m_transfer.status == lop::TransferStatus::NoMotion) {
        state.lop_line = _("Running fix needs speed (STW or GPS SOG)");
    } else if (!m_lops.empty()) {
        switch (m_fix.status) {
            case lop::FixStatus::Ok: {
                const lop::LatLon fix_at = EffectiveFixAt();
                const wxString at = wxString::FromUTF8(lop::FormatLatitude(fix_at.lat).c_str()) + "  " +
                                    wxString::FromUTF8(lop::FormatLongitude(fix_at.lon).c_str());
                const wxString time = wxDateTime(static_cast<time_t>(m_fix.time_s)).Format("%H:%M");
                const bool near_danger = m_fix.has_triangle && m_danger_vertex >= 0;
                if (m_transfer.status == lop::TransferStatus::Ok) {
                    const wxString delta = wxString::FromUTF8("\xCE\x94t");
                    const int minutes = static_cast<int>(std::lround(m_transfer.interval_s / 60.0));
                    const wxString run = wxString::FromCDouble(m_transfer.run_nm, 2);
                    state.lop_line =
                        near_danger
                            ? wxString::Format(_("Running fix %s at %s (%s %d min, run %s NM) (near danger)"), at, time,
                                               delta, minutes, run)
                            : wxString::Format(_("Running fix %s at %s (%s %d min, run %s NM)"), at, time, delta, minutes,
                                               run);
                } else {
                    state.lop_line = near_danger ? wxString::Format(_("Fix %s at %s (near danger)"), at, time)
                                                 : wxString::Format(_("Fix %s at %s"), at, time);
                }
                break;
            }
            case lop::FixStatus::Parallel:
                state.lop_line = _("No crossing: lines nearly parallel");
                break;
            case lop::FixStatus::NoCrossing:
                state.lop_line = _("No crossing");
                break;
            case lop::FixStatus::TooFewLops:
            default:
                state.lop_line = _("One LOP: add another for a fix");
                break;
        }
    }
    state.fix_allowed = m_fix.status == lop::FixStatus::Ok;
    if (m_fix.status == lop::FixStatus::Ok) {
        state.danger_visible = m_fix.has_triangle;
        state.danger_armed = m_fix.has_triangle && m_danger_armed;
        state.danger_snapped = m_fix.has_triangle && m_danger_vertex >= 0;
        const wxString em_dash = wxString::FromUTF8("\xE2\x80\x94");
        const wxString dot = wxString::FromUTF8("\xC2\xB7");
        const wxString deg = wxString::FromUTF8("\xC2\xB0");
        if (m_fix.large_triangle) {
            state.lop_note = wxString::Format(_("Large triangle %s re-fix (%s NM)"), em_dash,
                                              wxString::FromCDouble(m_fix.triangle_size_nm, 2));
        } else if (m_fix.has_triangle) {
            state.lop_note = wxString::Format(_("Triangle %s NM"), wxString::FromCDouble(m_fix.triangle_size_nm, 2));
        }
        if (m_fix.poor_cut) {
            if (state.lop_note.empty()) {
                state.lop_note = wxString::Format(_("Poor cut (%d%s) %s re-fix"),
                                                  std::max(0, static_cast<int>(std::lround(m_fix.min_cut_deg))), deg,
                                                  em_dash);
            } else {
                state.lop_note += " " + dot + " " + _("poor cut");
            }
        }
        // Miguens Vol. I PDF pp. 174-175, printed pp. 172-173.
        if (m_transfer.long_interval) {
            if (!state.lop_note.empty()) {
                state.lop_note += " " + dot + " ";
            }
            state.lop_note += wxString::Format(_("Interval > 30 min %s low accuracy"), em_dash);
        }
    }
    // GPS check: hidden when the GPS is lost or Override is on.
    if (m_gps_check_known && !m_override && GpsFresh(now)) {
        const double course = std::fmod(std::round(m_gps_check.course_deg), 360.0);
        state.gps_check_line = wxString::Format(_("GPS %s fix %s NM %s%s"), wxString::FromUTF8("\xE2\x86\x92"),
                                                wxString::FromCDouble(m_gps_check.distance_nm, 2),
                                                wxString::Format("%03.0f", course), wxString::FromUTF8("\xC2\xB0"));
    }
    // Current from the last new fix, rounded as the Set and Drift fields
    // show it (359.6° is 000°, not 360°).
    if (m_current_why != CurrentWhy::None && m_current_start_serial == m_start_serial) {
        const double set = std::fmod(std::round(m_current.set_deg), 360.0);
        const double drift = std::round(m_current.drift_kn * 10.0) / 10.0;
        const int run_min = static_cast<int>(std::lround(m_current.run_s / 60.0));
        const wxString values =
            wxString::Format(_("Current %s%s %s kn %s %d h %02d min"), wxString::Format("%03.0f", set),
                             wxString::FromUTF8("\xC2\xB0"), wxString::FromCDouble(drift, 1),
                             wxString::FromUTF8("\xC2\xB7"), run_min / 60, run_min % 60);
        switch (m_current_why) {
            case CurrentWhy::Ok:
                state.current_line = m_current_used ? wxString::Format(_("%s, in use"), values) : values;
                state.current_offered = !m_current_used;
                state.current_set = set;
                state.current_drift = drift;
                break;
            case CurrentWhy::RunTooShort:
                state.current_line = wxString::Format(_("%s (run under 2 min, not offered)"), values);
                break;
            case CurrentWhy::DriftTooHigh:
                state.current_line = wxString::Format(_("%s (drift over 10 kn, not offered)"), values);
                break;
            case CurrentWhy::NoDr:
                state.current_line = _("Current: no DR running at the fix");
                break;
            case CurrentWhy::FixInFuture:
                state.current_line = _("Current: fix time is in the future");
                break;
            case CurrentWhy::FixBeforeStart:
            default:
                state.current_line = _("Current: fix time is before the DR start");
                break;
        }
    }
    state.fix_tip = m_override ? _("Fix: record it as a chart mark; own ship and DR start from it")
                               : _("Fix: record it as a chart mark; own ship stays on the GPS");
    return state;
}

void lop_pi::LoadConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath(kConfigPath);
    double value = 0;
    if (config->Read("TypedHeading", &value) && lop::ValidHeading(value)) {
        m_typed.hdg_deg = value;
    }
    if (config->Read("Stw", &value) && lop::ValidStw(value)) {
        m_typed.stw_kn = value;
    }
    if (config->Read("Set", &value) && lop::ValidHeading(value)) {
        m_typed.set_deg = value;
    }
    if (config->Read("Drift", &value) && lop::ValidDrift(value)) {
        m_typed.drift_kn = value;
    }
    bool sensor = true;
    if (config->Read("HeadingFromSensor", &sensor)) {
        m_hdg_sensor_wanted = sensor;
    }
}

void lop_pi::SaveConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath(kConfigPath);
    config->Write("TypedHeading", m_typed.hdg_deg);
    config->Write("Stw", m_typed.stw_kn);
    config->Write("Set", m_typed.set_deg);
    config->Write("Drift", m_typed.drift_kn);
    config->Write("HeadingFromSensor", m_hdg_sensor_wanted);
    config->Flush();
}

void lop_pi::EnsureLocaleCatalog() {
    if (m_locale_ready) {
        return;
    }
    m_locale_ready = AddLocaleCatalog(wxString::FromUTF8(kLopCatalog));
}

int lop_pi::InstallToolbarTool() {
    const ToolbarSvgSet icons = WriteToolbarIcons(m_scheme);
    const wxString tip = _("LOP");
    const wxString help = _("Opens the dead reckoning and Override GPS panel");
    int tool_id = -1;
    if (ToolbarIconsReady(icons)) {
        tool_id = InsertPlugInToolSVG(tip, icons.normal, icons.rollover, icons.toggled, wxITEM_CHECK, tip, help,
                                      nullptr, -1, 0, this);
    }
    if (tool_id <= 0) {
        wxBitmap* bitmap = GetPlugInBitmap();
        tool_id = InsertPlugInTool(tip, bitmap, bitmap, wxITEM_CHECK, tip, help, nullptr, -1, 0, this);
    }
    return tool_id;
}
