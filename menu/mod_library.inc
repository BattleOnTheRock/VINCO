// ---------------------------------------------------------------------------------------------------- mod library
// MODS > Library (2026-12-22): every Lua mod in one list, drawn in the menu's content area like the catalogues.
//
//   left     what to show: all mods, switched on, favourites, problems; the categories; bundles as one row or every
//            part by itself; profiles; the check
//   middle   one row a mod: letters, name, one line about it, a mark only where it differs, favourite, switch
//   right    the chosen mod: what it is, what it needs, how it works, its first settings
//
// A row opens the mod: its overview, its pages with every control (switch, value, slider, key, action), its keys
// and its log. A bundle (Better Life) opens as areas with its parts; a part's settings sit beside the list.
//
// The library adds no way of its own to run anything: it switches mods with the host's setOn, runs a mod's rows with
// select and bindKey, and plays guides with the guide player - what MODS > Built-in and MODS > Lua scripts do.
// Those two pages stay; SETTINGS > Menu > Mod library puts them back as tabs. Index and texts: mod_index.h.
// Included at the end of menu.cpp. Untested in game on the day it was written.

namespace vhmodlib {
using vhhub::Rect;
using vhhub::softFrame;
using vhhub::softR;
using vhhub::T;
using vhhub::TC;

// Where the three columns lie: beside the menu's own column (classic), or over the whole width as the mod manager (mod_shelf.h).
float kX = vhui::kContentX, kY = vhui::kPanelY, kH = vhui::kPanelH, kNavW = 236.f, kMidW = 716.f;
constexpr float kGap = 16.f;
float kMidX = kX + kNavW + kGap, kRightX = kMidX + kMidW + kGap, kRightW = vhui::kContentX + vhui::kContentW - kRightX;
void setPlaces(bool shelf) {
    if (shelf) {
        kX = vhshelf::kLeftX, kY = vhshelf::kTop, kH = vhshelf::kH, kNavW = vhshelf::kLeftW, kMidW = vhshelf::kMidW;
        kMidX = vhshelf::kMidX, kRightX = vhshelf::kRightX, kRightW = vhshelf::kRightW;
    } else {
        kX = vhui::kContentX, kY = vhui::kPanelY, kH = vhui::kPanelH, kNavW = 236.f, kMidW = 716.f;
        kMidX = kX + kNavW + kGap, kRightX = kMidX + kMidW + kGap, kRightW = vhui::kContentX + vhui::kContentW - kRightX;
    }
}
constexpr float kStripH = 56.f, kFootH = 30.f, kRowH = 70.f, kRowPitch = 78.f;
constexpr int kRowsShown = 9;
constexpr float kCtlH = 46.f, kCtlPitch = 52.f, kHeadH = 38.f;

// ---- hit codes: HIT_MODLIB, arg = code * 4096 + index
enum Code {
    C_NONE, C_HOME_MOD, C_VIEW, C_CATEGORY, C_ORIGIN, C_SINGLE, C_SCREEN, C_SEARCH, C_SEARCH_CLEAR, C_ROW, C_ROW_SWITCH, C_ROW_STAR,
    C_SWITCH, C_OPEN, C_GUIDE, C_STAR, C_LABS, C_BACK, C_NAV, C_ITEM, C_ITEM_LEFT, C_ITEM_RIGHT, C_SLIDER, C_FOLD,
    C_PART, C_PART_SWITCH, C_SET, C_SET_APPLY, C_SET_SAVE, C_SET_DELETE, C_FINDING, C_TOOL, C_RESET, C_PAGE_BACK,
    C_MID_ROW, C_RIGHT_ROW, C_HOST, C_PROFILE_OVER, C_PROFILE_NAME, C_PROFILE_UNDO, C_MAY, C_NEEDED, C_SAFE_END,
    C_ORDER_ROW, C_ORDER_NUMBER, C_ORDER_UP, C_ORDER_DOWN, C_ORDER_LOAD, C_ORDER_NORMAL, C_PROFILE_ORDER,
    C_FOREIGN, C_FOREIGN_SWITCH, C_FOREIGN_LOOK, C_FOREIGN_ROW,  // lua/foreign_page.inc
    C_LINKS,  // lua/mod_links_page.inc
    C_SHELF  // the last one: C_SHELF + vhshelf::What, the mod manager (mod_shelf_page.inc)
};
void hit(const Rect& r, int code, int index = 0) { hitRect(r, HIT_MODLIB, code * 4096 + (index & 4095)); }

// ---------------------------------------------------------------------------------------------------- state
enum Screen { S_LIST, S_MOD, S_SETS, S_CHECK, S_ORDER, S_FOREIGN };
int g_screen = S_LIST;
int g_applied = -1;            // the tabs as they were last set (g_mode)
int g_view = vhmods::V_ALL, g_origin = vhmods::O_ANY;
std::string g_category;        // "" every category
std::string g_selKey;          // the chosen row, by its entry key (it stays chosen when the list is filtered)
int g_first = 0;               // first row on screen
std::vector<int> g_rows;       // the rows of the list: index into g_ix.entries

std::mutex g_searchLock;
std::string g_searchText;      // typed in onKey
std::atomic<bool> g_searchOn{false};
std::atomic<bool> g_orderTyping{false};  // a number is typed on the page of the order
std::string searchText() {
    std::lock_guard<std::mutex> lock(g_searchLock);
    return g_searchText;
}

// The mod that is open (S_MOD).
std::string g_modFolder;
int g_nav = 0;                 // its left column
int g_cur = 0;                 // the row under the cursor, middle column
int g_curRight = 0;            // and in the right column (a part's settings)
bool g_focusRight = false;
float g_midScroll = 0, g_rightScroll = 0;
std::string g_partSel;         // a bundle's chosen part
std::vector<int> g_trail;      // pages opened from a link, shown in place
int g_setSel = 0, g_findSel = 0;

vhmods::Library g_lib;
KeptFile g_libFile;
extern bool g_ixDirty;
extern std::string g_orderTyped;
// The mod manager or the page as it was: kept in the library's own file.
bool shelfOn() { return !g_lib.classic; }
int gridCols() { return shelfOn() && g_lib.grid ? vhshelf::kCols : 1; }
int rowsShown() { return !shelfOn() ? kRowsShown : g_lib.grid ? vhshelf::kCols * vhshelf::kGridRows : vhshelf::kRows; }
extern std::atomic<bool> g_orderDone;
std::string readSmall(const std::filesystem::path& path, size_t most = 512 * 1024) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (text.size() > most) text.resize(most);
    return text;
}
// False: another program holds the file, so nobody knows the favourites and sets in it. It is asked every frame, so it looks twice a second.
bool loadLibrary() {
    static ULONGLONG next = 0;
    if (g_libFile.known()) return true;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return false;
    next = now + 500;
    std::string text;
    if (!g_libFile.read(menuFile(L"VINCO_ModLibrary.ini"), [&text](std::string_view line) { (text += line) += '\n'; })) return false;
    g_lib = vhmods::parseLibrary(text);
    g_ixDirty = true;  // the marks in the list
    return true;
}
bool mayChangeLibrary() {  // false: the player was told; a change now would take away what the file holds
    if (loadLibrary()) return true;
    notify("Mod library: VINCO_ModLibrary.ini is in use by another program, so nothing is changed");
    return false;
}
bool saveLibrary() {  // false: the player was told
    if (g_libFile.write(menuFile(L"VINCO_ModLibrary.ini"), vhmods::writeLibrary(g_lib))) return true;
    notify("Mod library: VINCO_ModLibrary.ini could not be written");
    return false;
}

// ---------------------------------------------------------------------------------------------------- index
// A mod's files are read once and again when it was changed (its stamp): no file is read while the list is drawn.
struct Files {
    uint64_t stamp = ~0ull;
    std::string manifest, guide;
    vhmods::Bundle off;  // a bundle's parts as its main.lua lists them, for the time it is switched off
};
std::map<std::string, Files> g_files;
const Files& filesOf(const lh::Mod& m) {
    Files& f = g_files[m.folder];
    if (f.stamp == m.stamp) return f;
    f = {};
    f.stamp = m.stamp;
    const std::filesystem::path dir(m.dir);
    f.manifest = readSmall(dir / L"manifest.ini", 16 * 1024);
    f.guide = readSmall(dir / L"guide.txt", 32 * 1024);
    std::error_code ec;
    if (std::filesystem::is_directory(dir / L"parts", ec)) f.off = vhmods::parseBundleLua(readSmall(dir / L"main.lua"));
    return f;
}
std::vector<vhmods::Row> rowsOf(const lh::ModPage& page) {
    std::vector<vhmods::Row> rows;
    rows.reserve(page.rows.size());
    for (const lh::Item& it : page.rows) {
        vhmods::Row r;
        r.kind = static_cast<int>(it.kind);
        r.label = it.label, r.help = it.help, r.link = it.page;
        r.on = it.kind == lh::Item::TOGGLE && it.on && *it.on;
        r.part = !it.part.empty();
        rows.push_back(std::move(r));
    }
    return rows;
}
// The sections of a mod's page and which of its rows open the settings of a part. The page of a mod asks for them up to five times in
// every frame, and each time every row was copied with its help text. Kept until the mods are loaded again (the host's generation) or
// the page's rows change in kind, label or number: a mod may build its page anew at any time, and the generation stays as it is then.
struct Shape { uint64_t sum = 0; bool made = false; std::vector<vhmods::Group> groups; std::vector<uint8_t> settings; };
std::map<const lh::ModPage*, Shape> g_shapes;
uint32_t g_shapesGen = ~0u;
const Shape& shapeOf(const lh::ModPage& page) {
    if (g_shapesGen != g_lua.generation()) g_shapesGen = g_lua.generation(), g_shapes.clear();
    vhmods::ShapeSum sum;
    for (const lh::Item& it : page.rows) sum.row(static_cast<int>(it.kind), it.label);
    Shape& s = g_shapes[&page];
    if (s.made && s.sum == sum.value) return s;
    const std::vector<vhmods::Row> rows = rowsOf(page);
    s.sum = sum.value, s.made = true, s.groups = vhmods::groupsOf(rows);
    s.settings.assign(rows.size(), 0);
    for (size_t i = 0; i < rows.size(); ++i) s.settings[i] = vhmods::settingsLink(rows[i]);
    return s;
}
struct Index {
    std::vector<vhmods::Entry> entries;             // every mod, then (every part by itself) the parts of the bundles
    std::vector<size_t> mod;                        // entry -> the mod in the Lua host (a part: its bundle)
    std::map<std::string, vhmods::Bundle> bundles;  // folder -> its parts
    std::map<std::string, bool> live;               // folder -> read from the running mod's page
} g_ix;
bool g_ixDirty = true;
ULONGLONG g_ixAt = 0;
uint32_t g_ixGen = 0;
uint32_t g_ixBuilt = 0;  // counts the builds of the index: what is made from it is made once for each (findings)
size_t g_ixMods = ~size_t{0};

void readLinks();                                                      // lua/mod_links_page.inc
std::vector<std::pair<std::string, std::string>> linksLacking();       // (what runs, what it lacks), in names
bool searchHolds(const std::string& folder, const std::string& part);  // below: the search of crash_search.inc keeps this part off
void rebuildIndex() {
    loadLibrary();
    g_ix = {};
    auto& mods = g_lua.mods();
    for (size_t i = 0; i < mods.size(); ++i) {
        const lh::Mod& m = *mods[i];
        const Files& f = filesOf(m);
        vhmods::Source s;
        s.folder = m.folder, s.name = m.name, s.version = m.version, s.author = m.author, s.error = m.error;
        s.manifest = f.manifest, s.guide = f.guide;
        s.on = m.on, s.switchedOff = m.switchedOff, s.offByDefault = m.offByDefault;
        s.permsDeclared = m.permsDeclared, s.perms = m.outside ? m.wants : m.perms;
        s.outside = m.outside, s.waits = m.waits != lh::Mod::FOR_NOTHING, s.asks = m.outside && (m.waits == lh::Mod::FOR_ANSWER || m.fresh);
        vhmods::Entry e = vhmods::makeEntry(s, g_allowLibrarySpawn);
        vhmods::Bundle b;
        bool live = false;
        if (m.on && !m.pages.empty()) {
            b = vhmods::bundleOf(rowsOf(m.pages[0]));
            live = b.any();
        } else if (!m.on) b = f.off;
        if (b.any()) {
            e.bundle = true;
            e.parts = static_cast<int>(b.parts.size());
            e.partsOn = live ? b.partsOn() : 0;
            g_ix.bundles[m.folder] = std::move(b);
            g_ix.live[m.folder] = live;
        }
        e.favourite = g_lib.favourites.count(e.key) > 0;
        g_ix.entries.push_back(std::move(e));
        g_ix.mod.push_back(i);
    }
    readLinks();
    const size_t hosts = g_ix.entries.size();
    for (size_t k = 0; k < hosts; ++k) {  // the parts are always indexed: the export and the check name them
        const auto it = g_ix.bundles.find(g_ix.entries[k].folder);
        if (it == g_ix.bundles.end()) continue;
        const vhmods::Entry host = g_ix.entries[k];
        for (vhmods::Entry& p : vhmods::partEntries(host, it->second)) {
            p.favourite = g_lib.favourites.count(p.key) > 0;
            if (searchHolds(host.folder, p.name)) p.waits = true, p.error = "is switched off by the search for the mod that makes the game crash";
            g_ix.entries.push_back(std::move(p));
            g_ix.mod.push_back(g_ix.mod[k]);
        }
    }
    g_ixDirty = false;
    ++g_ixBuilt;
    g_ixAt = GetTickCount64();
    g_ixGen = g_lua.generation();
    g_ixMods = mods.size();
}
// Fresh enough for a frame: built again when a mod changed its pages, when something was switched, and four times a
// second while the library is on screen (a mod may switch its own parts).
void ensureIndex() {
    if (g_ixDirty || g_ixGen != g_lua.generation() || g_ixMods != g_lua.mods().size() || GetTickCount64() - g_ixAt >= 250)
        rebuildIndex();
}
// Rows of the list. Every part by itself: the bundle's own row gives way to its parts (unless it failed).
bool listed(const vhmods::Entry& e) {
    if (g_lib.single) return !(e.bundle && !e.failed);
    return !e.part;
}
int countView(int view) {
    int n = 0;
    for (const vhmods::Entry& e : g_ix.entries) n += listed(e) && vhmods::inView(e, view);
    return n;
}
int countCategory(const std::string& category) {
    int n = 0;
    for (const vhmods::Entry& e : g_ix.entries)
        n += listed(e) && vhmods::inView(e, g_view) && vhmods::inOrigin(e, g_origin) && (category.empty() || e.category == category);
    return n;
}
void rebuildRows() {
    g_rows.clear();
    for (int i : vhmods::filter(g_ix.entries, g_view, g_origin, g_category, searchText()))
        if (listed(g_ix.entries[static_cast<size_t>(i)])) g_rows.push_back(i);
    vhmods::sorted(g_ix.entries, g_lib.sort, g_rows);
}
int selectedRow() {
    for (size_t i = 0; i < g_rows.size(); ++i)
        if (g_ix.entries[static_cast<size_t>(g_rows[i])].key == g_selKey) return static_cast<int>(i);
    return -1;
}
const vhmods::Entry* selectedEntry() {
    const int row = selectedRow();
    return row < 0 ? nullptr : &g_ix.entries[static_cast<size_t>(g_rows[static_cast<size_t>(row)])];
}
int entryOfFolder(const std::string& folder) {
    for (size_t i = 0; i < g_ix.entries.size(); ++i)
        if (!g_ix.entries[i].part && g_ix.entries[i].folder == folder) return static_cast<int>(i);
    return -1;
}
size_t modOfFolder(const std::string& folder) {
    return modNumber(folder);
}

