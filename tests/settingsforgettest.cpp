// "Forget saved settings" holds until the player changes a row again, and an unlock file that is read late does not count more than what
// the player has saved. In the real menu (VINCO.asi in the page renderer, without the game):
//   waiting  another program holds VINCO_Unlock.ini, so the values of the [Lab] rows wait when the settings are forgotten
//   early    a row is set in the first seconds after the load, and then the settings are forgotten
//   spawning another program holds VINCO_Unlock.ini, and the player has saved that library spawning is OFF
// The rules alone: tests/settingsfiletest.cpp.
//   settingsforgettest <pagerender.exe> <VINCO.asi> <work folder>
#include "support/live_menu.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vtest;

namespace {
const std::string kGod = "toggle\tPlayer & Vitals\tGod mode\t", kRegen = "toggle\tPlayer & Vitals\tFast health regeneration\t", kLab = "toggle\tVehicle Condition\tReinforced vehicle  [Lab]\t",
                  kSpawn = "toggle\tSettings\tEnable experimental library spawning\t";
const char* const kWritten = "settings kept by themselves";

bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
// What the log says after AFTER and before BEFORE; "?" when one of them is not there.
std::string between(const std::string& log, const std::string& after, const std::string& before) {
    const size_t a = log.find(after), b = a == std::string::npos ? a : log.find(before, a);
    return b == std::string::npos ? "?" : log.substr(a, b - a);
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: settingsforgettest <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    LiveMenu waiting(fs::path(argv[3]) / "waiting", argv[2]), early(fs::path(argv[3]) / "early", argv[2]), spawning(fs::path(argv[3]) / "spawning", argv[2]);
    for (const LiveMenu* m : {&waiting, &early, &spawning})  // while the menu is closed: Num 5 God mode, Num 6 FORGET, Num 7 regeneration
        put(m->menu / "VINCO_RowKeys.ini", "101\t0\t0\tME / Vitals\tGod mode\t\n102\t0\t0\tSETTINGS / System\tSaved settings\tFORGET\n103\t0\t0\tME / Vitals\tFast health regeneration\t\n");
    const fs::path waitingFile = waiting.menu / "VINCO_Settings.ini", earlyFile = early.menu / "VINCO_Settings.ini", spawningFile = spawning.menu / "VINCO_Settings.ini";
    put(waitingFile, kGod + "0\n" + kLab + "1\n");
    put(earlyFile, kGod + "0\n");
    put(spawningFile, kGod + "0\n" + kLab + "1\n" + kSpawn + "0\n");
    put(waiting.menu / "VINCO_Unlock.ini", "unlock=1\n");
    put(spawning.menu / "VINCO_Unlock.ini", "unlock=1\n");
    const HANDLE unlock = hold(waiting.menu / "VINCO_Unlock.ini"), unlock2 = hold(spawning.menu / "VINCO_Unlock.ini");
    check("another program holds the two unlock files", unlock != INVALID_HANDLE_VALUE && unlock2 != INVALID_HANDLE_VALUE);
    if (!waiting.start(argv[1], "settle\t20\nkey\tF4\nsettle\t500\nkey\tNUM5\nsettle\t700\nkey\tNUM6\nsettle\t1500\nkey\tNUM7\nsettle\t900\n") ||
        !early.start(argv[1], "settle\t20\nkey\tF4\nsettle\t420\nkey\tNUM5\nsettle\t60\nkey\tNUM6\nsettle\t1800\nkey\tNUM7\nsettle\t900\n") ||
        !spawning.start(argv[1], "settle\t20\nkey\tF4\nsettle\t1700\nkey\tNUM5\nsettle\t900\n"))
        return 1;
    if (!waiting.says(60000, "VINCO ready on game build") && waiting.noDirect2D()) return vtest::skip("settingsforgettest", "Direct2D is missing");

    // SPAWNING: the saved values first, then the unlock file
    check("spawning: the saved values are put back while the unlock file is held", spawning.says(40000, "Saved settings put back: 0 changed, 2 already so, 1 skipped"));
    CloseHandle(unlock2);
    check("spawning: free again: the Labs open and their rows come back", spawning.says(20000, "Saved settings put back: 1 changed, 0 already so, 0 skipped") && spawning.seen("Labs and library spawning unlocked at start"));

    // WAITING
    check("waiting: a row is written while the unlock file is held", waiting.says(60000, kWritten));
    const std::string held = readAll(waitingFile);
    check("waiting: ... with the value of the [Lab] row, and without the switch for spawning, of which nobody knows yet how it stands", has(held, kGod + "1") && has(held, kLab + "1") && !has(held, kSpawn), held.substr(0, 1500));
    check("waiting: the settings are forgotten", waiting.says(60000, "Saved settings forgotten"));
    CloseHandle(unlock);

    for (const LiveMenu* m : {&waiting, &early}) {
        const std::string name = m->work.filename().string() + ": ";
        const fs::path file = m->menu / "VINCO_Settings.ini";
        check(name + "a row is set again later", m->says(90000, "Fast health regeneration: ON"));
        const std::string after = between(m->log(), "Saved settings forgotten", "Fast health regeneration: ON");
        check(name + "forgotten: until then nothing has written the file again", after != "?" && !has(after, kWritten), after);
        check(name + "... and what is set then is kept as always", m->wait(30000, [&] { return has(readAll(file), kRegen + "1"); }) && has(readAll(file), kGod + "1"), readAll(file).substr(0, 1500));
        check(name + "the forgotten ones lie beside it", has(readAll(fs::path(file).concat(L".old")), kGod));
    }
    const std::string opened = between(waiting.log(), "Saved settings forgotten", "Fast health regeneration: ON"), after = readAll(waitingFile);
    check("waiting: the unlock file was read meanwhile: the Labs and spawning are open, the forgotten [Lab] row stays off", has(opened, "Labs and library spawning unlocked at start") && has(after, kSpawn + "1") && has(after, kLab + "0"), opened + after.substr(0, 1500));
    check("early: the row was set before the settings were forgotten", has(between(early.log(), "Saved settings put back", "Saved settings forgotten"), "God mode: ON"), early.log().substr(0, 3000));

    check("spawning: a row is written later", spawning.wait(90000, [&] { return has(readAll(spawningFile), kGod + "1"); }));
    check("spawning: the player's OFF is still in the file, and the [Lab] row", has(readAll(spawningFile), kSpawn + "0") && has(readAll(spawningFile), kLab + "1"), readAll(spawningFile).substr(0, 1500));
    for (const LiveMenu* m : {&waiting, &early, &spawning}) check(m->work.filename().string() + ": still runs, or has done all its steps", m->runs() || m->seen(" steps, 0 not done"));
    if (vtest::failed)
        for (const LiveMenu* m : {&waiting, &early, &spawning}) std::puts((m->work.filename().string() + ":\n" + m->log().substr(0, 5000)).c_str());
    return vtest::finish("settingsforgettest");
}
