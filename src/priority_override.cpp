#include "priority_override.h"

#include "ocpn_headers.h"
#include "priority_maps.h"

#include <wx/fileconf.h>
#include <wx/log.h>

#if defined(__WXMSW__)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wx/msw/winundef.h>
#else
#include <dlfcn.h>
#endif

namespace lop {
namespace {

using ApplyMapsFn = void (*)(std::vector<std::string>);

// UpdateAndApplyPriorityMaps is declared in OpenCPN 5.12's ocpn_plugin.h but
// not in API 1.18, and opencpn.lib 1.18 has no import for it. It is looked up
// in the running OpenCPN by its mangled name: MSVC on Windows, Itanium C++
// ABI with libstdc++ (Linux, Flatpak) or libc++ (Android NDK) elsewhere.
ApplyMapsFn FindApplyMaps() {
    static bool searched = false;
    static ApplyMapsFn found = nullptr;
    if (searched) {
        return found;
    }
    searched = true;
#if defined(__WXMSW__)
    const char* const name =
        "?UpdateAndApplyPriorityMaps@@YAXV?$vector@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@V?$"
        "allocator@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@2@@std@@@Z";
    if (HMODULE host = GetModuleHandleW(nullptr)) {
        found = reinterpret_cast<ApplyMapsFn>(reinterpret_cast<void*>(GetProcAddress(host, name)));
    }
#else
    const char* const names[] = {
        "_Z26UpdateAndApplyPriorityMapsSt6vectorINSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEESaIS5_EE",
        "_Z26UpdateAndApplyPriorityMapsNSt6__ndk16vectorINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS4_"
        "IS6_EEEE",
    };
    // Android: OpenCPN lives in libgorp.so, loaded by the JVM outside the
    // global symbol scope, so it is searched by handle first.
    // RTLD_DEFAULT is a null pointer on glibc, so the handles are not
    // filtered for null; a missing libgorp.so is simply skipped.
    void* gorp = dlopen("libgorp.so", RTLD_NOW | RTLD_NOLOAD);
    for (int pass = gorp ? 0 : 1; pass < 2; ++pass) {
        void* handle = pass == 0 ? gorp : RTLD_DEFAULT;
        for (const char* name : names) {
            if (void* symbol = dlsym(handle, name)) {
                found = reinterpret_cast<ApplyMapsFn>(symbol);
                break;
            }
        }
        if (found) {
            break;
        }
    }
#endif
    wxLogMessage("lop_pi: UpdateAndApplyPriorityMaps %s", found ? "found" : "missing; Override GPS disabled");
    return found;
}

constexpr const char* kConfigPath = "/PlugIns/lop_pi/SavedPriority";

}  // namespace

bool PriorityOverride::Available() { return FindApplyMaps() != nullptr; }

bool PriorityOverride::Apply(const std::vector<std::string>& maps) {
    const ApplyMapsFn apply = FindApplyMaps();
    if (!apply || maps.size() < static_cast<size_t>(kPriorityMapCount)) {
        return false;
    }
    apply(maps);
    return true;
}

std::vector<std::string> PriorityOverride::ReadSaved(wxFileConfig* config) {
    std::vector<std::string> maps;
    if (!config) {
        return maps;
    }
    config->SetPath(kConfigPath);
    long count = 0;
    if (!config->Read("Count", &count) || count != kPriorityMapCount) {
        return maps;
    }
    for (int i = 0; i < kPriorityMapCount; ++i) {
        wxString value;
        config->Read(wxString::Format("Map%d", i), &value);
        maps.push_back(value.ToStdString());
    }
    return maps;
}

void PriorityOverride::WriteSaved(wxFileConfig* config, const std::vector<std::string>& maps) {
    if (!config) {
        return;
    }
    if (maps.empty()) {
        config->DeleteGroup(kConfigPath);
    } else {
        config->SetPath(kConfigPath);
        config->Write("Count", static_cast<long>(maps.size()));
        for (size_t i = 0; i < maps.size(); ++i) {
            config->Write(wxString::Format("Map%d", static_cast<int>(i)), wxString(maps[i].c_str()));
        }
    }
    config->Flush();
}

bool PriorityOverride::Engage(wxFileConfig* config) {
    if (m_engaged) {
        return true;
    }
    if (!Available()) {
        return false;
    }
    std::vector<std::string> current = GetPriorityMaps();
    if (current.size() < static_cast<size_t>(kPriorityMapCount)) {
        current.resize(kPriorityMapCount);
    }
    // Save before touching OpenCPN: if it dies now, Recover puts these back.
    WriteSaved(config, current);
    if (!Apply(LiftPluginSources(current))) {
        WriteSaved(config, {});
        return false;
    }
    m_saved = current;
    m_engaged = true;
    return true;
}

void PriorityOverride::Release(wxFileConfig* config) {
    if (!m_engaged) {
        return;
    }
    m_engaged = false;
    Apply(m_saved);
    m_saved.clear();
    WriteSaved(config, {});
}

void PriorityOverride::Recover(wxFileConfig* config) {
    m_engaged = false;
    m_saved.clear();
    const std::vector<std::string> saved = ReadSaved(config);
    if (!saved.empty()) {
        wxLogMessage("lop_pi: Override GPS was on at the last exit; restoring the comm priorities");
        Apply(saved);
        WriteSaved(config, {});
        return;
    }
    // Saved maps lost but the plugin still on top: take its keys out.
    const std::vector<std::string> current = GetPriorityMaps();
    if (PluginSourcesOnTop(current)) {
        wxLogMessage("lop_pi: plugin source still first in the comm priorities; removing it");
        Apply(DropPluginSources(current));
    }
}

}  // namespace lop
