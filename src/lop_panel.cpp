#include "lop_panel.h"

#include "display_scale.h"
#include "dr.h"
#include "icon_button_layout.h"
#include "lop.h"
#include "toolbar_icon.h"
#include "touch_input.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/control.h>
#include <wx/datetime.h>
#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/display.h>
#include <wx/eventfilter.h>
#include <wx/image.h>
#include <wx/log.h>
#include <wx/panel.h>
#include <wx/renderer.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/tglbtn.h>
#include <wx/textctrl.h>
#include <wx/weakref.h>

#include "lop_i18n.h"

#if defined(__WXQT__)
#include <QtCore/QEvent>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtGui/QGuiApplication>
// Needs android/qt_stubs/QtGui/qvector2d.h on the Android build (see there).
#include <QtGui/QInputMethodEvent>
#include <QtGui/QInputMethod>
#include <QtWidgets/QAbstractScrollArea>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QScrollBar>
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
        edit->setInputMethodHints(Qt::ImhFormattedNumbersOnly | Qt::ImhNoPredictiveText);
    }
#else
    (void)text;
#endif
}

// Grey hint text in an empty field. wx's generic hint (used where the port
// has no native one) puts the hint in as text and hides it from GetValue()
// while it thinks the hint is shown. On Android the hint swallowed typed LOP
// values (0.2.5 log: "LOP 0 text \"\"" on every key, and "bearing °" back
// after the keyboard closed), while HDG and STW, without a hint, worked.
// Qt's own placeholder is never part of the text.
void SetFieldHint(wxTextCtrl* field, const wxString& hint) {
#if defined(__WXQT__)
    if (auto* edit = qobject_cast<QLineEdit*>(field ? field->GetHandle() : nullptr)) {
        edit->setPlaceholderText(QString::fromUtf8(hint.utf8_str().data()));
        return;
    }
#endif
    if (field) {
        field->SetHint(hint);
    }
}

// The field's text as Qt holds it (wxQt), for when GetValue() reads empty.
wxString RawFieldText(wxTextCtrl* field) {
#if defined(__WXQT__)
    if (auto* edit = qobject_cast<QLineEdit*>(field ? field->GetHandle() : nullptr)) {
        return wxString::FromUTF8(edit->text().toUtf8().constData());
    }
#endif
    return field ? field->GetValue() : wxString();
}

#if defined(__WXQT__)
// Android: digits typed after the chart tap stayed in the keyboard's
// uncommitted (composing) text: the field showed them, its value stayed
// empty, and Qt dropped them when the keyboard closed (0.2.2-0.2.4 logs:
// "LOP 0 text \"\"" on every key). This filter sees each input-method event
// before the field does and reports the text the field shows: its text with
// the commit and the composing text put in at the cursor.
class ComposingWatch : public QObject {
public:
    ComposingWatch(QLineEdit* edit, std::function<void(const QString&)> report)
        : QObject(edit), m_edit(edit), m_report(std::move(report)) {
        edit->installEventFilter(this);
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == m_edit && event->type() == QEvent::InputMethod && m_report) {
            const auto* input = static_cast<const QInputMethodEvent*>(event);
            QString text = m_edit->text();
            int at = m_edit->cursorPosition();
            if (m_edit->hasSelectedText()) {
                at = m_edit->selectionStart();
                text.remove(at, m_edit->selectedText().size());
            }
            if (input->replacementLength() > 0) {
                const int from = std::max(0, std::min(text.size(), at + input->replacementStart()));
                text.remove(from, input->replacementLength());
                at = from;
            }
            at = std::max(0, std::min(text.size(), at));
            text.insert(at, input->commitString() + input->preeditString());
            m_report(text);
        }
        return false;
    }

private:
    QLineEdit* m_edit;
    std::function<void(const QString&)> m_report;
};
#endif

// Android: open or close the soft keyboard for a field (as in NavTools).
void ShowSoftKeyboard(wxWindow* text) {
#if defined(__WXQT__)
    if (QWidget* widget = text ? text->GetHandle() : nullptr) {
        widget->activateWindow();
        widget->setFocus(Qt::OtherFocusReason);
        if (QInputMethod* input = QGuiApplication::inputMethod()) {
            input->show();
        }
    }
#else
    (void)text;
#endif
}

// Android: the keyboard may still hold typed digits as uncommitted
// (composing) text, shown in the field but not in its value; Qt drops it when
// the field loses focus (0.2.2: bearing and range typed after a chart tap
// never arrived). Commit it before the value is read or the keyboard closes.
void CommitKeyboardText() {
#if defined(__WXQT__)
    if (QInputMethod* input = QGuiApplication::inputMethod()) {
        input->commit();
    }
#endif
}

void HideSoftKeyboard(wxWindow* text) {
    CommitKeyboardText();
#if defined(__WXQT__)
    if (QWidget* widget = text ? text->GetHandle() : nullptr) {
        widget->clearFocus();
    }
    if (QInputMethod* input = QGuiApplication::inputMethod()) {
        input->hide();
    }
#else
    (void)text;
#endif
}

// A button whose label changes (Set here / Tap chart, or Danger / Tap danger /
// Centre) keeps the width of the longest label. wxQt 3.1.0 does not return the
// label in GetLabel.
void ReserveLabelWidth(wxButton* button, const wxString& shown, std::initializer_list<wxString> others) {
    if (!button) {
        return;
    }
    button->SetMinSize(wxSize(-1, button->GetMinSize().GetHeight()));
    int max_width = 0;
    for (const wxString& label : others) {
        button->SetLabel(label);
        button->InvalidateBestSize();
        max_width = std::max(max_width, button->GetBestSize().GetWidth());
    }
    button->SetLabel(shown);
    button->InvalidateBestSize();
    const int width = std::max(max_width, button->GetBestSize().GetWidth());
    button->SetMinSize(wxSize(width + width / 10, button->GetMinSize().GetHeight()));
}

void ReserveLabelWidth(wxButton* button, const wxString& shown, const wxString& other) {
    ReserveLabelWidth(button, shown, {other});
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

// On touch (wxQt), buttons, checkboxes, and tiles do not need keyboard focus.
// Giving them Qt::NoFocus prevents Qt from focusing a tapped control near the
// bottom edge and triggering wxScrolledWindow auto-scroll during a tap.
void DisableTouchFocus(wxWindow* root) {
#if defined(__WXQT__)
    if (!root) {
        return;
    }
    for (wxWindow* child : root->GetChildren()) {
        if (wxDynamicCast(child, wxTextCtrl)) {
            continue;
        }
        if (!wxDynamicCast(child, wxScrolledWindow)) {
            if (QWidget* widget = child->GetHandle()) {
                widget->setFocusPolicy(Qt::NoFocus);
            }
        }
        DisableTouchFocus(child);
    }
#else
    (void)root;
#endif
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

bool IsScrollBarWindow(wxWindow* window) {
    if (!window) {
        return false;
    }
#if defined(__WXQT__)
    if (qobject_cast<QScrollBar*>(window->GetHandle())) {
        return true;
    }
#endif
    return wxString(window->GetClassInfo()->GetClassName()) == "wxScrollBar";
}

bool PointerInScroll(wxWindow* scroll, wxWindow* target, const wxMouseEvent& mouse, int& out_y) {
    if (!scroll || !target) {
        return false;
    }
    const int mx = mouse.GetX();
    const int my = mouse.GetY();
    if (mx < -100000 || mx > 100000 || my < -100000 || my > 100000) {
        return false;
    }
#if defined(__WXQT__)
    QWidget* scroll_widget = scroll->GetHandle();
    QWidget* target_widget = target->GetHandle();
    if (scroll_widget && target_widget) {
        out_y = target_widget->mapTo(scroll_widget, QPoint(mx, my)).y();
        return true;
    }
#endif
    const wxPoint screen_pt = target->ClientToScreen(wxPoint(mx, my));
    out_y = scroll->ScreenToClient(screen_pt).y;
    return true;
}

// Android (OpenCPN 5.14, wxQt 3.1.0), from the SM-S938B opencpn.log:
// - one tap on the panel arrives as two or more clicks in under half a
//   second; a checkbox toggled on and back off. Only the first click per
//   control in a burst counts (RepeatGuard); a repeated checkbox is reverted;
// - a checkbox's label receives the tap without toggling the box: tapping
//   the label toggles the checkbox on that row;
// - vertical finger drags inside the scroll area scroll 1:1 once past
//   swipe_slop_px and suppress tap clicks/toggles/keyboard on release;
// - a tap beside the checkbox square (or one that slips before release)
//   reaches the checkbox without toggling it: if press and release land on
//   the same checkbox and no click follows, the filter toggles it (on_box_tap);
// - the panel does not redraw after a change until hidden and shown again:
//   after each accepted click, call on_changed;
// - a burst can also include a release without a prior press (1.0.17 log):
//   a click counts only if a press reached that control first.
// The first 2000 entries go to opencpn.log with each control's name, to
// compare against a screen recording.
class TouchPanelFilter : public wxEventFilter {
public:
    TouchPanelFilter(wxWindow* panel, std::function<bool(wxWindow*)> on_label_tap,
                     std::function<void(wxCheckBox*)> on_box_tap, std::function<void()> on_changed)
        : m_panel(panel),
          m_on_label_tap(std::move(on_label_tap)),
          m_on_box_tap(std::move(on_box_tap)),
          m_on_changed(std::move(on_changed)) {}

    void SetSwipeScroll(wxScrolledWindow* scroll, int swipe_slop_px, std::function<int()> scroll_max_y,
                        std::function<void(wxWindow*)> on_drag_start, std::function<void(int)> on_swipe_scroll,
                        std::function<void(int, int)> on_swipe_end) {
        m_scroll = scroll;
        m_swipe_slop_px = swipe_slop_px;
        m_scroll_max_y = std::move(scroll_max_y);
        m_on_drag_start = std::move(on_drag_start);
        m_on_swipe_scroll = std::move(on_swipe_scroll);
        m_on_swipe_end = std::move(on_swipe_end);
    }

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
            const wxMouseEvent& mouse = static_cast<const wxMouseEvent&>(event);
            if (m_swipe.active && m_scroll && mouse.LeftIsDown()) {
                int pointer_y = 0;
                if (PointerInScroll(m_scroll, target, mouse, pointer_y)) {
                    int ux = 0;
                    int uy = 0;
                    m_scroll->GetScrollPixelsPerUnit(&ux, &uy);
                    (void)ux;
                    const int max_y = m_scroll_max_y ? m_scroll_max_y() : 0;
                    const bool was_dragging = m_swipe.dragging;
                    int target_y = 0;
                    if (lop::UpdateTouchSwipe(m_swipe, pointer_y, m_swipe_slop_px, uy, max_y, target_y)) {
                        if (!was_dragging) {
                            m_pressed_box = nullptr;
                            m_down_fresh = false;
                            if (m_on_drag_start) {
                                m_on_drag_start(target);
                            }
                        }
                        int vx = 0;
                        int vy = 0;
                        m_scroll->GetViewStart(&vx, &vy);
                        (void)vx;
                        if (target_y != vy && m_on_swipe_scroll) {
                            m_on_swipe_scroll(target_y);
                        }
                        return Event_Processed;
                    }
                }
            }
            return Event_Skip;
        }
        int result = Event_Skip;
        const char* note = "";
        if (type == wxEVT_LEFT_DOWN || type == wxEVT_LEFT_DCLICK) {
            // Fast second tap: Qt sends a double-click instead of a press.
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
                    // A press bubbling from the box to ancestors does not clear it; a press elsewhere does.
                    m_pressed_box = nullptr;
                }
                int pointer_y = 0;
                if (m_scroll && IsInside(target, m_scroll) && !IsScrollBarWindow(target) &&
                    PointerInScroll(m_scroll, target, static_cast<const wxMouseEvent&>(event), pointer_y)) {
                    int vx = 0;
                    int vy = 0;
                    m_scroll->GetViewStart(&vx, &vy);
                    (void)vx;
                    lop::BeginTouchSwipe(m_swipe, pointer_y, vy);
                } else {
                    lop::EndTouchSwipe(m_swipe);
                }
            } else {
                lop::EndTouchSwipe(m_swipe);
            }
        } else if (type == wxEVT_LEFT_UP) {
            const int from_y = m_swipe.start_scroll_y;
            const int to_y = m_swipe.last_scroll_y;
            if (lop::EndTouchSwipe(m_swipe)) {
                m_pressed_box = nullptr;
                m_down_fresh = false;
                if (m_on_swipe_end) {
                    m_on_swipe_end(from_y, to_y);
                }
                return wxDynamicCast(target, wxTextCtrl) ? Event_Processed : Event_Skip;
            }
            if (inside && wxDynamicCast(target, wxStaticText) && m_on_label_tap && m_on_label_tap(target)) {
                note = " tap-label";
            }
            auto* box = wxDynamicCast(target, wxCheckBox);
            if (inside && box && box == m_pressed_box) {
                m_pressed_box = nullptr;
                // The native click, if any, arrives right after release.
                // If none arrives, the panel toggles the checkbox instead.
                // Rebuilding rows may destroy the checkbox before CallAfter runs.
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
            // Synthetic click from the panel itself (label tap or side tap) has no press.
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

    // Lets the panel log its own touch actions (checkbox toggles, scrolls, repaints).
    void Note(const wxString& text) {
        if (m_left <= 0) {
            return;
        }
        --m_left;
        wxLogMessage("lop touch: %s", text);
    }

    // The next click is generated by the panel itself and needs no prior press.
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
    wxScrolledWindow* m_scroll = nullptr;
    int m_swipe_slop_px = 12;
    std::function<int()> m_scroll_max_y;
    std::function<void(wxWindow*)> m_on_drag_start;
    std::function<void(int)> m_on_swipe_scroll;
    std::function<void(int, int)> m_on_swipe_end;
    lop::TouchSwipeState m_swipe;
    int m_left = 2000;
};
}  // namespace

