// The settings file of the menu (menu/settings_file.h): its lines, a file that another program holds or writes, and when it is written by
// itself. With the folder of the source as argument also: the menu goes that way, and keeps the names of its parts in the performance log.
// No game. The same with the real menu: tests/settingsstarttest.cpp.
#include "../menu/settings_file.h"

#include <windows.h>

#include <chrono>

#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using vhsettings::Values;

namespace {

HANDLE hold(const fs::path& path) { return CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); }
int times(const std::string& text, const std::string& what) {
    int n = 0;
    for (size_t at = 0; (at = text.find(what, at)) != std::string::npos; at += what.size()) ++n;
    return n;
}
std::string said(const Values& values) {
    std::string out;
    for (const auto& [row, v] : values) out += row.substr(0, row.find('\x1f')) + "/" + row.substr(row.find('\x1f') + 1) + "=" + std::to_string(v.kind) + ":" + std::to_string(v.value) + " ";
    return out;
}
Values in(const std::string& text) {
    textcore::Lines lines = textcore::Lines::of(text);
    return vhsettings::valuesIn(lines);
}
// Somebody else writes the file, two seconds later than whoever wrote it last.
void byOthers(const vtest::TempFolder& folder, const fs::path& name, const std::string& text) {
    const fs::path path = folder.path() / name;
    std::error_code ec;
    const auto before = fs::last_write_time(path, ec);
    folder.put(name, text);
    if (!ec) fs::last_write_time(path, before + std::chrono::seconds(2));
}

void lines() {
    const std::string got = said(in("\xEF\xBB\xBF# notes\r\ntoggle\tME / Vitals\tGod mode\t1\r\n\r\nchoice\tCar\tPower\t-2\nchoice\tCar\tPower\t3\ntoggle\tME\tToo short\n"
                                    "switch\tME\tUnknown kind\t1\ntoggle\tME\tNo number\t1x\ntoggle\tME\tToo long\t1\t2\ntoggle\tME\t\t0"));
    check("four cells, a kind we know, a whole number; the last one of a row counts", got == "Car/Power=1:3 ME/=0:0 ME / Vitals/God mode=0:1 ME / Vitals/God mode  [Lab]=0:1 ", got);
    const std::string old = said(in("choice\tLook\tPanel colors\t2\n"));
    check("a row that has another name today is found under it", old == "Look/Panel colours=1:2 ", old);
    const Values out = in("toggle\tME\tSilent footsteps  [Lab]\t1\ntoggle\tME\tOne-shot kills (aimed target)  [Lab]\t1\n");
    check("a switch that left the Labs keeps its value", out.count("ME\x1fSilent footsteps") && out.at("ME\x1fSilent footsteps").value == 1, said(out));
    check("... also when it got another name since then", out.count("ME\x1fOne shot is enough") && out.at("ME\x1fOne shot is enough").value == 1, said(out));
    const Values into = in("toggle\tME\tNight vision\t1\n");
    check("... and one that went into them", into.count("ME\x1fNight vision  [Lab]") && into.at("ME\x1fNight vision  [Lab]").value == 1, said(into));
    for (const char* both : {"toggle\tME\tA  [Lab]\t1\ntoggle\tME\tA\t0\n", "toggle\tME\tA\t0\ntoggle\tME\tA  [Lab]\t1\n"})
        check("... but what the file says about a row itself counts more", said(in(both)) == "ME/A=0:0 ME/A  [Lab]=0:1 ", said(in(both)));
    const std::string choice = said(in("choice\tME\tMode  [Lab]\t2\n"));
    check("a choice is not carried over: its numbers may mean something else", choice == "ME/Mode  [Lab]=1:2 ", choice);
}

