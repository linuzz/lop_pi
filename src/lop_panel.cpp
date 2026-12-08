#include "lop_panel.h"

#include "display_scale.h"
#include "dr.h"
#include "touch_input.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/control.h>
#include <wx/display.h>
#include <wx/eventfilter.h>
#include <wx/log.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/tglbtn.h>
#include <wx/textctrl.h>
#include <wx/weakref.h>

#include "lop_i18n.h"

#if defined(__WXQT__)
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtGui/QGuiApplication>
#include <QtGui/QInputMethod>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QWidget>
#endif

#if !wxCHECK_VERSION(3, 1, 1)
#define FromDIP(value) (value)
#endif

namespace {

bool TouchLayout() {
#if defined(__OCPN__ANDROID__) || defined(__WXQT__)
    return true;
#else
    return false;
#endif
}

long PanelStyle(wxWindow* parent) {
    if (TouchLayout()) {
        return wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER | (parent ? wxFRAME_FLOAT_ON_PARENT : 0);
    }
    return wxCAPTION | wxCLOSE_BOX | wxFRAME_TOOL_WINDOW | (parent ? wxFRAME_FLOAT_ON_PARENT : 0);
}

// Touch (wxQt on Android): check boxes, buttons and the scroll bar in
// millimetres through a Qt style sheet; wxQt 3.1.0 draws them desktop-sized.
void ApplyTouchStyle(wxWindow* window, double ui) {
#if defined(__WXQT__)
    if (QWidget* widget = window ? window->GetHandle() : nullptr) {
        const std::string sheet = lop::TouchStyleSheet(lop::TouchSizesFor(ui));
        widget->setStyleSheet(QString::fromUtf8(sheet.c_str()));
    }
#else
    (void)window;
    (void)ui;
#endif
}

void PrepareNumericKeyboard(wxWindow* text) {
#if defined(__WXQT__)
    if (auto* edit = qobject_cast<QLineEdit*>(text ? text->GetHandle() : nullptr)) {
        edit->setInputMethodHints(Qt::ImhFormattedNumbersOnly);
    }
#else
    (void)text;
#endif
}

// A button whose label changes (Set here / Tap the chart) keeps the width of
// the longer label. wxQt 3.1.0 does not return the label in GetLabel.
void ReserveLabelWidth(wxButton* button, const wxString& shown, const wxString& other) {
    if (!button) {
        return;
    }
    button->SetMinSize(wxSize(-1, button->GetMinSize().GetHeight()));
    button->SetLabel(other);
    button->InvalidateBestSize();
    const int other_width = button->GetBestSize().GetWidth();
    button->SetLabel(shown);
    button->InvalidateBestSize();
    const int width = std::max(other_width, button->GetBestSize().GetWidth());
    button->SetMinSize(wxSize(width + width / 10, button->GetMinSize().GetHeight()));
}

void EnlargeForTouch(wxWindow* root, const lop::TouchSizes& sizes) {
    if (!root) {
        return;
    }
    for (wxWindow* child : root->GetChildren()) {
        if (auto* button = wxDynamicCast(child, wxButton)) {
            const wxSize best = button->GetBestSize();
            const wxSize min = button->GetMinSize();
            button->SetMinSize(
                wxSize(std::max(min.GetWidth(), best.GetWidth()), std::max(best.GetHeight(), sizes.button)));
        } else if (auto* check = wxDynamicCast(child, wxCheckBox)) {
            const wxSize best = check->GetBestSize();
            check->SetMinSize(wxSize(std::max(best.GetWidth(), sizes.check), std::max(best.GetHeight(), sizes.check)));
        } else if (auto* text = wxDynamicCast(child, wxTextCtrl)) {
            const wxSize best = text->GetBestSize();
            text->SetMinSize(wxSize(std::max(best.GetWidth(), sizes.field), std::max(best.GetHeight(), sizes.button)));
        }
        EnlargeForTouch(child, sizes);
    }
}

// Controls in one set get one size (owner: equal sizes in sets).
void EqualizeWidths(std::initializer_list<wxWindow*> controls) {
    int width = 0;
    for (wxWindow* control : controls) {
        width = std::max({width, control->GetBestSize().GetWidth(), control->GetMinSize().GetWidth()});
    }
    for (wxWindow* control : controls) {
        control->SetMinSize(wxSize(width, control->GetMinSize().GetHeight()));
    }
}

wxString ClassOf(const wxObject* object) {
    const wxClassInfo* info = object ? object->GetClassInfo() : nullptr;
    return info ? wxString(info->GetClassName()) : wxString("none");
}

wxString Number(double value, int decimals) { return wxString::FromCDouble(value, decimals); }

std::string Utf8Of(const wxString& text) {
    const wxScopedCharBuffer buffer = text.utf8_str();
    return buffer.data() ? std::string(buffer.data()) : std::string();
}

// Android (OpenCPN 5.14, wxQt 3.1.0), pelo opencpn.log do SM-S938B:
// - um toque no painel chega como dois ou mais cliques em menos de meio
//   segundo; uma caixa marcava e desmarcava. Só o primeiro clique de cada
//   controle numa rajada vale (RepeatGuard); a caixa repetida volta atrás;
// - o texto de uma caixa de marcar recebe o toque, mas sem a caixa: tocar
//   no texto marca a caixa da mesma linha;
// - o painel não recebe o movimento do dedo (o press e o release chegam
//   juntos), por isso a rolagem é pelos botões ▲ ▼ e pela barra;
// - um toque ao lado do quadrado da caixa (ou que escorrega antes de soltar)
//   chega à caixa mas não a marca: se o press e o release foram na mesma
//   caixa e nenhum clique veio, o filtro marca a caixa (on_box_tap);
// - o painel não se redesenha depois de uma mudança até ser escondido e
//   mostrado de novo: depois de cada clique que vale, on_changed;
// - a rajada também traz um release sem press antes (log da 1.0.17): um
//   clique só vale se um press chegou ao próprio controle antes dele.
// As primeiras 2000 entradas vão para o opencpn.log, com o nome de cada
// controle, para comparar com uma gravação da tela.
class TouchPanelFilter : public wxEventFilter {
public:
    TouchPanelFilter(wxWindow* panel, std::function<bool(wxWindow*)> on_label_tap,
                     std::function<void(wxCheckBox*)> on_box_tap, std::function<void()> on_changed)
        : m_panel(panel),
          m_on_label_tap(std::move(on_label_tap)),
          m_on_box_tap(std::move(on_box_tap)),
          m_on_changed(std::move(on_changed)) {}