// B, R, T and Fix as NavTools tiles (its ModeIconButton, brand rules of
// NavTools cycles 004-005): a frame with rounded corners that the icon fills
// to the edge, the caption under the frame, all in one control so a tap on
// the caption counts too on Android. A click sends wxEVT_BUTTON. Disabled:
// the icon is greyed and the caption is grey text.
class LopIconButton : public wxControl {
public:
    using IconSource = std::function<wxBitmap(int side)>;

    LopIconButton(wxWindow* parent, const wxString& caption, IconSource icon)
        : wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                    wxBORDER_NONE | wxWANTS_CHARS | wxFULL_REPAINT_ON_RESIZE),
          m_caption(caption),
          m_icon_source(std::move(icon)) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT, &LopIconButton::OnPaint, this);
        Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
        Bind(wxEVT_LEFT_DOWN, &LopIconButton::OnLeftDown, this);
        Bind(wxEVT_LEFT_DCLICK, &LopIconButton::OnLeftDown, this);
        Bind(wxEVT_LEFT_UP, &LopIconButton::OnLeftUp, this);
        Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent& event) {
            event.Skip();
            m_hover = true;
            Refresh();
        });
        Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent& event) {
            event.Skip();
            m_hover = false;
            Refresh();
        });
        Bind(wxEVT_KEY_DOWN, &LopIconButton::OnKeyDown, this);
        Bind(wxEVT_SET_FOCUS, [this](wxFocusEvent& event) {
            Refresh();
            event.Skip();
        });
        Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
            Refresh();
            event.Skip();
        });
        Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
            m_armed = false;
            Refresh();
        });
    }

    // Side of the icon frame in pixels: 48 DIP on desktop (as NavTools); on
    // touch the panel passes the size of OpenCPN's own toolbar icons.
    void SetFrameSide(int side) {
        m_frame_side = side;
        InvalidateBestSize();
        Refresh();
    }

    // New colour scheme: icons are drawn again.
    void Restyle() {
        m_cache.clear();
        Refresh();
    }

    bool Enable(bool enable = true) override {
        const bool changed = wxControl::Enable(enable);
        if (changed) {
            Refresh();
        }
        return changed;
    }

    bool AcceptsFocus() const override { return !TouchLayout() && IsEnabled(); }

