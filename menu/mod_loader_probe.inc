// Release test: the mod loader, what mods from outside may do, and the profiles, on the mods that are really there. Lines begin with
// "release test: mod loader:", "release test: mod profile:" and "release test: mod order:". The player's choices are the same afterwards. Included by release_new.inc.
// stage: 0 nothing of the player is changed, 1 all mods are off (and written so), 2 they are back but the step the player could undo is not yet.
struct ProfileWalk { std::map<std::string, bool> on; vhmods::Profile before, undo; ULONGLONG since = 0; int stage = 0; } g_profileWalk;
std::map<std::string, bool> modsOn() {
    std::map<std::string, bool> out;
    for (const auto& m : g_lua.mods()) out[m->folder] = m->on;
    return out;
}
struct OrderWalk { vhmods::Order before; int count = 0; bool turned = false; } g_orderWalk;  // the file of the player is never written
std::vector<std::string> foldersNow(bool running = false) {
    std::vector<std::string> out;
    for (const auto& m : g_lua.mods())
        if (!running || m->on) out.push_back(m->folder);
    return out;
}
std::vector<std::string> foldersFor(const vhmods::Order& order) {  // as the rules want them, without the other kinds
    const auto mods = vhmodlib::orderables();
    std::vector<std::string> out;
    for (const size_t i : vhmods::arrange(mods, order).all)
        if (!mods[i].last) out.push_back(mods[i].key);
    return out;
}
void loadWithOrder(const vhmods::Order& order) {
    liftLuaDim();
    g_lua.setOrder(order), g_lua.loadAll(scriptsFolder().wstring()), afterModsStart(false);
    rebuildLuaModsPage(), rebuildLuaPage();
}
// However the run ends (newestEnd() calls it): the mods the player had run again, in their order, and "Undo the last mod profile" undoes
// what it did before. Until 2026-12-26 only later steps did that: a stop in the seconds without mods left every mod switched off, and
// written so, with the profile "Release test" as the thing to undo.
void profileUndoBack() {
    vhmodlib::g_profileBefore = g_profileWalk.undo;
    filecore::writeSoon(menuFile(L"VINCO_ModProfileBefore.json"), g_profileWalk.undo.mods.empty() ? std::string("{}") : vhmods::writeProfile(g_profileWalk.undo));
    g_profileWalk.stage = 0;
}
void modLoaderEnd() {
    if (g_profileWalk.stage == 1) vhmodlib::undoProfile();
    if (g_profileWalk.stage) profileUndoBack(), line("mod profile: the run ended in the middle: your mods are switched as they were");
    if (std::exchange(g_orderWalk.turned, false)) loadWithOrder(g_orderWalk.before), line("mod order: the run ended in the middle: your order is back");
}
void addModOrder() {
    once("mod order: loaded as the page says", [] {
        const auto mods = vhmodlib::orderables();
        const auto now = vhmods::arrange(mods, g_lua.order());
        for (const size_t i : now.shown) {
            std::string why;
            for (const std::string& one : vhmods::placeInWords(mods, now, i)) why += " " + one;
            line(fmt("mod order: %zu %s", now.places[i].number, mods[i].key.c_str()) + why);
        }
        result(foldersNow() == foldersFor(g_lua.order()) ? PASS : FAIL, "Mod order: loaded as the page says", fmt("%zu mods, %zu names in the order of the player", g_lua.mods().size(), g_lua.order().size()));
        g_orderWalk.before = g_lua.order(), g_orderWalk.count = static_cast<int>(foldersNow(true).size());
    });
    once("mod order: the other way round", [] {
        vhmods::Order back = foldersNow();
        std::reverse(back.begin(), back.end());
        g_orderWalk.turned = true;
        loadWithOrder(back);
        const auto is = foldersNow();
        result(is == foldersFor(back) ? PASS : FAIL, "Mod order: loaded the other way round, what a manifest demands first", is.empty() ? "no mods" : "first " + is.front() + ", last " + is.back());
    });
    add("mod order: they run like this", 6000, [](ULONGLONG t) { return t > 4500; });
    once("mod order: back again", [] {
        const int on = static_cast<int>(foldersNow(true).size());
        for (const auto& m : g_lua.mods())
            if (!m->on && !m->switchedOff) line("mod order: does not run the other way round: " + m->folder + ": " + m->error);
        result(on == g_orderWalk.count ? PASS : FAIL, "Mod order: the same number of mods runs the other way round", fmt("%d, before %d", on, g_orderWalk.count));
        loadWithOrder(g_orderWalk.before), g_orderWalk.turned = false;
        result(foldersNow() == foldersFor(g_orderWalk.before) ? PASS : FAIL, "Mod order: the player's order is back", fmt("%zu mods", g_lua.mods().size()));
    });
    add("mod order: they start again", 6000, [](ULONGLONG t) { return t > 4500; });
    look("Menu" VH_IN "Mod library", -1, -1, 1500, [] { setMenuOpen(true), selectMenuPage(MODS_LIBRARY_P), vhmodlib::g_screen = vhmodlib::S_ORDER; });  // the order
}
void addModLoader() {
    once("mod loader: who runs, who waits", [] {
        int outside = 0;
        std::string wrong;
        for (const auto& m : g_lua.mods()) {
            outside += m->outside;
            if (m->waits != lh::Mod::FOR_NOTHING) line("mod loader: " + m->folder + " " + m->error);
            if (m->outside) line("mod loader: from others: " + m->folder + ", wants " + vhmods::joined(m->wants) + ", refused: " + vhmods::joined(vhmodlib::deniedNow(*m)) + (m->fresh ? ", not looked at yet" : ""));
            if (!m->outside && m->waits == lh::Mod::FOR_ANSWER) wrong += " " + m->folder;
            if (!m->outside && !m->on && !m->switchedOff && !m->offByDefault && m->waits == lh::Mod::FOR_NOTHING) line("mod loader: does not run: " + m->folder + ": " + m->error);
        }
        result(wrong.empty() ? PASS : FAIL, "Mod loader: none of our own mods asks the player", wrong.empty() ? fmt("%zu mods, %d from others", g_lua.mods().size(), outside) : "these ask:" + wrong);
    });
    once("mod profile: written, read, compared", [] {
        const vhmods::Profile now = vhmodlib::profileOfNow(false);
        vhmods::Profile read;
        std::string why;
        const std::string text = vhmods::writeProfile(now);
        if (!vhmods::parseProfile(text, &read, &why)) return result(FAIL, "Mod profile: read again", why);
        int missing = 0;
        const auto changes = vhmods::changesOf(read, vhmodlib::profileOfNow(true), &missing);
        for (const auto& c : changes) line("mod profile: would change " + c.folder + fmt(" (kind %d, %d)", static_cast<int>(c.what), c.count));
        result(changes.empty() ? PASS : FAIL, "Mod profile: your mods as they are, read again, change nothing", fmt("%zu bytes, %zu mods, %zu changes, %d missing", text.size(), now.mods.size(), changes.size(), missing));
    });
    once("mod profile: everything off", [] {
        vhmodlib::canUndoProfile();  // what the player could undo is kept for them
        g_profileWalk.undo = vhmodlib::g_profileBefore, g_profileWalk.on = modsOn();
        vhmods::Profile off;
        off.name = "Release test";
        for (const auto& m : g_lua.mods()) off.mods[m->folder].on = false;
        vhmodlib::g_pendingProfile = off;
        g_profileWalk.stage = 1;
        vhmodlib::applyPendingProfile();
    });
    add("mod profile: a moment without mods", 4000, [](ULONGLONG t) { return t > 2500; });
    once("mod profile: one step back", [] {
        int on = 0;
        for (const auto& [folder, runs] : modsOn()) on += runs;
        result(on == 0 ? PASS : FAIL, "Mod profile: everything off", fmt("%d mods still run", on));
        vhmodlib::undoProfile(), g_profileWalk.stage = 2;
    });
    add("mod profile: they start again", 6000, [](ULONGLONG t) { return t > 4500; });
    once("mod profile: as before?", [] {
        std::string other;
        for (const auto& [folder, runs] : modsOn())
            if (const auto had = g_profileWalk.on.find(folder); had != g_profileWalk.on.end() && had->second != runs) other += " " + folder;
        result(other.empty() ? PASS : FAIL, "Mod profile: undone, the same mods run", other.empty() ? fmt("%zu mods", g_profileWalk.on.size()) : "not as before:" + other);
        profileUndoBack();
    });
    look("Menu" VH_IN "Mod library", -1, -1, 1500, [] { setMenuOpen(true), selectMenuPage(MODS_LIBRARY_P), vhmodlib::g_screen = vhmodlib::S_SETS; });  // the profiles
    addModOrder();
    once("mod library: back to the list", [] { vhmodlib::g_screen = vhmodlib::S_LIST; setMenuOpen(false); });
}
