// Release test, part "crashsearch" (2026-12-26): the whole search for the mod that crashes the game, with a pretended culprit and nothing that
// crashes. One part of Better Life is chosen; every step is answered as if the game had crashed whenever it runs. Looked at in each step: does
// everything run that should, is everything off that should be, and are the player's switches untouched. At the end all must be as before.
// The mods are loaded anew about ten times. Included by release_test.inc after release_head.inc.
namespace vhrt {
struct SearchTest {
    bool on = false;
    std::string guilty;                          // the name of the pretended culprit
    std::map<std::string, bool> choices, parts;  // before
    int steps = 0, about = 0, bad = 0;
    ULONGLONG slowest = 0, began = 0, from = 0;
    bool found = false;
} g_searchTest;
std::map<std::string, bool> partsNow() {
    std::map<std::string, bool> out;
    for (const vhfind::PartRow& p : vhfind::lifeParts()) out[p.id] = p.on;
    return out;
}
void crashSearchEnd() {  // however the run ends
    if (!std::exchange(g_searchTest.on, false)) return;
    if (vhfind::on() && vhfind::g_s.trial) vhfind::finish({});
}
void searchFault(const std::string& what) { ++g_searchTest.bad, result(FAIL, "Crash search, step " + std::to_string(g_searchTest.steps + 1), what); }
void searchLook(const vhcrash::Plan& p) {  // the mods of this step stand
    const auto parts = partsNow();
    const std::set<std::string>& held = g_lua.heldBack();
    if (g_lua.choices() != g_searchTest.choices) searchFault("the player's own choice of mods was changed");
    for (size_t i = 0; i < p.on.size(); ++i)
        for (const std::string& key : vhfind::g_s.units[i].keys) {
            if (!p.on[i] != (held.count(key) != 0)) searchFault(key + ": the host was not told");
            if (const size_t cut = key.find('/'); cut != std::string::npos) {
                const auto it = parts.find(key.substr(cut + 1));
                if (p.on[static_cast<size_t>(vhfind::g_s.units[i].host)] && (it == parts.end() || it->second != (p.on[i] != 0))) searchFault(key + (p.on[i] ? ": should run and does not" : ": should be off and runs"));
            } else if (const size_t at = modNumber(key); at == SIZE_MAX || g_lua.mods()[at]->on != (p.on[i] != 0)) searchFault(key + (p.on[i] ? ": should run and does not" : ": should be off and runs"));
        }
}
void addCrashSearch() {
    if (rehearsal()) return once("crash search", [] { result(SKIP, "Crash search", "only in the game"); });
    once("crash search: begin", [] {
        g_searchTest = {};
        if (vhfind::on()) return result(SKIP, "Crash search", "the player has one of their own on");
        g_searchTest.choices = g_lua.choices(), g_searchTest.parts = partsNow();
        vhfind::start(true);
        if (!vhfind::on()) return result(SKIP, "Crash search", "it did not begin: no mod of ours is on, or the mods are not loaded");
        g_searchTest.on = true, g_searchTest.began = g_searchTest.from = GetTickCount64();
        const auto& units = vhfind::g_s.units;
        vhfind::g_s.named.clear();  // the player's last crash report has no say in this one
        size_t last = units.size() - 1;
        for (size_t i = 0; i < units.size(); ++i) if (units[i].host >= 0 && i * 3 <= units.size() * 2) last = i;
        g_searchTest.guilty = units[last].name;
        line(fmt("crash search: %zu suspects, the pretended one is ", units.size()) + g_searchTest.guilty);
        vhfind::apply();
        setMenuOpen(true), selectMenuPage(CRASH_FIND_P);
    });
    wait(1500, "crash search: the mods load");
    shot("crash-search-first-step", [] { return g_searchTest.on; });
    add("crash search: step by step", 230000, [](ULONGLONG t) {
        SearchTest& s = g_searchTest;
        if (!s.on || t > 225000) return true;
        if (!vhfind::on()) return searchFault("it ended by itself"), true;
        if (g_luaReload || vhfind::g_s.run == vhcrash::Search::NONE || GetTickCount64() - s.from < 1200) return false;
        s.slowest = std::max(s.slowest, GetTickCount64() - s.from);
        const vhcrash::Plan p = vhfind::g_s.plan();
        if (p.what != vhcrash::Plan::TRY) {
            s.found = p.what == vhcrash::Plan::CULPRIT && vhfind::g_s.units[p.guilty[0]].name == s.guilty;
            return true;
        }
        if (!s.about) s.about = p.about;
        searchLook(p);
        bool crashed = false;
        for (size_t i = 0; i < p.on.size(); ++i) crashed = crashed || (p.on[i] && vhfind::g_s.units[i].name == s.guilty);
        ++s.steps, s.from = GetTickCount64();
        vhfind::answer(crashed);
        return s.steps > 20;
    });
    shot("crash-search-found", [] { return g_searchTest.on; });
    add("crash search: all mods come back", 45000, [](ULONGLONG t) {
        SearchTest& s = g_searchTest;
        if (!s.on) return true;
        if (t == 0) return vhfind::finish({}), false;
        if (vhfind::on() || g_luaReload) {
            if (t < 44000) return false;
            searchFault("it does not end");
        }
        s.on = false;
        const bool choices = g_lua.choices() == s.choices, parts = partsNow() == s.parts;
        std::error_code ec;
        const bool file = std::filesystem::exists(vhfind::file(), ec);
        result(s.found ? PASS : FAIL, "Crash search: the pretended culprit", s.found ? fmt("found after %d steps, %d were said at first", s.steps, s.about) : fmt("not found after %d steps", s.steps));
        result(choices && parts && !file ? PASS : FAIL, "Crash search: all as before", fmt("mods as before %d, parts of Better Life as before %d, its file still there %d", choices, parts, file));
        line(fmt("measure: M%d %s ", g_round.now ? g_round.now : 428, s.found && choices && parts && !file && !s.bad ? "yes" : "no") +
             fmt("found %d, %d steps (%d said), %d faults, mods as before %d, parts as before %d; the slowest loading %.1f s", s.found, s.steps, s.about, s.bad, choices, parts, static_cast<double>(s.slowest) / 1000.0));
        g_menuHow = "answered";
        setMenuOpen(false);
        return true;
    });
}
}  // namespace vhrt
