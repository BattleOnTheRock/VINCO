// Release test, part "Lua mods" (2026-12-22): every built-in mod and every part of Better Life, one after the other and alone.
// Each starts with an empty store of its own, its switches, choices and sliders are turned each way and back, then its
// test.lua runs (menu/lua/testing.cpp, docs/mod-tests.md). Everything it does meanwhile goes into mod-values.tsv beside the report.
// Your own mods, their stores and your money are as before afterwards, also when the game ended in the middle.
namespace vhrt {
bool g_modsRest = false;   // the mods' clock stands: while the menu's own rows are tested (tickLua)
struct { bool set = false; std::vector<std::string> on; std::ofstream values; bool sky = false; } g_mt;
struct ModUnderTest { std::string folder, part, name; };

// Every look at these files is one at the disk itself, so what the mods have just saved has to be there.
std::filesystem::path storeOf(const std::string& folder) { return filecore::settle(), scriptsFolder() / std::filesystem::u8path(folder) / L"store.json"; }
std::filesystem::path storeKept(const std::string& folder) { return storeOf(folder).parent_path() / L"store.before-test.json"; }
std::string wholeFile(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return in ? std::string(std::istreambuf_iterator<char>(in), {}) : std::string();
}
void storeAside(const std::string& folder) {  // once; an own store of the player is never written over
    std::error_code ec;
    if (std::filesystem::exists(storeKept(folder), ec)) return;
    if (std::filesystem::exists(storeOf(folder), ec)) std::filesystem::copy_file(storeOf(folder), storeKept(folder), ec);
    else writeFileAtomic(storeKept(folder), "{}");
}
bool storeBack(const std::string& folder) {
    std::error_code ec;
    if (!std::filesystem::exists(storeKept(folder), ec)) return true;
    std::filesystem::copy_file(storeKept(folder), storeOf(folder), std::filesystem::copy_options::overwrite_existing, ec);
    if (!ec) std::filesystem::remove(storeKept(folder), ec);
    return !ec;
}
std::string iniName(const std::filesystem::path& manifest, const std::string& otherwise) {
    std::istringstream in(wholeFile(manifest));
    for (std::string l; std::getline(in, l);)
        if (l.rfind("name", 0) == 0 && l.find('=') != std::string::npos) {
            l = l.substr(l.find('=') + 1);
            while (!l.empty() && isspace(static_cast<unsigned char>(l.back()))) l.pop_back();
            while (!l.empty() && isspace(static_cast<unsigned char>(l.front()))) l.erase(0, 1);
            if (!l.empty()) return l;
        }
    return otherwise;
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
            for (const auto& e : std::filesystem::directory_iterator(dir / L"parts", ec))
                if (std::filesystem::exists(e.path() / L"main.lua", ec)) {
                    const std::string id = e.path().filename().u8string();
                    parts.push_back({kLife, id, iniName(e.path() / L"manifest.ini", id)});  // the game probe too: its test takes the measurements
                }
            std::sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.part < b.part; });
            out.push_back({kLife, "", "Better Life"});
            out.insert(out.end(), parts.begin(), parts.end());
        } else out.push_back({m->folder, "", iniName(dir / L"manifest.ini", m->folder)});
    }
    if (!g_onlyMods.empty())  // "mods:rides,conversations" in the file: these alone, to look at a fix again without the whole round
        out.erase(std::remove_if(out.begin(), out.end(), [](const ModUnderTest& m) { return !g_onlyMods.count(m.part.empty() ? m.folder : m.part); }), out.end());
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
    g_mt.values.open(g_folder / L"mod-values.tsv", std::ios::binary);
    g_mt.values << "mod\tms\tkind\twhat\n";
    line(fmt("mods: %zu of yours were on and stand aside now", g_mt.on.size()));
}
void modsEnd() {
    g_modsRest = false;
    if (!g_mt.set) return;
    g_mt.set = false;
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
void takeTap(const std::string& name, ULONGLONG from) {  // what the test said and saw since the last look
    lh::Tap& t = g_lua.tap;
    static const int kVerdictOf[] = {PASS, FAIL, LOOK, SKIP};
    for (const auto& s : t.said) result(kVerdictOf[std::clamp(s.verdict, 0, 3)], "Mod " + s.name, s.detail);
    t.said.clear();
    for (const auto& l : t.log) {
        std::string text = l.text;
        for (char& c : text) if (c == '\t' || c == '\n' || c == '\r') c = ' ';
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
void addMods() {
    once("mods: yours stand aside", modsBegin);
    for (const ModUnderTest& m : modsToTest()) {
        add("mod: " + m.name, 420000ull * static_cast<ULONGLONG>(std::max(1, rehearsal())), [m](ULONGLONG t) {
            static size_t at = SIZE_MAX;
            static ULONGLONG since = 0, shotAt = 0;
            static uint64_t from = 0;
            static int shotStep = 0;
            const std::string name = m.part.empty() ? m.name : "Better Life, " + m.name;
            auto over = [&](int verdict, const std::string& what) {
                if (!what.empty()) result(verdict, "Mod " + name + ": the test", what);
                takeTap(name, from);
                g_lua.tap.on = g_lua.tap.busy = false, g_lua.tap.shot.clear();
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
                PLAYER::SET_MAX_WANTED_LEVEL(5);
                g_wish.law.noStars = false;
                if (g_lua.mods()[at]->on) g_lua.setOn(at, false);
                // alone and as new; of Better Life only this part
                std::string store = "{}";
                if (m.folder == kLife) {
                    store = "{";
                    std::error_code ec;
                    for (const auto& e : std::filesystem::directory_iterator(storeOf(kLife).parent_path() / L"parts", ec)) {
                        const std::string id = e.path().filename().u8string();
                        store += (store.size() > 1 ? "," : "") + ("\"on." + id + "\":") + (id == m.part ? "true" : "false");
                    }
                    store += "}";
                }
                writeFileAtomic(storeOf(m.folder), store);
                if (!g_lua.setOn(at, true)) return over(FAIL, "it does not start: " + g_lua.mods()[at]->error);
                since = 0, shotStep = 0;
            }
            if (!g_phase) {
                if (t < 1500) return false;  // it settles first
                g_phase = 1;
                std::string why;
                const std::filesystem::path dir = storeOf(m.folder).parent_path() / (m.part.empty() ? std::filesystem::path() : std::filesystem::path(L"parts") / std::filesystem::u8path(m.part));
                const std::string text = wholeFile(dir / L"test.lua");
                g_lua.tap.rehearsal = rehearsal() != 0;
                keyRows(at, name);
                from = g_luaGame.ticks();
                if (!g_lua.testStart(at, m.part.empty() ? "@" + m.folder + "/main.lua" : "=" + m.part, name, text, m.part, &why)) return over(FAIL, why);
                since = t;
                return false;
            }
            takeTap(name, from);
            if (at >= g_lua.mods().size() || !g_lua.mods()[at]->on) return over(FAIL, "the mod went off in the middle of its test");
            if (!g_lua.tap.shot.empty()) {  // the test waits for a picture
                if (!shotStep) shotStep = 1, shotAt = t;
                if (snap(g_lua.tap.shot, t - shotAt, shotStep)) g_lua.tap.shot.clear(), shotStep = 0;
            }
            if (!g_lua.tap.busy) return over(FAIL, g_lua.tap.error);
            if (t - since > 400000ull * static_cast<ULONGLONG>(std::max(1, rehearsal()))) return over(FAIL, "it did not come to its end within 400 s");
            return false;
        });
        wait(700);
    }
    once("mods: yours are back", modsEnd);
}
}  // namespace vhrt
