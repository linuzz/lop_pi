# Changelog

Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/); versions:
[SemVer](https://semver.org/).

## [Unreleased]

## [0.5.2] - 2026-12-15

### Changed

- **Running fix:** the panel also shows the ship's run used for the fix
  (`Δt 12 min, run 0.20 NM`), so a run that is too short is easy to see.

### Fixed

- **Running fix mark:** its description was saved empty on Windows, because of
  the `Δ` character. It now reads `Running fix (LOP, 18 min): ...`.

## [0.5.1] - 2026-12-15

### Fixed

- **Running fix:** with DR on and no speed, a speed typed after the LOPs now
  gives the fix. The plugin uses it for the whole interval between the LOPs.

## [0.5.0] - 2026-12-15

### Added

- **Running fix, same or different objects (methods 10–11):** when the LOPs
  used are 2 min or more apart, or two bearings to the same object have
  different times, each earlier LOP is moved along the ship's run to the time
  of the latest one. Works for bearings, transits and ranges, with two or
  three LOPs.
- The run follows the DR legs across changes of heading, speed, set and
  drift; without DR it uses the motion in force now (or the GPS COG and SOG).
- Transferred LOPs are drawn dashed beside the solid originals, on DC, OpenGL
  and Android OpenGL ES 2.
- The panel shows the interval (`Δt`), warns above 30 min
  (`Interval > 30 min — low accuracy`) and asks for a speed when the run is
  not known. The **Fix** mark's description names a running fix.

### Changed

- Editing a LOP time, the heading, the speed, the set or the drift redoes the
  fix and redraws the chart at once.

## [0.4.1] - 2026-12-15

### Fixed

- Desktop (`LopPanel`): resize `m_scroll` on relayout, align scroll height to
  the scroll unit, clamp to the display work area, and add vertical scrollbar
  width so controls (`Fix`, `×`, `Danger`, and value/time fields) are not
  cropped when the scrollbar appears.

## [0.4.0] - 2026-12-15

### Added

- **Method 8 (three-LOP fix and triangle of uncertainty):** solves the last
  three ready LOPs, plots the triangle edges and vertices on DC, OpenGL, and
  Android OpenGL ES 2 overlays, defaults the fix to the centroid, warns
  `"Large triangle — re-fix"` above `0.5 NM` (and on sharp cuts `< 30°`),
  and records all 3 LOPs in the `Fix` mark description.
- **Near-danger vertex pick:** when a triangle exists, a touch-safe **Danger**
  button lets the navigator tap a danger on the chart to snap the fix to
  the closest vertex (and **Centre** returns to the centroid).
- **Method 9 (three-range fix):** extends two-range circle intersections to
  three ranges by choosing the minimum-diameter cluster (with EP tie-break),
  resolving two-circle ambiguity even when EP is closer to the false crossing.
- **Fastest-changing-LOP fix time:** for simultaneous fixes when `SOG > 0`,
  sets fix time to the LOP with largest perpendicular shift speed
  (`V |sin(B - C)|` for bearings/transits, `V |cos(B - C)|` for ranges),
  falling back to the latest LOP time when stationary or tied.

## [0.3.5] - 2026-12-11

### Added

- Android: smooth 1:1 finger-swipe scrolling inside the panel with finer
  vertical scroll units, blocking accidental taps, toggles, and keyboard open
  on drag release.

### Fixed

- Android: recompose visible status labels (such as `DR position:`) silently
  after unchanged-height text updates without per-second relayouts or
  `opencpn.log` spam.

## [0.3.4] - 2026-12-11

### Changed

- The plugin catalog moved to the shared repo
  [opencpn-plugin-catalog](https://github.com/linuzz/opencpn-plugin-catalog).
  New URL:
  `https://github.com/linuzz/opencpn-plugin-catalog/releases/download/catalog/ocpn-plugins.xml`.
  CI sends a `repository_dispatch` to it after each release.

### Fixed

- Android: apply `Qt::NoFocus` to all non-text controls inside the scroll panel
  (buttons, checkboxes, **B**/**R**/**T**/**Fix** tiles, and dynamic LOP `×`
  buttons) and block `wxEVT_CHILD_FOCUS` auto-scroll for non-text children,
  preventing focus-scroll jumps and crashes on bottom-edge taps.
- Android: stop per-second DR relayouts when status label wrapped height does
  not change (`m_position`, `m_source`, and `m_heading` expand horizontally and
  refresh directly).
- Android: step scroll-bar line arrows (~1/4 viewport, at least 2 units) and
  clamp page and ▲/▼ button scroll steps (~4/5 viewport) to `[0, max_y]`,
  preserve scroll offset across relayouts, reserve scroll-bar width after
  rebuilding LOP rows, and widen wrap width with hysteresis on landscape
  rotation.
- Guard `PrepareField()` deferred text selection with `wxWeakRef<wxTextCtrl>`
  so removing a LOP row right after tapping its field cannot crash.

### Removed

- The own catalog: the `catalog` job and release, `ci/make_catalog.py` and its
  test. A `pr-cleanup` job still deletes `pr-<N>` pre-releases of closed PRs.
- Temporary 0.3.2–0.3.3 **Use** diagnostics (`PressWatch` and
  `use row offered` log); `lop touch` tap, value, scroll, and repaint logs stay
  active in 0.3.4.

## [0.3.3] - 2026-12-09

### Fixed

- Android: **Use** takes no keyboard focus, so a tap on it no longer makes
  the panel scroll in the middle of the tap (0.3.2 still crashed on **Use**).
  The `lop touch` log also records focus and tooltip events on **Use**.

## [0.3.2] - 2026-12-09

### Fixed

- Android: OpenCPN crashed on a tap on **Use**. **Use** now does its work
  after the tap's own event; the `lop touch` log records the tap as Qt
  receives it and where **Use** sits (diagnostic).

## [0.3.1] - 2026-12-09

### Changed

- Current from the fix: offered after a DR run of 2 min, not 10 min, for
  faster checks. README gives the error a short run brings.

## [0.3.0] - 2026-12-09

### Added

- Current from the fix: after **Fix**, the panel shows the set, drift and
  run the fix reveals against the EP; **Use** puts them in Set and Drift.
  Not offered for runs under 10 min, drift over 10 kn or a fix outside the
  DR run.
- GPS check: with **Override GPS** off, a fix also shows the distance and
  bearing from the GPS position to the fix.
- README: "Chart marks" section (INT 1 and MSC.1/Circ.1609 have no symbol
  for a plotted fix, EP, DR or LOP).

### Fixed

- README menu names now match OpenCPN 5.12.4: **Settings...**, **Update
  Plugin Catalog: custom**, **Install...**, **Adjust Nav data
  priorities...**.

## [0.2.6] - 2026-12-09

### Fixed

- Android: a bearing or range typed in a LOP row is no longer lost. wx
  faked the grey hint ("bearing °") on Android and hid the typed digits
  from the plugin; the LOP, Lat and Lon fields now use Qt's own hint.
- The remove button of a LOP row shows × and is square on touch; Android
  drew ✕ as an empty box.

## [0.2.5] - 2026-12-08

### Fixed

- Android: the scroll bar's width is kept free on the right of the panel.
  wxQt laid the content out across the bar (1078 px for a 934 px view), so
  **Set here** and the **Fix** tile still ran under it in 0.2.4.
- Android: a bearing or range typed in a LOP row reaches the plugin even
  while the keyboard still holds the digits as uncommitted text (the field
  showed them, its value stayed empty). Keyboard predictions are off for
  number fields.

### Changed

- The fix mark uses OpenCPN's own **circle** mark icon instead of the
  plugin's dot-in-a-circle symbol.

## [0.2.4] - 2026-12-08

### Fixed

- Android: the panel's width beside the scroll bar is measured through Qt
  (scroll area less its bar) and checked again whenever the panel is
  resized. In 0.2.3 **Set here** and the **Fix** tile still ran under the
  bar. The measured widths are written to `opencpn.log`.

## [0.2.3] - 2026-12-08

### Fixed

- Android: a bearing or range typed after tapping the object on the chart
  was lost when the keyboard closed. The keyboard's pending text is now
  committed before the value is read. Each LOP row's text and applied value
  are written to `opencpn.log`.
- Android: the **Fix** tile, the right part of **Set here** and each LOP
  row's remove button no longer run under the scroll bar. The width comes
  from the panel's real room beside the bar.
- Desktop: the **B**, **R**, **T** and **Fix** tiles show hover and press.
  The frame's edge lights up, and a pressed icon darkens.

## [0.2.2] - 2026-12-08

### Changed

- **B**, **R**, **T** and **Fix** are NavTools-style tiles: a rounded frame
  filled by the icon, the caption under it; 48 DIP on desktop, the size of
  OpenCPN's toolbar icons on Android. They follow day, dusk and night.
- Android: the tiles and **Start from GPS** / **Set here** fit the panel
  width; nothing runs under the scroll bar at 360 dp.

## [0.2.1] - 2026-12-08

### Changed

- **Ship** is now **Fix** (`⌖`), enabled whenever there is a fix. Each tap
  records the fix as a permanent chart mark: a dot in a circle, named with
  the fix time as `HHMM` (always shown) and described by its LOPs. With
  **Override GPS** checked, own ship also goes to the fix and DR runs on
  from it; with it off, own ship stays on the GPS.

## [0.2.0] - 2026-12-08

### Added

- Lines of position: **B** (bearing), **R** (range) and **T** (transit)
  buttons; tap the object on the chart, type the value. A fix appears where
  two LOPs cross (methods 1-7, Miguens Vol. I pp. 122-127).
- Each LOP takes the PC time, shown as `⏱ hh:mm`; tap it to type a time.
- LOPs, tapped objects and the fix are drawn on the chart, with
  **Override GPS** on or off.
- **Ship**: own ship to the fix, and DR starts from it. Only while
  **Override GPS** is checked; the plugin never checks it.

### Changed

- The armed **Set here** label is "Tap chart" (was clipped on phones).

## [0.1.2] - 2026-12-08

### Changed

- Plugin summary and description in the catalog are in English, without
  accents that Plugin Manager showed garbled.

### Fixed

- OpenCPN no longer closes when the plugin is updated: the panel is
  destroyed immediately on unload.
- Android: each typed digit shows up right away.

## [0.1.1] - 2026-12-08

### Changed

- Standard **LOP** icon from IMO MSC.1/Circ.1609 on the toolbar, in the
  NavTools colours; the button stays checked while the panel is open.
- Typed heading, speed and set and drift apply on Enter, on leaving the
  field or on closing the keyboard, not on every keystroke; the first tap on
  a field selects the text.

### Fixed

- Panel on Android: forced redraw after every tap, change and scroll, and
  ▲ ▼ scroll buttons, as in NavTools; the **Override GPS** box is no longer
  stale until the panel is reopened; status lines wrapped to the panel
  width.
- Lat and Lon show the starting point of the estimated position.

## [0.1.0] - 2026-12-08

### Added

- Skeleton of the `lop_pi` 0.1.0 plugin from NavTools: CMake, CI with the
  four targets (Win32, Ubuntu, Flatpak, Android arm64), releases, own plugin
  catalog, **LOP** toolbar icon with the NavTools brand.
- Dead reckoning from the GPS, from a point tapped on the chart or from typed
  coordinates, with heading (sensor or typed), speed through water and set
  and drift.
- Optional **Override GPS**: the own ship follows the plugin only while
  checked; the GPS priority comes back on uncheck, on unload and after a
  crash.
- Yellow border and **GPS OVERRIDDEN** label on every chart while active.
- Panel with **Start from GPS**, **Set here** and heading, speed and set and
  drift fields; pt_BR translation.
