#pragma once

#include <functional>
#include <map>
#include <memory>
#include <vector>

#include <wx/bitmap.h>

#include <wx/frame.h>
#include <wx/string.h>
#include <wx/timer.h>
#include <wx/weakref.h>

class wxButton;
class wxCheckBox;
class wxFlexGridSizer;
class LopIconButton;
class wxEventFilter;
class wxScrolledWindow;
class wxSizerItem;
class wxStaticText;
class wxTextCtrl;

// What the panel asks of the plugin.
class LopHost {
public:
    virtual ~LopHost() = default;
    // Returns the state Override GPS is in afterwards (it may refuse).
    virtual bool OnOverride(bool on) = 0;
    virtual void OnStartFromGps() = 0;
    virtual void OnSetHereArmed(bool armed) = 0;
    virtual void OnTypedPosition(double lat, double lon) = 0;
    virtual void OnHeadingFromSensor(bool sensor) = 0;
    virtual void OnTypedHeading(double degrees) = 0;
    virtual void OnStw(double knots) = 0;
    virtual void OnSet(double degrees) = 0;
    virtual void OnDrift(double knots) = 0;
    virtual void OnPanelClosed() = 0;
    virtual double UiScale() const = 0;
    // Lines of position. `type` is a LopButton (0 B, 1 R, 2 T); `index`
    // counts the rows of LopPanelState::lops.
    virtual void OnLopAdd(int type) = 0;
    virtual void OnLopValue(int index, double value) = 0;
    virtual void OnLopTime(int index, double time_s) = 0;
    virtual void OnLopRemove(int index) = 0;
    // Fix: record the fix as a chart mark; with Override GPS, own ship too.
    virtual void OnFix() = 0;
    // Danger: arm chart tap to pick vertex nearest danger, or return to centre.
    virtual void OnDangerToggle() = 0;
    // Use: the panel put the fix's current in Set and Drift.
    virtual void OnCurrentUsed() = 0;
    // Button icon (a LopButton) at `px` square; may be invalid.
    virtual wxBitmap LopIcon(int which, int px) = 0;
    // Side of OpenCPN's own toolbar icons in pixels (touch tile size).
    virtual int ToolIconPx() const = 0;
};

struct LopRowState {
    int type = 0;     // 0 bearing, 1 range, 2 transit
    wxString value;   // the applied value, or empty
    wxString time;    // "hh:mm", local
};

struct LopPanelValues {
    bool heading_from_sensor = true;
    double hdg = 0;
    double stw = 0;
    double set = 0;
    double drift = 0;
};

// What the panel shows; refreshed once a second and after every change.
struct LopPanelState {
    bool override_on = false;
    bool override_allowed = false;
    bool start_from_gps_allowed = false;
    bool set_here_armed = false;
    wxString hint;           // why Override cannot be checked, or empty
    wxString position_line;  // "23°05.200'S 043°10.100'W"
    wxString source_line;    // where DR started and how long ago
    wxString heading_line;   // which heading is in use
    // The DR start point, for the Lat/Lon fields. The fields are refilled
    // only when start_serial changes (a new start), not while typing.
    bool start_known = false;
    double start_lat = 0;
    double start_lon = 0;
    unsigned start_serial = 0;
    // LOP rows; the row widgets are rebuilt only when lop_serial changes.
    std::vector<LopRowState> lops;
    unsigned lop_serial = 0;
    wxString lop_line;  // what to tap next, or the fix, or why there is none
    wxString lop_note;  // triangle size / large-triangle or poor-cut warning
    bool danger_visible = false;
    bool danger_armed = false;
    bool danger_snapped = false;
    bool fix_allowed = false;
    wxString fix_tip;
    // Current from the last fix: the row shows when current_line is not
    // empty; Use only when current_offered. Set and drift are already
    // rounded as the fields show them (0 and 1 decimals).
    wxString current_line;
    bool current_offered = false;
    double current_set = 0;
    double current_drift = 0;
    wxString gps_check_line;  // "GPS → fix 0.12 NM 045°", or empty
    // Focus this row's value field when focus_serial changes (after the
    // object was tapped), so the navigator only types the number.
    int focus_row = -1;
    unsigned focus_serial = 0;
};

class LopPanel : public wxFrame {
public:
    LopPanel(wxWindow* parent, LopHost* host, const LopPanelValues& values);
    ~LopPanel() override;

