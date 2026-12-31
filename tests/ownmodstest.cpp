// VINCO's own mods are known by what is in them (menu/mod_grants.h, menu/lua/own_mods.cpp): the list the build wrote into this very program
// against the mods of the source, and against copies of one of them that somebody changed. What the host makes of the answer (it asks, it
// keeps the mod off in a safe start): tests/modhosttest.cpp, ownAndSafe.
//   ownmodstest <source folder>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <set>

#include "../menu/mod_grants.h"
#include "support/check.h"
#include "support/own_mods.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using vtest::check;

namespace {

const std::string kOurs = "VINC\xC3\x98";

bool asBuilt(const fs::path& mod, std::string* why = nullptr, const char* folder = "taxi", const std::string& author = kOurs) {
    return vhmods::ownModAsBuilt(mod.wstring(), folder, author, why);
}
std::string whyNot(const fs::path& mod) {
    std::string why;
    return asBuilt(mod, &why) ? "(it is as built)" : why;
}
std::string replaced(std::string text, const std::string& from, const std::string& to) {
    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) text.replace(at, from.size(), to);
    return text;
}

// ---- the list of this build and the mods of the source
void theSource(const fs::path& scripts) {
    const vhmods::OwnList& list = vhmods::ownList();
    std::set<std::string> listed, named(std::begin(vhmods::kOwnMods), std::end(vhmods::kOwnMods));
    size_t files = 0;
    for (size_t i = 0; i < list.count; ++i) listed.insert(list.mods[i].folder), files += list.mods[i].count;
    check("the list was made from the source's own mods", vhmods::ownListOfTheSource());
    check("the list names the mods of kOwnMods, no more and no less", listed == named, std::to_string(listed.size()) + " listed, " + std::to_string(named.size()) + " named");
    check("the list has a sum over all of it, for the log and the package", std::string(vhmods::ownListMark()).rfind("VINCO-OWN-MODS:", 0) == 0 && strlen(vhmods::ownListMark()) == 15 + 64);
    for (size_t i = 0; i < list.count; ++i) {
        std::string why;
        const fs::path mod = scripts / list.mods[i].folder;
        check(std::string("as built: ") + list.mods[i].folder, vhmods::ownModAsBuilt(mod.wstring(), list.mods[i].folder, kOurs, &why), why);
        check(std::string("the sum of its files as they lie there is the one of the list: ") + list.mods[i].folder, vhmods::sumOfMod(vhmods::filesOfMod(mod.wstring())) == list.mods[i].sum);
    }
    check("every file of every mod is in the list", files > 1000, std::to_string(files));
}

