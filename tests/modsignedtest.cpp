// The list of VINCO's own mods that comes with newer mods, signed by us (menu/mod_signed.h), and what the program makes of it beside the
// list it was built with (menu/lua/own_mods.cpp). The key is made here at run time (tests/support/test_key.h).
//   modsignedtest
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <chrono>
#include <filesystem>

#include "../menu/mod_grants.h"
#include "../menu/mod_signed.h"
#include "../menu/mods_key.h"
#include "support/check.h"
#include "support/own_mods.h"
#include "support/temp_folder.h"
#include "support/test_key.h"
#include "vinco_version.h"

namespace fs = std::filesystem;
namespace sl = vhmods::signedlist;

namespace {

const std::string kOurs = "VINC\xC3\x98";
const std::string kSum(64, 'a');

// Writes a file with a time of its own: the program reads the list anew when its time or size differs.
void putLater(const vtest::TempFolder& at, const fs::path& name, std::string_view text) {
    static int later = 0;
    fs::last_write_time(at.put(name, text), fs::file_time_type::clock::now() - std::chrono::hours(1) + std::chrono::seconds(++later * 2));
}
std::string lineFor(const std::string& path, std::string_view text) { return "file " + path + " " + sl::sha256Hex(text) + "\n"; }

void theForm() {
    check("a version: three numbers", sl::versionOf("1.1.0") == (1ll << 48 | 1ll << 32));
    check("a version: four numbers", sl::versionOf("1.1.0.2") == (1ll << 48 | 1ll << 32 | 2));
    check("a version: the fourth number counts last", sl::versionOf("1.1.0.9") < sl::versionOf("1.1.1") && sl::versionOf("1.1.0") < sl::versionOf("1.1.0.1") && sl::versionOf("1.9.0") < sl::versionOf("1.10.0"));
    for (const char* no : {"", "1", "1.1", "1.1.0.0.1", "v1.1.0", "1.1.0-beta", "1..0", "1.1.0.", ".1.1.0", "1.1.x", "1.1.0 ", "12345.1.0", "1.1.0\n"})
        check(std::string("no version: \"") + no + "\"", sl::versionOf(no) == -1);
    for (const char* yes : {"main.lua", "parts/needs/main.lua", "lang/de.txt", "a_b-c.d/e.lua", "LICENSE.txt"}) check(std::string("a path of a list: ") + yes, sl::filePath(yes));
    for (const char* no : {"", "/main.lua", "main.lua/", "a//b.lua", "../main.lua", "a/../b.lua", "a/./b.lua", "a/b.lua.", "a\\b.lua", "C:/x.lua", "a b.lua", "a/...", "1/2/3/4/5/6/7/8/9.lua", "a:b.lua", "caf\xC3\xA9.lua"})
        check(std::string("no path of a list: \"") + no + "\"", !sl::filePath(no));
    check("names of mods", sl::modName("taxi") && sl::modName("better-life") && !sl::modName("Taxi") && !sl::modName("") && !sl::modName("-x") && !sl::modName("a/b") && !sl::modName(".."));

    const std::string head = "VINCO-MODS 1\nversion 1.1.0.2\nmenu 1.1.0\n", taxi = "mod taxi 2\nfile main.lua " + kSum + "\nfile parts/a.lua " + kSum + "\n";
    sl::List list;
    std::string why;
    check("a list is read", sl::parse(head + taxi + "mod pet 1\nfile main.lua " + kSum + "\n", &list, &why) && list.version == "1.1.0.2" && list.menu == "1.1.0" && list.mods.size() == 2 && list.files.size() == 3 &&
                                list.mods[1].folder == "pet" && list.mods[1].first == 2 && list.mods[1].count == 1 && list.files[1].path == "parts/a.lua", why);
    check("the sum of a mod is the one over its lines, as the build's list has it", list.mods.size() == 2 && list.mods[0].sum == sl::sha256Hex("main.lua\n" + kSum + "\nparts/a.lua\n" + kSum + "\n"));
    const std::pair<const char*, std::string> wrong[] = {
        {"another first line", "VINCO-MODS 2\nversion 1.1.0\nmenu 1.1.0\n" + taxi},
        {"no version", "VINCO-MODS 1\nmenu 1.1.0\n" + taxi},
        {"a version that is none", "VINCO-MODS 1\nversion new\nmenu 1.1.0\n" + taxi},
        {"a menu with four numbers", "VINCO-MODS 1\nversion 1.1.0\nmenu 1.1.0.1\n" + taxi},
        {"no mod", head},
        {"a file before a mod", head + "file main.lua " + kSum + "\n"},
        {"fewer files than said", head + "mod taxi 3\nfile main.lua " + kSum + "\nfile parts/a.lua " + kSum + "\n"},
        {"more files than said", head + "mod taxi 1\nfile main.lua " + kSum + "\nfile parts/a.lua " + kSum + "\n"},
        {"a mod twice", head + taxi + taxi},
        {"a mod with no file", head + "mod taxi 0\n"},
        {"a path that leads out", head + "mod taxi 1\nfile ../pet/main.lua " + kSum + "\n"},
        {"a folder that leads out", head + "mod ../x 1\nfile main.lua " + kSum + "\n"},
        {"a sum that is none", head + "mod taxi 1\nfile main.lua " + std::string(64, 'G') + "\n"},
        {"a short sum", head + "mod taxi 1\nfile main.lua " + std::string(63, 'a') + "\n"},
        {"a line of another kind", head + taxi + "run something\n"},
        {"line ends of Windows", "VINCO-MODS 1\r\nversion 1.1.0\r\nmenu 1.1.0\r\nmod taxi 1\r\nfile main.lua " + kSum + "\r\n"},
        {"a last line that is cut off", head + "mod taxi 1\nfile main.lua " + kSum},
        {"more behind a line", head + "mod taxi 1 \nfile main.lua " + kSum + "\n"},
        {"an empty text", ""},
    };
    for (const auto& [what, text] : wrong) check(std::string("no list: ") + what, !sl::parse(text, &list, &why) && list.mods.empty() && list.files.empty() && !why.empty());
    check("a list that is too long is not read", !sl::parse(head + taxi + std::string(sl::kListMost, '\n'), &list, &why));
}

void theSignature(const vtest::TestKey& key, const vtest::TestKey& other) {
    const std::string text = "VINCO-MODS 1\nversion 1.1.0.2\nmenu 1.0.0\nmod taxi 1\nfile main.lua " + kSum + "\n";
    const std::string good = key.sign(text);
    uint8_t sig[64], none[64] = {};
    check("the signature is 128 hex digits", sl::unhex(good, sig, 64) && good.size() == 129);
    check("of our key, over these bytes", sl::signedBy(key.open(), text, sig));
    check("not over other bytes", !sl::signedBy(key.open(), text + " ", sig) && !sl::signedBy(key.open(), text.substr(1), sig));
    check("not of another key", !sl::signedBy(other.open(), text, sig));
    check("not with no key", !sl::signedBy(none, text, sig) && sl::noKey(none) && !sl::noKey(key.open()));
    uint8_t turned[64];
    memcpy(turned, sig, 64), turned[40] ^= 1;
    check("not with one bit turned", !sl::signedBy(key.open(), text, turned));
    check("not with an empty signature", !sl::signedBy(key.open(), text, none));
    sl::List list;
    std::string why;
    check("taken: signature, form and menu fit", sl::accept(key.open(), text, good, "1.1.0", &list, &why) && list.mods.size() == 1, why);
    check("not taken: the signature of another key", !sl::accept(key.open(), text, other.sign(text), "1.1.0", &list, &why) && why == "its signature is not ours" && list.mods.empty());
    check("not taken: a signature that is no hex", !sl::accept(key.open(), text, "hello", "1.1.0", &list, &why) && !sl::accept(key.open(), text, "", "1.1.0", &list, &why) && !sl::accept(key.open(), text, good + good, "1.1.0", &list, &why));
    check("not taken: the program has no key", !sl::accept(none, text, good, "1.1.0", &list, &why) && why == "this version takes no signed list");
    const std::string newer = "VINCO-MODS 1\nversion 1.3.0\nmenu 1.2.0\nmod taxi 1\nfile main.lua " + kSum + "\n";
    check("not taken: it needs a newer menu, and says which", !sl::accept(key.open(), newer, key.sign(newer), "1.1.9", &list, &why) && why == "it needs VINCO 1.2.0 or newer" && list.mods.empty(), why);
    check("taken by the menu it names", sl::accept(key.open(), newer, key.sign(newer), "1.2.0", &list, &why));
    const std::string broken = "VINCO-MODS 1\nversion 1.3.0\nmenu 1.0.0\nmod taxi 1\nrun this\n";
    check("not taken: signed by us and still no list", !sl::accept(key.open(), broken, key.sign(broken), "1.1.0", &list, &why) && why == "a line of the list is not understood", why);
}

struct Mods {
    vtest::TempFolder at{"vinco-modsigned"};
    fs::path scripts = at.path() / "mods" / "scripts";
    std::string main = "-- taxi of a later day\nreturn 1\n", part = "return {}\n", test = "-- its test\n", manifest = "id = taxi\nauthor = " + kOurs + "\n";
    Mods() {
        at.put("mods/scripts/taxi/main.lua", main), at.put("mods/scripts/taxi/parts/a.lua", part), at.put("mods/scripts/taxi/manifest.ini", manifest);
        at.put("mods/scripts/taxi/store.json", "{\"the player's\": 1}"), at.put("mods/scripts/taxi/finds-1.txt", "what a mod wrote");
        fs::create_directories(at.path() / "mods" / "VINCO");
    }
    std::string list(const std::string& version = "1.1.0.2", const std::string& menu = "1.0.0") const {
        return "VINCO-MODS 1\nversion " + version + "\nmenu " + menu + "\nmod taxi 4\n" + lineFor("main.lua", main) + lineFor("manifest.ini", manifest) + lineFor("parts/a.lua", part) + lineFor("test.lua", test);
    }
    void sign(const std::string& text, const std::string& signature) const { putLater(at, "mods/VINCO/VINCO-MODS.txt", text), putLater(at, "mods/VINCO/VINCO-MODS.sig", signature); }
    bool ours(std::string* why = nullptr, const char* folder = "taxi") const { return vhmods::ownModAsBuilt((scripts / folder).wstring(), folder, kOurs, why); }
    std::string whyNot(const char* folder = "taxi") const {
        std::string why;
        return ours(&why, folder) ? "(it is ours)" : why;
    }
};

void besideTheBuild(const vtest::TestKey& key, const vtest::TestKey& other) {
    Mods m;
    vhmods::testsMayLack(true);  // as the normal version says at its start
    m.sign(m.list(), key.sign(m.list()));
    check("the program is built without a key in this source, or the owner has put the real one in", true);
    if (sl::noKey(vhmods::kModsKey)) {
        check("without a key no list counts: newer mods are changed mods, as before", !m.ours() && vhmods::signedListState() == "this version takes none" && vhmods::signedModsVersion().empty(), m.whyNot());
    }
    vhmods::modsKeyForTests(key.open());
    std::string why;
    check("with our key the mods of the signed list are ours", m.ours(&why) && why.empty(), why);
    check("the pages can say which list counts", vhmods::signedListState() == "mods 1.1.0.2" && vhmods::signedModsVersion() == "1.1.0.2", vhmods::signedListState());
    check("a second look says the same", m.ours());
    check("its test is missing, as in the normal version: still ours", !fs::exists(m.scripts / "taxi" / "test.lua") && m.ours());
    std::string text;
    m.at.put("mods/scripts/taxi/test.lua", m.test);
    check("a test the signed list names is read", vhmods::readOwnTest((m.scripts / "taxi").wstring(), "taxi", "test.lua", &text) == vhmods::TestFile::same && text == m.test);
    m.at.put("mods/scripts/taxi/test.lua", "-- another test\n");
    check("another test in its place is not", vhmods::readOwnTest((m.scripts / "taxi").wstring(), "taxi", "test.lua", &text) == vhmods::TestFile::other && text.empty());
    fs::remove(m.scripts / "taxi" / "test.lua");

    m.at.put("mods/scripts/taxi/main.lua", m.main + "-- and a line of mine\n");
    check("a changed file: not ours, and it says which", !m.ours() && m.whyNot() == "main.lua was changed", m.whyNot());
    check("the page of the mod says that it was changed", vhmods::changedOwnMod((m.scripts / "taxi").wstring(), "taxi", kOurs, &why) && why == "main.lua was changed", why);
    m.at.put("mods/scripts/taxi/main.lua", m.main);
    check("whole again: ours again", m.ours() && !vhmods::changedOwnMod((m.scripts / "taxi").wstring(), "taxi", kOurs));
    m.at.put("mods/scripts/taxi/parts/extra.lua", "return 2\n");
    check("a file of an older version that was left behind: not ours", m.whyNot() == "parts/extra.lua does not belong to it", m.whyNot());
    fs::remove(m.scripts / "taxi" / "parts" / "extra.lua");
    fs::remove(m.scripts / "taxi" / "parts" / "a.lua");
    check("a file that is missing: not ours", m.whyNot() == "parts/a.lua is missing", m.whyNot());
    m.at.put("mods/scripts/taxi/parts/a.lua", m.part);
    check("another author: not ours", !vhmods::ownModAsBuilt((m.scripts / "taxi").wstring(), "taxi", "Somebody"));

    // a mod this build has never heard of
    m.at.put("mods/scripts/night-bus/main.lua", "return 3\n"), m.at.put("mods/scripts/night-bus/manifest.ini", m.manifest);
    check("a mod the build does not know is not ours", m.whyNot("night-bus") == "no mod of this name came with this version", m.whyNot("night-bus"));
    const std::string more = m.list("1.1.0.3") + "mod night-bus 2\n" + lineFor("main.lua", "return 3\n") + lineFor("manifest.ini", m.manifest);
    m.sign(more, key.sign(more));
    check("a mod that only the signed list names is ours", m.ours(nullptr, "night-bus") && m.ours() && vhmods::cameWithUs("night-bus") && vhmods::signedModsVersion() == "1.1.0.3", m.whyNot("night-bus"));
    m.at.put("mods/scripts/night-bus/main.lua", "return 4\n");
    check("... and changed, its page says so", vhmods::changedOwnMod((m.scripts / "night-bus").wstring(), "night-bus", kOurs, &why) && why == "main.lua was changed", why);

    // what is not taken
    m.sign(more, other.sign(more));
    check("a list signed with another key counts for nothing", !m.ours() && vhmods::signedListState() == "not taken: its signature is not ours" && !vhmods::cameWithUs("night-bus"), vhmods::signedListState());
    m.sign(more + "mod pet 1\n" + lineFor("main.lua", "x"), key.sign(more));
    check("a list that was added to after signing counts for nothing", !m.ours() && vhmods::signedListState() == "not taken: its signature is not ours", vhmods::signedListState());
    m.sign(more, key.sign(more));
    check("the right one again: ours again", m.ours());
    fs::remove(m.at.path() / "mods" / "VINCO" / "VINCO-MODS.sig");
    check("a list without its signature counts for nothing", !m.ours() && vhmods::signedListState() == "not taken: it has no signature", vhmods::signedListState());
    const std::string future = m.list("9.0.0", "99.0.0");
    m.sign(future, key.sign(future));
    check("a list for a newer menu is not taken, and the page says which menu", !m.ours() && vhmods::signedListState() == "not taken: it needs VINCO 99.0.0 or newer", vhmods::signedListState());
    const std::string here = m.list("1.1.0.4", VINCO_RELEASE_TEXT);
    m.sign(here, key.sign(here));
    check("a list for exactly this menu is taken", m.ours() && vhmods::signedListState() == "mods 1.1.0.4", vhmods::signedListState());
    fs::remove(m.at.path() / "mods" / "VINCO" / "VINCO-MODS.txt");
    check("no list: as before", !m.ours() && vhmods::signedListState() == "none", vhmods::signedListState());

    // the list of the build still counts beside it
    m.sign(m.list(), key.sign(m.list()));
    m.at.put("mods/scripts/pet/main.lua", "-- as built\n"), m.at.put("mods/scripts/pet/manifest.ini", m.manifest);
    {
        const vtest::OwnModsAsNow built(m.scripts.wstring(), {"pet"});
        check("a mod as this build has it is ours, whatever the signed list names", m.ours(nullptr, "pet") && m.ours(), m.whyNot("pet"));
        const std::string against = m.list() + "mod pet 2\n" + lineFor("main.lua", "-- newer\n") + lineFor("manifest.ini", m.manifest);
        m.sign(against, key.sign(against));
        check("... also when the signed list names newer files for it", m.ours(nullptr, "pet"), m.whyNot("pet"));
        m.at.put("mods/scripts/pet/main.lua", "-- newer\n");
        check("... and with those newer files it is ours by the signed list", m.ours(nullptr, "pet"), m.whyNot("pet"));
        m.at.put("mods/scripts/pet/main.lua", "-- neither\n");
        check("... and with other files it is nobody's", m.whyNot("pet") == "main.lua was changed", m.whyNot("pet"));
    }
    vhmods::modsKeyForTests(nullptr);
    if (sl::noKey(vhmods::kModsKey)) check("the key of the test is gone: no list counts", !m.ours() && vhmods::signedListState() == "this version takes none");
    vhmods::testsMayLack(false);
}

}  // namespace

int main() {
    const vtest::TestKey key, other;
    theForm();
    theSignature(key, other);
    besideTheBuild(key, other);
    return vtest::finish("modsignedtest");
}
