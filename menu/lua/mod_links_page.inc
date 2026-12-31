// MODS > Library: what belongs together. The words and rules are mod_links.h, the drawing mod_links_view.h; here is what is on, the question
// before a switch, and what an answer does. Nothing goes on or off without a press of the player's. Pulled in by mod_library.inc.
struct LinkBook {
    uint64_t stamp = ~0ull;
    vhlinks::Book book;
    std::map<std::string, std::string> names, ids;  // a part's id -> its name, and back
};
LinkBook g_links;
constexpr const char* kLife = "better-life";
void readLinks() {  // once for each state of the bundle's folder
    const size_t mi = modOfFolder(kLife);
    if (mi >= g_lua.mods().size()) { g_links = {}; return; }
    const lh::Mod& m = *g_lua.mods()[mi];
    if (g_links.stamp == m.stamp) return;
    g_links = {};
    g_links.stamp = m.stamp;
    const std::filesystem::path dir(m.dir);
    g_links.book.all = vhlinks::parse(readSmall(dir / L"links.txt", 128 * 1024));
    for (const vhmods::Part& p : vhmods::parseBundleLua(readSmall(dir / L"main.lua")).parts) g_links.names[p.id] = p.name, g_links.ids[p.name] = p.id;
}
std::string linkId(const vhmods::Entry& e) {
    if (!e.part) return e.folder;
    const auto it = g_links.ids.find(e.name);
    return e.folder == kLife && it != g_links.ids.end() ? it->second : std::string();
}
vhlinks::Is linkIs(const std::string& id) {
    const auto part = g_links.names.find(id);
    for (const vhmods::Entry& e : g_ix.entries) {
        if (part != g_links.names.end() ? !e.part || e.folder != kLife || e.name != part->second : e.part || e.folder != id) continue;
        return {e.name, e.on || (!e.part && e.waits) ? vhlinks::ON : vhlinks::OFF};
    }
    std::string name = part != g_links.names.end() ? part->second : id;
    if (part == g_links.names.end()) {  // it is not here, so its folder has to do for a name: "city-jobs" -> "City jobs"
        std::replace(name.begin(), name.end(), '-', ' ');
        if (!name.empty()) name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    }
    return {name, vhlinks::MISSING};
}

std::vector<std::pair<std::string, std::string>> linksLacking() {
    std::vector<std::pair<std::string, std::string>> out;
    std::set<std::string> seen;
    for (const vhlinks::Link& l : g_links.book.all)
        if (l.needs && seen.insert(l.who).second)
            if (const vhlinks::Is is = linkIs(l.who); is.state == vhlinks::ON)
                if (const auto lacks = g_links.book.lacks(l.who, linkIs); !lacks.empty()) out.push_back({is.name, vhlinks::names(lacks)});
    return out;
}

vhlinks::AskView g_linkAsk;
bool g_linkSure = false;  // the answer is being carried out: no second question
// Switches parts and mods, in this order. The parts of a bundle that is off wait until it runs (g_profileRest).
void switchLinked(const std::vector<std::pair<std::string, bool>>& what) {
    vhmods::ProfileMod life;
    life.on = true;
    bool wants = false;
    const bool before = std::exchange(g_linkSure, true);
    for (const auto& [id, on] : what) {
        if (const auto part = g_links.names.find(id); part != g_links.names.end()) { life.parts[part->second] = on, wants = wants || on; continue; }
        if (const size_t i = modOfFolder(id); i < g_lua.mods().size()) switchMod(i, on);
    }
    if (const size_t mi = modOfFolder(kLife); !life.parts.empty() && mi < g_lua.mods().size()) {
        if (!g_lua.mods()[mi]->on && wants) switchMod(mi, true);
        if (g_lua.mods()[mi]->on) fillMod(mi, life);
        else if (wants) g_profileRest[kLife] = {life, GetTickCount64() + 600000};
    }
    g_linkSure = before, g_ixDirty = true;
}
// True: a question is on the screen now, and nothing was switched. Also says no for what stands alone.
bool asksFirst(const std::string id, bool on) {  // its own copy: ensureIndex() can read the links anew, and the id may be from there
    if (g_linkSure || id.empty()) return false;
    ensureIndex();
    vhlinks::Question q = vhlinks::before(g_links.book, id, on, linkIs);
    if (!q.asks(g_lib.onlyStops)) return false;
    q.open = true;
    g_linkAsk = {std::move(q), 0, g_lib.onlyStops};
    g_linkAsk.focus = on && g_linkAsk.q.canAll() ? 2 : 0;
    return true;
}
bool partAsksFirst(size_t mod, const std::string& name, bool on) {
    if (mod >= g_lua.mods().size() || g_lua.mods()[mod]->folder != kLife) return false;
    readLinks();
    const auto it = g_links.ids.find(name);
    return it != g_links.ids.end() && asksFirst(it->second, on);
}
void answerLinks(int focus) {
    const vhlinks::Question q = std::exchange(g_linkAsk, {}).q;
    if (q.open) switchLinked(q.after(focus == 2 ? vhlinks::WITH_THEM : focus == 1 ? vhlinks::ONLY_THIS : vhlinks::KEEP));
}

