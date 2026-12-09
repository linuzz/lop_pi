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
request; `catalog`, the plugin catalog.

## Install from the plugin catalog

Fixed catalog URL (`main` and the open PRs, on the four targets):

```
https://github.com/linuzz/lop_pi/releases/download/catalog/ocpn-plugins.xml
```

1. **Options → Plugins → Settings…**, **Plugin Catalog** box.
2. Under **Select plugin catalog**, choose **custom**, paste the URL and
   tap **Done**.
3. Tap **Update plugin catalog: custom**.
4. Choose **LOP** and **Install** (or **Update**).

On Windows, **Settings…** only opens in expert mode: add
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
- **Set and drift:** typed set and drift; they add to the ship's vector
  (Miguens Vol. I, current triangle).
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
  the last two LOPs cross; of two crossings, the one nearest the DR position
  (else the GPS) is taken. The line under the buttons says what to tap
  next, where the fix is, or why there is none.
- Each LOP row shows its time, `⏱ hh:mm` from the PC clock; tap it and type
  `hh:mm` to change it. **×** removes the LOP.
- **Fix** (`⌖`): records the fix as a chart mark, OpenCPN's **circle** mark, named
  with the fix time (`HHMM`, always shown), with its LOPs in the
  description. The fix time is the latest LOP time: take the slowest-changing
  LOPs first (Miguens Vol. I p. 141). With **Override GPS** checked, own ship
  also goes to the fix and DR runs on from it; with it off, own ship stays
  on the GPS. Marks are edited or deleted in the Route & Mark Manager.
- Actions with **Override GPS** checked (digits not counted): two bearings
  6 (toolbar, **B**, object, **B**, object, **Fix**); bearing and range of
  one object 5 (toolbar, **B**, object, **R**, **Fix**).
- LOPs are cleared when the panel closes.

While **Override GPS** is checked, a yellow frame and the label
**GPS OVERRIDDEN** stay on every chart, and OpenCPN receives the checked
position as estimated (or manual, for a stationary point). To do this the
plugin puts its source at the top of OpenCPN's position and speed
priorities (**Options → Connections → Priorities**) and saves the previous
priorities; they come back when you uncheck, when OpenCPN closes and, after
a crash, at the next start. When the priority changes, OpenCPN shows its
own warning. **Override GPS** always starts unchecked.

Limitations of this version: set and drift is not calculated from observed
positions yet (next version); with **Override GPS** active, **Start from GPS** is
disabled (OpenCPN only hands the plugin the position it sent itself);
another plugin that also sends RMC through `PushNMEABuffer` shares the same
`virtual` source.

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
cmake/, ci/          packaging, tarball checks, catalog
libs/opencpn-api/    ocpn_plugin.h and Win32 opencpn.lib of the official API 1.18
po/pt_BR.po          translation (also installed as pt)
FEATURES_MAP.md      protected functions (map); detail in FEATURES_LOG.md
```

## License

GPL-2.0-or-later, the same as OpenCPN. See `LICENSE`. The header
`libs/opencpn-api/ocpn_plugin.h` and `opencpn.lib` come from the OpenCPN
project ([opencpn-libs](https://github.com/OpenCPN/opencpn-libs), `api-18`).
