// The rules of the mod loader (menu/mod_order.h) and of the permissions (menu/mod_grants.h), without the game, files or Lua. With the source
// folder as its argument it also reads the manifests of the mods that come with VINCO.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "../menu/mod_grants.h"
#include "../menu/mod_order.h"

#include "support/check.h"

using namespace vhmods;
#define CHECK(...) check(#__VA_ARGS__, (__VA_ARGS__))
#define CHECK_NOTE(what, note) check(#what, (what), note)

namespace {

struct Made {  // a list of mods, written as their folders and manifests
    std::vector<Links> links;
    std::vector<Standing> all;
    std::vector<bool> circle;
    explicit Made(const std::vector<std::pair<std::string, std::string>>& mods) {
        links.reserve(mods.size());
        for (const auto& [folder, manifest] : mods) {
            const auto keys = parseManifest(manifest);
            links.push_back(linksOf(keys, folder));
            const auto version = keys.find("version");
            all.push_back({nullptr, folder, "The " + folder, version == keys.end() ? "" : version->second, true, true, false});
        }
        const auto order = loadOrder(links, &circle);
        for (const size_t i : order) names += (names.empty() ? "" : " ") + mods[i].first;
        for (size_t i = 0; i < all.size(); ++i) all[i].links = &links[i], all[i].circle = circle[i];
    }
    std::string names;  // the folders in the order they load
    std::string says(size_t i) const { return hindranceOf(i, all).text; }
    Hindrance::Kind kind(size_t i) const { return hindranceOf(i, all).kind; }
};

void manifests() {
    const Links l = linksOf(parseManifest("id = My-Mod\nrequires = crew >= 1.2.0, Partner\nconflicts = chaos\nload_after = taxi, my-mod\napi = 1.1\n"), "folder");
    CHECK(l.id == "my-mod" && l.fault.empty() && l.any());
    CHECK(l.needs.size() == 2 && l.needs[0].id == "crew" && l.needs[0].version == "1.2.0" && l.needs[0].least == 0x010200 && l.needs[1].id == "partner" && !l.needs[1].least);
    CHECK(l.conflicts == std::vector<std::string>({"chaos"}) && l.after == std::vector<std::string>({"taxi"}));  // not after itself
    CHECK(l.apiMajor == 1 && l.apiMinor == 1);
    const Links none = linksOf(parseManifest("name = Old mod\n"), "Old Folder");
    CHECK(none.id == "old folder" && !none.any() && none.fault.empty() && !none.apiMajor);  // no id line: the folder, whatever it is called
    for (const char* bad : {"requires = crew >= 1.2", "requires = crew > 1.2.0", "requires = a b", "requires = me", "conflicts = a b", "load_after = ..", "api = 1", "api = 1.1.0", "api = one", "id = a b", "id = .x"}) {
        const Links wrong = linksOf(parseManifest(std::string("id = me\n") + bad), "me");
        CHECK(!wrong.fault.empty() && wrong.fault.find(std::string(bad).substr(0, 2)) == 0);
    }
    CHECK(linksOf(parseManifest("requires = \napi =\n"), "x").fault.empty());
}

void orders() {
    CHECK(Made({{"a", ""}, {"b", ""}, {"c", ""}}).names == "a b c");
    CHECK(Made({{"a", "requires = c"}, {"b", ""}, {"c", ""}}).names == "b c a");
    CHECK(Made({{"a", "load_after = c"}, {"b", "requires = a"}, {"c", ""}}).names == "c a b");
    CHECK(Made({{"a", "load_after = nobody"}, {"b", ""}}).names == "a b");
    CHECK(Made({{"a", "requires = the-c"}, {"b", ""}, {"c", "id = the-c"}}).names == "b c a");  // by the id, not by the folder
    // a ring of load_after alone: nobody stays off, and who only hangs on it still comes after it
    const Made ring({{"a", "load_after = b"}, {"b", "load_after = c"}, {"c", "load_after = b"}});
    CHECK(ring.names == "b a c" && ring.circle == std::vector<bool>({false, false, false}));
    // a ring closed by load_after: the requirement counts, the other line is passed over
    CHECK(Made({{"a", "requires = b"}, {"b", "load_after = a"}}).names == "b a");
    const Made round({{"a", "requires = b"}, {"b", "requires = c"}, {"c", "requires = b"}, {"d", ""}});
    CHECK(round.circle == std::vector<bool>({false, true, true, false}) && round.names.size() == 7);
    CHECK(round.kind(1) == Hindrance::CIRCLE && round.says(1).find("\"c\"") != std::string::npos && round.kind(3) == Hindrance::NONE);
    // the same folders, the same order, every time
    const std::vector<std::pair<std::string, std::string>> many = {{"a", "load_after = d"}, {"b", "requires = e"}, {"c", ""}, {"d", "requires = f"}, {"e", ""}, {"f", ""}};
    CHECK(Made(many).names == Made(many).names && Made(many).names == "c e b f d a");
}

void hindrances() {
    Made m({{"crew", "version = 1.1.0"}, {"x", "requires = crew >= 1.2.0"}, {"y", "requires = crew"}, {"z", "requires = gone >= 2.0.0"}, {"w", "conflicts = crew"}, {"v", "api = 1.9"}, {"u", "api = 2.0"}});
    CHECK(m.kind(0) == Hindrance::CONFLICT && m.says(0) == "does not get along with The w, which is on: switch one of the two off");  // whichever of the two names the other
    CHECK(m.kind(1) == Hindrance::OLD && m.says(1) == "needs The crew 1.2.0 or newer, and 1.1.0 is there: get the newer one");
    CHECK(m.kind(2) == Hindrance::NONE);
    CHECK(m.kind(3) == Hindrance::MISSING && m.says(3) == "needs the mod \"gone\" 2.0.0 or newer, which is not there: put its folder into mods\\scripts");
    CHECK(m.kind(4) == Hindrance::CONFLICT && m.says(4) == "does not get along with The crew, which is on: switch one of the two off");
    CHECK(m.kind(5) == Hindrance::API && m.says(5).find("1.9") != std::string::npos && m.says(5).find("update VINCO") != std::string::npos);
    CHECK(m.kind(6) == Hindrance::API);
    m.all[0].runs = false;
    CHECK(m.kind(2) == Hindrance::STOPPED && m.kind(4) == Hindrance::NONE);
    m.all[0].wanted = false;
    CHECK(m.kind(2) == Hindrance::OFF && m.says(2) == "waits for The crew: switch that mod on as well" && hindranceOf(2, m.all).other == 0);
    m.all[0].version.clear();
    CHECK(m.kind(1) == Hindrance::OLD);
    // the same mod twice: the folder that is called like the id, else the first one that is on
    Made two({{"copy of crew", "id = crew"}, {"crew", ""}, {"mine", "id = other"}, {"yours", "id = other"}});
    CHECK(two.kind(0) == Hindrance::TWICE && two.kind(1) == Hindrance::NONE && two.kind(2) == Hindrance::NONE && two.kind(3) == Hindrance::TWICE);
    CHECK(two.says(0) == "is there twice: the folder \"crew\" holds the mod \"crew\" too. Remove one of the two folders");
    two.all[1].wanted = false;
    CHECK(two.kind(0) == Hindrance::NONE);
    CHECK(two.kind(1) == Hindrance::TWICE);  // the question is asked for a mod that is about to be switched on
}

void sorts() {
    CHECK(nativeSort("PLAYER::PLAYER_PED_ID") == NativeSort::look);  // nearly every question begins with it
    CHECK(nativeSort("PLAYER" "::PLAYER_PED_ID_OF_SOMEBODY") == NativeSort::other);
    CHECK(nativeSort("PLAYER::GET_PLAYER_WANTED_LEVEL") == NativeSort::look);
    CHECK(nativeSort("ENTITY::_IS_ENTITY_ON_TRAIN_TRACK") == NativeSort::look && nativeSort("CLOCK::VI_GET_CLOCK_EPOCH_SECONDS") == NativeSort::look);
    CHECK(nativeSort("PLAYER::CLEAR_PLAYER_WANTED_LEVEL") == NativeSort::police && nativeSort("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL") == NativeSort::police);
    CHECK(nativeSort("PED::SET_CREATE_RANDOM_COPS") == NativeSort::police && nativeSort("PLAYER::RESET_PLAYER_ARREST_STATE") == NativeSort::police);
    CHECK(nativeSort("CLOCK::SET_CLOCK_TIME") == NativeSort::world && nativeSort("MISC::_SET_WEATHER_TYPE_FROZEN") == NativeSort::world && nativeSort("MISC::SET_RAIN") == NativeSort::world);
    CHECK(nativeSort("VEHICLE::SET_RANDOM_TRAINS") == NativeSort::other && nativeSort("ENTITY::SET_ENTITY_HEALTH") == NativeSort::other);
    CHECK(nativeSort("ISSUE") == NativeSort::other && nativeSort("MISC" "::ISSUE") == NativeSort::other && nativeSort("") == NativeSort::other);
}

void answers() {
    CHECK(usesName("local v = vh\nv.native('A::B')", "native") && usesName("vh[\"native\"]()", "native") && !usesName("vh.natives()", "native") && !usesName("native()", "native"));
    CHECK(usesName("vh.delete(car)", "delete") && !usesName("vh.store.delete('a')", "delete") && usesName("vh.store.delete('a') vh.delete(b)", "delete"));
    const auto why = parseReasons("natives: reads your speed: only that | Cash : pays you|broken|spawn:");
    CHECK(why.size() == 2 && why.at("natives") == "reads your speed: only that" && why.at("cash") == "pays you");
    const Groups two = {"natives", "cash"};
    // with the line: it runs as before, and is marked until the player has looked
    Verdict v = verdictFor(true, two, nullptr);
    CHECK(v.allowed == two && v.open.empty() && !v.waits && v.fresh);
    // without the line: it waits for the answer
    v = verdictFor(false, two, nullptr);
    CHECK(v.allowed.empty() && v.open == two && v.waits && v.fresh);
    CHECK(!verdictFor(false, {}, nullptr).waits && !verdictFor(false, {}, nullptr).fresh);  // one that needs nothing runs
    const Said said{1, two, {"cash"}, true};
    v = verdictFor(false, two, &said);
    CHECK(v.allowed == Groups({"natives"}) && v.open.empty() && !v.waits && !v.fresh);
    // an update that wants more: what was allowed stays, the new group waits, the mod does not
    for (const bool declared : {true, false}) {
        v = verdictFor(declared, {"natives", "spawn", "cash"}, &said);
        CHECK(v.allowed == Groups({"natives"}) && v.open == Groups({"spawn"}) && !v.waits && v.fresh);
    }
    const Said unseen{1, two, {}, false};
    CHECK(verdictFor(true, two, &unseen).allowed == two && verdictFor(true, two, &unseen).fresh);
    // the file
    SaidByFolder all;
    all["my mod"] = {0xAB12, two, {"cash"}, true}, all["other"] = {5, {}, {}, false};
    const SaidByFolder back = parseSaid(writeSaid(all));
    CHECK(back.size() == 2 && back.at("my mod").content == 0xAB12 && back.at("my mod").asked == two && back.at("my mod").denied == Groups({"cash"}) && back.at("my mod").seen && !back.at("other").seen);
    CHECK(parseSaid("a|1|natives\n|1|a|b|1\nb|1|natives|natives|1|x\n# a|1|a|b|1\n").empty());  // half a line is no answer
    CHECK(saidOf(back, "my mod", 0) == &back.at("my mod") && saidOf(back, "renamed", 0xAB12) == &back.at("my mod") && !saidOf(back, "renamed", 0) && !saidOf(back, "renamed", 7));
    CHECK(contentSum("a") != contentSum("b") && contentSum("b", contentSum("a")) == contentSum("ab"));
    CHECK(ownMod("taxi", "VINC\xC3\x98") && !ownMod("taxi", "Somebody") && !ownMod("my-taxi", "VINC\xC3\x98"));
    // what vh.write_file never writes: what Windows runs or loads, what the shell acts on when a folder is shown, and the mod's manifest
    for (const char* name : {"a.exe", "A.EXE", "a.txt.cmd", "x.bat", "x.com", "x.ps1", "x.vbs", "x.js", "x.hta", "x.msi", "x.scr", "x.pif", "x.lnk", "x.url", "x.scf", "x.library-ms", "x.searchConnector-ms", "x.reg",
                             "x.jar", "x.dll", "x.asi", "x.sys", "x.cpl", "x.py", "desktop.ini", "DESKTOP.INI", "manifest.ini", "Manifest.INI"})
        CHECK_NOTE(neverWritten(name), name);
    for (const char* name : {"a.txt", "a.exe.txt", "exe", "cmd", "list.json", "data.lua", "part.luau", "my.ini", "desktop.ini.txt", "my-desktop.ini", "manifest.txt", "a.csv", "a.tsv", "a.log", "a.md", "a.xml", "a.html", "a"})
        CHECK_NOTE(!neverWritten(name), name);
    // the list itself: 63 endings between bars, small letters, none empty, and no bar at either end
    const std::string_view endings = kNeverWritten;
    const bool plain = std::all_of(endings.begin(), endings.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '|'; });
    const bool whole = std::count(endings.begin(), endings.end(), '|') == 62 && endings.front() != '|' && endings.back() != '|' && endings.find("||") == std::string_view::npos;
    CHECK(plain && whole);
    CHECK(!neverWritten("a.") && !neverWritten("a.|") && !neverWritten("a.exe|com") && !neverWritten(""));
}