    int FilterEvent(wxEvent& event) override {
        const wxEventType type = event.GetEventType();
        if (type != wxEVT_LEFT_DOWN && type != wxEVT_LEFT_DCLICK && type != wxEVT_LEFT_UP && type != wxEVT_MOTION &&
            type != wxEVT_BUTTON &&
            type != wxEVT_CHECKBOX && type != wxEVT_TOGGLEBUTTON) {
            return Event_Skip;
        }
        wxWindow* target = wxDynamicCast(event.GetEventObject(), wxWindow);
        const bool inside = IsInside(target, m_panel);
        if (type == wxEVT_MOTION) {
            // Só para saber se algum movimento do dedo chega ao painel.
            if (inside && static_cast<wxMouseEvent&>(event).LeftIsDown() && m_motions_logged < 10) {
                ++m_motions_logged;
                Log(type, target, inside, event, "");
            }
            return Event_Skip;
        }
        int result = Event_Skip;
        const char* note = "";
        if (type == wxEVT_LEFT_DOWN || type == wxEVT_LEFT_DCLICK) {
            // Segundo toque rápido: o Qt manda um duplo clique no lugar do press.
            if (inside) {
                if (wxDynamicCast(target, wxControl) && !wxDynamicCast(target, wxStaticText)) {
                    m_down_control = target;
                    m_down_fresh = true;
                }
                auto* box = wxDynamicCast(target, wxCheckBox);
                if (box) {
                    m_pressed_box = box;
                    m_box_clicked = false;
                } else if (m_pressed_box && !IsInside(m_pressed_box, target)) {
                    // O press que sobe da caixa aos pais não apaga; um em outro controle apaga.
                    m_pressed_box = nullptr;
                }
            }
        } else if (type == wxEVT_LEFT_UP) {
            if (inside && wxDynamicCast(target, wxStaticText) && m_on_label_tap && m_on_label_tap(target)) {
                note = " tap-label";
            }
            auto* box = wxDynamicCast(target, wxCheckBox);
            if (inside && box && box == m_pressed_box) {
                m_pressed_box = nullptr;
                // O clique nativo, quando vem, chega logo depois do release.
                // Depois dele, se não veio, a caixa é marcada pelo painel.
                // A lista de marcações pode recriar a caixa antes disso.
                wxWeakRef<wxCheckBox> pressed(box);
                m_panel->CallAfter([this, pressed] {
                    if (pressed && !m_box_clicked && m_on_box_tap) {
                        m_on_box_tap(pressed.get());
                    }
                });
            }
        } else if (inside) {
            if (type == wxEVT_CHECKBOX) {
                m_box_clicked = true;
            }
            // Clique do próprio painel (texto da caixa, toque ao lado) não tem press.
            const bool synthetic = m_allow_next;
            m_allow_next = false;
            const bool pressed = synthetic || (target == m_down_control && m_down_fresh);
            if (target == m_down_control) {
                m_down_fresh = false;
            }
            const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now().time_since_epoch())
                                 .count();
            const bool repeat =
                lop::IsRepeatedTap(m_guard, reinterpret_cast<std::uintptr_t>(target), static_cast<long long>(now));
            if (repeat || !pressed) {
                if (type == wxEVT_CHECKBOX) {
                    if (auto* box = wxDynamicCast(target, wxCheckBox)) {
                        box->SetValue(!box->GetValue());
                    }
                }
                result = Event_Processed;
                note = repeat ? " repeat-ignored" : " no-press-ignored";
            } else if (m_on_changed) {
                m_on_changed();
            }
        }
        Log(type, target, inside, event, note);
        return result;
    }

