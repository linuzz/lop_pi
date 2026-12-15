# LOP (`lop_pi`)

[OpenCPN](https://opencpn.org) plugin to place your own ship by hand:
dead reckoning from the GPS, from a point tapped on the chart or from typed
coordinates, with heading, speed through water and set and drift. Lines of
position (bearings, distances, transits) arrive in the next cycles.

The real GPS is always the default. The own ship follows the plugin only
while **Override GPS** is checked, and a yellow border stays around the
chart meanwhile.

Targets: official OpenCPN 5.12.4 Win32, Ubuntu 24.04, Flatpak (25.08) and
Android arm64 (OpenCPN 5.14). Plugin API 1.18. Same brand, CI and catalog
as [NavTools](https://github.com/linuzz/rullercompass_pi).

## Download

[Releases](https://github.com/linuzz/lop_pi/releases) tab:

- `lop_pi.dll` and `lop_pi-*_msvc-wx32-10-x86.tar.gz` — Windows Win32
- `lop_pi-*_ubuntu-x86_64-24.04-x86_64.tar.gz` — Ubuntu 24.04
- `lop_pi-*_flatpak-x86_64-25.08-x86_64.tar.gz` — Flatpak
- `lop_pi-*_android-arm64-16-arm64.tar.gz` — Android arm64

`latest` carries the build of `main`; `pr-<N>`, the builds of an open pull
request.

## Install from the plugin catalog

LOP is in the shared catalog
[opencpn-plugin-catalog](https://github.com/linuzz/opencpn-plugin-catalog),
with NavTools and the other plugins of linuzz. Fixed catalog URL (`main` and
the open PRs, on the four targets):

```
https://github.com/linuzz/opencpn-plugin-catalog/releases/download/catalog/ocpn-plugins.xml
```

The old URL (`.../lop_pi/releases/download/catalog/...`) is gone: replace it
with the new one on each device.

1. **Options → Plugins → Settings...**, **Plugin Catalog** box.
2. Under **Select plugin catalog**, choose **custom**, paste the URL and
   tap **Done**.
3. Tap **Update Plugin Catalog: custom**.
4. Choose **LOP** and **Install...** (or **Update** / **Update to <version>**).

On Windows, **Settings...** only opens in expert mode: add
`CatalogExpert=1` under `[PlugIns]` in `C:\ProgramData\opencpn\opencpn.ini`
(OpenCPN closed, editor as administrator). The custom catalog hides the
official plugins; switch back to **master** to see them. Details and
Android cases: the NavTools README, section on installing from the plugin
catalog (the same mechanism).

## How to use

The **LOP** toolbar button opens the panel. The button stays checked while
**Override GPS** is active.

- **Start from GPS** (3 actions): toolbar button, type the speed through
  water, check **Override GPS**. With no starting point, the estimated
  position starts from the last GPS position.
- **Point on the chart** (4 actions): toolbar button, **Set here**, tap the
  chart, check **Override GPS**.
- **Typed position:** latitude and longitude (`23 05.2 S`, `23°05,2'S`,
  `-23.0867`) and **Start at this position**.
- **Heading:** with **Heading from sensor** checked, the heading received by
  OpenCPN applies; without it for more than 5 s, the typed one applies, and
  the panel warns you.
- **Set and drift:** typed set and drift, or taken from a fix with **Use**
  (below); they add to the ship's vector (Miguens Vol. I, current
  triangle).
- Each new value starts a new leg. An invalid value turns red and the
  previous one stays in force. `.` and `,` are the same separator.

### Fixes from lines of position

The **B**, **R**, **T** and **Fix** tiles sit under **Start from GPS** and
**Set here**; hold the pointer on one for its full name.


- **B** (bearing): tap **B**, tap the object on the chart, type the true
  bearing from the ship to it.
- **R** (range): tap **R**, then the object (or keep the last one), type the
  range in NM.
- **T** (transit): tap **T**, then the two marks seen in line.
- Tapping the next button saves the LOP being typed. A fix appears where
  the last two or three ready LOPs cross (methods 4–9):
  - **Two LOPs:** of two crossings (a range with a bearing or another range),
    the one nearest the DR position (else the GPS, else the chart centre)
    wins.
  - **Three LOPs (bearings, ranges, or mixed):** solves pairwise crossings
    and selects the consistent cluster with the smallest triangle diameter
    (resolving two-range ambiguity even when EP is closer to the false
    crossing; EP breaks ties). When the three lines form a triangle of
    uncertainty, the default fix is its centroid, and triangles wider than
    `0.5 NM` show a non-blocking `"Large triangle — re-fix"` warning; sharp
    cuts under `30°` also warn.
  - **Vertex nearest danger:** when a triangle exists, **Danger** lets you
    tap a charted danger to snap the fix to the closest triangle vertex (tap
    **Centre** to return to the centroid).
- **Running fix** (methods 10–11, Miguens Vol. I PDF pp. 174–178): when the
  LOPs used are 2 min or more apart, or when two bearings to the same object
  (within 0.05 NM) have different times, the plugin moves each earlier LOP
  along the ship's run to the time of the latest one, then crosses them.
  - The line under the tiles reads `Running fix ... at 14:32 (Δt 18 min, run
    3.00 NM)`. `run` is the distance that the ship made between the LOPs; check
    it when the speed changed or was typed late.
    The fix time is the latest LOP time.
  - The chart keeps the original LOPs as solid lines and adds each
    transferred LOP as a dashed line in the same colour.
  - While DR runs, the run follows each change of heading, speed, set and
    drift, for the last 6 h. For any time without DR, the plugin uses the
    motion in force now: the heading, speed, set and drift in the panel, or
    the GPS COG and SOG when those give no speed and **Override GPS** is off.
    The history starts again when OpenCPN restarts.
  - `Interval > 30 min — low accuracy` is a warning only; **Fix** still works.
  - `Running fix needs speed (STW or GPS SOG)` means that the plugin knows no
    run for the ship. Type the speed to get the fix; the plugin then uses that
    motion for the whole interval between the LOPs.
- Each LOP row shows its time, `⏱ hh:mm` from the PC clock; tap it and type
  `hh:mm` to change it. **×** removes the LOP.
- **Fix** (`⌖`): records the fix as a chart mark, OpenCPN's **circle** mark, named
  with the fix time (`HHMM`, always shown), with all contributing LOPs in the
  description. When moving (`SOG > 0` from DR or fresh GPS), the fix time
  is the fastest-changing LOP (`V |sin(B - C)|` for bearings/transits,
  `V |cos(B - C)|` for ranges; Miguens Vol. I pp. 143–144); otherwise, the
  latest LOP time. A running fix always takes the latest LOP time, and its
  description starts with `Running fix (LOP, 18 min)`.
  With **Override GPS** checked, own ship also goes to the
  fix (or snapped near-danger vertex) and DR runs on from it; with it off,
  own ship stays on the GPS. Marks are edited or deleted in the Route & Mark
  Manager.
- **Current from the fix:** after **Fix**, a line such as
  `Current 123° 1.4 kn · 0 h 42 min` gives the current the fix reveals:
  the EP for the fix time (DR with the set and drift in force) compared with
  the fix, over the run since DR started (Miguens Vol. I pp. 135-136,
  159-165). It is the total current, so **Use** puts it in **Set** and
  **Drift** in place of the typed values, and DR uses it at once. Nothing
  changes without **Use**. Fix to current in DR: 2 taps (**Fix**, **Use**).
  In grey, without **Use**: a run under 2 min, a drift over 10 kn, or a
  fix time outside the DR run (with no DR running, the line says so).
  A short run makes the current sensitive to the fix's own error: a
  0.05 NM error over 2 min is 1.5 kn. Miguens advises fixes every 10 to
  30 min (Vol. I p. 136).
  If you changed set and drift during the run, the result assumes the value
  now in force held all along.
- **GPS check:** with **Override GPS** off and a GPS fix no older than 5 s,
  a fix also shows `GPS → fix 0.12 NM 045°`: the GPS position, taken back to
  the fix time by its COG and SOG (not taken back when the GPS sends none),
  to the fix. Hidden when the GPS is lost or **Override GPS** is on.
- Actions with **Override GPS** checked (digits not counted): two bearings
  6 (toolbar, **B**, object, **B**, object, **Fix**); bearing and range of
  one object 5 (toolbar, **B**, object, **R**, **Fix**).
- LOPs are cleared when the panel closes.

While **Override GPS** is checked, a yellow frame and the label
**GPS OVERRIDDEN** stay on every chart, and OpenCPN receives the checked
position as estimated (or manual, for a stationary point). To do this the
plugin puts its source at the top of OpenCPN's position and speed
priorities (**Options → Connections → Adjust Nav data priorities...**; the tab reads **Connect** on small screens) and saves the previous
priorities; they come back when you uncheck, when OpenCPN closes and, after
a crash, at the next start. When the priority changes, OpenCPN shows its
own warning. **Override GPS** always starts unchecked.

Limitations of this version: the current from a fix assumes the set and
drift now in force held over the whole run; with **Override GPS** active, **Start from GPS** is
disabled (OpenCPN only hands the plugin the position it sent itself);
another plugin that also sends RMC through `PushNMEABuffer` shares the same
`virtual` source.

### Chart marks

The fix is OpenCPN's **circle** mark named with its time, LOPs are plain
lines, and the panel shows the current as text, with no arrow on the chart.
No standard symbol exists to follow: INT 1 (Carta 12.000, 5th ed. 2022)
has none for a plotted fix, EP, DR or LOP (its nearest, B 7 and B 32-33 on
PDF pp. 11-12 and the current arrows H 40-43 on p. 30, are chart features),
and MSC.1/Circ.1609 only names "Line of Position / LOP" (Annex p. 19).
The fix is labelled with its time, not each LOP (Miguens Vol. I p. 126).

## Build and test

Linux:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
cmake --build build --target package_plugin
```

Windows Win32 (Visual Studio x86 prompt, wxWidgets 3.2.8 `vc14x_dll`):

```
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 -DwxWidgets_ROOT_DIR=%WXWIN% -DwxWidgets_LIB_DIR=%WXWIN%\lib\vc14x_dll
cmake --build build --config Release --target package_plugin
```

Android arm64: `bash ci/build-android-arm64.sh`. Flatpak:
`bash ci/build-flatpak-tarball.sh`. CI (`.github/workflows/build.yml`)
runs all four and the tests on every push and pull request.

Python tests, no build needed: `python -I tests/test_<name>.py`.

## Layout

```
src/lop_pi.*         plugin class: toolbar, OpenCPN callbacks
src/core/            wx-free code, tested by ctest
tests/               C++ (ctest) and Python tests
cmake/, ci/          packaging, tarball checks
libs/opencpn-api/    ocpn_plugin.h and Win32 opencpn.lib of the official API 1.18
po/pt_BR.po          translation (also installed as pt)
FEATURES_MAP.md      protected functions (map); detail in FEATURES_LOG.md
```

## License

GPL-2.0-or-later, the same as OpenCPN. See `LICENSE`. The header
`libs/opencpn-api/ocpn_plugin.h` and `opencpn.lib` come from the OpenCPN
project ([opencpn-libs](https://github.com/OpenCPN/opencpn-libs), `api-18`).
