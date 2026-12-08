#pragma once

#include <string>
#include <vector>

namespace lop {

// OpenCPN 5.12+ keeps five comm priority maps (model/src/comm_bridge.cpp,
// Release_5.12.4): position, velocity, heading, variation, satellites. Each
// is "key1|key2|...|", highest priority first; index 0 wins and a live
// lower source is dropped. An NMEA 0183 key is "<source>:0;<talker><type>",
// and PushNMEABuffer's source is "virtual".
constexpr int kPriorityMapCount = 5;
constexpr int kPositionMap = 0;
constexpr int kVelocityMap = 1;

extern const char kPluginRmcKey[];  // "virtual:0;GPRMC"
extern const char kPluginGgaKey[];  // "virtual:0;GPGGA"

std::vector<std::string> SplitPriorityMap(const std::string& map);
std::string JoinPriorityMap(const std::vector<std::string>& keys);

// The maps with the plugin's RMC (and GGA for position) moved to the top of
// position and velocity; the other keys keep their order and the other maps
// are unchanged. Fewer than five maps come back padded with empty maps.
std::vector<std::string> LiftPluginSources(const std::vector<std::string>& maps);

// True when the maps already put the plugin's RMC first in position and
// velocity (Override is in force).
bool PluginSourcesOnTop(const std::vector<std::string>& maps);

// The maps without the plugin's keys in position and velocity: the way back
// when Override was on at a crash and the saved maps were lost.
std::vector<std::string> DropPluginSources(const std::vector<std::string>& maps);

}  // namespace lop
