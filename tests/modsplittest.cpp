// menu/mod_split.h: what a player had on, set and saved in Better Life is there in the mods its parts became. Without and with a disk.
#include "../menu/mod_split.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vhsplit;

namespace {
std::string text(const fs::path& p) { std::string t; return filecore::readWhole(p, t) == filecore::Read::done ? t : "(none)"; }
void put(const fs::path& p, const std::string& t) { fs::create_directories(p.parent_path()); filecore::writeWhole(p, t); }
const std::string kStore = "{\"on.status\":false,\"on.street-race\":true,\"on.match-day\":false,\"on.needs\":true,\"needs.values\":{\"food\":0.5},\"match-day.my_jason\":{\"club\":2,\"t\":\"a,b\"},\"key.rec\":77,\"key.home\":72,"
                           "\"key.street-race.boost\":65,\"street-race.owed\":500,\"cfg.street-race.level\":2,\"aside.riddles.now\":3,\"street-racex.a\":1,\"key.probe_yes\":89}";
struct Place {
    fs::path root, data, scripts;
    explicit Place(const fs::path& base, const char* name) : root(base / name), data(root / "VINCO"), scripts(root / "scripts") {
        fs::remove_all(root);
        for (const char* m : {"better-life", "street-race", "riddles", "firefights", "match-day", "probe"}) put(scripts / m / "main.lua", "-- " + std::string(m));
    }
};
}  // namespace

