// What a frame of the displays costs the game while the menu is closed, counted in the real menu (VINCO.asi in the page renderer, without the
// game): how often it asks the game in a frame, and in how many frames it draws something else than in the frame before, which is when the
// overlay has to paint. Ten runs side by side, 300 frames each, 60 a second:
//   off-foot, off-drive   every display off: what the rest of the menu asks, on foot and at the wheel
//   foot, drive           every display on and always shown, on foot and at the wheel at 20 m/s
//   parked                the same in a car that stands
//   foot-slate, drive-slate   as foot and drive, in the look "Slate" (every display that has it)
//   foot-modern, drive-modern   the same in "Modern", which a new player has: those have no file about the looks; all others above have VINCO
//   rider                 the same in a car that somebody else drives: what only the driver needs stays away (user, 2026-12-23)
// The made-up game answers the same in every frame, so nothing moves: what is counted is what the displays ask and draw by themselves.
// Measured on 2026-12-26, questions a frame that the displays add to the rest of the menu (the run with them minus the run without):
//                                        before   now
//   the player (PLAYER_PED_ID), on foot    13.9    3.2     each display asked for itself; now once a round for all (widget_spots.inc)
//   the player, at the wheel               16.2    5.2     the rest is the speedometer and the navigation in game_state.inc
//   your vehicle, on foot                   8.1    2.0
//   your vehicle, at the wheel              9.1    3.0
//   the time of day, at the wheel           3.1    0.2     the compass and the mirror asked in every frame
//   rays behind a car that stands           1.9    0.25    the drawn mirror followed them eight rounds a second, standing or not
// The limits below lie between the two columns. What the test cannot say: how long a question takes in the game. Only the game shows that.
//   hudframetest <pagerender.exe> <VINCO.asi> <work folder>
#include <map>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

#include "../menu/widget_file.h"
#include "support/live_menu.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vtest;