private:
    int FrameSide() const { return m_frame_side > 0 ? m_frame_side : FromDIP(48); }

    static wxColour Shift(const wxColour& colour, int delta) {
        auto clamp = [](int value) { return std::max(0, std::min(255, value)); };
        return wxColour(clamp(colour.Red() + delta), clamp(colour.Green() + delta), clamp(colour.Blue() + delta));
    }

    // The icon at `side` pixels, corners cut on the frame's curve; greyed
    // when disabled, darker while pressed (the icon covers the whole frame,
    // so a change of fill behind it would not show).
    const wxBitmap& Icon(int side, int radius, bool enabled, bool pressed) {
        const std::string key = std::to_string(side) + "r" + std::to_string(radius) +
                                (enabled ? (pressed ? "p" : "e") : "d");
        auto found = m_cache.find(key);
        if (found == m_cache.end()) {
            wxBitmap bitmap = m_icon_source ? m_icon_source(side) : wxBitmap();
            if (bitmap.IsOk()) {
                wxImage image = bitmap.ConvertToImage();
                if (!image.HasAlpha()) {
                    image.InitAlpha();
                }
                if (!enabled) {
                    image = image.ConvertToDisabled();
                    if (!image.HasAlpha()) {
                        image.InitAlpha();
                    }
                } else if (pressed) {
                    unsigned char* rgb = image.GetData();
                    const int count = image.GetWidth() * image.GetHeight() * 3;
                    for (int i = 0; rgb && i < count; ++i) {
                        rgb[i] = static_cast<unsigned char>(rgb[i] * 3 / 4);
                    }
                }
                const int w = image.GetWidth();
                const int h = image.GetHeight();
                const int s = std::min(w, h);
                const int ox = (w - s) / 2;
                const int oy = (h - s) / 2;
                unsigned char* alpha = image.GetAlpha();
                for (int y = 0; alpha && y < h; ++y) {
                    for (int x = 0; x < w; ++x) {
                        const int cover = lop::RoundedSquareAlpha(x - ox, y - oy, s, radius);
                        unsigned char& a = alpha[y * w + x];
                        a = static_cast<unsigned char>(a * cover / 255);
                    }
                }
                bitmap = wxBitmap(image);
            }
            found = m_cache.emplace(key, bitmap.IsOk() ? bitmap : wxBitmap()).first;
        }
        return found->second;
    }

    void OnPaint(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        const wxRect rect = GetClientRect();
        const wxColour parent = GetParent() ? GetParent()->GetBackgroundColour() : wxColour(240, 240, 240);
        const wxColour back = parent.IsOk() ? parent : wxColour(240, 240, 240);
        dc.SetBackground(wxBrush(back));
        dc.Clear();

        const bool enabled = IsEnabled();
        wxColour fill = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE);
        if (m_armed && enabled) {
            fill = Shift(fill, -16);
        } else if (m_hover && enabled) {
            fill = Shift(fill, 14);
        }
        const int border = std::max(1, FromDIP(1));
        const wxColour ink = enabled ? GetForegroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);
        // Hover and press show on the frame's edge: highlight colour, twice
        // as thick.
        const bool lit = enabled && (m_hover || m_armed);
        const wxColour edge = lit ? wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT) : Shift(back, -70);
        const int edge_width = lit ? 2 * border : border;
        dc.SetFont(GetFont());
        const wxSize text = dc.GetTextExtent(m_caption.empty() ? wxString(" ") : m_caption);
        const int gap = FromDIP(4);
        const lop::IconButtonLayout layout =
            lop::LayoutIconButton(rect.width, rect.height, text.x, text.y, 0, gap, FrameSide());
        const wxRect frame(layout.icon_x, layout.icon_y, layout.icon_side, layout.icon_side);
        const double radius = FromDIP(6);
        wxRect outline = frame;
        outline.Deflate(border / 2);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(fill));
        dc.DrawRoundedRectangle(outline, radius);

        wxRect inner = frame;
        inner.Deflate(border);
        const int side = std::min(inner.width, inner.height);
        const int inner_radius = std::max(0, static_cast<int>(radius) - border);
        if (side > 4) {
            const wxBitmap& icon = Icon(side, inner_radius, enabled, m_armed && enabled);
            if (icon.IsOk()) {
                dc.DrawBitmap(icon, inner.x + (inner.width - icon.GetWidth()) / 2,
                              inner.y + (inner.height - icon.GetHeight()) / 2, true);
            }
        }
        wxRect ring = frame;
        ring.Deflate(edge_width / 2);
        dc.SetPen(wxPen(edge, edge_width));
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.DrawRoundedRectangle(ring, radius);
        dc.SetTextForeground(ink);
        dc.SetBackgroundMode(wxTRANSPARENT);
        dc.DrawText(m_caption, layout.text_x, layout.text_y);

        if (HasFocus()) {
            wxRect focus = frame;
            focus.Inflate(FromDIP(2));
            focus.Intersect(rect);
            if (focus.width > 0 && focus.height > 0) {
                wxRendererNative::Get().DrawFocusRect(this, dc, focus, 0);
            }
        }
    }

    wxSize DoGetBestSize() const override {
        wxClientDC dc(const_cast<LopIconButton*>(this));
        dc.SetFont(GetFont());
        const wxSize text = dc.GetTextExtent(m_caption.empty() ? wxString(" ") : m_caption);
        const int pad = FromDIP(4);
        const int gap = FromDIP(4);
        const int side = FrameSide();
        return wxSize(std::max(side, text.x) + 2 * pad, side + gap + text.y + pad);
    }

    void Fire() {
        wxCommandEvent event(wxEVT_BUTTON, GetId());
        event.SetEventObject(this);
        ProcessWindowEvent(event);
    }

    void OnLeftDown(wxMouseEvent&) {
        if (!IsEnabled()) {
            return;
        }
        m_armed = true;
        // On touch Qt already gives the release to this control; a capture
        // could stay stuck (NavTools lesson: no CaptureMouse on Android).
        if (!TouchLayout() && !HasCapture()) {
            CaptureMouse();
        }
        Refresh();
    }

    void OnLeftUp(wxMouseEvent& event) {
        const bool fire = m_armed && IsEnabled() && GetClientRect().Contains(event.GetPosition());
        m_armed = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
        Refresh();
        if (fire) {
            Fire();
        }
    }

    void OnKeyDown(wxKeyEvent& event) {
        const int key = event.GetKeyCode();
        if (key == WXK_SPACE || key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
#if wxCHECK_VERSION(3, 2, 0)
            if (event.IsAutoRepeat()) {
                return;
            }
#endif
            if (IsEnabled()) {
                Fire();
            }
            return;
        }
        event.Skip();
    }

    wxString m_caption;
    IconSource m_icon_source;
    std::map<std::string, wxBitmap> m_cache;
    bool m_armed = false;
    bool m_hover = false;
    int m_frame_side = 0;
};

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
            [this] { RequestTouchRepaint(); });
        wxEvtHandler::AddFilter(m_touch_filter.get());
    }

    m_scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
    const int scroll_unit = TouchLayout() ? std::max(1, lop::ScalePx(2, ui)) : lop::ScalePx(16, ui);
    m_scroll->SetScrollRate(0, scroll_unit);
    auto* root = new wxBoxSizer(wxVERTICAL);
    if (TouchLayout()) {
        if (auto* filter = static_cast<TouchPanelFilter*>(m_touch_filter.get())) {
            const int swipe_slop = std::max(lop::ScalePx(12, ui), lop::TouchPxInt(2.5, ui));
            filter->SetSwipeScroll(
                m_scroll, swipe_slop, [this] { return ScrollMaxY(); },
                [this](wxWindow* target) {
                    m_select_on_up = nullptr;
                    if (wxDynamicCast(target, wxTextCtrl)) {
                        HideSoftKeyboard(target);
                    }
                },
                [this](int target_y) {
                    m_suppress_scroll_log = true;
                    m_scroll->Scroll(-1, target_y);
                    m_suppress_scroll_log = false;
                    RequestTouchRepaint(0, false);
                },
                [this](int from_y, int to_y) {
                    TouchNote(wxString::Format("swipe scroll from=%d to=%d %s", from_y, to_y,
                                               TouchScrollStateText()));
                    RequestTouchRepaint(0, false);
                });
        }
        // Android scrolls by finger swipe inside m_scroll, by the scroll bar,
        // and by the ▲ ▼ page buttons, and recomposes after each scroll.
        auto step_scroll = [this](const char* kind, int direction, bool page, wxScrollWinEvent& event) {
            if (event.GetOrientation() != wxVERTICAL) {
                event.Skip();
                return;
            }
            int ux = 0;
            int uy = 0;
            m_scroll->GetScrollPixelsPerUnit(&ux, &uy);
            (void)ux;
            const int viewport_h = ScrollViewportHeight();
            const int step =
                page ? lop::TouchScrollPageStep(viewport_h, uy) : lop::TouchScrollLineStep(viewport_h, uy);
            const int max_y = ScrollMaxY();
            int vx = 0;
            int vy = 0;
            m_scroll->GetViewStart(&vx, &vy);
            (void)vx;
            const int target = lop::StepScrollTarget(vy, direction, step, max_y);
            m_scroll->Scroll(-1, target);
            TouchNote(wxString::Format("scroll %s pos=%d from=%d step=%d to=%d %s", kind, event.GetPosition(), vy,
                                       step, target, TouchScrollStateText()));
            RequestTouchRepaint();
        };
        auto pass_scroll = [this](const char* kind, wxScrollWinEvent& event) {
            event.Skip();
            if (m_suppress_scroll_log) {
                RequestTouchRepaint(0, false);
                return;
            }
            if (event.GetOrientation() == wxVERTICAL) {
                TouchNote(wxString::Format("scroll %s pos=%d %s", kind, event.GetPosition(),
                                           TouchScrollStateText()));
            }
            RequestTouchRepaint();
        };
        m_scroll->Bind(wxEVT_SCROLLWIN_TOP,
                       [pass_scroll](wxScrollWinEvent& event) { pass_scroll("top", event); });
        m_scroll->Bind(wxEVT_SCROLLWIN_BOTTOM,
                       [pass_scroll](wxScrollWinEvent& event) { pass_scroll("bottom", event); });
        m_scroll->Bind(wxEVT_SCROLLWIN_LINEUP,
                       [step_scroll](wxScrollWinEvent& event) { step_scroll("lineup", -1, false, event); });
        m_scroll->Bind(wxEVT_SCROLLWIN_LINEDOWN,
                       [step_scroll](wxScrollWinEvent& event) { step_scroll("linedown", 1, false, event); });
        m_scroll->Bind(wxEVT_SCROLLWIN_PAGEUP,
                       [step_scroll](wxScrollWinEvent& event) { step_scroll("pageup", -1, true, event); });
        m_scroll->Bind(wxEVT_SCROLLWIN_PAGEDOWN,
                       [step_scroll](wxScrollWinEvent& event) { step_scroll("pagedown", 1, true, event); });
        m_scroll->Bind(wxEVT_SCROLLWIN_THUMBTRACK,
                       [pass_scroll](wxScrollWinEvent& event) { pass_scroll("track", event); });
        m_scroll->Bind(wxEVT_SCROLLWIN_THUMBRELEASE,
                       [pass_scroll](wxScrollWinEvent& event) { pass_scroll("release", event); });
        // Qt may size the scroll area and its bar only after it is shown.
        m_scroll->Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
            event.Skip();
            CallAfter([this] { NarrowToScrollRoom(); });
        });
        // Block wxScrolledWindow auto-scroll for non-text controls on touch;
        // text fields still skip so tapping an input can scroll it into view.
        m_scroll->Bind(wxEVT_CHILD_FOCUS, [](wxChildFocusEvent& event) {
            if (wxDynamicCast(event.GetWindow(), wxTextCtrl)) {
                event.Skip();
            }
        });
        auto* bar_panel = new wxPanel(this);
        auto* bar = new wxBoxSizer(wxHORIZONTAL);
        auto* up = new wxButton(bar_panel, wxID_ANY, wxString::FromUTF8("\xE2\x96\xB2"));
        auto* down = new wxButton(bar_panel, wxID_ANY, wxString::FromUTF8("\xE2\x96\xBC"));
        const lop::TouchSizes sizes = lop::TouchSizesFor(ui);
        up->SetMinSize(wxSize(2 * sizes.button, sizes.button));
        down->SetMinSize(wxSize(2 * sizes.button, sizes.button));
        up->SetName("up");
        down->SetName("down");
        bar->Add(up, 0, wxRIGHT, FromDIP(8));
        bar->Add(down, 0);
        bar_panel->SetSizer(bar);
        DisableTouchFocus(bar_panel);
        up->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ScrollPage(-1); });
        down->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ScrollPage(1); });
        root->Add(bar_panel, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(4));
    }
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
    ReserveLabelWidth(m_set_here, _("Set here"), _("Tap chart"));
    EqualizeWidths({m_from_gps, m_set_here});
    start_row->Add(m_from_gps, 1, wxRIGHT, gap);
    start_row->Add(m_set_here, 1);
    body->Add(start_row, 0, wxALL | wxEXPAND, gap);
    AddLopButtons(p, body, gap, ui);

    auto* position = new wxFlexGridSizer(2, gap, gap);
    position->AddGrowableCol(1);
    m_lat = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_lon = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_lat->SetName("Lat");
    m_lon->SetName("Lon");
    SetFieldHint(m_lat, "23 05.2 S");
    SetFieldHint(m_lon, "043 10.1 W");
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
    auto add_number = [&](NumberField& number, const wxString& label, const char* name, double value, int decimals,
                          bool (*valid)(double), void (LopHost::*apply)(double)) {
        number.field = new wxTextCtrl(p, wxID_ANY, Number(value, decimals), wxDefaultPosition, wxDefaultSize,
                                      wxTE_PROCESS_ENTER);
        number.field->SetName(name);
        number.valid = valid;
        number.apply = apply;
        number.applied = value;
        PrepareNumericKeyboard(number.field);
        motion->Add(new wxStaticText(p, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
        motion->Add(number.field, 1, wxEXPAND);
    };
    add_number(m_hdg, _("HDG (°)"), "HDG", values.hdg, 1, lop::ValidHeading, &LopHost::OnTypedHeading);
    add_number(m_stw, _("STW (kn)"), "STW", values.stw, 1, lop::ValidStw, &LopHost::OnStw);
    add_number(m_set, _("Set (°)"), "Set", values.set, 0, lop::ValidHeading, &LopHost::OnSet);
    add_number(m_drift, _("Drift (kn)"), "Drift", values.drift, 1, lop::ValidDrift, &LopHost::OnDrift);
    EqualizeWidths({m_lat, m_lon, m_hdg.field, m_stw.field, m_set.field, m_drift.field});
    body->Add(motion, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);

    m_position = new wxStaticText(p, wxID_ANY, "");
    m_source = new wxStaticText(p, wxID_ANY, "");
    m_heading = new wxStaticText(p, wxID_ANY, "");
    body->Add(m_position, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);
    body->Add(m_source, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);
    body->Add(m_heading, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, gap);

    if (TouchLayout()) {
        EnlargeForTouch(m_scroll, lop::TouchSizesFor(ui));
        DisableTouchFocus(m_scroll);
    }
    if (TouchLayout()) {
        // wxQt lays the content out across the scroll bar too (its client
        // width counts the bar: 1078 against a 934 px viewport, 0.2.4 log),
        // so the bar's width is kept free on the right (NarrowToScrollRoom).
        auto* outer = new wxBoxSizer(wxHORIZONTAL);
        outer->Add(body, 1, wxEXPAND);
        m_bar_pad = outer->Add(0, 0, 0);
        m_scroll->SetSizer(outer);
    } else {
        m_scroll->SetSizer(body);
    }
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
    for (NumberField* number : {&m_hdg, &m_stw, &m_set, &m_drift}) {
        AddNumberBindings(*number);
    }
    PrepareField(m_lat);
    PrepareField(m_lon);
    m_override->SetName("Override GPS");
    m_sensor->SetName("Heading from sensor");
    m_from_gps->SetName("Start from GPS");
    m_set_here->SetName("Set here");
    m_set_typed->SetName("Start at this position");
    Bind(wxEVT_CLOSE_WINDOW, &LopPanel::OnClose, this);
    if (TouchLayout()) {
        m_repaint_timer.SetOwner(this);
        Bind(wxEVT_TIMER, [this](wxTimerEvent& event) {
            if (&event.GetTimer() == &m_repaint_timer) {
                RequestTouchRepaint(0, false);
            } else {
                event.Skip();
            }
        });
#if defined(__WXQT__)
        // Keyboard opening or closing: apply what was typed, then redraw.
        QInputMethod* input = QGuiApplication::inputMethod();
        QWidget* context = GetHandle();
        if (input && context) {
            const QMetaObject::Connection connection =
                QObject::connect(input, &QInputMethod::visibleChanged, context, [this] {
                    const QInputMethod* method = QGuiApplication::inputMethod();
                    const bool visible = method && method->isVisible();
                    if (auto* filter = static_cast<TouchPanelFilter*>(m_touch_filter.get())) {
                        filter->Note(visible ? "keyboard shown" : "keyboard hidden");
                    }
                    if (!visible) {
                        CommitKeyboardText();
                        ApplyAllNumbers();
                        ApplyLopFields();
                    }
                    RequestTouchRepaint(300);
                });
            m_disconnect_keyboard = [connection] { QObject::disconnect(connection); };
        }
#endif
        if (wxWindow* canvas = GetParent()) {
            m_parent_observed = canvas;
            m_last_parent_size = canvas->GetSize();
            canvas->Bind(wxEVT_SIZE, &LopPanel::OnParentSize, this);
        }
    }

    Layout();
    Fit();
    KeepInsideWorkArea();
}

LopPanel::~LopPanel() {
    // The plugin deletes the panel at once on unload. Nothing may call back
    // into the plugin from here on, and the fields go first, while this
    // panel's members (which their handlers use) still exist.
    m_host = nullptr;
    m_repaint_timer.Stop();
    if (m_parent_observed) {
        m_parent_observed->Unbind(wxEVT_SIZE, &LopPanel::OnParentSize, this);
        m_parent_observed.Release();
    }
    if (m_disconnect_keyboard) {
        m_disconnect_keyboard();
    }
    if (m_touch_filter) {
        wxEvtHandler::RemoveFilter(m_touch_filter.get());
    }
    DestroyChildren();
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

// Typed values are checked on every key (an invalid one is flagged) but
// applied only on Enter (✓ on the Android keyboard), when the field loses
// focus or when the keyboard closes: half-typed values ("2" on the way to
// "270") must not move own ship. The last valid value stays in force.
void LopPanel::AddNumberBindings(NumberField& number) {
    NumberField* n = &number;
    number.field->Bind(wxEVT_TEXT, [this, n](wxCommandEvent&) {
        double value = 0;
        Flag(n->field, !ParseNumber(*n, value));
        // Android shows a typed digit only after a redraw.
        RequestTouchRepaint();
    });
    number.field->Bind(wxEVT_TEXT_ENTER, [this, n](wxCommandEvent&) {
        ApplyNumber(*n);
        if (TouchLayout()) {
            CallAfter([this, n] {
                HideSoftKeyboard(n->field);
                RequestTouchRepaint();
            });
        }
    });
    number.field->Bind(wxEVT_KILL_FOCUS, [this, n](wxFocusEvent& event) {
        ApplyNumber(*n);
        event.Skip();
    });
    PrepareField(number.field);
}

bool LopPanel::ParseNumber(const NumberField& number, double& value) {
    return lop::ParseDecimal(Utf8Of(number.field->GetValue()), value) && number.valid(value);
}

void LopPanel::ApplyNumber(NumberField& number) {
    if (!m_host) {
        return;
    }
    double value = 0;
    const bool ok = ParseNumber(number, value);
    Flag(number.field, !ok);
    if (ok && value != number.applied && m_host) {
        number.applied = value;
        (m_host->*number.apply)(value);
    }
}

void LopPanel::UseCurrent() {
    if (!m_current_offered || m_use_pending) {
        return;
    }
    TouchNote("use tapped");
    // The work runs after the button's own click event: it relays the panel
    // out and hides this button (0.3.2; 0.3.1 crashed on Android on Use).
    m_use_pending = true;
    const double set = m_current_set;
    const double drift = m_current_drift;
    CallAfter([this, set, drift] {
        m_use_pending = false;
        if (!m_current_offered || !m_host) {
            TouchNote("use dropped: no longer offered");
            return;
        }
        TouchNote(wxString::Format("use current set %s drift %s", Number(set, 0), Number(drift, 1)));
        m_set.field->ChangeValue(Number(set, 0));
        m_drift.field->ChangeValue(Number(drift, 1));
        ApplyNumber(m_set);
        ApplyNumber(m_drift);
        if (m_host) {
            m_host->OnCurrentUsed();
        }
        TouchNote("use done");
        RequestTouchRepaint();
    });
}

void LopPanel::ToggleDanger() {
    if (!m_danger_visible || m_danger_pending) {
        return;
    }
    TouchNote("danger tapped");
    m_danger_pending = true;
    wxWeakRef<LopPanel> self(this);
    CallAfter([self] {
        if (!self) {
            return;
        }
        self->m_danger_pending = false;
        if (!self->m_danger_visible || !self->m_host) {
            self->TouchNote("danger dropped");
            return;
        }
        self->m_host->OnDangerToggle();
        self->TouchNote("danger done");
        self->RequestTouchRepaint();
    });
}

void LopPanel::ApplyAllNumbers() {
    for (NumberField* number : {&m_hdg, &m_stw, &m_set, &m_drift}) {
        ApplyNumber(*number);
    }
}

// The first tap or click on a field selects its text, so what is typed
// replaces it (on the phone "10" became "0.010").
void LopPanel::PrepareField(wxTextCtrl* field) {
    field->Bind(wxEVT_SET_FOCUS, [this, field](wxFocusEvent& event) {
        m_select_on_up = field;
        event.Skip();
    });
    field->Bind(wxEVT_LEFT_UP, [this, field](wxMouseEvent& event) {
        event.Skip();
        if (m_select_on_up != field) {
            return;
        }
        m_select_on_up = nullptr;
        wxWeakRef<wxTextCtrl> target(field);
        CallAfter([this, target] {
            if (!target) {
                return;
            }
            target->SelectAll();
            if (TouchLayout()) {
                ShowSoftKeyboard(target.get());
            }
        });
    });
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

namespace {

const char kStopwatch[] = "\xE2\x8F\xB1";  // ⏱

bool ParseLopValue(int type, const wxString& text, double& value) {
    if (!lop::ParseDecimal(Utf8Of(text), value)) {
        return false;
    }
    return type == 0 ? lop::ValidBearing(value) : lop::ValidRange(value);
}

// "⏱ 14:32" or what was typed over it, as epoch seconds today (local). A
// time more than a minute ahead of the PC clock is refused.
bool ParseLopTime(const wxString& text, double& time_s) {
    std::string raw = Utf8Of(text);
    for (size_t at = raw.find(kStopwatch); at != std::string::npos; at = raw.find(kStopwatch)) {
        raw.erase(at, sizeof(kStopwatch) - 1);
    }
    int minutes = 0;
    if (!lop::ParseClock(raw, minutes)) {
        return false;
    }
    const wxDateTime now = wxDateTime::Now();
    wxDateTime at = now;
    at.ResetTime();
    at.SetHour(static_cast<wxDateTime::wxDateTime_t>(minutes / 60));
    at.SetMinute(static_cast<wxDateTime::wxDateTime_t>(minutes % 60));
    if (at.GetTicks() > now.GetTicks() + 60) {
        return false;
    }
    time_s = static_cast<double>(at.GetTicks());
    return true;
}

}  // namespace

// B R T and Ship, one size, icon and a short label; the full name is in the
// tooltip (owner: icons and short texts). Below them the LOP rows and one
// line saying what to tap next or where the fix is.
void LopPanel::AddLopButtons(wxWindow* parent, wxSizer* body, int gap, double ui) {
    const wxString labels[4] = {_("B"), _("R"), _("T"), _("Fix")};
    const wxString tips[4] = {_("Bearing: tap the object on the chart, then type the bearing"),
                              _("Range: tap the object (or keep the last one), then type the range in NM"),
                              _("Transit: tap the two marks in line on the chart"),
                              _("Fix: record it as a chart mark")};
    const char* names[4] = {"LOP B", "LOP R", "LOP T", "Fix"};
    // Desktop: NavTools' 48 DIP frame. Touch: OpenCPN's toolbar icon size
    // (owner: smaller than NavTools, like the icons on the left bar), the
    // tile at least the 7 mm touch minimum.
    const int touch_side = TouchLayout() && m_host ? m_host->ToolIconPx() : 0;
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    for (int i = 0; i < 4; ++i) {
        LopHost* host = m_host;
        auto* button = new LopIconButton(parent, labels[i], [host, i](int side) {
            return host ? host->LopIcon(i, side) : wxBitmap();
        });
        if (touch_side > 0) {
            button->SetFrameSide(touch_side);
        }
        button->SetToolTip(tips[i]);
        button->SetName(names[i]);
        m_lop_buttons[i] = button;
        row->Add(button, 1, i < 3 ? wxRIGHT : 0, gap);
    }
    // One size for the four, the largest (NavTools EqualizeModeButtons).
    wxSize tile(0, 0);
    for (LopIconButton* button : m_lop_buttons) {
        tile.IncTo(button->GetBestSize());
    }
    if (TouchLayout()) {
        tile.IncTo(wxSize(0, lop::TouchSizesFor(ui).check));
    }
    for (LopIconButton* button : m_lop_buttons) {
        button->SetMinSize(tile);
    }
    m_lop_buttons[3]->Enable(false);
    body->Add(row, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);
    m_lop_grid = new wxFlexGridSizer(4, gap / 2, gap);
    m_lop_grid->AddGrowableCol(1);
    body->Add(m_lop_grid, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);
    m_lop_line = new wxStaticText(parent, wxID_ANY, "");
    body->Add(m_lop_line, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);
    auto* note_row = new wxBoxSizer(wxHORIZONTAL);
    m_lop_note = new wxStaticText(parent, wxID_ANY, "");
    m_lop_note->SetName("LOP note");
    m_danger = new wxButton(parent, wxID_ANY, _("Danger"));
    m_danger->SetName("Danger");
    m_danger->SetToolTip(_("Danger: tap a danger on the chart to snap the fix to the nearest triangle vertex"));
    ReserveLabelWidth(m_danger, _("Danger"), {_("Tap danger"), _("Centre")});
    note_row->Add(m_lop_note, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    note_row->Add(m_danger, 0, wxALIGN_CENTER_VERTICAL);
    m_lop_note->Hide();
    m_danger->Hide();
    body->Add(note_row, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);
    m_danger->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ToggleDanger(); });
    // Current from the fix, and Use (0.3.0, owner authorized 2026-12-09).
    auto* current_row = new wxBoxSizer(wxHORIZONTAL);
    m_current = new wxStaticText(parent, wxID_ANY, "");
    m_current->SetName("Current");
    m_use_current = new wxButton(parent, wxID_ANY, _("Use"));
    m_use_current->SetName("Use current");
    m_use_current->SetToolTip(_("Use: put this set and drift in Set and Drift; DR uses them from now on"));
    current_row->Add(m_current, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    current_row->Add(m_use_current, 0, wxALIGN_CENTER_VERTICAL);
    m_current->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));  // not offered yet
    m_current->Hide();
    m_use_current->Hide();
    body->Add(current_row, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);
    m_use_current->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { UseCurrent(); });
    m_gps_check = new wxStaticText(parent, wxID_ANY, "");
    m_gps_check->SetName("GPS check");
    m_gps_check->Hide();
    body->Add(m_gps_check, 0, wxLEFT | wxRIGHT | wxEXPAND, gap);
    for (int i = 0; i < 3; ++i) {
        m_lop_buttons[i]->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) {
            ApplyLopFields();  // the next icon saves the current LOP
            if (m_host) {
                m_host->OnLopAdd(i);
            }
        });
    }
    m_lop_buttons[3]->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        ApplyLopFields();
        if (m_host) {
            m_host->OnFix();
        }
    });
}

