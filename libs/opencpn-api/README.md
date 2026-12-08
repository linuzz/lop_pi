# OpenCPN plugin API 1.18

Copied unchanged from [OpenCPN/opencpn-libs](https://github.com/OpenCPN/opencpn-libs),
folder `api-18`, commit `41b0bfdbfef15ccbd9b59a4169a73d2a57710645`:

- `ocpn_plugin.h` — the plugin header of API 1.18.
- `msvc-wx32/opencpn.lib` — Win32 import library for `opencpn.exe` (OpenCPN 5.12 official build).

`UpdateAndApplyPriorityMaps` is not in API 1.18 (it appears in OpenCPN 5.12's
header). `src/priority_override.cpp` resolves it at run time and disables
Override GPS when the running OpenCPN does not export it.