    // Para o painel registrar o que faz por conta própria (marcar, redesenhar).
    void Note(const wxString& text) {
        if (m_left <= 0) {
            return;
        }
        --m_left;
        wxLogMessage("lop touch: %s", text);
    }

    // O próximo clique é do próprio painel e não precisa de press.
    void AllowNext() { m_allow_next = true; }

private:
    static bool IsInside(wxWindow* window, wxWindow* ancestor) {
        for (wxWindow* w = window; w; w = w->GetParent()) {
            if (w == ancestor) {
                return true;
            }
        }
        return false;
    }

    void Log(wxEventType type, wxWindow* target, bool inside, const wxEvent& event, const char* note) {
        if (m_left <= 0) {
            return;
        }
        --m_left;
        const char* what = type == wxEVT_LEFT_DOWN    ? "down"
                           : type == wxEVT_LEFT_DCLICK ? "dclick"
                           : type == wxEVT_LEFT_UP  ? "up"
                           : type == wxEVT_MOTION   ? "motion"
                           : type == wxEVT_BUTTON   ? "button"
                           : type == wxEVT_CHECKBOX ? "checkbox"
                                                    : "toggle";
        wxString detail;
        if (type == wxEVT_LEFT_DOWN || type == wxEVT_LEFT_DCLICK || type == wxEVT_LEFT_UP || type == wxEVT_MOTION) {
            const wxMouseEvent& mouse = static_cast<const wxMouseEvent&>(event);
            detail = wxString::Format(" at %d,%d", mouse.GetX(), mouse.GetY());
        }
        if (target && wxDynamicCast(target, wxControl)) {
            detail += " \"" + target->GetName() + "\"";
        }
        if (auto* box = wxDynamicCast(target, wxCheckBox)) {
            detail += box->GetValue() ? " checked" : " unchecked";
        }
        wxLogMessage("lop touch: %s on %s (%s)%s%s capture=%s", what, ClassOf(target), inside ? "panel" : "other",
                     detail, note, ClassOf(wxWindow::GetCapture()));
    }

