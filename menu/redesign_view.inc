// =====================================================================================================================
// Menu redesign (2026-12-19, approved draft 2): the new tabs, merged rows, two columns of section cards, the context
// panel and Home "Now" (active now, pinned, recent). Included by menu.cpp just before draw().
//
// The tabs own no state. Every row points at the row it replaces on a storage page (old page + old label; the label
// without "  [Lab]"), so saved settings (page title + label), the mini bar rows, the Lua pages and every pageRow()
// lookup keep working unchanged. A row that points at nothing (a page not built yet, a renamed row) is not shown; the
// start-up check (rdCheckLayout) writes every such row and every storage row no tab shows into the log.
// =====================================================================================================================

namespace rdv {
constexpr float kCtxW = 356.f, kCtxX = vhui::kContentR - kCtxW;
constexpr float kViewX = vhui::kContentX, kViewR = kCtxX - 20.f, kGap = 20.f;
constexpr float kColW = (kViewR - kViewX - kGap) / 2.f;
constexpr float kTop = vhui::kPanelY, kBottom = vhui::kPanelBottom;
constexpr float kRowH = 38.f, kRowPitch = 42.f, kLineH = 34.f;
constexpr float kSecHead = 34.f, kCardPad = 10.f, kSecGap = 14.f, kLabLine = 28.f;
constexpr float kChipBar = 64.f;  // Home: the "active now" chips above the columns
}  // namespace rdv

// ---------------------------------------------------------------------------------------------------- tab registry
struct RdLive { int page = -1; std::string label, button; mutable int cache = -1; };
struct RdTab { int page = -1; std::string group, name, subtitle; std::vector<RdLive> lives; };
std::vector<RdTab> g_rdTabs;
std::vector<std::pair<int, std::string>> g_rdDrops;  // storage rows no tab shows on purpose (duplicates, old links)
struct { int page = -1; Item mix; bool inMix = false; } g_rdb;

const RdTab* rdTab(int page) {
    for (const RdTab& t : g_rdTabs)
        if (t.page == page) return &t;
    return nullptr;
}
const char* rdTabName(int page) {
    const RdTab* t = rdTab(page);
    if (t) return t->name.c_str();
    return page == CHANGELOG_P ? "Changelog" : "?";
}
const char* rdTabSubtitle(int page) {
    const RdTab* t = rdTab(page);
    if (t) return t->subtitle.c_str();
    return page == CHANGELOG_P ? "What changed in each version, and the goals." : "";
}

// The 17 pages whose rows the tabs show; they are never shown themselves (a link to one opens its tab).
int rdStorageTab(int page) {
    switch (page) {
        case PLAYER_P: return ME_VITALS_P;
        case WANTED_P: return ME_WANTED_P;
        case CASH_P: return INV_ITEMS_P;
        case WEAPONS_P: return INV_WEAPONS_P;
        case VEHICLE_P: return VEH_THIS_P;
        case DRIVING_P: return VEH_HANDLING_P;
        case TELEPORT_P: return GO_TO_P;
        case TIME_P:
        case WEATHER_P: return TIME_WEATHER_P;
        case WORLD_P: return CITY_P;
        case MISC_P: return ME_VIEW_P;
        case SETTINGS_P: return SET_SYSTEM_P;
        case LABS_P: return SET_LABS_P;
        case EXPLORER_P: return RES_EXPLORER_P;
        case STORY_P: return STORY_TAB_P;
        case PEOPLE_P: return NEARBY_P;
        case SQUAD_P: return GUARDS_P;
        default: return -1;
    }
}
bool rdIsStorage(int page) { return rdStorageTab(page) >= 0; }

// Sub-pages: opened from a row of their tab; the tab stays lit and Esc goes back to it.
int rdParentTab(int page) {
    switch (page) {
        case WEAPON_GIVE_P:
        case WEAPON_LIBRARY_P: return INV_WEAPONS_P;
        case WEAPON_CUSTOM_P:
        case WEAPON_WORKSHOP_P: return INV_WORKSHOP_P;
        case ITEMS_P: return INV_ITEMS_P;
        case SAVED_CARS_P: return VEH_GARAGE_P;
        case VEHICLE_WORKSHOP_P: return VEH_WORKSHOP_P;
        case POSITIONS_P:
        case LANDMARKS_P: return PLACES_P;
        case ANIMAL_LIBRARY_P: return NPC_LIBRARY_P;
        case PROP_LIBRARY_P:
        case PROP_EDITOR_P: return BUILD_P;
        case CLOTHING_LIBRARY_P: return ME_LOOK_P;
        case CANDIDATES_P:
        case LOGGER_P: return RES_DISCOVERY_P;
        case SIGNALS_P: return RES_SIGNALS_P;
        case LUA_P: return MODS_P;
        case KEYS_P: return SET_MENU_P;
        case ABOUT_P:
        case CREDITS_P:
        case THANKS_P:
        case DIAG_P:
        case TEST_P:
        case CHANGELOG_P: return SET_ABOUT_P;
        default: return -1;
    }
}
int rdNavTab(int page) {
    const int parent = rdParentTab(page);
    return parent >= 0 ? parent : page;
}

// The page on screen shows rows of a storage page (its own rows, refs or merged parts): code that refreshes those rows
// only while they are visible (People Nearby, the garage selection) asks this instead of "is that old page open".
bool rdShowsRowsOf(int page, int storage) {
    if (page == storage) return true;
    if (page < 0 || static_cast<size_t>(page) >= g_pages.size()) return false;
    for (const Item& it : g_pages[static_cast<size_t>(page)].items) {
        if (it.refPage == storage) return true;
        for (const RdPart& p : it.parts)
            if (p.page == storage) return true;
    }
    return false;
}

// Key of a page in ViceMenu_Pins.ini: "GROUP / Tab" for a tab, else the page title.
std::string rdPageKey(int page) {
    if (const RdTab* t = rdTab(page)) return t->group + " / " + t->name;
    return page >= 0 && static_cast<size_t>(page) < g_pages.size() ? g_pages[static_cast<size_t>(page)].title : "";
}
int rdPageOfKey(const std::string& key) {
    for (const RdTab& t : g_rdTabs)
        if (t.group + " / " + t.name == key) return t.page;
    for (size_t p = 0; p < g_pages.size(); ++p)
        if (!rdIsStorage(static_cast<int>(p)) && g_pages[p].title == key) return static_cast<int>(p);
    return -1;
}

// ---------------------------------------------------------------------------------------------------- builder
void rdTabBegin(int page, const char* group, const char* name, const char* subtitle) {
    RdTab t;
    t.page = page;
    t.group = group;
    t.name = name;
    t.subtitle = subtitle;
    g_rdTabs.push_back(std::move(t));
    g_pages[static_cast<size_t>(page)] = {name, {}};
    g_rdb.page = page;
}
void rdPush(Item i) { g_pages[static_cast<size_t>(g_rdb.page)].items.push_back(std::move(i)); }
void rdSecAdd(const char* name) { rdPush(section(name)); }
void rdRowAdd(int page, const char* old, const char* label, const char* verb) {
    Item i;
    i.label = label;
    i.refPage = page;
    i.refLabel = old;
    i.verb = verb;
    rdPush(std::move(i));
}
void rdOpenAdd(const char* label, int page) {
    Item i = link(label, page);
    i.verb = "OPEN";
    rdPush(std::move(i));
}
void rdMixBegin(const char* label) {
    g_rdb.mix = Item{};
    g_rdb.mix.label = label;
    g_rdb.inMix = true;
}
void rdPartAdd(int kind, int page, const char* old, const char* text) {
    RdPart p;
    p.kind = kind;
    p.page = page;
    p.label = old;
    p.text = text;
    g_rdb.mix.parts.push_back(std::move(p));
}
void rdMixEnd() {
    g_rdb.inMix = false;
    Item mix = std::move(g_rdb.mix);
    if (mix.parts.size() == 1 && mix.parts[0].kind == 0) {  // one button only: a plain row with that verb
        Item i;
        i.label = mix.label;
        i.refPage = mix.parts[0].page;
        i.refLabel = mix.parts[0].label;
        i.verb = mix.parts[0].text;
        return rdPush(std::move(i));
    }
    if (!mix.parts.empty()) rdPush(std::move(mix));
}
void rdLiveAdd(int page, const char* old, const char* button) {
    for (RdTab& t : g_rdTabs)
        if (t.page == g_rdb.page) t.lives.push_back({page, old, button});
}
void rdDropAdd(int page, const char* old) { g_rdDrops.push_back({page, old}); }

void buildRedesignPages() {
    g_rdTabs.clear();
    g_rdDrops.clear();
#define RD_TAB(p, g, n, s) rdTabBegin(p, g, n, s);
#define RD_SEC(n) rdSecAdd(n);
#define RD_ROW(p, o, l, v) rdRowAdd(p, o, l, v);
#define RD_MIX(l) rdMixBegin(l);
#define RD_PART(k, p, o, t) rdPartAdd(k, p, o, t);
#define RD_END rdMixEnd();
#define RD_OPEN(l, p) rdOpenAdd(l, p);
#define RD_LIVE(p, o, b) rdLiveAdd(p, o, b);
#define RD_DROP(p, o) rdDropAdd(p, o);
#include "redesign_layout.inc"
#undef RD_TAB
#undef RD_SEC
#undef RD_ROW
#undef RD_MIX
#undef RD_PART
#undef RD_END
#undef RD_OPEN
#undef RD_LIVE
#undef RD_DROP
    // MODS > Built-in: cards of the mods that come with VINCØ (rows filled from the Lua host, rdBuiltinRows).
    rdTabBegin(MODS_BUILTIN_P, "MODS", "Built-in", "The mods that come with VINC\xC3\x98: switch them on, open their page, play their guide.");
    rebuildBuiltinModsPage();  // a note until the Lua host has loaded the mods (tickLua rebuilds it then)
    // SETTINGS > About > Changelog and goals: the rows that sat at the end of the old Settings page.
    g_pages[CHANGELOG_P] = {"Changelog and goals", {}};
    appendChangelogRows(g_pages[CHANGELOG_P].items);
    g_pages[MAIN] = {"Now", {}};  // Home: rebuilt from the pins and the recent rows (rdRebuildHome)
}

// ---------------------------------------------------------------------------------------------------- resolving
Item* rdFind(int page, const std::string& label, int& cache) {
    if (page < 0 || static_cast<size_t>(page) >= g_pages.size()) return nullptr;
    auto& items = g_pages[static_cast<size_t>(page)].items;
    if (cache >= 0 && static_cast<size_t>(cache) < items.size()) {
        Item& it = items[static_cast<size_t>(cache)];
        if (!it.header && vhui::stripLab(it.label) == label) return &it;
    }
    for (size_t i = 0; i < items.size(); ++i)
        if (!items[i].header && vhui::stripLab(items[i].label) == label) {
            cache = static_cast<int>(i);
            return &items[i];
        }
    for (size_t i = 0; i < items.size(); ++i)  // a row whose label carries a live value ("Selected: ...")
        if (!items[i].header && !label.empty() && vhui::stripLab(items[i].label).rfind(label, 0) == 0) {
            cache = static_cast<int>(i);
            return &items[i];
        }
    return nullptr;
}
Item* rdRefTarget(const Item& it) { return it.refPage >= 0 ? rdFind(it.refPage, it.refLabel, it.refCache) : nullptr; }
Item* rdPartTarget(const RdPart& p) { return p.kind == 3 ? nullptr : rdFind(p.page, p.label, p.cache); }
// Page and index of an item that lives in g_pages.
bool rdLocate(const Item* item, int& page, int& index) {
    for (size_t p = 0; p < g_pages.size(); ++p) {
        const auto& items = g_pages[p].items;
        if (!items.empty() && item >= items.data() && item < items.data() + items.size()) {
            page = static_cast<int>(p);
            index = static_cast<int>(item - items.data());
            return true;
        }
    }
    return false;
}
// The row as shown: Home's rows point at a tab row; that row is drawn (merged, or pointing at a storage row).
const Item& rdRowOf(const Item& it) {
    const Item* cur = &it;
    for (int depth = 0; depth < 3 && cur->refPage >= 0; ++depth) {
        const Item* t = rdRefTarget(*cur);
        if (!t || (t->refPage < 0 && t->parts.empty())) break;
        cur = t;
    }
    return *cur;
}
// The storage row behind a single row (switch, value or action); nullptr for a merged row or a broken pointer.
const Item* rdLeaf(const Item& it) {
    const Item* cur = &it;
    for (int depth = 0; depth < 4 && cur->refPage >= 0; ++depth) {
        const Item* t = rdRefTarget(*cur);
        if (!t) return nullptr;
        cur = t;
    }
    return cur->parts.empty() ? cur : nullptr;
}
bool rdMissing(const Item& it) {
    if (it.header) return false;
    const Item& row = rdRowOf(it);
    if (!row.parts.empty()) {
        for (const RdPart& p : row.parts)
            if (p.kind == 3 || rdPartTarget(p)) return false;
        return true;
    }
    return it.refPage >= 0 && !rdLeaf(it);
}
bool rdLabOnly(const Item& it) {
    const Item& row = rdRowOf(it);
    if (!row.parts.empty()) {
        bool any = false;
        for (const RdPart& p : row.parts) {
            if (p.kind == 3) return false;
            const Item* t = rdPartTarget(p);
            if (!t) continue;
            if (!t->lab) return false;
            any = true;
        }
        return any;
    }
    const Item* leaf = rdLeaf(it);
    return leaf && leaf->lab;
}
// Rows of a tab: a Lab-only row is folded away while Labs is OFF ("+N Lab features" at the end of its section).
bool rdVisible(const Item& it) { return !it.header && !rdMissing(it) && (g_labsEnabled || !rdLabOnly(it)); }
bool rdAnyVisible(const Page& page) {
    for (const Item& it : page.items)
        if (rdVisible(it)) return true;
    return false;
}

