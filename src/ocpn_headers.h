#pragma once

// O header oficial marca DECL_EXP como dllexport. No plugin do Windows os
// símbolos do OpenCPN são importados de opencpn.exe; create_pi continua
// exportado à parte, em lop_pi.cpp.

// O gcc da runtime Flatpak 25.08 não inclui <cstdint> por baixo do wx.
// ocpn_plugin.h usa uint64_t e uint8_t.
#include <cstdint>
#include <wx/list.h>

#if defined(__WXMSW__)
#ifdef DECL_EXP
#undef DECL_EXP
#endif
#define DECL_EXP __declspec(dllimport)
#endif

#include "ocpn_plugin.h"
