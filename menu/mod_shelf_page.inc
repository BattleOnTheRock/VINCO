// MODS > Library as a mod manager: what the page of mod_shelf.h shows and what a click on it does. Pulled in by mod_library.inc.
vhshelf::View g_manager;
bool g_shelfMore = false;                       // the right column: everything about the mod instead of its picture
void shelfHit(const Rect& r, int what, int index) { hit(r, C_SHELF + what, index); }

// preview.png in a mod's folder, up to 4 MB, read once: its picture in the list. No file: the sign of its category.
int modPicture(const std::string& folder) {
    static std::map<std::string, int> known;
    if (const auto it = known.find(folder); it != known.end()) return it->second;
    int texture = -1;
    const size_t mi = modOfFolder(folder);
    if (mi < g_lua.mods().size()) {
        const auto file = std::filesystem::path(g_lua.mods()[mi]->dir) / L"preview.png";
        std::error_code ec;
        const auto size = std::filesystem::file_size(file, ec);
        if (!ec && size > 0 && size <= 4u * 1024 * 1024) texture = createTexture(file.u8string().c_str());
    }
    return known[folder] = texture;
}
vhshelf::Mod shelfMod(const vhmods::Entry& e) {
    vhshelf::Mod m;
    m.name = e.name, m.version = e.version, m.category = e.category;
    m.line = e.failed ? "Off: " + vhmods::scrubPaths(e.error) : e.summary;
    m.on = e.on, m.waits = e.waits, m.failed = e.failed, m.favourite = e.favourite, m.ours = e.builtIn;
    m.picture = modPicture(e.folder);
    m.tags.push_back({e.part ? e.hostName : e.category, vhshelf::categoryColour(e.part ? "Bundles" : e.category)});
    if (e.bundle && e.parts && !e.failed) m.tags.push_back({std::to_string(e.partsOn) + " of " + std::to_string(e.parts) + " parts on", vhui::kBlue});
    const vhmods::Mark mark = vhmods::markOf(e);
    if (mark != vhmods::M_NONE && mark != vhmods::M_ERROR && mark != vhmods::M_WAITS && mark != vhmods::M_BUNDLE) m.tags.push_back({vhmods::markText(mark), markColour(mark)});
    else if (e.maturity == "testing") m.tags.push_back({"In testing", vhui::kMuted});
    return m;
}
constexpr int kShelfScreens[] = {S_LIST, S_ORDER, S_SETS, S_FOREIGN, S_CHECK};
constexpr int kShelfViews[] = {vhmods::V_ALL, vhmods::V_ON, vhmods::V_OFF, vhmods::V_PROBLEMS, vhmods::V_FAVOURITES};  // by the numbers of its filters

