// What the player loses nothing of at the start, in the real menu (VINCO.asi in the page renderer, without the game):
//   labs   another program holds VINCO_Unlock.ini, and a row is set before the saved values are put back
//   later  the Labs are off at the start and go on later; a row is set before the menu looks for changes for the first time
//   quiet  another program holds VINCO_Launch.ini, where the player has written that nothing is saved by itself
// The menus and this program each have their own speed: a key that needs something from here waits for a word (LiveMenu::tell), and the five
// seconds after which the menu puts the saved values back begin when the steps bring the player into the world.
// The rules alone: tests/settingsfiletest.cpp; a held VINCO_Settings.ini: tests/settingsstarttest.cpp.
//   settingslabstest <pagerender.exe> <VINCO.asi> <work folder>
#include "support/live_menu.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vtest;

namespace {
const std::string kGod = "toggle\tPlayer & Vitals\tGod mode\t", kRegen = "toggle\tPlayer & Vitals\tFast health regeneration\t";
const std::string kLabs[] = {"toggle\tVehicle Condition\tReinforced vehicle  [Lab]\t", "toggle\tVehicle Condition\tNo homing-missile lock-on  [Lab]\t", "toggle\tDriving\tAuto-add my vehicles  [Lab]\t"};
const std::string kSteps = "toggle\tPlayer & Vitals\tSilent footsteps";  // left the Labs on 2026-12-21
const std::string kNobody = "native\t0x6471F11FF69D8A77\t0\n", kPlayer = "settle\t4\nanswer\t0x6471F11FF69D8A77\t2\n";  // the world without a player; the player comes
const std::string kOld = "choice\tSettings\tLanguage\t0\ntoggle\tSettings\tKeep switches and choices by themselves\t1\n";  // as older versions wrote them

bool has(const std::string& text, const std::string& line) { return text.find(line) != std::string::npos; }
bool labsOn(const std::string& text) { return has(text, kLabs[0] + "1") && has(text, kLabs[1] + "1") && has(text, kLabs[2] + "1"); }
std::string saved() { return kGod + "0\n" + kRegen + "0\n" + kLabs[0] + "1\n" + kLabs[1] + "1\n" + kLabs[2] + "1\n" + kOld; }
}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: settingslabstest <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    LiveMenu labs(fs::path(argv[3]) / "labs", argv[2]), later(fs::path(argv[3]) / "later", argv[2]), quiet(fs::path(argv[3]) / "quiet", argv[2]);
    for (const LiveMenu* m : {&labs, &later, &quiet}) {
        put(m->menu / "VINCO_Settings.ini", m == &later ? saved() + kSteps + "  [Lab]\t1\n" : saved());
        // While the menu is closed: Num 5 regeneration, Num 6 God mode, Num 7 whether the Labs stay open, Num 9 the Labs
        put(m->menu / "VINCO_RowKeys.ini", "101\t0\t0\tME / Vitals\tFast health regeneration\t\n102\t0\t0\tME / Vitals\tGod mode\t\n105\t0\t0\tSETTINGS / Labs\tExperimental features\t\n"
                                           "103\t0\t0\tSETTINGS / Labs\tKeep Labs and spawning unlocked\t\n");
    }
    put(labs.menu / "VINCO_Unlock.ini", "unlock=1\n");
    put(labs.menu / "VINCO_Launch.ini", "lang=de\nshow=0\nsetup=1\n");
    put(quiet.menu / "VINCO_Launch.ini", "lang=en\nshow=0\nsetup=1\nkeep=0\n");
    const HANDLE unlock = hold(labs.menu / "VINCO_Unlock.ini"), launch = hold(quiet.menu / "VINCO_Launch.ini");
    check("another program holds the two files", unlock != INVALID_HANDLE_VALUE && launch != INVALID_HANDLE_VALUE);

    // God mode at once: in the open menu for LABS, with its key for QUIET, which sets another row later
    const std::string inMenu = "settle\t20\nclick\tME\nsettle\t10\nclick\tVitals\nsettle\t10\nright\tGod mode\t1\nsettle\t4\nkey\tNUM5\n";
    // The frames that QUIET has around Num 5 are the least it needs, more do no harm: the menu reads the file that is free, and then it would write.
    if (!labs.start(argv[1], kNobody + inMenu + kPlayer + labs.waitsFor("held") + "key\tF4\nsettle\t20\nkey\tNUM7\n" + labs.waitsFor("let go") + "key\tNUM7\n" + labs.end()) ||
        !quiet.start(argv[1], kNobody + "settle\t20\nkey\tF4\nsettle\t10\nkey\tNUM6\n" + kPlayer + quiet.waitsFor("free") + "settle\t300\nkey\tNUM5\nsettle\t600\n") ||
        !later.start(argv[1], "settle\t20\nkey\tF4\n" + later.waitsFor("put back") + "key\tNUM5\n" + later.waitsFor("written") + "key\tNUM9\n" + later.waitsFor("Labs on") + "key\tNUM6\n" + later.end()))
        return 1;
    if (!labs.says(kMost, "VINCO ready on game build") && labs.noDirect2D()) return vtest::skip("settingslabstest", "Direct2D is missing");
    check("later: the saved values are put back", later.says(kMost, "Saved settings put back: "));
    later.tell("put back");  // now, and not after what follows: soon the menu looks for changes for the first time

    // LABS
    check("labs: the held unlock file is in the log", labs.says(kMost, "VINCO: another program holds VINCO_Unlock.ini"));
    check("labs: the saved values are put back, but not the [Lab] rows, and not the one that was set just before",
          labs.says(kMost, "Saved settings put back: 0 changed, 1 already so, 5 skipped, 1 stay as you set them just now"));
    check("labs: the player is told", labs.says(kMost, "Labs: another program holds VINCO_Unlock.ini. It is read as soon as it is free"));
    const fs::path labsFile = labs.menu / "VINCO_Settings.ini";
    check("labs: what was set is written, though nothing else has changed", labs.wait(kMost, [&] { return has(readAll(labsFile), kGod + "1"); }));
    check("labs: ... and the values of the [Lab] rows are still in the file", labsOn(readAll(labsFile)), readAll(labsFile).substr(0, 1500));
    CloseHandle(unlock);
    check("labs: free again: the Labs open, and the rows come back", labs.says(kMost, "Saved settings put back: 3 changed, 0 already so, 0 skipped") && labs.seen("Labs and library spawning unlocked at start"));
    check("labs: the language of the launch screen stays, whatever stands in an older settings file",
          has(readAll(labs.menu / "VINCO_Launch.ini"), "lang=de") && !labs.seen("Language: ") && !has(readAll(labsFile), "\tLanguage\t"));
    const HANDLE again = hold(labs.menu / "VINCO_Unlock.ini");  // for the first Num 7
    labs.tell("held");
    check("quiet: the row that was set just before stays", quiet.says(kMost, "1 stay as you set them just now"));
    CloseHandle(launch);
    quiet.tell("free");

    // LATER
    const fs::path laterFile = later.menu / "VINCO_Settings.ini";
    check("later: a row that is set in the first seconds is written, though nothing else changes", later.wait(kMost, [&] { return has(readAll(laterFile), kRegen + "1"); }) && has(readAll(laterFile), kGod + "0"),
          readAll(laterFile).substr(0, 1500));
    check("later: ... with the values of the [Lab] rows, which are locked", labsOn(readAll(laterFile)) && !later.seen("rows unlocked"));

    check("later: a switch that left the Labs since the file was written is on, and is written under its name of today",
          has(readAll(laterFile), kSteps + "\t1") && !has(readAll(laterFile), kSteps + "  [Lab]"), readAll(laterFile).substr(0, 1500));
    later.tell("written");

    // LABS once more: the file that is held when it has to go
    check("labs: the switch goes off while the file is held: the player hears that they open once more",
          again != INVALID_HANDLE_VALUE && labs.says(kMost, "Keep Labs and spawning unlocked: ON") && labs.seen("VINCO_Unlock.ini cannot be taken away just now") && fs::exists(labs.menu / "VINCO_Unlock.ini"));
    CloseHandle(again);
    labs.tell("let go");
    check("labs: ... and the next press takes it away", labs.says(kMost, "Keep Labs and spawning unlocked: OFF") && labs.seen("Unlock no longer kept") && !fs::exists(labs.menu / "VINCO_Unlock.ini"));

    // LATER and QUIET at their ends
    check("later: they come back when the Labs go on", later.says(kMost, "Saved settings put back: 3 changed, 0 already so, 0 skipped") && later.seen("rows unlocked"));
    later.tell("Labs on");
    check("later: and they stay in the file", later.wait(kMost, [&] { return has(readAll(laterFile), kGod + "1"); }) && labsOn(readAll(laterFile)), readAll(laterFile).substr(0, 1500));
    check("quiet: nothing is saved by itself", quiet.says(kMost, " steps, 0 not done") && quiet.seen("Fast health regeneration: ON") && !quiet.seen("settings kept by themselves") && readAll(quiet.menu / "VINCO_Settings.ini") == saved());
    check("quiet: and the switch stays off", has(readAll(quiet.menu / "VINCO_Launch.ini"), "keep=0"));
    check("the other two still run", labs.runs() && later.runs());
    if (vtest::failed)
        for (const LiveMenu* m : {&labs, &later, &quiet}) std::puts((m->work.filename().string() + ":\n" + m->log().substr(0, 5000)).c_str());
    return vtest::finish("settingslabstest");
}