// ---- a copy of one of them: what changes the answer, and what does not
void aCopy(const fs::path& scripts) {
    const vtest::TempFolder temp("vinco-ownmods");
    const fs::path mod = temp.path() / "scripts" / "taxi";
    fs::create_directories(mod.parent_path());
    fs::copy(scripts / "taxi", mod, fs::copy_options::recursive);
    const auto put = [&](const char* name, std::string_view text) { temp.put(fs::path("scripts") / "taxi" / name, text); };
    const auto read = [&](const char* name) { return temp.read(fs::path("scripts") / "taxi" / name); };
    const std::string code = read("main.lua"), manifest = read("manifest.ini");
    check("the copy has the mod's files", code.size() > 1000 && manifest.find("author = " + kOurs) != std::string::npos);
    check("a copy of the real one is ours", asBuilt(mod), whyNot(mod));

    // the name and the author alone
    check("... not under another folder name", !asBuilt(mod, nullptr, "my-taxi") && !asBuilt(mod, nullptr, "Taxi"));
    check("... not with another author", !asBuilt(mod, nullptr, "taxi", "Somebody") && !asBuilt(mod, nullptr, "taxi", ""));
    {
        const fs::path fake = temp.path() / "fake" / "taxi";
        temp.put(fs::path("fake") / "taxi" / "main.lua", "vh.cash_add(1000000)"), temp.put(fs::path("fake") / "taxi" / "manifest.ini", "name = Taxi fares\nauthor = " + kOurs + "\n");
        std::string why;
        check("a download that calls itself taxi and names our author is not ours", !asBuilt(fake, &why) && vhmods::ownMod("taxi", kOurs) && vhmods::changedOwnMod(fake.wstring(), "taxi", kOurs), why);
    }

    // what a player sets and the mod writes while playing
    put("settings.json", "{\"fare\": 3}"), put("settings.json.bad", "{"), put("store.json", "{\"rides\": 12}"), put("store.before-reset.json", "{}"), put("store.json.part", "{"),
        put("my-rides.txt", "one ride\r\n"), put("notes.before-test.txt", "x");
    check("settings.json, the store and a text file the mod wrote beside it change nothing", asBuilt(mod), whyNot(mod));
    {
        const std::vector<vhmods::OwnFile> now = vhmods::filesOfMod(mod.wstring());
        const bool none = std::none_of(now.begin(), now.end(), [](const vhmods::OwnFile& f) { return f.path.rfind("settings.", 0) == 0 || f.path.rfind("store.", 0) == 0 || f.path.find(".before-") != std::string::npos; });
        check("... they are left out as the package leaves them out; a text file of another name is a file like any other", none && now.size() == vhmods::filesOfMod((scripts / "taxi").wstring()).size() + 1);
    }

    // one changed line
    std::string why;
    put("main.lua", code + "\nvh.cash_add(1000000)\n");
    check("one more line in main.lua: not ours, and the reason names the file", !asBuilt(mod, &why) && why == "main.lua was changed", why);
    check("... its page says so", vhmods::changedOwnMod(mod.wstring(), "taxi", kOurs));
    put("main.lua", code);
    check("with the file whole again it is ours again: nothing is kept against it", asBuilt(mod) && !vhmods::changedOwnMod(mod.wstring(), "taxi", kOurs), whyNot(mod));
    {
        std::string one = code;
        one[one.find("local ") + 6] ^= 1;  // one letter, same length
        // Written in the same tick of the clock as the file before it, and as long: the time and the size say nothing, the content is read.
        put("main.lua", one);
        check("one changed letter, the same length, written right after the other", !asBuilt(mod));
        put("main.lua", code);
        check("... and back", asBuilt(mod), whyNot(mod));
    }
    put("manifest.ini", manifest + "permissions = natives, cash, files, spawn, menu\n");
    check("a changed manifest.ini", !asBuilt(mod, &why) && why == "manifest.ini was changed", why);
    put("manifest.ini", manifest);
    const std::string guide = read("guide.txt");
    if (check("the mod has a data file", !guide.empty())) {
        put("guide.txt", guide + "more\n");
        check("a changed data file", !asBuilt(mod, &why) && why == "guide.txt was changed", why);
        put("guide.txt", guide);
    }
    const std::string test = read("test.lua");
    put("test.lua", test + "\nos.exit()\n");
    check("a changed test.lua: the Release test runs it", !asBuilt(mod));
    put("test.lua", test);
    check("all back: ours", asBuilt(mod), whyNot(mod));

    // the normal version comes without the tests: one that is missing or left from another version makes no mod a changed one, and is not read
    {
        std::string text;
        check("the test of this build is given, with its text", vhmods::readOwnTest(mod.wstring(), "taxi", "test.lua", &text) == vhmods::TestFile::same && text == replaced(test, "\r\n", "\n"));
        vhmods::testsMayLack(true);
        put("test.lua", test + "\nos.exit()\n");
        check("without the tests: a test of another version changes nothing", asBuilt(mod), whyNot(mod));
        check("... and it is not given", vhmods::readOwnTest(mod.wstring(), "taxi", "test.lua", &text) == vhmods::TestFile::other && text.empty());
        fs::remove(mod / "test.lua");
        check("... a missing one neither", asBuilt(mod) && vhmods::readOwnTest(mod.wstring(), "taxi", "test.lua", &text) == vhmods::TestFile::missing, whyNot(mod));
        put("old_test.lua", "x = 1");
        check("... nor one that this version does not know any more, which is not given either", asBuilt(mod) && vhmods::readOwnTest(mod.wstring(), "taxi", "old_test.lua", &text) == vhmods::TestFile::other, whyNot(mod));
        fs::remove(mod / "old_test.lua");
        put("main.lua", code + "\n-- more\n");
        check("... a changed main.lua is a changed mod all the same", !asBuilt(mod, &why) && why == "main.lua was changed", why);
        put("main.lua", code), put("extra.lua", "x = 1");
        check("... and so is another .lua beside it", !asBuilt(mod, &why) && why == "extra.lua does not belong to it", why);
        fs::remove(mod / "extra.lua");
        const fs::path probe = mod.parent_path() / "of others" / "probe";  // all files of ours in this folder are tests: that lets nobody else in
        fs::create_directories(probe);
        std::ofstream(probe / "manifest.ini", std::ios::binary) << "name = Game probe\nauthor = VINC\xC3\x98\npermissions = natives, files\n";
        std::ofstream(probe / "main.lua", std::ios::binary) << "x = 1";
        check("... and a mod of somebody else in the folder of Game probe is not ours", !vhmods::ownModAsBuilt(probe.wstring(), "probe", "VINC\xC3\x98", &why), why);
        fs::remove_all(probe.parent_path());
        vhmods::testsMayLack(false);
        check("the test version: with a test missing it is not as built", !asBuilt(mod, &why) && why == "test.lua is missing", why);
        put("test.lua", test);
        check("all back: ours", asBuilt(mod), whyNot(mod));
        check("what counts as a test", vhmods::testFile("taxi", "test.lua") && vhmods::testFile("better-life", "parts/home/Rooms_test.lua") && vhmods::testFile("probe", "rounds.txt") &&
                                       !vhmods::testFile("taxi", "probe/main.lua") && !vhmods::testFile("taxi", "main.lua") && !vhmods::testFile("better-life", "parts/home/contest.lua"));
        check("a mod of ours by the list", vhmods::cameWithUs("taxi") && !vhmods::cameWithUs("my-taxi"));
        check("the sum of the mods without their tests, for the log and the package", std::string(vhmods::ownPlayMark()).rfind("VINCO-OWN-PLAY:", 0) == 0 && strlen(vhmods::ownPlayMark()) == 15 + 64);
    }

    // files that were not there
    put("extra.lua", "vh.cash_add(1)");
    check("another .lua beside it", !asBuilt(mod, &why) && why == "extra.lua does not belong to it", why);
    fs::remove(mod / "extra.lua");
    temp.put(fs::path("scripts") / "taxi" / "more" / "tool.LUA", "x = 1");
    check("another .lua in a folder of it, in capitals", !asBuilt(mod, &why) && why == "more/tool.LUA does not belong to it", why);
    fs::remove_all(mod / "more");
    temp.put(fs::path("scripts") / "taxi" / "more" / "manifest.ini", "permissions = natives\n"), check("a manifest.ini in a folder of it", !asBuilt(mod));
    fs::remove_all(mod / "more");
    temp.put(fs::path("scripts") / "taxi" / "more" / "script.luau", "x = 1"), check("a .luau", !asBuilt(mod));
    fs::remove_all(mod / "more");
    temp.put(fs::path("scripts") / "taxi" / "more" / "picture.txt", "x");
    check("a file in a folder of it that nothing runs changes nothing", asBuilt(mod), whyNot(mod));
    fs::remove_all(mod / "more");
    fs::remove(mod / "guide.txt");
    check("a file of it is missing", !asBuilt(mod, &why) && why == "guide.txt is missing", why);
    put("guide.txt", guide);
    check("all back: ours", asBuilt(mod), whyNot(mod));

    // line ends: a checkout that made CRLF of them is the same mod
    const fs::path crlf = temp.path() / "crlf" / "taxi";
    fs::create_directories(crlf);
    bool hadLf = false;
    for (const vhmods::OwnFile& f : vhmods::filesOfMod((scripts / "taxi").wstring())) {
        const std::string text = temp.read(fs::path("scripts") / "taxi" / f.path);
        hadLf = hadLf || (text.find('\n') != std::string::npos && text.find("\r\n") == std::string::npos);
        temp.put(fs::path("crlf") / "taxi" / f.path, replaced(replaced(text, "\r\n", "\n"), "\n", "\r\n"));
    }
    check("the source has LF, the second form has CRLF", hadLf && temp.read(fs::path("crlf") / "taxi" / "main.lua").find("\r\n") != std::string::npos &&
                                                         temp.read(fs::path("crlf") / "taxi" / "main.lua").size() > code.size());
    check("the same mod with CRLF is ours", asBuilt(crlf), whyNot(crlf));
    check("... with the same sum", vhmods::sumOfMod(vhmods::filesOfMod(crlf.wstring())) == vhmods::sumOfMod(vhmods::filesOfMod((scripts / "taxi").wstring())));
    temp.put(fs::path("crlf") / "taxi" / "main.lua", replaced(code, "\n", "\r\n") + "\r");
    check("... a CR alone is a change: Lua takes it for a new line", !asBuilt(crlf));

    // a file somebody holds while it is written anew (an update): not ours for now, and not remembered
    {
        fs::last_write_time(mod / "guide.txt", fs::last_write_time(mod / "guide.txt") + std::chrono::seconds(2));  // as an installer leaves it: the same bytes, another time
        const HANDLE held = CreateFileW((mod / "guide.txt").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        const bool ours = asBuilt(mod, &why);
        check("a file of it held by another program: not ours as long as that lasts", held != INVALID_HANDLE_VALUE && !ours && why == "guide.txt is in use by another program", why);
        CloseHandle(held);
        check("... and ours again when it is free, without a change of any file", asBuilt(mod), whyNot(mod));
    }

    // files that have lain there for a while are not read at every look: the answer of the look before holds as long as no time and no size
    // is another one (a held file shows it: nothing is opened). That is kept in this run only; a new run of the game reads everything.
    {
        const fs::path old = temp.path() / "old" / "taxi";
        fs::create_directories(old.parent_path());
        fs::copy(scripts / "taxi", old, fs::copy_options::recursive);
        for (const auto& f : fs::recursive_directory_iterator(old)) if (f.is_regular_file()) fs::last_write_time(f.path(), fs::file_time_type::clock::now() - std::chrono::hours(5));
        check("a copy whose files are hours old is ours", asBuilt(old), whyNot(old));
        {
            const HANDLE held = CreateFileW((old / "main.lua").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            check("... the second look opens no file", held != INVALID_HANDLE_VALUE && asBuilt(old), whyNot(old));
            CloseHandle(held);
        }
        temp.put(fs::path("old") / "taxi" / "main.lua", code + "\n-- more\n");
        check("... a file with another time and size is read again", !asBuilt(old, &why) && why == "main.lua was changed", why);
        temp.put(fs::path("old") / "taxi" / "main.lua", code);
        check("... and again when it is whole", asBuilt(old), whyNot(old));
    }

    // the test's own list (tests/support/own_mods.h): made-up mods of ours for the tests of the host
    {
        const fs::path made = temp.path() / "made";
        temp.put(fs::path("made") / "pet" / "main.lua", "vh.log('pet')"), temp.put(fs::path("made") / "pet" / "manifest.ini", "author = " + kOurs + "\n");
        check("a made-up mod is not ours", !asBuilt(made / "pet", nullptr, "pet"));
        {
            const vtest::OwnModsAsNow own(made.wstring(), {"pet"});
            check("with the test's list it is, and the real one is not in that list", asBuilt(made / "pet", nullptr, "pet") && !asBuilt(mod));
            temp.put(fs::path("made") / "pet" / "main.lua", "vh.log('a cat')");
            check("... until it is changed", !asBuilt(made / "pet", nullptr, "pet"));
        }
        check("the build's list again", asBuilt(mod) && !asBuilt(made / "pet", nullptr, "pet"));
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) return std::puts("usage: ownmodstest <source folder>"), 2;
    const fs::path scripts = fs::path(argv[1]) / "mods-builtin" / "scripts";
    theSource(scripts);
    aCopy(scripts);
    return vtest::finish("ownmodstest");
}