// The frame: in place of the menu's own column, header and tabs. Before drawLibrary().
void drawShelfFrame(const std::string& closeKey) {
    ensureIndex();
    vhshelf::View& v = g_manager;
    v = {};
    v.tabs = {"My mods", "Order of loading", "Profiles", "Other loaders", "Check mods"};
    for (int i = 0; i < 5; ++i)
        if (kShelfScreens[i] == g_screen) v.tab = i;
    v.on = countView(vhmods::V_ON), v.off = countView(vhmods::V_OFF), v.errors = countView(vhmods::V_PROBLEMS);
    if (const int home = entryOfFolder("better-life"); home >= 0) {
        const vhmods::Entry& e = g_ix.entries[static_cast<size_t>(home)];
        v.home = e.name, v.parts = e.parts, v.partsOn = e.on ? e.partsOn : 0;
    }
    const bool list = g_screen == S_LIST;
    v.categories.push_back({"All mods", countCategory({}), list && g_category.empty()});
    for (int c = 0; c < vhmods::kCategoryCount; ++c) {
        const std::string name = vhmods::kCategories[c].name;
        if (const int n = countCategory(name); n || g_category == name) v.categories.push_back({name, n, list && g_category == name});
    }
    v.filters = {0, 1, 2, 3, 4}, v.filterNames = {"All mods", "On", "Off", "Problems", "Favourites"};
    for (int i = 0; i < 5; ++i)
        if (kShelfViews[i] == g_view) v.filter = i;
    static const char* const kSorts[] = {"Category", "Name", "Switched on first", "Favourites first"};
    static const char* const kOrigins[] = {"All", "Built-in", "From others"};
    v.sort = kSorts[std::clamp(g_lib.sort, 0, vhmods::kSortCount - 1)], v.origin = kOrigins[std::clamp(g_origin, 0, vhmods::kOriginCount - 1)];
    v.search = searchText(), v.searchOn = g_searchOn.load(), v.caret = caretOn();
    v.grid = g_lib.grid, v.single = g_lib.single, v.hasParts = !g_ix.bundles.empty();
    v.hints = footerHints(), v.closeKey = closeKey;
    int worst = 0;
    const auto found = findings();
    for (const Finding& f : found) worst = std::max(worst, f.level);
    v.state = found.empty() ? "No problems found" : found.size() == 1 ? "1 thing to look at: Check mods" : std::to_string(found.size()) + " things to look at: Check mods";
    v.stateColour = worst == 2 ? vhui::kRed : worst == 1 ? vhui::kAmber : vhui::kGreen;
    if (!mouseRef(v.mx, v.my)) v.mx = v.my = -1;
    vhshelf::drawFrame(v, shelfHit);
}
void drawShelf() {
    vhshelf::View& v = g_manager;
    const int n = static_cast<int>(g_rows.size()), cols = gridCols(), fits = rowsShown();
    int sel = selectedRow();
    if (sel < 0 && n > 0) sel = 0, g_selKey = g_ix.entries[static_cast<size_t>(g_rows[0])].key;
    g_first = std::clamp(g_first / cols * cols, 0, std::max(0, (n + cols - 1) / cols * cols - fits));
    v.first = g_first, v.total = n, v.chosen = sel - g_first;
    for (int i = g_first; i < n && i < g_first + fits; ++i) v.mods.push_back(shelfMod(g_ix.entries[static_cast<size_t>(g_rows[static_cast<size_t>(i)])]));
    if (n == 0)
        v.empty = !g_lua.mods().empty() ? "No mod matches. Clear the search, or choose All mods on the left."
                  : g_luaLoaded ? "No mod was found in mods\\scripts. The mods that come with VINC\xC3\x98 belong there, each in its own "
                                  "folder. Copy them from the release again, then use Reload all mods."
                                : "The mods start once you are in the game: a few seconds after a save has loaded they are listed here.";
    vhshelf::drawMods(v, shelfHit);
    const vhmods::Entry* ep = selectedEntry();
    if (!ep) {
        vhshelf::panel(vhshelf::kDetailPanel);
        return T("Choose a mod in the list.", kRightX + 22, kY + 24, 15, vhui::kMuted);
    }
    const vhmods::Entry& e = *ep;
    vhshelf::Detail d;
    d.mod = shelfMod(e);
    d.about = e.summary.empty() ? "This mod says nothing about itself." : e.summary;
    if (!e.version.empty()) d.facts.push_back({vhshelf::S_BOX, "Version", e.version});
    if (e.part) d.facts.push_back({vhshelf::S_CITY, "Part of", e.hostName});
    else d.facts.push_back({vhshelf::S_USER, "Author", e.author.empty() ? "unknown author" : e.author});
    d.facts.push_back({vhshelf::signOf(e.category), "Category", e.category});
    d.facts.push_back({vhshelf::S_CHECK, "Maturity", e.maturity == "testing" ? "In testing" : "Confirmed in the game"});
    d.open = e.part ? "Open bundle" : "Open settings";
    d.guide = e.hasGuide, d.more = g_shelfMore;
    auto [y, bottom] = vhshelf::drawDetail(v, d, shelfHit);
    const float x = kRightX + 22, w = kRightW - 44;
    if (g_shelfMore || e.failed || e.waits || !e.needs.empty()) return drawDetailBody(e, modOfFolder(e.folder), x, y, w, bottom);  // first what stands in its way
    vhshelf::drawAbilities(e.how, x, drawLinkShort(linkId(e), x, y, w, bottom), w, bottom);
}
void libraryClick(int arg, float fx, float fy);
void shelfClick(int what, int index) {
    using namespace vhshelf;
    const auto to = [](int code, int i) { libraryClick(code * 4096 + i, 0, 0); };
    switch (what) {
        case W_TAB: g_screen = kShelfScreens[std::clamp(index, 0, 4)], g_first = 0; break;
        case W_FILTER: g_screen = S_LIST, g_view = kShelfViews[std::clamp(index, 0, 4)], g_first = 0; break;
        case W_CATEGORY:
            if (static_cast<size_t>(index) < g_manager.categories.size()) {
                g_category = index ? g_manager.categories[static_cast<size_t>(index)].name : std::string();
                if (!index) g_view = vhmods::V_ALL;
                g_screen = S_LIST, g_first = 0;
            }
            break;
        case W_SEARCH: startSearch(); break;
        case W_SEARCH_CLEAR: to(C_SEARCH_CLEAR, 0); break;
        case W_ORIGIN: g_origin = (g_origin + 1) % vhmods::kOriginCount, g_first = 0; break;
        case W_SORT:
        case W_LAYOUT:
        case W_LOOK:
            if (!mayChangeLibrary()) break;
            if (what == W_SORT) g_lib.sort = (g_lib.sort + 1) % vhmods::kSortCount;
            else if (what == W_LAYOUT) g_lib.grid = index == 0;
            else g_lib.classic = !g_lib.classic;
            g_first = 0;
            saveLibrary();
            break;
        case W_ROW: to(C_ROW, index); break;
        case W_ROW_SWITCH: to(C_ROW_SWITCH, index); break;
        case W_ROW_STAR: to(C_ROW_STAR, index); break;
        case W_SINGLE: to(C_SINGLE, index); break;
        case W_HOME_MOD: openMod("better-life"); break;
        case W_OPEN: to(C_OPEN, 0); break;
        case W_GUIDE: to(C_GUIDE, 0); break;
        case W_MORE: g_shelfMore = !g_shelfMore; break;
        case W_MENU: selectMenuPage(MAIN); break;
        case W_CLOSE: setMenuOpen(false); break;
        default: break;
    }
}
