#include "priority_maps.h"

#include <algorithm>

namespace lop {

const char kPluginRmcKey[] = "virtual:0;GPRMC";
const char kPluginGgaKey[] = "virtual:0;GPGGA";

std::vector<std::string> SplitPriorityMap(const std::string& map) {
    std::vector<std::string> keys;
    size_t start = 0;
    while (start <= map.size()) {
        size_t bar = map.find('|', start);
        if (bar == std::string::npos) {
            bar = map.size();
        }
        if (bar > start) {
            keys.push_back(map.substr(start, bar - start));
        }
        start = bar + 1;
    }
    return keys;
}

std::string JoinPriorityMap(const std::vector<std::string>& keys) {
    std::string map;
    for (const std::string& key : keys) {
        map += key;
        map += '|';
    }
    return map;
}

namespace {

std::string Lift(const std::string& map, const std::vector<std::string>& top) {
    std::vector<std::string> keys = SplitPriorityMap(map);
    keys.erase(std::remove_if(keys.begin(), keys.end(),
                              [&top](const std::string& key) {
                                  return std::find(top.begin(), top.end(), key) != top.end();
                              }),
               keys.end());
    keys.insert(keys.begin(), top.begin(), top.end());
    return JoinPriorityMap(keys);
}

}  // namespace

std::vector<std::string> LiftPluginSources(const std::vector<std::string>& maps) {
    std::vector<std::string> out = maps;
    out.resize(std::max<size_t>(out.size(), kPriorityMapCount));
    out[kPositionMap] = Lift(out[kPositionMap], {kPluginRmcKey, kPluginGgaKey});
    out[kVelocityMap] = Lift(out[kVelocityMap], {kPluginRmcKey});
    return out;
}

bool PluginSourcesOnTop(const std::vector<std::string>& maps) {
    if (maps.size() < static_cast<size_t>(kPriorityMapCount)) {
        return false;
    }
    const std::vector<std::string> position = SplitPriorityMap(maps[kPositionMap]);
    const std::vector<std::string> velocity = SplitPriorityMap(maps[kVelocityMap]);
    return !position.empty() && position.front() == kPluginRmcKey && !velocity.empty() &&
           velocity.front() == kPluginRmcKey;
}

std::vector<std::string> DropPluginSources(const std::vector<std::string>& maps) {
    std::vector<std::string> out = maps;
    for (const int index : {kPositionMap, kVelocityMap}) {
        if (static_cast<size_t>(index) >= out.size()) {
            continue;
        }
        std::vector<std::string> keys = SplitPriorityMap(out[index]);
        keys.erase(std::remove_if(keys.begin(), keys.end(),
                                  [](const std::string& key) { return key == kPluginRmcKey || key == kPluginGgaKey; }),
                   keys.end());
        out[index] = JoinPriorityMap(keys);
    }
    return out;
}

}  // namespace lop