// ---------------------------------------------------------------------------------------------------- doing things
void switchMod(size_t i, bool want) {
    switchLuaMod(i, want);
    g_ixDirty = true;
}
// The rows drawn in this frame that can be used: a hit names one by its place in this table.
struct Target { size_t mod = 0, page = 0, item = 0; };
std::vector<Target> g_targets;
#include "lua/mod_own_rows.inc"
uint32_t g_targetGen = 0;
int target(size_t mod, size_t page, size_t item) {
    g_targets.push_back({mod, page, item});
    return static_cast<int>(g_targets.size()) - 1;
}
lh::Item* itemOf(const Target& t) {
    auto& mods = g_lua.mods();
    if (t.mod == kOwnRows) return g_own.shell.pages.empty() || t.item >= g_own.shell.pages[0].rows.size() ? nullptr : &g_own.shell.pages[0].rows[t.item];
    if (g_targetGen != g_lua.generation() || t.mod >= mods.size() || !mods[t.mod]->on) return nullptr;
    auto& pages = mods[t.mod]->pages;
    if (t.page >= pages.size() || t.item >= pages[t.page].rows.size()) return nullptr;
    return &pages[t.page].rows[t.item];
}
struct { bool on = false; Target t; float x = 0, w = 1; } g_drag;  // a slider held with the mouse
void openInPlace(int page);
void noteBundleChange(size_t mod, const std::vector<std::pair<std::string, bool>>& before);
std::vector<std::pair<std::string, bool>> partStates(size_t mod) {
    std::vector<std::pair<std::string, bool>> out;
    auto& mods = g_lua.mods();
    if (mod >= mods.size() || !mods[mod]->on || mods[mod]->pages.empty()) return out;
    const vhmods::Bundle b = vhmods::bundleOf(rowsOf(mods[mod]->pages[0]));
    for (const vhmods::Part& p : b.parts) out.push_back({p.name, p.on});
    return out;
}
// Uses a row: DIRECTION 0 runs or flips it, -1 / +1 steps its value (a switch: off / on); FRAC 0..1 puts a slider there.
void useItem(const Target& t, int direction, float frac = -1.f) {
    lh::Item* it = itemOf(t);
    if (!it) return;
    const uint32_t gen = g_lua.generation();
    switch (it->kind) {
        case lh::Item::TOGGLE: {
            if (!it->on) return;
            const bool want = direction == 0 ? !*it->on : direction > 0;
            if (want == *it->on) return;
            *it->on = want;
            if (t.mod == kOwnRows) return useOwnRow(t.item);
            g_lua.select(gen, t.mod, t.page, t.item);
            break;
        }
        case lh::Item::CHOICE:
        case lh::Item::SLIDER: {
            if (!it->value || it->options.empty()) return;
            const int n = static_cast<int>(it->options.size());
            int v = std::clamp(*it->value, 0, n - 1);
            if (frac >= 0.f) v = static_cast<int>(std::lround(std::clamp(frac, 0.f, 1.f) * static_cast<float>(n - 1)));
            else if (it->kind == lh::Item::CHOICE) v = (v + (direction ? direction : 1) + n) % n;
            else v = std::clamp(v + (direction ? direction : 1), 0, n - 1);
            if (v == *it->value) return;
            *it->value = v;
            g_lua.select(gen, t.mod, t.page, t.item);
            break;
        }
        case lh::Item::ACTION: {
            if (t.mod == kOwnRows) return useOwnRow(t.item);
            const auto before = t.page == 0 ? partStates(t.mod) : std::vector<std::pair<std::string, bool>>();
            g_lua.select(gen, t.mod, t.page, t.item);
            if (!before.empty()) noteBundleChange(t.mod, before);  // a bundle's quick start: say what it switched
            break;
        }
        case lh::Item::KEY:  // the next key is taken (onKey, tickLuaKeyCapture)
            g_luaKeyRow = {gen, t.mod, t.page, t.item};
            g_luaKeyGot = 0;
            g_luaKeyAsk = true;
            notify("Press the new key (Backspace: none, Esc: keep)");
            break;
        case lh::Item::LINK:
            openInPlace(it->page);
            break;
        default:
            return;
    }
    g_ixDirty = true;
}
void noteBundleChange(size_t mod, const std::vector<std::pair<std::string, bool>>& before) {
    const auto after = partStates(mod);
    std::string on, off;
    int nOn = 0, nOff = 0;
    for (const auto& [name, was] : before)
        for (const auto& [name2, now] : after)
            if (name == name2 && was != now) {
                std::string& list = now ? on : off;
                int& n = now ? nOn : nOff;
                if (++n <= 4) list += (list.empty() ? "" : ", ") + name;
            }
    if (!nOn && !nOff) return;
    if (nOn > 4) on += " and " + std::to_string(nOn - 4) + " more";
    if (nOff > 4) off += " and " + std::to_string(nOff - 4) + " more";
    notify((nOn ? "Switched on: " + on + ". " : std::string()) + (nOff ? "Switched off: " + off + "." : std::string()));
}
bool partAsksFirst(size_t mod, const std::string& name, bool on);
// A part of a bundle, by its name: WANT -1 flips it. A bundle that is off is switched on first.
void setPart(size_t mod, const std::string name, int want) {  // its own copy: a question builds the index anew, and the name may be from there
    auto& mods = g_lua.mods();
    if (mod >= mods.size()) return;
    if (!mods[mod]->on) {
        if (want == 0 || partAsksFirst(mod, name, true)) return;
        switchMod(mod, true);
        if (!mods[mod]->on) return;
        want = 1;
    }
    if (mods[mod]->pages.empty()) return;
    const vhmods::Bundle b = vhmods::bundleOf(rowsOf(mods[mod]->pages[0]));
    for (const vhmods::Part& p : b.parts) {
        if (p.name != name) continue;
        if (want >= 0 && (want == 1) == p.on || partAsksFirst(mod, name, !p.on)) return;
        g_targetGen = g_lua.generation();
        useItem({mod, 0, static_cast<size_t>(p.item)}, 0);
        return;
    }
}
void toggleFavourite(const std::string& key) {
    if (!mayChangeLibrary()) return;
    if (!g_lib.favourites.erase(key)) g_lib.favourites.insert(key);
    saveLibrary();
    g_ixDirty = true;
}
void playGuide(size_t mod) {
    auto& mods = g_lua.mods();
    if (mod >= mods.size()) return;
    if (vhguide::playMod(*mods[mod])) notify("Guide: close the menu (F4) to see it");
    else notify("This mod has no guide");
}
void openMod(const std::string& folder, const std::string& part = {}) {
    g_screen = S_MOD;
    g_modFolder = folder;
    g_nav = part.empty() ? 0 : 1;
    g_cur = g_curRight = 0;
    g_midScroll = g_rightScroll = 0;
    g_focusRight = false;
    g_partSel = part;
    g_trail.clear();
    g_searchOn = false;
}
void openInPlace(int page) {
    if (page < 0) return;
    g_trail.push_back(page);
    if (g_focusRight) g_curRight = 0, g_rightScroll = 0;
    else g_cur = 0, g_midScroll = 0;
}

// ---- sets and profiles
#include "lua/mod_set.inc"            // g_pendingSet, applyPendingSet, applyPendingProfile, undoProfile
#include "lua/mod_profile_shelf.inc"  // the profiles there are
#include "lua/mod_links_page.inc"     // what needs what: the card, the question before a switch
void saveCurrentAsSet() {
    if (!mayChangeLibrary()) return;
    if (g_lib.sets.size() >= vhmods::kMaxSets) return notify("Six sets are kept: delete one first");
    vhmods::SavedSet set;
    set.mods = vhmods::setOfNow(g_ix.entries);
    int on = 0;
    for (const auto& [folder, state] : set.mods) on += state;
    int number = 1;
    for (bool taken = true; taken; ) {
        taken = false;
        for (const vhmods::SavedSet& s : g_lib.sets)
            if (s.name.rfind("My set " + std::to_string(number) + " ", 0) == 0) taken = true;
        if (taken) ++number;
    }
    set.name = "My set " + std::to_string(number) + " (" + std::to_string(on) + (on == 1 ? " mod on)" : " mods on)");
    g_lib.sets.push_back(std::move(set));
    const bool saved = saveLibrary();
    shelfAnew();
    if (saved) notify("Saved as \"" + g_lib.sets.back().name + "\"");
}
int g_pendingDelete = -1;
void deletePendingSet() {
    const int i = std::exchange(g_pendingDelete, -1);
    if (!mayChangeLibrary()) return;
    if (i < 0 || static_cast<size_t>(i) >= g_lib.sets.size()) return notify("Choose one of your own sets on MODS > Library > Profiles first");
    const std::string name = g_lib.sets[static_cast<size_t>(i)].name;
    g_lib.sets.erase(g_lib.sets.begin() + i);
    const bool saved = saveLibrary();
    g_setSel = 0;
    shelfAnew();
    if (saved) notify("Set \"" + name + "\" deleted");
}

// ---- reset a mod: what it saved (store.json in its folder) is put aside, then it starts afresh
std::string g_pendingReset;
void resetPendingMod() {
    const std::string folder = std::exchange(g_pendingReset, {});
    const size_t i = modOfFolder(folder);
    auto& mods = g_lua.mods();
    if (folder.empty() || i >= mods.size()) return notify("Open a mod on MODS > Library first");
    const std::string name = mods[i]->name;
    const bool was = mods[i]->on;
    if (was) g_lua.setOn(i, false);
    liftLuaDim();
    const std::filesystem::path dir(mods[i]->dir), store = dir / L"store.json", kept = dir / L"store.before-reset.json";
    std::error_code ec;
    bool moved = false;
    filecore::settle(store);  // what the mod has just saved goes with it
    if (std::filesystem::exists(store, ec)) {
        std::filesystem::remove(kept, ec);
        ec.clear();
        std::filesystem::rename(store, kept, ec);
        moved = moved || !ec;
        if (!ec) filecore::forget(store);  // one that could not be written until now must not bring the values back
        if (ec) {
            if (was) g_lua.setOn(i, true);
            writeLuaChoices();
            g_ixDirty = true;
            return notify(name + ": its saved file could not be put aside - nothing was reset");
        }
    }
    ec.clear();
    if (std::filesystem::exists(dir / L"settings.json", ec)) {  // vh.settings: beside the store, and after it: "nothing was reset" has to be true
        std::filesystem::remove(dir / L"settings.before-reset.json", ec);
        ec.clear();
        std::filesystem::rename(dir / L"settings.json", dir / L"settings.before-reset.json", ec);
        moved = moved || !ec;
    }
    if (was) g_lua.setOn(i, true);
    writeLuaChoices();
    rebuildLuaModsPage();
    rebuildLuaPage();
    g_ixDirty = true;
    notify(name + (moved ? ": reset. The old values are kept as store.before-reset.json in its folder" : ": it had saved nothing"));
}

// ---- export and report
std::vector<vhmods::KeyUse> keyUses() {
    std::vector<vhmods::KeyUse> keys;
    for (const auto& m : g_lua.mods()) {
        if (!m->on) continue;
        for (const lh::ModPage& page : m->pages)
            for (const lh::Item& it : page.rows)
                if (it.kind == lh::Item::KEY && it.vk) keys.push_back({m->name, it.label, it.vk});
    }
    return keys;
}
std::string modsOnKey(int vk) { return vhmods::usesOn(keyUses(), vk); }  // for row_keys.inc, which stands before this file
// The same with the keys the player gave to rows of the menu (row_keys.inc): pressed with the menu closed they run beside a mod's key.
std::vector<vhmods::KeyUse> keyUsesWithRows() {
    std::vector<vhmods::KeyUse> keys = keyUses();
    for (const vhkeys::RowKey& k : vhkeys::g_keys)
        if (k.vk && k.when != 3) keys.push_back({"A key for a menu row", vhkeys::rowText(k) + (k.mods ? " (" + vhkeys::keyText(k.vk, k.mods) + ")" : ""), k.vk, k.mods});
    return keys;
}
struct Finding {
    int level = 0;       // 2 error, 1 warning, 0 note
    std::string title;   // the mod (or the key)
    std::string what;    // one fixed line
    std::string detail;  // the fixed explanation
    std::string folder;
    std::vector<std::string> lines;  // what the mod itself said
};
std::vector<Finding> findingsNow() {
    std::vector<Finding> out;
    if (g_modStart.safe != ModStart::NOT)
        out.push_back({1, "Safe start", g_modStart.safe == ModStart::CHOSEN ? "All mods stay off this time" : "Mods from others stay off this time",
                       g_modStart.safe == ModStart::CHOSEN ? "You chose a start without mods. At the next start they run again, or now with the button below." :
                       g_modStart.safe == ModStart::HELD ? "You held Backspace while the mods were loaded. At the next start they run again, or now with the button below."
                                                         : "The game ended twice within a minute after they had started. Switch off the one you suspect, then start the others with the button below.", {}, {}});
    if (vhfind::on())
        out.push_back({1, "Which mod crashes the game?", "A search is on: some mods stay off for now", "SETTINGS > About > Which mod crashes the game? says which step it is, and brings all of them back.", {}, {}});
    for (size_t i = 0; i < g_ix.entries.size(); ++i) {
        const vhmods::Entry& e = g_ix.entries[i];
        if (e.part) continue;
        if (e.asks) out.push_back({1, e.name, e.waits ? "It asks what it may do" : "It says something new about what it may do", "Its page \"What it may do\" lists what it wants and why. You decide about each point, and can change it later.", e.folder, {}});
        else if (e.waits && g_modStart.safe == ModStart::NOT && !g_lua.heldBack().count(e.folder)) out.push_back({1, e.name, "It has not started yet", "It is switched on and starts by itself as soon as this is over:", e.folder, {vhmods::scrubPaths(e.error)}});
        if (e.failed) {
            Finding f{2, e.name, "It is off because of an error", "It did not start. What it said:", e.folder, {}};
            f.lines.push_back(vhmods::scrubPaths(e.error));
            const lh::Mod& m = *g_lua.mods()[g_ix.mod[i]];
            for (size_t k = m.logTail.size() > 3 ? m.logTail.size() - 3 : 0; k < m.logTail.size(); ++k)
                f.lines.push_back(vhmods::scrubPaths(m.logTail[k]));
            out.push_back(std::move(f));
        }
    }
    for (const vhmods::Entry& e : g_ix.entries) {
        if (e.part || !e.needsLabs || !e.on) continue;
        if (e.bundle)
            out.push_back({0, e.name, "Some of its parts cannot bring people or cars",
                           "The bundle runs. Experimental spawning is off, so the parts that bring people or cars do without them; "
                           "everything else works. To let them, switch on SETTINGS > Labs > Enable experimental library spawning.", e.folder, {}});
        else
            out.push_back({1, e.name, "It cannot bring people or cars",
                           "It runs, but experimental spawning is off, so what it wants to bring is refused. Switch it on at "
                           "SETTINGS > Labs > Enable experimental library spawning, or leave the mod off.", e.folder, {}});
    }
    for (const auto& [who, lacks] : linksLacking())
        out.push_back({1, who, "What it cannot work without is off", "Its card in the library lists it and switches it on. Missing:", {}, {lacks}});
    for (const auto& clash : vhmods::keyClashes(keyUsesWithRows())) {
        Finding f{1, keyLabel(clash.first.vk), "This key is used twice",
                  "Both run when you press it. Give one of them another key on its Keys page.", {}, {}};
        f.lines.push_back(clash.first.mod + " > " + clash.first.label);
        f.lines.push_back(clash.second.mod + " > " + clash.second.label);
        for (const vhmods::Entry& e : g_ix.entries)
            if (!e.part && e.name == clash.first.mod) f.folder = e.folder;
        out.push_back(std::move(f));
    }
    for (const vhmods::Entry& e : g_ix.entries)
        if (!e.part && e.outside && !e.permsDeclared && !e.perms.empty())
            out.push_back({0, e.name, "It does not say what it uses",
                           "Its manifest has no \"permissions\" line, as older mods. The menu has read in its files what it wants, and it gets "
                           "only what you allow; nothing is wrong with it by itself.", e.folder, {}});
    return out;
}
// The list above is asked for by every list of the library, several times a frame (the number beside "Check", the check itself, keys
// and clicks). It is made from the index, so it is made once for each build of the index: four times a second, not with every frame.
std::vector<Finding> findings() {
    static std::vector<Finding> kept;
    static uint32_t of = ~0u;
    static int safe = -1;
    if (of != g_ixBuilt || safe != static_cast<int>(g_modStart.safe)) kept = findingsNow(), of = g_ixBuilt, safe = static_cast<int>(g_modStart.safe);
    return kept;
}
void exportList() {
    const bool ok = filecore::writeSoon(menuFile(L"VINCO_Mods.json"), vhmods::exportJson(g_ix.entries, vhcompat::kVersion));
    notify(ok ? "The list of mods was written to VINCO_Mods.json beside the menu" : "Could not write VINCO_Mods.json");
}
std::string orderReport();  // lua/mod_order_page.inc
void writeReport() {
    std::string text = "VINCO mod report\n";
    int on = 0, all = 0;
    for (const vhmods::Entry& e : g_ix.entries)
        if (!e.part) ++all, on += e.on;
    text += std::to_string(all) + " mods, " + std::to_string(on) + " switched on. Experimental spawning: " +
            (g_allowLibrarySpawn ? "on" : "off") + ".\n\n";
    const auto found = findings();
    text += found.empty() ? "Nothing to report.\n" : "";
    for (const Finding& f : found) {
        text += std::string(f.level == 2 ? "[error] " : f.level == 1 ? "[warning] " : "[note] ") + f.title + ": " + f.what + "\n  " + f.detail + "\n";
        for (const std::string& line : f.lines) text += "    " + line + "\n";
    }
    text += orderReport();
    text += "\nMods\n";
    for (size_t i = 0; i < g_ix.entries.size(); ++i) {
        const vhmods::Entry& e = g_ix.entries[i];
        if (e.part) continue;
        text += "  " + e.name + " " + e.version + "  [" + (e.failed ? "error" : e.waits ? "waits" : e.on ? "on" : "off") + "]  " + e.folder +
                (e.bundle ? "  parts on: " + std::to_string(e.partsOn) + " of " + std::to_string(e.parts) : "") + "\n";
        if (e.outside) {
            const lh::Mod& m = *g_lua.mods()[g_ix.mod[i]];
            text += "      wants: " + vhmods::joined(m.wants) + "; not allowed: " + vhmods::joined(deniedNow(m)) + "\n";
        }
        if (e.waits) text += "      " + vhmods::scrubPaths(e.error) + "\n";
        if (e.on || e.failed)
            for (const std::string& line : g_lua.mods()[g_ix.mod[i]]->logTail) text += "      " + vhmods::scrubPaths(line) + "\n";
    }
    const bool ok = filecore::writeSoon(menuFile(L"VINCO_ModReport.txt"), text);
    notify(ok ? "The report was written to VINCO_ModReport.txt beside the menu" : "Could not write VINCO_ModReport.txt");
}

// ---------------------------------------------------------------------------------------------------- the tab
// The rows of the page itself are the questions the library asks before it changes much at once: the menu's own
// dialog asks them (and the search finds them).
enum { ROW_APPLY_SET, ROW_DELETE_SET, ROW_RESET_MOD, ROW_RELOAD, ROW_EXPORT, ROW_REPORT, ROW_SAVE_SET, ROW_APPLY_PROFILE, ROW_UNDO_PROFILE, ROW_SAVE_PROFILE,
       ROW_OVER_PROFILE, ROW_RENAME_PROFILE, ROW_DELETE_PROFILE, ROW_SAFE_END, ROW_ORDER_LOAD, ROW_ORDER_NORMAL, ROW_FOREIGN_ON };