// The card of a mod or part. What it shows is kept for the clicks of this frame.
vhlinks::Card g_linkCard;
std::string g_linkCardOf;
vhlinks::Card linkCard(const std::string& id) {
    g_linkCardOf = id;
    return g_linkCard = id.empty() ? vhlinks::Card{} : vhlinks::cardOf(g_links.book, id, linkIs);
}
void linkHit(const vhlinks::Rect& r, int what, int index) { hit(r, C_LINKS, what * 256 + (index & 255)); }
float drawLinkCard(const std::string& id, float x, float y, float w, float bottom) {
    const vhlinks::Card c = linkCard(id);
    return c.any() ? vhlinks::drawCard(c, x, y, w, bottom, linkHit) + 8 : y;
}
float drawLinkShort(const std::string& id, float x, float y, float w, float bottom) { return vhlinks::drawShort(linkCard(id), x, y, w, bottom, linkHit); }
void drawLinkAsk() {
    if (g_linkAsk.q.open) vhlinks::drawAsk(g_linkAsk, linkHit);
}
void linkClick(int arg) {
    const int what = arg / 256, index = arg % 256;
    if (g_linkAsk.q.open) {
        if (what == vhlinks::H_KEEP || what == vhlinks::H_ONLY || what == vhlinks::H_WITH) answerLinks(what - vhlinks::H_KEEP);
        else if (what == vhlinks::H_QUIET && mayChangeLibrary()) g_linkAsk.quiet = g_lib.onlyStops = !g_lib.onlyStops, saveLibrary();
        return;
    }
    if (what == vhlinks::H_SWITCH) {
        const auto rows = g_linkCard.rows();
        if (static_cast<size_t>(index) >= rows.size() || rows[static_cast<size_t>(index)].state == vhlinks::MISSING) return;
        const vhlinks::Row r = rows[static_cast<size_t>(index)];
        if (!asksFirst(r.id, r.state != vhlinks::ON)) switchLinked({{r.id, r.state != vhlinks::ON}});
    } else if (what == vhlinks::H_ALL) {  // the button names how many: what it lacks, or else all it would do more with
        std::vector<std::pair<std::string, bool>> all;
        const auto put = [&all](const std::vector<vhlinks::Row>& rows) {
            for (const vhlinks::Row& r : rows)
                if (r.state == vhlinks::OFF && std::none_of(all.begin(), all.end(), [&](const auto& a) { return a.first == r.id; })) all.push_back({r.id, true});
        };
        put(g_links.book.lacks(g_linkCardOf, linkIs));
        for (const vhlinks::Row& r : g_linkCard.better)
            if (r.state == vhlinks::OFF) put(g_links.book.lacks(r.id, linkIs)), put({r});
        switchLinked(all);
        if (!all.empty()) notify(all.size() == 1 ? std::string("1 switched on") : std::to_string(all.size()) + " switched on");
    }
}
// While the question stands it has the keys. True: they were used.
bool linkKeys(int dx, bool run) {
    if (!g_linkAsk.q.open) return false;
    if (dx) g_linkAsk.focus = std::clamp(g_linkAsk.focus + dx, 0, vhlinks::buttons(g_linkAsk.q) - 1);
    if (run) answerLinks(g_linkAsk.focus);
    return true;
}
bool linkBack() {  // Esc: nothing happens
    if (!g_linkAsk.q.open) return false;
    g_linkAsk = {};
    return true;
}
