// What the mod library puts in place at one click: a profile (menu/mod_profiles.h) - which mods and parts are on, with which settings -
// or a set, which only says which mods run. The question before it and this ask the same rules (vhmods::changesOf, vhmods::setSwitches).
// What was there before is kept, so that one click brings it back. Pulled in by mod_library.inc; tests/luarowstest.cpp runs it with the
// real host. Script thread only.
#include "mod_order_file.inc"
std::map<std::string, bool> g_pendingSet;
std::string g_pendingName;

lh::Item* partRowOf(lh::Mod& m, const std::string& name, size_t* at) {  // the switch of a part of a bundle: on the bundle's first page
    if (m.on && !m.pages.empty())
        for (size_t i = 0; i < m.pages[0].rows.size(); ++i)
            if (lh::Item& it = m.pages[0].rows[i]; it.kind == lh::Item::TOGGLE && it.on && it.label == name) return *at = i, &it;
    return nullptr;
}
// The mods as they are now. The names of the parts only serve to compare: their switches are among the rows or the settings already.
vhmods::Profile profileOfNow(bool toCompare) {
    vhmods::Profile now;
    now.hasOrder = true, now.order = orderNow();
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        const lh::Mod& m = *g_lua.mods()[i];
        vhmods::ProfileMod& p = now.mods[m.folder];
        p.on = !m.switchedOff;
        p.hasSettings = true, p.settings = vhmods::withoutKeys(g_lua.settings(i));
        for (const lh::RowValue& r : g_lua.rowValues(i)) p.rows.push_back({r.page, r.label, r.value});
        if (toCompare && m.on && !m.pages.empty())
            for (const lh::Item& it : m.pages[0].rows) if (it.kind == lh::Item::TOGGLE && it.on) p.parts[it.label] = *it.on;
    }
    return now;
}

struct ProfileRest { vhmods::ProfileMod want; ULONGLONG until = 0; };
std::map<std::string, ProfileRest> g_profileRest;  // folder -> what is set once the mod runs: it waits for a file, another mod or an answer
int fillMod(size_t i, const vhmods::ProfileMod& want) {  // the parts and rows of a mod that runs; how many of them it does not have
    const std::string folder = g_lua.mods()[i]->folder;
    int missing = 0;
    for (const auto& [name, on] : want.parts) {
        size_t row = 0;
        lh::Item* const it = partRowOf(*g_lua.mods()[i], name, &row);
        if (!it) { ++missing; continue; }
        if (*it->on == on) continue;
        *it->on = on;
        g_lua.select(g_lua.generation(), i, 0, row);
    }
    std::vector<lh::RowValue> rows;
    for (const vhmods::ProfileRow& r : want.rows) rows.push_back({r.page, r.label, r.value});
    return missing + (rows.empty() ? 0 : g_lua.setRows(i, rows));
}
struct ProfileDone { int switched = 0, settings = 0, missing = 0; bool ordered = false; };
ProfileDone putProfile(const vhmods::Profile& p) {
    ProfileDone done;
    g_profileRest.clear();
    bool order = false;
    for (const vhmods::ProfileChange& c : vhmods::changesOf(p, profileOfNow(true)))
        if (c.what == vhmods::ProfileChange::ORDER) order = true; else
        if (c.what == vhmods::ProfileChange::PARTS || c.what == vhmods::ProfileChange::SETTINGS) done.settings += c.count;
    const auto wanted = [&p](const lh::Mod& m, bool* on) {
        const auto it = p.mods.find(m.folder);
        return it != p.mods.end() ? (*on = it->second.on, true) : p.restOff && (*on = false, true);
    };
    // First what goes off, so that nothing stands in the way of what comes; then the others in the order in which mods load.
    for (const bool turn : {false, true})
        for (size_t i = 0; i < g_lua.mods().size(); ++i) {
            const lh::Mod& m = *g_lua.mods()[i];
            bool on = false;
            if (!wanted(m, &on) || on != turn) continue;
            const auto it = p.mods.find(m.folder);
            if (on && it != p.mods.end() && it->second.hasSettings && !m.on) g_lua.setSettings(i, vhmods::withKeysOf(it->second.settings, g_lua.settings(i)));  // it starts with them
            const bool onlyWaits = on && !m.switchedOff && m.waits != lh::Mod::FOR_NOTHING;  // for a mod, an answer or a safe start: a switch would not help it
            const bool switches = !onlyWaits && vhmods::setSwitches(on, m.on, m.switchedOff);
            if (switches) g_lua.setOn(i, on), ++done.switched;
            if (!on || it == p.mods.end()) continue;
            if (!g_lua.mods()[i]->on) {
                g_profileRest[it->first] = {it->second, GetTickCount64() + 600000};
                continue;
            }
            if (it->second.hasSettings && !switches) g_lua.setSettings(i, it->second.settings);
            done.missing += fillMod(i, it->second);
        }
    if (order && setPlayerOrder(p.order)) {  // the mods are loaded once more, in its order, and then get their parts and rows again
        for (const auto& [folder, want] : p.mods)
            if (want.on) g_profileRest[folder] = {want, GetTickCount64() + 600000};
        g_luaReload = done.ordered = true;
    }
    liftLuaDim();
    writeLuaChoices();
    rebuildLuaModsPage();
    rebuildLuaPage();
    g_ixDirty = true;
    return done;
}
// Once a tick: a mod of the last profile that could not start at once runs now.
void tickProfileRest() {
    if (g_luaReload) return;  // they are loaded again first
    for (auto it = g_profileRest.begin(); it != g_profileRest.end();) {
        const size_t i = modNumber(it->first);
        const bool gone = i >= g_lua.mods().size() || g_lua.mods()[i]->switchedOff || GetTickCount64() > it->second.until;
        if (!gone && !g_lua.mods()[i]->on) { ++it; continue; }
        const vhmods::ProfileMod want = it->second.want;
        it = g_profileRest.erase(it);
        if (!gone) fillMod(i, want);
    }
}

