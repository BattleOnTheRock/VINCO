// The switch of a Lua mod, for its row in MODS, for its card in the library and for another mod that uses that row (vh.row): what the
// player hears of it, and the guide of a mod that is switched on for the first time. With it the two ways to load one mod again: the
// row of the script manager and live reload. Pulled in by platform_pages.inc behind the guides; tests/luarowstest.cpp runs it with
// the real host and the real guide card. Script thread only.
//
// Whether a mod runs, and which pages and keys it has, is not always known at once. While a mod runs, the host only notes a switch and
// carries it out when that mod is through (SPEC 2.9). And a mod does not start as long as another program holds one of its files, a
// virus scanner for example: the host tries again once a second, and tells the player only when that takes over five seconds (SPEC 2.4).
// Until it is known the message and the guide wait for tellLuaSwitches.
struct LuaSwitched {
    enum How { SWITCH, RELOAD, LIVE } how = SWITCH;
    std::string folder;
    bool told = false;
};
std::vector<LuaSwitched> g_luaSwitched;  // in the order they were asked for

void tellLuaSwitch(const lh::Mod& m, LuaSwitched::How how) {
    if (m.on && m.toldRuns) return;  // the host had to say that it waits, and has said now that it runs
    if (how != LuaSwitched::SWITCH && m.switchedOff) return;  // switched off before it could be loaded again
    const std::string why = m.on ? std::string() : shorten(m.error, 80);
    if (!m.on && !m.switchedOff && m.waits) return notify("Lua mod " + m.name + " " + shorten(m.error, 160));  // "waits for ...", "needs ...": it comes by itself
    if (how == LuaSwitched::LIVE) notify("Live reload: " + m.name + (m.on ? " reloaded" : " failed - " + why));
    else if (how == LuaSwitched::RELOAD) notify("Lua mod " + m.name + (m.on ? ": reloaded" : ": failed - " + why));
    else notify("Lua mod " + m.name + (m.switchedOff ? ": off" : m.on ? ": on" : ": could not start - " + why));
}
void afterLuaSwitch(size_t i, LuaSwitched::How how) {
    const lh::Mod& m = *g_lua.mods()[i];
    const auto open = [&m](const LuaSwitched& s) { return !s.told && s.folder == m.folder; };
    // Loaded again before its switch was told: one message for both, and the guide of the first time still comes.
    if (std::any_of(g_luaSwitched.begin(), g_luaSwitched.end(), open)) return;
    if (g_lua.switchWaits(i)) return g_luaSwitched.push_back({how, m.folder, false});
    tellLuaSwitch(m, how);
    if (m.on && how == LuaSwitched::SWITCH) vhguide::firstTime(m);
}

void switchLuaMod(size_t i, bool want) {
    if (i >= g_lua.mods().size()) return;
    const std::string folder = g_lua.mods()[i]->folder;
    g_lua.setOn(i, want);
    if (!want) liftLuaDim();  // a mod switched off never leaves the screen dark
    writeLuaChoices();
    g_luaSwitched.erase(std::remove_if(g_luaSwitched.begin(), g_luaSwitched.end(), [&folder](const LuaSwitched& s) { return s.folder == folder; }), g_luaSwitched.end());  // the last one counts
    afterLuaSwitch(i, LuaSwitched::SWITCH);
    if (g_luaMod == i) g_luaPage = 0;
    rebuildLuaModsPage();
    rebuildLuaPage();
}
void reloadLuaMod(size_t i) {
    if (i >= g_lua.mods().size()) return;
    g_lua.setOn(i, true);
    liftLuaDim();
    afterLuaSwitch(i, LuaSwitched::RELOAD);
    rebuildLuaModsPage();
    rebuildLuaPage();
}
// Live reload: the running mods whose files are newer than at their start. Asked once a second at most, when no mod runs.
void reloadSavedLuaMods() {
    for (const size_t i : g_lua.changed()) {
        g_lua.setOn(i, true);
        afterLuaSwitch(i, LuaSwitched::LIVE);
    }
}

// Once a tick, when no mod runs: what is known meanwhile. One guide after the other: a mod may switch several others on at once, and a
// guide plays by itself only this one time.
void tellLuaSwitches() {
    for (size_t at = 0; at < g_luaSwitched.size();) {
        LuaSwitched& one = g_luaSwitched[at];
        if (const size_t i = modNumber(one.folder); i != SIZE_MAX) {  // SIZE_MAX: its folder is gone since
            const lh::Mod& m = *g_lua.mods()[i];
            const bool waits = g_lua.switchWaits(i), guide = m.on && one.how == LuaSwitched::SWITCH;
            if (!waits && !std::exchange(one.told, true)) tellLuaSwitch(m, one.how);
            if (waits || (guide && vhguide::guideOn())) {
                ++at;
                continue;
            }
            if (guide) vhguide::firstTime(m);
        }
        g_luaSwitched.erase(g_luaSwitched.begin() + static_cast<std::ptrdiff_t>(at));
    }
}