void LopPanel::RebuildLopRows() {
    m_rebuild_pending = false;
    m_rebuilding = true;  // a field losing focus as it goes must not apply
    m_select_on_up = nullptr;
    m_lop_grid->Clear(true);
    m_lop_rows.clear();
    wxWindow* p = m_scroll;
    const double ui = TouchLayout() && m_host ? m_host->UiScale() : 1.0;
    const wxString types[3] = {_("B"), _("R"), _("T")};
    for (size_t i = 0; i < m_lop_state.lops.size(); ++i) {
        const LopRowState& state = m_lop_state.lops[i];
        LopRow row;
        row.type = state.type;
        auto* type = new wxStaticText(p, wxID_ANY, types[std::max(0, std::min(2, state.type))]);
        wxFont bold = type->GetFont();
        bold.MakeBold();
        type->SetFont(bold);
        m_lop_grid->Add(type, 0, wxALIGN_CENTER_VERTICAL);
        if (state.type == 2) {
            m_lop_grid->Add(new wxStaticText(p, wxID_ANY, _("marks")), 0, wxALIGN_CENTER_VERTICAL);
        } else {
            row.value = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
            row.value->SetName(state.type == 0 ? "LOP bearing" : "LOP range");
            SetFieldHint(row.value, state.type == 0 ? _("bearing °") : _("range NM"));
            PrepareNumericKeyboard(row.value);
#if defined(__WXQT__)
            if (auto* edit = qobject_cast<QLineEdit*>(row.value->GetHandle())) {
                new ComposingWatch(edit, [this, i](const QString& shown) {
                    if (m_rebuilding || i >= m_lop_rows.size()) {
                        return;
                    }
                    m_lop_rows[i].composing = wxString::FromUTF8(shown.toUtf8().constData());
                    TouchNote(wxString::Format("LOP %d composing \"%s\"", static_cast<int>(i),
                                               m_lop_rows[i].composing));
                });
            }
#endif
            m_lop_grid->Add(row.value, 1, wxEXPAND);
        }
        row.time = new wxTextCtrl(p, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
        row.time->SetName("LOP time");
        row.time->SetToolTip(_("Time of this LOP (PC clock); tap to type hh:mm"));
        m_lop_grid->Add(row.time, 0, wxEXPAND);
        // × (U+00D7): every font has it; Android drew ✕ as an empty box.
        auto* remove = new wxButton(p, wxID_ANY, wxString::FromUTF8("\xC3\x97"), wxDefaultPosition,
                                    wxDefaultSize, wxBU_EXACTFIT);
        remove->SetName("LOP remove");
        remove->SetToolTip(_("Remove this LOP"));
        m_lop_grid->Add(remove, 0, wxALIGN_CENTER_VERTICAL);
        row.remove = remove;
        m_lop_rows.push_back(row);

        for (wxTextCtrl* field : {row.value, row.time}) {
            if (!field) {
                continue;
            }
            const bool is_time = field == row.time;
            field->Bind(wxEVT_TEXT, [this, i, field, is_time](wxCommandEvent&) {
                if (m_rebuilding || i >= m_lop_rows.size()) {
                    return;
                }
                if (!is_time) {
                    m_lop_rows[i].typed = field->GetValue();
                    // Committed text is the truth; while digits are still
                    // composing the value reads empty and this stays.
                    if (!m_lop_rows[i].typed.empty()) {
                        m_lop_rows[i].composing.clear();
                    }
                    TouchNote(wxString::Format("LOP %d text \"%s\" qt \"%s\"", static_cast<int>(i), m_lop_rows[i].typed,
                                               RawFieldText(field)));
                }
                double value = 0;
                const bool ok = is_time ? ParseLopTime(field->GetValue(), value)
                                        : ParseLopValue(m_lop_rows[i].type, field->GetValue(), value);
                Flag(field, !ok && !field->GetValue().empty());
                RequestTouchRepaint();
            });
            field->Bind(wxEVT_TEXT_ENTER, [this, i, is_time](wxCommandEvent&) {
                if (is_time) {
                    ApplyLopTime(i);
                } else {
                    ApplyLopValue(i);
                }
                if (TouchLayout()) {
                    // The row may be gone by then: look the field up again.
                    CallAfter([this, i, is_time] {
                        if (m_rebuilding || m_rebuild_pending || i >= m_lop_rows.size()) {
                            return;
                        }
                        HideSoftKeyboard(is_time ? m_lop_rows[i].time : m_lop_rows[i].value);
                        RequestTouchRepaint();
                    });
                }
            });
            field->Bind(wxEVT_KILL_FOCUS, [this, i, is_time](wxFocusEvent& event) {
                event.Skip();
                if (is_time) {
                    ApplyLopTime(i);
                } else {
                    ApplyLopValue(i);
                }
            });
            PrepareField(field);
        }
        remove->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) {
            if (m_host && !m_rebuilding && !m_rebuild_pending) {
                m_host->OnLopRemove(static_cast<int>(i));
            }
        });
    }
    if (TouchLayout()) {
        const lop::TouchSizes sizes = lop::TouchSizesFor(ui);
        EnlargeForTouch(m_scroll, sizes);
        DisableTouchFocus(m_scroll);
        FitTouchWidths();  // EnlargeForTouch widened the rows again
        // Narrower than other fields so a row fits 360 dp: "235.5" and
        // "⏱ 14:32"; × square.
        for (LopRow& row : m_lop_rows) {
            if (row.value) {
                row.value->SetMinSize(wxSize(lop::TouchPxInt(13.0, ui), sizes.button));
            }
            row.time->SetMinSize(wxSize(lop::TouchPxInt(16.0, ui), sizes.button));
            row.remove->SetMinSize(wxSize(sizes.button, sizes.button));
        }
    } else {
        for (LopRow& row : m_lop_rows) {
            if (row.value) {
                row.value->SetMinSize(wxSize(FromDIP(64), -1));
            }
            row.time->SetMinSize(wxSize(FromDIP(64), -1));
        }
    }
    m_rebuilding = false;
    FillLopRows();
    LayoutScrollPreservingOffset();
    if (TouchLayout()) {
        NarrowToScrollRoom();
        CallAfter([this] { NarrowToScrollRoom(); });
    } else {
        KeepInsideWorkArea();
    }
    RequestTouchRepaint(150);
}

