// The files of mod profiles, the ready ones, and what a profile would change (menu/mod_profiles.h). How the menu puts one in place with
// real mods: tests/luarowstest.cpp.
//   modprofiletest <source folder>
#include "../menu/mod_profiles.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

#include "../menu/mod_index.h"
#include "support/check.h"

using namespace vhmods;
#define CHECK(...) check(#__VA_ARGS__, (__VA_ARGS__))

namespace {
std::string again(const std::string& text) {
    Json v;
    return JsonReader::read(text, &v) ? jsonText(v) : "no";
}
void json() {
    CHECK(again(" { \"a\" : [1, -2.5e3, true, null, \"x\\n\\u00e9\\ud83d\\ude00\"] } ") == "{\"a\":[1,-2.5e3,true,null,\"x\\n\xC3\xA9\xF0\x9F\x98\x80\"]}");
    CHECK(again("\xEF\xBB\xBF{}") == "{}");
    for (const char* bad : {"", "{", "{\"a\"}", "[1,]", "{\"a\":1,}", "tru", "1 2", "\"a", "\"\\x\"", "\"\\ud800\"", "\"\\udc00\"", "-", "1.2.3", "\"a\nb\"", "{1:2}"}) check(bad, again(bad) == "no");
    CHECK(again(std::string(12, '[') + std::string(12, ']')) != "no" && again(std::string(5000, '[')) == "no");  // no depth that eats the stack
}
void files() {
    Profile p;
    p.name = "Mine \"1\"", p.about = "What I like", p.restOff = true;
    p.mods["b"].on = true, p.mods["b"].hasSettings = true, p.mods["b"].settings = "{\"size\":3,\"key:go\":70,\"name\":\"R\xC3\xB6x\"}";
    p.mods["b"].rows = {{"Page", "Row \\ 1", "0.3"}};
    p.mods["a"].parts = {{"One", true}, {"Two", false}};
    const std::string text = writeProfile(p);
    Profile r;
    std::string why;
    CHECK(parseProfile(text, &r, &why) && r.name == p.name && r.about == p.about && r.restOff && r.mods.size() == 2 && writeProfile(r) == text);
    CHECK(r.mods["b"].settings == "{\"size\":3,\"name\":\"R\xC3\xB6x\"}" && text.find("key:") == std::string::npos);  // no key of the player's leaves the computer
    CHECK(r.mods["b"].rows.size() == 1 && r.mods["b"].rows[0].label == "Row \\ 1" && r.mods["a"].parts["One"] && !r.mods["a"].parts["Two"] && !r.mods["a"].hasSettings);
    for (const auto& [bad, says] : std::vector<std::pair<std::string, std::string>>{{"nonsense", "not written as a profile"}, {"{}", "not a profile"}, {"{\"vinco_profile\":2,\"mods\":{}}", "newer version"}, {"[]", "not written"}, {std::string(kProfileMost + 1, ' '), "over 1 MB"}})
        check("no profile: " + bad.substr(0, 40), !parseProfile(bad, &r, &why) && why.find(says) != std::string::npos, why);
    // from somebody else: what does not belong there is left out
    {  // of before 2026-12-30: five parts of Better Life are mods now
        const std::string old = "{\"vinco_profile\":1,\"mods\":{\"better-life\":{\"on\":true,\"rows\":[[\"Better Life\",\"Street race\",\"on\"],[\"Better Life\",\"Match day\",\"off\"],[\"Better Life\",\"Needs\",\"on\"],"
                                "[\"Street race\",\"Rivals\",\"3\"],[\"Needs\",\"Street race\",\"5\"]],\"parts\":{\"Firefights\":true,\"Needs\":true}},\"firefights\":{\"on\":false}}}";
        CHECK(parseProfile(old, &r, &why));
        const ProfileMod& life = r.mods["better-life"];
        CHECK(r.mods.count("street-race") && r.mods["street-race"].on && r.mods["street-race"].rows.size() == 1 && r.mods["street-race"].rows[0].label == "Rivals" && r.mods.count("match-day") && !r.mods["match-day"].on);
        CHECK(life.on && life.rows.size() == 2 && life.parts.size() == 1 && !r.mods["firefights"].on && !r.mods.count("riddles") && !r.mods.count("probe"));
        std::string off = old;
        off.replace(off.find("{\"on\":true") + 6, 4, "false");
        CHECK(parseProfile(off, &r, &why) && !r.mods["better-life"].on && !r.mods["street-race"].on);
    }
    CHECK(parseProfile("{\"vinco_profile\":1,\"name\":\"a\\nb\",\"mods\":{\"x\":5,\"y\":{\"on\":1},\"z\":{\"on\":true,\"parts\":{\"p\":3},\"rows\":[[1,2,3],[\"a\",\"b\"],[\"a\",\"b\",\"c\"]],\"settings\":[1]},\"\":{\"on\":true}}}", &r, &why));
    CHECK(r.name == "a b" && r.mods.size() == 1 && r.mods["z"].on && r.mods["z"].parts.empty() && r.mods["z"].rows.size() == 1 && !r.mods["z"].hasSettings);
    CHECK(withKeysOf("{\"a\":1}", "{\"a\":2,\"key:go\":70}") == "{\"a\":1,\"key:go\":70}" && withKeysOf("", "broken") == "{}" && withoutKeys("broken") == "{}");
    CHECK(profileFile("My life", {}) == "profile My life.json" && profileFile("My life", {"PROFILE my life.json"}) == "profile My life 2.json");
    CHECK(profileFile("../..\\CON:*?", {}) == "profile CON.json" && profileFile("\xC3\xA4\xC3\xB6", {}) == "profile 1.json" && profileFile("", {}) == "profile 1.json");
}
void changes() {
    Profile now, p;
    now.mods["a"].on = true, now.mods["a"].parts = {{"One", true}, {"Two", false}}, now.mods["a"].rows = {{"P", "x", "1"}, {"P", "y", "off"}};
    now.mods["b"].on = false, now.mods["b"].settings = "{\"s\":1,\"key:k\":3}";
    now.mods["c"].on = true;
    p.mods["a"].on = true, p.mods["a"].parts = {{"One", false}, {"Three", true}}, p.mods["a"].rows = {{"P", "x", "2"}, {"P", "y", "off"}, {"P", "z", "on"}};
    p.mods["b"].on = true, p.mods["b"].hasSettings = true, p.mods["b"].settings = "{\"t\":2}";
    p.mods["gone"].on = true, p.mods["gone too"].on = false;
    int missing = 0;
    auto c = changesOf(p, now, &missing);
    CHECK(missing == 1 && c.size() == 4 && c[0].what == ProfileChange::PARTS && c[0].count == 1 && c[1].what == ProfileChange::SETTINGS && c[1].count == 1 && c[2].folder == "b" && c[2].what == ProfileChange::SWITCH_ON && c[3].count == 2);
    p.restOff = true;
    CHECK(changesOf(p, now).size() == 5 && changesOf(p, now).back().folder == "c" && changesOf(now, now).empty());
}
void ordered() {
    Profile p, r;
    std::string why;
    p.name = "Mine", p.mods["a"].on = p.mods["b"].on = true;
    CHECK(writeProfile(p).find("order") == std::string::npos && parseProfile(writeProfile(p), &r, &why) && !r.hasOrder);  // as every profile before
    p.hasOrder = true;
    CHECK(parseProfile(writeProfile(p), &r, &why) && r.hasOrder && r.order.empty());  // the normal order is an order too
    p.order = {"b", "gone", "a \"x\""};
    CHECK(parseProfile(writeProfile(p), &r, &why) && r.order == p.order && writeProfile(r) == writeProfile(p));
    CHECK(parseProfile("{\"vinco_profile\":1,\"order\":[1,\"b\",\"B\",[],\"\"],\"mods\":{\"a\":{\"on\":true}}}", &r, &why) && r.hasOrder && r.order == Order({"b"}));
    CHECK(parseProfile("{\"vinco_profile\":1,\"order\":\"b\",\"mods\":{\"a\":{\"on\":true}}}", &r, &why) && !r.hasOrder);
    Profile now;
    now.mods["a"].on = now.mods["b"].on = true, now.hasOrder = true;
    CHECK(changesOf(p, now).size() == 1 && changesOf(p, now)[0].what == ProfileChange::ORDER);
    now.order = {"b", "a"};
    CHECK(changesOf(p, now).empty());  // the mods that are there stand the same
    p.hasOrder = false;
    CHECK(changesOf(p, Profile(now)).empty());
}
void ready(const std::string& source) {
    namespace fs = std::filesystem;
    const auto whole = [](const fs::path& path) { std::ifstream in(path, std::ios::binary); return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); };
    std::vector<std::pair<std::string, bool>> there = {{"of somebody", false}};
    std::set<std::string> folders, parts;
    for (const auto& dir : fs::directory_iterator(fs::u8path(source) / "mods-builtin" / "scripts")) if (dir.is_directory()) there.push_back({dir.path().filename().u8string(), true}), folders.insert(there.back().first);
    std::vector<std::string> names;
    for (const Part& p : parseBundleLua(whole(fs::u8path(source) / "mods-builtin" / "scripts" / "better-life" / "main.lua")).parts) names.push_back(p.name), parts.insert(p.name);
    CHECK(folders.size() >= 21 && parts.size() >= 40);
    for (const ReadyProfile& r : kReadyProfiles) {  // no name in the lists that nobody has
        for (const std::string& folder : splitList(r.mods, ' ')) check(std::string(r.name) + ": mod " + folder, folders.count(folder) == 1);
        for (const std::string& part : splitList(r.parts, '|')) check(std::string(r.name) + ": part " + part, parts.count(part) == 1);
    }
    const auto all = readyProfiles(there, names);
    CHECK(all.size() == 5 && all[0].mods.count("of somebody") == 0 && all[0].mods.at("pet").on && !all[0].mods.at("chaos").on && all[0].mods.at("better-life").parts.size() == parts.size());
    CHECK(all[4].restOff && all[4].mods.count("of somebody") && std::none_of(all[4].mods.begin(), all[4].mods.end(), [](const auto& m) { return m.second.on; }));
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return printf("modprofiletest <source folder>\n"), 2;
    json(), files(), changes(), ordered(), ready(argv[1]);
    return vtest::finish("modprofiletest");
}