    wxWindow* m_panel = nullptr;
    std::function<bool(wxWindow*)> m_on_label_tap;
    std::function<void(wxCheckBox*)> m_on_box_tap;
    std::function<void()> m_on_changed;
    wxCheckBox* m_pressed_box = nullptr;
    bool m_box_clicked = false;
    wxWindow* m_down_control = nullptr;
    bool m_down_fresh = false;
    bool m_allow_next = false;
    lop::RepeatGuard m_guard;
    int m_motions_logged = 0;
    int m_left = 2000;
};
}  // namespace

LopPanel::LopPanel(wxWindow* parent, LopHost* host, const LopPanelValues& values)
    : wxFrame(parent, wxID_ANY, _("LOP"), wxDefaultPosition, wxDefaultSize, PanelStyle(parent)), m_host(host) {
    const double ui = TouchLayout() && m_host ? m_host->UiScale() : 1.0;
    if (TouchLayout()) {
        // Before the children: the style applies to every control made after.
        ApplyTouchStyle(this, ui);
        m_touch_filter = std::make_unique<TouchPanelFilter>(
            this, [](wxWindow*) { return false; },
            [this](wxCheckBox* box) {
                box->SetValue(!box->GetValue());
                wxCommandEvent click(wxEVT_CHECKBOX, box->GetId());
                click.SetEventObject(box);
                click.SetInt(box->GetValue() ? 1 : 0);
                static_cast<TouchPanelFilter*>(m_touch_filter.get())->AllowNext();
                box->GetEventHandler()->ProcessEvent(click);
            },
            [this] {
                Refresh();
                Update();
            });
        wxEvtHandler::AddFilter(m_touch_filter.get());
    }

    m_scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
    m_scroll->SetScrollRate(0, lop::ScalePx(16, ui));
    wxWindow* p = m_scroll;
    const int gap = FromDIP(6);
    auto* body = new wxBoxSizer(wxVERTICAL);

    m_override = new wxCheckBox(p, wxID_ANY, _("Override GPS"));
    m_override->SetToolTip(_("Own ship follows this plugin, not the GPS, while checked."));
    wxFont bold = m_override->GetFont();
    bold.MakeBold();
    m_override->SetFont(bold);
    body->Add(m_override, 0, wxALL, gap);
    m_hint = new wxStaticText(p, wxID_ANY, "");
    body->Add(m_hint, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);

    auto* start_row = new wxBoxSizer(wxHORIZONTAL);
    m_from_gps = new wxButton(p, wxID_ANY, _("Start from GPS"));
    m_set_here = new wxButton(p, wxID_ANY, _("Set here"));
    ReserveLabelWidth(m_set_here, _("Set here"), _("Tap the chart"));
    EqualizeWidths({m_from_gps, m_set_here});
    start_row->Add(m_from_gps, 1, wxRIGHT, gap);
    start_row->Add(m_set_here, 1);
    body->Add(start_row, 0, wxALL | wxEXPAND, gap);

    auto* position = new wxFlexGridSizer(2, gap, gap);
    position->AddGrowableCol(1);
    m_lat = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_lon = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_lat->SetHint("23 05.2 S");
    m_lon->SetHint("043 10.1 W");
    position->Add(new wxStaticText(p, wxID_ANY, _("Lat")), 0, wxALIGN_CENTER_VERTICAL);
    position->Add(m_lat, 1, wxEXPAND);
    position->Add(new wxStaticText(p, wxID_ANY, _("Lon")), 0, wxALIGN_CENTER_VERTICAL);
    position->Add(m_lon, 1, wxEXPAND);
    body->Add(position, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);
    m_set_typed = new wxButton(p, wxID_ANY, _("Start at this position"));
    body->Add(m_set_typed, 0, wxALL | wxEXPAND, gap);

    m_sensor = new wxCheckBox(p, wxID_ANY, _("Heading from sensor"));
    m_sensor->SetValue(values.heading_from_sensor);
    body->Add(m_sensor, 0, wxLEFT | wxRIGHT | wxBOTTOM, gap);

    auto* motion = new wxFlexGridSizer(2, gap, gap);
    motion->AddGrowableCol(1);
    auto add_number = [&](const wxString& label, double value, int decimals) {
        auto* field = new wxTextCtrl(p, wxID_ANY, Number(value, decimals));
        PrepareNumericKeyboard(field);
        motion->Add(new wxStaticText(p, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
        motion->Add(field, 1, wxEXPAND);
        return field;
    };
    m_hdg = add_number(_("HDG (°)"), values.hdg, 1);
    m_stw = add_number(_("STW (kn)"), values.stw, 1);
    m_set = add_number(_("Set (°)"), values.set, 0);
    m_drift = add_number(_("Drift (kn)"), values.drift, 1);
    EqualizeWidths({m_lat, m_lon, m_hdg, m_stw, m_set, m_drift});
    body->Add(motion, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);

    m_position = new wxStaticText(p, wxID_ANY, "");
    m_source = new wxStaticText(p, wxID_ANY, "");
    m_heading = new wxStaticText(p, wxID_ANY, "");
    body->Add(m_position, 0, wxLEFT | wxRIGHT | wxTOP, gap);
    body->Add(m_source, 0, wxLEFT | wxRIGHT, gap);
    body->Add(m_heading, 0, wxLEFT | wxRIGHT | wxBOTTOM, gap);

    if (TouchLayout()) {
        EnlargeForTouch(m_scroll, lop::TouchSizesFor(ui));
    }
    m_scroll->SetSizer(body);
    auto* root = new wxBoxSizer(wxVERTICAL);
    root->Add(m_scroll, 1, wxEXPAND);
    SetSizer(root);

    m_override->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        const bool now = m_host ? m_host->OnOverride(m_override->GetValue()) : false;
        m_override->SetValue(now);
    });
    m_from_gps->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_host) {
            m_host->OnStartFromGps();
        }
    });
    m_set_here->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_host) {
            m_host->OnSetHereArmed(!m_set_here_armed);
        }
    });
    m_set_typed->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnTypedPosition(); });
    m_lat->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { OnTypedPosition(); });
    m_lon->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { OnTypedPosition(); });
    m_sensor->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        if (m_host) {
            m_host->OnHeadingFromSensor(m_sensor->GetValue());
        }
    });
    m_hdg->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { OnNumber(m_hdg, lop::ValidHeading, &LopHost::OnTypedHeading); });
    m_stw->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { OnNumber(m_stw, lop::ValidStw, &LopHost::OnStw); });
    m_set->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { OnNumber(m_set, lop::ValidHeading, &LopHost::OnSet); });
    m_drift->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { OnNumber(m_drift, lop::ValidDrift, &LopHost::OnDrift); });
    Bind(wxEVT_CLOSE_WINDOW, &LopPanel::OnClose, this);

    Layout();
    Fit();
    KeepInsideWorkArea();
}

