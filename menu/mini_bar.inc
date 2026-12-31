// Mini bar: an optional second panel design (Settings > Panel > Panel style), 2026-12-16. The full-screen Control
// Center stays the default and is unchanged. The bar shows rows that exist on the pages, found by their label, so a
// row does exactly what it does there (same switch, same callback, same confirm question). Layout: mini_ui.h.
// Included by menu.cpp inside its anonymous namespace.
struct MiniEntry { int page; const char* label; const char* name; };  // name: shorter text for the bar, or nullptr
// 2026-12-21: a tab holds as many rows as make sense and scrolls; ten are on screen. More of what is used often, and
// a tab for the screen's own displays.
const char* const kMiniTabs[vhmini::kTabs] = {"Player", "Guns", "Car", "Travel", "World", "Guards", "HUD"};
const std::vector<MiniEntry> kMiniRows[vhmini::kTabs] = {
    {{PLAYER_P, "God mode", nullptr},
     {PLAYER_P, "Heal completely", "Heal"},
     {PLAYER_P, "Fill body armour now", "Fill armour"},
     {WANTED_P, "Never wanted", nullptr},
     {WANTED_P, "Clear wanted level", nullptr},
     {WANTED_P, "Police ignore you", nullptr},
     {PLAYER_P, "Unlimited stamina", nullptr},
     {PLAYER_P, "Fast run", nullptr},
     {PLAYER_P, "Super jump", nullptr},
     {PLAYER_P, "Infinite body armour", nullptr},
     {PLAYER_P, "No ragdoll", nullptr},
     {PLAYER_P, "Invisible", nullptr},
     {PLAYER_P, "Clean player (blood, dirt, wet, sweat)", "Clean player"},
     {CASH_P, "Cash amount", nullptr},
     {CASH_P, "Add cash to wallet (game inventory)", "Add cash"}},
    {{WEAPONS_P, "Weapon set", nullptr},
     {WEAPONS_P, "Give selected weapon set", "Give weapon set"},
     {WEAPONS_P, "Never reload", nullptr},
     {WEAPONS_P, "Infinite reserve ammo", nullptr},
     {WEAPONS_P, "Explosive ammo cheat (game's own)", "Explosive ammo"},
     {WEAPONS_P, "Fire ammo cheat (game's own)", "Fire ammo"},
     {WEAPONS_P, "One shot is enough", nullptr},
     {WEAPONS_P, "Weapon damage", nullptr}},
    {{VEHICLE_P, "Repair and clean", nullptr},
     {VEHICLE_P, "Indestructible", nullptr},
     {VEHICLE_P, "Auto repair", nullptr},
     {VEHICLE_P, "Back on its wheels", nullptr},
     {DRIVING_P, "Speed boost", nullptr},
     {DRIVING_P, "Infinite nitro (needs a nitro kit)", "Infinite nitro"},
     {DRIVING_P, "My vehicle", nullptr},
     {DRIVING_P, "Spawn selected vehicle", "Spawn my vehicle"},
     {VEHICLE_P, "Always strapped in", nullptr},
     {VEHICLE_P, "Fix tyres", nullptr},
     {DRIVING_P, "Infinite fuel (tank never drops)", "Infinite fuel"},
     {DRIVING_P, "Engine on", nullptr},
     {DRIVING_P, "Lock doors", nullptr},
     {DRIVING_P, "Unlock doors", nullptr},
     {DRIVING_P, "Police siren on / off", "Police siren"}},
    {{TELEPORT_P, "Go to your waypoint", nullptr},
     {TELEPORT_P, "Undo last teleport", nullptr},
     {TELEPORT_P, "Place", nullptr},
     {TELEPORT_P, "Go to place", nullptr},
     {TELEPORT_P, "Get into the closest vehicle", nullptr},
     {TELEPORT_P, "Visit the other character", nullptr},
     {DRIVING_P, "Auto-drive to the waypoint", nullptr},
     {DRIVING_P, "Stop auto-drive", nullptr},
     {TELEPORT_P, "Teleport forward onto the ground", "Teleport forward"}},
    {{TIME_P, "One hour later", nullptr},
     {TIME_P, "One hour earlier", nullptr},
     {TIME_P, "Stop the clock", nullptr},
     {TIME_P, "Game speed", nullptr},
     {WORLD_P, "Traffic", nullptr},
     {WORLD_P, "Pedestrians", nullptr},
     {WORLD_P, "Clear the area (50 m)", nullptr},
     {WANTED_P, "Everyone ignores you", nullptr},
     {WEATHER_P, "Weather", nullptr},
     {WEATHER_P, "Weather stays like this", nullptr},
     {WEATHER_P, "Let the game choose the weather", "Normal weather"},
     {MISC_P, "Freecam", nullptr}},
    {{SQUAD_P, "How many", nullptr},
     {SQUAD_P, "Hire security guards", nullptr},
     {SQUAD_P, "Recruit the nearest people", nullptr},
     {SQUAD_P, "Weapon set", nullptr},
     {SQUAD_P, "Give guards weapons again", "Give weapons again"},
     {SQUAD_P, "Attack what I aim at", nullptr},
     {SQUAD_P, "Follow me", nullptr},
     {SQUAD_P, "Dismiss all bodyguards", nullptr}},
    {{MISC_P, "Hide all widgets", nullptr},
     {MISC_P, "Skin for all widgets", "Skin for all"},
     {MISC_P, "Status widget", nullptr},
     {MISC_P, "Status widget layout", "Status layout"},
     {MISC_P, "Speedometer", nullptr},
     {MISC_P, "Trip computer (NUM 3)", "Trip computer"},
     {WEATHER_P, "Weather widget", nullptr},
     {MISC_P, "Navigation widget", "Navigation"},
     {MISC_P, "Wanted widget", nullptr},
     {MISC_P, "Weapon widget", nullptr},
     {MISC_P, "Mod meters widget", "Mod meters"},
     {MISC_P, "Crosshair", nullptr},
     {MISC_P, "Clean recording mode", nullptr},
     {MISC_P, "Arrange widgets on the screen", "Arrange widgets"}}};
