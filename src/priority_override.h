#pragma once

#include <string>
#include <vector>

class wxFileConfig;

namespace lop {

// Lifts the plugin's NMEA source to the top of OpenCPN's position and
// velocity priorities while Override GPS is on, and puts the owner's maps
// back afterwards. The maps are saved in the plugin's config first, so a
// crash while Override is on is undone at the next start (Recover).
class PriorityOverride {
public:
    // OpenCPN exports UpdateAndApplyPriorityMaps (5.12 and later). Without
    // it a live GPS would always beat the plugin, so Override stays off.
    static bool Available();

    bool Engage(wxFileConfig* config);
    void Release(wxFileConfig* config);
    // At Init: maps saved by an Override that never ended are applied again.
    void Recover(wxFileConfig* config);
    bool engaged() const { return m_engaged; }

private:
    static bool Apply(const std::vector<std::string>& maps);
    static std::vector<std::string> ReadSaved(wxFileConfig* config);
    static void WriteSaved(wxFileConfig* config, const std::vector<std::string>& maps);

    bool m_engaged = false;
    std::vector<std::string> m_saved;
};

}  // namespace lop