// Pages drawn by the new layout: every page but Home's catalogues/tools (workspaces), the Menu Keys page (key capture
// list) and the Lua mod page (its own list semantics).
bool rdUsesView(int page) {
    return page != KEYS_P && page != LUA_P && !isWorkspacePage(page) && page >= 0 && static_cast<size_t>(page) < g_pages.size();
}

// ---------------------------------------------------------------------------------------------------- recent and pins
// ---------------------------------------------------------------------------------------------------- maturity, specs
// 0.8.3, uniform tooltips. The same levels as the wiki and docs/FEATURES.md, read from the row's text.
const char* rdMaturity(const Item& leaf) {
    const std::string& d = leaf.description;
    for (const char* gap : {"no effect", "did not work", "does not work", "not working", "changed nothing"})
        if (d.find(gap) != std::string::npos) return "Known gap";
    if (leaf.lab) return "Lab";
    if (d.find("onfirmed in game") != std::string::npos) return "Stable";
    if (d.find("n testing") != std::string::npos) return "Testing";
    return "Released";
}
struct RdSpec { const char *tab, *row, *id, *pre, *failure; };
const RdSpec kRdSpecs[] = {
#include "feature_specs.inc"
};
const RdSpec* rdSpecFor(const std::string& tab, const std::string& row) {
    for (const RdSpec& s : kRdSpecs)
        if (tab == s.tab && row == s.row) return &s;
    return nullptr;
}

std::deque<std::string> g_rdRecent;  // "page key \t row label", newest first, eight at most (0.8.3: kept across starts)
bool g_rdRecentLoaded = false;
void rdSaveRecent();
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text);  // upstream_features.inc
std::vector<std::string> g_rdPins;
bool g_rdPinsLoaded = false, g_rdHomeDirty = true;

std::string rdRowKey(int page, int index) {
    if (page < 0 || static_cast<size_t>(page) >= g_pages.size()) return {};
    const auto& items = g_pages[static_cast<size_t>(page)].items;
    if (index < 0 || static_cast<size_t>(index) >= items.size()) return {};
    return rdPageKey(page) + '\t' + vhui::stripLab(items[static_cast<size_t>(index)].label);
}
bool rdKeyRow(const std::string& key, int& page, int& index) {
    const size_t tab = key.find('\t');
    if (tab == std::string::npos) return false;
    page = rdPageOfKey(key.substr(0, tab));
    if (page < 0 || page == MAIN) return false;
    int cache = -1;
    Item* item = rdFind(page, key.substr(tab + 1), cache);
    if (!item) return false;
    index = cache;
    return true;
}
// A row was used: Home's "Recent" (tab rows and sub-page rows only; Home itself and the storage pages never).
void rdRecentPush(int page, int index) {
    if (page == MAIN || rdIsStorage(page) || page >= static_cast<int>(g_pages.size())) return;
    const std::string key = rdRowKey(page, index);
    if (key.empty()) return;
    for (auto it = g_rdRecent.begin(); it != g_rdRecent.end(); ++it)
        if (*it == key) { g_rdRecent.erase(it); break; }
    g_rdRecent.push_front(key);
    while (g_rdRecent.size() > 8) g_rdRecent.pop_back();
    g_rdHomeDirty = true;
    rdSaveRecent();
}
// History across game starts (0.8.3, ROADMAP.md P1 favourites and history): ViceMenu_Recent.ini beside the menu.
void rdSaveRecent() {
    std::string text = "# VINCO recently used rows (Home > Recent), newest first\n";
    for (const std::string& key : g_rdRecent) text += key + "\n";
    writeFileAtomic(menuFile(L"ViceMenu_Recent.ini"), text);
}
void rdLoadRecent() {
    if (g_rdRecentLoaded) return;
    g_rdRecentLoaded = true;
    std::ifstream in(menuFile(L"ViceMenu_Recent.ini"), std::ios::binary);
    std::string line;
    while (in && std::getline(in, line) && g_rdRecent.size() < 8) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#' || line.find('\t') == std::string::npos) continue;
        g_rdRecent.push_back(line);
    }
}
void rdNoteUse(int page, int index) {
    if (page < 0 || static_cast<size_t>(page) >= g_pages.size()) return;
    const auto& items = g_pages[static_cast<size_t>(page)].items;
    if (index < 0 || static_cast<size_t>(index) >= items.size() || items[static_cast<size_t>(index)].page >= 0) return;
    rdRecentPush(page, index);
}

// The tab row that shows a storage row (as a row or as one control of a merged row).
bool rdFindViewRow(int storagePage, const std::string& label, int& page, int& index) {
    for (const RdTab& t : g_rdTabs) {
        const auto& items = g_pages[static_cast<size_t>(t.page)].items;
        for (size_t i = 0; i < items.size(); ++i) {
            const Item& it = items[i];
            bool hit = it.refPage == storagePage && it.refLabel == label;
            for (const RdPart& p : it.parts) hit = hit || (p.page == storagePage && p.label == label);
            if (hit) {
                page = t.page;
                index = static_cast<int>(i);
                return true;
            }
        }
    }
    return false;
}

void rdSavePins() {
    const auto path = menuFile(L"ViceMenu_Pins.ini");
    if (path.empty()) return;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << "# VINCO pinned rows (Home > Now): page or tab, a tab, then the row label. NUM + or a right click pins.\n";
    for (const std::string& key : g_rdPins) out << key << '\n';
}
void rdLoadPins() {
    if (g_rdPinsLoaded) return;
    g_rdPinsLoaded = true;
    g_rdPins.clear();
    const auto path = menuFile(L"ViceMenu_Pins.ini");
    std::ifstream in(path, std::ios::binary);
    if (in) {
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#' || line.find('\t') == std::string::npos) continue;
            g_rdPins.push_back(line);
        }
        return;
    }
    // First start: the old quick toggles and the three most used actions.
    const std::pair<int, const char*> defaults[] = {
        {PLAYER_P, "God mode"}, {WANTED_P, "Never wanted"}, {VEHICLE_P, "Indestructible"}, {VEHICLE_P, "Auto repair"},
        {TIME_P, "Freeze clock"}, {PLAYER_P, "Heal and restore vitals"}, {VEHICLE_P, "Repair and clean"},
        {TELEPORT_P, "To map waypoint"}};
    for (const auto& [storage, label] : defaults) {
        int page = -1, index = -1;
        if (rdFindViewRow(storage, label, page, index)) {
            const std::string key = rdRowKey(page, index);
            if (std::find(g_rdPins.begin(), g_rdPins.end(), key) == g_rdPins.end()) g_rdPins.push_back(key);
        }
    }
}
bool rdPinned(int page, int index) {
    rdLoadPins();
    const Item* item = page >= 0 && static_cast<size_t>(page) < g_pages.size() && index >= 0 &&
                               static_cast<size_t>(index) < g_pages[static_cast<size_t>(page)].items.size()
                           ? &g_pages[static_cast<size_t>(page)].items[static_cast<size_t>(index)]
                           : nullptr;
    if (!item) return false;
    if (page == MAIN) {  // a Home row is pinned when it points at a pinned row
        int p = -1, i = -1;
        const Item* t = rdRefTarget(*item);
        return t && rdLocate(t, p, i) && rdPinned(p, i);
    }
    return std::find(g_rdPins.begin(), g_rdPins.end(), rdRowKey(page, index)) != g_rdPins.end();
}
void rdPinToggle(int page, int index) {
    rdLoadPins();
    if (page == MAIN) {  // on Home: the row it points at
        if (index < 0 || static_cast<size_t>(index) >= g_pages[MAIN].items.size()) return;
        int p = -1, i = -1;
        const Item* t = rdRefTarget(g_pages[MAIN].items[static_cast<size_t>(index)]);
        if (!t || !rdLocate(t, p, i)) return;
        page = p;
        index = i;
    }
    if (rdIsStorage(page) || page < 0 || static_cast<size_t>(page) >= g_pages.size()) return;
    const auto& items = g_pages[static_cast<size_t>(page)].items;
    if (index < 0 || static_cast<size_t>(index) >= items.size() || items[static_cast<size_t>(index)].header) return;
    const std::string key = rdRowKey(page, index);
    const auto at = std::find(g_rdPins.begin(), g_rdPins.end(), key);
    const std::string name = vhui::stripLab(items[static_cast<size_t>(index)].label);
    if (at != g_rdPins.end()) {
        g_rdPins.erase(at);
        notify("Unpinned: " + name);
    } else {
        g_rdPins.push_back(key);
        notify("Pinned to Home: " + name);
    }
    rdSavePins();
    g_rdHomeDirty = true;
}

// Home: "Pinned" and "Recent", each row pointing at the row it shows.
void rdRebuildHome() {
    rdLoadPins();
    g_rdHomeDirty = false;
    std::vector<Item> rows;
    auto add = [&](const std::string& key) {
        int page = -1, index = -1;
        if (!rdKeyRow(key, page, index)) return;
        Item h;
        h.label = vhui::stripLab(g_pages[static_cast<size_t>(page)].items[static_cast<size_t>(index)].label);
        h.refPage = page;
        h.refLabel = h.label;
        h.refCache = index;
        h.was = rdPageKey(page);
        rows.push_back(std::move(h));
    };
    rows.push_back(section("Pinned"));
    for (const std::string& key : g_rdPins) add(key);
    if (rows.size() == 1) {
        Item hint;  // a plain line: no button
        hint.label = "Nothing pinned yet: NUM + or a right click on any row pins it here";
        hint.description = "Select any row in a tab and press NUM + (or right-click it): it shows up here. Press it again to unpin.";
        rows.push_back(std::move(hint));
    }
    rows.push_back(section("Recent"));
    const size_t before = rows.size();
    rdLoadRecent();
    for (const std::string& key : g_rdRecent) add(key);
    if (rows.size() == before) {
        Item hint;  // a plain line: no button
        hint.label = "The last five rows you use show up here";
        hint.description = "Every row you run or change in a tab lands here, newest first.";
        rows.push_back(std::move(hint));
    }
    g_pages[MAIN].items = std::move(rows);
    if (!g_cursor.empty()) g_cursor[MAIN] = std::clamp(g_cursor[MAIN], 0, static_cast<int>(g_pages[MAIN].items.size()) - 1);
}

