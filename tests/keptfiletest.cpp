// Files of the player's own things (menu/kept_file.h): one that is held at the start is never written over. With the folder menu/ of the
// source as argument also: the lists are read and written that way, and no settings file is opened for writing in its place. No game.
#include "../menu/kept_file.h"
#include "../menu/mod_index.h"

#include <windows.h>

#include <initializer_list>

#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;

namespace {
int count(textcore::Lines lines) {
    int n = 0;
    for (std::string_view line; lines.next(line);) ++n;
    return n;
}
void source(const fs::path& menu) {
    std::string all, inPlace;
    for (const auto& e : fs::recursive_directory_iterator(menu)) {
        const auto end = e.path().extension();
        std::string text;
        if ((end != ".h" && end != ".inc" && end != ".cpp") || filecore::readWhole(e.path(), text) != filecore::Read::done) continue;
        all += text;
        auto lines = textcore::Lines::of(text);
        for (std::string_view line; lines.next(line);)
            if (line.find("ofstream") != std::string_view::npos && line.find("menuFile(L\"VINCO_") != std::string_view::npos) inPlace += std::string(line) + " ";
    }
    check("the source is there", all.size() > 1000000, std::to_string(all.size()));
    check("no file beside the menu is written in its place", inPlace.empty(), inPlace);
    for (const std::string name : {"Pins.ini", "Recent.ini", "RowKeys.ini", "Looks.ini", "Widgets.ini", "MyVehicles.tsv", "Sets.ini", "ModLibrary.ini", "Cars.txt", "People.txt", "WeaponBuilds.ini", "Keys.ini", "TestResults.ini", "Theme.ini"}) {
        const std::string file = "(menuFile(L\"VINCO_" + name + "\")";
        check("a held one is left alone: " + name, (all.find(".read" + file) != std::string::npos || all.find(".readNamed" + file) != std::string::npos) && all.find(".write" + file) != std::string::npos &&
                                                        all.find("writeFileAtomic" + file) == std::string::npos && all.find("Lines file" + file) == std::string::npos &&
                                                        all.find("ifstream in" + file) == std::string::npos);
    }
    check("a held one is left alone: Stats.ini", all.find("g_file.read(statsPath(), ") != std::string::npos && all.find("g_file.write(statsPath(), ") != std::string::npos &&
                                                     all.find("in(statsPath())") == std::string::npos);
    // A list with a most (500 saved cars): the lines beyond it are not known to the menu, so the file is not written short, and the menu
    // itself saves no car beyond the most.
    check("a list with a most is not written short: Cars.txt", all.find("if (g_cars.size() >= kMostCars) return g_carsFile.leftOut();") != std::string::npos &&
                                                                   all.find("if (g_cars.size() >= kMostCars) return notify(kCarsFull);") != std::string::npos);
    std::string narrow;  // a folder with letters the code page does not know: as narrow text its path throws
    auto lines = textcore::Lines::of(all);
    for (std::string_view line; lines.next(line);)
        if (line.find("vhlang::load") != std::string_view::npos && line.find("string()") != std::string_view::npos) narrow += std::string(line) + " ";
    check("the tables of texts are asked for with a path", narrow.empty(), narrow);
}
}  // namespace