// A file that is not what the menu wrote: no line of it may stop the rest, and nothing comes out of a line that is not whole.
void damaged() {
    std::string wide = "\xFF\xFE";  // saved as "Unicode" by an editor: two bytes a letter
    for (const char c : std::string("toggle\tME\tGod mode\t1\r\n")) wide += c, wide += '\0';
    check("damaged: a file in UTF-16 has no line of ours", in(wide).empty(), said(in(wide)));
    std::string torn = "toggle\tME\tFirst\t1\n";
    torn += std::string("tog\0gle\tME\tZero\t1\ntoggle\tME\tZero in the number\t1\0\n", 51);
    torn += std::string(400000, 'x') + "\n" + std::string(400000, '\t') + "\n";  // a line without an end, and one of nothing but tabs
    torn += "toggle\tME\tToo big\t99999999999\nchoice\tME\tHex\t0x10\ntoggle\tME\tBlank\t 1\ntoggle\tME\tWords\ton\ntoggle\tME\tLast\t1\ntoggle\tME\tCut off\t";
    const Values some = in(torn);
    check("damaged: the whole lines before and behind are read", some.count("ME\x1f" "First") && some.count("ME\x1f" "Last") && some.at("ME\x1f" "Last").value == 1, said(some));
    bool none = true;
    for (const char* row : {"Zero", "Zero in the number", "Too big", "Hex", "Blank", "Words", "Cut off"}) none = none && !some.count(std::string("ME\x1f") + row);
    check("damaged: a zero byte, a number that is none or too large, a line that is cut off: no value", none && some.size() == 4, said(some));  // First and Last, each with its Lab twin
    // As version 1.0.0 wrote the file (its settingsText): kind, the page's heading, the row's caption, the value; one line a row, no notes.
    const Values old = in("toggle\tPLAYER / Me\tGod mode\t1\nchoice\tLook\tPanel colors\t2\ntoggle\tPLAYER / Me\tSilent footsteps  [Lab]\t0\nchoice\tVEHICLE / Drive\tSpeed limit\t3\n");
    check("a file of 1.0.0: every line is a value", old.count("PLAYER / Me\x1f" "God mode") && old.at("PLAYER / Me\x1f" "God mode").value == 1 && old.count("Look\x1f" "Panel colours") &&
                                                       old.at("Look\x1f" "Panel colours").kind == 1 && old.count("PLAYER / Me\x1f" "Silent footsteps") && old.count("VEHICLE / Drive\x1f" "Speed limit") &&
                                                       old.at("VEHICLE / Drive\x1f" "Speed limit").value == 3, said(old));
}

// A file that gives no value and is not ours: a copy is put aside before anything is written over it (2026-12-26).
void nobodyCanRead() {
    std::string wide = "\xFF\xFE";
    for (const char c : std::string("toggle\tME\tGod mode\t1\r\n")) wide += c, wide += '\0';
    check("unreadable: UTF-16 and other bytes are, an empty file, blank lines and a file of ours without a row are not",
          vhsettings::unreadable(wide) && vhsettings::unreadable("\xEF\xBB\xBF") && vhsettings::unreadable("{\"a\": 1}") && !vhsettings::unreadable("") && !vhsettings::unreadable(" \r\n\t\n") &&
              !vhsettings::unreadable("# VINCO saved settings: kind<TAB>page<TAB>row<TAB>value (toggle 0/1, choice index). Put back at start.\n"));
    const vtest::TempFolder folder("settingsfiletest-odd");
    const fs::path name = "VINCO_Settings.ini", path = folder.path() / name;
    using Odd = vhsettings::File::Odd;
    const auto look = [&](vhsettings::File& file, fs::path* copy) {
        textcore::Lines lines = file.read(path);
        return file.odd(path, vhsettings::valuesIn(lines).size(), copy);
    };
    vhsettings::File file;
    fs::path copy;
    check("no file: nothing odd", look(file, &copy) == Odd::no && copy.empty());
    folder.put(name, "# VINCO saved settings: kind<TAB>page<TAB>row<TAB>value (toggle 0/1, choice index). Put back at start.\n");
    check("a file of ours without a row: nothing odd, no copy", look(file, &copy) == Odd::no && !fs::exists(folder.path() / "VINCO_Settings.unreadable.ini"));
    folder.put(name, "toggle\tME\tGod mode\t1\n");
    check("a file with a value: nothing odd", look(file, &copy) == Odd::no);
    folder.put(name, wide);
    check("UTF-16: a copy lies beside it, byte for byte", look(file, &copy) == Odd::aside && copy.filename() == "VINCO_Settings.unreadable.ini" && folder.read("VINCO_Settings.unreadable.ini") == wide, copy.filename().string());
    check("... and then the rows may be written", file.write(path, "toggle\tME\tGod mode\t0\n") && folder.read("VINCO_Settings.unreadable.ini") == wide);
    folder.put(name, wide);
    check("the same text again: no second copy", look(file, &copy) == Odd::aside && copy.filename() == "VINCO_Settings.unreadable.ini" && !fs::exists(folder.path() / "VINCO_Settings.unreadable-2.ini"));
    folder.put(name, wide + "x");
    check("another one: the first copy stays, this one is the second", look(file, &copy) == Odd::aside && copy.filename() == "VINCO_Settings.unreadable-2.ini" && folder.read("VINCO_Settings.unreadable.ini") == wide &&
                                                                           folder.read("VINCO_Settings.unreadable-2.ini") == wide + "x", copy.filename().string());
    // No copy can be made: every name is taken by something that is no file.
    const vtest::TempFolder full("settingsfiletest-full");
    const fs::path there = full.path() / name;
    fs::create_directories(full.path() / "VINCO_Settings.unreadable.ini");
    for (int n = 2; n <= 9; ++n) fs::create_directories(full.path() / ("VINCO_Settings.unreadable-" + std::to_string(n) + ".ini"));
    full.put(name, wide);
    vhsettings::File alone;
    textcore::Lines lines = alone.read(there);
    check("no copy can be made: the file is left alone", alone.odd(there, vhsettings::valuesIn(lines).size(), &copy) == Odd::alone && copy.empty() && !alone.write(there, "toggle\tME\tGod mode\t0\n") && full.read(name) == wide);
    full.put(name, "toggle\tME\tGod mode\t1\n");
    textcore::Lines good = alone.read(there);
    check("... until it has been read anew and can be read", alone.odd(there, vhsettings::valuesIn(good).size(), &copy) == Odd::no && alone.write(there, "toggle\tME\tGod mode\t0\n") && full.read(name) == "toggle\tME\tGod mode\t0\n");
}