// One step back: what was there before the last profile or set. Kept in a file as well, for the next start of the game.
vhmods::Profile g_profileBefore;
bool g_profileBeforeRead = false;
bool canUndoProfile() {
    if (!std::exchange(g_profileBeforeRead, true)) {
        std::string text, why;
        if (filecore::readWhole(menuFile(L"VINCO_ModProfileBefore.json"), text, vhmods::kProfileMost) != filecore::Read::done || !vhmods::parseProfile(text, &g_profileBefore, &why)) g_profileBefore = {};
    }
    return !g_profileBefore.mods.empty();
}
void keepForUndo(const std::string& name) {
    g_profileBefore = profileOfNow(false), g_profileBeforeRead = true;
    g_profileBefore.name = vhmods::profileName(name);
    filecore::writeSoon(menuFile(L"VINCO_ModProfileBefore.json"), vhmods::writeProfile(g_profileBefore));
}
std::string modsSwitched(int n) { return std::to_string(n) + (n == 1 ? " mod switched" : " mods switched"); }
std::string settingsChanged(int n) { return std::to_string(n) + (n == 1 ? " setting changed" : " settings changed"); }

void applyPendingSet() {
    if (g_pendingSet.empty()) return notify("Choose a set on MODS > Library > Profiles first");
    vhmods::Profile set;
    for (const auto& [folder, on] : std::exchange(g_pendingSet, {})) set.mods[folder].on = on;
    keepForUndo(g_pendingName);
    const int changed = putProfile(set).switched;
    notify("Set \"" + g_pendingName + "\": " + modsSwitched(changed));
}
vhmods::Profile g_pendingProfile;
void applyPendingProfile() {
    if (g_pendingProfile.name.empty()) return notify("Choose a profile on MODS > Library > Profiles first");
    const vhmods::Profile p = std::exchange(g_pendingProfile, {});
    keepForUndo(p.name);
    const ProfileDone done = putProfile(p);
    logLine(("VINCO: lua: Profile \"" + p.name + "\": " + std::to_string(done.switched) + " switched, " + std::to_string(done.settings) + " settings, " + std::to_string(done.missing) + " missing").c_str());
    notify("Profile \"" + p.name + "\": " + modsSwitched(done.switched) + ", " + settingsChanged(done.settings) +
           (!done.missing ? std::string() : ". " + std::to_string(done.missing) + (done.missing == 1 ? " setting is not in this version of the mods" : " settings are not in this version of the mods")) +
           (done.ordered ? ". The mods are loaded again in its order" : ""));
}
void undoProfile() {
    if (!canUndoProfile()) return notify("There is no profile to undo");
    const vhmods::Profile back = g_profileBefore;
    keepForUndo(back.name);  // pressed again it goes forward again
    putProfile(back);
    notify("Your mods are as they were before \"" + back.name + "\"");
}
