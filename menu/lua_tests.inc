// SETTINGS > Mod tests (2026-12-27): the small way into the automatic tests that the normal version has. The test version has the whole
// Release test in this place (release_test.inc, built with -DVINCO_TEST_VERSION=ON; tests-in-game/README.md says who needs which).
//
// The switch is off at every start and is not saved. On, it looks for the test pack: the files test.lua and *_test.lua of the mods that come
// with VINCO, a download of its own that is unpacked into the mods folder. Only files this very program was built beside are taken
// (vhmods::readOwnTest, by their SHA-256), so nothing here runs a file from anywhere else; nothing is loaded from the net, and no program.
// A test runs in the Lua state of its mod, as in the test version (menu/lua/testing.cpp, docs/mod-tests.md): the mod is alone, its store and
// its money are the test's. Of what the Release test does the rest is not here: no pictures, no keys and no mouse sent, no measurements.
// Results go to the log and to VINCO/logs/mod-tests-<time>.txt. Nothing is sent anywhere.
//
// Included by release_test.inc when VINCO_RELEASE_TEST is 0. Untested in the game when written.
#include "mod_stores.inc"
#include "release_close.h"  // the copies a run of the test version left when the game closed in it

namespace vhrt {
constexpr const char* kBundle = "better-life";
constexpr ULONGLONG kSettles = 1500;       // ms a mod gets before its test begins
constexpr ULONGLONG kTestMost = 400000;    // ms its test may take, as in the test version
enum Verdict { PASS, FAIL, LOOK, SKIP };
constexpr const char* kVerdict[] = {"PASS", "FAIL", "LOOK", "SKIP"};
struct Result { int verdict; std::string name, detail; };
struct OneTest { std::string folder, part, name; std::string file() const { return part.empty() ? "test.lua" : "parts/" + part + "/test.lua"; } };

bool g_testsOn = false;  // the switch
bool g_on = false;       // a run is on
struct { int there = 0, other = 0, missing = 0; bool looked = false; } g_pack;
std::vector<OneTest> g_list;   // what the page offers
std::vector<OneTest> g_todo;   // what the run still has to do; the first is under test
std::vector<Result> g_results;
size_t g_total = 0;
int g_phase = 0;               // of the first: 0 it begins, 1 it settles, 2 its test runs
size_t g_mod = SIZE_MAX;
ULONGLONG g_since = 0, g_starsSince = 0, g_stopHeld = 0;
bool g_newRows = false;
std::filesystem::path g_report;
struct {
    std::set<std::string> on;                  // your mods that ran
    std::map<std::string, bool> choices;       // and what your switches said
    Vector3 at{};
    float heading = 0.f;
    Ped who{};
    bool unharmed = false, noStars = false;
} g_yours;

void logTest(const std::string& s) { logLine(("mod tests: " + s).c_str()); }
void result(int verdict, const std::string& name, const std::string& detail) {
    g_results.push_back({verdict, name, detail});
    logTest(std::string("RESULT ") + kVerdict[verdict] + " " + name + " - " + detail);
    g_newRows = true;
}
std::string shownName(const OneTest& t) { return t.part.empty() ? t.name : "Better Life, " + t.name; }

// ---------------------------------------------------------------------------------------------------- the pack
std::vector<OneTest> testsOfOurs() {  // every mod that came with VINCO, and every part of Better Life
    std::vector<OneTest> out;
    for (const auto& m : g_lua.mods()) {
        if (!vhmods::cameWithUs(m->folder)) continue;
        if (m->folder == "probe") continue;  // it measures and sends keys: it is a mod of the test version
        const std::filesystem::path dir = scriptsFolder() / std::filesystem::u8path(m->folder);
        out.push_back({m->folder, "", iniName(dir / L"manifest.ini", m->folder)});
        if (m->folder != kBundle) continue;
        std::vector<OneTest> parts;
        std::error_code ec, none;
        for (std::filesystem::directory_iterator it(dir / L"parts", ec), end; !ec && it != end; it.increment(ec)) {
            const std::string id = it->path().filename().u8string();
            if (std::filesystem::exists(it->path() / L"main.lua", none)) parts.push_back({kBundle, id, iniName(it->path() / L"manifest.ini", id)});
        }
        std::sort(parts.begin(), parts.end(), [](const OneTest& a, const OneTest& b) { return a.part < b.part; });
        out.insert(out.end(), parts.begin(), parts.end());
    }
    return out;
}
vhmods::TestFile textOf(const OneTest& t, std::string* text) {
    const size_t at = modNumber(t.folder);
    return at == SIZE_MAX ? vhmods::TestFile::missing : vhmods::readOwnTest(g_lua.mods()[at]->dir, t.folder, t.file(), text);
}
void lookAtPack() {  // reads every test once: when the switch goes on and when a run begins, never by itself
    g_pack = {}, g_pack.looked = true, g_list.clear();
    std::string text;
    for (const OneTest& t : testsOfOurs()) {
        switch (textOf(t, &text)) {
        case vhmods::TestFile::same: ++g_pack.there, g_list.push_back(t); break;
        case vhmods::TestFile::other: ++g_pack.other; break;
        case vhmods::TestFile::missing: ++g_pack.missing; break;
        }
    }
    logTest("the test pack: " + std::to_string(g_pack.there) + " tests are there, " + std::to_string(g_pack.other) + " are of another version, " + std::to_string(g_pack.missing) + " are missing");
    g_newRows = true;
}

// ---------------------------------------------------------------------------------------------------- the run
bool putAside() {  // false: a store could not be copied, and no mod is tested then
    bool all = true;
    g_yours.on.clear(), g_yours.choices = g_lua.choices();
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        const std::string folder = g_lua.mods()[i]->folder;
        if (g_lua.mods()[i]->on) g_yours.on.insert(folder), g_lua.setOn(i, false);  // writes its store
        if (!vhmods::cameWithUs(folder)) continue;  // no test writes there
        storeAside(folder);
        std::error_code ec;
        all = all && std::filesystem::exists(storeKept(folder), ec);
    }
    return all;
}
void giveBack() {
    g_lua.tap = {};
    bool all = true;
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        const std::string folder = g_lua.mods()[i]->folder;
        if (g_lua.mods()[i]->on) g_lua.setOn(i, false);
        if (vhmods::cameWithUs(folder)) all = storeBack(folder) && all;
        if (g_yours.on.count(folder)) g_lua.setOn(i, true);
    }
    g_lua.setChoices(g_yours.choices);
    rebuildLuaModsPage();
    rebuildLuaPage();
    logTest(std::string("your mods are back as they were") + (all ? "" : "; a store.before-test.json could not be put back, it lies beside store.json"));
}
void recover() {  // the game ended in a run, of this version or of the test version: the stores lie beside
    static bool looked = false;
    if (looked || g_on || !g_luaLoaded) return;
    looked = true;
    std::error_code ec;
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        const std::string folder = g_lua.mods()[i]->folder;
        if (!std::filesystem::exists(storeKept(folder), ec)) continue;
        const bool on = g_lua.mods()[i]->on;
        if (on) g_lua.setOn(i, false);
        const bool ok = storeBack(folder);
        if (on) g_lua.setOn(i, true);
        logTest("the last test did not end by itself, " + folder + (ok ? " has its own store again" : ": store.before-test.json could not be put back"));
    }
    if (std::filesystem::exists(menuFile(L"VINCO_ReleaseTest.txt"), ec)) logTest("VINCO_ReleaseTest.txt is there: only the test version reads it");
}
void writeReport(const std::string& how) {
    int n[4] = {};
    for (const Result& r : g_results) ++n[r.verdict];
    const std::string sum = std::to_string(n[PASS]) + " pass, " + std::to_string(n[FAIL]) + " fail, " + std::to_string(n[LOOK]) + " to look at, " + std::to_string(n[SKIP]) + " skipped";
    std::string text = std::string("VINCO ") + VINCO_RELEASE_TEXT + ", mod tests, " + how + "\n" + sum + "\n\n";
    for (const int v : {static_cast<int>(FAIL), static_cast<int>(LOOK), static_cast<int>(SKIP), static_cast<int>(PASS)})
        for (const Result& r : g_results)
            if (r.verdict == v) text += std::string(kVerdict[v]) + "\t" + r.name + "\t" + r.detail + "\n";
    const bool wrote = writeFileAtomic(g_report, text);
    logTest(how + ": " + sum + (wrote ? "; VINCO/logs/" + g_report.filename().u8string() : "; the file with the results could not be written"));
}
void takeTap(const std::string& name) {  // what the test said since the last look
    lh::Tap& t = g_lua.tap;
    for (const auto& s : t.said) result(std::clamp(s.verdict, 0, 3), s.name.empty() ? name : s.name, s.detail);
    t.said.clear(), t.log.clear();
}
void endOne(int verdict = PASS, const std::string& what = "") {  // the first of the list is over; WHAT: more than its own answers
    const std::string name = shownName(g_todo.front());
    takeTap(name);
    if (!what.empty()) result(verdict, name + ": the test", what);
    g_lua.tap.on = g_lua.tap.busy = false, g_lua.tap.shot.clear();
    if (g_mod < g_lua.mods().size()) {
        const lh::Mod& mod = *g_lua.mods()[g_mod];
        if (!mod.faulted.empty()) result(FAIL, name + ": natives", std::to_string(mod.faulted.size()) + " natives it calls faulted in the game, see the log");
        if (!mod.on && !mod.error.empty() && mod.error != what) result(FAIL, name + ": runs", "stopped by an error: " + mod.error);
        if (mod.on) g_lua.setOn(g_mod, false);
    }
    if (myVehicle().valid()) PED::_WARP_PED_OUT_OF_VEHICLE(me());  // one test left you in an ambulance, and the next mod began in there
    dropStars();
    g_todo.erase(g_todo.begin()), g_phase = 0, g_mod = SIZE_MAX;
}
void finish(const std::string& how, bool goHome) {
    if (!g_on) return;
    if (g_phase) endOne(SKIP, how);
    for (const OneTest& t : g_todo) result(SKIP, shownName(t), "not run: " + how);
    g_todo.clear(), g_phase = 0, g_on = false, g_stopHeld = 0;
    giveBack();
    vhgs::backFromTest();
    g_wish.you.unharmed = g_yours.unharmed, g_wish.law.noStars = g_yours.noStars;
    if (!g_yours.unharmed && me().valid()) setWhole(me(), false);
    writeReport(how);
    if (goHome && me().valid() && me() == g_yours.who && distanceBetween(ENTITY::GET_ENTITY_COORDS(me(), FALSE), g_yours.at) > 30.f) {
        beginTeleport(g_yours.at, "where you were");
        ENTITY::SET_ENTITY_HEADING(me(), g_yours.heading);
    }
    notify("Mod tests: " + how + ". The answers are in SETTINGS > Mod tests and in VINCO/logs");
    g_newRows = true;
}
void start(const std::vector<OneTest>& what) {
    if (g_on) return notify("Mod tests: already running");
    const Ped p = me();
    if (!p.valid() || !vhgs::playing()) return notify("Mod tests: start them while you play");
    if (!g_luaLoaded || g_luaChoicesUnread) return notify("Mod tests: the mods are not loaded yet, or another program holds their list");
    if (myVehicle().valid()) return notify("Mod tests: get out of the vehicle first");
    if (transformed()) return notify("Mod tests: go back to your own character first");
    if (vhfind::on()) return notify("Mod tests: end the search for the mod that crashes the game first");
    if (g_camMode != CAM_OFF || g_wish.you.throughWalls) return notify("Mod tests: switch Freecam and 'Fly through everything' off first");
    if (vinco::weather::missionNow() == 1 && vinco::weather::activityNow() != 1) return notify("Mod tests: finish the mission first");
    if (what.empty()) return notify("Mod tests: the test pack is not there");
    SYSTEMTIME t;
    GetLocalTime(&t);
    char file[64];
    snprintf(file, sizeof(file), "mod-tests-%04u-%02u-%02u_%02u%02u%02u.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    g_report = logsFolder() / file;
    g_yours.at = ENTITY::GET_ENTITY_COORDS(p, FALSE), g_yours.heading = ENTITY::GET_ENTITY_HEADING(p), g_yours.who = p;
    g_yours.unharmed = g_wish.you.unharmed, g_yours.noStars = g_wish.law.noStars;
    if (!putAside()) {
        giveBack();
        return notify("Mod tests: not started, what your mods have saved could not be copied. Is the disk full?");
    }
    setMenuOpen(false);
    g_wish.you.unharmed = true, g_wish.law.noStars = false;  // the slow tick keeps it up; a test of the police needs its stars
    g_results.clear(), g_todo = what, g_total = what.size(), g_phase = 0, g_starsSince = 0, g_on = true;
    vhgs::keepForTest();  // your widgets: a mod may move them
    logTest("START " + std::to_string(g_total) + " tests; " + std::to_string(g_yours.on.size()) + " of your mods were on and stand aside");
    g_newRows = true;
}
void beginOne(ULONGLONG now) {
    const OneTest& t = g_todo.front();
    logTest("TEST " + shownName(t));  // the last one in the log is where a crash happened
    g_phase = 1, g_since = now, g_starsSince = 0;
    g_mod = modNumber(t.folder);
    if (g_mod == SIZE_MAX) return endOne(SKIP, "the mod is not loaded");
    dropStars();
    if (g_lua.mods()[g_mod]->on) g_lua.setOn(g_mod, false);
    std::string store = "{}";  // alone and as new; of Better Life only this part
    if (t.folder == kBundle) {
        store = "{";
        for (const OneTest& o : testsOfOurs())
            if (!o.part.empty()) store += (store.size() > 1 ? "," : "") + ("\"on." + o.part + "\":") + (o.part == t.part ? "true" : "false");
        store += "}";
    }
    writeFileAtomic(storeOf(t.folder), store);
    if (!g_lua.setOn(g_mod, true)) return endOne(FAIL, "it does not start: " + g_lua.mods()[g_mod]->error);
    if (g_lua.mods()[g_mod]->outside) endOne(SKIP, "its files are not the ones of this version");
}
void goOn(ULONGLONG now) {
    const OneTest& t = g_todo.front();
    if (!g_phase) return beginOne(now);
    const std::string name = shownName(t);
    if (g_phase == 1) {
        if (now - g_since < kSettles) return;
        std::string text, why;
        const vhmods::TestFile got = textOf(t, &text);
        if (got != vhmods::TestFile::same) return endOne(SKIP, got == vhmods::TestFile::other ? "its test is of another version" : "its test is not there");
        if (!g_lua.testStart(g_mod, t.part.empty() ? "@" + t.folder + "/main.lua" : "=" + t.part, name, text, t.part, &why)) return endOne(FAIL, why);
        g_phase = 2, g_since = now;
        return;
    }
    takeTap(name);
    if (g_mod >= g_lua.mods().size() || !g_lua.mods()[g_mod]->on) return endOne(FAIL, "the mod went off in the middle of its test");
    if (!g_lua.tap.shot.empty()) logTest("no picture in this version: " + g_lua.tap.shot), g_lua.tap.shot.clear();
    if (g_lua.tap.tap.key) logTest("no key is pressed in this version"), g_lua.tap.tap = {};
    // Real stars go after some seconds, before the game arrests you in the test; the mods that are about them keep theirs. As in release_mods.inc.
    const auto aboutStars = [&t] {
        for (const char* k : {"police-supremacy", "wanted", "city-services", "prison", "bounty"}) if (t.part == k || t.folder.find(k) != std::string::npos) return true;
        return false;
    };
    if (aboutStars() || !PLAYER::GET_PLAYER_WANTED_LEVEL(me())) g_starsSince = 0;
    else if (!g_starsSince) g_starsSince = now;
    else if (now - g_starsSince > (t.part == "home" ? 45000u : 6000u)) logTest("stars in the test of " + name + ", taken away before the game arrests you"), dropStars(), g_starsSince = 0;
    if (!g_lua.tap.busy) return g_lua.tap.error.empty() ? endOne() : endOne(FAIL, g_lua.tap.error);
    if (now - g_since > kTestMost) endOne(FAIL, "it did not come to its end within " + std::to_string(kTestMost / 1000) + " s");
}
void banner() {
    if (g_todo.empty()) return;
    const std::string s = "MOD TESTS  " + std::to_string(g_total - g_todo.size() + 1) + " / " + std::to_string(g_total) + "   " + shownName(g_todo.front());
    vhtheme::rect(0.28f, 0.006f, 0.44f, 0.050f, 0x0E1118E0);
    vhtheme::text(s.c_str(), 0.50f, 0.013f, 0.017f, kText, 1);
    vhtheme::text("You stay where you are. Hold Backspace for one second to stop.", 0.50f, 0.034f, 0.012f, 0xAAB4C0FF, 1);
}
bool endedFromOutside(ULONGLONG now) {  // a mission is never disturbed, and a game that loads takes you with it
    static ULONGLONG at = 0;
    static int loads = 0, mission = 0;
    if (now - at < 500) return false;
    if (now - at > 2000) loads = mission = 0;  // of an earlier run
    at = now;
    loads = DLC::GET_IS_LOADING_SCREEN_ACTIVE() ? loads + 1 : 0;
    mission = vinco::weather::missionNow() == 1 && vinco::weather::activityNow() != 1 ? mission + 1 : 0;
    if (loads >= 8) return finish("ended, the game loads", false), true;
    if (mission >= 2) return finish("ended, a mission began", false), true;
    return false;
}

// ---------------------------------------------------------------------------------------------------- the tab
void turned(bool on) {
    if (on) lookAtPack();
    else if (g_on) finish("stopped", true);
    g_newRows = true;
}
void buildPage() {
    std::vector<MenuRow> rows;
    rows.push_back(headline("Tests of the mods"));
    rows.push_back(onOff("Mod tests", &g_testsOn, turned).explain("For testers. With the test pack in the mods folder, each mod that comes with VINC\xC3\x98 can check itself here while you play. "
        "The pack is a download of its own on the release page; without it there is nothing to run. This switch is off again after every start."));
    if (g_testsOn) {
        if (!g_pack.there)
            rows.push_back(luaNote(g_pack.other ? "The test pack in your mods folder belongs to another version. Take the one from the release page of the version you have."
                                                : "The test pack is not there. Download the file with \"mod-tests\" in its name from the release page, copy what is in its folder \"mods\" into your mods folder, then press Look again."));
        else {
            if (g_pack.other + g_pack.missing) rows.push_back(luaNote("Some tests are missing or belong to another version. They are left out."));
            rows.push_back(confirmed(buttonFor("Run all mod tests", [] { lookAtPack(), start(g_list); }).explain("Tests one mod after the other. Stand outside on foot with free room round you. Your mods stand aside "
                "meanwhile and come back as they were. Hold Backspace for one second to stop. The answers stand below, in the log and in VINCO/logs."),
                "Your mods stand aside while the tests run. The game may save by itself meanwhile. Is your game saved in a place of its own?"));
            rows.back().button.word = "START";
        }
        rows.push_back(buttonFor("Look again", lookAtPack).explain("Looks for the test pack once more, after you have copied it."));
        rows.push_back(buttonFor("Stop the mod tests", [] { g_on ? finish("stopped", true) : notify("Mod tests: not running"); }).explain("Ends the run and gives your mods back."));
        rows.back().button.word = "STOP";
        if (!g_results.empty()) {
            rows.push_back(headline("Answers"));
            for (const int v : {static_cast<int>(FAIL), static_cast<int>(LOOK), static_cast<int>(SKIP), static_cast<int>(PASS)})
                for (const Result& r : g_results)
                    if (r.verdict == v) {
                        rows.push_back(buttonFor(r.name, [] {}).explain(r.detail));
                        rows.back().read.live = std::make_shared<std::string>(kVerdict[v]);
                        rows.back().read.asItIs = true;  // PASS and FAIL as the log and the guide write them; "FAIL" is a button elsewhere
                    }
        }
        if (!g_list.empty()) rows.push_back(headline("One mod alone"));
        for (const OneTest& t : g_list) {
            rows.push_back(buttonFor(shownName(t), [t] { start({t}); }).explain("Runs the test of this mod alone. Your mods stand aside meanwhile and come back as they were."));
            rows.back().button.word = "TEST";
        }
    }
    replacePageItems(RELEASE_TEST_P, std::move(rows));
}
void showTab() {  // in SETTINGS, always
    auto& tabs = g_groups.pages[9];
    if (std::find(tabs.begin(), tabs.end(), RELEASE_TEST_P) == tabs.end()) tabs.push_back(RELEASE_TEST_P);
}

// ---------------------------------------------------------------------------------------------------- called by the menu
bool running() { return g_on; }
// From vincoStart, before anything reads a file: the game closed in a run of the test version, and the next start is one of this version.
std::string g_closedSaid;
void closedInTheMiddle() {
    const vhclose::Kept kept{dataFolder()};
    std::error_code ec;
    if (kept.home.empty() || !std::filesystem::exists(kept.to(), ec)) return;
    const bool closed = kept.there();
    std::string said;
    const bool all = kept.back(&said);
    if (!closed) return;
    g_closedSaid = said;
    logLine(("VINCO: the game closed in the last run of the release test. Your files beside the menu as they stood before it: " + said + (all ? "" : ". The copies stay in VINCO_ReleaseTestKept and are tried again")).c_str());
}
void tick() {
    showTab();
    recover();
    if (!g_closedSaid.empty() && vhgs::playing()) g_closedSaid.clear(), notify("Release test: the game closed in the last run. Your settings and lists are as they stood before it");
    static bool wasOpen = false;
    const bool open = g_open && !g_book.way.empty() && g_book.way.back() == RELEASE_TEST_P;
    if (open && (!wasOpen || g_newRows)) buildPage(), g_newRows = false;
    wasOpen = open;
    if (!g_on) return;
    const ULONGLONG now = GetTickCount64();
    const Ped p = me();
    if (!p.valid() || ENTITY::IS_ENTITY_DEAD(p)) return finish("ended, you died or the game took your character away", false);
    if (!(p == g_yours.who)) return finish("ended, another character", false);
    if (endedFromOutside(now)) return;
    if (keyDownRaw(VK_BACK) && gameInFront()) {
        if (!g_stopHeld) g_stopHeld = now;
        if (now - g_stopHeld > 1000) return finish("stopped with Backspace", true);
    } else g_stopHeld = 0;
    if (g_todo.empty()) return finish("done", true);
    banner();
    goOn(now);
}
void shutdown() {  // the menu goes: your mods and their stores are as before
    if (g_on) finish("ended, the menu was closed", false);
}
}  // namespace vhrt