// Home: switches that are ON now and were OFF at start, on the pages of play (not settings or research).
struct RdActive { int page = 0, item = 0; std::string label; };
std::vector<RdActive> g_rdActive;
ULONGLONG g_rdActiveAt = 0;
const std::vector<RdActive>& rdActiveNow() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_rdActiveAt < 500) return g_rdActive;
    g_rdActiveAt = now;
    g_rdActive.clear();
    for (int page : {PLAYER_P, WANTED_P, CASH_P, WEAPONS_P, VEHICLE_P, DRIVING_P, TELEPORT_P, TIME_P, WEATHER_P, WORLD_P,
                     MISC_P, STORY_P, PEOPLE_P, SQUAD_P}) {
        const Page& p = g_pages[static_cast<size_t>(page)];
        for (size_t i = 0; i < p.items.size(); ++i) {
            const Item& it = p.items[i];
            if (!it.flag || !*it.flag || it.header) continue;
            const auto start = g_startValues.find(settingKey(p, it));
            if (start != g_startValues.end() && start->second.value != 0) continue;  // ON by default: not news
            RdActive a{page, static_cast<int>(i), vhui::stripLab(it.label)};
            int vp = -1, vi = -1;
            const std::string label = vhui::stripLab(it.label);
            if (rdFindViewRow(page, label, vp, vi)) {
                const Item& row = g_pages[static_cast<size_t>(vp)].items[static_cast<size_t>(vi)];
                if (row.parts.empty()) a.label = row.label;
            }
            g_rdActive.push_back(std::move(a));
        }
    }
    return g_rdActive;
}
void rdChipClick(int arg) {
    const auto list = rdActiveNow();  // a copy: switching off changes the list
    if (arg < 0) {  // TURN ALL OFF
        for (const RdActive& a : list) activateOption(a.page, a.item, 0, true);
        g_rdActiveAt = 0;
        notify("Turned " + std::to_string(list.size()) + " switches off");
        return;
    }
    if (static_cast<size_t>(arg) >= list.size()) return;
    activateOption(list[static_cast<size_t>(arg)].page, list[static_cast<size_t>(arg)].item, 0, true);
    g_rdActiveAt = 0;
}

// ---------------------------------------------------------------------------------------------------- merged rows
int g_rdFocus = 0;        // control of the merged row under the cursor
int g_rdFocusRow = -1;    // page * 4096 + row it belongs to
int rdFirstValue(const Item& row) {
    for (size_t i = 0; i < row.parts.size(); ++i)
        if (row.parts[i].kind == 1) return static_cast<int>(i);
    return -1;
}
int rdPrimary(const Item& row) {
    for (size_t i = 0; i < row.parts.size(); ++i)
        if (row.parts[i].kind != 1) return static_cast<int>(i);
    return 0;
}
int& rdFocusFor(int page, int index, const Item& row) {
    const int key = page * 4096 + index;
    if (g_rdFocusRow != key) {
        g_rdFocusRow = key;
        const int v = rdFirstValue(row);
        g_rdFocus = v >= 0 ? v : rdPrimary(row);
    }
    g_rdFocus = std::clamp(g_rdFocus, 0, std::max(0, static_cast<int>(row.parts.size()) - 1));
    return g_rdFocus;
}
// Runs a storage or sub-page row. A row that starts typing a name (Save the car I'm in, Save here with a name) shows
// the typed name in its own row: its sub-page opens with the cursor on it.
void rdRunOn(int tp, int ti, int direction, bool confirmed) {
    const bool typing = g_textEdit.load();
    activateOption(tp, ti, direction, confirmed);
    if (!typing && g_textEdit.load() && !rdIsStorage(tp) && textEditPage() == tp) {
        selectMenuPage(tp);
        g_cursor[static_cast<size_t>(tp)] = ti;
    }
}
bool rdPartUsable(const RdPart& p) {
    if (p.kind == 3) return true;
    const Item* t = rdPartTarget(p);
    return t && !t->disabled;
}
void rdActivatePart(int page, int index, int part, int direction, bool confirmed) {
    if (page < 0 || static_cast<size_t>(page) >= g_pages.size()) return;
    auto& items = g_pages[static_cast<size_t>(page)].items;
    if (index < 0 || static_cast<size_t>(index) >= items.size()) return;
    const Item& row = rdRowOf(items[static_cast<size_t>(index)]);
    if (part < 0 || static_cast<size_t>(part) >= row.parts.size()) return;
    const RdPart& p = row.parts[static_cast<size_t>(part)];
    int vp = page, vi = index;
    rdLocate(&row, vp, vi);
    if (p.kind == 3) {
        rdRecentPush(vp, vi);
        return selectMenuPage(p.page);
    }
    Item* t = rdPartTarget(p);
    if (!t) return notify("This control is not available right now");
    if (t->disabled) return notify(t->lab ? "Lab feature: turn on SETTINGS > Labs first" : "Not available in this build");
    int tp = -1, ti = -1;
    if (!rdLocate(t, tp, ti)) return;
    rdRecentPush(vp, vi);
    if (p.kind == 1) {  // a value steps at once, like NUM 4/6 on the old list
        if (!t->value || t->options.empty()) return;
        const int n = static_cast<int>(t->options.size());
        *t->value = (*t->value + (direction ? direction : 1) + n) % n;
        if (t->onChoice) t->onChoice(*t->value);
        return;
    }
    rdRunOn(tp, ti, p.kind == 2 ? 0 : direction, confirmed);
}

// activateOption on a row of a tab or of Home: run the row it points at (its own question, Lab lock and log line).
void rdActivate(int page, int index, int direction, bool confirmed) {
    Item& it = g_pages[static_cast<size_t>(page)].items[static_cast<size_t>(index)];
    const Item& row = rdRowOf(it);
    if (!row.parts.empty()) {
        int part = rdFocusFor(page, index, row);
        if (direction != 0) {  // NUM 4/6 or a click on a value: the focused value, else the first one
            if (row.parts[static_cast<size_t>(part)].kind != 1) part = rdFirstValue(row);
            if (part < 0) return;
        } else if (row.parts[static_cast<size_t>(part)].kind == 1) {
            part = rdPrimary(row);  // NUM 5 on a value runs the first button
            if (row.parts[static_cast<size_t>(part)].kind == 1) direction = 1;
        }
        return rdActivatePart(page, index, part, direction, confirmed);
    }
    Item* t = rdRefTarget(it);
    if (!t) return notify("This row is not available right now");
    int tp = -1, ti = -1;
    if (!rdLocate(t, tp, ti)) return;
    if (t->refPage < 0 && t->parts.empty() && t->page < 0) rdRecentPush(page, index);
    if (direction != 0 && t->value && !t->options.empty() && !t->disabled) {  // values step without a question
        const int n = static_cast<int>(t->options.size());
        *t->value = (*t->value + direction + n) % n;
        if (t->onChoice) t->onChoice(*t->value);
        return;
    }
    if (direction != 0 && !t->value && t->refPage < 0 && t->parts.empty()) return;  // NUM 4/6 never runs an action
    rdRunOn(tp, ti, direction, confirmed);
}

// ---------------------------------------------------------------------------------------------------- geometry
struct RdPartBox { vhhub::Rect r; int part = 0; };
std::string rdValueText(const Item* t) {
    if (!t || !t->value || t->options.empty()) return "-";
    return t->options[static_cast<size_t>(std::clamp(*t->value, 0, static_cast<int>(t->options.size()) - 1))];
}
float rdPartWidth(const RdPart& p) {
    switch (p.kind) {
        case 1: {
            const float cap = p.text.empty() ? 0.f : vhui::textW(p.text, 10.5f, true) + 10.f;
            return cap + std::clamp(vhui::textW(vhui::clip(rdValueText(rdPartTarget(p)), 22), 13.f) + 52.f, 110.f, 230.f);
        }
        case 2: return vhui::textW(p.text, 11.5f, true) + 46.f;
        case 3: return vhui::textW(p.text, 12.f, true) + 44.f;
        default: {
            const Item* t = rdPartTarget(p);  // a row that asks first shows " ..." on its button
            return std::max(64.f, vhui::textW(p.text, 12.f, true) + 30.f + (t && !t->confirm.empty() ? 20.f : 0.f));
        }
    }
}
float rdLabelWidth(const std::string& label) { return vhui::textW(label, 14.5f) + 30.f; }
// Places the controls of a merged row: on the label's line when they fit, else in lines below it.
int rdPartBoxes(const Item& row, const std::string& label, const vhhub::Rect& r, std::vector<RdPartBox>* out) {
    float total = 0.f;
    for (const RdPart& p : row.parts) total += rdPartWidth(p) + 8.f;
    const float labelW = std::min(rdLabelWidth(label) + 40.f, r.w * 0.55f);
    if (labelW + total + 12.f <= r.w) {
        float x = r.x + r.w - 10.f - total + 8.f;
        for (size_t i = 0; i < row.parts.size(); ++i) {
            const float w = rdPartWidth(row.parts[i]);
            if (out) out->push_back({{x, r.y + 5.f, w, rdv::kRowH - 10.f}, static_cast<int>(i)});
            x += w + 8.f;
        }
        return 1;
    }
    int lines = 1;
    float x = r.x + 18.f;
    float y = r.y + rdv::kRowH - 4.f;
    bool lineStarted = false;
    for (size_t i = 0; i < row.parts.size(); ++i) {
        const float w = std::min(rdPartWidth(row.parts[i]), r.w - 36.f);
        if (!lineStarted || x + w > r.x + r.w - 10.f) {
            if (lineStarted) y += rdv::kLineH;
            x = r.x + 18.f;
            ++lines;
            lineStarted = true;
        }
        if (out) out->push_back({{x, y, w, rdv::kLineH - 8.f}, static_cast<int>(i)});
        x += w + 8.f;
    }
    return lines;
}
float rdRowHeight(const Item& it) {
    const Item& row = rdRowOf(it);
    if (row.parts.empty()) return rdv::kRowH;
    const int lines = rdPartBoxes(row, it.label, {0, 0, rdv::kColW - 2 * rdv::kCardPad, rdv::kRowH}, nullptr);
    return rdv::kRowH + (lines - 1) * rdv::kLineH - (lines > 1 ? 4.f : 0.f);
}

struct RdSlot { int item = -1; int col = 0; float y = 0, h = 0; };
struct RdCard { int col = 0; float y = 0, h = 0; int header = -1; int labHidden = 0; bool cont = false; };
struct RdLayout { int page = -1; std::vector<RdSlot> slots; std::vector<RdCard> cards; float total = 0, top = rdv::kTop; };
RdLayout g_rdLayout;  // the last frame's layout: NUM 4/6 jump between the columns with it

RdLayout rdBuildLayout(int pageIndex, float top) {
    RdLayout L;
    L.page = pageIndex;
    L.top = top;
    const Page& page = g_pages[static_cast<size_t>(pageIndex)];
    struct Sec { int header = -1; std::vector<int> rows; int labHidden = 0; };
    std::vector<Sec> secs;
    for (size_t i = 0; i < page.items.size(); ++i) {
        const Item& it = page.items[i];
        if (it.header) {
            secs.push_back({static_cast<int>(i), {}, 0});
            continue;
        }
        if (secs.empty()) secs.push_back({});
        if (rdVisible(it)) secs.back().rows.push_back(static_cast<int>(i));
        else if (!rdMissing(it) && rdLabOnly(it)) ++secs.back().labHidden;
    }
    // One long section without headings (lists): split into two halves, one per column.
    if (secs.size() == 1 && secs[0].rows.size() > 12) {
        Sec second;
        const size_t half = (secs[0].rows.size() + 1) / 2;
        second.rows.assign(secs[0].rows.begin() + static_cast<std::ptrdiff_t>(half), secs[0].rows.end());
        secs[0].rows.resize(half);
        second.header = -2;  // continued
        secs.push_back(std::move(second));
    }
    std::vector<float> heights;
    float total = 0.f;
    for (const Sec& s : secs) {
        float h = rdv::kCardPad * 2 + (s.header >= 0 ? rdv::kSecHead : 0.f);
        for (int r : s.rows) h += rdRowHeight(page.items[static_cast<size_t>(r)]) + (rdv::kRowPitch - rdv::kRowH);
        if (s.labHidden) h += rdv::kLabLine;
        if (s.rows.empty() && !s.labHidden) h = 0.f;  // nothing to show in it
        heights.push_back(h);
        total += h > 0.f ? h + rdv::kSecGap : 0.f;
    }
    // Reading order: the first sections fill the left column to about half, the rest go right.
    float colY[2] = {0.f, 0.f};
    int col = 0;
    for (size_t s = 0; s < secs.size(); ++s) {
        if (heights[s] <= 0.f) continue;
        if (col == 0 && colY[0] > 0.f && colY[0] + heights[s] / 2 > total / 2) col = 1;
        RdCard card;
        card.col = col;
        card.y = colY[col];
        card.h = heights[s];
        card.header = secs[s].header;
        card.cont = secs[s].header == -2;
        card.labHidden = secs[s].labHidden;
        float y = card.y + rdv::kCardPad + (card.header >= 0 ? rdv::kSecHead : 0.f);
        for (int r : secs[s].rows) {
            const float h = rdRowHeight(page.items[static_cast<size_t>(r)]);
            L.slots.push_back({r, col, y, h});
            y += h + (rdv::kRowPitch - rdv::kRowH);
        }
        L.cards.push_back(card);
        colY[col] += heights[s] + rdv::kSecGap;
    }
    L.total = std::max(colY[0], colY[1]);
    return L;
}

