#include "lop_pi.h"

#include "toolbar_icon.h"

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/image.h>

#include "lop_i18n.h"

#include <string>

namespace {

struct ToolbarPalette {
    const char* infix;
    const char* plate;
    const char* glyph;
    const char* rollover;
    const char* toggled_plate;
    const char* toggled_glyph;
};

ToolbarPalette PaletteFor(PI_ColorScheme scheme) {
    switch (scheme) {
        case PI_GLOBAL_COLOR_SCHEME_DUSK:
            return {"dusk_", "#191919", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
        case PI_GLOBAL_COLOR_SCHEME_NIGHT:
            return {"night_", "#141414", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
        case PI_GLOBAL_COLOR_SCHEME_RGB:
        case PI_GLOBAL_COLOR_SCHEME_DAY:
        case PI_N_COLOR_SCHEMES:
        default:
            return {"", "#282828", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
    }
}

// OpenCPN caches the PNG of LoadSVG by file path only. The version and the
// scheme go into the name so a new drawing or scheme never reuses a stale PNG
// (lesson from NavTools 1.0.7).
wxString ToolbarSvgFile(const char* state) {
    return wxString::FromUTF8("lop_") + wxString::FromUTF8(LOP_VERSION) + "_" + wxString::FromUTF8(state) + ".svg";
}

wxString WriteToolbarSvg(const wxString& file_name, const char* plate, const char* glyph) {
    wxFileName file(wxFileName::GetTempDir(), file_name);
    wxFile output(file.GetFullPath(), wxFile::write);
    if (output.IsOpened()) {
        const std::string svg = lop::LopIconSvg(plate, glyph);
        output.Write(wxString::FromUTF8(svg.c_str(), svg.size()));
        output.Close();
    }
    return file.GetFullPath();
}

struct ToolbarSvgSet {
    wxString normal;
    wxString rollover;
    wxString toggled;
};

ToolbarSvgSet WriteToolbarIcons(PI_ColorScheme scheme) {
    const ToolbarPalette palette = PaletteFor(scheme);
    const std::string normal_state = std::string(palette.infix) + "normal";
    const std::string rollover_state = std::string(palette.infix) + "rollover";
    const std::string toggled_state = std::string(palette.infix) + "toggled";
    ToolbarSvgSet files;
    files.normal = WriteToolbarSvg(ToolbarSvgFile(normal_state.c_str()), palette.plate, palette.glyph);
    files.rollover = WriteToolbarSvg(ToolbarSvgFile(rollover_state.c_str()), palette.plate, palette.rollover);
    files.toggled =
        WriteToolbarSvg(ToolbarSvgFile(toggled_state.c_str()), palette.toggled_plate, palette.toggled_glyph);
    return files;
}

bool ToolbarIconsReady(const ToolbarSvgSet& files) {
    return !files.normal.empty() && wxFileName::FileExists(files.normal) && wxFileName::FileExists(files.rollover) &&
           wxFileName::FileExists(files.toggled);
}

#if defined(__WXMSW__)
#define LOP_EXPORT __declspec(dllexport)
#else
#define LOP_EXPORT __attribute__((visibility("default")))
#endif

}  // namespace

extern "C" LOP_EXPORT opencpn_plugin* create_pi(void* plugin_manager) { return new lop_pi(plugin_manager); }

extern "C" LOP_EXPORT void destroy_pi(opencpn_plugin* plugin) { delete plugin; }

lop_pi::lop_pi(void* plugin_manager) : opencpn_plugin_118(plugin_manager) { EnsureLocaleCatalog(); }

lop_pi::~lop_pi() = default;

int lop_pi::Init() {
    EnsureLocaleCatalog();
    m_tool_id = InstallToolbarTool();
    return WANTS_CONFIG | INSTALLS_TOOLBAR_TOOL;
}

bool lop_pi::DeInit() {
    if (m_tool_id >= 0) {
        RemovePlugInTool(m_tool_id);
        m_tool_id = -1;
    }
    return true;
}

int lop_pi::GetAPIVersionMajor() { return 1; }
int lop_pi::GetAPIVersionMinor() { return 18; }
int lop_pi::GetPlugInVersionMajor() { return 0; }
int lop_pi::GetPlugInVersionMinor() { return 1; }
int lop_pi::GetPlugInVersionPatch() { return 0; }
int lop_pi::GetPlugInVersionPost() { return 0; }
const char* lop_pi::GetPlugInVersionPre() { return ""; }
const char* lop_pi::GetPlugInVersionBuild() { return ""; }

// The Plugin Manager list shows this 32 px bitmap: the normal toolbar icon,
// drawn from the same shapes as the SVG.
wxBitmap* lop_pi::GetPlugInBitmap() {
    static wxBitmap* bitmap = nullptr;
    if (!bitmap) {
        // 4x4 supersampling of the glyph on the #282828 plate, glyph #B4B4B4.
        wxImage image(32, 32);
        unsigned char* rgb = image.GetData();
        for (int row = 0; row < 32; ++row) {
            for (int col = 0; col < 32; ++col) {
                int hits = 0;
                for (int sy = 0; sy < 4; ++sy) {
                    for (int sx = 0; sx < 4; ++sx) {
                        hits += lop::LopGlyphCovers(col + (sx + 0.5) / 4.0, row + (sy + 0.5) / 4.0) ? 1 : 0;
                    }
                }
                const unsigned char value = static_cast<unsigned char>(0x28 + (0xB4 - 0x28) * hits / 16);
                unsigned char* px = rgb + (row * 32 + col) * 3;
                px[0] = px[1] = px[2] = value;
            }
        }
        bitmap = new wxBitmap(image);
    }
    return bitmap;
}

wxString lop_pi::GetCommonName() { return _("LOP"); }

wxString lop_pi::GetShortDescription() { return _("Lines of position and dead reckoning for own ship"); }

wxString lop_pi::GetLongDescription() {
    wxString text = _(
        "Dead-reckons own ship by hand from the GPS position, a point tapped on the chart or a typed latitude and "
        "longitude, with heading (typed or from the heading sensor), speed through water and set and drift.\n\n"
        "The real GPS stays the default. Own ship follows the plugin only while Override GPS is checked, and a yellow "
        "border stays around the chart while it is.\n\n");
    wxString version = _("Version %s. OpenCPN API 1.18. On Windows, the DLL is Win32 for official OpenCPN 5.12.");
    version.Replace("%s", wxString::FromUTF8(LOP_VERSION));
    text += version;
    return text;
}

int lop_pi::GetToolbarToolCount() { return 1; }

void lop_pi::OnToolbarToolCallback(int) {}

void lop_pi::SetColorScheme(PI_ColorScheme scheme) {
    m_scheme = scheme;
    if (m_tool_id > 0) {
        const ToolbarSvgSet icons = WriteToolbarIcons(scheme);
        if (ToolbarIconsReady(icons)) {
            SetToolbarToolBitmapsSVG(m_tool_id, icons.normal, icons.rollover, icons.toggled);
        }
    }
}

void lop_pi::EnsureLocaleCatalog() {
    if (m_locale_ready) {
        return;
    }
    m_locale_ready = AddLocaleCatalog(wxString::FromUTF8(kLopCatalog));
}

int lop_pi::InstallToolbarTool() {
    const ToolbarSvgSet icons = WriteToolbarIcons(m_scheme);
    const wxString tip = _("LOP");
    const wxString help = _("Opens the dead reckoning and Override GPS panel");
    int tool_id = -1;
    if (ToolbarIconsReady(icons)) {
        tool_id = InsertPlugInToolSVG(tip, icons.normal, icons.rollover, icons.toggled, wxITEM_CHECK, tip, help,
                                      nullptr, -1, 0, this);
    }
    if (tool_id <= 0) {
        wxBitmap* bitmap = GetPlugInBitmap();
        tool_id = InsertPlugInTool(tip, bitmap, bitmap, wxITEM_CHECK, tip, help, nullptr, -1, 0, this);
    }
    return tool_id;
}
