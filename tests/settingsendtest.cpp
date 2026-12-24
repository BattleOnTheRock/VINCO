// What the player sets just before the end is kept, though the menu writes by itself only three seconds after the last change. In the real
// menu (VINCO.asi in the page renderer, without the game) and at both ends: "Quit game" of the menu, and the end of the plugin as a reload
// (Insert) brings it. Each time a row is set and the end comes at once.
//   set        some time after the load
//   labs       in the first seconds after it, while another program holds VINCO_Unlock.ini and the values of the [Lab] rows wait
//   forgotten  the settings are forgotten in between: they must not come back
//   off        the player wants nothing saved by itself
//   fault      only a reload: the menu's script has died of a fault right after it. Then the file stays as it was: that row may be the cause
// The rules alone: tests/settingsfiletest.cpp; that "Quit game" hands over first: tests/smalltest.cpp.
//   settingsendtest <pagerender.exe> <VINCO.asi> <work folder>
#include <memory>
#include <utility>
#include <vector>

#include "support/live_menu.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vtest;

namespace {
const std::string kGod = "toggle\tPlayer & Vitals\tGod mode\t", kRegen = "toggle\tPlayer & Vitals\tFast health regeneration\t", kLab = "toggle\tVehicle Condition\tReinforced vehicle  [Lab]\t",
                  kSpawn = "toggle\tSettings\tEnable experimental library spawning\t";
const std::string kMine = kGod + "0\n" + kRegen + "1\n" + kLab + "1\n";
// The last row of SETTINGS / System asks first, and CANCEL has the focus.
const std::string kQuit = "key\tF4\nsettle\t2\nclick\tSETTINGS\nclick\tSYSTEM\nkey\tNUM8\nsettle\t2\nkey\tNUM5\nsettle\t2\nkey\tNUM6\nsettle\t2\nkey\tNUM5\nsettle\t300\n";
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct Case {
    std::string name;
    bool quits;
    std::unique_ptr<LiveMenu> run;
    HANDLE unlock = INVALID_HANDLE_VALUE;
    bool is(const char* what) const { return name.rfind(what, 0) == 0; }
    fs::path file() const { return run->menu / "VINCO_Settings.ini"; }
};
Case begin(const wchar_t* const* argv, const std::string& what, bool quits) {
    Case c{what + (quits ? ", quit" : ", reload"), quits, std::make_unique<LiveMenu>(fs::path(argv[3]) / (what + (quits ? "-quit" : "-reload")), argv[2])};
    put(c.run->menu / "VINCO_RowKeys.ini", "101\t0\t0\tME / Vitals\tGod mode\t\n102\t0\t0\tSETTINGS / System\tSaved settings\tFORGET\n");  // while the menu is closed: Num 5 and Num 6
    put(c.file(), kMine);
    if (what == "off") put(c.run->menu / "VINCO_Launch.ini", "lang=en\nshow=0\nsetup=1\nkeep=0\n");
    if (what == "labs") {
        put(c.run->menu / "VINCO_Unlock.ini", "unlock=1\n");
        c.unlock = hold(c.run->menu / "VINCO_Unlock.ini");
        check(c.name + ": another program holds the unlock file", c.unlock != INVALID_HANDLE_VALUE);
    }
    const std::string later = what == "labs" || what == "fault" ? "" : "settle\t900\n";  // by then the clock has looked for the first time
    check(c.name + ": the page renderer starts", c.run->start(argv[1], "settle\t20\nkey\tF4\n" + c.run->waitsFor("go") + later + "key\tNUM5\nsettle\t2\n" + (what == "forgotten" ? "key\tNUM6\nsettle\t2\n" : what == "fault" ? "fault\n" : "") + (quits ? kQuit : "")));
    return c;
}
void ends(const Case& c) {
    const LiveMenu& run = *c.run;
    const auto line = [&](const char* what) { return c.name + ": " + what; };
    const std::string log = run.log(), now = readAll(c.file());
    check(line("the row was set"), has(log, "God mode: ON"));
    if (c.quits) check(line("the game was ended by the menu"), has(log, "VINCO: quit: no window found - the game is ended") && !has(log, "steps, "));
    else check(line("the plugin came to its end"), has(log, " steps, 0 not done"));
    if (!c.quits) check(line("the end asks the game nothing any more"), !has(log, "while no script runs"));
    if (c.is("fault")) check(line("the script has died"), has(log, "VINCO: script exception"));
    if (c.is("off") || c.is("fault")) check(line("nothing was written"), now == kMine, now.substr(0, 1500));
    else if (c.is("forgotten")) check(line("they stay forgotten"), has(log, "Saved settings forgotten") && !fs::exists(c.file()) && has(readAll(fs::path(c.file()).concat(L".old")), kRegen + "1"), now.substr(0, 1500));
    else check(line("it is in the file, with all the others"), has(now, kGod + "1") && has(now, kRegen + "1") && has(now, kLab + "1"), now.substr(0, 1500));
    if (c.is("labs")) check(line("the switch for spawning is not, for nobody knows yet how it stands"), !now.empty() && !has(now, kSpawn), now.substr(0, 1500));
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: settingsendtest <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    const std::vector<const char*> both = {"set", "labs", "forgotten", "off"};
    for (const auto& [names, quits] : {std::pair(both, false), std::pair(both, true), std::pair(std::vector<const char*>{"fault"}, false)}) {  // four at a time
        std::vector<Case> all;
        for (const char* what : names) all.push_back(begin(argv, what, quits));
        if (!all[0].run->says(kMost, "VINCO ready on game build") && all[0].run->noDirect2D()) return vtest::skip("settingsendtest", "Direct2D is missing");
        for (const Case& c : all) {
            check(c.name + ": the saved values are put back", c.run->says(kMost, "Saved settings put back: "));
            c.run->tell("go");
        }
        for (const Case& c : all) {
            const int failedBefore = vtest::failed;
            if (check(c.name + ": it ends", until(kMost, [&] { return !c.run->runs(); }))) ends(c);
            if (c.unlock != INVALID_HANDLE_VALUE) CloseHandle(c.unlock);
            if (vtest::failed != failedBefore) std::puts((c.name + ":\n" + c.run->log().substr(0, 5000)).c_str());
        }
    }
    return vtest::finish("settingsendtest");
}