void held() {
    const vtest::TempFolder folder("settingsfiletest");
    const fs::path name = "VINCO_Settings.ini", path = folder.path() / name;
    const std::string mine = "toggle\tME\tGod mode\t1\ntoggle\tME\tNever wanted\t1\n", start = "toggle\tME\tGod mode\t0\ntoggle\tME\tNever wanted\t0\n";
    {
        vhsettings::File file;
        file.read(path);
        check("no file yet: nothing is missing, and it is made", !file.unread() && !file.behind(path) && !file.due(path, 1000) && file.write(path, mine) && folder.read(name) == mine);
        check("what the menu wrote itself is no change", !file.behind(path) && !file.due(path, 2000) && !file.due(path, 9000));
    }
    vhsettings::File file;
    const HANDLE other = hold(path);
    check("another program holds it", other != INVALID_HANDLE_VALUE);
    file.read(path);
    check("held at the start: that is known", file.unread() && file.behind(path));
    check("... and nothing is written over it", !file.write(path, start));
    check("... it is time to look again once a second", file.due(path, 5000) && !file.due(path, 5250) && !file.due(path, 5999) && file.due(path, 6000));
    CloseHandle(other);
    check("free again, but not read yet: still nothing is written over it", !file.write(path, start) && folder.read(name) == mine, folder.read(name));
    textcore::Lines lines = file.read(path);
    check("read now: all values, and it may be written", said(vhsettings::valuesIn(lines)) == "ME/God mode=0:1 ME/God mode  [Lab]=0:1 ME/Never wanted=0:1 ME/Never wanted  [Lab]=0:1 " && !file.behind(path) && file.write(path, mine));

    // Somebody else changes it while the game runs, and still holds it when the menu looks.
    const std::string theirs = "toggle\tME\tInvisible\t1\n";
    byOthers(folder, name, theirs);
    check("changed by somebody else: nothing is written over it", file.behind(path) && !file.write(path, start) && folder.read(name) == theirs, folder.read(name));
    check("... it is read when it has stayed the same for half a second", !file.due(path, 20000) && !file.due(path, 20499) && file.due(path, 20500));
    const HANDLE again = hold(path);
    file.read(path);
    CloseHandle(again);
    check("... held just then: the change is not forgotten", file.unread() && !file.write(path, start) && file.due(path, 20750) && folder.read(name) == theirs, folder.read(name));
    textcore::Lines late = file.read(path);
    check("... and read a moment later", said(vhsettings::valuesIn(late)) == "ME/Invisible=0:1 ME/Invisible  [Lab]=0:1 " && !file.behind(path) && !file.due(path, 30000));
    byOthers(folder, name, start);
    file.due(path, 40000);
    byOthers(folder, name, mine);
    check("written twice: the half second begins again", !file.due(path, 40600) && file.due(path, 41100));
    file.read(path);
    fs::remove(path);
    check("deleted: no change to read, and the next write makes it", !file.behind(path) && !file.due(path, 50000) && file.write(path, mine) && folder.read(name) == mine);
}

