# Log of the features Linus asked for

## Rule

No feature listed in this log may be modified or removed unless the user (Linus) expressly asks to modify or withdraw it.

Every new feature he expressly asks for must be added to this log in the same pull request. The same applies when he expressly asks to change or withdraw a feature already listed: the log is updated in that same pull request. The old entry stays in the history, marked as superseded, and the new request takes effect.

An express request is what Linus wrote: a feature, a change of behavior or a removal. Accepting a pull request, letting an agent decide a detail, or fixing a build defect does not authorize changing what is described here.

Fixing a defect that keeps a listed feature from working as this log describes is not a modification of the feature. Changing the described behavior is a modification and requires an express request.

## How to read

Each section below is an express request from Linus, with the date, his words and where the feature lives. The state of each item is **in force** or **superseded**. [`FEATURES_MAP.md`](FEATURES_MAP.md) lists only what remains in force.

<a id="v010-plugin"></a>
## 0.1.0 — LOP plugin (in force)

Request (2026-12-08): "I want to create plugin for OpenCPN that creates a function called LOP (line of position) to plot own ship position manually [...] It would have the same brand deck of my other plugin rullercompass and use what we learned making this plugin."

`lop_pi` plugin (API 1.18) for Windows Win32, Ubuntu, Flatpak and Android arm64, with its own CI and releases like NavTools. Its catalog entries are in the shared catalog `linuzz/opencpn-plugin-catalog` (opencpn-plugin-catalog cycle 001; owner, 2026-12-10: "you can proceed up until task 11"), which replaces the own `catalog` release. The toolbar button is the standard "Line of Position" (LOP) icon from IMO MSC.1/Circ.1609 (annex, p. 19): a circle with the letters **LOP** and an arrow rising to the right, in filled shapes, plate `#282828` and drawing `#B4B4B4` (rollover `#FFFFFF`, toggled `#898989`/`#FFFFFF`), safe in nanosvg. Request (2026-12-08, 001 test): "you didn't check on the standard if there is a standar Icon for this. there is." The button stays checked while the LOP panel is open. Request (2026-12-08): "it does not show the LOP icon on the bar selected when I have the LOP dialog open".

Changes authorized by Linus:

- 2026-12-11, 0.3.4 (issue #8): `lop_pi::GetPlugInVersionPatch` bumped from `3` to `4` for the 0.3.4 Android scroll and touch safety build. His words: "Yes", answering "Do you approve this plan and explicitly authorize changes to the 5 core-function items listed above (`LopPanel`, `LopPanel::AddLopButtons`, `LopPanel::RebuildLopRows`, `LopIconButton::AcceptsFocus`, and `lop_pi::GetPlugInVersionPatch`)?" (cycle 005, 03).
- 2026-12-11, 0.3.5 (issue #8): `lop_pi::GetPlugInVersionPatch` bumped from `4` to `5` for the 0.3.5 AC2 visible-label recomposition and finger-swipe build. His words: "yes", answering "Do you approve this revised `0.3.5` plan, authorize the core-function changes (`LopPanel` and `lop_pi::GetPlugInVersionPatch`), and approve pushing to `fix/android-scroll-safety`?" (cycle 005, 04).
- 2026-12-15, 0.4.0 (issue #10): `lop_pi::GetPlugInVersionMinor` bumped from `3` to `4` and `lop_pi::GetPlugInVersionPatch` from `5` to `0` for cycle `004A` (Methods 8–9 and fastest-changing-LOP fix time). His words: "I approve the plan and authorize the core-function changes" (cycle 004, 03).
- 2026-12-15, 0.4.1 (issue #10): `lop_pi::GetPlugInVersionPatch` bumped from `0` to `1` for the desktop scrollbar cropping fix. His words: "yes", answering the `0.4.1` plan and core-function authorization prompt (cycle 004, `04_test_audit`).
- 2026-12-15, 0.5.0 (issue #12): `lop_pi::GetPlugInVersionMinor` bumped from `4` to `5` and `lop_pi::GetPlugInVersionPatch` from `1` to `0` for running fixes (methods 10–11). Linus's words: "Yes, authorize all", answering "Do you authorize these changes to `lop_pi::DrawLops`, `lop_pi::RecordFixMark`, `lop_pi::GetPlugInVersionMinor` and `lop_pi::GetPlugInVersionPatch`: all of them, or all except the version bump?" (cycle 006, 03).
- 2026-12-15, 0.5.1 (issue #12): `lop_pi::GetPlugInVersionPatch` bumped from `0` to `1` for the late-speed running fix. Linus's words: "authorize both suggestions", answering "Do you authorize the D1 fix in `lop::TransferLops` and the 0.5.1 bump in `lop_pi::GetPlugInVersionPatch` (yes to both, or no and keep 0.5.0)?" (cycle 006, `04_test_audit`).
- 2026-12-15, 0.5.2 (issue #12): `lop_pi::GetPlugInVersionPatch` bumped from `1` to `2` for the run display and the mark description fix. Linus's words: "Yes, authorize all", answering "Do you authorize changes to `lop::TransferLops` (give the run to the panel), `lop_pi::RecordFixMark` (mark text without `Δ`) and `lop_pi::GetPlugInVersionPatch` (0.5.2): yes to all, or only the mark fix with its version bump?" (cycle 006, `04_test_audit`).

<a id="v010-estimada"></a>
## 0.1.0 — dead reckoning (in force)

Request (2026-12-08): "It would change the own ship position based on the last plotted position and estimate based on the current speed and drift (calculated by last position records or by manual input of STW, and manual or automatic input of HDG)."

The estimated position starts from a point: the GPS position, a point tapped on the chart or typed latitude and longitude. Every second the position advances by the ground vector = water vector (heading, speed through water) + current vector (set and drift), Miguens Vol. I pp. 155–159, in rhumb-line sailing (Mercator). Heading from the sensor when checked and received at most 5 s ago; otherwise, the typed one. Each new value starts a new leg from the position at that moment. A typed value applies on Enter (✓ on the Android keyboard), on leaving the field or on closing the keyboard, not on every keystroke: in the 001 test, "270" passed through "2" and the ship jumped. Tapping a field selects the text, so that what is typed replaces the value. An invalid value is flagged and the last valid one applies. The Lat and Lon fields show the starting point of the estimated position at every new start. Set and drift calculated from observed positions is left for cycle 002.

Changes authorized by Linus:

- 2026-12-09, 0.3.0 (issue #5): the panel's **Use** (current from the fix) writes the set and drift into the Set and Drift fields and applies them through the existing `LopPanel::ApplyNumber` -> `lop_pi::OnSet`/`OnDrift`, as if typed and confirmed; those functions are unchanged. His words: "I authorize all of them", answering "Do you authorize all four core changes, or only some of them?" (cycle 003, 03).
- 2026-12-11, 0.3.4 (issue #8): `LopPanel::PrepareField` guards its `CallAfter` text-selection callback with `wxWeakRef<wxTextCtrl>` so destroying a dynamic LOP field right after tapping cannot dereference a dangling pointer; field behavior unchanged. His words: "Yes", answering the 5-item core authorization logged under `v010-plugin` (cycle 005, 03).

<a id="v010-sobrepor"></a>
## 0.1.0 — Override GPS (in force)

Request (2026-12-08): "it will use the real GPS position as a default, but this plugin can override GPS position if this checked this option."

The real GPS is the default; **Override GPS** always starts unchecked. When checked, the plugin sends RMC and GGA at 1 Hz through `PushNMEABuffer` and puts the source `virtual:0;GPRMC` (and `GPGGA`) at the top of OpenCPN's position and speed priority maps (`UpdateAndApplyPriorityMaps`, looked up at run time). The owner's maps are saved beforehand, in the plugin's configuration, and come back on uncheck, on plugin unload and, after a crash, at the next start. Without that function in OpenCPN, or without any position, the box is disabled with a hint. The sent position is marked as estimated (RMC mode `E`, GGA quality 6) or, when it is a hand-placed, stationary point, manual (`M`, 7).

Changes authorized by Linus:

- 2026-12-09, 0.3.0 (issue #5): `lop_pi::SetPositionFixEx` also stores the GPS COG and SOG (when finite) with each accepted GPS fix, for the panel's GPS check (`GPS -> fix` distance and bearing, Override off); what it accepts is unchanged. His words: "I authorize all of them", answering "Do you authorize all four core changes, or only some of them?" (cycle 003, 03).

<a id="v010-borda"></a>
## 0.1.0 — yellow border (in force)

Request (2026-12-08): "if the position is overridden by this plugin, it should be obvious to the user" (owner's example: yellow borders on the screen), on desktop and Android, disappearing as soon as the option is unchecked.

While **Override GPS** is checked, every chart has a yellow frame on all four sides (6 DIP on desktop, 1.5 mm on Android) and the label **GPS OVERRIDDEN - DR** (or **- MANUAL**) at the top, in the DC, OpenGL and OpenGL ES paths. Yellow by day, darker yellow at dusk and at night. Unchecking redraws the charts without the frame.

<a id="v010-cliques"></a>
## 0.1.0 — few clicks (in force)

Request (2026-12-08): "It has to be user-friendly, with few clicks to get the position."

Start from GPS: toolbar button, type the speed, check **Override GPS** (3 actions; with no starting point, the estimated position starts from the GPS). Point on the chart: toolbar button, **Set here**, tap the chart, check **Override GPS** (4 actions). Touch controls at least 7 mm on Android; buttons and fields of the same group the same size.

Changes authorized by Linus:

- 2026-12-08, 0.2.0 (issue #3): `lop_pi::MouseEventHook` gets one guard line at the top, `if (m_lop_armed) return LopTap(event);`, so chart taps for B, R and T reach the new `LopTap`; the Set here branch is unchanged. His words: "Yes", answering "authorize the two core changes" (cycle 002, gather check).
- 2026-12-08, 0.2.0 (issue #3): the **Set here** button's armed label "Tap the chart" becomes "Tap chart", so it is not clipped at phone width; button size unchanged. His words: "Yes", as above.
- 2026-12-08, 0.2.3 (issue #3): the half widths of **Start from GPS** and **Set here** come from the scroll window's real client width when that is less than the estimate (**Set here** ran under the scroll bar on the phone). His words: "1.ok", answering "Authorize the two core changes (LopIconButton hover/press; panel width from real client width)?" (cycle 002, 04).
- 2026-12-09, 0.3.0 (issue #5): a row under the LOP lines, `Current 123° 1.4 kn · 0 h 42 min` with a **Use** button, hidden until a fix; grey with the reason when not offered. `LopPanel::FitTouchWidths` gives **Use** the height of **Start from GPS**; existing controls unchanged. His words: "I authorize all of them", answering "Do you authorize all four core changes, or only some of them?" (cycle 003, 03).
- 2026-12-08, 0.2.2 (issue #3): on touch screens (Android), **Start from GPS** and **Set here** each take half the panel width beside the scroll bar, still the same size as each other, same place and labels; desktop unchanged. Before, the row ran under the scroll bar at 360 dp. His words: "all approved including step 5" (step 5 of the 0.2.2 plan: this resize).
- 2026-12-11, 0.3.4 (issue #8): on touch, `LopPanel` applies `Qt::NoFocus` and a `wxEVT_CHILD_FOCUS` guard to all non-text controls inside `m_scroll`; `ShowState` adds `wxEXPAND` on `m_position`/`m_source`/`m_heading` and refreshes unchanged-height labels directly instead of relayouting every second; touch `LINEUP`/`LINEDOWN` and `QScrollBar::setSingleStep` step ~1/4 viewport (`>= 2` units), `PAGEUP`/`PAGEDOWN` and `ScrollPage` clamp 4/5 viewport to `[0, max_y]`, `Layout`/`FitInside` preserve scroll offset, `NarrowToScrollRoom` widens `m_wrap` with hysteresis, and parent-canvas resize re-calls `KeepInsideWorkArea` (unbound in `~LopPanel`); desktop unchanged. His words: "Yes", answering the 5-item core authorization logged under `v010-plugin` (cycle 005, 03).
- 2026-12-11, 0.3.5 (issue #8): on touch, `LopPanel::ShowState` calls silent `RequestTouchRepaint(150, false)` when an unchanged-height status label visible in `m_scroll` updates (without `Layout()`/`FitInside()` or `opencpn.log` spam), lowers touch scroll units to `ScalePx(2, ui)`, and adds 1:1 vertical finger-swipe scrolling in `TouchPanelFilter` (blocking clicks, toggles, and keyboard open on drag release); desktop unchanged. His words: "yes", answering the 0.3.5 core authorization logged under `v010-plugin` (cycle 005, 04).
- 2026-12-15, 0.4.0 (issue #10): `lop_pi::MouseEventHook` gets `if (m_danger_armed) return DangerTap(event);` at the top so chart taps pick the danger point while **Danger** is armed; `LopPanel::AddLopButtons`, `ShowState`, `WrapStatus`, and `FitTouchWidths` add a compact `m_lop_note` and touch-safe `m_danger` button row (`Qt::NoFocus`, `m_from_gps` height `>= 7 mm`, `CallAfter` guard, `ReserveLabelWidth`, wrapped beside the button at 360 dp). His words: "I approve the plan and authorize the core-function changes" (cycle 004, 03).
- 2026-12-15, 0.4.1 (issue #10): desktop `LopPanel::ShowState` calls `KeepInsideWorkArea()` on relayout instead of raw `Fit()` (Android touch branch unchanged). His words: "yes", answering the `0.4.1` plan and core-function authorization prompt (cycle 004, `04_test_audit`).

<a id="v020-ldp"></a>
## 0.2.0 — lines of position, LOP-first (in force)

Request (2026-12-08, issue #3): "fixes 1-7 from methods.md"; the user picks the kind of fix, then the timing ("By default, it would use the times of the computer", or times typed by hand), then is helped to enter the chart point, bearing, distance; "prioritize more using icons and abbreviation / short texts than using full text for the buttons and for the functions." On the LOP-first flow: "Just make sure that all the methods can be done this way."

Buttons **B**, **R**, **T** (icon and short label, full name in the tooltip). Tap one, tap the object on the chart (T: two marks), type the value; the next button saves it. R keeps the last object. Each LOP has a type, source, time and inputs; its time is the PC time, shown as `⏱ hh:mm`, typed over by hand. A fix appears where the last two LOPs cross (methods 1-7), nearest the DR position. LOPs, objects and the fix are drawn on the chart with Override GPS on or off.

Where: `lop::Lop`, `lop::FixFromLops`, `lop::LopTrace` (`src/core/lop.cpp`); `LopPanel::AddLopButtons`, `LopPanel::RebuildLopRows` (`src/lop_panel.cpp`); `lop_pi::OnLopAdd`, `lop_pi::LopTap`, `lop_pi::DrawLops` (`src/lop_pi.cpp`); `lop::DrawLopsDC`, `lop::DrawLopsGL` (`src/overlay_draw.cpp`).

Changes authorized by Linus:

- 2026-12-11, 0.3.4 (issue #8): `LopPanel::AddLopButtons` removes the temporary 0.3.2–0.3.3 `PressWatch` diagnostic and single-button `Qt::NoFocus` (now unified in `DisableTouchFocus`); `LopPanel::RebuildLopRows` applies touch `Qt::NoFocus` to dynamic LOP `×` buttons, calls `NarrowToScrollRoom` (plus `CallAfter`), and preserves scroll offset across rebuilds. His words: "Yes", answering the 5-item core authorization logged under `v010-plugin` (cycle 005, 03).
- 2026-12-15, 0.4.0 (issue #10): `lop::Fix` and `lop::FixFromLops` extended for the last 3 ready LOPs (Methods 8–9, triangle of uncertainty, cut-angle check, and fastest-changing-LOP fix time via optional `GroundVector`); `lop::DrawLopsDC` and `DrawLopsGL` draw triangle edges and vertices; `lop_pi::OnLopAdd` and `LopTap` call `ResetDanger()` and `DrawLops` passes triangle vertices and `EffectiveFixAt()` to `LopOverlay`; `LopPanel::AddLopButtons`, `ShowState`, `WrapStatus`, and `FitTouchWidths` add `m_lop_note` and `m_danger`. His words: "I approve the plan and authorize the core-function changes" (cycle 004, 03).
- 2026-12-15, 0.5.0 (issue #12): `lop_pi::DrawLops` adds each transferred LOP of a running fix as a dashed line in the LOP colour; the original LOPs stay solid and simultaneous fixes are drawn as before. Linus's words: "Yes, authorize all", answering the 4-item core authorization logged under `v010-plugin` (cycle 006, 03).

<a id="v020-navio"></a>
## 0.2.0 — own ship to the fix (superseded by [0.2.1, fix as a mark](#v021-marca))

Request (2026-12-08, issue #3): "'set own ship from fix'"; one button, which also starts a new DR from the fix. Owner (2026-12-08, plan approval): the plugin never turns Override GPS on; with Override off, fixes are only recorded on screen as a check on the GPS.

**Ship** (`⌖→⛴`) moves own ship to the fix and DR runs on from the fix time. Enabled only with a fix and with **Override GPS** checked.

Where: `lop_pi::OnFixToShip`, `lop_pi::StartAtFix` (`src/lop_pi.cpp`).

<a id="v021-marca"></a>
## 0.2.1 — fix recorded as a mark (in force)

Request (2026-12-08, issue #3): "I need manual position fixes even with override GPS off. these positions have to be recorded as marks with the manual position fix symbol"; "the mark has to record visibly the time of the position fix in HHMM format". Fix time: the latest LOP time (owner's "yes", 2026-12-08; the fastest-changing-LOP rule of p. 141 goes to cycle 004). Supersedes [0.2.0, own ship to the fix](#v020-navio), and the 0.2.0 rule that with Override off a fix is only shown on screen.

**Fix** (`⌖`), enabled whenever there is a fix, records a permanent OpenCPN mark at the fix: a dot in a circle (no INT 1 or MSC.1/Circ.1609 symbol exists), named with the fix time as `HHMM`, name always shown, LOPs in the description. With **Override GPS** checked, own ship also goes to the fix and DR runs on from the fix time. The plugin never checks Override GPS.

Where: `lop_pi::OnFix`, `lop_pi::RecordFixMark`, `lop_pi::StartAtFix` (`src/lop_pi.cpp`); `lop::FixMarkSvg` (`src/core/toolbar_icon.cpp`).

Changes:
- 2026-12-08, 0.2.5 (issue #3): `lop_pi::RecordFixMark` uses OpenCPN's own **circle** mark icon; the plugin no longer registers its own fix symbol (`lop::FixMarkSvg` stays for the **Fix** tile's tests). His words: "also the mark used for the position fix, should be the \"circle\" it is already available in original OpenCPN" (cycle 002, 04).
- 2026-12-09, 0.3.0 (issue #5): `lop_pi::OnFix` calls the new `lop_pi::CaptureCurrent` for a new fix (same test as `RecordFixMark`), before `RecordFixMark` and `StartAtFix`: DR advances to now, the EP at the fix time is the DR position taken back along the ground vector, and `lop::CurrentFromFix` gives the current for the panel. Mark, `StartAtFix` and Override handling unchanged. His words: "I authorize all of them", answering "Do you authorize all four core changes, or only some of them?" (cycle 003, 03).
- 2026-12-09, 0.3.0 (issue #5): `lop_pi::OnFix` records the DR start the current belongs to (`m_current_start_serial`) and calls `OnStateChanged` on both paths; the current row hides once DR starts again (GPS, chart, typed). His words: "yes", answering "Do you authorize this `OnFix` change?" (cycle 003, 03).
- 2026-12-15, 0.4.0 (issue #10): `lop_pi::OnFix` passes `EffectiveFixAt()` to `StartAtFix`; `lop_pi::RecordFixMark` places the circle mark at `EffectiveFixAt()` and lists all 2–3 contributing LOPs (`first`, `second`, `third`) in `m_MarkDescription`. His words: "I approve the plan and authorize the core-function changes" (cycle 004, 03).
- 2026-12-15, 0.5.0 (issue #12): for a running fix, `lop_pi::RecordFixMark` starts the mark description with `Running fix (LOP, Δt NN min):` in place of `Manual fix (LOP):`; mark name, icon and position rules unchanged. Linus's words: "Yes, authorize all", answering the 4-item core authorization logged under `v010-plugin` (cycle 006, 03).
- 2026-12-15, 0.5.2 (issue #12): `lop_pi::RecordFixMark` writes `Running fix (LOP, NN min):` without `Δt`, because OpenCPN on Windows saved the text empty. Linus's words: "Yes, authorize all", answering "Do you authorize changes to `lop::TransferLops` (give the run to the panel), `lop_pi::RecordFixMark` (mark text without `Δ`) and `lop_pi::GetPlugInVersionPatch` (0.5.2): yes to all, or only the mark fix with its version bump?" (cycle 006, `04_test_audit`).

<a id="v022-blocos"></a>
## 0.2.2 — LOP buttons as NavTools tiles (in force)

Request (2026-12-08, issue #3): "icons are too small, also they needed to follow the same brand deck rules of the rullercompass, including size, buttons with rounded corners, text under the button"; "buttons with icons on android will have to be smaller than the buttons on NavTool, no need to be that big. it is fine the size of the icons on the left bar".

**B**, **R**, **T** and **Fix** are tiles as in NavTools (`ModeIconButton`, brand rules of NavTools cycles 004-005): a frame with rounded corners (6 DIP) that the icon fills, the caption under it, all four the same size. Desktop: 48 DIP frame. Android: the icon at OpenCPN's toolbar icon size (32 px × its GUI tool scale), the tile at least 7 mm, the four sharing the panel width.

Where: `LopIconButton`, `LopPanel::AddLopButtons`, `LopPanel::FitTouchWidths` (`src/lop_panel.cpp`); `lop::LayoutIconButton`, `lop::RoundedSquareAlpha` (`src/core/icon_button_layout.h`); `lop_pi::ToolIconPx`.

Changes:
- 2026-12-08, 0.2.3 (issue #3): `LopIconButton` shows hover and press. The frame's edge turns the highlight colour at double width, and a pressed icon is drawn 25% darker. Before, only the fill behind the opaque icon changed, so nothing showed. His words: "1.ok", answering "Authorize the two core changes (LopIconButton hover/press; panel width from real client width)?" (cycle 002, 04).
- 2026-12-08, 0.2.3 (issue #3): on touch, `LopPanel::KeepInsideWorkArea` narrows the width the tiles share to the scroll window's real client width when that is less than the estimate. On the phone the Fix tile and each LOP row's ✕ ran under the scroll bar. 0.2.4: the room is measured through Qt (scroll area width less its bar, at most the viewport) and checked again on each resize (`LopPanel::NarrowToScrollRoom`), because wxQt's client size still counted the bar. 0.2.5: the 0.2.4 log showed wx laying the content out over 1078 px for a 934 px viewport, so the bar's width is kept free by a spacer on the right (`m_bar_pad`). This is the same authorized change, made to work. His words: "1.ok", answering "Authorize the two core changes (LopIconButton hover/press; panel width from real client width)?" (cycle 002, 04).
- 2026-12-11, 0.3.4 (issue #8): `LopIconButton::AcceptsFocus` returns `false` on `TouchLayout()` so tapping **B**/**R**/**T**/**Fix** tiles never triggers focus auto-scroll on Android (desktop focus unchanged); `LopPanel::NarrowToScrollRoom` widens `m_wrap` with hysteresis and `LopPanel::KeepInsideWorkArea` re-runs on touch parent-canvas resize (unbound in `~LopPanel`). His words: "Yes", answering the 5-item core authorization logged under `v010-plugin` (cycle 005, 03).
- 2026-12-15, 0.4.0 (issue #10): `LopPanel::AddLopButtons`, `ShowState`, `WrapStatus`, and `FitTouchWidths` add the `m_lop_note` and `m_danger` row under the **B / R / T / Fix** tiles without changing tile sizing or layout. His words: "I approve the plan and authorize the core-function changes" (cycle 004, 03).
- 2026-12-15, 0.4.1 (issue #10): desktop `LopPanel::KeepInsideWorkArea` resizes `m_scroll` on relayout, aligns scroll height, clamps to display work area, and reserves vertical scrollbar width (Android touch branch unchanged). His words: "yes", answering the `0.4.1` plan and core-function authorization prompt (cycle 004, `04_test_audit`).

<a id="v030-corrente"></a>
## 0.3.0 — current from the fix, GPS check (in force)

Request (2026-12-08): "estimate based on the current speed and drift (calculated by last position records or by manual input [...])"; scope of cycle 003 carried from 002 (issue #5). Total current, not the residual: owner, 2026-12-09, "Total, approve plan".

After a new **Fix**, the panel shows the total current the fix reveals: the EP for the fix time (DR with the set and drift in force, taken back from now along the ground vector) against the fix, over the run since DR started, plus the set and drift in force (Miguens Vol. I pp. 135-136, 159-165). **Use** puts it in Set and Drift; nothing changes without the tap. Not offered (grey, with the reason): run under 2 min (0.3.1; was 10 min), drift over 10 kn, fix time outside the DR run, no DR. With **Override GPS** off and a GPS fix at most 5 s old, the panel also shows the GPS position (taken back to the fix time by its COG/SOG) to the fix, distance and bearing.

Where: `lop::CurrentFromFix` (`src/core/current_fix.cpp`); `lop_pi::CaptureCurrent`, `lop_pi::CaptureGpsCheck`, `lop_pi::OnCurrentUsed` (`src/lop_pi.cpp`); `LopPanel::UseCurrent` (`src/lop_panel.cpp`).

Changes authorized by Linus:

- 2026-12-09, 0.3.1 (issue #5): `lop::kMinCurrentRunS` goes from 600 s to 120 s, so a fix offers the current after a 2 min run. His words: "I can't take 10 minutes to test each fix. let the manual fixes correct set/drift in 2 minutes instead of 10", then "yes I aprove the recomendation", answering "Do you approve the 2 min plan, including the `CurrentFromFix` authorization and the push, with the Kalman filter added to the backlog?" (cycle 003, 04). A Kalman filter over successive fixes is the follow-up for the fix-error risk.
- 2026-12-09, 0.3.2 (issue #5): `LopPanel::UseCurrent` does its work in a `CallAfter`, after the button's own click event, and the panel logs Qt presses on **Use** and the row's state (Android crash on **Use** in 0.3.1). Same result for the navigator. His words: "yes", answering "Do you approve this plan, including the core change to `UseCurrent` and the push?" (cycle 003, 04).
- 2026-12-09, 0.3.3 (issue #5): on Android, **Use** takes no keyboard focus (`Qt::NoFocus`); the Qt log on **Use** also records focus and tooltip events (0.3.2 still crashed on a tap on **Use**). His words: "I approve", answering "Do you approve this plan, including the core change and the push?" (cycle 003, 04).
- 2026-12-11, 0.3.4 (issue #8): removed the temporary 0.3.2–0.3.3 `PressWatch` and `use row offered` diagnostics from `LopPanel::AddLopButtons` and `LopPanel::ShowState` (`LopPanel::UseCurrent` untouched; touch `Qt::NoFocus` now covers all non-text controls in the panel). His words: "Yes", answering the 5-item core authorization logged under `v010-plugin` (cycle 005, 03).

<a id="v040-tres-ldp"></a>
## 0.4.0 — three-LOP fixes (Methods 8–9), triangle of uncertainty, and fastest-LOP fix time (in force)

Request (2026-12-15, issue #10): cycle `004A` implementing Methods 8–9 and fastest-changing-LOP fix time from `methods.md` (owner approved spec and plan on 2026-12-15).

- **Method 8 (three bearings / three LOPs, Miguens Vol. I PDF pp. 127–128, 142):** solves pairwise intersections of the last 3 ready LOPs, defaults the fix to the centroid, warns `"Large triangle — re-fix"` above `0.5 NM` and on sharp cuts `< 30°`, draws triangle edges and vertices on DC, OpenGL, and GLES2, and lets the navigator tap **Danger** and a charted danger to snap the fix to the nearest vertex (or **Centre** to return to centroid).
- **Method 9 (two- or three-range fix, PDF pp. 124, 127–128):** selects the triple cluster with minimum triangle diameter (with EP tie-break) so a third range resolves two-circle ambiguity even when EP is closer to the false crossing.
- **Fastest-changing-LOP fix time (PDF pp. 143–144):** when `SOG > 0`, sets fix time to the LOP with largest perpendicular shift speed (`V |sin(B - C)|` for bearings/transits, `V |cos(B - C)|` for ranges); otherwise falls back to the latest LOP time.

Where: `lop::NearestTriangleVertex` (`src/core/lop.cpp`); `lop_pi::FixGroundVector`, `lop_pi::OnDangerToggle`, `lop_pi::DangerTap`, `lop_pi::EffectiveFixAt` (`src/lop_pi.cpp`); `LopPanel::ToggleDanger` (`src/lop_panel.cpp`).

<a id="v050-transportada"></a>
## 0.5.0 — running fixes (Methods 10–11) (in force)

Request (2026-12-15, issue #12): cycle `006` implementing Methods 10–11 from `methods.md` (running fix, same or different objects), split from cycle `004` (Linus approved spec and plan on 2026-12-15).

- **Transfer (Miguens Vol. I PDF pp. 174–178):** when the last 2–3 ready LOPs are `>= 2 min` apart, or two bearings to the same object (within `0.05 NM`) have different times, each earlier LOP moves along the ship's run to the latest LOP time, which is the fix time. Bearings, transits and ranges; triangle of uncertainty and **Danger** as in 0.4.0.
- **Ship's run:** the DR legs of the last 6 h, across heading, speed, set and drift changes, with `lop::DeadReckoner` untouched. For time without DR, the ground vector in force now (`lop_pi::FixGroundVector`).
- **Display:** original LOPs solid, transferred LOPs dashed in the same colour (DC, OpenGL, GLES2); `Δt` and the run in the panel, the interval in the mark description.
- **Warnings:** above 30 min, `Interval > 30 min — low accuracy`, without blocking **Fix**; with no known run, `Running fix needs speed (STW or GPS SOG)` and no fix.

Where: `lop::MotionLog`, `lop::TransferLops` (`src/core/running_fix.cpp`); `lop::DashPolyline` (`src/core/dash_line.cpp`); `lop_pi::RecordMotion`, `lop_pi::UpdateFix` (`src/lop_pi.cpp`).

Changes authorized by Linus:

- 2026-12-15, 0.5.1 (issue #12): when the recorded run over the interval is zero (DR on with no speed), `lop::TransferLops` uses the motion in force now for the whole interval, so a speed typed after the LOPs gives the fix; a recorded run is used as before. Linus's words: "authorize both suggestions", answering "Do you authorize the D1 fix in `lop::TransferLops` and the 0.5.1 bump in `lop_pi::GetPlugInVersionPatch` (yes to both, or no and keep 0.5.0)?" (cycle 006, `04_test_audit`).
- 2026-12-15, 0.5.2 (issue #12): `lop::TransferLops` also returns the ship's run over the interval (`run_nm`), which the panel shows; the transfer is unchanged. Linus's words: "Yes, authorize all", answering "Do you authorize changes to `lop::TransferLops` (give the run to the panel), `lop_pi::RecordFixMark` (mark text without `Δ`) and `lop_pi::GetPlugInVersionPatch` (0.5.2): yes to all, or only the mark fix with its version bump?" (cycle 006, `04_test_audit`).
