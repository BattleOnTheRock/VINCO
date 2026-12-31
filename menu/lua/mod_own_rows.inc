// Pages of the mod library itself, in the shape of a mod's page: the library draws and uses them like any other rows (drawLines, useItem).
// What stands on them belongs to the menu: "What it may do" of a mod (menu/mod_grants.h). Pulled in by mod_library.inc. Script thread only.
constexpr size_t kOwnRows = SIZE_MAX - 1;  // Target::mod of such a row
struct OwnRows {
    lh::Mod shell;                                   // only its pages are used
    std::vector<std::function<void()>> use;          // one a row; the row has its new value already
    std::string made;                                // what it was made for
    void begin() { shell.pages.assign(1, {}), use.clear(); }
    lh::Item& add(lh::Item::Kind kind, const std::string& label, const std::string& help = {}, std::function<void()> then = {}) {
        lh::Item it;
        it.kind = kind, it.label = label, it.help = help;
        shell.pages[0].rows.push_back(std::move(it)), use.push_back(std::move(then));
        return shell.pages[0].rows.back();
    }
    lh::Item& flag(const std::string& label, bool on, const std::string& help, std::function<void(bool)> then) {
        const auto value = std::make_shared<bool>(on);
        lh::Item& it = add(lh::Item::TOGGLE, label, help, [value, then = std::move(then)] { then(*value); });
        it.on = value;
        return it;
    }
} g_own;
void useOwnRow(size_t row) {
    if (row >= g_own.use.size() || !g_own.use[row]) return;
    const std::function<void()> use = g_own.use[row];  // it may make the page anew
    use();
}