// The state's values go into fields that are not being typed in.
bool LopPanel::FillLopRows() {
    bool changed = false;
    const wxWindow* focus = wxWindow::FindFocus();
    for (size_t i = 0; i < m_lop_rows.size() && i < m_lop_state.lops.size(); ++i) {
        LopRow& row = m_lop_rows[i];
        const LopRowState& state = m_lop_state.lops[i];
        if (row.value && row.value != focus && row.shown_value != state.value) {
            row.shown_value = state.value;
            row.typed = state.value;
            row.composing.clear();
            row.value->ChangeValue(state.value);
            TouchNote(wxString::Format("LOP %d refilled \"%s\"", static_cast<int>(i), state.value));
            Flag(row.value, false);
            changed = true;
        }
        const wxString time = wxString::FromUTF8(kStopwatch) + " " + state.time;
        if (row.time != focus && row.shown_time != time) {
            row.shown_time = time;
            row.time->ChangeValue(time);
            Flag(row.time, false);
            changed = true;
        }
    }
    return changed;
}

void LopPanel::ApplyLopValue(size_t index) {
    // Rows waiting for a rebuild may no longer match the LOPs.
    if (!m_host || m_rebuilding || m_rebuild_pending || index >= m_lop_rows.size() || !m_lop_rows[index].value) {
        return;
    }
    CommitKeyboardText();
    LopRow& row = m_lop_rows[index];
    wxString text = row.value->GetValue();
    const wxString raw = RawFieldText(row.value);
    if (text.empty() && !raw.empty()) {
        text = raw;  // GetValue() hid it (wx's emulated hint, see SetFieldHint)
    }
    if (text.empty() && !row.typed.empty()) {
        text = row.typed;  // the field lost what it showed (see CommitKeyboardText)
    }
    if (text.empty() && !row.composing.empty()) {
        text = row.composing;  // still uncommitted on the keyboard (ComposingWatch)
    }
    double value = 0;
    const bool ok = ParseLopValue(row.type, text, value);
    Flag(row.value, !ok && !text.empty());
    double shown = 0;
    const bool send = ok && !(ParseLopValue(row.type, row.shown_value, shown) && shown == value);
    TouchNote(wxString::Format("LOP %d apply \"%s\" field \"%s\" qt \"%s\"%s%s", static_cast<int>(index), text,
                               row.value->GetValue(), raw, ok ? "" : " invalid", send ? " sent" : ""));
    if (send) {
        row.composing.clear();
        m_host->OnLopValue(static_cast<int>(index), value);
    }
}