// ---------------------------------------------------------------------------------------------------- drawing
std::vector<float> g_rdScroll;
float& rdScroll(int page) {
    if (g_rdScroll.size() < g_pages.size()) g_rdScroll.resize(g_pages.size(), 0.f);
    return g_rdScroll[static_cast<size_t>(page)];
}
float rdColX(int col) { return rdv::kViewX + col * (rdv::kColW + rdv::kGap); }

void rdDrawSwitch(const vhhub::Rect& c, bool on, bool usable) {
    vhhub::TC(on ? "ON" : "OFF", c.x, c.y, c.h, 11.5f, on ? vhui::kMint : vhui::kMuted);
    vhhub::switchGraphic(c.x + c.w, c.y + c.h / 2, on, usable);
}
void rdDrawStepper(const vhhub::Rect& c, const std::string& caption, const std::string& value, bool focused, bool usable) {
    vhhub::softR(c, vhui::kCard, vhui::kRadControl);
    vhhub::softFrame(c, focused ? vhhub::alpha(vhui::kMint, 0xA0) : vhui::kLine, vhui::kRadControl);
    float x = c.x + 10.f;
    if (!caption.empty()) {
        vhhub::TC(vhui::upper(caption), x, c.y, c.h, 10.5f, vhui::kDimText);
        x += vhui::textW(caption, 10.5f, true) + 10.f;
    }
    vhhub::TC("\xE2\x80\xB9", x + 4, c.y, c.h, 18, focused ? vhui::kMint : vhui::kMuted);
    vhhub::TC(vhui::clip(value, 22), (x + c.x + c.w) / 2, c.y, c.h, 13.f, usable ? vhui::kText : vhui::kDimText, 1);
    vhhub::TC("\xE2\x80\xBA", c.x + c.w - 10, c.y, c.h, 18, focused ? vhui::kMint : vhui::kMuted, 2);
}
void rdDrawPart(const RdPart& p, const vhhub::Rect& r, bool focused, bool rowSelected) {
    const Item* t = rdPartTarget(p);
    const bool usable = rdPartUsable(p);
    switch (p.kind) {
        case 1: rdDrawStepper(r, p.text, rdValueText(t), focused && rowSelected, usable); break;
        case 2: {
            const bool on = t && t->flag && *t->flag;
            vhhub::softR(r, on ? vhhub::alpha(vhui::kMint, 0x26) : vhui::kCard, vhui::kRadControl);
            vhhub::softFrame(r, focused && rowSelected ? vhui::kMint : on ? vhhub::alpha(vhui::kMint, 0x90) : vhui::kLine, vhui::kRadControl);
            vhhub::softR({r.x + 12, r.y + r.h / 2 - 5, 10, 10}, on ? vhui::kMint : vhui::kTrack, 5);
            vhhub::TC(vhui::upper(p.text), r.x + 30, r.y, r.h, 11.5f, !usable ? vhui::kDimText : on ? vhui::kMint : vhui::kSoft);
            break;
        }
        case 3:
            vhui::button(r, p.text + "  \xE2\x80\xBA", vhui::kOutline, 12.f);
            break;
        default: {
            const bool confirm = t && !t->confirm.empty();
            const std::string text = p.text + (confirm ? " \xE2\x80\xA6" : "");
            if (!usable) vhui::button(r, t && t->lab ? "LAB" : text, vhui::kLocked, 11.5f);
            else if (focused && rowSelected) vhui::button(r, text, t && t->destructive ? vhui::kDanger : vhui::kPrimary, 12.f);
            else vhui::button(r, text, t && t->destructive ? vhui::kDanger : vhui::kQuiet, 12.f);
            break;
        }
    }
    if (focused && rowSelected && p.kind != 0) vhhub::softRing(r, vhui::kMint, vhui::kRadControl);
}

// One row: label (badges), then its control(s). The row selects; the controls act (same hit kinds as the old list).
void rdDrawRow(int page, int index, const vhhub::Rect& r, bool selected) {
    const Item& it = g_pages[static_cast<size_t>(page)].items[static_cast<size_t>(index)];
    const Item& row = rdRowOf(it);
    const Item* leaf = row.parts.empty() ? rdLeaf(it) : nullptr;
    vhhub::softR(r, selected ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
    if (selected) {
        vhhub::softFrame(r, vhhub::alpha(vhui::kMint, 0x50), vhui::kRadControl);
        vhhub::softR({r.x, r.y + 8, 3, std::min(r.h, rdv::kRowH) - 16}, vhui::kMint, 2);
    }
    hitRect(r, HIT_OPTION_SELECT, index);
    const bool lab = row.parts.empty() ? (leaf && leaf->lab) : rdLabOnly(it);
    const bool risky = row.parts.empty() ? (leaf && !leaf->risk.empty()) : [&] {
        for (const RdPart& p : row.parts)
            if (const Item* t = rdPartTarget(p); t && !t->risk.empty()) return true;
        return false;
    }();
    const bool disabled = leaf && leaf->disabled;
    const std::string label = vhui::stripLab(it.label);
    const vhhub::Rect line{r.x, r.y, r.w, rdv::kRowH};
    // Right side first (its width limits the label).
    float controlX = r.x + r.w - 10.f;
    if (!row.parts.empty()) {
        std::vector<RdPartBox> boxes;
        const int lines = rdPartBoxes(row, label, r, &boxes);
        const int focus = selected ? rdFocusFor(page, index, row) : -1;
        for (const RdPartBox& b : boxes) {
            rdDrawPart(row.parts[static_cast<size_t>(b.part)], b.r, b.part == focus, selected);
            hitRect(b.r, HIT_PART, index * 16 + b.part);
        }
        if (lines == 1 && !boxes.empty()) controlX = boxes.front().r.x - 8.f;
    } else if (leaf) {
        const int kind = itemRightKind(*leaf);
        vhhub::Rect c{};
        switch (kind) {
            case 1: c = {r.x + r.w - 104, r.y + 7, 94, rdv::kRowH - 14}; rdDrawSwitch(c, *leaf->flag, !leaf->disabled); break;
            case 2: {
                c = {r.x + r.w - 230, r.y + 5, 220, rdv::kRowH - 10};
                rdDrawStepper(c, "", itemValueText(*leaf), selected, !leaf->disabled);
                break;
            }
            case 3: {
                const std::string verb = (it.verb.empty() ? (row.verb.empty() ? std::string("RUN") : row.verb) : it.verb) +
                                         (leaf->confirm.empty() ? "" : " \xE2\x80\xA6");
                const float w = std::max(72.f, vhui::textW(verb, 12.f, true) + 30.f);
                c = {r.x + r.w - 10 - w, r.y + 5, w, rdv::kRowH - 10};
                vhui::button(c, verb, leaf->destructive ? vhui::kDanger : selected ? vhui::kPrimary : vhui::kOutline, 12.f);
                break;
            }
            case 4: c = {r.x + r.w - 104, r.y + 5, 94, rdv::kRowH - 10}; vhui::button(c, "OPEN  \xE2\x80\xBA", vhui::kOutline, 12.f); break;
            case 5: c = {r.x + r.w - 104, r.y + 5, 94, rdv::kRowH - 10}; vhui::button(c, leaf->lab ? "LAB" : "N/A", vhui::kLocked, 11.5f); break;
            default:
                if (leaf->infoOnly && leaf->action) {
                    c = {r.x + r.w - 104, r.y + 5, 94, rdv::kRowH - 10};
                    vhui::button(c, "DETAILS", vhui::kQuiet, 11.5f);
                }
                break;
        }
        if (c.w > 0.f) {
            hitRect(kind == 4 || (kind == 0 && leaf->infoOnly) ? r : c, HIT_OPTION, index);
            controlX = c.x - 8.f;
        }
    }
    // Label and badges.
    float x = r.x + 16.f;
    const uint32_t ink = disabled ? vhui::kDimText : selected ? vhui::kText : vhui::kSoft;
    float badges = (lab ? 44.f : 0.f) + (risky ? 62.f : 0.f) + (page == MAIN || !rdPinned(page, index) ? 0.f : 20.f);
    const size_t maxChars = static_cast<size_t>(std::max(6.f, (controlX - x - badges - 10.f) / (14.5f * 0.52f)));
    const std::string shown = vhui::clip(label, maxChars);
    vhhub::TC(shown, x, line.y, line.h, 14.5f, ink);
    x = controlX - badges;  // badges sit right-aligned before the controls: the label's real width is not known here
    if (lab) {
        vhhub::softR({x, line.y + (line.h - 18) / 2, 36, 18}, vhhub::alpha(vhui::kAmber, 0x30), vhui::kRadSmall);
        vhhub::TC("LAB", x + 18, line.y + (line.h - 18) / 2, 18, 10, vhui::kAmber, 1);
        x += 44.f;
    }
    if (risky) {
        vhhub::softR({x, line.y + (line.h - 18) / 2, 54, 18}, vhhub::alpha(vhui::kRed, 0x30), vhui::kRadSmall);
        vhhub::TC("RISKY", x + 27, line.y + (line.h - 18) / 2, 18, 10, vhui::kRed, 1);
        x += 62.f;
    }
    if (page != MAIN && rdPinned(page, index)) vhhub::softR({x, line.y + line.h / 2 - 4, 8, 8}, vhui::kAmber, 4);  // pinned
}

void rdDrawCards(int page, const RdLayout& L, int cursor) {
    const float scroll = rdScroll(page);
    const float viewTop = L.top, viewBottom = rdv::kBottom;
    const Page& pg = g_pages[static_cast<size_t>(page)];
    for (const RdCard& card : L.cards) {
        const float y0 = viewTop + card.y - scroll, y1 = y0 + card.h;
        if (y1 < viewTop || y0 > viewBottom) continue;
        const float cy0 = std::max(y0, viewTop), cy1 = std::min(y1, viewBottom);
        vhhub::softR({rdColX(card.col), cy0, rdv::kColW, cy1 - cy0}, vhui::kCard, vhui::kRadCard);
        if (card.header >= 0 && y0 + 8 >= viewTop) {
            const std::string head = vhui::upper(pg.items[static_cast<size_t>(card.header)].label);
            vhhub::T(head, rdColX(card.col) + 16, y0 + 14, 12.f, vhui::kMint);
            vhhub::R(rdColX(card.col) + 26 + vhui::textW(head, 12.f, true), y0 + 21, rdv::kColW - 42 - vhui::textW(head, 12.f, true), 1,
                     vhui::kLine);
        }
        if (card.labHidden) {
            const float ly = y1 - rdv::kCardPad - rdv::kLabLine + 2;
            if (ly >= viewTop && ly + rdv::kLabLine <= viewBottom) {
                const std::string text = "+" + std::to_string(card.labHidden) + " Lab feature" + (card.labHidden == 1 ? "" : "s") +
                                         "  \xC2\xB7  turn on Labs to see " + (card.labHidden == 1 ? "it" : "them");
                const vhhub::Rect lr{rdColX(card.col) + rdv::kCardPad, ly, rdv::kColW - 2 * rdv::kCardPad, rdv::kLabLine - 4};
                vhhub::TC(text, lr.x + 8, lr.y, lr.h, 12.f, vhhub::alpha(vhui::kAmber, 0xC0));
                hitRect(lr, HIT_LABS_BLOCK, 0);
            }
        }
    }
    for (const RdSlot& s : L.slots) {
        const float y = viewTop + s.y - scroll;
        if (y < viewTop - 0.5f || y + s.h > viewBottom + 0.5f) continue;
        rdDrawRow(page, s.item, {rdColX(s.col) + rdv::kCardPad, y, rdv::kColW - 2 * rdv::kCardPad, s.h}, s.item == cursor);
    }
    if (L.total > viewBottom - viewTop) {  // where in the page: a thin bar on the right of the columns
        const float trackH = viewBottom - viewTop;
        const float thumbH = std::max(40.f, trackH * trackH / L.total);
        const float thumbY = viewTop + (trackH - thumbH) * (scroll / std::max(1.f, L.total - trackH));
        vhhub::softR({rdv::kViewR + 6, viewTop, 5, trackH}, vhui::kTrack, 2);
        vhhub::softR({rdv::kViewR + 6, thumbY, 5, thumbH}, vhui::kMint, 2);
    }
}

// ---------------------------------------------------------------------------------------------------- context panel
struct { ULONGLONG at = 0; int group = -1; std::string kick, big, l1, l2; uint32_t colour = vhui::kMint; } g_rdSubject;

void rdReadSubject(int group) {
    g_rdSubject.group = group;
    g_rdSubject.colour = vhui::kMint;
    char b[160];
    const Ped p = me();
    const bool alive = p.valid() && ENTITY::DOES_ENTITY_EXIST(p);
    switch (group) {
        case 3: {  // VEHICLE
            refreshStatusCache();
            const auto& c = g_statusCache;
            g_rdSubject.kick = "Your vehicle";
            g_rdSubject.colour = vhui::kBlue;
            if (!c.inVehicle) {
                g_rdSubject.big = "On foot";
                g_rdSubject.l1 = "Get into a vehicle: the rows act on it.";
                g_rdSubject.l2.clear();
                break;
            }
            g_rdSubject.big = c.vehicleName.empty() ? "Unnamed model" : shorten(c.vehicleName, 26);
            snprintf(b, sizeof(b), "%.0f mph", ENTITY::GET_ENTITY_SPEED(mover()) * 2.23694f);
            g_rdSubject.l1 = b;
            snprintf(b, sizeof(b), "Model 0x%016llX", static_cast<unsigned long long>(c.vehicleKey));
            g_rdSubject.l2 = b;
            break;
        }
        case 4: {  // TRAVEL
            g_rdSubject.kick = "Where you are";
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(mover(), FALSE);
            snprintf(b, sizeof(b), "X %.0f   Y %.0f", at.x, at.y);
            g_rdSubject.big = b;
            snprintf(b, sizeof(b), "Height %.1f m", at.z);
            g_rdSubject.l1 = b;
            g_rdSubject.l2 = myVehicle().valid() ? "In a vehicle: teleports take it along" : "On foot";
            break;
        }
        case 5:  // PEOPLE
            g_rdSubject.kick = "Selected person";
            g_rdSubject.big = alivePed(g_peopleSel) ? shorten(personName(g_peopleSel), 26) : "Nobody";
            g_rdSubject.l1 = alivePed(g_peopleSel) ? personLine(g_peopleSel).substr(10) : "Scan, Next or aim at someone, then AIM";
            g_rdSubject.l2.clear();
            g_rdSubject.colour = 0xF07AB8FF;
            break;
        case 6:  // WORLD
            g_rdSubject.kick = "World";
            snprintf(b, sizeof(b), "%02d:%02d", CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES());
            g_rdSubject.big = b;
            g_rdSubject.l1 = g_riot || g_war ? shorten(fightState(), 44) : S.clockFrozen ? "Clock frozen" : "Clock running";
            g_rdSubject.l2 = shorten(vhports::wfix::statusText(), 44);
            g_rdSubject.colour = vhui::kAmber;
            break;
        case 7:  // MODS
            g_rdSubject.kick = "Mods";
            g_rdSubject.big = "Lua mods";
            g_rdSubject.l1 = "Folders in mods\\scripts beside ViceMenu.asi";
            g_rdSubject.l2 = "API: lua-api.md (ViceHook 0.16)";
            break;
        case 8: {  // RESEARCH
            refreshStatusCache();
            const auto& c = g_statusCache;
            g_rdSubject.kick = "Discovery";
            g_rdSubject.big = !g_loggerReady ? "Logger N/A" : g_loggerToggle ? "Logger ON" : "Logger OFF";
            g_rdSubject.colour = g_loggerToggle ? vhui::kGreen : vhui::kMuted;
            g_rdSubject.l1 = countText(c.vehicles + c.peds + c.animals + c.objects) + " models  \xC2\xB7  " +
                             countText(c.named) + " named";
            g_rdSubject.l2 = countText(c.candidatesValidated) + " candidates ready  \xC2\xB7  " + countText(c.candidatesPending) + " pending";
            break;
        }
        case 9:  // SETTINGS
            g_rdSubject.kick = "This build";
            g_rdSubject.big = std::string(vhui::kBrandName) + " 0.7.1";
            g_rdSubject.l1 = vhcompat::known() ? "Game build Scarlett 1.0.2.1 (verified)" : "Unknown game build";
            g_rdSubject.l2 = g_labsEnabled ? "Labs ON: experimental rows unlocked" : "Labs OFF: all safe";
            g_rdSubject.colour = g_labsEnabled ? vhui::kAmber : vhui::kGreen;
            break;
        default: {  // HOME, ME, INVENTORY
            g_rdSubject.kick = "You";
            if (!alive) {
                g_rdSubject.big = "Not in the world yet";
                g_rdSubject.l1 = g_rdSubject.l2 = "";
                break;
            }
            snprintf(b, sizeof(b), "Health %d / %d", ENTITY::GET_ENTITY_HEALTH(p), ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE));
            g_rdSubject.big = b;
            const int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
            g_rdSubject.l1 = wanted ? "Wanted level " + std::to_string(wanted) : std::string("Not wanted");
            refreshStatusCache();
            g_rdSubject.l2 = g_statusCache.inVehicle ? "In " + shorten(g_statusCache.vehicleName.empty() ? std::string("a vehicle")
                                                                                                         : g_statusCache.vehicleName, 30)
                                                     : "On foot";
            if (wanted) g_rdSubject.colour = vhui::kRed;
            break;
        }
    }
}

