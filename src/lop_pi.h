#pragma once

#include "current_fix.h"
#include "dr.h"
#include "lop.h"
#include "lop_panel.h"
#include "ocpn_headers.h"
#include "override_border.h"
#include "priority_override.h"
#include "running_fix.h"

#include <map>
#include <memory>
#include <vector>

#include <wx/font.h>

class FeedTimer;

class lop_pi : public opencpn_plugin_118, public LopHost {
public:
    explicit lop_pi(void* plugin_manager);
    ~lop_pi() override;

    int Init() override;
    bool DeInit() override;

    int GetAPIVersionMajor() override;
    int GetAPIVersionMinor() override;
    int GetPlugInVersionMajor() override;
    int GetPlugInVersionMinor() override;
    int GetPlugInVersionPatch() override;
    int GetPlugInVersionPost() override;
    const char* GetPlugInVersionPre() override;
    const char* GetPlugInVersionBuild() override;

    wxBitmap* GetPlugInBitmap() override;
    wxString GetCommonName() override;
    wxString GetShortDescription() override;
    wxString GetLongDescription() override;
    int GetToolbarToolCount() override;
    void OnToolbarToolCallback(int id) override;
    void SetColorScheme(PI_ColorScheme scheme) override;
    void SetPositionFixEx(PlugIn_Position_Fix_Ex& pfix) override;

    bool RenderOverlay(wxDC& dc, PlugIn_ViewPort* viewport) override;
    bool RenderGLOverlay(wxGLContext* context, PlugIn_ViewPort* viewport) override;
    bool RenderOverlayMultiCanvas(wxDC& dc, PlugIn_ViewPort* viewport, int canvas_index, int priority) override;
    bool RenderGLOverlayMultiCanvas(wxGLContext* context, PlugIn_ViewPort* viewport, int canvas_index,
                                    int priority) override;
    bool MouseEventHook(wxMouseEvent& event) override;

    // LopHost: what the panel asks.
    bool OnOverride(bool on) override;
    void OnStartFromGps() override;
    void OnSetHereArmed(bool armed) override;
    void OnTypedPosition(double lat, double lon) override;
    void OnHeadingFromSensor(bool sensor) override;
    void OnTypedHeading(double degrees) override;
    void OnStw(double knots) override;
    void OnSet(double degrees) override;
    void OnDrift(double knots) override;
    void OnPanelClosed() override;
    double UiScale() const override;
    void OnLopAdd(int type) override;
    void OnLopValue(int index, double value) override;
    void OnLopTime(int index, double time_s) override;
    void OnLopRemove(int index) override;
    void OnFix() override;
    void OnDangerToggle() override;
    void OnCurrentUsed() override;
    wxBitmap LopIcon(int which, int px) override;
    int ToolIconPx() const override;

    // Called once a second by the feed timer.
    void OnTick();
    // The ship's motion now, into the DR-leg history for running fixes:
    // called by the feed timer after OnTick.
    void RecordMotion();

protected:
    enum class StartSource { None, Gps, Chart, Typed, Fix };

    // Override GPS: true when own ship now follows the plugin. Turning it on
    // starts DR from the GPS when no start point was set; it fails (and
    // stays off) with no position at all or when OpenCPN cannot reorder its
    // comm priorities.
    bool SetOverride(bool on);
    bool StartFromGps();
    void StartAt(lop::LatLon where, StartSource source);
    // Own ship to a fix: DR starts at the fix time, so the run since then is
    // caught up on the next tick (StartAt uses the time now).
    void StartAtFix(lop::LatLon where, double time_s);
    // A new heading, speed or current: starts a new leg in the history and
    // redoes the fix, as a running fix depends on the run.
    void OnMotionChanged();
    // Fix from the LOPs, nearest the DR position, else the GPS, else the
    // chart centre. Earlier LOPs of a running fix are transferred first.
    void UpdateFix();
    lop::LatLon FixReference() const;
    lop::GroundVector FixGroundVector() const;
    lop::LatLon EffectiveFixAt() const;
    void ResetDanger();
    void ClearLops();
    // A permanent OpenCPN mark at the fix, named by its time (HHMM).
    void RecordFixMark();
    bool HeadingFromSensor(double now) const;
    lop::Motion CurrentMotion(double now) const;
    static double NowSeconds();
    void RefreshCanvases() const;
    void OnStateChanged();

