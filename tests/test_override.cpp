#include "override_border.h"
#include "priority_maps.h"
#include "test_support.h"

#include <string>
#include <vector>

namespace {

void Maps() {
    // Maps as OpenCPN 5.12 GetPriorityMaps returns them: a GPS on serial and
    // an AIS/NMEA mux on the network, heading from a compass.
    const std::vector<std::string> before = {
        "COM3:0;GPRMC|COM3:0;GPGGA|192.168.1.10:0;IIRMC|",
        "COM3:0;GPRMC|",
        "COM4:0;HCHDT|",
        "COM3:0;GPRMC|",
        "COM3:0;GPGSV|",
    };
    const std::vector<std::string> lifted = lop::LiftPluginSources(before);
    CHECK(lifted.size() == 5);
    CHECK(lifted[0] == "virtual:0;GPRMC|virtual:0;GPGGA|COM3:0;GPRMC|COM3:0;GPGGA|192.168.1.10:0;IIRMC|");
    CHECK(lifted[1] == "virtual:0;GPRMC|COM3:0;GPRMC|");
    // Heading, variation and satellites are not the plugin's business.
    CHECK(lifted[2] == before[2] && lifted[3] == before[3] && lifted[4] == before[4]);
    CHECK(lop::PluginSourcesOnTop(lifted));
    CHECK(!lop::PluginSourcesOnTop(before));

    // Lifting twice changes nothing; a plugin key lower down moves up, once.
    CHECK(lop::LiftPluginSources(lifted) == lifted);
    const std::vector<std::string> lower = {"COM3:0;GPRMC|virtual:0;GPRMC|", "", "", "", ""};
    CHECK(lop::LiftPluginSources(lower)[0] == "virtual:0;GPRMC|virtual:0;GPGGA|COM3:0;GPRMC|");
    CHECK(lop::LiftPluginSources(lower)[1] == "virtual:0;GPRMC|");

    // Fewer maps than five (empty config) are padded.
    CHECK(lop::LiftPluginSources({}).size() == 5);

    // The crash fallback takes the plugin keys out and keeps the rest.
    CHECK(lop::DropPluginSources(lifted)[0] == before[0]);
    CHECK(lop::DropPluginSources(lifted)[1] == before[1]);
    CHECK(lop::DropPluginSources(lifted)[2] == before[2]);

    CHECK(lop::SplitPriorityMap("a|b||c|").size() == 3);
    CHECK(lop::JoinPriorityMap({"a", "b"}) == "a|b|");
}

void Border() {
    // Four bars, every side, no overlap, inside the canvas.
    const auto boxes = lop::BorderBoxes(800, 600, 6);
    int area = 0;
    for (const lop::PxBox& box : boxes) {
        CHECK(box.x >= 0 && box.y >= 0 && box.x + box.w <= 800 && box.y + box.h <= 600);
        area += box.w * box.h;
    }
    CHECK(area == 800 * 600 - (800 - 12) * (600 - 12));
    CHECK(boxes[0].y == 0 && boxes[1].y + boxes[1].h == 600 && boxes[2].x == 0 && boxes[3].x + boxes[3].w == 800);

    // 6 DIP on desktop, scaled by the content scale; 1.5 mm on a phone.
    CHECK(lop::BorderThicknessPx(1920, 1080, false, 1.0, 3.78) == 6);
    CHECK(lop::BorderThicknessPx(1920, 1080, false, 1.5, 3.78) == 9);
    CHECK(lop::BorderThicknessPx(1440, 3120, true, 1.0, 20.0) == 30);
    // Never under 3 px, never over a tenth of the canvas.
    CHECK(lop::BorderThicknessPx(1920, 1080, false, 0.1, 3.78) == 3);
    CHECK(lop::BorderThicknessPx(200, 100, true, 1.0, 40.0) == 10);

    const lop::PxBox label = lop::LabelBox(800, 6, 200, 20);
    CHECK(label.x == 300 && label.y > 6);

    // Yellow by day, darker at dusk and night.
    const lop::Rgb day = lop::BorderColoursFor(lop::ChartScheme::Day).frame;
    const lop::Rgb dusk = lop::BorderColoursFor(lop::ChartScheme::Dusk).frame;
    const lop::Rgb night = lop::BorderColoursFor(lop::ChartScheme::Night).frame;
    CHECK(day.r > 200 && day.g > 180 && day.b < 60);
    CHECK(dusk.r < day.r && night.r < dusk.r && night.b == 0);
}

}  // namespace

void RunOverrideTests() {
    Maps();
    Border();
}