    void ShowState(const LopPanelState& state);
    void AllowDestroy() { m_allow_destroy = true; }
    void KeepInsideWorkArea();
    void RestyleIcons();  // colour scheme changed

private:
    void OnClose(wxCloseEvent& event);
    struct NumberField {
        wxTextCtrl* field = nullptr;
        bool (*valid)(double) = nullptr;
        void (LopHost::*apply)(double) = nullptr;
        double applied = 0;
    };
    void AddNumberBindings(NumberField& number);
    static bool ParseNumber(const NumberField& number, double& value);
    void ApplyNumber(NumberField& number);
    void ApplyAllNumbers();
    void OnTypedPosition();
    void PrepareField(wxTextCtrl* field);
    void RequestTouchRepaint(int delay_ms = 0, bool log = true);
    bool IsVisibleInScroll(wxWindow* child) const;
    void ScrollPage(int direction);
    void WrapStatus();
    int ScrollRoom() const;     // width beside the scroll bar, from Qt where it can tell
    void NarrowToScrollRoom();  // touch: adjust m_wrap and bar pad to ScrollRoom()
    void OnParentSize(wxSizeEvent& event);
    int ScrollViewportHeight() const;
    int ScrollMaxY() const;
    void SyncTouchScrollBar();
    void LayoutScrollPreservingOffset();
    wxString TouchScrollStateText() const;
    static void Flag(wxTextCtrl* field, bool bad);
    struct LopRow {
        int type = 0;
        wxTextCtrl* value = nullptr;  // none for a transit
        wxTextCtrl* time = nullptr;   // "⏱ hh:mm"
        wxButton* remove = nullptr;   // ×
        wxString shown_value;  // last value put in the field from the state
        wxString shown_time;
        wxString typed;        // the field's text at its last change (wxEVT_TEXT)
        wxString composing;    // Android: field text with the keyboard's uncommitted text
    };
    void AddLopButtons(wxWindow* parent, wxSizer* body, int gap, double ui);
    void RebuildLopRows();
    bool FillLopRows();  // true if a field changed
    void ApplyLopValue(size_t index);
    void TouchNote(const wxString& text);  // Android: a line in opencpn.log
    void ApplyLopTime(size_t index);
    void ApplyLopFields();
    void FitTouchWidths();  // touch: rows sized from the panel width
    void UseCurrent();
    void ToggleDanger();
    int WrapWidthFor(wxStaticText* label) const;

    LopHost* m_host = nullptr;
    bool m_allow_destroy = false;
    wxScrolledWindow* m_scroll = nullptr;
    wxCheckBox* m_override = nullptr;
    wxStaticText* m_hint = nullptr;
    wxButton* m_from_gps = nullptr;
    wxButton* m_set_here = nullptr;
    wxTextCtrl* m_lat = nullptr;
    wxTextCtrl* m_lon = nullptr;
    wxButton* m_set_typed = nullptr;
    wxCheckBox* m_sensor = nullptr;
    NumberField m_hdg;
    NumberField m_stw;
    NumberField m_set;
    NumberField m_drift;
    wxStaticText* m_position = nullptr;
    wxStaticText* m_source = nullptr;
    wxStaticText* m_heading = nullptr;
    bool m_set_here_armed = false;
    unsigned m_start_serial = 0;
    LopIconButton* m_lop_buttons[4] = {nullptr, nullptr, nullptr, nullptr};  // B R T Fix
    wxFlexGridSizer* m_lop_grid = nullptr;
    wxStaticText* m_lop_line = nullptr;
    wxStaticText* m_lop_note = nullptr;  // triangle size / large-triangle or poor-cut warning
    wxButton* m_danger = nullptr;
    bool m_danger_visible = false;
    bool m_danger_armed = false;
    bool m_danger_snapped = false;
    bool m_danger_pending = false;
    wxStaticText* m_current = nullptr;  // "Current 123° 1.4 kn · 0 h 42 min"
    wxButton* m_use_current = nullptr;
    wxStaticText* m_gps_check = nullptr;
    bool m_current_offered = false;
    double m_current_set = 0;
    double m_current_drift = 0;
    std::vector<LopRow> m_lop_rows;
    LopPanelState m_lop_state;  // last LOP part of the state shown
    unsigned m_lop_serial = 0;
    unsigned m_focus_serial = 0;
    bool m_rebuild_pending = false;
    bool m_rebuilding = false;
    wxTextCtrl* m_select_on_up = nullptr;
    int m_wrap = 0;
    wxSizerItem* m_bar_pad = nullptr;  // touch: room kept free for the scroll bar
    std::map<wxStaticText*, wxString> m_raw_text;    // labels before Wrap
    std::map<wxStaticText*, wxSize> m_wrapped_size;  // last laid-out label best size
    bool m_repaint_pending = false;
    bool m_repaint_log = false;
    bool m_suppress_scroll_log = false;
    bool m_use_pending = false;  // Use tapped, work waits for CallAfter (0.3.2)
    wxTimer m_repaint_timer;
    std::function<void()> m_disconnect_keyboard;
    wxWeakRef<wxWindow> m_parent_observed;
    wxSize m_last_parent_size;
    bool m_resize_pending = false;
    std::unique_ptr<wxEventFilter> m_touch_filter;
};
