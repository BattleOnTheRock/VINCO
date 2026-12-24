// VINCO_Settings.ini in the real menu (VINCO.asi in the page renderer, without the game), while another program holds it: at the start,
// and when it is changed from outside. The player's values come back, what he sets in between stays, and nothing is written over the file
// before it was read. Also a snapshot that is held: it stays the one to put back. Then a profile, an import and the way back from
// both, by the copies of all rows that the menu keeps just before. The rules alone: tests/settingsfiletest.cpp.
// The renderer and this program each have their own speed, so neither counts on the other's: a key that needs something from here waits for
// a word (LiveMenu::tell), and what is waited for here has the time of kMost.
//   settingsstarttest <pagerender.exe> <VINCO.asi> <source folder> <work folder>
#include "support/live_menu.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vtest;

namespace {
constexpr int kNoDirect2D = -1;
int held(const wchar_t* renderer, const wchar_t* asi, const fs::path& in) {
    LiveMenu run(in, asi);
    fs::create_directories(run.menu / "VINCO_Backups");
    const fs::path &menu = run.menu, settings = menu / "VINCO_Settings.ini";
    // Keys for rows while the menu is closed: Num 6 while the file is held, Num 5 later, Num 9 twice for the snapshot
    put(menu / "VINCO_RowKeys.ini", "102\t0\t0\tME / Vitals\tGod mode\t\n101\t0\t0\tME / Vitals\tFast health regeneration\t\n"
                                    "105\t0\t0\tSETTINGS / System\tUndo the last settings change\t\n");
    const std::string god = "toggle\tPlayer & Vitals\tGod mode\t", regen = "toggle\tPlayer & Vitals\tFast health regeneration\t", back = "toggle\tPlayer & Vitals\tReturn on arrest or death\t",
                      phone = "toggle\tPlayer & Vitals\tBlock the phone while borrowed\t", bar = "toggle\tSettings\tMini bar: keep playing while it is open\t";
    const std::string mine = god + "0\n" + back + "0\n" + bar + "0\n";  // the last two are ON in a new menu
    put(settings, mine);
    const fs::path snapshot = menu / "VINCO_Backups" / "Settings_20261223-120000_before-reset.ini", undone = fs::path(snapshot).concat(L".undone");
    put(snapshot, phone + "0\n");

    HANDLE held = hold(settings);
    HANDLE heldSnapshot = hold(snapshot, FILE_SHARE_DELETE);  // it cannot be read, but it could be renamed
    check("another program holds the settings and the snapshot", held != INVALID_HANDLE_VALUE && heldSnapshot != INVALID_HANDLE_VALUE);
    if (!run.start(renderer, "settle\t20\nkey\tF4\nsettle\t20\nkey\tNUM6\n" + run.waitsFor("read") + "key\tNUM5\n" + run.waitsFor("written") + "key\tNUM9\n" + run.waitsFor("let go") + "key\tNUM9\n" + run.end()))
        return check("the page renderer starts", false), 0;
    const auto log = [&] { return run.log(); };
    const auto seen = [&](const char* what) { return run.seen(what); };
    const auto wait = [&](const std::function<bool()>& done) { return run.wait(kMost, done); };

    const bool pressed = wait([&] { return seen("VINCO: God mode: ON"); });
    if (!pressed && run.noDirect2D()) return kNoDirect2D;
    check("a row is switched on while the file is held", pressed);
    check("held at the start: the log says so", seen("VINCO: another program holds VINCO_Settings.ini"));
    check("... and after some seconds the player is told", wait([&] { return seen("Settings: another program holds VINCO_Settings.ini. It is read as soon as it is free"); }));
    CloseHandle(held);
    check("free again: the player's values are put back", wait([&] { return seen("Saved settings put back: 2 changed, 0 already so, 0 skipped, 1 stay as you set them just now"); }));
    run.tell("read");
    check("a row that is changed later is written by itself", wait([&] { return readAll(settings).find(regen + "1") != std::string::npos; }));
    const std::string now = readAll(settings);
    check("... with the player's values, and with what was set while the file was held", now.find(back + "0") != std::string::npos && now.find(bar + "0") != std::string::npos && now.find(god + "1") != std::string::npos,
          now.substr(0, 1500));
    run.tell("written");

    check("a snapshot that is held: the player is told", wait([&] { return seen("Snapshot 20261223-120000_before-reset: another program holds"); }));
    check("... it stays the one to put back", fs::exists(snapshot) && !fs::exists(undone));
    CloseHandle(heldSnapshot);
    run.tell("let go");
    check("... the next press puts it back, and then it counts as undone", wait([&] { return fs::exists(undone) && seen("Snapshot 20261223-120000_before-reset read from"); }));
    check("... its value is in the file", wait([&] { return readAll(settings).find(phone + "0") != std::string::npos; }));

    // Somebody changes the file and holds it until the menu has met it, as an editor or a copying program may.
    constexpr const char *kPutBack = "Saved settings put back", *kHeld = "VINCO: another program holds VINCO_Settings.ini", *kWritten = "VINCO: settings kept by themselves";
    const int before = times(log(), kPutBack), heldBefore = times(log(), kHeld);
    const std::string theirs = back + "1\n" + bar + "0\n";
    held = hold(settings);
    DWORD written = 0;
    SetEndOfFile(held);
    const bool changed = WriteFile(held, theirs.data(), static_cast<DWORD>(theirs.size()), &written, nullptr) && written == theirs.size();
    FILETIME time{};
    GetSystemTimeAsFileTime(&time);
    SetFileTime(held, nullptr, nullptr, &time);
    check("changed from outside while it is held: the menu meets that", run.says(kMost, kHeld, heldBefore + 1) && times(log(), kPutBack) == before);
    const int writtenBefore = times(log(), kWritten);
    CloseHandle(held);
    check("... it is read when it is free", changed && run.says(kMost, kPutBack, before + 1));
    check("... then the menu writes by itself", run.says(kMost, kWritten, writtenBefore + 1));
    check("... and what was changed is still in it", readAll(settings).find(back + "1") != std::string::npos, readAll(settings).substr(0, 800));
    check("the menu still runs", run.runs());
    if (vtest::failed) std::puts(log().substr(0, 6000).c_str());
    return 0;
}

// A profile, a file from somewhere else, and the way back from both: all rows as they were just before lie in VINCO_Backups.
std::string snapshot(const fs::path& menu, const std::string& reason) {  // its text, also when it was used already; empty: there is none
    std::error_code e;
    for (const auto& f : fs::directory_iterator(menu / "VINCO_Backups", e)) {
        const std::string name = f.path().filename().u8string();
        if (name.rfind("Settings_", 0) == 0 && name.find("_" + reason + ".ini") != std::string::npos) return readAll(f.path());
    }
    return {};
}
void profiles(const wchar_t* renderer, const wchar_t* asi, const fs::path& in) {
    LiveMenu run(in, asi);
    const std::string god = "toggle\tPlayer & Vitals\tGod mode\t", regen = "toggle\tPlayer & Vitals\tFast health regeneration\t";
    put(run.menu / "VINCO_RowKeys.ini", "97\t0\t0\tME / Vitals\tGod mode\t\n98\t0\t0\tSETTINGS / System\tSettings profile\tSAVE\n"
                                        "99\t0\t0\tSETTINGS / System\tSettings profile\tLOAD\n100\t0\t0\tSETTINGS / System\tImport settings (VINCO_Import.ini)\t\n"
                                        "101\t0\t0\tSETTINGS / System\tUndo the last settings change\t\n");
    put(run.menu / "VINCO_Import.ini", regen + "1\n");
    // God mode on, kept in the profile, off again; the profile back; the file from somewhere else; one step back, and one more.
    const std::string gap = "settle\t150\n";  // more than a second: the copies are in the order of their time
    if (!run.start(renderer, "settle\t20\nkey\tF4\nsettle\t20\nkey\tNUM1\n" + gap + "key\tNUM2\n" + gap + "key\tNUM1\n" + gap + "key\tNUM3\n" + gap + "key\tNUM4\n" + gap + "key\tNUM5\n" + gap + "key\tNUM5\n" + run.end()))
        return void(check("profiles: the page renderer starts", false));
    check("a profile is saved", run.says(kMost, "VINCO_Profile_1.ini: "));
    const std::string kept = readAll(run.menu / "VINCO_Profile_1.ini");
    check("... with every row, as it is now", kept.find(god + "1") != std::string::npos && kept.find(regen + "0") != std::string::npos, kept.substr(0, 800));
    check("a profile comes back at once", run.wait(kMost, [&] { return run.seen("Profile 1 read from VINCO_Profile_1.ini") && run.seen("Saved settings put back: 1 changed"); }));
    check("... and the rows of before were kept", snapshot(run.menu, "before-profile").find(god + "0") != std::string::npos);
    check("a file from somewhere else is read", run.says(kMost, "Import read from VINCO_Import.ini"));
    const std::string before = snapshot(run.menu, "before-import");
    check("... and the rows of before were kept", before.find(regen + "0") != std::string::npos && before.find(god + "1") != std::string::npos, before.substr(0, 800));
    check("undo: the import is taken back first", run.wait(kMost, [&] { return times(run.log(), "_before-import read from") == 1; }));
    check("... then the profile", run.wait(kMost, [&] { return times(run.log(), "_before-profile read from") == 1; }));
    check("... and both rows are as they were", run.wait(kMost, [&] { const std::string now = readAll(run.menu / "VINCO_Settings.ini"); return now.find(god + "0") != std::string::npos && now.find(regen + "0") != std::string::npos; }));
    if (vtest::failed) std::puts(run.log().substr(0, 6000).c_str());
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 5) return std::puts("usage: settingsstarttest <pagerender.exe> <VINCO.asi> <source folder> <work folder>"), 2;
    if (held(argv[1], argv[2], fs::path(argv[4]) / "start") == kNoDirect2D) return vtest::skip("settingsstarttest", "Direct2D is missing");
    profiles(argv[1], argv[2], fs::path(argv[4]) / "profiles");
    return vtest::finish("settingsstarttest");
}