    bool m_override = false;
    bool m_override_available = false;
    lop::DeadReckoner m_dr;
    StartSource m_start_source = StartSource::None;
    unsigned m_start_serial = 0;    // counts DR starts, for the panel's Lat/Lon
    lop::Motion m_typed;
    bool m_hdg_sensor_wanted = true;
    bool m_gps_valid = false;
    lop::LatLon m_gps;
    double m_gps_time = 0;
    // GPS course and speed with the last accepted fix (0.3.0), to take the
    // GPS position back to a fix's time.
    bool m_gps_motion_valid = false;
    double m_gps_cog = 0;
    double m_gps_sog = 0;
    double m_override_off_time = -1e9;
    bool m_sensor_hdg_valid = false;
    double m_sensor_hdg = 0;
    double m_sensor_time = 0;
    int m_tool_id = -1;
    // Lines of position, oldest first. While m_lop_armed, the next chart tap
    // is the object (or the next transit mark, m_lop_mark) of the last one.
    std::vector<lop::Lop> m_lops;
    bool m_lop_armed = false;
    bool m_lop_pressed = false;
    int m_lop_mark = 0;
    bool m_lops_used = false;  // sent to own ship; the next LOP starts afresh
    unsigned m_lop_serial = 0;  // rows added or removed
    unsigned m_lop_focus_serial = 0;
    int m_lop_focus_row = -1;
    lop::MotionLog m_motion_log;  // DR legs, for running fixes
    lop::LopTransfer m_transfer;  // the LOPs m_fix was solved from
    lop::Fix m_fix;
    int m_danger_vertex = -1;  // -1 centroid, 0..2 snapped triangle vertex
    bool m_danger_armed = false;
    bool m_danger_pressed = false;
    bool m_fix_recorded = false;  // the last mark, so a double tap adds one
    lop::Fix m_recorded_fix;
    // Set/drift revealed by the last new fix (0.3.0): the EP at the fix time
    // against the fix, offered to DR by the panel's Use.
    enum class CurrentWhy { None, Ok, NoDr, FixBeforeStart, FixInFuture, RunTooShort, DriftTooHigh };
    bool IsNewFix() const;
    void CaptureCurrent();
    // Override off: GPS position at the fix time -> fix, as a GPS check.
    void CaptureGpsCheck();
    bool GpsFresh(double now) const;
    bool m_gps_check_known = false;
    lop::RhumbLeg m_gps_check;
    CurrentWhy m_current_why = CurrentWhy::None;
    lop::CurrentFix m_current;
    bool m_current_used = false;
    // m_start_serial after the fix: a later DR start (GPS, chart, typed)
    // makes the current stale, so the row goes.
    unsigned m_current_start_serial = 0;
    PI_ColorScheme m_scheme = PI_GLOBAL_COLOR_SCHEME_DAY;

private:
    void EnsureLocaleCatalog();
    int InstallToolbarTool();
    void LoadConfig();
    void SaveConfig();
    void Feed(double now);
    bool DrawBorder(wxDC* dc, PlugIn_ViewPort* viewport, int canvas_index);
    bool LopTap(wxMouseEvent& event);
    bool DangerTap(wxMouseEvent& event);
    bool DrawLops(wxDC* dc, PlugIn_ViewPort* viewport, int canvas_index);
    wxString BorderLabel() const;
    wxFont LabelFont() const;

    void ShowPanel(bool show);
    LopPanelState PanelState() const;

    bool m_locale_ready = false;
    LopPanel* m_panel = nullptr;
    bool m_set_here_armed = false;
    bool m_set_here_pressed = false;
    std::map<int, PlugIn_ViewPort> m_viewports;  // last viewport drawn, per canvas
    std::unique_ptr<FeedTimer> m_timer;
    lop::PriorityOverride m_priority;
};