void rdLiveClick(int arg) {
    const RdTab* t = rdTab(rdNavTab(g_stack.empty() ? MAIN : g_stack.back()));
    if (!t || arg < 0 || static_cast<size_t>(arg) >= t->lives.size()) return;
    const RdLive& live = t->lives[static_cast<size_t>(arg)];
    Item* item = rdFind(live.page, live.label, live.cache);
    int p = -1, i = -1;
    if (item && rdLocate(item, p, i)) activateOption(p, i);
}

std::string rdWasText(const Item& it) {
    const Item& row = rdRowOf(it);
    std::string out;
    if (!row.parts.empty()) {
        for (const RdPart& p : row.parts) {
            if (p.kind == 3) continue;
            if (!out.empty()) out += "  \xC2\xB7  ";
            out += p.label;
        }
        return row.parts.empty() ? out : g_pages[static_cast<size_t>(row.parts[0].page)].title + ": " + out;
    }
    const Item* leaf = rdLeaf(it);
    int p = -1, i = -1;
    if (!leaf || !rdLocate(leaf, p, i) || !rdIsStorage(p)) return {};
    return g_pages[static_cast<size_t>(p)].title + "  \xE2\x80\xBA  " + vhui::stripLab(leaf->label);
}

void rdDrawContext(int page, int cursor) {
    const vhhub::Rect panel{rdv::kCtxX, rdv::kTop, rdv::kCtxW, rdv::kBottom - rdv::kTop};
    vhhub::softR(panel, vhui::kCard, vhui::kRadCard);
    const int group = g_groups.groupOf(rdNavTab(page));
    const ULONGLONG now = GetTickCount64();
    if (now - g_rdSubject.at >= 500 || g_rdSubject.group != group) {  // live reads: 2 per second, only while open
        g_rdSubject.at = now;
        VH_PERF_CALL("menu context read", rdReadSubject(group));
    }
    // Subject card.
    float x = panel.x + 20, y = panel.y + 18;
    const float w = panel.w - 40;
    if (g_textEdit.load() && textEditPage() != page) {  // a name is being typed into a row of another page
        const vhhub::Rect box{panel.x + 12, panel.y + 12, panel.w - 24, 92};
        vhhub::softR(box, vhui::kSelected, vhui::kRadControl);
        vhhub::softFrame(box, vhui::kMint, vhui::kRadControl);
        vhui::kicker("Typing", box.x + 14, box.y + 12, vhui::kMint);
        vhhub::T(vhui::clip(textEditShown(), 34), box.x + 14, box.y + 32, 17, vhui::kText);
        vhhub::T("ENTER keeps it  \xC2\xB7  ESC cancels", box.x + 14, box.y + 62, 11.5f, vhui::kMuted);
        y += 100;
    }
    vhui::kicker(g_rdSubject.kick, x, y, g_rdSubject.colour);
    vhhub::T(vhui::clip(g_rdSubject.big, 28), x, y + 22, 24, vhui::kText);
    if (!g_rdSubject.l1.empty()) vhhub::T(vhui::clip(g_rdSubject.l1, 44), x, y + 58, 13, vhui::kSoft);
    if (!g_rdSubject.l2.empty()) vhhub::T(vhui::clip(g_rdSubject.l2, 44), x, y + 80, 12, vhui::kMuted);
    y += 110;
    if (page == MAIN) y += vhgs::drawMenuCard(x, y, w);  // Home: the weather card (Weather widget: In the menu / Both)
    if (page == MAIN) y += vhstats::drawHomeCard(x, y, w);  // Home: session stats (session_stats.inc)
    if (const RdTab* t = rdTab(rdNavTab(page)); t && !t->lives.empty()) {  // read-outs that used to be rows
        float bx = x;
        for (size_t i = 0; i < t->lives.size(); ++i) {
            const std::string text = vhui::upper(t->lives[i].button);
            const float bw = std::min(w, vhui::textW(text, 11.f, true) + 26.f);
            if (bx + bw > x + w) { bx = x; y += 34; }
            const vhhub::Rect br{bx, y, bw, 28};
            vhui::button(br, text, vhui::kQuiet, 11.f);
            hitRect(br, HIT_LIVE, static_cast<int>(i));
            bx += bw + 8;
        }
        y += 38;
    }
    {  // the last message (results of the read-outs and of every action)
        std::lock_guard<std::mutex> lock(g_activityLock);
        if (!g_activity.empty()) {
            const auto lines = vhhub::wrapText(g_activity.front().text, 46, 3);
            vhhub::T(g_activity.front().stamp, x, y, 11, vhui::kDimText);
            for (size_t i = 0; i < lines.size(); ++i) vhhub::T(lines[i], x + 66, y + i * 18.f, 12, vhui::kMuted);
            y += 18.f * std::max<size_t>(1, lines.size()) + 8;
        }
    }
    vhhub::R(x, y + 4, w, 1, vhui::kLine);
    y += 20;
    // Selected row.
    const auto& items = g_pages[static_cast<size_t>(page)].items;
    if (cursor < 0 || static_cast<size_t>(cursor) >= items.size() || items[static_cast<size_t>(cursor)].header) return;
    const Item& it = items[static_cast<size_t>(cursor)];
    const Item& row = rdRowOf(it);
    const Item* leaf = row.parts.empty() ? rdLeaf(it) : nullptr;
    vhui::kicker("Selected", x, y);
    const auto title = vhhub::wrapText(vhui::stripLab(it.label), 30, 2);
    for (size_t i = 0; i < title.size(); ++i) vhhub::T(title[i], x, y + 20 + i * 26.f, 20, vhui::kText);
    y += 24 + 26.f * title.size();
    // State chips.
    float cx = x;
    auto chip = [&](const std::string& s, uint32_t c) {
        vhui::chipAt(cx, y, 22, c, s, 10.5f);
        cx += vhui::textW(s, 10.5f, true) + 30;
    };
    if (leaf && leaf->flag) chip(*leaf->flag ? "ON" : "OFF", *leaf->flag ? vhui::kMint : vhui::kMuted);
    if (leaf && leaf->value && !leaf->options.empty()) chip(vhui::clip(itemValueText(*leaf), 16), vhui::kBlue);
    if (rdLabOnly(it)) chip(g_labsEnabled ? "LAB" : "LAB LOCKED", vhui::kAmber);
    if (leaf && !leaf->risk.empty()) chip("RISKY", vhui::kRed);
    if (leaf && !leaf->confirm.empty()) chip("ASKS FIRST", vhui::kSoft);
    if (rdPinned(page, cursor)) chip("PINNED", vhui::kAmber);
    // 0.8.3, uniform tooltips: the maturity as in the wiki (read from the row's own text, as tools/list_features.py)
    if (leaf && !rdLabOnly(it)) {
        const char* m = rdMaturity(*leaf);
        if (std::strcmp(m, "Released") != 0)
            chip(m, std::strcmp(m, "Stable") == 0 ? vhui::kMint : std::strcmp(m, "Known gap") == 0 ? vhui::kRed : vhui::kBlue);
    }
    if (cx > x) y += 32;
    // Description.
    std::string desc;
    if (!row.parts.empty()) {
        const int focus = rdFocusFor(page, cursor, row);
        const RdPart& p = row.parts[static_cast<size_t>(focus)];
        const Item* t = rdPartTarget(p);
        desc = p.kind == 3 ? "Opens " + std::string(pageTabLabel(p.page)) + "."
                           : (t ? vhui::stripLab(t->label) + ": " + selectedItemDescription(p.page, *t) : std::string());
    } else if (leaf) {
        int lp = -1, li = -1;
        desc = selectedItemDescription(rdLocate(leaf, lp, li) ? lp : page, *leaf);
    } else if (it.page >= 0) {
        desc = "Opens " + std::string(pageTabLabel(it.page)) + ": " + pageSubtitle(it.page);
    }
    // A feature with a specification (specs/features.toml): its id, what it needs and what happens when it can't run.
    std::string label = it.label;
    if (!row.parts.empty()) label += " \xE2\x80\xBA " + row.parts[static_cast<size_t>(rdFocusFor(page, cursor, row))].text;
    if (const RdSpec* spec = rdSpecFor(pageTabLabel(page), label))
        desc += std::string("  [") + spec->id + "] Needs: " + spec->pre + " If it can't run: " + spec->failure;
    const float bottom = panel.y + panel.h - 96;
    const size_t maxLines = static_cast<size_t>(std::max(2.f, (bottom - y - 60) / 19.f));
    const auto lines = vhhub::wrapText(desc, 44, maxLines);
    for (size_t i = 0; i < lines.size(); ++i) vhhub::T(lines[i], x, y + i * 19.f, 13, vhui::kSoft);
    y += 19.f * lines.size() + 14;
    const std::string was = page == MAIN ? (it.was.empty() ? std::string() : "From " + it.was) : rdWasText(it);
    if (!was.empty() && y < bottom - 20) {
        vhui::kicker(page == MAIN ? "Pinned from" : "Replaces today", x, y, vhui::kDimText);
        const auto wl = vhhub::wrapText(page == MAIN ? it.was : was, 46, 3);
        for (size_t i = 0; i < wl.size(); ++i) vhhub::T(wl[i], x, y + 18 + i * 17.f, 11.5f, vhui::kMuted);
    }
    // Footer: keys and the pin button.
    const vhhub::Rect pin{x, panel.y + panel.h - 84, w, 34};
    const bool pinned = rdPinned(page, cursor);
    if (!rdIsStorage(page)) {
        vhui::button(pin, pinned ? "UNPIN FROM HOME" : "PIN TO HOME  (NUM +)", pinned ? vhui::kQuiet : vhui::kOutline, 11.5f);
        hitRect(pin, HIT_PIN, cursor);
    }
    vhhub::T(row.parts.empty() ? "NUM 5 run  \xC2\xB7  NUM 4/6 value or column" : "NUM 4/6 value  \xC2\xB7  NUM . next control  \xC2\xB7  NUM 5 run",
             x, panel.y + panel.h - 38, 11, vhui::kDimText);
}