void LopPanel::TouchNote(const wxString& text) {
    if (auto* filter = static_cast<TouchPanelFilter*>(m_touch_filter.get())) {
        filter->Note(text);
    }
}

void LopPanel::ApplyLopTime(size_t index) {
    if (!m_host || m_rebuilding || m_rebuild_pending || index >= m_lop_rows.size()) {
        return;
    }
    LopRow& row = m_lop_rows[index];
    const wxString text = row.time->GetValue();
    if (text == row.shown_time) {
        return;
    }
    double time_s = 0;
    const bool ok = ParseLopTime(text, time_s);
    Flag(row.time, !ok);  // a bad time is flagged; the PC time stays
    if (ok) {
        m_host->OnLopTime(static_cast<int>(index), time_s);
    }
}

void LopPanel::ApplyLopFields() {
    for (size_t i = 0; i < m_lop_rows.size(); ++i) {
        ApplyLopValue(i);
        ApplyLopTime(i);
    }
}

void LopPanel::ShowState(const LopPanelState& state) {
    bool relayout = false;
    bool changed = false;
    bool text_repaint = false;
    auto refresh_label = [](wxStaticText* label) {
        label->Refresh();
        label->Update();
#if defined(__WXQT__)
        if (QWidget* widget = label->GetHandle()) {
            widget->update();
            widget->repaint();
        }
#endif
    };
    auto text = [this, &relayout, &text_repaint, &refresh_label](wxStaticText* label, const wxString& value) {
        const bool want_shown = !value.empty();
        const bool shown_changed = label->IsShown() != want_shown;
        const bool text_changed = m_raw_text[label] != value;
        if (text_changed) {
            m_raw_text[label] = value;
            label->SetLabel(value);
            const int wrap_w = WrapWidthFor(label);
            if (TouchLayout() && wrap_w > 0) {
                label->Wrap(wrap_w);
            }
            label->InvalidateBestSize();
        }
        if (shown_changed) {
            label->Show(want_shown);
            relayout = true;
        }
        if (!text_changed && !shown_changed) {
            return;
        }
        const wxSize best = want_shown ? label->GetBestSize() : wxSize(0, 0);
        const auto it = m_wrapped_size.find(label);
        const bool had_size = it != m_wrapped_size.end();
        const wxSize prev_size = had_size ? it->second : wxSize(-1, -1);
        const bool height_changed = !had_size || prev_size.GetHeight() != best.GetHeight();
        const bool width_overflow =
            want_shown && best.GetWidth() > label->GetSize().GetWidth() &&
            (!TouchLayout() || !had_size || best.GetWidth() > prev_size.GetWidth());
        if (shown_changed || height_changed || width_overflow) {
            m_wrapped_size[label] = best;
            relayout = true;
        } else if (want_shown) {
            refresh_label(label);
            if (TouchLayout() && IsVisibleInScroll(label)) {
                text_repaint = true;
            }
        }
    };
    if (m_override->GetValue() != state.override_on) {
        m_override->SetValue(state.override_on);
        changed = true;
    }
    const bool override_enabled = state.override_on || state.override_allowed;
    if (m_override->IsEnabled() != override_enabled) {
        m_override->Enable(override_enabled);
        changed = true;
    }
    if (m_from_gps->IsEnabled() != state.start_from_gps_allowed) {
        m_from_gps->Enable(state.start_from_gps_allowed);
        changed = true;
    }
    if (m_set_here_armed != state.set_here_armed) {
        m_set_here_armed = state.set_here_armed;
        m_set_here->SetLabel(m_set_here_armed ? _("Tap chart") : _("Set here"));
        changed = true;
    }
    // A new start point (GPS, chart tap or typed) shows in Lat/Lon.
    if (state.start_known && state.start_serial != m_start_serial) {
        m_start_serial = state.start_serial;
        m_lat->ChangeValue(wxString::FromUTF8(lop::FormatLatitude(state.start_lat).c_str()));
        m_lon->ChangeValue(wxString::FromUTF8(lop::FormatLongitude(state.start_lon).c_str()));
        Flag(m_lat, false);
        Flag(m_lon, false);
        changed = true;
    }
    if (state.lop_serial != m_lop_serial) {
        m_lop_serial = state.lop_serial;
        const wxString shown_tip = m_lop_state.fix_tip;
        m_lop_state = state;
        m_lop_state.fix_tip = shown_tip;  // compared below
        // Rows go and come after this event: a row's own button or field may
        // be the one that sent it.
        if (!m_rebuild_pending) {
            m_rebuild_pending = true;
            CallAfter([this] { RebuildLopRows(); });
        }
    } else {
        m_lop_state.lops = state.lops;
        // Android shows a refilled field only after a forced redraw.
        if (!m_rebuild_pending && FillLopRows()) {
            changed = true;
        }
    }
    if (m_lop_buttons[3]->IsEnabled() != state.fix_allowed) {
        m_lop_buttons[3]->Enable(state.fix_allowed);
        changed = true;
    }
    if (m_lop_state.fix_tip != state.fix_tip) {
        m_lop_state.fix_tip = state.fix_tip;
        m_lop_buttons[3]->SetToolTip(state.fix_tip);
    }
    if (state.focus_serial != m_focus_serial) {
        m_focus_serial = state.focus_serial;
        m_lop_state.focus_row = state.focus_row;
        m_lop_state.focus_serial = state.focus_serial;
        CallAfter([this] {
            const int row = m_lop_state.focus_row;
            if (row < 0 || static_cast<size_t>(row) >= m_lop_rows.size() || !m_lop_rows[row].value) {
                return;
            }
            wxTextCtrl* field = m_lop_rows[row].value;
            field->SetFocus();
            field->SelectAll();
            if (TouchLayout()) {
                ShowSoftKeyboard(field);
            }
            RequestTouchRepaint(150);
        });
    }
    text(m_lop_line, state.lop_line);
    bool danger_toggled = false;
    if (m_danger_visible != state.danger_visible) {
        m_danger_visible = state.danger_visible;
        m_danger->Show(m_danger_visible);
        m_raw_text.erase(m_lop_note);  // re-wrap beside or without the button
        relayout = true;
        danger_toggled = true;
    }
    if (m_danger_armed != state.danger_armed || m_danger_snapped != state.danger_snapped || danger_toggled) {
        m_danger_armed = state.danger_armed;
        m_danger_snapped = state.danger_snapped;
        m_danger->SetLabel(m_danger_armed ? _("Tap danger") : (m_danger_snapped ? _("Centre") : _("Danger")));
        changed = true;
    }
    text(m_lop_note, state.lop_note);
    text(m_current, state.current_line);
    text(m_gps_check, state.gps_check_line);
    m_current_set = state.current_set;
    m_current_drift = state.current_drift;
    if (m_current_offered != state.current_offered) {
        m_current_offered = state.current_offered;
        // Not offered: the values (or the reason) in grey, no Use.
        m_current->SetForegroundColour(m_current_offered ? wxNullColour
                                                         : wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        m_current->Refresh();
        changed = true;
    }
    if (m_use_current->IsShown() != m_current_offered) {
        m_use_current->Show(m_current_offered);
        relayout = true;
    }
    text(m_hint, state.hint);
    text(m_position, state.position_line);
    text(m_source, state.source_line);
    text(m_heading, state.heading_line);
    if (relayout) {
        if (TouchLayout()) {
            LayoutScrollPreservingOffset();
        } else {
            KeepInsideWorkArea();
        }
    }
    if (changed || relayout) {
        // Android does not redraw the panel after a change until it is
        // hidden and shown again (NavTools cycle 002).
        RequestTouchRepaint(150);
    } else if (text_repaint) {
        // Unchanged-height DR status updates still need window recomposition on
        // wxQt when visible, without relayouting or spamming opencpn.log.
        RequestTouchRepaint(150, false);
    }
}

int LopPanel::WrapWidthFor(wxStaticText* label) const {
    if (m_wrap <= 0) {
        return 0;
    }
    if (label == m_lop_note && m_danger && m_danger->IsShown()) {
        const int gap = FromDIP(6);
        const int btn_w = std::max(m_danger->GetMinSize().GetWidth(), m_danger->GetBestSize().GetWidth());
        return std::max(FromDIP(60), m_wrap - btn_w - gap);
    }
    return m_wrap;
}

// Touch: status lines wrap to the panel width instead of being cut off.
void LopPanel::WrapStatus() {
    for (auto& entry : m_raw_text) {
        entry.first->SetLabel(entry.second);
        const int wrap_w = WrapWidthFor(entry.first);
        if (wrap_w > 0) {
            entry.first->Wrap(wrap_w);
        }
        entry.first->InvalidateBestSize();
        m_wrapped_size[entry.first] = entry.first->IsShown() ? entry.first->GetBestSize() : wxSize(0, 0);
    }
}

bool LopPanel::IsVisibleInScroll(wxWindow* child) const {
    if (!m_scroll || !child || !IsShown() || !child->IsShown()) {
        return false;
    }
#if defined(__WXQT__)
    if (auto* area = qobject_cast<QAbstractScrollArea*>(m_scroll->GetHandle())) {
        if (QWidget* viewport = area->viewport()) {
            if (QWidget* widget = child->GetHandle()) {
                const QPoint top_left = widget->mapTo(viewport, QPoint(0, 0));
                const int bottom = top_left.y() + widget->height();
                return bottom > 0 && top_left.y() < viewport->height();
            }
        }
    }
#endif
    const wxRect rect = child->GetRect();
    const int client_h = m_scroll->GetClientSize().GetHeight();
    return rect.GetBottom() > 0 && rect.GetTop() < client_h;
}

// Android: a forced redraw, as in NavTools. wx Refresh/Update and Qt
// update/repaint, then a 1 px move up and back so Android recomposes the
// window, like hiding and showing it but without a flash. One per event
// loop pass; with a delay, one per interval.
void LopPanel::RequestTouchRepaint(int delay_ms, bool log) {
    if (!TouchLayout()) {
        return;
    }
    if (log) {
        m_repaint_log = true;
    }
    if (delay_ms > 0) {
        if (!m_repaint_timer.IsRunning()) {
            m_repaint_timer.StartOnce(delay_ms);
        }
        return;
    }
    if (m_repaint_pending) {
        return;
    }
    m_repaint_pending = true;
    CallAfter([this] {
        m_repaint_pending = false;
        const bool do_log = m_repaint_log;
        m_repaint_log = false;
        if (!IsShown()) {
            return;
        }
        m_scroll->Refresh();
        Refresh();
        Update();
#if defined(__WXQT__)
        if (QWidget* widget = GetHandle()) {
            widget->update();
            widget->repaint();
        }
#endif
        const wxPoint at = GetPosition();
        Move(at.x, at.y - 1);
        CallAfter([this, at] {
            if (IsShown()) {
                Move(at);
            }
        });
        if (do_log) {
            int view_x = 0;
            int view_y = 0;
            m_scroll->GetViewStart(&view_x, &view_y);
            if (auto* filter = static_cast<TouchPanelFilter*>(m_touch_filter.get())) {
                filter->Note(wxString::Format("repaint at %d,%d scroll %d override %d", at.x, at.y, view_y,
                                              m_override->GetValue() ? 1 : 0));
            }
        }
    });
}

// Touch: the rows take the width beside the scroll bar instead of their
// natural width, which ran under the scroll bar at 360 dp. The four LOP tiles
// a quarter each. Desktop keeps natural sizes.
void LopPanel::FitTouchWidths() {
    if (!TouchLayout() || m_wrap <= 0) {
        return;
    }
    const int gap = FromDIP(6);
    const int quarter = std::max(1, (m_wrap - 3 * gap) / 4);
    for (LopIconButton* button : m_lop_buttons) {
        button->SetMinSize(wxSize(quarter, button->GetMinSize().GetHeight()));
    }
    // Start from GPS and Set here: half each, still one size (owner
    // authorized, 2026-12-08: "all approved including step 5").
    const int half = std::max(1, (m_wrap - gap) / 2);
    for (wxButton* button : {m_from_gps, m_set_here}) {
        button->SetMinSize(wxSize(half, button->GetMinSize().GetHeight()));
    }
    // Use and Danger: natural/reserved width, the height of Start from GPS.
    m_use_current->SetMinSize(wxSize(m_use_current->GetMinSize().GetWidth(), m_from_gps->GetMinSize().GetHeight()));
    m_danger->SetMinSize(wxSize(m_danger->GetMinSize().GetWidth(), m_from_gps->GetMinSize().GetHeight()));
}

void LopPanel::RestyleIcons() {
    for (LopIconButton* button : m_lop_buttons) {
        button->Restyle();
    }
}

void LopPanel::OnParentSize(wxSizeEvent& event) {
    event.Skip();
    if (!TouchLayout() || !m_host || !IsShown()) {
        return;
    }
    const wxSize size = event.GetSize();
    if (size.GetWidth() <= 0 || size.GetHeight() <= 0 || size == m_last_parent_size) {
        return;
    }
    m_last_parent_size = size;
    if (m_resize_pending) {
        return;
    }
    m_resize_pending = true;
    CallAfter([this] {
        m_resize_pending = false;
        if (m_host && IsShown()) {
            KeepInsideWorkArea();
        }
    });
}

int LopPanel::ScrollViewportHeight() const {
    int h = m_scroll->GetClientSize().GetHeight();
#if defined(__WXQT__)
    if (auto* area = qobject_cast<QAbstractScrollArea*>(m_scroll->GetHandle())) {
        if (QWidget* viewport = area->viewport()) {
            if (viewport->height() > 0) {
                h = viewport->height();
            }
        }
    }
#endif
    return h;
}

int LopPanel::ScrollMaxY() const {
    int ux = 0;
    int uy = 0;
    m_scroll->GetScrollPixelsPerUnit(&ux, &uy);
    (void)ux;
    const int calc_max = lop::ScrollMaxUnits(m_scroll->GetVirtualSize().GetHeight(), ScrollViewportHeight(), uy);
#if defined(__WXQT__)
    if (auto* area = qobject_cast<QAbstractScrollArea*>(m_scroll->GetHandle())) {
        if (QScrollBar* bar = area->verticalScrollBar()) {
            if (bar->isVisible() && bar->maximum() > 0) {
                return bar->maximum();
            }
        }
    }
#endif
    const int range = m_scroll->GetScrollRange(wxVERTICAL);
    const int thumb = m_scroll->GetScrollThumb(wxVERTICAL);
    if (range > thumb && thumb > 0) {
        return range - thumb;
    }
    return calc_max;
}

void LopPanel::SyncTouchScrollBar() {
    if (!TouchLayout() || !m_scroll) {
        return;
    }
#if defined(__WXQT__)
    int ux = 0;
    int uy = 0;
    m_scroll->GetScrollPixelsPerUnit(&ux, &uy);
    (void)ux;
    const int line_step = lop::TouchScrollLineStep(ScrollViewportHeight(), uy);
    if (line_step <= 0) {
        return;
    }
    if (auto* area = qobject_cast<QAbstractScrollArea*>(m_scroll->GetHandle())) {
        if (QScrollBar* bar = area->verticalScrollBar()) {
            if (bar->singleStep() != line_step) {
                bar->setSingleStep(line_step);
            }
        }
    }
#endif
}

void LopPanel::LayoutScrollPreservingOffset() {
    int vx = 0;
    int vy = 0;
    m_scroll->GetViewStart(&vx, &vy);
    (void)vx;
    m_scroll->Layout();
    m_scroll->FitInside();
    const int clamped = lop::ClampScrollUnit(vy, ScrollMaxY());
    int now_x = 0;
    int now_y = 0;
    m_scroll->GetViewStart(&now_x, &now_y);
    (void)now_x;
    if (now_y != clamped) {
        m_scroll->Scroll(-1, clamped);
    }
    SyncTouchScrollBar();
}

wxString LopPanel::TouchScrollStateText() const {
    int vx = 0;
    int vy = 0;
    m_scroll->GetViewStart(&vx, &vy);
    (void)vx;
    wxString text = wxString::Format("vy=%d max=%d", vy, ScrollMaxY());
#if defined(__WXQT__)
    if (auto* area = qobject_cast<QAbstractScrollArea*>(m_scroll->GetHandle())) {
        if (QScrollBar* bar = area->verticalScrollBar()) {
            text += wxString::Format(" qt(val=%d min=%d max=%d single=%d page=%d vis=%d)", bar->value(),
                                     bar->minimum(), bar->maximum(), bar->singleStep(), bar->pageStep(),
                                     bar->isVisible() ? 1 : 0);
        }
    }
#endif
    return text;
}

// ▲ ▼: scroll ~4/5 panel height per tap, clamped to [0, max_y].
void LopPanel::ScrollPage(int direction) {
    int ux = 0;
    int uy = 0;
    m_scroll->GetScrollPixelsPerUnit(&ux, &uy);
    (void)ux;
    const int page = lop::TouchScrollPageStep(ScrollViewportHeight(), uy);
    const int max_y = ScrollMaxY();
    int vx = 0;
    int vy = 0;
    m_scroll->GetViewStart(&vx, &vy);
    (void)vx;
    const int target = lop::StepScrollTarget(vy, direction, page, max_y);
    m_scroll->Scroll(-1, target);
    TouchNote(wxString::Format("scroll page %s from=%d step=%d to=%d %s", direction < 0 ? "up" : "down", vy, page,
                               target, TouchScrollStateText()));
    RequestTouchRepaint();
}

// Android and tablet: full width at the bottom of the chart, at most half its
// height; the content scrolls. Desktop: the size of the content.
void LopPanel::KeepInsideWorkArea() {
    if (!TouchLayout()) {
        m_scroll->Layout();
        const wxSize content = m_scroll->GetSizer()->GetMinSize();
        int index = wxDisplay::GetFromWindow(this);
        if (index == wxNOT_FOUND || index < 0 || static_cast<unsigned int>(index) >= wxDisplay::GetCount()) {
            index = 0;
        }
        const wxRect area = wxDisplay(index).GetClientArea();
        const int chrome_w = std::max(FromDIP(16), GetSize().GetWidth() - GetClientSize().GetWidth());
        const int chrome_h = std::max(FromDIP(48), GetSize().GetHeight() - GetClientSize().GetHeight());
        const int max_w = area.width > 0 ? std::max(FromDIP(240), area.width - chrome_w - FromDIP(16)) : 0;
        const int max_h = area.height > 0 ? std::max(FromDIP(160), area.height - chrome_h - FromDIP(16)) : 0;
        int ux = 0;
        int uy = 0;
        m_scroll->GetScrollPixelsPerUnit(&ux, &uy);
        (void)ux;
        const int sys_bar = wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, this);
        const int vscroll_w = sys_bar > 0 ? sys_bar : FromDIP(18);
        const lop::ScrollBoxSize box = lop::DesktopScrollMinSize(content.GetWidth(), content.GetHeight(), max_w, max_h,
                                                                 uy > 0 ? uy : 16, vscroll_w);
        m_scroll->SetMinSize(wxSize(box.width, box.height));
        Fit();
        LayoutScrollPreservingOffset();
        // If the OS still displays a vertical scrollbar, widen so client width never crops controls.
        const int client_w = m_scroll->GetClientSize().GetWidth();
        if (client_w > 0 && client_w < content.GetWidth()) {
            const int needed = content.GetWidth() - client_w + FromDIP(2);
            const int widened = box.width + needed;
            const int capped = max_w > 0 ? std::min(max_w, widened) : widened;
            if (capped > box.width) {
                m_scroll->SetMinSize(wxSize(capped, box.height));
                Fit();
                LayoutScrollPreservingOffset();
            }
        }
        if (IsShown() && area.height > 0) {
            const wxPoint pos = GetPosition();
            const wxSize sz = GetSize();
            int ny = pos.y;
            if (ny + sz.GetHeight() > area.y + area.height) {
                ny = std::max(area.y, area.y + area.height - sz.GetHeight());
            }
            if (ny != pos.y) {
                Move(pos.x, ny);
            }
        }
        return;
    }
    int vx = 0;
    int vy = 0;
    m_scroll->GetViewStart(&vx, &vy);
    (void)vx;
    const double ui = m_host ? m_host->UiScale() : 1.0;
    int index = wxDisplay::GetFromWindow(this);
    if (index == wxNOT_FOUND || index < 0 || static_cast<unsigned int>(index) >= wxDisplay::GetCount()) {
        index = 0;
    }
    wxRect area = wxDisplay(index).GetClientArea();
    if (wxWindow* parent = GetParent()) {
        m_last_parent_size = parent->GetSize();
        const wxRect inside = area.Intersect(parent->GetScreenRect());
        if (inside.GetWidth() > 0 && inside.GetHeight() > 0) {
            area = inside;
        }
    }
    const lop::TouchSizes sizes = lop::TouchSizesFor(ui);
    m_wrap = std::max(lop::ScalePx(80, ui), area.width - 2 * FromDIP(6) - sizes.scroll_bar - FromDIP(8));
    WrapStatus();
    FitTouchWidths();
    m_scroll->GetSizer()->Layout();
    const int bar = 2 * FromDIP(4) + sizes.button;
    const int content = m_scroll->GetSizer()->GetMinSize().GetHeight() + bar + FromDIP(8);
    const lop::PxRect sheet = lop::BottomSheetRect({area.x, area.y, area.width, area.height}, content, 0.5,
                                                   lop::ScalePx(160, ui));
    SetSize(sheet.x, sheet.y, sheet.width, sheet.height);
    Layout();
    m_scroll->FitInside();
    const int clamped = lop::ClampScrollUnit(vy, ScrollMaxY());
    int now_x = 0;
    int now_y = 0;
    m_scroll->GetViewStart(&now_x, &now_y);
    (void)now_x;
    if (now_y != clamped) {
        m_scroll->Scroll(-1, clamped);
    }
    SyncTouchScrollBar();
    // The room actually left beside the scroll bar (the Qt viewport): on the
    // phone the frame and bar took ~45 dp more than estimated above, and the
    // Fix tile, Set here and the row's remove buttons ran under the bar
    // (0.2.2 on Android).
    NarrowToScrollRoom();
    CallAfter([this] { NarrowToScrollRoom(); });
    RequestTouchRepaint();
}

