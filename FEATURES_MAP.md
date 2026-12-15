# Map of the features Linus asked for

This map lists, one line per item, what remains in force in [`FEATURES_LOG.md`](FEATURES_LOG.md).

- Before any change in this repository, read this map in full and the log's [Rule](FEATURES_LOG.md#rule). It applies to every item listed here.
- Read the full entry in `FEATURES_LOG.md` for each item the change touches.
- When an item enters, changes or leaves, update this map and the `FEATURES_LOG.md` entry in the same pull request.

Format: item · where it lives (file or symbol) · log entry.

## In force

- `lop_pi` plugin with the **LOP** toolbar icon, in the NavTools brand · `src/lop_pi.cpp`, `src/core/toolbar_icon.cpp` · [0.1.0, plugin](FEATURES_LOG.md#v010-plugin) (0.4.0, 0.5.0, 0.5.1, 0.5.2: version bump)
- Dead reckoning from the last position, with typed or sensor heading, typed speed through water and typed set and drift · `lop::DeadReckoner`, `lop::GroundTrack` in `src/core/dr.cpp`; `lop_pi::OnTick` · [0.1.0, dead reckoning](FEATURES_LOG.md#v010-estimada)
- Real GPS as the default; **Override GPS** only while checked, with the GPS priority handed back on uncheck, on unload and at the next start after a crash · `lop_pi::SetOverride`, `lop_pi::Feed`, `lop::PriorityOverride` (`src/priority_override.cpp`), `src/core/priority_maps.cpp` · [0.1.0, override](FEATURES_LOG.md#v010-sobrepor)
- Sent position marked as estimated (RMC `E`, GGA 6) or manual (RMC `M`, GGA 7) · `src/core/nmea_out.cpp` · [0.1.0, override](FEATURES_LOG.md#v010-sobrepor)
- Yellow border and **GPS OVERRIDDEN** label on every chart while **Override GPS** is checked; they disappear on uncheck · `lop::DrawOverrideDC`, `lop::DrawOverrideGL` (`src/overlay_draw.cpp`), `src/core/override_border.h` · [0.1.0, border](FEATURES_LOG.md#v010-borda)
- Few clicks: **Start from GPS** and **Set here** (tap the chart) in the panel · `src/lop_panel.cpp`, `lop_pi::MouseEventHook` (0.2.0: LOP-tap guard at the top; 0.2.2: Start row half width each on touch; 0.2.3: from the real client width; 0.3.4: touch no-focus, clamped scroll, same-height DR updates, rotation widen; 0.3.5: visible-label recomposition, finger-swipe scrolling; 0.4.0: `m_danger_armed` guard, `m_lop_note` and **Danger** row) · [0.1.0, few clicks](FEATURES_LOG.md#v010-cliques)
- Lines of position B, R, T with icon buttons, PC time per LOP (`⏱ hh:mm`, typed over by hand), fix where two or three cross (methods 1-9), drawn on the chart (0.5.0: transferred LOPs dashed) · `src/core/lop.cpp`, `LopPanel::AddLopButtons`, `lop_pi::OnLopAdd`, `lop_pi::LopTap`, `lop_pi::DrawLops` · [0.2.0, lines of position](FEATURES_LOG.md#v020-ldp)
- **Fix**: the fix recorded as a chart mark (OpenCPN's **circle** mark since 0.2.5, `HHMM` shown), with Override GPS on or off; with it on, own ship and DR start from the fix (0.4.0: snapped near-danger vertex when selected, 2–3 LOPs in description; 0.5.0: running fix and interval in description) · `lop_pi::OnFix`, `lop_pi::RecordFixMark`, `lop_pi::StartAtFix`, `lop::FixMarkSvg` · [0.2.1, fix as a mark](FEATURES_LOG.md#v021-marca)
- **B**, **R**, **T**, **Fix** as NavTools tiles (rounded frame, icon, caption under; 48 DIP desktop, toolbar-icon size on Android; 0.2.3: hover/press on the edge, width from the real client width; 0.3.4: no focus on touch, widen on rotation) · `LopIconButton`, `LopPanel::FitTouchWidths`, `LopPanel::KeepInsideWorkArea`, `src/core/icon_button_layout.h` · [0.2.2, LOP tiles](FEATURES_LOG.md#v022-blocos)
- Current from the fix (set, drift, run) with **Use** into Set and Drift; GPS → fix distance and bearing with Override off · `lop::CurrentFromFix` (`src/core/current_fix.cpp`), `lop_pi::CaptureCurrent`, `lop_pi::CaptureGpsCheck`, `LopPanel::UseCurrent` · [0.3.0, current from the fix](FEATURES_LOG.md#v030-corrente)
- Three-LOP fixes (methods 8–9), triangle of uncertainty (centroid default, **Danger** vertex pick, `> 0.5 NM` warning), and fastest-changing-LOP fix time · `lop::NearestTriangleVertex` (`src/core/lop.cpp`), `lop_pi::FixGroundVector`, `lop_pi::OnDangerToggle`, `lop_pi::DangerTap`, `lop_pi::EffectiveFixAt`, `LopPanel::ToggleDanger` · [0.4.0, three-LOP fixes](FEATURES_LOG.md#v040-tres-ldp)
- Running fixes (methods 10–11): earlier LOPs moved along the ship's run to the latest LOP time, dashed on the chart, with the `> 30 min` warning (0.5.1: a speed typed late applies to the whole interval; 0.5.2: the run shown in the panel) · `lop::MotionLog`, `lop::TransferLops` (`src/core/running_fix.cpp`), `lop::DashPolyline` (`src/core/dash_line.cpp`), `lop_pi::RecordMotion`, `lop_pi::UpdateFix` · [0.5.0, running fixes](FEATURES_LOG.md#v050-transportada)