LopPanel::~LopPanel() {
    if (m_touch_filter) {
        wxEvtHandler::RemoveFilter(m_touch_filter.get());
    }
}

void LopPanel::OnClose(wxCloseEvent& event) {
    if (m_allow_destroy || !event.CanVeto()) {
        event.Skip();
        return;
    }
    event.Veto();
    Hide();
    if (m_host) {
        m_host->OnPanelClosed();
    }
}

void LopPanel::Flag(wxTextCtrl* field, bool bad) {
    const wxColour colour = bad ? wxColour(255, 200, 200) : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
    if (field->GetBackgroundColour() != colour) {
        field->SetBackgroundColour(colour);
        field->Refresh();
    }
}

// An invalid value is flagged and the last valid one stays in force.
void LopPanel::OnNumber(wxTextCtrl* field, bool (*valid)(double), void (LopHost::*apply)(double)) {
    double value = 0;
    const bool ok = lop::ParseDecimal(Utf8Of(field->GetValue()), value) && valid(value);
    Flag(field, !ok);
    if (ok && m_host) {
        (m_host->*apply)(value);
    }
}

void LopPanel::OnTypedPosition() {
    double lat = 0;
    double lon = 0;
    const bool lat_ok = lop::ParseLatitude(Utf8Of(m_lat->GetValue()), lat);
    const bool lon_ok = lop::ParseLongitude(Utf8Of(m_lon->GetValue()), lon);
    Flag(m_lat, !lat_ok);
    Flag(m_lon, !lon_ok);
    if (lat_ok && lon_ok && m_host) {
        m_host->OnTypedPosition(lat, lon);
    }
}

