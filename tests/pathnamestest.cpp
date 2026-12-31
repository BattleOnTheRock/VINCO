// Names that come from outside and become a part of a path (menu/file_core.h: deviceName, oneStep, asFileName), and the places that read
// such a name out of a file: where a store is put back after a load that broke off (menu/save_states.h), and the way back of the round
// "does it last?" (menu/keep_round.h). Then what this compiler's library does with a junction inside a folder that is walked or removed:
// the menu relies on it. No game.
#include "../menu/file_core.h"
#include "../menu/keep_round.h"
#include "../menu/save_states.h"

#include <cstdlib>
#include <string>

#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;

namespace {
struct NoMenu : vhsave::Side {  // only fileOf is asked
    vhsave::Texts stores() override { return {}; }
    void putStores(const vhsave::Texts&) override {}
    bool files(vhsave::Slots&) override { return false; }
    void event(const std::string&) override {}
    bool ask(const vhsave::Question&, std::function<void(const std::string&, bool)>) override { return false; }
    void tell(const std::string&) override {}
    void log(const std::string&) override {}
};

void names() {
    using filecore::asFileName, filecore::deviceName, filecore::oneStep;
    for (const char* name : {"taxi", "better-life", "My mod (2)", " leading blank", "caf\xC3\xA9", "a.b.c", "store.json", "...a", "console", "com", "com10", "lpt", "nulls", "con1", "a.con"})
        check(std::string("one step: ") + name, oneStep(name) && !deviceName(name));
    for (const char* name : {"", ".", "..", "a/b", "a\\b", "..\\x", "C:", "C:\\Windows", "\\\\?\\C:\\x", "\\\\server\\share", "name:stream", "a.txt::$DATA", "a.", "a ", "a. .", "a\tb", "a\nb", "a*", "a?", "a\"b", "a<b", "a>b", "a|b"})
        check(std::string("no step: [") + name + "]", !oneStep(name));
    for (const char* name : {"CON", "con", "Nul", "PRN", "aux", "COM1", "com9", "COM0", "LPT1", "lpt9", "nul.txt", "con.tar.gz", "NUL .txt", "COM1.json", "aux:stream", "CONIN$", "conout$", "COM\xC2\xB9", "lpt\xC2\xB3.txt"})
        check(std::string("a device, so no step: ") + name, deviceName(name) && !oneStep(name));
    check("no step: longer than Windows takes", oneStep(std::string(255, 'a')) && oneStep(std::string(765, 'a')) && !oneStep(std::string(766, 'a')));
    check("typed: an ordinary name stays", asFileName("My beach house 2") == "My beach house 2" && asFileName("caf\xC3\xA9 - night") == "caf\xC3\xA9 - night");
    check("typed: what Windows does not take becomes _", asFileName("a/b\\c:d*e?f\"g<h>i|j\tk") == "a_b_c_d_e_f_g_h_i_j_k", asFileName("a/b\\c:d*e?f\"g<h>i|j\tk"));
    check("typed: dots and blanks at the end go", asFileName("house. . ") == "house" && asFileName("..") == "" && asFileName(" . ") == "" && asFileName("") == "");
    check("typed: a device gets a line in front", asFileName("CON") == "_CON" && asFileName("nul") == "_nul" && asFileName("com1.old") == "_com1.old" && asFileName("NUL .") == "_NUL");
    check("typed: a way out of the folder is none any more", asFileName("..\\..\\x") == ".._.._x" && oneStep(asFileName("..\\..\\x")) && asFileName("C:\\x") == "C__x");
    const std::string longName = std::string(78, 'a') + "\xC3\xA9\xC3\xA9";  // 82 bytes, the cut falls into a letter
    check("typed: cut between two letters", asFileName(longName) == std::string(78, 'a') + "\xC3\xA9" && asFileName(std::string(79, 'a') + "\xC3\xA9") == std::string(79, 'a') &&
                                                asFileName(std::string(200, 'b')).size() == 80);
    for (const char* typed : {"CON", "a/b", "x. .", "..", "lpt1.txt", "a:b", "\x01\x02", "nul .a"})
        check(std::string("typed: the answer is one step or nothing: ") + typed, asFileName(typed).empty() || oneStep(asFileName(typed)), asFileName(typed));
}

// A way back that broke off names the mods whose stores it puts back. The names stand in a file.
void storeHome(const vtest::TempFolder& folder) {
    const fs::path scripts = folder.path() / "game" / "scripts";
    folder.put("game/scripts/taxi/main.lua", "x"), folder.put("game/other/readme.txt", "x");
    NoMenu side;
    check("store home: a mod that is there", side.fileOf("taxi", scripts) == scripts / "taxi" / "store.json");
    check("store home: a mod that is gone has none", side.fileOf("pet", scripts).empty());
    for (const char* name : {"..", ".", "../other", "..\\other", "taxi/..", "taxi\\..\\..\\other", "taxi.", "taxi ", "taxi:stream", "CON", "nul"})
        check(std::string("store home: no way out of the mods' folder: ") + name, side.fileOf(name, scripts).empty(), side.fileOf(name, scripts).u8string());
    const std::string whole = (folder.path() / "game" / "other").u8string();
    check("store home: a whole path is no mod", side.fileOf(whole, scripts).empty() && side.fileOf("\\\\?\\" + whole, scripts).empty(), whole);
}

// The round's way back writes every line of whole.txt to its place. A line that leads elsewhere is not written and counts as a fault.
void roundBack(const vtest::TempFolder& folder) {
    const fs::path game = folder.path() / "round" / "game", aside = folder.path() / "round" / "aside";
    folder.put("round/game/scripts/taxi/store.json", "{\"fares\":3}"), folder.put("round/game/VINCO/VINCO_Cars.txt", "one|0x1|\n");
    const vhround::Aside a{game, aside};
    std::string why;
    check("round: the copies are made", a.take(&why) && a.there(), why);
    folder.put("round/game/scripts/taxi/store.json", "{\"fares\":9}");
    check("round: the way back puts the store back", a.back(&why) && folder.read("round/game/scripts/taxi/store.json") == "{\"fares\":3}" && !a.there(), why);
    check("round: a second set of copies", a.take(&why), why);
    folder.put("round/aside/files/VINCO/../../outside.txt", "not the player's");  // lies at round/aside/outside.txt
    folder.put("round/aside/whole.txt", folder.read("round/aside/whole.txt") + "VINCO/../../outside.txt\nscripts/taxi/../../../outside2.txt\n" + (folder.path() / "round" / "abs.txt").u8string() + "\n");
    folder.put("round/game/scripts/taxi/store.json", "{\"fares\":9}");
    const bool back = a.back(&why);
    check("round: a line that leads out of the game's folder is not written", !fs::exists(folder.path() / "round" / "outside.txt") && !fs::exists(folder.path() / "outside2.txt") &&
                                                                                  !fs::exists(folder.path() / "round" / "abs.txt"));
    check("round: it says which lines, and keeps the copies", !back && why.find("outside.txt") != std::string::npos && a.there(), why);
    check("round: the lines that are the player's are put back all the same", folder.read("round/game/scripts/taxi/store.json") == "{\"fares\":3}");
    for (const char* way : {"scripts/taxi/store.json", "VINCO/VINCO_Cars.txt", "VINCO/save-states/0123456789abcdef-12", "VINCO/account-book.txt"})
        check(std::string("round: a line of its own list: ") + way, vhround::Aside::ours(way));
    for (const char* way : {"", "scripts", "other/x", "scripts/", "scripts//store.json", "scripts/../x", "VINCO/..", "VINCO/a:b", "VINCO/nul", "/scripts/x", "VINCO\\..\\x", "C:/x", "scripts/taxi/store.json/"})
        check(std::string("round: no line of its list: [") + way + "]", !vhround::Aside::ours(way));
}

// A junction inside a folder: Windows makes one without special rights, and it may lead anywhere. Walking a folder must not go through it,
// and removing a folder must not empty what it leads to.
void junctions(const vtest::TempFolder& folder) {
    const fs::path target = folder.path() / "elsewhere", mod = folder.path() / "mod", link = mod / "parts";
    folder.put("elsewhere/private.txt", "somebody's"), folder.put("mod/main.lua", "x");
    const std::string order = "cmd /c mklink /J \"" + link.string() + "\" \"" + target.string() + "\" >nul 2>&1";
    std::error_code e;
    if (std::system(order.c_str()) != 0 || !fs::exists(link / "private.txt", e)) {
        std::printf("note  no junction could be made here: what the library does with one was not tried\n");
        return;
    }
    check("junction: it is no folder for one who asks without following it", !fs::is_directory(fs::symlink_status(link, e)));
    int files = 0, through = 0;
    for (fs::recursive_directory_iterator it(mod, e), end; !e && it != end; it.increment(e)) files += it->is_regular_file(e), through += it->path().filename() == "private.txt";
    check("junction: a walk through all folders does not go through it", files == 1 && through == 0, std::to_string(files) + " files, " + std::to_string(through) + " behind the junction");
    int plain = 0;
    for (fs::directory_iterator it(mod, e), end; !e && it != end; it.increment(e)) plain += it->is_regular_file(e);
    check("junction: it counts as no file in its folder", plain == 1);
    fs::remove_all(mod, e);
    check("junction: removing the folder leaves what it led to", !fs::exists(mod, e) && folder.read("elsewhere/private.txt") == "somebody's");
}
}  // namespace

int main() {
    const vtest::TempFolder folder("pathnamestest");
    names();
    storeHome(folder);
    roundBack(folder);
    junctions(folder);
    return vtest::finish("pathnamestest");
}