void meanwhile() {
    const int god = 0, never = 0, power = 0, more = 0;  // only their places count
    const vhsettings::Stands before{{&god, 0}, {&never, 0}, {&power, 2}};
    check("nothing was set", vhsettings::changed(before, before).empty());
    check("the row that stands differently now was set, also when another page stands before it", vhsettings::changed(before, {{&power, 2}, {&god, 1}, {&never, 0}}) == std::vector<const void*>{&god});
    check("a row that was not there before is not the player's doing, nor is one that has gone", vhsettings::changed(before, {{&god, 0}, {&more, 1}, {&power, 2}}).empty());
}

void keepClock() {
    vhsettings::KeepClock clock;
    check("the first look is what the file says", !clock.due(7, 1000) && !clock.due(7, 99000));
    check("three seconds after the last change", !clock.due(8, 100000) && !clock.due(9, 102000) && !clock.due(9, 104999) && clock.due(9, 105000));
    check("written: quiet again", !clock.wrote(true, 105000) && !clock.due(9, 200000));
    check("changed and back again: nothing to write", !clock.due(8, 200000) && !clock.due(9, 201000) && !clock.due(9, 209000));
    check("a write that fails is told once", !clock.due(8, 300000) && clock.due(8, 303000) && clock.wrote(false, 303000) && !clock.due(8, 305999) && clock.due(8, 306000) && !clock.wrote(false, 306000));
    uint64_t now = 306000, tries = 0, longest = 0, last = now;
    for (; now < 306000 + 600000; now += 500)
        if (clock.due(8, now)) longest = (std::max)(longest, now - last), last = now, ++tries, clock.wrote(false, now);
    check("... and tried again less and less often, but at least once a minute", tries >= 10 && tries <= 16 && longest <= 60000, std::to_string(tries) + " tries, longest wait " + std::to_string(longest));
    check("... another change begins anew", !clock.due(5, now) && !clock.due(5, now + 2999) && clock.due(5, now + 3000) && !clock.wrote(true, now + 3000) && !clock.due(5, now + 99000));
    vhsettings::KeepClock late;
    late.owe();
    check("rows that differ from the file since before the first look are written", !late.due(1, 1000) && late.due(1, 4000) && !late.wrote(true, 4000) && !late.due(1, 9000));
    vhsettings::KeepClock early;
    check("what the menu sets by itself after a load is nothing to write", !early.due(1, 1000) && !early.due(2, 8000) && !early.begun() && !early.due(2, 13000) && early.begun() && !early.due(2, 60000));
    vhsettings::KeepClock set;
    check("a row the player sets in the first seconds is written three seconds later", !set.due(1, 1000) && (set.owe(), !set.due(2, 6000)) && !set.due(2, 8999) && set.due(2, 9000) && !set.wrote(true, 9000) && !set.due(2, 60000));
    vhsettings::KeepClock back;
    check("... also when it stands as before by then: the file may say something else", (back.owe(), !back.due(1, 1000)) && back.due(1, 4000));
    vhsettings::KeepClock forgotten;
    forgotten.owe();
    check("forgotten before the first write: what the player has set is not written any more", !forgotten.due(1, 1000) && (forgotten.settled(1), !forgotten.due(1, 4000)) && !forgotten.due(1, 99000));
    forgotten.settled(2);
    check("forgotten later, and the rows count otherwise by that: nothing is written", !forgotten.due(2, 100000) && !forgotten.due(2, 199000));
    check("... until the player changes a row again", !forgotten.due(3, 200000) && forgotten.due(3, 203000) && !forgotten.wrote(true, 203000));
    forgotten.menuSet(3, 4);
    check("what the menu sets by itself later is nothing to write", !forgotten.due(4, 204000) && !forgotten.due(4, 299000));
    check("... but what the player has set just before still is", !forgotten.due(5, 300000) && (forgotten.menuSet(5, 6), !forgotten.due(6, 301000)) && forgotten.due(6, 304000));
    vhsettings::KeepClock start;
    start.settled(1);
    check("forgotten before the first look: the menu may still set a row or two", !start.due(1, 1000) && !start.due(2, 8000) && !start.due(2, 13000) && !start.due(2, 99000));
    vhsettings::KeepClock owed;
    owed.owe(), owed.menuSet(0, 1);
    check("a row the player has set before the first look stays owed", !owed.due(1, 1000) && owed.due(1, 4000));

    // The end is near: hurry()
    vhsettings::KeepClock end;
    end.due(1, 1000), end.due(1, 20000);
    check("at the end: a change that waits is due at once", !end.due(2, 21000) && (end.hurry(), end.due(2, 21001)) && !end.wrote(true, 21001) && !end.due(2, 21002));
    check("... also one that nobody has looked at yet, and every later one", end.due(3, 21003) && !end.wrote(true, 21003) && end.due(4, 21004));
    check("... a write that fails is not tried again in every look, but once more when the end is there", end.wrote(false, 21004) && !end.due(4, 21005) && !end.due(4, 24003) && (end.hurry(), end.due(4, 24003)));
    vhsettings::KeepClock none;
    none.due(1, 1000), none.due(1, 20000), none.hurry();
    check("at the end: nothing was changed, nothing is written", !none.due(1, 21000));
    vhsettings::KeepClock first;
    first.due(1, 1000), first.hurry();
    check("... nor in the first seconds, when only the menu has set something", !first.due(2, 5000) && !first.due(3, 5001));
    first.owe();
    check("... but then what the player has set is", first.due(3, 5002) && !first.wrote(true, 5002) && !first.due(3, 5003));
    vhsettings::KeepClock gone;
    gone.due(1, 1000), gone.due(1, 20000), gone.due(2, 21000), gone.settled(3), gone.hurry();
    check("... what was forgotten does not come back, nor does what the menu has set itself", !gone.due(3, 21500) && (gone.menuSet(3, 4), !gone.due(4, 21501)));
    vhsettings::KeepClock never;
    never.hurry();
    check("... nor before the clock has ever looked", !never.due(1, 1000));
}