void LopPanel::ShowState(const LopPanelState& state) {
    bool relayout = false;
    auto text = [&relayout](wxStaticText* label, const wxString& value) {
        if (label->GetLabel() != value) {
            label->SetLabel(value);
            relayout = true;
        }
        if (label->IsShown() != !value.empty()) {
            label->Show(!value.empty());
            relayout = true;
        }
    };
    if (m_override->GetValue() != state.override_on) {
        m_override->SetValue(state.override_on);
    }
    m_override->Enable(state.override_on || state.override_allowed);
    m_from_gps->Enable(state.start_from_gps_allowed);
    if (m_set_here_armed != state.set_here_armed) {
        m_set_here_armed = state.set_here_armed;
        m_set_here->SetLabel(m_set_here_armed ? _("Tap the chart") : _("Set here"));
    }
    text(m_hint, state.hint);
    text(m_position, state.position_line);
    text(m_source, state.source_line);
    text(m_heading, state.heading_line);
    if (relayout) {
        m_scroll->Layout();
        m_scroll->FitInside();
        if (!TouchLayout()) {
            Fit();
        }
    }
}

// Android and tablet: full width at the bottom of the chart, at most half its
// height; the content scrolls. Desktop: the size of the content.
void LopPanel::KeepInsideWorkArea() {
    if (!TouchLayout()) {
        m_scroll->SetMinSize(m_scroll->GetSizer()->GetMinSize());
        Fit();
        return;
    }
    const double ui = m_host ? m_host->UiScale() : 1.0;
    int index = wxDisplay::GetFromWindow(this);
    if (index == wxNOT_FOUND || index < 0 || static_cast<unsigned int>(index) >= wxDisplay::GetCount()) {
        index = 0;
    }
    wxRect area = wxDisplay(index).GetClientArea();
    if (wxWindow* parent = GetParent()) {
        const wxRect inside = area.Intersect(parent->GetScreenRect());
        if (inside.GetWidth() > 0 && inside.GetHeight() > 0) {
            area = inside;
        }
    }
    const int content = m_scroll->GetSizer()->GetMinSize().GetHeight() + FromDIP(8);
    const lop::PxRect sheet = lop::BottomSheetRect({area.x, area.y, area.width, area.height}, content, 0.5,
                                                   lop::ScalePx(160, ui));
    SetSize(sheet.x, sheet.y, sheet.width, sheet.height);
    m_scroll->FitInside();
}