int main(int argc, char** argv) {
    // ---- the texts
    const vhsave::Texts s = storesFrom(kStore);
    const auto at = [&](const char* mod) { return s.count(mod) ? s.at(mod) : std::string("none"); };
    check("settings, keys and values without the part's name", vhsave::alike(at("street-race"), "{\"key.rec\":77,\"key.boost\":65,\"owed\":500,\"cfg.level\":2}"), at("street-race"));
    check("a value with braces and commas", vhsave::alike(at("match-day"), "{\"my_jason\":{\"club\":2,\"t\":\"a,b\"}}"), at("match-day"));
    check("what was set aside stays aside", at("riddles") == "{\"aside.now\":3}");
    check("a key of before 2026-12-26 goes along", at("probe") == "{\"key.probe_yes\":89}");
    check("what stays in Better Life is in none", [&] { for (const auto& [f, t] : s) if (t.find("needs") != std::string::npos || t.find("key.home") != std::string::npos || t.find("on") == 1 || t.find("racex") != std::string::npos) return false; return s.count("firefights") == 0; }());
    check("no store: nothing", storesFrom("{\"a\":").empty() && storesFrom("").empty() && storesFrom("[1]").empty());
    auto on = switchesFrom(kStore, true);
    check("what was on is on", on["street-race"] && !on["match-day"] && !on["probe"] && !on["firefights"] && !on["riddles"] && on.size() == 5);
    check("Better Life off: none is on", !switchesFrom(kStore, false)["street-race"]);
    vhsave::Texts older{{"better-life", kStore}, {"match-day", "{\"own\":1}"}};
    check("an older save: the new mods find what was theirs, one that has a store keeps it", intoOlder(older) && older.count("street-race") && older["match-day"] == "{\"own\":1}" && older["better-life"] == kStore);
    vhsave::Texts none{{"pet", "{}"}};
    check("a save without Better Life", intoOlder(none) && none.size() == 1);
    check("favourites", libraryWith("single=1\nfavourite=better-life/Match day\r\nfavourite=better-life/Street race\nfavourite=better-life/Needs\nfavourite=pet\n") ==
                            "single=1\nfavourite=match-day\nfavourite=street-race\nfavourite=better-life/Needs\nfavourite=pet\n");
    check("keys of rows", rowKeysWith("# x\n65\t0\t0\tMOD better-life\tGive up\tStreet race\r\n66\t0\t0\tMOD better-life\tEat\tNeeds\n67\t0\t0\tMOD better-life\tNo heading\n") ==
                              "# x\n65\t0\t0\tMOD street-race\tGive up\tStreet race\r\n66\t0\t0\tMOD better-life\tEat\tNeeds\n67\t0\t0\tMOD better-life\tNo heading\n");

    // ---- the disk
    const fs::path base = argc > 1 ? fs::path(argv[1]) / "modsplit" : fs::temp_directory_path() / "vinco-modsplittest";
    {
        Place p(base, "had");
        put(p.data / "VINCO_LuaMods.ini", "# mine\npet=on\nbetter-life=on\n"), put(p.scripts / "better-life" / "store.json", kStore);
        put(p.scripts / "better-life" / "race-tracks.txt", "a track"), put(p.scripts / "better-life" / "my-riddles.txt", "one\r\n../bad\n");
        put(p.scripts / "better-life" / "one.txt", "r"), put(p.scripts / "better-life" / "one.de.txt", "d"), put(p.scripts / "better-life" / "parts" / "street-race" / "main.lua", "-- old");
        const Done d = carryOver(p.data, p.scripts);
        const std::string ini = text(p.data / "VINCO_LuaMods.ini");
        check("a player who had them: switches", d.did && ini.rfind("# mine\npet=on\nbetter-life=on\n", 0) == 0 && ini.find("street-race=on\n") != std::string::npos && ini.find("match-day=off\n") != std::string::npos, d.say);
        check("stores", vhsave::alike(text(p.scripts / "match-day" / "store.json"), s.at("match-day")) && vhsave::alike(text(p.scripts / "street-race" / "store.json"), s.at("street-race")));
        check("the old one is untouched, and the old folder lies there without a meaning", text(p.scripts / "better-life" / "store.json") == kStore && fs::exists(p.scripts / "better-life" / "parts" / "street-race" / "main.lua"));
        check("own lists", text(p.scripts / "street-race" / "race-tracks.txt") == "a track" && text(p.scripts / "riddles" / "one.txt") == "r" && text(p.scripts / "riddles" / "one.de.txt") == "d");
        put(p.scripts / "street-race" / "store.json", "{\"new\":1}");
        const Done again = carryOver(p.data, p.scripts);
        check("only once", !again.did && again.say.empty() && text(p.scripts / "street-race" / "store.json") == "{\"new\":1}");
    }
    {
        Place p(base, "given up");  // the store was held, and the setup wrote its lines all the same
        const std::string lines = "better-life=on\nstreet-race=on\nriddles=off\nfirefights=off\nmatch-day=off\nprobe=off\n";
        put(p.data / "VINCO_LuaMods.ini", lines), put(p.scripts / "better-life" / "store.json", kStore), put(p.scripts / "better-life" / "race-tracks.txt", "a track");
        put(p.scripts / "match-day" / "store.json", "{\"mine\":1}");
        const Done d = carryOver(p.data, p.scripts);
        check("given up, then switched: the values come at the next start", d.did && vhsave::alike(text(p.scripts / "street-race" / "store.json"), s.at("street-race")) && text(p.scripts / "street-race" / "race-tracks.txt") == "a track", d.say);
        check("... the switches stay, and a store that is there as well", text(p.data / "VINCO_LuaMods.ini") == lines && text(p.scripts / "match-day" / "store.json") == "{\"mine\":1}" && !fs::exists(p.scripts / "firefights" / "store.json"));
        check("... once", !carryOver(p.data, p.scripts).did);
    }
    {
        Place p(base, "broken");
        put(p.data / "VINCO_LuaMods.ini", "better-life=on"), put(p.scripts / "better-life" / "store.json", "{\"on.street-race\":tr");
        const Done d = carryOver(p.data, p.scripts);
        check("a damaged store: they stay off, nothing breaks and nothing is written over", d.did && text(p.data / "VINCO_LuaMods.ini").find("better-life=on\nstreet-race=off\n") == 0 && !fs::exists(p.scripts / "street-race" / "store.json") &&
              text(p.scripts / "better-life" / "store.json") == "{\"on.street-race\":tr", d.say);
    }
    {
        Place p(base, "half");
        put(p.data / "VINCO_LuaMods.ini", "better-life=on\n"), put(p.scripts / "better-life" / "store.json", kStore), put(p.scripts / "street-race" / "store.json", "{\"mine\":1}");
        carryOver(p.data, p.scripts);
        check("a store that is there already is not written over", text(p.scripts / "street-race" / "store.json") == "{\"mine\":1}" && text(p.data / "VINCO_LuaMods.ini").find("street-race=on") != std::string::npos);
    }
    {
        Place p(base, "new");
        fs::create_directories(p.data);
        const Done d = carryOver(p.data, p.scripts);
        check("somebody new: none is on", d.did && text(p.data / "VINCO_LuaMods.ini").find("street-race=off") != std::string::npos && text(p.data / "VINCO_LuaMods.ini").find("=on\n") == std::string::npos);
    }
    {
        Place p(base, "old version");
        for (const char* m : {"street-race", "riddles", "firefights", "match-day", "probe"}) fs::remove_all(p.scripts / m);
        put(p.data / "VINCO_LuaMods.ini", "better-life=on\n"), put(p.scripts / "better-life" / "store.json", kStore);
        check("the new folders are not there yet: nothing is decided", !carryOver(p.data, p.scripts).did && text(p.data / "VINCO_LuaMods.ini") == "better-life=on\n");
        put(p.scripts / "street-race" / "main.lua", "--");
        check("only one of them came: only that one", carryOver(p.data, p.scripts).did && text(p.data / "VINCO_LuaMods.ini") == "better-life=on\nstreet-race=on\n", text(p.data / "VINCO_LuaMods.ini"));
    }
    fs::remove_all(base);
    return vtest::finish("modsplittest");
}
