// Uses a set of the mod library: its mods go on and off as the set says, a mod it does not name is left as it is. The question before
// it (vhmods::changesOf) and this ask the same rule, vhmods::setSwitches. Pulled in by mod_library.inc; tests/luarowstest.cpp runs it
// with the real host. Script thread only.
std::map<std::string, bool> g_pendingSet;
std::string g_pendingName;
void applyPendingSet() {
    if (g_pendingSet.empty()) return notify("Choose a set on MODS > Library > Sets first");
    const std::map<std::string, bool> set = std::exchange(g_pendingSet, {});
    int changed = 0;
    for (const auto& [folder, on] : set) {
        const size_t i = modNumber(folder);
        if (i >= g_lua.mods().size() || !vhmods::setSwitches(on, g_lua.mods()[i]->on, g_lua.mods()[i]->switchedOff)) continue;
        g_lua.setOn(i, on);
        ++changed;
    }
    liftLuaDim();
    writeLuaChoices();
    rebuildLuaModsPage();
    rebuildLuaPage();
    g_ixDirty = true;
    notify("Set \"" + g_pendingName + "\": " + std::to_string(changed) + (changed == 1 ? " mod switched" : " mods switched"));
}