void loadInOrder();
void normalOrder();
std::string g_foreignAsk;  // the plugin the question is about (lua/foreign_page.inc)
bool searchOn() {  // crash_search.inc: the mods are not as the player has them just now
    if (vhfind::on()) notify("First end the search for the mod that crashes the game: SETTINGS > About");
    return vhfind::on();
}
void buildPage() {
    std::vector<MenuRow> rows;
    MenuRow apply = buttonFor("Apply a set of mods", [] { if (!searchOn()) applyPendingSet(); }).explain(
                           "MODS > Library > Profiles: switches the mods on and off as the chosen set says. Asks first and says what changes.");
    apply.held.question = "Apply this set?";
    rows.push_back(std::move(apply));
    MenuRow del = buttonFor("Delete a saved set of mods", [] { deletePendingSet(); }).explain(
                         "MODS > Library > Profiles: deletes one of your own sets. No mod is switched by it.");
    del.held.question = "Delete this set?";
    del.held.red = true;
    rows.push_back(std::move(del));
    MenuRow reset = buttonFor("Reset a mod", [] { resetPendingMod(); }).explain(
                           "MODS > Library, a mod's overview: puts aside everything the mod saved and starts it afresh. The old file "
                           "stays in its folder as store.before-reset.json.");
    reset.held.question = "Reset this mod?";
    reset.held.red = true;
    rows.push_back(std::move(reset));
    rows.push_back(buttonFor("Reload all mods", [] { g_luaReload = true; notify("The mods are loaded again"); }).explain(
                             "Loads every mod again without a restart, as Reload Lua mods does. What the mods saved is kept."));
    rows.push_back(buttonFor("Write the list of mods to a file", [] { ensureIndex(); exportList(); }).explain(
                             "Writes VINCO_Mods.json beside the menu: every mod with its state, category and parts, for other "
                             "tools. No path of this computer is in it."));
    rows.push_back(buttonFor("Write a mod report", [] { ensureIndex(); writeReport(); }).explain(
                             "Writes VINCO_ModReport.txt beside the menu: what is on, what failed and why, and each mod's last log "
                             "lines. No path of this computer is in it, so it can go into a bug report as it is."));
    rows.push_back(buttonFor("Save the switched-on mods as a set", [] { if (!searchOn()) ensureIndex(), saveCurrentAsSet(); }).explain(
                             "Keeps which mods are on now as one of up to six sets of your own (VINCO_ModLibrary.ini). A profile keeps their settings as well."));
    MenuRow use = buttonFor("Use a mod profile", [] { if (!searchOn()) applyPendingProfile(); }).explain(
                         "MODS > Library > Profiles: mods, parts and settings in one step, without a restart. Asks first and says what changes.");
    use.held.question = "Use this profile?";
    rows.push_back(std::move(use));
    rows.push_back(buttonFor("Undo the last mod profile", [] { if (!searchOn()) undoProfile(); }).explain(
                             "Your mods, their parts and settings as they were before the last profile or set. Pressed again it goes forward again."));
    rows.push_back(buttonFor("Save my mods as a profile", [] { if (!searchOn()) ensureIndex(), shelf(), saveProfileOfNow(); }).explain(
                             "Keeps which mods and parts are on, and their settings, as a file in VINCO_ModProfiles beside the menu. Keys and what you reached in a mod are not in it."));
    MenuRow over = buttonFor("Save my mods over a profile", [] { if (!searchOn()) replacePendingProfile(); }).explain(
                          "MODS > Library > Profiles: one of your own profiles gets your mods as they are now.");
    over.held.question = "Save over this profile?";
    rows.push_back(std::move(over));
    rows.push_back(buttonFor("Rename a mod profile", [] { renamePendingProfile(); }).explain("MODS > Library > Profiles: type a new name for one of your own."));
    MenuRow gone = buttonFor("Delete a mod profile", [] { deletePendingProfile(); }).explain(
                          "MODS > Library > Profiles: deletes the file of one of your own profiles. No mod is switched by it.");
    gone.held.question = "Delete this profile?";
    gone.held.red = true;
    rows.push_back(std::move(gone));
    rows.push_back(buttonFor("Start mods from others after a safe start", [] {
        if (g_modStart.safe == ModStart::NOT) return notify("This was no safe start: they run already");
        endSafeStart(), vhforeign::endSafe();
    }).explain("After two starts that ended in a crash, or with Backspace held while the game loads, mods from others stay off once. This starts them now."));
    rows.push_back(buttonFor("Load the mods again in their order", [] { loadInOrder(); }).explain(
                             "MODS > Library > Order of loading: loads every mod again, number 1 first, without a restart. What the mods saved is kept."));
    MenuRow normal = buttonFor("Back to the normal order of loading", [] { normalOrder(); }).explain(
                            "MODS > Library > Order of loading: your mods are loaded by the names of their folders again, from the next loading on.");
    normal.held.question = "Back to the normal order? The numbers you gave your mods are gone then.";
    rows.push_back(std::move(normal));
    MenuRow foreign = buttonFor("Switch on a plugin made for another loader", [] {
        if (const std::string id = std::exchange(g_foreignAsk, {}); !id.empty()) {
            if (!vhforeign::switchOn(id)) notify("The mods folder is being looked through. Try again in a moment");
        }
        else notify("Choose one in MODS > Library > Made for other loaders first");
    }).explain("MODS > Library > Made for other loaders: the plugins among them. Each stays off until you switch that file on, and asks again when the file has changed.");
    foreign.held.question = "Switch on this plugin?";
    foreign.held.red = true;
    rows.push_back(std::move(foreign));
    replacePageItems(MODS_LIBRARY_P, std::move(rows));
}
void ask(int row, const std::string& question) {
    auto& rows = g_book.sheets[MODS_LIBRARY_P].rows;
    if (row < 0 || static_cast<size_t>(row) >= rows.size()) return;
    if (!question.empty()) rows[static_cast<size_t>(row)].held.question = question;
    activateOption(MODS_LIBRARY_P, row);
}
bool shown(int page) { return page == MODS_LIBRARY_P; }
// Guides and notes of the mods name the page they were written for. With the library on, that page is the library.
std::string pathNow(std::string text) {
    static const std::string kNames[2] = {"MODS > Library", "MODS > Built-in"};  // new, classic: a text may name either
    const std::string &kNew = kNames[g_mode != 0], &kOld = kNames[g_mode == 0];
    for (size_t at = text.find(kOld); at != std::string::npos; at = text.find(kOld, at + kNew.size())) text.replace(at, kOld.size(), kNew);
    return text;
}
// New: one tab, the library; the two older pages are its sub-pages. Classic: the two older pages as tabs.
void applyTabs() {
    g_mode = std::clamp(g_mode, 0, 1);
    const int group = g_groups.groupOf(MODS_P) ? g_groups.groupOf(MODS_P) : g_groups.groupOf(MODS_LIBRARY_P);
    if (group <= 0) return;
    g_groups.pages[static_cast<size_t>(group)] = g_mode == 0 ? std::vector<int>{MODS_LIBRARY_P} : std::vector<int>{MODS_BUILTIN_P, MODS_P};
    g_groups.lastPage[static_cast<size_t>(group)] = 0;
    g_applied = g_mode;
    if (g_book.way.empty()) return;
    const int page = g_book.way.back();
    if (g_mode == 1 && page == MODS_LIBRARY_P) selectMenuPage(MODS_BUILTIN_P);
    else if (g_mode == 0 && (page == MODS_BUILTIN_P || page == MODS_P)) selectMenuPage(MODS_LIBRARY_P);
}
// Every frame the menu is drawn: the tabs follow the switch (also when a saved setting was put back), a mod's own
// page opens in the library, and the search field lets go when the library is not on screen.
void everyFrame(int page) {
    if (g_applied != g_mode) applyTabs();
    if (g_mode == 0 && page == LUA_P && g_luaMod < g_lua.mods().size() && g_lua.mods()[g_luaMod]->on) {
        const std::string folder = g_lua.mods()[g_luaMod]->folder;
        const int to = static_cast<int>(g_luaPage);
        selectMenuPage(MODS_LIBRARY_P);
        openMod(folder);
        if (to > 0) g_nav = -1, g_trail.push_back(to);  // the page it asked for, in place
    }
    if (g_book.way.empty() || g_book.way.back() != MODS_LIBRARY_P || g_screen != S_ORDER) g_orderTyping = false;
    if (g_book.way.empty() || g_book.way.back() != MODS_LIBRARY_P) {
        g_searchOn = false;
        if (g_screen == S_CHECK) g_screen = S_LIST;  // next time the library opens with its list
    }
}
// In onKey: typing a number on the page of the order. A key that is still held from before (NUM 5 opens the field) types nothing.
bool orderKey(DWORD vk, bool again) {
    if (!g_orderTyping.load() || vk == VK_F4) return false;
    std::lock_guard<std::mutex> lock(g_searchLock);
    const bool pad = vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9;
    if (pad || (vk >= '0' && vk <= '9')) {
        if (!again && g_orderTyped.size() < 4) g_orderTyped.push_back(static_cast<char>('0' + vk - (pad ? VK_NUMPAD0 : '0')));
        return true;
    }
    if (vk == VK_BACK && !g_orderTyped.empty()) g_orderTyped.pop_back();
    if (vk == VK_RETURN || vk == VK_ESCAPE) g_orderDone = vk == VK_RETURN, g_orderTyping = false;
    return vk == VK_BACK || vk == VK_RETURN || vk == VK_ESCAPE;
}
// In onKey: typing into the list's search field.
bool searchKey(DWORD vk, BYTE scanCode) {
    if (!g_searchOn.load() || vk == VK_F4) return false;
    std::lock_guard<std::mutex> lock(g_searchLock);
    std::string& text = g_searchText;
    if (vk == VK_BACK) { popUtf8(text); return true; }
    if (vk == VK_RETURN) { g_searchOn = false; return true; }
    if (vk == VK_ESCAPE) { text.clear(); g_searchOn = false; return true; }
    if (const std::string marked = vhmenukeys::typedLetter(vhmenukeys::latin(typedUtf8(vk, scanCode))); !marked.empty()) {
        if (text.size() + marked.size() <= 40) text += marked;
        return true;
    }
    const bool letter = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9');
    if (text.size() >= 40) return letter || vk == VK_SPACE;
    if (letter) { text.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(vk)))); return true; }
    if (vk == VK_SPACE) { text.push_back(' '); return true; }
    if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) { text.push_back('-'); return true; }
    return false;
}
void startSearch() {
    g_screen = S_LIST;
    g_searchOn = true;
}