// The room beside the scroll bar. wxQt's client size still counted the bar
// on the phone (0.2.3), so Qt is asked: the scroll area's whole width less
// the bar's own width (or its size hint, before it is laid out), and never
// more than the viewport.
int LopPanel::ScrollRoom() const {
    int room = m_scroll->GetClientSize().GetWidth();
#if defined(__WXQT__)
    if (auto* area = qobject_cast<QAbstractScrollArea*>(m_scroll->GetHandle())) {
        int bar = 0;
        if (QScrollBar* scroll_bar = area->verticalScrollBar()) {
            bar = std::max(scroll_bar->width(), scroll_bar->sizeHint().width());
        }
        room = std::min(room, area->width() - bar);
        // The viewport is only trusted once the bar is up (before that it
        // read 98 px on the phone).
        QScrollBar* scroll_bar = area->verticalScrollBar();
        QWidget* viewport = area->viewport();
        if (scroll_bar && scroll_bar->isVisible() && viewport && viewport->width() > bar) {
            room = std::min(room, viewport->width());
        }
    }
#endif
    return room - 2 * FromDIP(6);
}

void LopPanel::NarrowToScrollRoom() {
    if (!TouchLayout() || !m_scroll || !m_scroll->GetSizer()) {
        return;
    }
    const double ui = m_host ? m_host->UiScale() : 1.0;
    const int room = ScrollRoom();
    wxString qt;
#if defined(__WXQT__)
    if (QWidget* handle = m_scroll->GetHandle()) {
        auto* area = qobject_cast<QAbstractScrollArea*>(handle);
        QScrollBar* bar = area ? area->verticalScrollBar() : nullptr;
        qt = wxString::Format(" qt %s w %d viewport %d bar %d hint %d shown %d", handle->metaObject()->className(),
                              handle->width(), area && area->viewport() ? area->viewport()->width() : -1,
                              bar ? bar->width() : -1, bar ? bar->sizeHint().width() : -1,
                              bar && bar->isVisible() ? 1 : 0);
    }
#endif
    TouchNote(wxString::Format("width: panel %d scroll %d client %d wrap %d room %d content %d%s", GetSize().GetWidth(),
                               m_scroll->GetSize().GetWidth(), m_scroll->GetClientSize().GetWidth(), m_wrap, room,
                               m_scroll->GetSizer()->GetMinSize().GetWidth(), qt));
    // Width wx lays out over but Qt hides under the bar: kept free.
    int pad = m_bar_pad ? m_bar_pad->GetMinSize().GetWidth() : 0;
#if defined(__WXQT__)
    if (auto* area = qobject_cast<QAbstractScrollArea*>(m_scroll->GetHandle())) {
        QScrollBar* scroll_bar = area->verticalScrollBar();
        QWidget* viewport = area->viewport();
        if (scroll_bar && viewport && scroll_bar->isVisible() && viewport->width() > scroll_bar->width()) {
            pad = std::max(0, m_scroll->GetClientSize().GetWidth() - viewport->width());
        } else if (scroll_bar && !scroll_bar->isVisible() && area->isVisible()) {
            pad = 0;
        }
    }
#endif
    bool relayout = false;
    if (m_bar_pad && pad != m_bar_pad->GetMinSize().GetWidth()) {
        m_bar_pad->AssignSpacer(wxSize(pad, 0));
        TouchNote(wxString::Format("width: bar kept free %d", pad));
        relayout = true;
    }
    const lop::TouchSizes sizes = lop::TouchSizesFor(ui);
    const int widen_hyst = std::max(pad, sizes.scroll_bar) + lop::ScalePx(8, ui);
    const int next_wrap =
        lop::NextWrapWidth(m_wrap, room, lop::ScalePx(80, ui), lop::ScalePx(80, ui), widen_hyst);
    if (next_wrap != m_wrap) {
        m_wrap = next_wrap;
        WrapStatus();
        FitTouchWidths();
        relayout = true;
    }
    if (relayout) {
        LayoutScrollPreservingOffset();
        RequestTouchRepaint();
    } else {
        SyncTouchScrollBar();
    }
}