// How the menu goes that way, and the names its parts have in the performance log: tables of two versions are laid side by side, so a
// part keeps the name it had, whatever its function is called today.
void source(const fs::path& root) {
    std::string all;
    for (const auto& e : fs::recursive_directory_iterator(root / "menu")) {
        const auto end = e.path().extension();
        std::string text;
        if ((end == ".h" || end == ".inc" || end == ".cpp") && filecore::readWhole(e.path(), text) == filecore::Read::done) all += text;
    }
    check("the source is there", all.size() > 1000000, std::to_string(all.size()));
    check("every way to set a row yourself is told apart from what the menu sets: the menu, a key of a row, the pause menu, the assistant, its interface, the status that a mod's values need", times(all, "const ByYourHand hand") == 7);
    check("VINCO_Settings.ini is read and written in one place each", times(all, ".read(menuFile(L\"VINCO_Settings.ini\"))") == 1 && times(all, ".write(menuFile(L\"VINCO_Settings.ini\"),") == 1);
    std::string missing;
    for (const char* name : {"held.guardLotsForLoads", "held.librarySpawns", "held.tickRun", "held.tickPhoneGuard", "held.tickAimMemory", "held.tickTopSpeed", "held.tickWaypointTeleport", "held.tickLabsFrame",
                             "held.tickSignals", "held.tickWardrobeCheck", "held.tickPlatform", "held.tickArmour", "held.tickStory", "held.tickGarageExperiment",
                             "held.svc.tick", "held.vhuni.tick", "held.vhtrain.tick", "held.vhheight.tick", "held.vhother.tick", "held.noKeyTick", "held.every500ms", "held.tickLabsSlow"})
        if (times(all, std::string("(\"") + name + "\"") != 1) missing += std::string(name) + " ";
    check("the parts keep their names in the performance log", missing.empty(), missing);
}
}  // namespace

int main(int argc, char** argv) {
    lines();
    damaged();
    nobodyCanRead();
    held();
    meanwhile();
    keepClock();
    if (argc > 1) source(argv[1]);
    return vtest::finish("settingsfiletest");
}