int g_miniTab = 0, g_miniRow[vhmini::kTabs] = {}, g_miniFirst[vhmini::kTabs] = {};
int miniCount() { return static_cast<int>(kMiniRows[g_miniTab].size()); }

// The bar is on screen: the panel style alone decides, and it can change at any moment (round 31).
bool miniShown() { return g_panelStyle == 1; }
bool miniPlayThrough() { return miniShown() && g_miniPlay; }

// Index of the row on its page, by label without the Lab mark; -1 when the page does not have it.
int miniItem(const MiniEntry& e) {
    // Compared in place: the bar stays open while you play and asks for each row it shows in every frame; stripLab made a text for each
    // row of the page each time.
    static constexpr std::string_view kLab = "  [Lab]";
    const std::string_view wanted = e.label;
    const auto& items = g_book.sheets[static_cast<size_t>(e.page)].rows;
    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].read.heading) continue;
        std::string_view name = items[i].caption;
        if (name.size() >= kLab.size() && name.substr(name.size() - kLab.size()) == kLab) name.remove_suffix(kLab.size());
        if (name == wanted) return static_cast<int>(i);
    }
    return -1;
}

void miniActivate(int row, int direction) {
    if (row < 0 || row >= miniCount()) return;
    const MiniEntry& e = kMiniRows[g_miniTab][static_cast<size_t>(row)];
    const int item = miniItem(e);
    if (item < 0) return notify(std::string("Not available: ") + e.label);
    if (g_book.sheets[static_cast<size_t>(e.page)].rows[static_cast<size_t>(item)].held.locked)
        return notify("Locked: turn on SETTINGS > Labs first");
    activateOption(e.page, item, direction);
}

// Both designs switch at once, in either direction, while the menu is open (round 31, 2026-12-16): Settings > Panel
// style, MINI BAR in the header of the full screen, FULL SCREEN or NUM * on the bar. F4 opens the one used last.
bool g_miniSwitchHold = false;  // the press that switched is still down: the game must not see it

void applyPanelStyle() {
    saveTheme();
    if (miniShown()) {  // nothing of the full screen stays active behind the bar
        g_hubOpen = false;
        g_workspaceOpen = false;
        g_searchActive = false;
        clearGlobalSearch();
    }
    g_scrollDrag = {};
    if (!g_open) return;
    g_miniSwitchHold = true;
    overlaySetMouseMode(!miniPlayThrough());
}

void setPanelStyle(int style) {
    g_panelStyle = style;
    applyPanelStyle();
}

void miniFullMenu() {
    setPanelStyle(0);
    selectMenuPage(kMiniRows[g_miniTab][static_cast<size_t>(std::clamp(g_miniRow[g_miniTab], 0, miniCount() - 1))].page);
}

