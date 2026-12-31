// The row "Auto-drive now": the line it shows (menu/drive_line.h, no game), and that the real menu has the row where it belongs
// (VINCO.asi in the page renderer, without the game).
//   drivelinetest <pagerender.exe> <VINCO.asi> <work folder>
#include "support/live_menu.h"

#include "../menu/drive_line.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vtest;
using vinco::autodrive::Shown;
using vinco::autodrive::Way;

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: drivelinetest <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    const auto is = [](const char* what, const Shown& d, const std::string& want) { check(what, vhdrive::line(d) == want, vhdrive::line(d)); };
    is("no drive", Shown{}, "Off");
    is("to the waypoint, not looked yet: no metres", Shown{Way::waypoint, -1.f, 35.f, 0}, "To the waypoint: 35 mph");
    is("to the waypoint: metres in tens beyond a hundred", Shown{Way::waypoint, 1234.f, 34.6f, 0}, "To the waypoint: 1230 m left, 35 mph");
    is("... and each one near the goal, with the slower pace", Shown{Way::waypoint, 42.4f, 12.2f, 0}, "To the waypoint: 42 m left, 12 mph");
    is("around", Shown{Way::cruise, -1.f, 50.f, 0}, "Cruising: 50 mph");
    is("stuck: the tries count more than the rest", Shown{Way::waypoint, 300.f, 35.f, 2}, "Looking for a way round: try 2");

    LiveMenu menu(fs::path(argv[3]) / "row", argv[2]);
    // The rows of the page are looked at every two seconds: 200 frames are more than three.
    if (!menu.start(argv[1], "settle\t200\nclick\tTRAVEL\nsettle\t10\nclick\tGo to\nsettle\t10\nseen\tStop auto-drive\nseen\tAuto-drive now\nseen\tOff\nshot\tgo-to.png\n")) return 1;
    if (!menu.says(kMost, "VINCO ready on game build") && menu.noDirect2D()) return vtest::skip("drivelinetest", "Direct2D is missing");
    check("the row is on the page TRAVEL > Go to, with its line", menu.says(kMost, " steps, ") && menu.seen(" steps, 0 not done"), [&] {
        const std::string log = menu.log();
        return log.substr(log.size() > 1500 ? log.size() - 1500 : 0);
    });
    return vtest::finish("drivelinetest");
}