// ---------------------------------------------------------------------------------------------------- page
void rdDrawActiveChips() {
    const auto& list = rdActiveNow();
    const float y = rdv::kTop;
    vhui::kicker("Active now", rdv::kViewX, y + 4);
    float x = rdv::kViewX + 110;
    if (list.empty()) {
        vhhub::T("Nothing switched on beyond the defaults.", x, y + 2, 13, vhui::kDimText);
        return;
    }
    const float limit = rdv::kViewR - 170;
    for (size_t i = 0; i < list.size(); ++i) {
        const std::string text = vhui::clip(list[i].label, 28);
        const float w = vhui::textW(text, 12.5f) + 50;
        if (x + w > limit) {
            vhhub::T("+" + std::to_string(list.size() - i) + " more", x, y + 4, 12.5f, vhui::kMuted);
            break;
        }
        const vhhub::Rect r{x, y - 4, w, 30};
        vhhub::softR(r, vhhub::alpha(vhui::kMint, 0x22), 15);
        vhhub::softFrame(r, vhhub::alpha(vhui::kMint, 0x80), 15);
        vhhub::TC(text, r.x + 14, r.y, r.h, 12.5f, vhui::kMint);
        vhhub::TC("\xC3\x97", r.x + r.w - 18, r.y, r.h, 15, vhui::kSoft, 1);  // × switches it off
        hitRect(r, HIT_ACTIVE_CHIP, static_cast<int>(i));
        x += w + 8;
    }
    const vhhub::Rect all{rdv::kViewR - 150, y - 4, 150, 30};
    vhui::button(all, "TURN ALL OFF", vhui::kDanger, 11.5f);
    hitRect(all, HIT_ACTIVE_CHIP, -1);
}

void rdEnsureVisible(int page, const RdLayout& L, int cursor) {
    float& scroll = rdScroll(page);
    const float viewH = rdv::kBottom - L.top;
    for (const RdSlot& s : L.slots) {
        if (s.item != cursor) continue;
        if (s.y - 40 < scroll) scroll = std::max(0.f, s.y - 40);
        if (s.y + s.h + 16 > scroll + viewH) scroll = s.y + s.h + 16 - viewH;
    }
    scroll = std::clamp(scroll, 0.f, std::max(0.f, L.total - viewH));
}

int rdClampCursor(int page) {
    const Page& pg = g_pages[static_cast<size_t>(page)];
    int& cur = g_cursor[static_cast<size_t>(page)];
    const int n = static_cast<int>(pg.items.size());
    if (n == 0) return cur = 0;
    cur = std::clamp(cur, 0, n - 1);
    if (rdVisible(pg.items[static_cast<size_t>(cur)])) return cur;
    for (int k = 1; k < n; ++k) {
        const int i = (cur + k) % n;
        if (rdVisible(pg.items[static_cast<size_t>(i)])) return cur = i;
    }
    return cur;
}