void handleMiniInput() {
    int& row = g_miniRow[g_miniTab];
    if (take(actBack)) return setMenuOpen(false);
    if (take(actLauncher)) return miniFullMenu();
    if (take(actSearch)) {
        miniFullMenu();
        g_globalSearchActive = true;
        return;
    }
    take(actNextPart);
    // NUM 7 left, NUM 9 right. With NumLock off NUM 9 arrives as Page Up (actGroupBefore); Page Down would be NUM 3: not used here.
    take(actGroupAfter);
    const bool right = take(actPageAfter), pageUp = take(actGroupBefore), left = take(actPageBefore);
    const int tab = right || pageUp ? 1 : left ? -1 : 0;
    if (tab) {
        g_miniTab = vhhub::wrap(g_miniTab + tab, vhmini::kTabs);
        return;
    }
    int move = take(actDown) ? 1 : take(actUp) ? -1 : 0;
    if (!miniPlayThrough()) move += wheelSteps();
    if (move) row = vhhub::wrap(row + move, miniCount());
    int& first = g_miniFirst[g_miniTab];  // the marked row stays on screen
    if (row < first) first = row;
    if (row >= first + vhmini::kRows) first = row - vhmini::kRows + 1;
    first = std::clamp(first, 0, std::max(0, miniCount() - vhmini::kRows));
    const int direction = takeSideways();
    if (take(actChoose)) miniActivate(row, 0);
    else if (direction) {  // left / right only change values, as in the full menu's value rows
        const MiniEntry& e = kMiniRows[g_miniTab][static_cast<size_t>(row)];
        const int item = miniItem(e);
        if (item >= 0 && g_book.sheets[static_cast<size_t>(e.page)].rows[static_cast<size_t>(item)].oneOf.at) miniActivate(row, direction);
    }
}

void miniRowClick(int shown, float xInRegion) {  // shown: the row on screen; xInRegion: 0..1 across the row
    const int row = g_miniFirst[g_miniTab] + shown;
    if (shown < 0 || shown >= vhmini::kRows || row >= miniCount()) return;
    g_miniRow[g_miniTab] = row;
    const vhhub::Rect r = vhmini::rowRect(shown), v = vhmini::valueRect(r);
    const float x = r.x + xInRegion * r.w;
    const MiniEntry& e = kMiniRows[g_miniTab][static_cast<size_t>(row)];
    const int item = miniItem(e);
    const bool value = item >= 0 && g_book.sheets[static_cast<size_t>(e.page)].rows[static_cast<size_t>(item)].oneOf.at;
    if (value && x < v.x) return;  // a click on the name of a value row only marks it
    miniActivate(row, value && x < v.x + v.w / 2 ? -1 : value ? 1 : 0);
}

void drawMiniBar() {
    vhmini::View view;
    view.tabs.assign(std::begin(kMiniTabs), std::end(kMiniTabs));
    view.tab = g_miniTab;
    const int count = miniCount(), first = std::clamp(g_miniFirst[g_miniTab], 0, std::max(0, count - vhmini::kRows));
    view.row = g_miniRow[g_miniTab] - first;
    view.first = first;
    view.total = count;
    view.mouse = !g_miniPlay;
    for (int i = first; i < count && i < first + vhmini::kRows; ++i) {
        const MiniEntry& e = kMiniRows[g_miniTab][static_cast<size_t>(i)];
        const int index = miniItem(e);
        vhmini::Row row;
        row.label = e.name ? e.name : e.label;
        row.kind = 5;
        if (index >= 0) {
            const MenuRow& item = g_book.sheets[static_cast<size_t>(e.page)].rows[static_cast<size_t>(index)];
            row.kind = itemRightKind(item);
            row.value = itemValueText(item);
            row.on = item.onOff.at && *item.onOff.at;
            // Only a row's own text: the general "toggle this on or off" lines say nothing here.
            if (i - first == view.row && (!item.help.empty() || item.oneOf.at == &g_loadout)) view.hint = selectedItemDescription(e.page, item);
            if (i - first == view.row && item.held.locked) view.hint = "Locked: turn on SETTINGS > Labs (Experimental features) to use it.";
        }
        view.rows.push_back(std::move(row));
    }
    vhmini::Kinds kinds;
    kinds.tab = HIT_MINI_TAB;
    kinds.row = HIT_MINI_ROW;
    kinds.full = HIT_MINI_FULL;
    kinds.close = HIT_MINI_CLOSE;
    kinds.backdrop = HIT_BACKDROP;
    vhmini::draw(view, kinds, addHit);
}

// What the game may not see while the menu is open. Mini bar with "keep playing": only the menu's own keys.
void blockInputForMenu() {
    if (g_miniSwitchHold && !closingInputHeld() && !keyDownRaw(VK_NUMPAD5) && !keyDownRaw(VK_CLEAR) && !keyDownRaw(VK_RETURN)) g_miniSwitchHold = false;
    // A confirm question does not take the wheel away either: it is answered with the menu keys.
    if (!miniPlayThrough() || g_miniSwitchHold) return blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE);
    for (int vk = VK_NUMPAD0; vk <= VK_DIVIDE; ++vk) blockGameKey(vk);
    for (int vk : {VK_F4, VK_ESCAPE, VK_PRIOR, VK_NEXT, VK_CLEAR, VK_HOME, VK_END, VK_INSERT, VK_DELETE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT})
        blockGameKey(vk);  // the numpad under its other names (NumLock off, Shift)
    for (int vk : g_secondKey)
        if (vk) blockGameKey(vk);
}