// ---------------------------------------------------------------------------------------------------- drawing bits
// A text put together from pieces: each piece in the chosen language (lang.h), the names of mods as they are.
std::string say(const std::string& english) { return vhlang::tr(english); }
vhlang::Shown fit(const std::string& english, float w, float px) { return vhui::cutTo(english, px, w); }
vhlang::Shown fit(const vhlang::Shown& shown, float w, float px) { return vhui::cutTo(shown, px, w); }
// The translated text in lines of at most W pixels; more than MOST lines: the last one ends with " ...".
std::vector<vhlang::Shown> wrap(const std::string& s, float w, float px, size_t most) { return vhhub::wrapTo(s, px, w, most); }
uint32_t categoryColour(const std::string& category) {
    if (category == "Bundles") return vhui::kMint;
    if (category == "Life") return 0xF07AB8FF;
    if (category == "Driving") return vhui::kBlue;
    if (category == "Jobs") return vhui::kAmber;
    if (category == "World") return vhui::kGreen;
    if (category == "Displays") return 0x48D6F0FF;
    if (category == "Tools") return 0xC69CF5FF;
    return vhui::kMuted;
}
void tile(float x, float y, float size, const vhmods::Entry& e) {
    const uint32_t c = categoryColour(e.category);
    softR({x, y, size, size}, vhhub::alpha(c, 0x2E), vhui::kRadCard);
    TC(vhmods::letters(e.name), x + size / 2, y, size, size * 0.36f, c, 1);
}
uint32_t markColour(vhmods::Mark m) {
    return m == vhmods::M_ERROR ? vhui::kRed : m == vhmods::M_BUNDLE ? vhui::kMint : m == vhmods::M_CONFIRMED ? vhui::kGreen : vhui::kAmber;
}
// A chip that ends at XR; returns where it starts.
// A chip's text: in capitals, in the chosen language (the tables have the capital form as its own line).
std::string caps(const std::string& english) { return vhlang::tr(vhui::upper(english)); }
float chipW(const std::string& label) { return vhui::textW(label, 11, true) + 22.f; }
template <class Text> float chipAs(float xr, float y, float h, uint32_t c, const Text& label) {
    const float w = vhui::textW(label, 11, true) + 22.f;
    vhui::chipAt(xr - w, y, h, c, label);
    return xr - w;
}
float chipLeft(float xr, float y, float h, uint32_t c, const std::string& text) { return chipAs(xr, y, h, c, caps(text)); }
// The favourite mark: a small ribbon, filled when it is one.
void ribbon(float x, float y, bool on) {
    const uint32_t c = on ? vhui::kMint : vhui::kDimText;
    vhhub::R(x, y, 12, on ? 11.f : 1.f, c);
    if (!on) {
        vhhub::R(x, y + 1, 1, 10, c);
        vhhub::R(x + 11, y + 1, 1, 10, c);
    }
    for (int i = 0; i < 5; ++i) {
        const float w = on ? static_cast<float>(5 - i) + 1 : 1.f;
        vhhub::R(x + (on ? 0.f : static_cast<float>(i)), y + 11 + i, w, 1, c);
        vhhub::R(x + 12 - (on ? w : static_cast<float>(i) + 1), y + 11 + i, w, 1, c);
    }
}
bool mouseRef(float& x, float& y) {
    float fx = 0, fy = 0;
    if (!overlayMousePosition(&fx, &fy)) return false;
    x = fx * vhhub::kRefW, y = fy * vhhub::kRefH;
    return true;
}
bool mouseIn(const Rect& r) {
    float x = 0, y = 0;
    return mouseRef(x, y) && x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
void column(const Rect& r) { shelfOn() ? vhshelf::panel(r) : softR(r, vhui::kCard, vhui::kRadCard); }
void scrollBar(const Rect& area, float offset, float total) {
    if (total <= area.h + 1) return;
    const float knob = std::max(28.f, area.h * area.h / total);
    const float top = area.y + (area.h - knob) * offset / (total - area.h);
    softR({area.x + area.w - 5, area.y, 3, area.h}, vhui::kTrack, 2);
    softR({area.x + area.w - 5, top, 3, knob}, vhui::kBlue, 2);
}

// The left column: captions and entries.
struct NavItem {
    std::string label, count;
    int code = C_NONE, index = 0;  // C_NONE: a caption
    bool active = false;
    uint32_t tone = 0;             // the count's colour (0: quiet)
};
void drawNav(const std::vector<NavItem>& items) {
    const Rect c{kX, kY, kNavW, kH};
    column(c);
    int heads = 0, entries = 0;
    for (const NavItem& n : items) (n.code == C_NONE ? heads : entries)++;
    const float pitch = entries ? std::min(38.f, (c.h - 24.f - heads * 30.f) / entries) : 38.f;
    float y = c.y + 12;
    for (const NavItem& n : items) {
        if (n.code == C_NONE) {
            vhui::kicker(n.label, c.x + 20, y + 10);
            y += 30;
            continue;
        }
        const Rect r{c.x + 8, y, c.w - 16, pitch - 4};
        if (n.active) {
            softR(r, vhui::kSelected, vhui::kRadControl);
            softR({r.x, r.y + 6, 3, r.h - 12}, vhui::kMint, 1);
        } else if (mouseIn(r)) softR(r, vhui::kCardAlt, vhui::kRadControl);
        TC(fit(n.label, r.w - (n.count.empty() ? 24.f : 62.f), 13.5f), r.x + 14, r.y, r.h, 13.5f, n.active ? vhui::kText : vhui::kSoft);
        if (!n.count.empty()) TC(n.count, r.x + r.w - 12, r.y, r.h, 12.5f, n.tone ? n.tone : vhui::kDimText, 2);
        hit(r, n.code, n.index);
        y += pitch;
    }
}

// ---------------------------------------------------------------------------------------------------- controls
// A mod's row with its control, as the mod's page has it. Returns the row's height.
struct Slot { float y = 0, h = 0; int target = -1; int part = -1; int fold = -1; };
std::set<std::pair<size_t, size_t>> g_statusPages;  // pages with read-outs on screen: asked afresh twice a second
float noteHeight(const std::string& text, float w) { return static_cast<float>(wrap(text, w - 28, 12.5f, 8).size()) * 18.f + 14.f; }
float itemHeight(const lh::Item& it, float w) {
    if (it.kind == lh::Item::SECTION) return kHeadH;
    if (it.kind == lh::Item::INFO) return noteHeight(it.label, w);
    return kCtlPitch;
}
std::string valueText(const lh::Item& it) {
    if (!it.value || it.options.empty()) return {};
    return it.options[static_cast<size_t>(std::clamp(*it.value, 0, static_cast<int>(it.options.size()) - 1))];
}
void drawItem(const lh::Item& it, const Rect& r, int ti, bool focused, int clickCode) {
    if (it.kind == lh::Item::INFO) {
        float y = r.y + 6;
        for (const auto& line : wrap(it.label, r.w - 28, 12.5f, 8)) {
            T(line, r.x + 14, y, 12.5f, vhui::kMuted);
            y += 18;
        }
        return;
    }
    const Rect row{r.x, r.y, r.w, kCtlH};
    softR(row, focused ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
    if (focused) softFrame(row, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadControl);
    const float xr = row.x + row.w - 14;
    float labelW = row.w - 40;
    hit(row, clickCode, ti);  // the row itself: put the cursor on it
    switch (it.kind) {
        case lh::Item::TOGGLE:
            vhhub::switchGraphic(xr, row.y + row.h / 2, it.on && *it.on);
            hit({xr - 70, row.y, 84, row.h}, C_ITEM, ti);
            labelW = row.w - 110;
            break;
        case lh::Item::CHOICE: {
            const Rect c{xr - 250, row.y + 6, 250, row.h - 12};
            softR(c, vhui::kTrack, vhui::kRadControl);
            TC("\xE2\x80\xB9", c.x + 12, c.y, c.h, 18, vhui::kMuted);
            TC("\xE2\x80\xBA", c.x + c.w - 12, c.y, c.h, 18, vhui::kMuted, 2);
            if (it.value && static_cast<size_t>(*it.value) < it.colours.size()) {  // a colour of vh.settings: seen, not only named
                softR({c.x + 34, c.y + c.h / 2 - 9, 18, 18}, it.colours[static_cast<size_t>(*it.value)], vhui::kRadSmall);
                vhui::TCin(valueText(it), c.x + c.w / 2 + 12, c.y, c.h, 13, c.w - 110, vhui::kText);
            } else
                vhui::TCin(valueText(it), c.x + c.w / 2, c.y, c.h, 13, c.w - 60, vhui::kText);  // a little smaller before it is cut
            hit({c.x, c.y, c.w * 0.45f, c.h}, C_ITEM_LEFT, ti);
            hit({c.x + c.w * 0.45f, c.y, c.w * 0.55f, c.h}, C_ITEM_RIGHT, ti);
            labelW = row.w - 290;
            break;
        }
        case lh::Item::SLIDER: {
            const int n = static_cast<int>(it.options.size());
            const float f = n > 1 && it.value ? static_cast<float>(std::clamp(*it.value, 0, n - 1)) / static_cast<float>(n - 1) : 0.f;
            const Rect track{xr - 250, row.y + row.h / 2 - 3, 170, 6};
            softR(track, vhui::kTrack, 3);
            softR({track.x, track.y, track.w * f, track.h}, vhui::kMint, 3);
            softR({track.x + track.w * f - 7, track.y - 5, 14, 16}, vhui::kText, 7);
            vhui::TCin(valueText(it), xr, row.y, row.h, 13, 70, vhui::kText, 2);
            // the slider's hit carries where its track is: index = target, the track is found again from the slot
            hit({track.x - 10, row.y, track.w + 20, row.h}, C_SLIDER, ti);
            labelW = row.w - 290;
            break;
        }
        case lh::Item::ACTION: {
            const Rect b{xr - 96, row.y + 7, 96, row.h - 14};
            vhui::button(b, "RUN", focused ? vhui::kPrimary : vhui::kOutline, 12);
            hit(b, C_ITEM, ti);
            labelW = row.w - 140;
            break;
        }
        case lh::Item::KEY: {
            const Target& t = g_targets[static_cast<size_t>(ti)];
            const bool asks = g_luaKeyAsk.load() && g_luaKeyRow.gen == g_lua.generation() && g_luaKeyRow.mod == t.mod &&
                              g_luaKeyRow.page == t.page && g_luaKeyRow.item == t.item;
            const std::string cap = asks ? "PRESS A KEY" : it.vk ? keyLabel(it.vk) : "NO KEY";
            const float w = std::max(96.f, vhui::textW(cap, 12, true) + 28);
            const Rect b{xr - w, row.y + 7, w, row.h - 14};
            softR(b, asks ? vhhub::alpha(vhui::kAmber, 0x30) : vhui::kTrack, vhui::kRadControl);
            softFrame(b, asks ? vhui::kAmber : vhui::kLine, vhui::kRadControl);
            TC(cap, b.x + b.w / 2, b.y, b.h, 12, asks ? vhui::kAmber : vhui::kText, 1);
            hit(b, C_ITEM, ti);
            labelW = row.w - w - 44;
            break;
        }
        case lh::Item::LINK:
            TC("\xE2\x80\xBA", xr, row.y, row.h, 20, vhui::kMuted, 2);
            hit(row, C_ITEM, ti);
            break;
        case lh::Item::STATUS: {
            const std::string text = it.text ? *it.text : std::string();
            TC(fit(text, row.w * 0.55f, 13), xr, row.y, row.h, 13, vhui::kSoft, 2);
            labelW = row.w * 0.42f;
            break;
        }
        default:
            break;
    }
    TC(fit(it.label, labelW, 14), row.x + 14, row.y, row.h, 14, vhui::kText);
}
// What a list of rows is made of: a mod's row, a heading (with its fold), or a part of a bundle.
struct Line {
    int kind = 0;           // 0 a mod's row, 1 a heading, 2 a part, 3 a text
    size_t page = 0, item = 0;
    std::string text, sub;  // heading or text
    std::string foldKey;    // a heading that folds: "folder|title"
    bool closed = false;
    int part = -1;
};
struct Laid {
    std::vector<Slot> slots;   // one a line
    float total = 0;
    Rect area{};
    float sliderX = 0, sliderW = 1;
};
bool foldClosed(const std::string& folder, const std::string& title, bool quiet) {
    loadLibrary();
    const auto it = g_lib.folds.find(folder + "|" + title);
    return it == g_lib.folds.end() ? quiet : it->second;
}
// The rows of one page of a mod, under their headings; a quiet heading (for testers, advanced) starts closed.
void pageLines(const lh::Mod& m, size_t page, std::vector<Line>& out, const std::vector<int>* only = nullptr) {
    if (page >= m.pages.size()) return;
    for (const vhmods::Group& g : shapeOf(m.pages[page]).groups) {
        if (only && g.header >= 0 && std::find(only->begin(), only->end(), g.header) == only->end()) continue;
        if (only && g.header < 0) continue;
        bool closed = false;
        if (g.header >= 0) {
            Line head;
            head.kind = 1, head.text = g.title, head.foldKey = m.folder + "|" + g.title;
            head.closed = closed = foldClosed(m.folder, g.title, g.quiet);
            head.sub = std::to_string(g.rows.size());
            out.push_back(std::move(head));
        }
        if (closed) continue;
        for (int i : g.rows) {
            Line line;
            line.page = page, line.item = static_cast<size_t>(i);
            out.push_back(std::move(line));
        }
    }
}
std::vector<std::string> g_foldKeys;  // the folds drawn in this frame (a hit names one by its place)
Laid drawLines(const lh::Mod& m, size_t mod, const std::vector<Line>& lines, const vhmods::Bundle* bundle, const Rect& area, float& scroll,
               int cursor, bool focus, int rowCode) {
    Laid laid;
    laid.area = area;
    const float w = area.w - 12;
    float total = 0;
    std::vector<float> heights;
    for (const Line& line : lines) {
        float h = kCtlPitch;
        if (line.kind == 1) h = kHeadH;
        else if (line.kind == 2) h = 64.f;
        else if (line.kind == 3) h = noteHeight(line.text, w);
        else if (line.page < m.pages.size() && line.item < m.pages[line.page].rows.size()) h = itemHeight(m.pages[line.page].rows[line.item], w);
        heights.push_back(h);
        total += h;
    }
    laid.total = total;
    scroll = std::clamp(scroll, 0.f, std::max(0.f, total - area.h));
    if (focus && cursor >= 0 && static_cast<size_t>(cursor) < lines.size()) {  // keep the cursor's row on screen
        float top = 0;
        for (int i = 0; i < cursor; ++i) top += heights[static_cast<size_t>(i)];
        const float bottom = top + heights[static_cast<size_t>(cursor)];
        if (top < scroll) scroll = top;
        if (bottom > scroll + area.h) scroll = bottom - area.h;
    }
    float y = area.y - scroll;
    for (size_t i = 0; i < lines.size(); ++i) {
        const Line& line = lines[i];
        const float h = heights[i];
        Slot slot;
        slot.y = y, slot.h = h;
        const bool visible = y >= area.y - 0.5f && y + h <= area.y + area.h + 0.5f;  // rows are never drawn half
        const bool focused = focus && static_cast<int>(i) == cursor;
        if (line.kind == 1) {
            if (visible) {
                const std::string mark = line.foldKey.empty() ? std::string() : line.closed ? line.sub + "  \xE2\x96\xB8" : std::string("\xE2\x96\xBE");
                TC(vhui::cutTo(vhlang::Shown{vhui::upper(say(line.text))}, 11.5f, w - 12 - (mark.empty() ? 0.f : vhui::textW(mark, 12) + 12)), area.x + 6, y + 8, h - 12, 11.5f, vhui::kDimText);
                if (!line.foldKey.empty()) {
                    slot.fold = static_cast<int>(g_foldKeys.size());
                    g_foldKeys.push_back(line.foldKey + "\n" + (line.closed ? "1" : "0"));
                    TC(mark, area.x + w - 6, y + 8, h - 12, 12, focused ? vhui::kMint : vhui::kDimText, 2);
                    hit({area.x, y + 4, w, h - 6}, C_FOLD, slot.fold);
                }
                if (focused) softFrame({area.x, y + 4, w, h - 6}, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadControl);
            }
        } else if (line.kind == 2 && bundle && line.part >= 0 && static_cast<size_t>(line.part) < bundle->parts.size()) {
            const vhmods::Part& p = bundle->parts[static_cast<size_t>(line.part)];
            slot.part = line.part;
            if (visible) {
                const Rect r{area.x, y, w, h - 6};
                const bool chosen = p.name == g_partSel;
                softR(r, focused || chosen ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
                if (focused) softFrame(r, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadControl);
                else if (chosen) softR({r.x, r.y + 8, 3, r.h - 16}, vhui::kMint, 1);
                T(fit(p.name, r.w - 120, 14.5f), r.x + 16, r.y + 9, 14.5f, vhui::kText);
                T(fit(p.about, r.w - 110, 12), r.x + 16, r.y + 32, 12, vhui::kMuted);
                vhhub::switchGraphic(r.x + r.w - 14, r.y + r.h / 2, p.on, m.on);
                hit(r, C_PART, line.part);
                hit({r.x + r.w - 84, r.y, 84, r.h}, C_PART_SWITCH, line.part);
            }
        } else if (line.kind == 3) {
            if (visible) {
                float ty = y + 6;
                for (const auto& text : wrap(line.text, w - 28, 12.5f, 8)) {
                    T(text, area.x + 14, ty, 12.5f, vhui::kMuted);
                    ty += 18;
                }
            }
        } else if (line.page < m.pages.size() && line.item < m.pages[line.page].rows.size()) {
            const lh::Item& it = m.pages[line.page].rows[line.item];
            slot.target = target(mod, line.page, line.item);
            if (it.kind == lh::Item::STATUS) g_statusPages.insert({mod, line.page});
            if (visible) {
                drawItem(it, {area.x, y, w, h}, slot.target, focused, rowCode);
                if (it.kind == lh::Item::SLIDER) laid.sliderX = area.x + w - 14 - 250, laid.sliderW = 170;
            }
        }
        laid.slots.push_back(slot);
        y += h;
    }
    scrollBar({area.x, area.y, area.w, area.h}, scroll, total);
    return laid;
}
bool selectable(const std::vector<Line>& lines, const lh::Mod& m, int i) {
    if (i < 0 || static_cast<size_t>(i) >= lines.size()) return false;
    const Line& line = lines[static_cast<size_t>(i)];
    if (line.kind == 1) return !line.foldKey.empty();
    if (line.kind == 2) return true;
    if (line.kind == 3) return false;
    if (line.page >= m.pages.size() || line.item >= m.pages[line.page].rows.size()) return false;
    const lh::Item::Kind k = m.pages[line.page].rows[line.item].kind;
    return k != lh::Item::INFO && k != lh::Item::SECTION;
}
int stepLine(const std::vector<Line>& lines, const lh::Mod& m, int cur, int dir) {
    for (int i = cur + dir; i >= 0 && static_cast<size_t>(i) < lines.size(); i += dir)
        if (selectable(lines, m, i)) return i;
    return cur;
}
int clampLine(const std::vector<Line>& lines, const lh::Mod& m, int cur) {
    cur = std::clamp(cur, 0, std::max(0, static_cast<int>(lines.size()) - 1));
    if (selectable(lines, m, cur)) return cur;
    const int down = stepLine(lines, m, cur, 1);
    return down != cur ? down : stepLine(lines, m, cur, -1);
}

// "waits for ...", "needs ...": in the log and in messages the name of the mod stands in front, here it is a sentence of its own.
std::string whyInWords(const vhmods::Entry& e) {
    std::string text = vhmods::scrubPaths(e.error);
    if (!text.empty() && text[0] >= 'a' && text[0] <= 'z' && e.waits) text = "It " + text;
    return text;
}
// What the player can do about a mod that waits: say what it may do, switch on what it needs. Returns the height it took.
std::vector<size_t> neededOff(const lh::Mod& m) {  // mods that are there, switched off, and wanted by this one
    std::vector<size_t> out;
    for (const vhmods::Need& need : m.links.needs)
        for (size_t i = 0; i < g_lua.mods().size(); ++i)
            if (const lh::Mod& other = *g_lua.mods()[i]; other.links.id == need.id && other.switchedOff) out.push_back(i);
    return out;
}
float waitButtons(const vhmods::Entry& e, float x, float y) {
    const size_t mi = modOfFolder(e.folder);
    if (mi >= g_lua.mods().size() || e.part) return 0;
    if (e.asks) {
        const Rect b{x, y, 300, 38};
        vhui::button(b, "WHAT IT MAY DO  \xE2\x80\xBA", vhui::kPrimary, 12);
        hit(b, C_MAY);
        return 52;
    }
    if (!e.waits || neededOff(*g_lua.mods()[mi]).empty()) return 0;
    const Rect b{x, y, 300, 38};
    vhui::button(b, "SWITCH ON WHAT IT NEEDS", vhui::kPrimary, 12);
    hit(b, C_NEEDED);
    return 52;
}

// ---------------------------------------------------------------------------------------------------- the list
std::vector<NavItem> listNav() {
    std::vector<NavItem> nav;
    // Its own line at the top, whatever list is open (2026-12-29: it was only found under "Check and tools", where two of its keys were noted).
    if (entryOfFolder("better-life") >= 0) nav.push_back({"Better Life", "", C_HOME_MOD, 0, false});
    nav.push_back({"Library"});
    static const char* const kViews[] = {"All mods", "Switched on", "Favourites", "Problems", "Off"};
    for (int v = 0; v < vhmods::kViewCount; ++v) {
        const int n = countView(v);
        if (v == vhmods::V_PROBLEMS && n == 0 && g_view != v) continue;
        nav.push_back({kViews[v], std::to_string(n), C_VIEW, v, g_screen == S_LIST && g_view == v,
                       v == vhmods::V_PROBLEMS && n ? vhui::kAmber : 0u});
    }
    nav.push_back({"Categories"});
    nav.push_back({"Every category", std::to_string(countCategory({})), C_CATEGORY, 0, g_screen == S_LIST && g_category.empty()});
    for (int c = 0; c < vhmods::kCategoryCount; ++c) {
        const int n = countCategory(vhmods::kCategories[c].name);
        if (n == 0 && g_category != vhmods::kCategories[c].name) continue;
        nav.push_back({vhmods::kCategories[c].name, std::to_string(n), C_CATEGORY, c + 1,
                       g_screen == S_LIST && g_category == vhmods::kCategories[c].name});
    }
    if (g_lib.classic) nav.push_back({"New look", "", C_SHELF + vhshelf::W_LOOK, 0, false});
    nav.push_back({"Bundles"});
    nav.push_back({"As one mod", "", C_SINGLE, 0, !g_lib.single});
    nav.push_back({"Every part by itself", "", C_SINGLE, 1, g_lib.single});
    nav.push_back({"More"});
    nav.push_back({"Order of loading", "", C_SCREEN, S_ORDER, g_screen == S_ORDER});
    nav.push_back({"Profiles", "", C_SCREEN, S_SETS, g_screen == S_SETS});
    const size_t foreign = vhforeign::list().size();
    nav.push_back({"Made for other loaders", foreign ? std::to_string(foreign) : std::string(), C_SCREEN, S_FOREIGN, g_screen == S_FOREIGN});
    int worst = 0;
    const auto found = findings();
    for (const Finding& f : found) worst = std::max(worst, f.level);
    nav.push_back({"Check and tools", found.empty() ? std::string() : std::to_string(found.size()), C_SCREEN, S_CHECK, g_screen == S_CHECK,
                   worst == 2 ? vhui::kRed : worst == 1 ? vhui::kAmber : 0u});
    return nav;
}
void drawStateChips(const vhmods::Entry& e, float x, float y) {
    const std::string state = e.failed ? "Error" : e.waits ? "Waits" : e.on ? "Running" : "Off";
    const uint32_t c = e.failed ? vhui::kRed : e.waits ? vhui::kAmber : e.on ? vhui::kGreen : vhui::kMuted;
    vhui::chipAt(x, y, 24, c, caps(state));
    x += chipW(caps(state)) + 8;
    const vhmods::Mark mark = vhmods::markOf(e);
    if (mark != vhmods::M_NONE && mark != vhmods::M_ERROR && mark != vhmods::M_WAITS) {
        vhui::chipAt(x, y, 24, markColour(mark), caps(vhmods::markText(mark)));
        x += chipW(caps(vhmods::markText(mark))) + 8;
    }
    if (e.maturity == "testing") vhui::chipAt(x, y, 24, vhui::kDimText, caps("In testing"));
}
void drawListStrip() {
    const Rect s{kMidX, kY, 216, 40};
    const bool on = g_searchOn.load();
    const std::string text = searchText();
    softR(s, on ? vhui::kSelected : vhui::kCard, vhui::kRadControl);
    softFrame(s, on ? vhui::kMint : vhui::kLine, vhui::kRadControl);
    if (text.empty() && !on) TC("Search mods  (NUM /)", s.x + 16, s.y, s.h, 13.5f, vhui::kDimText);
    else TC(vhui::typedText(text, 13.5f, s.w - 16 - 36 - 6, on && caretOn()), s.x + 16, s.y, s.h, 13.5f, vhui::kText);
    hit(s, C_SEARCH);
    if (!text.empty()) {
        const Rect x{s.x + s.w - 36, s.y + 6, 28, 28};
        TC("X", x.x + x.w / 2, x.y, x.h, 12, vhui::kMuted, 1);
        hit(x, C_SEARCH_CLEAR);
    }
    static const char* const kOrigins[] = {"All", "Built-in", "From others"};
    float cx = s.x + s.w + 12;
    for (int o = 0; o < vhmods::kOriginCount; ++o) {
        const std::string label = caps(kOrigins[o]);
        const float w = vhui::textW(label, 11.5f, true) + 26;
        const Rect r{cx, kY + 4, w, 32};
        const bool chosen = g_origin == o;
        softR(r, chosen ? vhui::kMint : vhui::kCard, 16);
        if (!chosen) softFrame(r, vhui::kLine, 16);
        TC(label, r.x + r.w / 2, r.y, r.h, 11.5f, chosen ? vhui::kInk : vhui::kSoft, 1);
        hit(r, C_ORIGIN, o);
        cx += w + 8;
    }
    const std::string count = std::to_string(g_rows.size()) + (g_lib.single ? (g_rows.size() == 1 ? " mod or part" : " mods and parts") : (g_rows.size() == 1 ? " mod" : " mods"));
    const std::string label = caps("Order");
    const float bw = vhui::textW(label, 11.5f, true) + 30;
    const Rect order{kMidX + kMidW - 12 - bw, kY + 2, bw, 36};
    vhui::button(order, "ORDER", vhui::kOutline, 11.5f);
    hit(order, C_SCREEN, S_ORDER);
    TC(fit(count, order.x - 10 - cx, 12.5f), order.x - 10, kY, 40, 12.5f, vhui::kMuted, 2);
}
void drawListRows() {
    const int n = static_cast<int>(g_rows.size());
    int sel = selectedRow();
    if (sel < 0 && n > 0) {
        sel = 0;
        g_selKey = g_ix.entries[static_cast<size_t>(g_rows[0])].key;
    }
    g_first = std::clamp(g_first, 0, std::max(0, n - kRowsShown));
    const float top = kY + kStripH, w = kMidW - 12;
    for (int slot = 0; slot < kRowsShown && g_first + slot < n; ++slot) {
        const int row = g_first + slot;
        const vhmods::Entry& e = g_ix.entries[static_cast<size_t>(g_rows[static_cast<size_t>(row)])];
        const Rect r{kMidX, top + slot * kRowPitch, w, kRowH};
        const bool chosen = row == sel;
        softR(r, chosen ? vhui::kSelected : mouseIn(r) ? vhui::kCardAlt : vhui::kCard, vhui::kRadCard);
        if (chosen) softFrame(r, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadCard);
        tile(r.x + 12, r.y + 12, 46, e);
        const float xr = r.x + r.w - 16;
        float right = xr - 64;  // left of the switch
        ribbon(right - 12, r.y + r.h / 2 - 8, e.favourite);
        const Rect star{right - 22, r.y + 14, 32, r.h - 28};
        right -= 34;
        const vhmods::Mark mark = vhmods::markOf(e);
        if (e.part) right = chipAs(right, r.y + 23, 24, vhui::kDimText, vhui::cutTo(caps(e.hostName), 11, 130, true)) - 8;
        else if (mark != vhmods::M_NONE) right = chipLeft(right, r.y + 23, 24, markColour(mark), vhmods::markText(mark)) - 8;
        if (e.bundle && e.parts && !e.failed) {
            const std::string count = std::to_string(e.partsOn) + " of " + std::to_string(e.parts) + " parts on";
            TC(count, right, r.y, r.h, 12.5f, e.partsOn ? vhui::kSoft : vhui::kDimText, 2);
            right -= vhui::textW(count, 12.5f) + 14;
        }
        const float textW = right - (r.x + 72) - 8;
        T(fit(e.name, textW, 15.5f), r.x + 72, r.y + 13, 15.5f, vhui::kText);
        T(fit(e.failed ? "Off: " + vhmods::scrubPaths(e.error) : e.summary, textW, 12.5f), r.x + 72, r.y + 40, 12.5f, e.failed ? vhui::kRed : vhui::kMuted);
        vhhub::switchGraphic(xr, r.y + r.h / 2, e.on || e.waits);
        hit(r, C_ROW, row);
        hit(star, C_ROW_STAR, row);
        hit({xr - 60, r.y, 76, r.h}, C_ROW_SWITCH, row);
    }
    scrollBar({kMidX, top, kMidW, kRowsShown * kRowPitch - (kRowPitch - kRowH)}, static_cast<float>(g_first) * kRowPitch, static_cast<float>(n) * kRowPitch);
    if (n == 0) {
        const bool loaded = !g_lua.mods().empty();
        T(loaded ? "NO MOD MATCHES" : "NO MODS YET", kMidX + 20, top + 24, 18, vhui::kAmber);
        const std::string why = !loaded ? (g_luaLoaded ? "No mod was found in mods\\scripts. The mods that come with VINC\xC3\x98 belong there, each in its own "
                                                         "folder. Copy them from the release again, then use Reload all mods."
                                                       : "The mods start once you are in the game: a few seconds after a save has loaded they are listed here.")
                                : "Clear the search, or choose All mods and Every category on the left.";
        float y = top + 58;
        for (const auto& line : wrap(why, kMidW - 40, 14, 4)) {
            T(line, kMidX + 20, y, 14, vhui::kMuted);
            y += 22;
        }
    }
    TC("IN TESTING: no mod is confirmed in the game yet. A row only carries a mark where it differs.", kMidX + 4, kY + kH - kFootH + 4, kFootH - 4, 12, vhui::kDimText);
}
// What a chosen mod waits for, needs and can do, its parts and first settings, from Y down to BOTTOM.
void drawDetailBody(const vhmods::Entry& e, size_t mi, float x, float y, float w, float bottom) {
    y = drawLinkCard(linkId(e), x, y, w, y + (bottom - y) * 0.62f);
    y += waitButtons(e, x, y);
    if (e.failed || e.waits) {
        const auto lines = wrap(whyInWords(e), w - 28, 12.5f, 5);
        const Rect box{x, y, w, 40 + static_cast<float>(lines.size()) * 18};
        softR(box, vhhub::alpha(e.waits ? vhui::kAmber : vhui::kRed, 0x22), vhui::kRadControl);
        vhui::kicker(e.waits ? "What it waits for" : "Why it is off", box.x + 14, box.y + 10, e.waits ? vhui::kAmber : vhui::kRed);
        float ty = box.y + 30;
        for (const auto& text : lines) {
            T(text, box.x + 14, ty, 12.5f, vhui::kSoft);
            ty += 18;
        }
        y += box.h + 14;
    }
    if (!e.needs.empty() && y + 90 < bottom) {
        std::vector<vhlang::Shown> lines;
        for (const std::string& need : e.needs)
            for (const auto& text : wrap(need, w - 28, 12.5f, 2)) lines.push_back(text);
        const Rect box{x, y, w, 40 + static_cast<float>(lines.size()) * 18 + (e.needsLabs ? 44 : 0)};
        softR(box, vhhub::alpha(vhui::kAmber, 0x1E), vhui::kRadControl);
        vhui::kicker("Needs", box.x + 14, box.y + 10, vhui::kAmber);
        float ty = box.y + 30;
        for (const auto& text : lines) {
            T(text, box.x + 14, ty, 12.5f, vhui::kSoft);
            ty += 18;
        }
        if (e.needsLabs) {
            const Rect b{box.x + 14, ty + 6, 190, 30};
            vhui::button(b, "OPEN LABS  \xE2\x80\xBA", vhui::kLocked, 11.5f);
            hit(b, C_LABS);
        }
        y += box.h + 14;
    }
    if (!e.how.empty() && y + 30 + static_cast<float>(e.how.size()) * 22 < bottom) {
        vhui::kicker("How it works", x, y);
        y += 24;
        for (const std::string& how : e.how) {
            softR({x + 2, y + 7, 5, 5}, vhui::kMint, 2);
            T(fit(how, w - 20, 13), x + 18, y, 13, vhui::kSoft);
            y += 24;
        }
        y += 10;
    }
    auto& mods = g_lua.mods();
    if (e.bundle && !e.part) {  // its areas, with what is on
        const auto it = g_ix.bundles.find(e.folder);
        if (it != g_ix.bundles.end() && y + 60 < bottom) {
            vhui::kicker("Parts", x, y);
            TC(std::to_string(e.partsOn) + " of " + std::to_string(e.parts) + " on", x + w, y - 4, 20, 12, vhui::kMuted, 2);
            y += 26;
            for (const vhmods::Area& area : it->second.areas) {
                if (y + 34 > bottom) break;
                int on = 0;
                for (int p : area.parts) on += it->second.parts[static_cast<size_t>(p)].on;
                const Rect r{x, y, w, 30};
                softR(r, vhui::kCardAlt, vhui::kRadControl);
                TC(fit(area.name, w - 120, 13), r.x + 14, r.y, r.h, 13, vhui::kText);
                TC(std::to_string(on) + " / " + std::to_string(area.parts.size()), r.x + r.w - 14, r.y, r.h, 12.5f, on ? vhui::kMint : vhui::kDimText, 2);
                y += 34;
            }
            if (!e.on && y + 24 < bottom) T("Switch it on to choose its parts.", x, y + 4, 12.5f, vhui::kDimText);
        }
    } else if (!e.part && e.on && mi < mods.size() && !mods[mi]->pages.empty() && y + 80 < bottom) {  // its first settings
        const lh::Mod& m = *mods[mi];
        std::vector<Line> lines;
        for (size_t i = 0; i < m.pages[0].rows.size() && lines.size() < 5; ++i) {
            const lh::Item::Kind k = m.pages[0].rows[i].kind;
            if (k != lh::Item::TOGGLE && k != lh::Item::CHOICE && k != lh::Item::SLIDER) continue;
            Line line;
            line.page = 0, line.item = i;
            lines.push_back(std::move(line));
        }
        if (!lines.empty()) {
            vhui::kicker("Quick settings", x, y);
            y += 24;
            const size_t fits = static_cast<size_t>(std::max(0.f, (bottom - y - 30) / kCtlPitch));
            if (lines.size() > fits) lines.resize(fits);
            float none = 0;
            const Laid laid = drawLines(m, mi, lines, nullptr, {x, y, w + 12, static_cast<float>(lines.size()) * kCtlPitch}, none, -1, false, C_NONE);
            if (laid.sliderW > 1) g_drag.x = laid.sliderX, g_drag.w = laid.sliderW;
            y += static_cast<float>(lines.size()) * kCtlPitch;
        }
    }
    if (e.part && mi < mods.size()) {  // a part: its first settings, as far as they fit
        const lh::Mod& m = *mods[mi];
        const auto bi = g_ix.bundles.find(e.folder);
        const vhmods::Part* part = nullptr;
        if (bi != g_ix.bundles.end())
            for (const vhmods::Part& p : bi->second.parts)
                if (p.name == e.name) part = &p;
        std::vector<Line> lines;
        if (part && m.on && part->on && !part->pages.empty()) {
            const size_t page = static_cast<size_t>(part->pages[0]);
            for (size_t i = 0; page < m.pages.size() && i < m.pages[page].rows.size() && lines.size() < 7; ++i) {
                const lh::Item::Kind k = m.pages[page].rows[i].kind;
                if (k != lh::Item::TOGGLE && k != lh::Item::CHOICE && k != lh::Item::SLIDER && k != lh::Item::STATUS) continue;
                Line line;
                line.page = page, line.item = i;
                lines.push_back(std::move(line));
            }
        }
        if (!lines.empty()) {
            vhui::kicker("Its first settings", x, y);
            y += 24;
            const size_t fits = static_cast<size_t>(std::max(0.f, (bottom - y - 40) / kCtlPitch));
            if (lines.size() > fits) lines.resize(fits);
            float none = 0;
            const Laid laid = drawLines(m, mi, lines, nullptr, {x, y, w + 12, static_cast<float>(lines.size()) * kCtlPitch}, none, -1, false, C_NONE);
            if (laid.sliderW > 1) g_drag.x = laid.sliderX, g_drag.w = laid.sliderW;
            y += static_cast<float>(lines.size()) * kCtlPitch + 8;
            T("All of them: OPEN BUNDLE.", x, y, 12.5f, vhui::kDimText);
        } else {
            for (const auto& text : wrap(!m.on ? "Its bundle is off. Switching this part on switches the bundle on first."
                                                : !e.on ? "Its settings show here once it is switched on. They are kept while it is off."
                                                        : "This part has no settings: it is on or off.", w, 13, 3)) {
                T(text, x, y, 13, vhui::kDimText);
                y += 20;
            }
        }
    }
    if (!e.part && e.permsDeclared && !e.perms.empty()) {
        std::string perms;
        for (const std::string& p : e.perms) perms += (perms.empty() ? "" : ", ") + p;
        T(fit("May use: " + perms, w, 12), x, bottom - 14, 12, vhui::kDimText);
    }
}

// The right column of the list: the chosen mod.
void drawDetail() {
    const Rect c{kRightX, kY, kRightW, kH};
    column(c);
    const vhmods::Entry* ep = selectedEntry();
    const float x = c.x + 22, w = c.w - 44;
    if (!ep) {
        T("Nothing chosen", x, c.y + 24, 20, vhui::kText);
        T("Choose a mod in the list.", x, c.y + 56, 13, vhui::kMuted);
        return;
    }
    const vhmods::Entry& e = *ep;
    const size_t mi = modOfFolder(e.folder);
    tile(x, c.y + 22, 60, e);
    T(fit(e.name, w - 76, 21), x + 76, c.y + 22, 21, vhui::kText);
    std::string facts = e.part ? say("Part of") + " " + e.hostName
                               : (e.version.empty() ? std::string() : e.version + "  \xC2\xB7  ") + (e.author.empty() ? say("unknown author") : e.author);
    facts += "  \xC2\xB7  " + say(e.category);
    T(fit(vhlang::Shown{facts}, w - 76, 12.5f), x + 76, c.y + 56, 12.5f, vhui::kMuted);
    float y = c.y + 100;
    drawStateChips(e, x, y);
    y += 40;
    for (const auto& text : wrap(e.summary.empty() ? "This mod says nothing about itself." : e.summary, w, 14, 3)) {
        T(text, x, y, 14, vhui::kSoft);
        y += 22;
    }
    y += 12;
    // the actions
    const float bw = (w - 16) / 3;
    const Rect b1{x, y, bw, 42}, b2{x + bw + 8, y, bw, 42}, b3{x + 2 * (bw + 8), y, bw, 42};
    vhui::button(b1, e.on || e.waits ? "SWITCH OFF" : "SWITCH ON", e.on || e.waits ? vhui::kOutline : vhui::kPrimary, 12.5f);
    hit(b1, C_SWITCH);
    vhui::button(b2, e.part ? "OPEN BUNDLE  \xE2\x80\xBA" : "OPEN  \xE2\x80\xBA", e.on && !e.part ? vhui::kPrimary : vhui::kOutline, 12.5f);
    hit(b2, C_OPEN);
    if (e.hasGuide) {
        vhui::button(b3, "GUIDE", vhui::kOutline, 12.5f);
        hit(b3, C_GUIDE);
    } else {
        vhui::button(b3, e.favourite ? "FAVOURITE: YES" : "FAVOURITE", vhui::kQuiet, 12);
        hit(b3, C_STAR);
    }
    y += 58;
    drawDetailBody(e, mi, x, y, w, c.y + c.h - 16);
}
#include "mod_shelf_page.inc"

// ---------------------------------------------------------------------------------------------------- sets, check
#include "lua/mod_profile_draw.inc"  // drawSets
#include "lua/mod_order_page.inc"    // drawOrder
#include "lua/foreign_page.inc"      // drawForeign, tickForeign
void drawCheck() {
    const auto found = findings();
    g_findSel = std::clamp(g_findSel, 0, std::max(0, static_cast<int>(found.size()) - 1));
    T("Check and tools", kMidX + 4, kY + 4, 20, vhui::kText);
    T(found.empty() ? "Nothing to report: no mod failed, nothing is missing, no key is used twice."
                    : "What the menu noticed about your mods. Choose a line to read more.", kMidX + 4, kY + 32, 12.5f, vhui::kMuted);
    float y = kY + kStripH + 8;
    const float w = kMidW - 12;
    for (size_t i = 0; i < found.size() && y + 60 < kY + kH; ++i) {
        const Finding& f = found[i];
        const Rect r{kMidX, y, w, 56};
        const bool chosen = static_cast<int>(i) == g_findSel;
        const uint32_t c = f.level == 2 ? vhui::kRed : f.level == 1 ? vhui::kAmber : vhui::kBlue;
        softR(r, chosen ? vhui::kSelected : mouseIn(r) ? vhui::kCardAlt : vhui::kCard, vhui::kRadCard);
        if (chosen) softFrame(r, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadCard);
        softR({r.x + 14, r.y + 22, 12, 12}, c, 6);
        T(fit(f.title, r.w - 170, 14.5f), r.x + 40, r.y + 9, 14.5f, vhui::kText);
        T(fit(f.what, r.w - 60, 12.5f), r.x + 40, r.y + 32, 12.5f, vhui::kMuted);
        chipLeft(r.x + r.w - 14, r.y + 8, 22, c, f.level == 2 ? "Error" : f.level == 1 ? "Warning" : "Note");
        hit(r, C_FINDING, static_cast<int>(i));
        y += 62;
    }
    const Rect c{kRightX, kY, kRightW, kH};
    column(c);
    const float x = c.x + 22, cw = c.w - 44;
    float ty = c.y + 24;
    if (!found.empty()) {
        const Finding& f = found[static_cast<size_t>(g_findSel)];
        T(fit(f.title, cw, 19), x, ty, 19, vhui::kText);
        ty += 30;
        for (const auto& text : wrap(f.what, cw, 14.5f, 2)) {
            T(text, x, ty, 14.5f, f.level == 2 ? vhui::kRed : f.level == 1 ? vhui::kAmber : vhui::kBlue);
            ty += 22;
        }
        ty += 8;
        for (const auto& text : wrap(f.detail, cw, 13, 6)) {
            T(text, x, ty, 13, vhui::kSoft);
            ty += 20;
        }
        ty += 6;
        for (const std::string& line : f.lines)
            for (const auto& text : wrap(line, cw - 16, 12.5f, 3)) {
                if (ty > c.y + c.h - 350) break;
                T(text, x + 16, ty, 12.5f, vhui::kMuted);
                ty += 19;
            }
        ty += 12;
        if (!f.folder.empty() && entryOfFolder(f.folder) >= 0) {
            const Rect b{x, ty, 200, 38};
            vhui::button(b, "OPEN THE MOD  \xE2\x80\xBA", vhui::kPrimary, 12);
            hit(b, C_FINDING, 2048 + g_findSel);
        } else if (f.folder.empty() && g_modStart.safe != ModStart::NOT && g_findSel == 0) {
            const Rect b{x, ty, 260, 38};
            vhui::button(b, "START THEM NOW", vhui::kPrimary, 12);
            hit(b, C_SAFE_END);
        }
    } else {
        T("All good", x, ty, 20, vhui::kGreen);
        T("Come back here when a mod does not do what it should.", x, ty + 32, 13, vhui::kMuted);
    }
    // the tools
    static const struct { const char* label; const char* about; } kTools[] = {
        {"Reload all mods", "Loads every mod again, without a restart."},
        {"Write the list of mods to a file", "VINCO_Mods.json beside the menu, for other tools."},
        {"Write a mod report", "VINCO_ModReport.txt: states, errors, log lines. No private path."},
        {"Built-in mods, the page so far", "The cards of MODS > Built-in."},
        {"Lua scripts, the page so far", "Script manager, guides, live reload."},
    };
    float by = c.y + c.h - 16 - 5 * 54;
    vhui::kicker("Tools", x, by - 24);
    for (int i = 0; i < 5; ++i) {
        const Rect r{x, by, cw, 48};
        softR(r, mouseIn(r) ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
        T(fit(kTools[i].label, cw - 60, 13.5f), r.x + 14, r.y + 7, 13.5f, vhui::kText);
        T(fit(kTools[i].about, cw - 60, 11.5f), r.x + 14, r.y + 27, 11.5f, vhui::kMuted);
        TC("\xE2\x80\xBA", r.x + r.w - 14, r.y, r.h, 18, vhui::kMuted, 2);
        hit(r, C_TOOL, i);
        by += 54;
    }
}

// ---------------------------------------------------------------------------------------------------- a mod
enum NavKind { N_OVERVIEW, N_ALL_PARTS, N_AREA, N_GROUP, N_PAGE, N_KEYS, N_MAY, N_LOG };
struct ModNav { int kind = N_OVERVIEW, a = -1; std::string label, count; bool head = false; uint32_t tone = 0; };
std::vector<ModNav> g_modNav;  // of this frame
std::vector<Line> g_midLines, g_rightLines;
Laid g_midLaid, g_rightLaid;
size_t g_modIndex = 0;
std::vector<ModNav> modNav(const lh::Mod& m, const vhmods::Entry& e, const vhmods::Bundle* b) {
    std::vector<ModNav> nav;
    nav.push_back({N_OVERVIEW, -1, "Overview"});
    if (b) {
        nav.push_back({N_ALL_PARTS, -1, "All parts", std::to_string(e.partsOn) + " / " + std::to_string(e.parts)});
        nav.push_back({0, 0, "Parts", "", true});
        for (size_t i = 0; i < b->areas.size(); ++i) {
            int on = 0;
            for (int p : b->areas[i].parts) on += b->parts[static_cast<size_t>(p)].on;
            nav.push_back({N_AREA, static_cast<int>(i), b->areas[i].name, std::to_string(on) + " / " + std::to_string(b->areas[i].parts.size()), false,
                           on ? vhui::kMint : 0u});
        }
        if (m.on && !b->general.empty()) {
            nav.push_back({0, 0, "The bundle", "", true});
            for (size_t i = 0; i < b->general.size(); ++i)
                nav.push_back({N_GROUP, b->general[i].header, b->general[i].title.empty() ? "General" : b->general[i].title});
        }
    } else if (m.on && !m.pages.empty()) {
        nav.push_back({0, 0, "Settings", "", true});
        const std::vector<vhmods::Group>& groups = shapeOf(m.pages[0]).groups;
        int headed = 0;
        for (const vhmods::Group& g : groups) headed += g.header >= 0;
        if (headed >= 3 && m.pages[0].rows.size() > 14) {  // a long first page: its sections one by one
            for (const vhmods::Group& g : groups)
                nav.push_back({N_GROUP, g.header, g.header < 0 ? "General" : g.title, std::to_string(g.rows.size())});
        } else nav.push_back({N_PAGE, 0, m.pages.size() > 1 ? "Main page" : "Everything", std::to_string(m.pages[0].rows.size())});
        for (size_t p = 1; p < m.pages.size() && m.pages.size() <= 9; ++p)
            nav.push_back({N_PAGE, static_cast<int>(p), m.pages[p].heading.empty() ? "Page " + std::to_string(p + 1) : m.pages[p].heading});
    }
    nav.push_back({0, 0, "More", "", true});
    int keys = 0;
    for (const lh::ModPage& page : m.pages)
        for (const lh::Item& it : page.rows) keys += it.kind == lh::Item::KEY;
    bool keysListed = false;  // a mod that has a section "Keys" needs no second entry
    for (const ModNav& n : nav) keysListed = keysListed || (!n.head && vhmods::lower(n.label) == "keys");
    if (m.on && keys && !keysListed) nav.push_back({N_KEYS, -1, "Keys", std::to_string(keys)});
    if (m.outside) nav.push_back({N_MAY, -1, "What it may do", m.wants.empty() ? std::string() : std::to_string(m.wants.size()), false, e.asks ? vhui::kAmber : 0u});
    nav.push_back({N_LOG, -1, "Log", m.logTail.empty() ? std::string() : std::to_string(m.logTail.size()), false, e.failed ? vhui::kRed : 0u});
    return nav;
}
int navStep(int cur, int dir) {
    const int n = static_cast<int>(g_modNav.size());
    for (int i = cur + dir; i >= 0 && i < n; i += dir)
        if (!g_modNav[static_cast<size_t>(i)].head) return i;
    return cur;
}
void drawModHeader(const lh::Mod& m, const vhmods::Entry& e) {
    const Rect back{kMidX, kY, 118, 40};
    vhui::button(back, "\xE2\x80\xB9  LIBRARY", vhui::kQuiet, 12);
    hit(back, C_BACK);
    tile(kMidX + 132, kY - 2, 44, e);
    T(fit(e.name, 420, 19), kMidX + 188, kY - 1, 19, vhui::kText);
    T(fit(vhlang::Shown{(m.version.empty() ? std::string() : m.version + "  \xC2\xB7  ") + say(e.failed ? "off because of an error" : e.waits ? "it waits" : m.on ? "running" : "switched off") +
              (e.maturity == "testing" ? "  \xC2\xB7  " + say("in testing") : std::string())}, 440, 12), kMidX + 188, kY + 26, 12, e.failed ? vhui::kRed : vhui::kMuted);
    const float xr = kRightX + kRightW - 8;
    vhhub::switchGraphic(xr, kY + 20, m.on || e.waits);
    hit({xr - 64, kY, 72, 40}, C_SWITCH);
    TC(m.on ? "ON" : e.waits ? "WAITS" : "OFF", xr - 62, kY, 40, 12, m.on ? vhui::kMint : e.waits ? vhui::kAmber : vhui::kMuted, 2);
    float bx = xr - (e.waits && !m.on ? 126 : 110);
    const auto btn = [&](const char* label, int code, float w) {
        bx -= w;
        const Rect r{bx, kY + 2, w, 36};
        vhui::button(r, label, vhui::kOutline, 11.5f);
        hit(r, code);
        bx -= 8;
    };
    if (e.hasGuide) btn("GUIDE", C_GUIDE, 96);
    btn(e.favourite ? "FAVOURITE: YES" : "FAVOURITE", C_STAR, 150);
}
// The guide of the mod that is open: read when the mod or one of its files changed (its stamp), not with every frame that draws the
// overview. One that could not be read (another program holds it) is asked for again a second later.
struct GuideShown {
    std::string folder, title;
    uint64_t stamp = ~0ull;
    int mode = -1;  // its steps name places of the menu, in the words of the chosen look (pathNow)
    ULONGLONG at = 0;
    bool has = false;
    std::vector<std::string> steps;
};
const GuideShown& guideShown(const lh::Mod& m) {
    static GuideShown g;
    const ULONGLONG now = GetTickCount64();
    if (g.folder != m.folder || g.stamp != m.stamp || g.mode != g_mode || (!g.has && now - g.at >= 1000)) {
        g.folder = m.folder, g.stamp = m.stamp, g.mode = g_mode, g.at = now;
        g.has = vhguide::readFile(m.dir, m.name, &g.title, &g.steps);
    }
    return g;
}
void drawOverview(const lh::Mod& m, const vhmods::Entry& e, const vhmods::Bundle* b) {
    const float top = kY + kStripH;
    const Rect left{kMidX, top, kMidW, kH - kStripH}, right{kRightX, top, kRightW, kH - kStripH};
    column(left);
    column(right);
    float x = left.x + 22, w = left.w - 44, y = left.y + 20;
    drawStateChips(e, x, y);
    y += 40;
    for (const auto& text : wrap(e.summary.empty() ? "This mod says nothing about itself." : e.summary, w, 15, 3)) {
        T(text, x, y, 15, vhui::kText);
        y += 24;
    }
    y += 10;
    y += waitButtons(e, x, y);
    if (e.failed || e.waits) {
        vhui::kicker(e.waits ? "What it waits for" : "Why it is off", x, y, e.waits ? vhui::kAmber : vhui::kRed);
        y += 22;
        for (const auto& text : wrap(whyInWords(e), w, 13, 4)) {
            T(text, x, y, 13, vhui::kSoft);
            y += 20;
        }
        if (e.failed) T("The Log on the left has its last lines.", x, y + 2, 12.5f, vhui::kDimText);
        y += e.failed ? 30 : 8;
    }
    if (!e.needs.empty()) {
        vhui::kicker("Needs", x, y, vhui::kAmber);
        y += 22;
        for (const std::string& need : e.needs)
            for (const auto& text : wrap(need, w, 13, 2)) {
                T(text, x, y, 13, vhui::kSoft);
                y += 20;
            }
        if (e.needsLabs) {
            const Rect r{x, y + 4, 190, 30};
            vhui::button(r, "OPEN LABS  \xE2\x80\xBA", vhui::kLocked, 11.5f);
            hit(r, C_LABS);
            y += 40;
        }
        y += 10;
    }
    y = drawLinkCard(linkId(e), x, y, w, y + (left.y + left.h - y) * 0.6f);
    const GuideShown& shown = guideShown(m);
    const std::vector<std::string>& steps = shown.steps;
    const bool guide = shown.has;
    vhui::kicker("How it works", x, y);
    y += 24;
    const float stop = left.y + left.h - 70;
    if (guide) {
        for (const std::string& step : steps) {
            const auto lines = wrap(vhguide::plainStep(step, m), w - 20, 13, 3);
            if (y + static_cast<float>(lines.size()) * 20 > stop) break;
            softR({x + 2, y + 7, 5, 5}, vhui::kMint, 2);
            for (const auto& text : lines) {
                T(text, x + 18, y, 13, vhui::kSoft);
                y += 20;
            }
            y += 6;
        }
    } else {
        for (const std::string& how : e.how) {
            softR({x + 2, y + 7, 5, 5}, vhui::kMint, 2);
            T(fit(how, w - 20, 13), x + 18, y, 13, vhui::kSoft);
            y += 24;
        }
        if (e.how.empty()) T("This mod has no guide. Its pages on the left show what it can do.", x, y, 13, vhui::kMuted);
    }
    const Rect reset{x, left.y + left.h - 52, 200, 36};
    vhui::button(reset, "RESET THIS MOD ...", vhui::kQuiet, 11.5f);
    hit(reset, C_RESET);
    if (e.permsDeclared && !e.perms.empty()) {
        std::string perms;
        for (const std::string& p : e.perms) perms += (perms.empty() ? "" : ", ") + p;
        TC(fit("May use: " + perms, w - 220, 12), x + 216, reset.y, reset.h, 12, vhui::kDimText);
    }
    // right: what it says now, and where to go
    x = right.x + 22, w = right.w - 44, y = right.y + 20;
    if (!m.on) {
        T(e.failed ? "It did not start" : "It is switched off", x, y, 18, vhui::kText);
        y += 32;
        for (const auto& text : wrap(e.failed ? "Switch it on again once the cause is gone; the Log shows what it said."
                                                     : "Its pages, keys and settings are here as soon as it runs. Switching on works at once, without a restart.", w, 13.5f, 4)) {
            T(text, x, y, 13.5f, vhui::kMuted);
            y += 21;
        }
        const Rect r{x, y + 12, 220, 42};
        vhui::button(r, "SWITCH ON", vhui::kPrimary, 12.5f);
        hit(r, C_SWITCH);
        y += 70;
        if (b) {
            vhui::kicker("Its parts", x, y);
            y += 24;
            for (const vhmods::Area& area : b->areas) {
                softR({x, y, w, 30}, vhui::kCardAlt, vhui::kRadControl);
                TC(fit(area.name, w - 100, 13), x + 14, y, 30, 13, vhui::kText);
                TC(std::to_string(area.parts.size()), x + w - 14, y, 30, 12.5f, vhui::kDimText, 2);
                y += 34;
            }
        }
        return;
    }
    if (m.pages.empty()) {
        T("It runs", x, y, 18, vhui::kText);
        T("This mod has no page of its own: it works by itself or with its keys.", x, y + 32, 13.5f, vhui::kMuted);
        return;
    }
    std::vector<Line> now, quick;
    for (size_t i = 0; i < m.pages[0].rows.size(); ++i) {
        const lh::Item::Kind k = m.pages[0].rows[i].kind;
        Line line;
        line.page = 0, line.item = i;
        if (k == lh::Item::STATUS && now.size() < 6) now.push_back(line);
        else if (!b && (k == lh::Item::TOGGLE || k == lh::Item::CHOICE || k == lh::Item::SLIDER) && quick.size() < 6) quick.push_back(line);
    }
    float none = 0;
    if (!now.empty()) {
        vhui::kicker("Now", x, y);
        y += 24;
        drawLines(m, g_modIndex, now, nullptr, {x, y, w + 12, static_cast<float>(now.size()) * kCtlPitch}, none, -1, false, C_NONE);
        y += static_cast<float>(now.size()) * kCtlPitch + 12;
    }
    if (b) {
        vhui::kicker("Parts", x, y);
        TC(std::to_string(e.partsOn) + " of " + std::to_string(e.parts) + " on", x + w, y - 4, 20, 12, vhui::kMuted, 2);
        y += 26;
        for (size_t i = 0; i < b->areas.size() && y + 34 < right.y + right.h - 10; ++i) {
            int on = 0;
            for (int p : b->areas[i].parts) on += b->parts[static_cast<size_t>(p)].on;
            const Rect r{x, y, w, 30};
            softR(r, mouseIn(r) ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
            TC(fit(b->areas[i].name, w - 120, 13), r.x + 14, r.y, r.h, 13, vhui::kText);
            TC(std::to_string(on) + " / " + std::to_string(b->areas[i].parts.size()) + "   \xE2\x80\xBA", r.x + r.w - 14, r.y, r.h, 12.5f, on ? vhui::kMint : vhui::kDimText, 2);
            for (size_t n = 0; n < g_modNav.size(); ++n)
                if (g_modNav[n].kind == N_AREA && g_modNav[n].a == static_cast<int>(i)) hit(r, C_NAV, static_cast<int>(n));
            y += 34;
        }
    } else if (!quick.empty()) {
        vhui::kicker("Quick settings", x, y);
        y += 24;
        const size_t fits = static_cast<size_t>(std::max(0.f, (right.y + right.h - 16 - y) / kCtlPitch));
        if (quick.size() > fits) quick.resize(fits);
        const Laid laid = drawLines(m, g_modIndex, quick, nullptr, {x, y, w + 12, static_cast<float>(quick.size()) * kCtlPitch}, none, -1, false, C_NONE);
        if (laid.sliderW > 1) g_drag.x = laid.sliderX, g_drag.w = laid.sliderW;
    }
}
// What the right column says about the row under the cursor.
void drawRowHelp(const lh::Mod& m, const Rect& c) {
    column(c);
    const float x = c.x + 22, w = c.w - 44;
    float y = c.y + 20;
    const lh::Item* it = nullptr;
    if (g_cur >= 0 && static_cast<size_t>(g_cur) < g_midLines.size()) {
        const Line& line = g_midLines[static_cast<size_t>(g_cur)];
        if (line.kind == 0 && line.page < m.pages.size() && line.item < m.pages[line.page].rows.size()) it = &m.pages[line.page].rows[line.item];
    }
    if (!it) {
        T("Nothing chosen", x, y, 18, vhui::kText);
        T("Choose a row: what it does is said here.", x, y + 30, 13, vhui::kMuted);
        return;
    }
    static const char* const kKinds[] = {"Action", "Switch", "Choice", "Opens a page", "Note", "", "Value", "Read-out", "Key"};
    vhui::kicker(kKinds[static_cast<int>(it->kind)], x, y);
    y += 22;
    for (const auto& text : wrap(it->label, w, 18, 2)) {
        T(text, x, y, 18, vhui::kText);
        y += 26;
    }
    y += 8;
    std::string help = it->help;
    if (help.empty())
        help = it->kind == lh::Item::STATUS ? "Shown live while this page is open."
               : it->kind == lh::Item::ACTION ? "Runs at once. The mod's answer comes as a message."
               : it->kind == lh::Item::LINK ? "Opens another page of this mod, here in the library."
                                            : "Changed at once and kept by the mod.";
    for (const auto& text : wrap(help, w, 13.5f, 9)) {
        T(text, x, y, 13.5f, vhui::kSoft);
        y += 21;
    }
    if (it->kind == lh::Item::KEY) {
        y += 6;
        for (const auto& text : wrap("Works while the menu is closed. Press the button, then the new key: Backspace takes the key off, Esc keeps it.", w, 13.5f, 4)) {
            T(text, x, y, 13.5f, vhui::kSoft);
            y += 21;
        }
    }
    y += 14;
    const std::string value = it->kind == lh::Item::TOGGLE ? std::string(it->on && *it->on ? "On" : "Off")
                              : it->kind == lh::Item::KEY ? (it->vk ? keyLabel(it->vk) : std::string("No key"))
                              : it->kind == lh::Item::STATUS ? (it->text ? *it->text : std::string()) : valueText(*it);
    if (!value.empty()) {
        vhui::kicker("Now", x, y);
        for (const auto& text : wrap(value, w, 16, 3)) {
            y += 22;
            T(text, x, y, 16, vhui::kMint);
        }
        y += 34;
    }
    const char* how = it->kind == lh::Item::TOGGLE ? "NUM 5 or a click switches it. NUM 4 off, NUM 6 on."
                      : it->kind == lh::Item::CHOICE ? "NUM 4 and NUM 6, or a click on its left or right half."
                      : it->kind == lh::Item::SLIDER ? "NUM 4 and NUM 6 one step, or drag it with the mouse."
                      : it->kind == lh::Item::ACTION ? "NUM 5 or a click on RUN."
                      : it->kind == lh::Item::KEY ? "NUM 5 or a click, then press the key."
                      : it->kind == lh::Item::LINK ? "NUM 5 or a click opens it. Esc comes back." : "";
    T(how, x, c.y + c.h - 34, 12, vhui::kDimText);
}
void drawLog(const lh::Mod& m, const vhmods::Entry& e) {
    const float top = kY + kStripH;
    const Rect left{kMidX, top, kMidW + kGap + kRightW, kH - kStripH};
    column(left);
    float y = left.y + 20;
    const float x = left.x + 22, w = left.w - 44;
    if (e.failed) {
        vhui::kicker("Why it is off", x, y, vhui::kRed);
        y += 22;
        for (const auto& text : wrap(whyInWords(e), w, 13.5f, 4)) {
            T(text, x, y, 13.5f, vhui::kSoft);
            y += 21;
        }
        y += 14;
    }
    vhui::kicker("Its last lines", x, y);
    y += 24;
    if (m.logTail.empty()) T("This mod has written nothing yet.", x, y, 13.5f, vhui::kMuted);
    for (const std::string& raw : m.logTail) {
        for (const auto& text : wrap(vhmods::scrubPaths(raw), w, 12.5f, 3)) {
            if (y > left.y + left.h - 60) break;
            T(text, x, y, 12.5f, vhui::kSoft);
            y += 19;
        }
        y += 4;
    }
    T("The whole log is the newest VINCOHook file in VINCO/logs. Check and tools writes a report that can go into a bug report.", x, left.y + left.h - 34, 12, vhui::kDimText);
}
bool g_openMay = false;   // show its page "What it may do" as soon as it is drawn
bool g_ownShown = false;  // the middle column shows rows of the library itself (g_own)
void drawMod() {
    g_ownShown = false;
    const size_t mi = modOfFolder(g_modFolder);
    const int ei = entryOfFolder(g_modFolder);
    auto& mods = g_lua.mods();
    g_midLines.clear(), g_rightLines.clear();
    g_midLaid = {}, g_rightLaid = {};
    g_modNav.clear();
    if (mi >= mods.size() || ei < 0) {  // the mods were loaded again and it is gone
        g_screen = S_LIST;
        return;
    }
    g_modIndex = mi;
    const lh::Mod& m = *mods[mi];
    const vhmods::Entry& e = g_ix.entries[static_cast<size_t>(ei)];
    const auto bi = g_ix.bundles.find(g_modFolder);
    const vhmods::Bundle* b = bi == g_ix.bundles.end() ? nullptr : &bi->second;
    g_modNav = modNav(m, e, b);
    if (g_nav < 0) g_nav = 0;  // a page asked for by the mod: shown from the trail, the overview stays lit
    g_nav = std::clamp(g_nav, 0, static_cast<int>(g_modNav.size()) - 1);
    if (g_modNav[static_cast<size_t>(g_nav)].head) g_nav = navStep(g_nav, 1);
    if (std::exchange(g_openMay, false))
        for (size_t i = 0; i < g_modNav.size(); ++i) if (!g_modNav[i].head && g_modNav[i].kind == N_MAY) g_nav = static_cast<int>(i);
    std::vector<NavItem> nav;
    for (size_t i = 0; i < g_modNav.size(); ++i) {
        const ModNav& n = g_modNav[i];
        if (n.head) nav.push_back({n.label});
        else nav.push_back({n.label, n.count, C_NAV, static_cast<int>(i), static_cast<int>(i) == g_nav && g_trail.empty(), n.tone});
    }
    drawNav(nav);
    drawModHeader(m, e);
    const ModNav cur = g_modNav[static_cast<size_t>(g_nav)];
    const float top = kY + kStripH;
    const Rect mid{kMidX, top, kMidW, kH - kStripH}, right{kRightX, top, kRightW, kH - kStripH};
    if (!g_trail.empty() && m.on) {  // a page opened from a link, in place
        const size_t page = static_cast<size_t>(g_trail.back());
        if (page >= m.pages.size()) {
            g_trail.clear();
            return;
        }
        const Rect back{mid.x, mid.y, 110, 34};
        vhui::button(back, "\xE2\x80\xB9  BACK", vhui::kQuiet, 11.5f);
        hit(back, C_PAGE_BACK);
        TC(fit(m.pages[page].heading, mid.w - 130, 15), mid.x + 124, mid.y, 34, 15, vhui::kText);
        pageLines(m, page, g_midLines);
        g_cur = clampLine(g_midLines, m, g_cur);
        g_focusRight = false;
        g_midLaid = drawLines(m, mi, g_midLines, nullptr, {mid.x, mid.y + 44, mid.w, mid.h - 44}, g_midScroll, g_cur, true, C_MID_ROW);
        drawRowHelp(m, right);
        return;
    }
    g_trail.clear();
    if (cur.kind == N_OVERVIEW) return drawOverview(m, e, b);
    if (cur.kind == N_LOG) return drawLog(m, e);
    if (cur.kind == N_MAY) {
        makeMayPage(m);
        for (size_t i = 0; i < g_own.shell.pages[0].rows.size(); ++i) {
            Line line;
            line.item = i;
            g_midLines.push_back(std::move(line));
        }
        g_ownShown = true;
        g_cur = clampLine(g_midLines, g_own.shell, g_cur);
        g_focusRight = false;
        g_midLaid = drawLines(g_own.shell, kOwnRows, g_midLines, nullptr, mid, g_midScroll, g_cur, true, C_MID_ROW);
        drawRowHelp(g_own.shell, right);
        return;
    }
    if ((cur.kind == N_ALL_PARTS || cur.kind == N_AREA) && b) {
        for (size_t a = 0; a < b->areas.size(); ++a) {
            if (cur.kind == N_AREA && static_cast<int>(a) != cur.a) continue;
            if (cur.kind == N_ALL_PARTS) {
                Line head;
                head.kind = 1, head.text = b->areas[a].name;
                g_midLines.push_back(std::move(head));
            }
            for (int p : b->areas[a].parts) {
                Line line;
                line.kind = 2, line.part = p;
                g_midLines.push_back(std::move(line));
            }
        }
        g_cur = clampLine(g_midLines, m, g_cur);
        const vhmods::Part* part = nullptr;
        for (const vhmods::Part& p : b->parts)
            if (p.name == g_partSel) part = &p;
        if (!part && g_cur >= 0 && static_cast<size_t>(g_cur) < g_midLines.size() && g_midLines[static_cast<size_t>(g_cur)].part >= 0) {
            part = &b->parts[static_cast<size_t>(g_midLines[static_cast<size_t>(g_cur)].part)];
            g_partSel = part->name;
        }
        g_midLaid = drawLines(m, mi, g_midLines, b, mid, g_midScroll, g_cur, !g_focusRight, C_MID_ROW);
        column(right);
        const float x = right.x + 22, w = right.w - 44;
        if (!part) {
            T("Choose a part", x, right.y + 20, 18, vhui::kText);
            return;
        }
        float y = right.y + 18;
        T(fit(part->name, w - 90, 19), x, y, 19, vhui::kText);
        vhhub::switchGraphic(right.x + right.w - 22, y + 12, part->on, m.on);
        for (size_t i = 0; i < b->parts.size(); ++i)
            if (&b->parts[i] == part) hit({right.x + right.w - 96, y - 6, 84, 36}, C_PART_SWITCH, static_cast<int>(i));
        y += 34;
        for (const auto& text : wrap(part->about, w, 13, 4)) {
            T(text, x, y, 13, vhui::kSoft);
            y += 20;
        }
        y += 10;
        for (const vhmods::Entry& it : g_ix.entries)
            if (it.part && it.folder == m.folder && it.name == part->name) { y = drawLinkCard(linkId(it), x, y, w, y + (right.y + right.h - y) * 0.55f); break; }
        if (!m.on) {
            T("Switch the bundle on to use its parts.", x, y, 13, vhui::kDimText);
            return;
        }
        if (!part->on) {
            T("Off. Its settings are here once it is switched on; they are kept while it is off.", x, y, 12.5f, vhui::kDimText);
            return;
        }
        if (part->pages.empty()) {
            T("This part has no settings: it is on or off.", x, y, 12.5f, vhui::kDimText);
            return;
        }
        for (int page : part->pages) {
            if (page < 0 || static_cast<size_t>(page) >= m.pages.size()) continue;
            if (part->pages.size() > 1) {
                Line head;
                head.kind = 1, head.text = m.pages[static_cast<size_t>(page)].heading;
                g_rightLines.push_back(std::move(head));
            }
            pageLines(m, static_cast<size_t>(page), g_rightLines);
        }
        g_curRight = clampLine(g_rightLines, m, g_curRight);
        g_rightLaid = drawLines(m, mi, g_rightLines, nullptr, {right.x + 12, y, right.w - 16, right.y + right.h - y - 10}, g_rightScroll, g_curRight,
                                g_focusRight, C_RIGHT_ROW);
        return;
    }
    if (cur.kind == N_KEYS) {
        for (size_t p = 0; p < m.pages.size(); ++p) {
            bool any = false;
            for (size_t i = 0; i < m.pages[p].rows.size(); ++i) {
                if (m.pages[p].rows[i].kind != lh::Item::KEY) continue;
                if (!any && m.pages.size() > 1) {
                    Line head;
                    head.kind = 1, head.text = m.pages[p].heading.empty() ? m.name : m.pages[p].heading;
                    g_midLines.push_back(std::move(head));
                }
                any = true;
                Line line;
                line.page = p, line.item = i;
                g_midLines.push_back(std::move(line));
            }
        }
    } else if (cur.kind == N_GROUP) {
        const std::vector<int> only{cur.a};
        if (cur.a < 0) {  // the rows before the first heading
            for (const vhmods::Group& g : shapeOf(m.pages[0]).groups)
                if (g.header < 0)
                    for (int i : g.rows) {
                        Line line;
                        line.page = 0, line.item = static_cast<size_t>(i);
                        g_midLines.push_back(std::move(line));
                    }
        } else {
            std::vector<Line> lines;
            pageLines(m, 0, lines, &only);
            for (Line& line : lines) {
                if (line.kind == 1) continue;  // the heading is the entry on the left
                if (b && line.page == 0 && line.item < m.pages[0].rows.size() && shapeOf(m.pages[0]).settings[line.item]) continue;
                g_midLines.push_back(std::move(line));
            }
            if (g_midLines.empty() && !lines.empty()) {  // folded by the user elsewhere: show it anyway
                for (const vhmods::Group& g : shapeOf(m.pages[0]).groups)
                    if (g.header == cur.a)
                        for (int i : g.rows) {
                            Line line;
                            line.page = 0, line.item = static_cast<size_t>(i);
                            g_midLines.push_back(std::move(line));
                        }
            }
        }
    } else if (cur.kind == N_PAGE) {
        pageLines(m, static_cast<size_t>(std::max(0, cur.a)), g_midLines);
    }
    g_cur = clampLine(g_midLines, m, g_cur);
    g_focusRight = false;
    if (g_midLines.empty()) T("Nothing here right now.", mid.x + 8, mid.y + 8, 14, vhui::kMuted);
    g_midLaid = drawLines(m, mi, g_midLines, nullptr, mid, g_midScroll, g_cur, true, C_MID_ROW);
    drawRowHelp(m, right);
}

// ---------------------------------------------------------------------------------------------------- draw
void drawLibraryPage() {
    ensureIndex();
    if (g_shapes.size() > 64) g_shapes.clear();  // pages that are gone; here nobody holds one of them
    g_targets.clear();
    g_targetGen = g_lua.generation();
    g_foldKeys.clear();
    g_statusPages.clear();
    setPlaces(shelfOn());
    if (g_screen == S_MOD) {
        drawMod();
        if (g_screen == S_MOD) return;
    }
    rebuildRows();
    if (shelfOn()) {
        vhshelf::drawOverview(g_manager, shelfHit);
        if (g_screen == S_LIST) return drawShelf();
    } else drawNav(listNav());
    if (g_screen == S_SETS) return drawSets();
    if (g_screen == S_CHECK) return drawCheck();
    if (g_screen == S_ORDER) return drawOrder();
    if (g_screen == S_FOREIGN) return drawForeign();
    drawListStrip();
    drawListRows();
    drawDetail();
}
void drawLibrary() {
    drawLibraryPage();
    drawLinkAsk();  // over everything
}
std::vector<std::pair<std::string, std::string>> footerHints() {
    if (g_linkAsk.q.open) return {{"CLICK", "Select"}, {"NUM 4/6", "Left / right"}, {"NUM 5", "Choose"}, {"ESC", "Back"}};
    if (g_screen == S_MOD)
        return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Value"}, {"NUM 5", "Run"}, {"NUM .", "Other column"},
                {"NUM 7/9", "Section"}, {"NUM +", "Favourite"}, {"ESC", "Back"}};
    if (g_screen == S_SETS) return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 5", "Use profile"}, {"NUM 7/9", "View"}, {"ESC", "Back"}};
    if (g_screen == S_CHECK) return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 5", "Open the mod"}, {"NUM 7/9", "View"}, {"ESC", "Back"}};
    if (g_screen == S_ORDER) {
        if (g_orderTyping.load()) return {{"0-9", "Number"}, {"ENTER", "Keep"}, {"ESC", "Cancel"}};
        return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Earlier / later"}, {"NUM 5", "Type a number"}, {"NUM +", "Load again"}, {"NUM -", "Normal order"}, {"NUM 7/9", "View"}, {"ESC", "Back"}};
    }
    if (g_screen == S_FOREIGN) return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Off / on"}, {"NUM .", "Other column"}, {"NUM 7/9", "View"}, {"ESC", "Back"}};
    if (shelfOn() && g_lib.grid)
        return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Left / right"}, {"NUM 5", "Open"}, {"NUM +", "Favourite"}, {"NUM 7/9", "View"},
                {"NUM /", "Search mods"}, {"ESC", "Back"}};
    return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Off / on"}, {"NUM 5", "Open"}, {"NUM +", "Favourite"},
            {"NUM 7/9", "View"}, {"NUM /", "Search mods"}, {"PGUP/PGDN", "Group"}, {"ESC", "Back"}};
}

// ---------------------------------------------------------------------------------------------------- input
void selectRow(int row) {
    if (row < 0 || static_cast<size_t>(row) >= g_rows.size()) return;
    g_selKey = g_ix.entries[static_cast<size_t>(g_rows[static_cast<size_t>(row)])].key;
    const int cols = gridCols(), fits = rowsShown();
    if (row < g_first) g_first = row / cols * cols;
    if (row >= g_first + fits) g_first = (row / cols + 1) * cols - fits;
}
void switchEntry(const vhmods::Entry& e, int want) {  // -1 flip
    const size_t mi = modOfFolder(e.folder);
    if (mi >= g_lua.mods().size()) return;
    if (e.part) return setPart(mi, e.name, want);
    const bool on = g_lua.mods()[mi]->on || g_lua.mods()[mi]->waits != lh::Mod::FOR_NOTHING;  // one that waits is switched on already
    const bool to = want < 0 ? !on : want == 1;
    if (to != on && !asksFirst(e.folder, to)) switchMod(mi, to);
}
void openEntry(const vhmods::Entry& e) {
    if (e.part) openMod(e.folder, e.name);
    else openMod(e.folder);
}
// The views and categories of the list as one row of stops for NUM 7/9.
void stepListNav(int dir) {
    struct Stop { int code, index; };
    std::vector<Stop> stops;
    int cur = 0;
    for (const NavItem& n : listNav()) {
        if (n.code != C_VIEW && n.code != C_CATEGORY && n.code != C_SCREEN) continue;
        if (n.active) cur = static_cast<int>(stops.size());
        stops.push_back({n.code, n.index});
    }
    if (stops.empty()) return;
    const Stop s = stops[static_cast<size_t>(vhhub::wrap(cur + dir, static_cast<int>(stops.size())))];
    if (s.code == C_VIEW) g_screen = S_LIST, g_view = s.index, g_category.clear();
    else if (s.code == C_CATEGORY) g_screen = S_LIST, g_category = s.index ? vhmods::kCategories[s.index - 1].name : "";
    else g_screen = s.index;
    g_first = 0;
}
bool stepBack() {
    if (linkBack()) return true;
    if (g_screen == S_MOD) {
        if (g_focusRight) { g_focusRight = false; return true; }
        if (!g_trail.empty()) { g_trail.pop_back(); g_cur = 0, g_midScroll = 0; return true; }
        g_screen = S_LIST;
        return true;
    }
    if (g_screen != S_LIST) { g_screen = S_LIST; return true; }
    if (!searchText().empty()) {
        std::lock_guard<std::mutex> lock(g_searchLock);
        g_searchText.clear();
        return true;
    }
    return false;
}
void useLine(const std::vector<Line>& lines, const Laid& laid, int cur, int direction) {
    if (cur < 0 || static_cast<size_t>(cur) >= lines.size() || static_cast<size_t>(cur) >= laid.slots.size()) return;
    const Line& line = lines[static_cast<size_t>(cur)];
    const Slot& slot = laid.slots[static_cast<size_t>(cur)];
    if (line.kind == 1 && !line.foldKey.empty()) {
        if (!mayChangeLibrary()) return;
        g_lib.folds[line.foldKey] = !line.closed;
        saveLibrary();
    } else if (line.kind == 2) {
        const auto bi = g_ix.bundles.find(g_modFolder);
        if (bi != g_ix.bundles.end() && line.part >= 0 && static_cast<size_t>(line.part) < bi->second.parts.size())
            setPart(g_modIndex, bi->second.parts[static_cast<size_t>(line.part)].name, direction == 0 ? -1 : direction > 0);
    } else if (line.kind == 0 && slot.target >= 0 && static_cast<size_t>(slot.target) < g_targets.size()) {
        useItem(g_targets[static_cast<size_t>(slot.target)], direction);
    }
}
void scrollBy(float& scroll, int steps, float pitch) { scroll = std::max(0.f, scroll - static_cast<float>(steps) * pitch); }
void refreshStatus() {
    static ULONGLONG next = 0;
    if (GetTickCount64() < next || g_statusPages.empty()) return;
    next = GetTickCount64() + 500;
    const auto pages = g_statusPages;  // asking a mod may change its pages
    int asked = 0;
    for (const auto& [mod, page] : pages)
        if (asked++ < 4) g_lua.refresh(g_lua.generation(), mod, page);
}
void libraryInput() {
    refreshStatus();
    // a slider held with the mouse follows it
    if (g_drag.on) {
        float x = 0, y = 0;
        if (keyDownRaw(VK_LBUTTON) && mouseRef(x, y)) {
            g_targetGen = g_lua.generation();
            useItem(g_drag.t, 0, (x - g_drag.x) / std::max(1.f, g_drag.w));
        } else g_drag.on = false;
    }
    const int tab = take(actPageAfter) ? 1 : take(actPageBefore) ? -1 : 0;
    const int dy = take(actDown) ? 1 : take(actUp) ? -1 : 0;
    const int dx = takeSideways();
    const bool run = take(actChoose), alt = take(actNextPart), pin = take(actPin);
    const bool rowKey = take(actRowKey);
    const int wheel = -wheelSteps();  // here + is up (wheelSteps counts + down)
    if (linkKeys(dx, run)) return;
    if (g_searchOn.load() && (dy || run)) g_searchOn = false;
    if (g_screen == S_MOD) {
        if (tab) {
            g_nav = navStep(g_nav, tab);
            g_cur = g_curRight = 0, g_midScroll = g_rightScroll = 0, g_focusRight = false;
            g_partSel.clear();
            g_trail.clear();
            return;
        }
        if (pin) toggleFavourite(g_modFolder);
        auto& mods = g_lua.mods();
        if (g_modIndex >= mods.size()) return;
        const lh::Mod& m = g_ownShown ? g_own.shell : *mods[g_modIndex];
        const bool parts = !g_midLines.empty() && g_midLines[std::min(g_midLines.size() - 1, static_cast<size_t>(std::max(0, g_cur)))].kind == 2;
        if (alt && !g_rightLines.empty()) g_focusRight = !g_focusRight;
        std::vector<Line>& lines = g_focusRight ? g_rightLines : g_midLines;
        int& cur = g_focusRight ? g_curRight : g_cur;
        float& scroll = g_focusRight ? g_rightScroll : g_midScroll;
        if (dy) cur = stepLine(lines, m, cur, dy);
        if (wheel) {
            float mx = 0, my = 0;
            const bool overRight = mouseRef(mx, my) ? mx >= kRightX : g_focusRight;
            if (overRight && !g_rightLines.empty()) {
                scrollBy(g_rightScroll, wheel, kCtlPitch);
                if (g_focusRight) for (int i = 0; i < std::abs(wheel); ++i) g_curRight = stepLine(g_rightLines, m, g_curRight, wheel > 0 ? -1 : 1);
            } else {
                for (int i = 0; i < std::abs(wheel); ++i) g_cur = stepLine(g_midLines, m, g_cur, wheel > 0 ? -1 : 1);
                (void)scroll;
            }
        }
        if (!g_focusRight && parts && dy && g_cur >= 0 && static_cast<size_t>(g_cur) < g_midLines.size()) {  // the part under the cursor is the chosen one
            const auto bi = g_ix.bundles.find(g_modFolder);
            const int p = g_midLines[static_cast<size_t>(g_cur)].part;
            if (bi != g_ix.bundles.end() && p >= 0 && static_cast<size_t>(p) < bi->second.parts.size()) {
                g_partSel = bi->second.parts[static_cast<size_t>(p)].name;
                g_curRight = 0, g_rightScroll = 0;
            }
        }
        if (dx) useLine(lines, g_focusRight ? g_rightLaid : g_midLaid, cur, dx);
        if (run) useLine(lines, g_focusRight ? g_rightLaid : g_midLaid, cur, 0);
        return;
    }
    if (tab) return stepListNav(tab);
    if (g_screen == S_ORDER) return orderInput(dy, dx, run, pin, rowKey, wheel);
    if (g_screen == S_FOREIGN) return foreignInput(dy, dx, run, alt, wheel);
    if (g_screen == S_SETS) {
        const int n = static_cast<int>(shelf().size()) + 1;
        if (dy || wheel) g_setSel = std::clamp(g_setSel + dy - wheel, 0, n - 1);
        if (run) useShelf(g_setSel);
        return;
    }
    if (g_screen == S_CHECK) {
        const auto found = findings();
        if (dy || wheel) g_findSel = std::clamp(g_findSel + dy - wheel, 0, std::max(0, static_cast<int>(found.size()) - 1));
        if (run && !found.empty() && !found[static_cast<size_t>(g_findSel)].folder.empty() && entryOfFolder(found[static_cast<size_t>(g_findSel)].folder) >= 0)
            openMod(found[static_cast<size_t>(g_findSel)].folder);
        return;
    }
    const int n = static_cast<int>(g_rows.size());
    if (n == 0) return;
    int sel = std::max(0, selectedRow());
    const int cols = gridCols(), fits = rowsShown();
    if (cols > 1) {  // cards: up and down a line of them, left and right one card
        if (dy && sel + dy * cols >= 0 && (sel / cols + dy) * cols < n) sel = std::min(sel + dy * cols, n - 1);
        if (dx) sel = std::clamp(sel + dx, 0, n - 1);
    } else if (dy) sel = std::clamp(sel + dy, 0, n - 1);
    if (wheel) {
        const int most = std::max(0, (n + cols - 1) / cols * cols - fits);
        g_first = std::clamp(g_first - wheel * cols, 0, most);
        sel = std::clamp(sel, g_first, std::min(n - 1, g_first + fits - 1));
    }
    if (dy || wheel || cols > 1 && dx) selectRow(sel);
    const vhmods::Entry e = g_ix.entries[static_cast<size_t>(g_rows[static_cast<size_t>(sel)])];
    if (dx && cols == 1) switchEntry(e, dx > 0 ? 1 : 0);
    if (pin) toggleFavourite(e.key);
    if (run) openEntry(e);
}
void libraryClick(int arg, float fx, float fy) {
    const int code = arg / 4096, index = arg % 4096;
    const float x = fx * vhhub::kRefW;
    const vhmods::Entry* sel = selectedEntry();
    const auto entryAt = [&](int row) -> const vhmods::Entry* {
        return row >= 0 && static_cast<size_t>(row) < g_rows.size() ? &g_ix.entries[static_cast<size_t>(g_rows[static_cast<size_t>(row)])] : nullptr;
    };
    if (code != C_SEARCH) g_searchOn = false;
    g_orderTyping = false;
    if (code == C_LINKS || g_linkAsk.q.open) return code == C_LINKS ? linkClick(index) : void();
    if (code >= C_SHELF) return shelfClick(code - C_SHELF, index);
    switch (code) {
        case C_VIEW: g_screen = S_LIST, g_view = index, g_first = 0; break;
        case C_CATEGORY: g_screen = S_LIST, g_category = index ? vhmods::kCategories[index - 1].name : "", g_first = 0; break;
        case C_ORIGIN: g_origin = index, g_first = 0; break;
        case C_SINGLE:
            if (!mayChangeLibrary()) break;
            g_lib.single = index == 1;
            saveLibrary();
            g_screen = S_LIST, g_first = 0, g_ixDirty = true;
            break;
        case C_HOME_MOD: openMod("better-life"); break;
        case C_SCREEN: g_screen = index; break;
        case C_SEARCH: startSearch(); break;
        case C_SEARCH_CLEAR: {
            std::lock_guard<std::mutex> lock(g_searchLock);
            g_searchText.clear();
            break;
        }
        case C_ROW:
            if (const vhmods::Entry* e = entryAt(index)) {
                if (e->key == g_selKey) { const vhmods::Entry copy = *e; openEntry(copy); }  // a second click opens it
                else selectRow(index);
            }
            break;
        case C_ROW_SWITCH:
            if (const vhmods::Entry* e = entryAt(index)) {
                const vhmods::Entry copy = *e;
                selectRow(index);
                switchEntry(copy, -1);
            }
            break;
        case C_ROW_STAR:
            if (const vhmods::Entry* e = entryAt(index)) toggleFavourite(e->key);
            break;
        case C_SWITCH:
            if (g_screen == S_MOD) {
                const size_t mi = modOfFolder(g_modFolder);
                if (mi < g_lua.mods().size())
                    if (const bool to = !g_lua.mods()[mi]->on && !g_lua.mods()[mi]->waits; !asksFirst(g_modFolder, to)) switchMod(mi, to);
            } else if (sel) {
                const vhmods::Entry copy = *sel;
                switchEntry(copy, -1);
            }
            break;
        case C_OPEN:
            if (sel) { const vhmods::Entry copy = *sel; openEntry(copy); }
            break;
        case C_GUIDE: {
            const size_t mi = modOfFolder(g_screen == S_MOD ? g_modFolder : sel ? sel->folder : std::string());
            if (mi < g_lua.mods().size()) playGuide(mi);
            break;
        }
        case C_STAR:
            if (g_screen == S_MOD) toggleFavourite(g_modFolder);
            else if (sel) toggleFavourite(sel->key);
            break;
        case C_LABS: selectMenuPage(SET_LABS_P); break;
        case C_MAY: {
            const std::string folder = g_screen == S_MOD ? g_modFolder : sel ? sel->folder : std::string();
            if (folder.empty()) break;
            openMod(folder);
            g_openMay = true;
            break;
        }
        case C_NEEDED: {
            const size_t mi = modOfFolder(g_screen == S_MOD ? g_modFolder : sel ? sel->folder : std::string());
            if (mi >= g_lua.mods().size()) break;
            for (const size_t i : neededOff(*g_lua.mods()[mi])) switchMod(i, true);
            break;
        }
        case C_SAFE_END: activateOption(MODS_LIBRARY_P, ROW_SAFE_END); break;
        case C_FOREIGN:
        case C_FOREIGN_SWITCH:
        case C_FOREIGN_LOOK:
        case C_FOREIGN_ROW: foreignClick(code, index); break;
        case C_BACK: g_screen = S_LIST; break;
        case C_PAGE_BACK:
            if (!g_trail.empty()) g_trail.pop_back();
            g_cur = 0, g_midScroll = 0;
            break;
        case C_NAV:
            g_nav = index;
            g_cur = g_curRight = 0, g_midScroll = g_rightScroll = 0, g_focusRight = false;
            g_partSel.clear();
            g_trail.clear();
            break;
        case C_MID_ROW:
        case C_RIGHT_ROW: {  // the cursor goes to the clicked row
            const Laid& laid = code == C_MID_ROW ? g_midLaid : g_rightLaid;
            for (size_t i = 0; i < laid.slots.size(); ++i)
                if (laid.slots[i].target == index) (code == C_MID_ROW ? g_cur : g_curRight) = static_cast<int>(i);
            g_focusRight = code == C_RIGHT_ROW;
            break;
        }
        case C_ITEM:
        case C_ITEM_LEFT:
        case C_ITEM_RIGHT:
            if (index >= 0 && static_cast<size_t>(index) < g_targets.size()) {
                for (size_t i = 0; i < g_midLaid.slots.size(); ++i)
                    if (g_midLaid.slots[i].target == index) g_cur = static_cast<int>(i), g_focusRight = false;
                for (size_t i = 0; i < g_rightLaid.slots.size(); ++i)
                    if (g_rightLaid.slots[i].target == index) g_curRight = static_cast<int>(i), g_focusRight = true;
                useItem(g_targets[static_cast<size_t>(index)], code == C_ITEM ? 0 : code == C_ITEM_LEFT ? -1 : 1);
            }
            break;
        case C_SLIDER:
            if (index >= 0 && static_cast<size_t>(index) < g_targets.size()) {
                float sx = g_drag.x, sw = g_drag.w;  // the list's own sliders, unless the row is in one of the mod view's columns
                for (const Laid* laid : {&g_midLaid, &g_rightLaid})
                    for (const Slot& slot : laid->slots)
                        if (slot.target == index && laid->sliderW > 1) sx = laid->sliderX, sw = laid->sliderW;
                g_drag = {true, g_targets[static_cast<size_t>(index)], sx, sw};
                useItem(g_drag.t, 0, (x - sx) / std::max(1.f, sw));
            }
            break;
        case C_FOLD:
            if (index >= 0 && static_cast<size_t>(index) < g_foldKeys.size()) {
                const std::string& entry = g_foldKeys[static_cast<size_t>(index)];
                const size_t nl = entry.rfind('\n');
                if (!mayChangeLibrary()) break;
                g_lib.folds[entry.substr(0, nl)] = entry.substr(nl + 1) != "1";
                saveLibrary();
            }
            break;
        case C_PART:
        case C_PART_SWITCH: {
            const auto bi = g_ix.bundles.find(g_modFolder);
            if (bi == g_ix.bundles.end() || index < 0 || static_cast<size_t>(index) >= bi->second.parts.size()) break;
            const std::string name = bi->second.parts[static_cast<size_t>(index)].name;
            g_partSel = name;
            g_curRight = 0, g_rightScroll = 0, g_focusRight = false;
            for (size_t i = 0; i < g_midLines.size(); ++i)
                if (g_midLines[i].kind == 2 && g_midLines[i].part == index) g_cur = static_cast<int>(i);
            if (code == C_PART_SWITCH) setPart(modOfFolder(g_modFolder), name, -1);
            break;
        }
        case C_SET: g_setSel = index; break;
        case C_SET_SAVE: activateOption(MODS_LIBRARY_P, ROW_SAVE_PROFILE); break;
        case C_SET_APPLY: useShelf(index); break;
        case C_PROFILE_UNDO: activateOption(MODS_LIBRARY_P, ROW_UNDO_PROFILE); break;
        case C_ORDER_ROW:
        case C_ORDER_NUMBER:
        case C_ORDER_UP:
        case C_ORDER_DOWN:
        case C_ORDER_LOAD:
        case C_ORDER_NORMAL: orderClick(code, index, fy * vhhub::kRefH); break;
        case C_PROFILE_ORDER:
        case C_PROFILE_OVER:
        case C_PROFILE_NAME:
        case C_SET_DELETE: changeShelf(code, index); break;
        case C_FINDING:
            if (index >= 2048) {
                const auto found = findings();
                const int i = index - 2048;
                if (i >= 0 && static_cast<size_t>(i) < found.size() && entryOfFolder(found[static_cast<size_t>(i)].folder) >= 0)
                    openMod(found[static_cast<size_t>(i)].folder);
            } else g_findSel = index;
            break;
        case C_TOOL:
            if (index == 0) activateOption(MODS_LIBRARY_P, ROW_RELOAD);
            else if (index == 1) activateOption(MODS_LIBRARY_P, ROW_EXPORT);
            else if (index == 2) activateOption(MODS_LIBRARY_P, ROW_REPORT);
            else if (index == 3) selectMenuPage(MODS_BUILTIN_P);
            else if (index == 4) selectMenuPage(MODS_P);
            break;
        case C_RESET: {
            const size_t mi = modOfFolder(g_modFolder);
            if (mi >= g_lua.mods().size()) break;
            g_pendingReset = g_modFolder;
            ask(ROW_RESET_MOD, "Reset " + g_lua.mods()[mi]->name + "? Everything it saved is put aside: its settings and what you reached in it "
                               "(records, homes, money it keeps). The old file stays in its folder as store.before-reset.json.");
            break;
        }
        default: break;
    }
}
}  // namespace vhmodlib
