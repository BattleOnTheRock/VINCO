// Release test, part "Lua mods" (2026-12-22): every built-in mod and every part of Better Life, one after the other and alone.
// Each starts with an empty store of its own, its switches, choices and sliders are turned each way and back, then its
// test.lua runs (menu/lua/testing.cpp, docs/mod-tests.md). Everything it does meanwhile goes into mod-values.tsv beside the report.
// Your own mods, their stores and your money are as before afterwards, also when the game ended in the middle.
#include "mod_stores.inc"  // storeAside, storeBack, wholeFile, iniName
namespace vhrt {
bool g_modsRest = false;   // the mods' clock stands: while the menu's own rows are tested (tickLua)
struct { bool set = false; std::vector<std::string> on; std::ofstream values; bool sky = false; } g_mt;
struct ModUnderTest { std::string folder, part, name; };

bool takesLong(const ModUnderTest& m) { return m.folder == "probe"; }  // its test is the round of measurements: up to 25 minutes
ULONGLONG timeFor(const ModUnderTest& m) {                           // ms for the test of a mod
    return takesLong(m) && !rehearsal() ? 1800000ull : 400000ull * static_cast<ULONGLONG>(std::max(1, rehearsal()));
}
std::vector<ModUnderTest> modsToTest() {
    std::vector<ModUnderTest> out;
    const std::filesystem::path root = scriptsFolder();
    std::error_code ec;
    for (const auto& m : g_lua.mods()) {
        const std::filesystem::path dir = root / std::filesystem::u8path(m->folder);
        const std::string all = wholeFile(dir / L"manifest.ini");
        if (all.find("VINC") == std::string::npos) continue;  // somebody else's mod: not ours to turn on
        if (m->folder == kLife) {
            std::vector<ModUnderTest> parts;
            for (std::filesystem::directory_iterator it(dir / L"parts", ec), end; !ec && it != end; it.increment(ec)) {  // never a range-for: its step throws
                std::error_code none;
                if (!std::filesystem::exists(it->path() / L"main.lua", none)) continue;
                const std::string id = it->path().filename().u8string();
                parts.push_back({kLife, id, iniName(it->path() / L"manifest.ini", id)});
            }
            ec.clear();
            std::sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.part < b.part; });
            out.push_back({kLife, "", "Better Life"});
            out.insert(out.end(), parts.begin(), parts.end());
        } else out.push_back({m->folder, "", iniName(dir / L"manifest.ini", m->folder)});  // the game probe too: its test takes the measurements
    }
    if (!g_onlyMods.empty())  // "mods:rides,conversations" in the file: these alone, to look at a fix again without the whole round
        out.erase(std::remove_if(out.begin(), out.end(), [](const ModUnderTest& m) { return !g_onlyMods.count(m.part.empty() ? m.folder : m.part); }), out.end());
    // The game probe first: the coming parts wait for its measurements, and a run that ends early has them all the same.
    if (!rehearsal()) std::stable_partition(out.begin(), out.end(), takesLong);
    if (rehearsal() && out.size() > 4) out.erase(out.begin() + 4, out.end());  // enough to try the way it works; tests/modtest.cpp runs all of them
    return out;
}
void modsBegin() {
    if (g_mt.set) return;
    g_mt.set = true, g_mt.on.clear();
    skyKeep(), g_mt.sky = true;
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        const std::string folder = g_lua.mods()[i]->folder;
        if (g_lua.mods()[i]->on) g_mt.on.push_back(folder), g_lua.setOn(i, false);  // writes its store
        storeAside(folder);
    }
    std::error_code ec;
    const std::filesystem::path values = g_folder / L"mod-values.tsv";
    const bool first = !std::filesystem::exists(values, ec);  // in a round the mods stand aside more than once: what was measured before stays
    g_mt.values.open(values, std::ios::binary | std::ios::app);
    if (first) g_mt.values << "mod\tms\tkind\twhat\n";
    line(fmt("mods: %zu of yours were on and stand aside now", g_mt.on.size()));
}
void modsEnd() {
    g_modsRest = false;
    if (!g_mt.set) return;
    g_mt.set = false;
    if (g_lua.tap.tap.key) freeKey(static_cast<BYTE>(g_lua.tap.tap.key));  // the round was stopped while a test held it
    g_lua.tap = {};
    g_lua.tap.rehearsal = rehearsal() != 0;
    bool all = true;
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        if (g_lua.mods()[i]->on) g_lua.setOn(i, false);
        const std::string folder = g_lua.mods()[i]->folder;
        all &= storeBack(folder);
        if (std::find(g_mt.on.begin(), g_mt.on.end(), folder) != g_mt.on.end()) g_lua.setOn(i, true);
    }
    if (g_mt.values.is_open()) g_mt.values.close();
    if (g_mt.sky) g_mt.sky = false, skyBack();
    rebuildLuaModsPage();
    rebuildLuaPage();
    line(std::string("mods: yours are back as they were") + (all ? "" : "; a store.before-test.json could not be put back, it lies beside store.json"));
}
void modsRecover() {  // the game ended during the test of the mods: the stores lie beside
    static bool looked = false;
    if (looked || g_mt.set || g_life.set || !g_luaLoaded) return;
    looked = true;
    std::error_code ec;
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        const std::string folder = g_lua.mods()[i]->folder;
        if (!std::filesystem::exists(storeKept(folder), ec)) continue;
        const bool on = g_lua.mods()[i]->on;
        if (on) g_lua.setOn(i, false);
        const bool ok = storeBack(folder);
        if (on) g_lua.setOn(i, true);
        line("mods: the last test did not end by itself, " + folder + (ok ? " has its own store again" : ": store.before-test.json could not be put back"));
    }
}
struct { int cases = 0, pass = 0, fail = 0, look = 0, values = 0; std::string names; } g_tapCount;  // what the test of a round's question said
void takeTap(const std::string& name, ULONGLONG from) {  // what the test said and saw since the last look
    lh::Tap& t = g_lua.tap;
    static const int kVerdictOf[] = {PASS, FAIL, LOOK, SKIP};
    for (const auto& s : t.said) {
        const int v = kVerdictOf[std::clamp(s.verdict, 0, 3)];
        result(v, "Mod " + s.name, s.detail);
        g_tapCount.pass += v == PASS, g_tapCount.look += v == LOOK;
        if (v == FAIL && ++g_tapCount.fail <= 5) g_tapCount.names += (g_tapCount.names.empty() ? "" : "; ") + s.name;
    }
    t.said.clear();
    for (const auto& l : t.log) {
        std::string text = l.text;
        for (char& c : text) if (c == '\t' || c == '\n' || c == '\r') c = ' ';
        g_tapCount.cases += l.kind == "case", g_tapCount.values += l.kind == "value";
        if (l.kind == "round") roundHeard(text);  // release_rounds.inc: which question the game probe is at
        g_mt.values << name << '\t' << (l.at > from ? l.at - from : 0) << '\t' << l.kind << '\t' << text << '\n';
    }
    if (!t.log.empty()) g_mt.values.flush();  // there even after a crash
    t.log.clear();
}
// Keys: every key row takes another key and gives it back.
void keyRows(size_t mod, const std::string& name) {
    int n = 0;
    std::string bad;
    for (size_t p = 0; mod < g_lua.mods().size() && p < g_lua.mods()[mod]->pages.size(); ++p)
        for (size_t i = 0; i < g_lua.mods()[mod]->pages[p].rows.size(); ++i) {
            auto& it = g_lua.mods()[mod]->pages[p].rows[i];
            if (it.kind != lh::Item::KEY) continue;
            const int was = it.vk;
            const std::string label = it.label, why = g_lua.bindKey(g_lua.generation(), mod, p, i, VK_F20);
            const bool took = why.empty() && g_lua.mods()[mod]->pages[p].rows[i].vk == VK_F20;
            const std::string back = g_lua.bindKey(g_lua.generation(), mod, p, i, was);
            ++n;
            if (!took || !back.empty()) bad += (bad.empty() ? "" : ", ") + label + " " + why + back;
        }
    if (n) result(bad.empty() ? PASS : FAIL, "Mod " + name + ": its keys", bad.empty() ? fmt("%d key rows took another key and their own back", n) : bad);
}
// What a picture is of: the last thing the mod made. On 2026-12-25 patrol cars, suspects and boats stood beside the picture, for it showed what
// the player looks at. Is it out of sight or far off, a camera of the test looks at it; a mod's own camera is left alone.
void lookFrom(const Vector3& c, float h, float d, float up, float lift, float fov, float clear);  // release_topics.inc
bool turnToSubject(const std::vector<Entity>& made) {
    if (rehearsal() || made.empty() || vhgs::g_testCamera || !CAM::IS_GAMEPLAY_CAM_RENDERING()) return false;
    const Entity e = made.back();
    if (!there(e)) return false;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE), you = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const float far_ = distanceBetween(at, you);
    if (far_ < 1.f || far_ > 90.f || (far_ < 12.f && ENTITY::IS_ENTITY_ON_SCREEN(e))) return false;
    const bool person = ENTITY::IS_ENTITY_A_PED(e);
    lookFrom(at, std::atan2(-(you.x - at.x), you.y - at.y), person ? 3.6f : 8.f, person ? 0.9f : 2.4f, person ? 0.3f : 0.4f, 50.f, person ? 0.7f : 3.f);
    return true;
}
// Where you stood when the test of a mod began. On 2026-12-27 a made-up bus put you into the sea, and the tests of five more mods ran out there.
struct { Vector3 at{}; float heading = 0.f; bool wet = false, set = false; } g_modStood;
void addStoodBack(const std::string& name) {
    add("back from the test of " + name, 14000, [name](ULONGLONG t) {
        if (t == 0) {
            if (!g_modStood.set || !me().valid() || ENTITY::IS_ENTITY_DEAD(me())) return true;
            g_modStood.set = false;
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
            const float far_ = distanceBetween(at, g_modStood.at);
            const bool wet = ENTITY::IS_ENTITY_IN_WATER(me()) != FALSE && !g_modStood.wet;
            if (!wet && far_ <= 50.f) return true;
            line(fmt("mods: %s left you %.0f m from where its test began, at %.1f %.1f %.1f%s: you are put back", name.c_str(), far_, at.x, at.y, at.z, wet ? ", in the water" : ""));
        }
        holdAt(g_modStood.at);
        if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        ENTITY::SET_ENTITY_HEADING(me(), g_modStood.heading);
        return true;
    });
}
// MORE: further keys of the store the mod begins with, as ",\"key\":value"; MOST: ms its test may take, 0 as usual.
void addModTest(const ModUnderTest& m, const std::string& more = "", ULONGLONG most = 0, const std::string& before = "") {
    if (!most) most = timeFor(m);
    add("mod: " + m.name, most + 20000, [m, more, most, before](ULONGLONG t) {
        static size_t at = SIZE_MAX;
        static ULONGLONG since = 0, shotAt = 0;
        static uint64_t from = 0;
        static int shotStep = 0;
        static bool turned = false;
        static ULONGLONG starsSince = 0, keyAt = 0;
        static int keyDown = 0;  // the key of T.tap that is held just now
        const std::string name = m.part.empty() ? m.name : "Better Life, " + m.name;
        auto over = [&](int verdict, const std::string& what) {
            if (!what.empty()) result(verdict, "Mod " + name + ": the test", what);
            // On 2026-12-25 a test that was cut off counted as "yes, 0 not": the cases behind the cut were never asked.
            if (verdict == FAIL && !what.empty()) ++g_tapCount.fail, g_tapCount.names += (g_tapCount.names.empty() ? "" : "; ") + name + ": the test: " + what;
            takeTap(name, from);
            g_lua.tap.on = g_lua.tap.busy = false, g_lua.tap.shot.clear(), g_lua.tap.tap = {};
            if (const int k = std::exchange(keyDown, 0)) putKey(static_cast<BYTE>(k), KEYEVENTF_KEYUP);
            if (turned) turned = false, topicCamOff();
            g_quiet = false;
            if (at < g_lua.mods().size()) {
                const auto& mod = *g_lua.mods()[at];
                if (!mod.faulted.empty()) result(FAIL, "Mod " + name + ": natives", fmt("%zu natives it calls faulted in the game, see the log", mod.faulted.size()));
                if (!mod.on && !mod.error.empty()) result(FAIL, "Mod " + name + ": runs", "stopped by an error: " + mod.error);
                if (mod.on) g_lua.setOn(at, false);
            }
            // On 2026-12-24 one test left you in an ambulance, and every mod after it was tested sitting in there.
            if (!rehearsal() && myVehicle().valid()) line("mods: " + name + " left you in a vehicle, you are put out of it"), PED::_WARP_PED_OUT_OF_VEHICLE(me());
            dropStars();
            return true;
        };
        if (t == 0) {
            at = modNumber(m.folder.c_str());
            if (at == SIZE_MAX || !g_mt.set) return true;
            setMenuOpen(false);
            dropStars();
            g_modStood = {ENTITY::GET_ENTITY_COORDS(me(), FALSE), ENTITY::GET_ENTITY_HEADING(me()), ENTITY::IS_ENTITY_IN_WATER(me()) != FALSE, true};
            PLAYER::SET_MAX_WANTED_LEVEL(5);
            // By day, so that the pictures show something: on 2026-12-25 whole mods were tested in the dark. modsEnd puts the hour back.
            if (const int hour = CLOCK::GET_CLOCK_HOURS(); g_mt.sky && (hour < 7 || hour > 18)) CLOCK::SET_CLOCK_TIME(11, 0, 0, FALSE);
            g_wish.law.noStars = false;
            if (g_lua.mods()[at]->on) g_lua.setOn(at, false);
            // alone and as new; of Better Life only this part
            std::string store = "{}";
            if (m.folder == kLife) {
                store = "{";
                std::error_code ec;
                for (std::filesystem::directory_iterator it(storeOf(kLife).parent_path() / L"parts", ec), end; !ec && it != end; it.increment(ec)) {
                    const std::string id = it->path().filename().u8string();
                    store += (store.size() > 1 ? "," : "") + ("\"on." + id + "\":") + (id == m.part ? "true" : "false");
                }
                store += more + "}";
            } else if (!more.empty()) store = "{" + more.substr(1) + "}";
            writeFileAtomic(storeOf(m.folder), store);
            if (!g_lua.setOn(at, true)) return over(FAIL, "it does not start: " + g_lua.mods()[at]->error);
            since = 0, shotStep = 0, starsSince = 0;
        }
        if (!g_phase) {
            if (t < 1500) return false;  // it settles first
            g_phase = 1;
            std::string why;
            const std::filesystem::path dir = storeOf(m.folder).parent_path() / (m.part.empty() ? std::filesystem::path() : std::filesystem::path(L"parts") / std::filesystem::u8path(m.part));
            const std::string text = before + wholeFile(dir / L"test.lua");  // BEFORE: which cases a round wants of it
            g_lua.tap.rehearsal = rehearsal() != 0;
            keyRows(at, name);
            from = g_luaGame.ticks();
            if (!g_lua.testStart(at, m.part.empty() ? "@" + m.folder + "/main.lua" : "=" + m.part, name, text, m.part, &why)) return over(FAIL, why);
            since = t;
            return false;
        }
        takeTap(name, from);
        // A mod stands alone here, without the part that arrests you as a scene. On 2026-12-26 a fight in the test of Police duty brought two stars,
        // and twenty seconds later the game's own arrest took you 700 m away. Real stars go after six seconds, but for the mods that are about them; lying low (part "home", 423) needs its two for a while.
        const auto aboutStars = [&] { for (const char* k : {"police-supremacy", "wanted", "city-services", "prison", "bounty"}) if (m.part == k || m.folder.find(k) != std::string::npos) return true; return false; };
        if (rehearsal() || aboutStars() || !PLAYER::GET_PLAYER_WANTED_LEVEL(me())) starsSince = 0;
        else if (!starsSince) starsSince = t;
        else if (t - starsSince > (m.part == "home" ? 45000u : 6000u)) line(fmt("mods: %d stars in the test of %s, taken away before the game arrests you", PLAYER::GET_PLAYER_WANTED_LEVEL(me()), name.c_str())), dropStars(), starsSince = 0;
        if (at >= g_lua.mods().size() || !g_lua.mods()[at]->on) return over(FAIL, "the mod went off in the middle of its test");
        if (!g_lua.tap.shot.empty()) {  // the test waits for a picture
            if (!shotStep) shotStep = 1, turned = turnToSubject(g_lua.mods()[at]->spawned), shotAt = t + (turned ? 700 : 0);
            if (t >= shotAt && snap(g_lua.tap.shot, t - shotAt, shotStep)) {
                g_lua.tap.shot.clear(), shotStep = 0;
                if (turned) turned = false, topicCamOff();
            }
        }
        if (auto& k = g_lua.tap.tap; keyDown) {
            if (t - keyAt >= static_cast<ULONGLONG>(k.ms)) putKey(static_cast<BYTE>(std::exchange(keyDown, 0)), KEYEVENTF_KEYUP), k.key = 0;
        } else if (k.key) {
            DWORD pid = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            k.pressed = rehearsal() || pid == GetCurrentProcessId();
            if (k.pressed && !rehearsal()) keyDown = k.key, keyAt = t, putKey(static_cast<BYTE>(k.key), 0);
            else k.key = 0;
        }
        // While the game's pause menu is up the mods stand still: a test that opened it with a real key cannot close it. After four seconds that is done here.
        static ULONGLONG paused = 0;
        if (rehearsal() || vhgs::hudShown(vhstate::kHudPauseMenu) != 1) paused = 0;
        else if (!paused || t < paused) paused = t;
        else if (t - paused > 4000 && !keyDown && !g_lua.tap.tap.key) line("mods: the pause menu is open in the test of " + name + ", its key closes it"), g_lua.tap.tap = {VK_ESCAPE, 120, false}, paused = t;
        if (!g_lua.tap.busy) return over(FAIL, g_lua.tap.error);
        if (t - since > most) return over(FAIL, fmt("it did not come to its end within %llu s", most / 1000));
        return false;
    });
    addStoodBack(m.part.empty() ? m.name : "Better Life, " + m.name);
    wait(700);
}
void addMods() {
    once("mods: yours stand aside", modsBegin);
    for (const ModUnderTest& m : modsToTest()) addModTest(m);
    once("mods: yours are back", modsEnd);
}
}  // namespace vhrt