namespace {
constexpr int kFrames = 300;
constexpr uint64_t kPlayer = 0x6471F11FF69D8A77ull, kVehicle = 0xE5D157829F6B52FEull, kHours = 0x3D4E6E6637D30DF7ull, kMinutes = 0x47DC2440B1E9DDCEull, kRay = 0x5CE1AA79C886F927ull,
                   kSwitching = 0xAD6886E212DF34E0ull, kFadedOut = 0x20D007B80AB8D37Full;  // IS_PLAYER_SWITCH_IN_PROGRESS, IS_SCREEN_FADED_OUT
// Every display on, and shown always ("What is shown when": as before), so that none waits for its moment.
const std::string kScene = "choice\tDisplay\tWhat is shown when\t0\n";
const std::string kAllOn = kScene +
    "choice\tWeather\tWeather widget\t1\ntoggle\tDisplay\tSpeedometer\t1\nchoice\tDisplay\tNavigation widget\t1\nchoice\tDisplay\tStory meters widget\t1\n"
    "toggle\tDisplay\tMod meters widget\t1\ntoggle\tDisplay\tStatus widget\t1\nchoice\tDisplay\tWanted widget\t2\nchoice\tDisplay\tWeapon widget\t2\nchoice\tDisplay\tMoney widget\t2\n"
    "choice\tDisplay\tCompass widget\t1\nchoice\tDisplay\tStreet names\t2\nchoice\tDisplay\tClock widget\t2\nchoice\tDisplay\tFinds widget\t2\nchoice\tDisplay\tCarried weapons widget\t2\n"
    "choice\tDisplay\tSwim, climb and fall widget\t2\nchoice\tDisplay\tFlight and boat widget\t1\nchoice\tDisplay\tCabin widget\t2\nchoice\tDisplay\tRear-view widget\t1\n"
    "choice\tDisplay\tRadio widget\t1\nchoice\tDisplay\tMinimap\t1\ntoggle\tDisplay\tNo value twice\t0\n";  // else what the game shows is not drawn, nor counted
// The game's camera shows the world; focus full and stamina 90 of 100, or the status widget beats in red for an empty value.
const std::string kStill = "native\t0xB7CB1BED799F158E\t1\nnative\t0xCB46515410D66217\tf:1.0\nnative\t0x76C5574A88A5E358\tf:90\nnative\t0x49EC11AA34BD501D\tf:100\n";
// In a vehicle, at its wheel, seated, engine and body whole; then how fast it is.
const std::string kCar = kStill + "native\t0xE5D157829F6B52FE\t7\nnative\t0xE2DA35F466854298\t1\nnative\t0x8F49AC9944BF22DD\t2\nnative\t0x124601077D955A79\t1\n"
                                  "native\t0xBC4DDF7E6F240053\tf:1000\nnative\t0x81CC3E91BDEEC47A\tf:1000\n";
const std::string kSpeed = "native\t0x5ACC207E04945AEF\t";
// A vest is worn: the game gives armour a maximum then (60 of 100 here). Without these lines the maximum is 0: no vest.
const std::string kVest = "native\t0x8A0D044446E8FB87\tf:60\nnative\t0x9B2B5774602469A3\tf:100\n";
const std::string kOtherDrives = "native\t0x8F49AC9944BF22DD\t3\n";  // behind kCar: the one at the wheel is not you (the player is 2)

struct Run {
    std::string name;
    std::unique_ptr<LiveMenu> menu;
    std::map<uint64_t, double> asked;  // a frame
    double all = -1.0;
    int changed = -1, things = -1;  // things: what the last frame drew
    int ms = 0;                     // how long the counted frames took
    double of(uint64_t native) const { const auto it = asked.find(native); return it == asked.end() ? 0.0 : it->second; }
};
Run begin(const wchar_t* const* argv, const char* name, const std::string& settings, const std::string& game, const std::string& look = "", const std::string& widgets = "") {
    Run r{name, std::make_unique<LiveMenu>(fs::path(argv[3]) / name, argv[2])};
    put(r.menu->menu / "VINCO_Settings.ini", settings);
    if (!widgets.empty()) put(r.menu->menu / "VINCO_Widgets.ini", widgets);
    // The menu is closed 400 frames after the start; 900 frames later everything that only shows for a moment after the start has gone.
    check(r.name + ": the page renderer starts", r.menu->start(argv[1], game + "settle\t400\nkey\tF4\nsettle\t900\n" + look + "natives\t" + std::to_string(kFrames) + "\t" + name + "\n"));
    return r;
}
void read(Run& r) {
    const std::string log = r.menu->log(), head = "script: natives " + r.name + ": ";
    for (std::size_t at = 0; (at = log.find(head, at)) != std::string::npos;) {
        at += head.size();
        const std::string line = log.substr(at, log.find('\n', at) - at);
        if (line.rfind("0x", 0) == 0) {
            char* end = nullptr;
            const uint64_t native = strtoull(line.c_str(), &end, 16);
            r.asked[native] = strtod(end, nullptr) / kFrames;
        } else if (const std::size_t calls = line.find(" calls in "); calls != std::string::npos) {
            r.all = strtod(line.c_str(), nullptr) / kFrames;
            if (const std::size_t other = line.find(" frames drawn other than"); other != std::string::npos) r.changed = atoi(line.c_str() + line.rfind(',', other) + 1);
            if (const std::size_t took = line.find(", took "); took != std::string::npos) r.ms = atoi(line.c_str() + took + 7);
            if (const std::size_t things = line.find(" different, "); things != std::string::npos) r.things = atoi(line.c_str() + things + 12);
        }
    }
}
std::string number(double v) {
    char b[32];
    snprintf(b, sizeof b, "%.2f", v);
    return b;
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: hudframetest <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    std::vector<Run> runs;
    runs.push_back(begin(argv, "off-foot", kScene, kStill));
    runs.push_back(begin(argv, "off-drive", kScene, kCar + kSpeed + "f:20\n"));
    const auto lookFile = [](int look) {  // as a player who chose LOOK for every display has it
        std::string text = "[looks]\n";
        for (const char* key : vhplaces::kKeys) text += std::string(key) + "_design=" + std::to_string(look) + "\n";
        return text + "[known]\nlooks=1\n";
    };
    const std::string vinco = lookFile(0);
    // The status widget stands in for the game's own HUD, so it has the armour of a vest too (2026-12-26), and no such bar without a vest.
    runs.push_back(begin(argv, "foot", kAllOn, kStill + kVest, "seen\tHealth\nseen\tArmour\n", vinco));
    runs.push_back(begin(argv, "drive", kAllOn, kCar + kSpeed + "f:20\n", "seen\tHealth\nunseen\tArmour\n", vinco));
    runs.push_back(begin(argv, "parked", kAllOn, kCar + kSpeed + "f:0\n", "", vinco));
    runs.push_back(begin(argv, "rider", kAllOn, kCar + kOtherDrives + kSpeed + "f:20\n", "", vinco));
    const std::string slate = lookFile(6);  // for all of them: the seven that keep their look stay as they are, whatever the file says
    runs.push_back(begin(argv, "foot-slate", kAllOn, kStill + kVest, "seen\tHealth\nseen\tArmour\n", slate));
    runs.push_back(begin(argv, "drive-slate", kAllOn, kCar + kSpeed + "f:20\n", "seen\tHealth\n", slate));
    runs.push_back(begin(argv, "foot-modern", kAllOn, kStill + kVest, "seen\tHealth\nseen\tArmour\n"));
    runs.push_back(begin(argv, "drive-modern", kAllOn, kCar + kSpeed + "f:20\n", "seen\tHealth\n"));
    if (!runs[0].menu->says(kMost, "VINCO ready on game build") && runs[0].menu->noDirect2D()) return vtest::skip("hudframetest", "Direct2D is missing");
    for (Run& r : runs) {
        if (!check(r.name + ": it counted its frames, and what it looked for was on the screen", r.menu->says(kMost * 2, " steps, ") && r.menu->seen(" steps, 0 not done"), [&] {
                const std::string log = r.menu->log();
                return log.substr(log.size() > 1500 ? log.size() - 1500 : 0);
            })) continue;
        read(r);
        check(r.name + ": the count is in the log", r.all > 0.0 && r.changed >= 0);
        std::puts((r.name + ": " + number(r.all) + " questions a frame (the player " + number(r.of(kPlayer)) + ", the vehicle " + number(r.of(kVehicle)) + ", the time " +
                   number(r.of(kHours) + r.of(kMinutes)) + ", rays " + number(r.of(kRay)) + "), " + std::to_string(r.changed) + " of " + std::to_string(kFrames) + " frames drawn anew, " + std::to_string(r.things) + " things in the last one, " + std::to_string(r.ms) + " ms").c_str());
    }
    if (vtest::failed) return vtest::finish("hudframetest");
    const Run &offFoot = runs[0], &offDrive = runs[1], &foot = runs[2], &drive = runs[3], &parked = runs[4], &rider = runs[5], &footSlate = runs[6], &driveSlate = runs[7], &footModern = runs[8], &driveModern = runs[9];
    const auto more = [](const Run& with, const Run& without, uint64_t native) { return with.of(native) - without.of(native); };
    const auto limit = [](const std::string& what, double is, double most) { check(what + ": at most " + number(most) + " a frame", is <= most, number(is)); };
    limit("on foot, the displays ask for the player", more(foot, offFoot, kPlayer), 8.0);
    limit("on foot, they ask for your vehicle", more(foot, offFoot, kVehicle), 5.0);
    // What is read by the clock (twice a second, a round of rays every 1.5 s) comes more often in a frame when the frames are far apart: on a
    // computer that has no time for this test, those limits say nothing and are left out, with a line that says so.
    bool slow = false;
    for (const Run& r : runs) slow = slow || r.ms > kFrames * 45;
    if (slow) std::puts("the frames were more than 45 ms apart: the limits for the time of day and for the rays of a standing car are left out");
    if (!slow) limit("on foot, they ask for the time of day", foot.of(kHours) + foot.of(kMinutes), 1.0);
    limit("at the wheel, the displays ask for the player", more(drive, offDrive, kPlayer), 10.0);
    limit("at the wheel, they ask for your vehicle", more(drive, offDrive, kVehicle), 6.0);
    if (!slow) limit("at the wheel, they ask for the time of day", drive.of(kHours) + drive.of(kMinutes), 1.2);
    check("at the wheel, the drawn mirror looks behind the car", drive.of(kRay) > 0.5, number(drive.of(kRay)));
    if (!slow) limit("in a car that stands, it follows rays through the world", parked.of(kRay), 0.9);
    check("in a car that stands, it still looks now and then", parked.of(kRay) > 0.02, number(parked.of(kRay)));
    // Speedometer, mirror and what else belongs to the wheel: the driver has them, the one beside the driver has not.
    check("riding along, the drawn mirror looks at nothing", rider.of(kRay) == 0.0, number(rider.of(kRay)));
    check("riding along, less is drawn than at the wheel", rider.things > 0 && rider.things + 20 <= drive.things, std::to_string(rider.things) + " against " + std::to_string(drive.things));
    check("riding along, more is drawn than with every display off", rider.things > offDrive.things + 20, std::to_string(rider.things) + " against " + std::to_string(offDrive.things));
    // Nothing moves: nothing is to paint. A few frames are left for the minute of the real clock and for a display that was just fading.
    for (const Run* r : {&offFoot, &offDrive, &foot, &drive, &parked, &rider, &footSlate, &driveSlate, &footModern, &driveModern})
        check(r->name + ": with nothing moving, at most 6 of " + std::to_string(kFrames) + " frames are drawn anew", r->changed <= 6, std::to_string(r->changed));
    // Another look asks the game for nothing more, and no display goes missing: cards with a line and words with an edge are more to draw.
    check("Slate, on foot: as many questions as before", footSlate.all <= foot.all + 0.5, number(footSlate.all) + " against " + number(foot.all));
    check("Slate, at the wheel: as many questions as before", driveSlate.all <= drive.all + 1.0, number(driveSlate.all) + " against " + number(drive.all));
    check("Slate draws everything", footSlate.things > foot.things && driveSlate.things > drive.things,
          std::to_string(footSlate.things) + " against " + std::to_string(foot.things) + ", " + std::to_string(driveSlate.things) + " against " + std::to_string(drive.things));
    // The words of Modern have a soft edge. It may cost at most half as much again as the look before it (the coordinator of the work, 2026-12-31),
    // counted without what the rest of the menu draws.
    check("Modern, on foot: as many questions as before", footModern.all <= foot.all + 0.5, number(footModern.all) + " against " + number(foot.all));
    check("Modern, at the wheel: as many questions as before", driveModern.all <= drive.all + 1.0, number(driveModern.all) + " against " + number(drive.all));
    for (const auto& [name, now, before, off] : {std::tuple{"on foot", footModern.things, foot.things, offFoot.things}, std::tuple{"at the wheel", driveModern.things, drive.things, offDrive.things}})
        check(std::string("Modern, ") + name + ": it is another look, and at most half as much again to draw", now != before && now > off + 20 && (now - off) * 2 <= (before - off) * 3,
              std::to_string(now) + " against " + std::to_string(before) + ", " + std::to_string(off) + " of them the rest of the menu");
    // Whether the game is away (a load, a switch of characters, a dark picture) is asked once a round for every part of the menu (2026-12-26;
    // host::away, host_side.inc). Before, each part asked for itself: 5.5 a frame each, measured with every display off. What is left is the
    // booking of money, which asks for itself twice a round, and what asks by the clock: the place of a save once a second (menu/start_place.inc).
    for (const Run* r : {&offFoot, &offDrive}) {
        limit(r->name + ": the menu asks whether you switch characters", r->of(kSwitching), 4.5);
        limit(r->name + ": it asks whether the picture is dark", r->of(kFadedOut), 4.6);
    }
    check("the displays are on the screen at all", foot.all > offFoot.all + 5.0 && drive.all > offDrive.all + 10.0);
    return vtest::finish("hudframetest");
}