struct Listed {  // the page of the order: mods as "folder", "folder: manifest", "folder: manifest | off" or "other: id"
    std::vector<Orderable> mods;
    explicit Listed(const std::vector<std::string>& all) {
        for (const std::string& one : all) {
            const bool last = one.rfind("other: ", 0) == 0;
            const size_t colon = last ? std::string::npos : one.find(": ");
            const size_t off = one.find(" | off");
            const std::string key = one.substr(0, std::min(colon, off));
            const std::string manifest = colon == std::string::npos ? "" : one.substr(colon + 2, off == std::string::npos ? off : off - colon - 2);
            mods.push_back({key, "The " + key, last ? Links() : linksOf(parseManifest(manifest), key), last, off == std::string::npos, {}});
        }
    }
    size_t at(const std::string& key) const {
        for (size_t i = 0; i < mods.size(); ++i)
            if (mods[i].key == key) return i;
        return 0;
    }
    std::string shows(const Order& order) const {
        std::string out;
        const Arranged now = arrange(mods, order);
        for (size_t i = 0; i < now.shown.size(); ++i) {
            if (now.places[now.shown[i]].number != i + 1) return "wrong numbers";
            out += (out.empty() ? "" : " ") + mods[now.shown[i]].key;
        }
        return out;
    }
    std::string why(const Order& order, const std::string& key) const {
        std::string out;
        for (const std::string& line : placeInWords(mods, arrange(mods, order), at(key))) out += (out.empty() ? "" : " ") + line;
        return out;
    }
    Order put(const Order& order, const std::string& key, size_t number) const { return putAt(mods, order, at(key), number); }
};
void playersOrder() {
    // the file
    const Order order = {"taxi", "#1 mod", "\\back", "Zwei W\xC3\xB6rter", "other: thing.asi"};
    const std::string text = writeOrder(order);
    CHECK(parseOrder(text) == order && text.rfind("# VINCO", 0) == 0);
    CHECK(parseOrder("\xEF\xBB\xBF" "taxi\r\n\r\n# a note\r\n  crew \t\r\nTAXI\r\npet") == Order({"taxi", "crew", "pet"}));  // written by hand; twice: the first place counts
    CHECK(parseOrder("").empty() && parseOrder(writeOrder({})).empty());
    CHECK(parseOrder(std::string("a\0b\nc\x01\n\x1B[0m\n", 11)).empty());                                                                // not a text
    CHECK(parseOrder(std::string(300, 'x') + "\ngood\n") == Order({"good"}));
    std::string many;
    for (int i = 0; i < 3000; ++i) many += "mod" + std::to_string(i) + "\n";
    CHECK(parseOrder(many).size() == kOrderMost);
    // the wish
    const std::vector<std::string> keys = {"a", "b", "c", "d"};
    CHECK(asWished(keys, {}) == std::vector<size_t>({0, 1, 2, 3}) && asWished(keys, {"C", "gone", "a"}) == std::vector<size_t>({2, 0, 1, 3}));
    CHECK(sameOrder(keys, {}, {"a", "b"}) && sameOrder(keys, {"a", "gone"}, {}) && !sameOrder(keys, {"b"}, {}));
    // no order set: exactly as before there was one
    const Listed plain({"a: requires = c", "b", "c", "d: load_after = nobody"});
    CHECK(plain.shows({}) == "b c a d" && plain.shows({"d", "b"}) == "d b c a" && plain.shows({"gone", "d", "D"}) == "d b c a");
    CHECK(plain.why({}, "a") == "It needs The c, so it comes after it." && plain.why({}, "b").empty() && plain.why({}, "d").empty());
    CHECK(plain.why({"a", "b", "c", "d"}, "a") == "You put it at 1. It needs The c, so it comes after it.");
    CHECK(plain.why({"c", "a"}, "a") == "It needs The c, so it comes after it." && plain.why({"c", "a"}, "b") == "New: it stands at the end until you give it a number.");
    // held back through another one, and by load_after
    const Listed chain({"a: load_after = b", "b: requires = c", "c", "d"});
    CHECK(chain.shows({"a", "d", "b", "c"}) == "d c b a");
    CHECK(chain.why({"a", "d", "b", "c"}, "a") == "You put it at 1. It asks to come after The b." && chain.why({"a", "d", "b", "c"}, "c").empty());
    const Listed two({"a: requires = b, c\nload_after = d", "b", "c", "d", "e"});
    CHECK(two.why({"a", "b", "c", "d", "e"}, "a") == "You put it at 1. It asks to come after The d. It needs The c, The b, so it comes after them.");
    // moving: to the top, to the end, past what it needs, a number that is none
    CHECK(plain.put({}, "d", 1) == Order({"d", "b", "c", "a"}) && plain.put({}, "b", 99) == Order({"c", "a", "d", "b"}) && plain.put({}, "d", 0) == Order({"d", "b", "c", "a"}));
    const Order up = plain.put({}, "a", 1);
    CHECK(up == Order({"a", "b", "c", "d"}) && plain.shows(up) == "b c a d" && !plain.why(up, "a").empty());
    // one that is off keeps its place behind the one it follows, one that is gone keeps its line
    const Listed off({"a", "b: | off", "c", "d"});
    CHECK(off.shows({}) == "a c d" && off.put({}, "d", 2) == Order({"a", "d", "b", "c"}) && off.shows(off.put({}, "d", 2)) == "a d c");
    CHECK(off.put({"a", "gone", "c", "b", "d"}, "d", 1) == Order({"d", "a", "gone", "c", "b"}));
    CHECK(off.put({"gone", "a", "b", "c", "d"}, "c", 1) == Order({"gone", "c", "a", "b", "d"}));
    // circles: nobody is lost, and it is said
    const Listed ring({"a: load_after = b", "b: load_after = a", "c"});
    CHECK(ring.shows({}).size() == 5 && ring.shows({"b", "a", "c"}).size() == 5);
    CHECK(ring.why({}, "a").find("in a circle") != std::string::npos || ring.why({}, "b").find("in a circle") != std::string::npos);
    CHECK(Listed({"a: requires = b", "b: requires = a", "c"}).shows({"c", "b", "a"}).size() == 5);
    // two of one id: both have a number, who needs it comes after both
    CHECK(Listed({"copy: id = crew", "crew", "x: requires = crew"}).shows({"x", "crew", "copy"}) == "crew copy x");
    // other kinds: started after every Lua mod, numbered in the same list, and kept there
    const Listed mixed({"other: one", "other: two", "a", "b"});
    CHECK(mixed.shows({}) == "a b other: one other: two" && mixed.shows({"b", "other: two"}) == "b a other: two other: one");
    CHECK(mixed.shows(mixed.put({}, "other: two", 1)) == "a b other: two other: one" && mixed.shows(mixed.put({}, "a", 4)) == "b a other: one other: two");
    // whatever is moved where: all stay, no manifest is broken, and moving to the shown number changes nothing
    const Listed big({"a: requires = f", "b", "c: load_after = b", "d: | off", "e: requires = c\nload_after = a", "f", "g: load_after = h", "h: load_after = g", "other: x"});
    Order now;
    unsigned seed = 7;
    bool whole = true, kept = true, still = true;
    for (int i = 0; i < 2000; ++i) {
        const auto next = [&seed](size_t n) { return static_cast<size_t>((seed = seed * 1103515245u + 12345u) >> 16) % n; };
        const size_t me = next(big.mods.size());
        if (!big.mods[me].on) continue;
        now = putAt(big.mods, now, me, next(10));
        const Arranged seen = arrange(big.mods, now);
        const auto& p = seen.places;
        whole = whole && now.size() == big.mods.size() && seen.shown.size() == 8 && seen.all.back() == 8;
        kept = kept && p[0].number > p[5].number && p[2].number > p[1].number && p[4].number > p[2].number && p[4].number > p[0].number;
        still = still && big.shows(putAt(big.mods, now, me, p[me].number)) == big.shows(now);
    }
    CHECK(whole), CHECK(kept), CHECK(still);
}