// ---------------------------------------------------------------------------------------------------- VEHICLE > Garage
// Draft 2: My vehicles and the saved cars as cards with pictures, the garages as a 10-spot grid. The grid shows what the
// garage rows read (vhgaragegame::refreshPick, once when the tab opens and after a change): no extra reads of the game.
constexpr float kGarageBand = 244.f;
int g_rdGarageCard = 0;  // the cards: my vehicles, then saved cars
int g_rdGarageSel = 0;   // the garage in the grid
struct RdCarCard {
    std::string name, sub;
    uint64_t key = 0;
    int my = -1, saved = -1;
};
std::vector<RdCarCard> rdCarCards() {
    std::vector<RdCarCard> out;
    for (size_t i = 0; i < g_myVehicles.size(); ++i)
        out.push_back({g_myVehicles[i].name, "My vehicle  \xC2\xB7  " + g_myVehicles[i].source, g_myVehicles[i].key,
                       static_cast<int>(i), -1});
    const size_t saved = savedCarCount();
    for (size_t i = 0; i < saved; ++i)
        out.push_back({savedCarName(i), "Saved car  \xC2\xB7  " + std::to_string(savedCarParts(i)) + " parts", savedCarModel(i), -1,
                       static_cast<int>(i)});
    return out;
}
void rdRunRow(int page, const char* label) {
    if (Item* row = pageRow(page, label))
        activateOption(page, static_cast<int>(row - g_pages[static_cast<size_t>(page)].items.data()), 0, false);
}
void rdGarageClick(int kind, int arg) {
    const auto cars = rdCarCards();
    const int n = static_cast<int>(cars.size());
    g_rdGarageCard = std::clamp(g_rdGarageCard, 0, std::max(0, n - 1));
    if (kind == HIT_GARAGE_CARD) {
        g_rdGarageCard = std::clamp(arg, 0, std::max(0, n - 1));
        if (n && cars[static_cast<size_t>(g_rdGarageCard)].my >= 0) g_myVehIndex = cars[static_cast<size_t>(g_rdGarageCard)].my;
        return;
    }
    if (kind == HIT_GARAGE_ACT) {
        if (arg == 0) return rdRunRow(DRIVING_P, "Add the vehicle I sit in");
        if (arg == 3 || arg == 4) {
            g_rdGarageCard = std::clamp(g_rdGarageCard + (arg == 3 ? -1 : 1), 0, std::max(0, n - 1));
            if (n && cars[static_cast<size_t>(g_rdGarageCard)].my >= 0) g_myVehIndex = cars[static_cast<size_t>(g_rdGarageCard)].my;
            return;
        }
        if (!n) return notify("My vehicles: sit in a car and press + ADD THE CAR I SIT IN");
        const RdCarCard& c = cars[static_cast<size_t>(g_rdGarageCard)];
        if (arg == 5) {  // spawn and get in
            if (c.my >= 0) { g_myVehIndex = c.my; return spawnAndGetIn([] { myVehiclesSpawnSelected(); }); }
            return spawnAndGetIn([&] { spawnSavedCar(static_cast<size_t>(c.saved)); });
        }
        if (c.my >= 0) {
            g_myVehIndex = c.my;
            return rdRunRow(DRIVING_P, arg == 1 ? "Spawn selected vehicle" : "Remove selected from the list");
        }
        if (arg == 1) return spawnSavedCar(static_cast<size_t>(c.saved));
        return selectMenuPage(SAVED_CARS_P);
    }
    using vhgaragegame::g_garageCards;
    if (kind == HIT_GARAGE_PICK) {
        g_rdGarageSel = arg;
        g_garageIndex = arg + 1;  // the garage row of Garage copy: INTO
        if (static_cast<size_t>(arg) < g_garageCards.size())
            notify("Garage copy goes into garage " + std::to_string(g_garageCards[static_cast<size_t>(arg)].number));
        return;
    }
    if (kind == HIT_GARAGE_SPOT) {  // arg: garage * 16 + car
        const int k = arg / 16, j = arg % 16;
        int index = 0;
        for (int g = 0; g < k && static_cast<size_t>(g) < g_garageCards.size(); ++g)
            index += static_cast<int>(g_garageCards[static_cast<size_t>(g)].cars.size());
        g_garageCarIndex = index + j + 1;  // the car row of Garage copy: CAR
        g_rdGarageSel = k;
        if (static_cast<size_t>(k) < g_garageCards.size() && static_cast<size_t>(j) < g_garageCards[static_cast<size_t>(k)].cars.size())
            notify("Garage copy: car " + g_garageCards[static_cast<size_t>(k)].cars[static_cast<size_t>(j)].first);
    }
}
void rdDrawGarageBand() {
    const float top = rdv::kTop, h = kGarageBand - 14.f;
    // My vehicles and saved cars.
    const vhhub::Rect L{rdv::kViewX, top, rdv::kColW, h};
    vhhub::softR(L, vhui::kCard, vhui::kRadCard);
    const auto cars = rdCarCards();
    const int n = static_cast<int>(cars.size());
    g_rdGarageCard = std::clamp(g_rdGarageCard, 0, std::max(0, n - 1));
    for (int i = 0; i < n; ++i)  // the My vehicle row's choice wins (NUM 4/6 there)
        if (cars[static_cast<size_t>(i)].my >= 0 && cars[static_cast<size_t>(i)].my == g_myVehIndex &&
            cars[static_cast<size_t>(g_rdGarageCard)].my >= 0)
            g_rdGarageCard = i;
    vhui::kicker("My vehicles  \xC2\xB7  " + countText(g_myVehicles.size()) + "     Saved cars  \xC2\xB7  " +
                     countText(static_cast<size_t>(n) - g_myVehicles.size()),
                 L.x + 16, L.y + 14);
    const vhhub::Rect add{L.x + L.w - 196, L.y + 8, 180, 28};
    vhui::button(add, "+ ADD THE CAR I SIT IN", vhui::kOutline, 11);
    hitRect(add, HIT_GARAGE_ACT, 0);
    const int per = 4;
    const float gap = 10.f, cw = (L.w - 32.f - (per - 1) * gap) / per, ch = 128.f;
    const int first = std::clamp(g_rdGarageCard - 1, 0, std::max(0, n - per));
    for (int k = 0; k < per; ++k) {
        const int idx = first + k;
        const vhhub::Rect r{L.x + 16 + k * (cw + gap), L.y + 44, cw, ch};
        if (idx >= n) {
            vhhub::softR(r, 0x0E1723D8, vhui::kRadCard);
            if (n == 0 && k == 0) {
                float ty = r.y + 14;
                for (const auto& line : vhui::wrapText("Empty: sit in a car and press + ADD, or save it with its parts below.", 22, 5)) {
                    vhhub::T(line, r.x + 10, ty, 12, vhui::kMuted);
                    ty += 18;
                }
            }
            continue;
        }
        const RdCarCard& c = cars[static_cast<size_t>(idx)];
        const bool on = idx == g_rdGarageCard;
        vhhub::softR(r, on ? vhui::kSelected : vhui::kCardAlt, vhui::kRadCard);
        if (on) vhhub::softFrame(r, vhui::kMint, vhui::kRadCard);
        const vhhub::Rect img{r.x + 6, r.y + 6, cw - 12, (cw - 12) * 9.f / 16.f};
        char hash[24];
        snprintf(hash, sizeof(hash), "0x%016llX", static_cast<unsigned long long>(c.key));
        if (!c.key || !drawAtlasTile("vehicle", "spawn_key64", hash, img)) {
            vhhub::softR(img, 0x0C121BFF, 6);
            vhhub::TC("NO PICTURE", img.x + img.w / 2, img.y, img.h, 10, vhui::kDimText, 1);
        }
        if (c.saved >= 0) {
            vhhub::softR({img.x + 4, img.y + 4, 46, 16}, vhui::kBlue, vhui::kRadSmall);
            vhhub::TC("SAVED", img.x + 27, img.y + 4, 16, 9.5f, vhui::kInk, 1);
        }
        vhhub::T(vhui::clip(c.name, static_cast<size_t>(cw / 7.f)), r.x + 8, img.y + img.h + 6, 13, on ? vhui::kText : vhui::kSoft);
        vhhub::T(vhui::clip(c.sub, static_cast<size_t>(cw / 5.8f)), r.x + 8, img.y + img.h + 26, 10.5f, vhui::kMuted);
        hitRect(r, HIT_GARAGE_CARD, idx);
    }
    float bx = L.x + 16;
    const float by = L.y + 44 + ch + 12;
    auto btn = [&](const std::string& text, int arg, uint32_t style, float w) {
        const vhhub::Rect r{bx, by, w, 32};
        vhui::button(r, text, style, 11.5f);
        hitRect(r, HIT_GARAGE_ACT, arg);
        bx += w + 8;
    };
    if (n) {
        const RdCarCard& c = cars[static_cast<size_t>(g_rdGarageCard)];
        btn("SPAWN", 1, vhui::kPrimary, 96);
        btn("+ GET IN", 5, vhui::kOutline, 96);
        btn(c.my >= 0 ? "REMOVE \xE2\x80\xA6" : "SAVED CARS  \xE2\x80\xBA", 2, vhui::kQuiet, 132);
        const float room = L.x + L.w - 16 - (n > per ? 96.f : 0.f) - bx - 4;  // up to the page buttons
        vhhub::TC(vhui::clip(c.name, static_cast<size_t>(std::max(6.f, room / 7.f))), bx + 4, by, 32, 12, vhui::kSoft);
    }
    if (n > per) {
        bx = L.x + L.w - 16 - 2 * 40 - 8;
        btn("\xE2\x80\xB9", 3, vhui::kQuiet, 40);
        btn("\xE2\x80\xBA", 4, vhui::kQuiet, 40);
    }
    // The garages, as the last read found them.
    using vhgaragegame::g_garageCards;
    const vhhub::Rect R{rdv::kViewX + rdv::kColW + rdv::kGap, top, rdv::kColW, h};
    vhhub::softR(R, vhui::kCard, vhui::kRadCard);
    vhui::kicker("Garages  \xC2\xB7  as the game has them", R.x + 16, R.y + 14);
    vhhub::T("click a car or a garage: Garage copy below takes it", R.x + R.w - 16, R.y + 12, 11, vhui::kDimText, 2);
    if (g_garageCards.empty()) {
        const std::string why = vhgaragegame::g_garageCardsNote.empty() ? "No garage found in your save yet."
                                : vhgaragegame::g_garageCardsNote == "not read yet" ? "Read when this tab opens in the world."
                                                                                   : vhgaragegame::g_garageCardsNote;
        for (const auto& line : vhui::wrapText(why, 70, 3)) {
            vhhub::T(line, R.x + 16, R.y + 54, 13, vhui::kMuted);
        }
        return;
    }
    g_rdGarageSel = std::clamp(g_rdGarageSel, 0, static_cast<int>(g_garageCards.size()) - 1);
    float cx = R.x + 16;
    for (size_t k = 0; k < g_garageCards.size(); ++k) {
        const auto& g = g_garageCards[k];
        const std::string label = "GARAGE " + std::to_string(g.number) + (g.real ? "" : " (SAFEHOUSE)");
        const std::string count = std::to_string(g.cars.size()) + "/" + std::to_string(g.spots);
        const float w = vhui::textW(label, 11, true) + vhui::textW(count, 11) + 34;
        if (cx + w > R.x + R.w - 16) break;
        const bool on = static_cast<int>(k) == g_rdGarageSel;
        const vhhub::Rect r{cx, R.y + 40, w, 28};
        vhhub::softR(r, on ? vhui::kMint : vhui::kCardAlt, 14);
        vhhub::TC(label, r.x + 12, r.y, r.h, 11, on ? vhui::kInk : vhui::kSoft);
        vhhub::TC(count, r.x + r.w - 10, r.y, r.h, 11, on ? vhui::kInk : vhui::kDimText, 2);
        if (g_garageIndex == static_cast<int>(k) + 1) vhhub::softR({r.x + r.w - 6, r.y - 2, 8, 8}, vhui::kAmber, 4);
        hitRect(r, HIT_GARAGE_PICK, static_cast<int>(k));
        cx += w + 8;
    }
    const auto& g = g_garageCards[static_cast<size_t>(g_rdGarageSel)];
    std::vector<int> at(10, -1);  // spot -> car
    for (size_t j = 0; j < g.cars.size(); ++j) {
        int spot = g.cars[j].second;
        if (spot < 0 || spot >= 10 || at[static_cast<size_t>(spot)] >= 0) {
            spot = -1;
            for (int s2 = 0; s2 < 10 && spot < 0; ++s2)
                if (at[static_cast<size_t>(s2)] < 0) spot = s2;
        }
        if (spot >= 0) at[static_cast<size_t>(spot)] = static_cast<int>(j);
    }
    int pickedGarage = -1, pickedCar = -1;  // the car row's choice, as garage and car
    for (int k = 0, index = 0; static_cast<size_t>(k) < g_garageCards.size(); ++k)
        for (size_t j = 0; j < g_garageCards[static_cast<size_t>(k)].cars.size(); ++j)
            if (++index == g_garageCarIndex) pickedGarage = k, pickedCar = static_cast<int>(j);
    const float sw = (R.w - 32.f - 4 * 8.f) / 5.f, sh = 60.f;
    for (int spot = 0; spot < 10; ++spot) {
        const vhhub::Rect r{R.x + 16 + (spot % 5) * (sw + 8), R.y + 80 + (spot / 5) * (sh + 8), sw, sh};
        const int car = at[static_cast<size_t>(spot)];
        const bool usable = spot < g.spots;
        if (car >= 0) {
            const bool picked = pickedGarage == g_rdGarageSel && pickedCar == car;
            vhhub::softR(r, picked ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
            vhhub::softFrame(r, picked ? vhui::kMint : vhui::kLine, vhui::kRadControl);
            vhhub::T(vhui::clip(g.cars[static_cast<size_t>(car)].first, static_cast<size_t>(sw / 7.f)), r.x + 8, r.y + 24, 12.5f,
                     vhui::kText);
            hitRect(r, HIT_GARAGE_SPOT, g_rdGarageSel * 16 + car);
        } else if (usable) {
            vhhub::softR(r, 0x0E1723D8, vhui::kRadControl);
            vhhub::softFrame(r, vhhub::alpha(vhui::kLine, 0x80), vhui::kRadControl);
            vhhub::T("free", r.x + 8, r.y + 26, 12, vhui::kDimText);
        } else {
            vhhub::softR(r, 0x0A1019D8, vhui::kRadControl);
            vhhub::T("needs 10 spots", r.x + 8, r.y + 26, 10.5f, vhhub::alpha(vhui::kDimText, 0x90));
        }
        vhhub::T(std::to_string(spot + 1), r.x + 8, r.y + 6, 10.5f, vhui::kMuted);
    }
}

void rdDrawPage(int page) {
    if (page == MAIN && g_rdHomeDirty) rdRebuildHome();
    const float top = page == MAIN ? rdv::kTop + rdv::kChipBar : page == VEH_GARAGE_P ? rdv::kTop + kGarageBand : rdv::kTop;
    if (page == MAIN) rdDrawActiveChips();
    if (page == VEH_GARAGE_P) rdDrawGarageBand();
    const int cursor = rdClampCursor(page);
    g_rdLayout = rdBuildLayout(page, top);
    rdEnsureVisible(page, g_rdLayout, cursor);
    if (g_rdLayout.slots.empty()) {
        vhhub::T(page == MODS_BUILTIN_P ? "No built-in mod found in mods\\scripts." : "Nothing to show here right now.",
                 rdv::kViewX + 8, top + 8, 15, vhui::kMuted);
    }
    rdDrawCards(page, g_rdLayout, cursor);
    rdDrawContext(page, cursor);
}

// ---------------------------------------------------------------------------------------------------- input
int rdStep(const Page& pg, int cur, int dir) {
    const int n = static_cast<int>(pg.items.size());
    for (int k = 1; k <= n; ++k) {
        const int i = ((cur + dir * k) % n + n) % n;
        if (rdVisible(pg.items[static_cast<size_t>(i)])) return i;
    }
    return cur;
}
// NUM 4/6 on a row without a value: the row beside it in the other column.
int rdOtherColumn(int page, int cur) {
    if (g_rdLayout.page != page) return cur;
    const RdSlot* from = nullptr;
    for (const RdSlot& s : g_rdLayout.slots)
        if (s.item == cur) from = &s;
    if (!from) return cur;
    const float cy = from->y + from->h / 2;
    int best = cur;
    float bestD = 1e9f;
    for (const RdSlot& s : g_rdLayout.slots) {
        if (s.col == from->col) continue;
        const float d = std::fabs(s.y + s.h / 2 - cy);
        if (d < bestD) { bestD = d; best = s.item; }
    }
    return best;
}

void rdListInput(int page) {
    Page& pg = g_pages[static_cast<size_t>(page)];
    if (page == MAIN && g_rdHomeDirty) rdRebuildHome();
    const int n = static_cast<int>(pg.items.size());
    if (n == 0 || !rdAnyVisible(pg)) {
        (void)overlayTakeMouseWheel();
        for (Key k : {K_UP, K_DOWN, K_LEFT, K_RIGHT, K_SELECT, K_ALT, K_PIN}) take(k);
        return;
    }
    int& cur = g_cursor[static_cast<size_t>(page)];
    cur = rdClampCursor(page);
    if (take(K_UP)) cur = rdStep(pg, cur, -1);
    if (take(K_DOWN)) cur = rdStep(pg, cur, 1);
    int steps = wheelSteps();
    while (steps > 0) { const int next = rdStep(pg, cur, 1); if (next <= cur) break; cur = next; --steps; }
    while (steps < 0) { const int prev = rdStep(pg, cur, -1); if (prev >= cur) break; cur = prev; ++steps; }
    Item& it = pg.items[static_cast<size_t>(cur)];
    const Item& row = rdRowOf(it);
    const int direction = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
    if (take(K_PIN)) rdPinToggle(page, cur);
    if (!row.parts.empty()) {
        int& focus = rdFocusFor(page, cur, row);
        const int parts = static_cast<int>(row.parts.size());
        if (take(K_ALT)) focus = (focus + 1) % parts;
        if (direction) {
            const bool onValue = row.parts[static_cast<size_t>(focus)].kind == 1;
            if (onValue || rdFirstValue(row) >= 0) {
                rdActivatePart(page, cur, onValue ? focus : rdFirstValue(row), direction, false);
            } else {
                focus = (focus + direction + parts) % parts;  // buttons only: NUM 4/6 pick the button
            }
        }
        if (take(K_SELECT)) rdActivate(page, cur, 0, false);
        return;
    }
    take(K_ALT);
    const Item* leaf = rdLeaf(it);
    if (direction) {
        if (leaf && leaf->value && !leaf->options.empty()) {
            if (it.refPage >= 0) rdActivate(page, cur, direction, false);
            else if (!it.disabled) {
                const int count = static_cast<int>(it.options.size());
                *it.value = (*it.value + direction + count) % count;
                if (it.onChoice) it.onChoice(*it.value);
            }
        } else {
            cur = rdOtherColumn(page, cur);
        }
    }
    if (take(K_SELECT)) activateOption(page, cur);
}

// Mouse on a control of a merged row: arg = row * 16 + control; a value steps back on its left half.
void rdPartClick(int arg, float clickX, float boxX, float boxW) {
    const int page = g_stack.empty() ? MAIN : g_stack.back();
    const int index = arg / 16, part = arg % 16;
    if (page < 0 || static_cast<size_t>(page) >= g_pages.size()) return;
    auto& items = g_pages[static_cast<size_t>(page)].items;
    if (index < 0 || static_cast<size_t>(index) >= items.size()) return;
    g_cursor[static_cast<size_t>(page)] = index;
    const Item& row = rdRowOf(items[static_cast<size_t>(index)]);
    rdFocusFor(page, index, row) = part;
    if (static_cast<size_t>(part) >= row.parts.size()) return;
    const int direction = row.parts[static_cast<size_t>(part)].kind == 1 ? (clickX < boxX + boxW * 0.45f ? -1 : 1) : 0;
    rdActivatePart(page, index, part, direction, false);
}

// Right click on a row: pin it to Home or take it off.
bool g_rdRightWasDown = false;
void rdRightClick() {
    const bool down = keyDownRaw(VK_RBUTTON);
    const bool pressed = down && !g_rdRightWasDown;
    g_rdRightWasDown = down;
    if (!pressed || g_workspaceOpen || g_hubOpen || globalSearchShown()) return;
    float x = 0.f, y = 0.f;
    if (!overlayMousePosition(&x, &y)) return;
    const int page = g_stack.empty() ? MAIN : g_stack.back();
    for (auto it = g_hitRegions.rbegin(); it != g_hitRegions.rend(); ++it) {
        if (x < it->x || y < it->y || x > it->x + it->w || y > it->y + it->h) continue;
        if (it->kind == HIT_OPTION_SELECT || it->kind == HIT_OPTION) return rdPinToggle(page, it->arg);
        if (it->kind == HIT_PART) return rdPinToggle(page, it->arg / 16);
    }
}

// ---------------------------------------------------------------------------------------------------- search
std::vector<std::string> g_searchPaths;  // "GROUP > Tab" of each result (parallel to g_searchResults)
std::string rdPathOf(int page) {
    const int tab = rdNavTab(page);
    std::string path = g_groups.names[static_cast<size_t>(g_groups.groupOf(tab))] + "  \xE2\x80\xBA  " + pageTabLabel(tab);
    if (tab != page) path += "  \xE2\x80\xBA  " + g_pages[static_cast<size_t>(page)].title;
    return path;
}
void rdSearch(const std::string& query) {
    g_searchPaths.clear();
    std::vector<std::pair<int, int>> byDescription;
    std::vector<std::string> descPaths;
    auto add = [&](int page, int index, const std::string& shownLabel, const std::string& path) {
        const Item& leaf = g_pages[static_cast<size_t>(page)].items[static_cast<size_t>(index)];
        if (leaf.header) return;
        for (size_t k = 0; k < g_searchResults.size(); ++k)
            if (g_searchResults[k] == std::make_pair(page, index)) return;
        if (containsInsensitive(shownLabel, query) || containsInsensitive(leaf.label, query) || containsInsensitive(path, query)) {
            g_searchResults.push_back({page, index});
            g_searchPaths.push_back(path);
        } else if (containsInsensitive(leaf.description, query) ||
                   std::any_of(leaf.options.begin(), leaf.options.end(), [&](const std::string& o) { return containsInsensitive(o, query); })) {
            byDescription.push_back({page, index});
            descPaths.push_back(path);
        }
    };
    for (size_t p = 0; p < g_pages.size(); ++p) {
        const int page = static_cast<int>(p);
        if (page == MAIN || rdIsStorage(page) || (isWorkspacePage(page) && page != LOGGER_P && page != SIGNALS_P)) continue;
        const std::string path = rdPathOf(page);
        const auto& items = g_pages[p].items;
        for (size_t i = 0; i < items.size(); ++i) {
            const Item& it = items[i];
            if (it.header || rdMissing(it)) continue;
            if (!it.parts.empty()) {
                for (const RdPart& part : it.parts) {
                    if (part.kind == 3) continue;
                    const Item* t = rdPartTarget(part);
                    int tp = -1, ti = -1;
                    if (t && rdLocate(t, tp, ti)) add(tp, ti, it.label + " " + part.text, path + "  \xE2\x80\xBA  " + it.label);
                }
            } else if (it.refPage >= 0) {
                const Item* t = rdLeaf(it);
                int tp = -1, ti = -1;
                if (t && rdLocate(t, tp, ti)) add(tp, ti, it.label, path);
            } else {
                add(page, static_cast<int>(i), it.label, path);
            }
        }
    }
    // 0.8.3: a feature id from the wiki (vehicle.repair) finds its row
    for (const RdSpec& s : kRdSpecs) {
        if (!containsInsensitive(s.id, query)) continue;
        for (const RdTab& tb : g_rdTabs) {
            if (pageTabLabel(tb.page) != std::string(s.tab)) continue;
            const auto& items = g_pages[static_cast<size_t>(tb.page)].items;
            for (size_t i = 0; i < items.size(); ++i) {
                const Item& it = items[i];
                const std::string row = s.row;
                if (it.label == row) {
                    const Item* t = rdLeaf(it);
                    int tp = -1, ti = -1;
                    if (t && rdLocate(t, tp, ti)) add(tp, ti, it.label + "  " + s.id, rdPathOf(tb.page));
                }
                for (const RdPart& part : it.parts) {
                    if (part.kind == 3 || it.label + " \xE2\x80\xBA " + part.text != row) continue;
                    const Item* t = rdPartTarget(part);
                    int tp = -1, ti = -1;
                    if (t && rdLocate(t, tp, ti)) add(tp, ti, it.label + " " + part.text + "  " + s.id, rdPathOf(tb.page));
                }
            }
        }
    }
    g_searchResults.insert(g_searchResults.end(), byDescription.begin(), byDescription.end());
    g_searchPaths.insert(g_searchPaths.end(), descPaths.begin(), descPaths.end());
    if (g_searchResults.size() > 200) {
        g_searchResults.resize(200);
        g_searchPaths.resize(200);
    }
}

// ---------------------------------------------------------------------------------------------------- start-up check
// Writes into the log: rows that point at nothing, and storage rows that no tab shows (neither as a row, a control,
// a read-out button nor a known drop). Runs once, a few seconds after start (the Lua and port pages exist then).
bool g_rdChecked = false;
void rdCheckLayout() {
    if (g_rdChecked) return;
    g_rdChecked = true;
    std::set<std::pair<int, std::string>> shown;
    int rows = 0, missing = 0;
    std::string missingList;
    for (const RdTab& t : g_rdTabs) {
        for (const Item& it : g_pages[static_cast<size_t>(t.page)].items) {
            if (it.header) continue;
            ++rows;
            if (it.refPage >= 0) shown.insert({it.refPage, it.refLabel});
            for (const RdPart& p : it.parts) shown.insert({p.page, p.label});
            if (rdMissing(it)) {
                ++missing;
                missingList += " [" + t.name + ": " + it.label + "]";
            }
        }
        for (const RdLive& l : t.lives) shown.insert({l.page, l.label});
    }
    for (const auto& d : g_rdDrops) shown.insert(d);
    for (const Item& it : g_pages[CHANGELOG_P].items)  // the old Settings page's changelog rows: SETTINGS > About
        if (!it.header) shown.insert({SETTINGS_P, vhui::stripLab(it.label)});
    int unshown = 0;
    std::string unshownList;
    for (size_t p = 0; p < g_pages.size(); ++p) {
        if (!rdIsStorage(static_cast<int>(p))) continue;
        for (const Item& it : g_pages[p].items) {
            if (it.header) continue;
            const std::string label = vhui::stripLab(it.label);
            bool found = shown.count({static_cast<int>(p), label}) > 0;
            for (const auto& s : shown)  // rows with a live value in their label
                if (!found && s.first == static_cast<int>(p) && !s.second.empty() && label.rfind(s.second, 0) == 0) found = true;
            if (found) continue;
            ++unshown;
            unshownList += " [" + g_pages[p].title + ": " + label + "]";
        }
    }
    // Sub-pages whose rows the tabs show one by one, but that no tab, group or button opens as a whole (the Logger and
    // Signals workspaces, About): each of their rows must be in a tab too, or it would be lost.
    std::set<int> opened;
    for (const auto& g : g_groups.pages)
        for (int p : g) opened.insert(p);
    for (const RdTab& t : g_rdTabs)
        for (const Item& it : g_pages[static_cast<size_t>(t.page)].items) {
            if (it.page >= 0) opened.insert(it.page);
            for (const RdPart& p : it.parts)
                if (p.kind == 3) opened.insert(p.page);
        }
    std::set<int> partial;
    for (const auto& s : shown)
        if (!rdIsStorage(s.first) && !opened.count(s.first) && s.first != CHANGELOG_P) partial.insert(s.first);
    int subUnshown = 0;
    std::string subList;
    for (int p : partial)
        for (const Item& it : g_pages[static_cast<size_t>(p)].items) {
            if (it.header) continue;
            const std::string label = vhui::stripLab(it.label);
            bool found = shown.count({p, label}) > 0;
            for (const auto& s : shown)
                if (!found && s.first == p && !s.second.empty() && label.rfind(s.second, 0) == 0) found = true;
            if (found) continue;
            ++subUnshown;
            subList += " [" + g_pages[static_cast<size_t>(p)].title + ": " + label + "]";
        }
    logLine(("ViceMenu: menu layout: " + std::to_string(g_rdTabs.size()) + " tabs, " + std::to_string(rows) + " rows, " +
             std::to_string(missing) + " point at nothing" + missingList + "; " + std::to_string(unshown) +
             " storage rows not in a tab" + unshownList + "; " + std::to_string(partial.size()) + " sub-pages shown row by row, " +
             std::to_string(subUnshown) + " of their rows not in a tab" + subList)
                .c_str());
}
