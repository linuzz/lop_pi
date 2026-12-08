#pragma once

// Tradução no padrão dos plugins OpenCPN. A fonte no código é inglês.
// AddLocaleCatalog carrega opencpn-lop_pi, e o .mo de pt_BR (também
// instalado como pt) devolve o português quando o OpenCPN está nesse idioma.
// Sem catálogo, ou em qualquer outro idioma, o texto fica em inglês.
//
// O literal entra por wxString::FromUTF8, o mesmo caminho dos textos da
// janela no Windows. O catálogo declara charset UTF-8.

#include <wx/intl.h>
#include <wx/string.h>

#ifdef _
#undef _
#endif

inline constexpr char kLopCatalog[] = "opencpn-lop_pi";

inline wxString _(const char* text) {
    return wxGetTranslation(wxString::FromUTF8(text ? text : ""));
}
