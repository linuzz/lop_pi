#pragma once

#include "ocpn_headers.h"

class lop_pi : public opencpn_plugin_118 {
public:
    explicit lop_pi(void* plugin_manager);
    ~lop_pi() override;

    int Init() override;
    bool DeInit() override;

    int GetAPIVersionMajor() override;
    int GetAPIVersionMinor() override;
    int GetPlugInVersionMajor() override;
    int GetPlugInVersionMinor() override;
    int GetPlugInVersionPatch() override;
    int GetPlugInVersionPost() override;
    const char* GetPlugInVersionPre() override;
    const char* GetPlugInVersionBuild() override;

    wxBitmap* GetPlugInBitmap() override;
    wxString GetCommonName() override;
    wxString GetShortDescription() override;
    wxString GetLongDescription() override;
    int GetToolbarToolCount() override;
    void OnToolbarToolCallback(int id) override;
    void SetColorScheme(PI_ColorScheme scheme) override;

private:
    void EnsureLocaleCatalog();
    int InstallToolbarTool();

    bool m_locale_ready = false;
    int m_tool_id = -1;
    PI_ColorScheme m_scheme = PI_GLOBAL_COLOR_SCHEME_DAY;
};