// What a mod may do, in the words of the manifest's groups (lh::permissions()): why the mod wants it, whether it has used it.
vhmods::Groups deniedNow(const lh::Mod& m) {
    vhmods::Groups denied;
    for (const std::string& g : m.wants) if (!(m.allowed & lh::permissionBit(g.c_str()))) denied.push_back(g);
    return denied;
}
std::string g_draftFor;       // a mod that waits for its answer: what is switched on for it so far
vhmods::Groups g_draft;
void decideFor(const std::string& folder, vhmods::Groups denied) {
    const size_t i = modNumber(folder);
    if (i == SIZE_MAX) return;
    const bool ran = g_lua.mods()[i]->on;
    g_lua.decide(i, denied);
    const lh::Mod& m = *g_lua.mods()[i];
    if (!ran && m.on) vhguide::firstTime(m);
    if (ran != m.on) rebuildLuaModsPage(), rebuildLuaPage();
    g_ixDirty = true, g_own.made.clear();
}
std::string groupTitle(const lh::Permission& p) {
    static const std::pair<const char*, const char*> kTitles[] = {
        {"natives", "All functions of the game"}, {"spawn", "Bring people, cars and things"}, {"cash", "Your money and your bag"}, {"files", "Files in its own folder"}, {"menu", "Rows of this menu"},
        {"look", "Look at the game"}, {"police", "Police and wanted level"}, {"world", "Time of day and weather"}, {"bag", "Things in your bag"}};
    for (const auto& [name, title] : kTitles) if (!strcmp(p.name, name)) return title;
    return p.name;
}
void makeMayPage(const lh::Mod& m) {
    const bool waits = m.waits == lh::Mod::FOR_ANSWER;
    if (waits && g_draftFor != m.folder) g_draftFor = m.folder, g_draft.clear();
    if (!waits && g_draftFor == m.folder) g_draftFor.clear();
    std::string made = m.folder + "|" + (waits ? vhmods::joined(g_draft) : std::string()) + std::to_string(m.allowed) + "|" + std::to_string(m.used) + "|" + vhmods::joined(m.wants) + "|" + vhmods::joined(m.open) + "|" + std::to_string(m.waits) + (m.fresh ? "f" : "") + (m.on ? "1" : "0") + std::to_string(m.usedNatives.size());
    if (g_own.made == made) return;
    g_own.begin(), g_own.made = std::move(made);
    const std::string folder = m.folder;
    if (!m.outside) {
        g_own.add(lh::Item::INFO, "This mod comes with VINC\xC3\x98. It is not asked about, and it may do what its parts need.");
        return;
    }
    // One of ours by its name, and not by what is in it (menu/mod_grants.h): the player hears why they are asked about a mod of VINCO.
    if (vhmods::changedOwnMod(m.dir, m.folder, m.author))
        g_own.add(lh::Item::INFO, "This is not the version of this mod that came with VINC\xC3\x98: a file of it was changed, added or is missing. So you are asked about it like a mod from somebody else, "
                                  "and it stays off in a safe start. Installing VINC\xC3\x98 again brings its own version back.");
    if (waits) g_own.add(lh::Item::INFO, "It has not started yet: it waits for your answer. Switch on what you agree with, then start it.");
    else if (!m.open.empty()) g_own.add(lh::Item::INFO, "It wants more than before. What is new stays switched off until you allow it.");
    else if (m.wants.empty()) return void(g_own.add(lh::Item::INFO, "It wants nothing but its page, timers, messages and its own settings."));
    else g_own.add(lh::Item::INFO, "What you switch off is refused at once. The mod goes on without it, as far as it can.");
    if (waits) {
        g_own.add(lh::Item::ACTION, "Allow all of it and start", "Allows every point below. You can take each of them back at any time.", [folder] { decideFor(folder, {}); });
        g_own.add(lh::Item::ACTION, "Start it with what is on below", "What stays off is refused. The mod may do little or nothing then.", [folder] {
            const size_t i = modNumber(folder);
            if (i == SIZE_MAX) return;
            vhmods::Groups denied;
            for (const std::string& g : g_lua.mods()[i]->wants) if (!vhmods::holds(g_draft, g)) denied.push_back(g);
            decideFor(folder, denied);
        });
    } else if (m.fresh) {
        g_own.add(lh::Item::ACTION, m.open.empty() ? "I have seen this" : "Allow what is new", "The mark on the mod goes.", [folder] {
            const size_t i = modNumber(folder);
            if (i == SIZE_MAX) return;
            vhmods::Groups denied = deniedNow(*g_lua.mods()[i]);
            for (const std::string& g : g_lua.mods()[i]->open) denied.erase(std::remove(denied.begin(), denied.end(), g), denied.end());
            decideFor(folder, denied);
        });
    }
    g_own.add(lh::Item::SECTION, "What it wants");
    for (const lh::Permission& p : lh::permissions()) {
        if (!vhmods::holds(m.wants, p.name)) continue;
        const uint32_t bit = lh::permissionBit(p.name);
        const auto why = m.reasons.find(p.name);
        std::string help = "It " + std::string(p.what) + "." + (why == m.reasons.end() ? " The mod does not say why it wants this." : " The mod says: " + why->second);
        if (!strchr(".!?", help.back())) help += ".";
        if (vhmods::holds(m.open, p.name)) help += " NEW.";
        help += m.used & bit ? " Used in this session." : " Not used in this session so far.";
        const bool allowed = waits ? vhmods::holds(g_draft, p.name) : (m.allowed & bit) != 0;
        g_own.flag(groupTitle(p), allowed, help, [folder, name = std::string(p.name)](bool on) {
            const size_t i = modNumber(folder);
            if (i == SIZE_MAX) return;
            if (g_draftFor == folder) {
                g_draft.erase(std::remove(g_draft.begin(), g_draft.end(), name), g_draft.end());
                if (on) g_draft.push_back(name);
                return;
            }
            vhmods::Groups denied = deniedNow(*g_lua.mods()[i]);
            denied.erase(std::remove(denied.begin(), denied.end(), name), denied.end());
            if (!on) denied.push_back(name);
            decideFor(folder, denied);
        });
    }
    if (!m.usedNatives.empty()) {
        g_own.add(lh::Item::SECTION, "Functions of the game it used");
        std::string list;
        int n = 0;
        for (const std::string& native : m.usedNatives) if (++n <= 40) list += (list.empty() ? "" : ", ") + native;
        g_own.add(lh::Item::INFO, list + (n > 40 ? " ... (" + std::to_string(n) + ")" : ""));
    }
}
