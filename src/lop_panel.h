#pragma once

#include <functional>
#include <map>
#include <memory>

#include <wx/frame.h>
#include <wx/string.h>
#include <wx/timer.h>

class wxButton;
class wxCheckBox;
class wxEventFilter;
class wxScrolledWindow;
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
};

class LopPanel : public wxFrame {
public:
    LopPanel(wxWindow* parent, LopHost* host, const LopPanelValues& values);
    ~LopPanel() override;

    void ShowState(const LopPanelState& state);
    void AllowDestroy() { m_allow_destroy = true; }
    void KeepInsideWorkArea();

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
    void RequestTouchRepaint(int delay_ms = 0);
    void ScrollPage(int direction);
    void WrapStatus();
    static void Flag(wxTextCtrl* field, bool bad);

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
    wxTextCtrl* m_select_on_up = nullptr;
    int m_wrap = 0;
    std::map<wxStaticText*, wxString> m_raw_text;  // labels before Wrap
    bool m_repaint_pending = false;
    wxTimer m_repaint_timer;
    std::function<void()> m_disconnect_keyboard;
    std::unique_ptr<wxEventFilter> m_touch_filter;
};