int main(int argc, char** argv) {
    const vtest::TempFolder folder("keptfiletest");
    const fs::path path = folder.path() / "VINCO_RowKeys.ini";
    const std::string mine = "# keys\n65\t0\t0\tPLAYER / Me\tGod mode\t\n66\t0\t0\tPLAYER / Me\tHeal\t\n";
    {
        KeptFile first;
        check("no file yet: empty, and it is made", count(first.read(path)) == 0 && !first.unread() && first.write(path, mine) && folder.read(path.filename()) == mine);
    }
    {
        KeptFile start;
        const HANDLE other = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        check("another program holds it", other != INVALID_HANDLE_VALUE);
        check("held at the start: no lines, and that is known", count(start.read(path)) == 0 && start.unread());
        CloseHandle(other);
        check("the one new key does not take the others away", !start.write(path, "67\t0\t0\tx\ty\t\n") && folder.read(path.filename()) == mine, folder.read(path.filename()));
        check("asked again when it is free: all lines, and it may be written", count(start.read(path)) == 2 && !start.unread() && start.write(path, mine));
        KeptFile next;
        check("the next start has them again", count(next.read(path)) == 2 && !next.unread() && next.write(path, "new\n") && folder.read(path.filename()) == "new\n");
        folder.put(path.filename(), "");
        check("an empty file was read", count(next.read(path)) == 0 && !next.unread());
    }
    {  // a list with a most: what the reader left out stays in the file
        const fs::path cars = folder.path() / "VINCO_Cars.txt";
        const std::string three = "one|0x1|\ntwo|0x2|\nthree|0x3|\n";
        folder.put(cars.filename(), three);
        KeptFile file;
        int taken = 0;
        const auto two = [&](std::string_view) { taken < 2 ? void(++taken) : file.leftOut(); };
        check("a list with a most: read, two of three taken", file.readNamed(cars, two) && taken == 2 && file.cut());
        check("a list with a most: the third line is not written away", !file.write(cars, "one|0x1|\ntwo|0x2|\n") && folder.read(cars.filename()) == three, folder.read(cars.filename()));
        KeptFile whole;
        int all3 = 0;
        check("a list with a most: all lines taken, so it may be written", whole.readNamed(cars, [&](std::string_view) { ++all3; }) && all3 == 3 && !whole.cut() && whole.write(cars, "one|0x1|\n") &&
                                                                               folder.read(cars.filename()) == "one|0x1|\n");
    }
    {  // the mod library's file, as menu/mod_library.inc reads and writes it
        const fs::path ini = folder.path() / "VINCO_ModLibrary.ini";
        const std::string mods = "# a note\nsingle=1\nfavourite=pet\nfold=pet|Advanced|1\nset=Evening|pet:on,crew:off\n";
        folder.put(ini.filename(), mods);
        KeptFile file;
        std::string text;
        const auto take = [&text](std::string_view line) { (text += line) += '\n'; };
        const HANDLE other = CreateFileW(ini.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        check("mod library: held at the first look, so no change is taken", other != INVALID_HANDLE_VALUE && !file.read(ini, take) && !file.known());
        vhmods::Library hasty;
        hasty.favourites.insert("sleep");
        CloseHandle(other);
        check("mod library: a write all the same leaves the file as it is", !file.write(ini, vhmods::writeLibrary(hasty)) && folder.read(ini.filename()) == mods);
        check("mod library: the next look has everything", file.read(ini, take) && vhmods::writeLibrary(vhmods::parseLibrary(text)) == vhmods::writeLibrary(vhmods::parseLibrary(mods)));
        vhmods::Library lib = vhmods::parseLibrary(text);
        lib.favourites.insert("sleep");
        check("mod library: a new favourite beside the old ones", file.write(ini, vhmods::writeLibrary(lib)));
        lib = vhmods::parseLibrary(folder.read(ini.filename()));
        check("mod library: nothing is lost", lib.single && lib.favourites.count("pet") && lib.favourites.count("sleep") && lib.folds.size() == 1 && lib.sets.size() == 1 && lib.sets[0].name == "Evening");
    }
    {  // the end of the release test (menu/game_state.inc), while another program holds the file of the widgets
        const fs::path ini = folder.path() / "VINCO_Widgets.ini", copy = folder.path() / "VINCO_Widgets.before-test.ini";
        KeptFile file;
        CopyBeside beside;
        const auto tick = [&](uint64_t now, const char* text = "mine") { beside.tick(file, ini, text, copy, now); };
        folder.put(ini.filename(), "of the test"), file.read(ini);
        check("copy: it holds the text from before the test", beside.make(copy, "mine") && folder.read(copy.filename()) == "mine");
        tick(1000);
        check("copy: during the test it stays, and so does the file", fs::exists(copy) && !beside.goes() && folder.read(ini.filename()) == "of the test");
        HANDLE other = CreateFileW(ini.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        check("copy: the test is over, but the file is held", other != INVALID_HANDLE_VALUE && !file.write(ini, "mine"));
        beside.mayGo(), tick(1000), tick(1500);
        check("copy: then it stays", beside.goes() && folder.read(copy.filename()) == "mine");
        CloseHandle(other);
        tick(1501);
        check("copy: it does not try in every tick", folder.read(ini.filename()) == "of the test");
        tick(2500);
        check("copy: the file is free: yours is written", folder.read(ini.filename()) == "mine");
        other = CreateFileW(copy.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        beside.look(), tick(2501);
        check("copy: held itself, it is not forgotten", beside.goes() && fs::exists(copy));
        CloseHandle(other);
        file.write(ini, "changed since"), beside.look(), tick(2502, "changed since");
        check("copy: it goes when the newest text is on the disk, and that one stays", !beside.goes() && !fs::exists(copy) && folder.read(ini.filename()) == "changed since");
        tick(99'000);
        check("copy: afterwards nothing more is written", folder.read(ini.filename()) == "changed since");
    }
    if (argc > 1) source(argv[1]);
    return vtest::finish("keptfiletest");
}