void shipped(const std::filesystem::path& source) {
    std::set<std::string> there, listed(std::begin(kOwnMods), std::end(kOwnMods));
    std::vector<Links> links;
    for (const auto& one : std::filesystem::directory_iterator(source / "mods-builtin" / "scripts")) {
        if (!std::filesystem::exists(one.path() / "main.lua")) continue;
        const std::string folder = one.path().filename().string();
        there.insert(folder);
        std::ifstream in(one.path() / "manifest.ini", std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        links.push_back(linksOf(parseManifest(text), folder));
        CHECK_NOTE(links.back().fault.empty() && links.back().id == lower(folder), folder);
    }
    for (const std::string& folder : there) CHECK_NOTE(listed.count(folder), folder + " is missing in kOwnMods, menu/mod_grants.h: the player would be asked about it");
    for (const std::string& folder : listed) CHECK_NOTE(there.count(folder), folder + " stands in kOwnMods, menu/mod_grants.h, and is no mod of ours");
    std::vector<bool> circle;
    CHECK(loadOrder(links, &circle).size() == links.size() && std::none_of(circle.begin(), circle.end(), [](bool c) { return c; }));
}

}  // namespace

int main(int argc, char** argv) {
    manifests(), orders(), playersOrder(), hindrances(), sorts(), answers();
    if (argc > 1) shipped(argv[1]);
    return vtest::finish("modloadertest");
}
