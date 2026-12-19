// Mini bar: an optional second panel design (Settings > Panel > Panel style), 2026-12-16. The full-screen Control
// Center stays the default and is unchanged. The bar shows rows that exist on the pages, found by their label, so a
// row does exactly what it does there (same switch, same callback, same confirm question). Layout: mini_ui.h.
// Included by menu.cpp inside its anonymous namespace.
struct MiniEntry { int page; const char* label; const char* name; };  // name: shorter text for the bar, or nullptr
const char* const kMiniTabs[vhmini::kTabs] = {"Player", "Guns", "Car", "Travel", "World", "Guards"};
const MiniEntry kMiniRows[vhmini::kTabs][vhmini::kRows] = {
    {{PLAYER_P, "God mode", nullptr},
     {PLAYER_P, "Heal and restore vitals", "Heal"},
     {WANTED_P, "Never wanted", nullptr},
     {WANTED_P, "Clear wanted level", nullptr},
     {WANTED_P, "Police ignore you", nullptr},
     {PLAYER_P, "Unlimited stamina", nullptr},
     {PLAYER_P, "Fast run", nullptr},
     {PLAYER_P, "Super jump", nullptr}},
    {{WEAPONS_P, "Weapon set", nullptr},
     {WEAPONS_P, "Give selected weapon set", "Give weapon set"},
     {WEAPONS_P, "Infinite ammo (no reload)", nullptr},
     {WEAPONS_P, "Infinite reserve ammo", nullptr},
     {WEAPONS_P, "Explosive ammo cheat (game's own)", "Explosive ammo"},
     {WEAPONS_P, "Fire ammo cheat (game's own)", "Fire ammo"},
     {WEAPONS_P, "One-shot kills (aimed target)", "One-shot kills"},
     {WEAPONS_P, "Weapon damage", nullptr}},
    {{VEHICLE_P, "Repair and clean", nullptr},
     {VEHICLE_P, "Indestructible", nullptr},
     {VEHICLE_P, "Auto repair", nullptr},
     {VEHICLE_P, "Flip upright", nullptr},
     {DRIVING_P, "Speed boost", nullptr},
     {DRIVING_P, "Infinite nitro (needs a nitro kit)", "Infinite nitro"},
     {DRIVING_P, "My vehicle", nullptr},
     {DRIVING_P, "Spawn selected vehicle", "Spawn my vehicle"}},
    {{TELEPORT_P, "To map waypoint", "Teleport to waypoint"},
     {TELEPORT_P, "Undo last teleport", nullptr},
     {TELEPORT_P, "Place", nullptr},
     {TELEPORT_P, "Go to place", nullptr},
     {TELEPORT_P, "Into the nearest vehicle", nullptr},
     {TELEPORT_P, "To the other character", nullptr},
     {DRIVING_P, "Auto-drive to the waypoint", nullptr},
     {DRIVING_P, "Stop auto-drive", nullptr}},
    {{TIME_P, "Hour +1", nullptr},
     {TIME_P, "Hour -1", nullptr},
     {TIME_P, "Freeze clock", nullptr},
     {TIME_P, "Game speed", nullptr},
     {WORLD_P, "Traffic", nullptr},
     {WORLD_P, "Pedestrians", nullptr},
     {WORLD_P, "Clear the area (50 m)", nullptr},
     {WANTED_P, "Everyone ignores you", nullptr}},
    {{SQUAD_P, "How many", nullptr},
     {SQUAD_P, "Hire security guards", nullptr},
     {SQUAD_P, "Recruit the nearest people", nullptr},
     {SQUAD_P, "Weapon set", nullptr},
     {SQUAD_P, "Give guards weapons again", "Give weapons again"},
     {SQUAD_P, "Attack what I aim at", nullptr},
     {SQUAD_P, "Follow me", nullptr},
     {SQUAD_P, "Dismiss all bodyguards", nullptr}}};
int g_miniTab = 0, g_miniRow[vhmini::kTabs] = {};

// The bar is on screen: the panel style alone decides, and it can change at any moment (round 31).
bool miniShown() { return g_panelStyle == 1; }
bool miniPlayThrough() { return miniShown() && g_miniPlay; }

// Index of the row on its page, by label without the Lab mark; -1 when the page does not have it.
int miniItem(const MiniEntry& e) {
    const auto& items = g_pages[static_cast<size_t>(e.page)].items;
    for (size_t i = 0; i < items.size(); ++i)
        if (!items[i].header && vhui::stripLab(items[i].label) == e.label) return static_cast<int>(i);
    return -1;
}

void miniActivate(int row, int direction) {
    if (row < 0 || row >= vhmini::kRows) return;
    const MiniEntry& e = kMiniRows[g_miniTab][row];
    const int item = miniItem(e);
    if (item < 0) return notify(std::string("Not available: ") + e.label);
    if (g_pages[static_cast<size_t>(e.page)].items[static_cast<size_t>(item)].disabled)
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
    selectMenuPage(kMiniRows[g_miniTab][g_miniRow[g_miniTab]].page);
}

void handleMiniInput() {
    int& row = g_miniRow[g_miniTab];
    if (take(K_BACK)) return setMenuOpen(false);
    if (take(K_HUB)) return miniFullMenu();
    if (take(K_SEARCH)) {
        miniFullMenu();
        g_globalSearchActive = true;
        return;
    }
    take(K_ALT);
    // NUM 7 left, NUM 9 right. With NumLock off NUM 9 arrives as Page Up (K_PREV); Page Down would be NUM 3: not used here.
    take(K_NEXT);
    const bool right = take(K_TAB_NEXT), pageUp = take(K_PREV), left = take(K_TAB_PREV);
    const int tab = right || pageUp ? 1 : left ? -1 : 0;
    if (tab) {
        g_miniTab = vhhub::wrap(g_miniTab + tab, vhmini::kTabs);
        return;
    }
    int move = take(K_DOWN) ? 1 : take(K_UP) ? -1 : 0;
    if (!miniPlayThrough()) move += wheelSteps();
    if (move) row = vhhub::wrap(row + move, vhmini::kRows);
    const int direction = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
    if (take(K_SELECT)) miniActivate(row, 0);
    else if (direction) {  // left / right only change values, as in the full menu's value rows
        const MiniEntry& e = kMiniRows[g_miniTab][row];
        const int item = miniItem(e);
        if (item >= 0 && g_pages[static_cast<size_t>(e.page)].items[static_cast<size_t>(item)].value) miniActivate(row, direction);
    }
}

void miniRowClick(int row, float xInRegion) {  // xInRegion: 0..1 across the row
    if (row < 0 || row >= vhmini::kRows) return;
    g_miniRow[g_miniTab] = row;
    const vhhub::Rect r = vhmini::rowRect(row), v = vhmini::valueRect(r);
    const float x = r.x + xInRegion * r.w;
    const MiniEntry& e = kMiniRows[g_miniTab][row];
    const int item = miniItem(e);
    const bool value = item >= 0 && g_pages[static_cast<size_t>(e.page)].items[static_cast<size_t>(item)].value;
    if (value && x < v.x) return;  // a click on the name of a value row only marks it
    miniActivate(row, value && x < v.x + v.w / 2 ? -1 : value ? 1 : 0);
}

void drawMiniBar() {
    vhmini::View view;
    view.tabs.assign(std::begin(kMiniTabs), std::end(kMiniTabs));
    view.tab = g_miniTab;
    view.row = g_miniRow[g_miniTab];
    view.mouse = !g_miniPlay;
    for (int i = 0; i < vhmini::kRows; ++i) {
        const MiniEntry& e = kMiniRows[g_miniTab][i];
        const int index = miniItem(e);
        vhmini::Row row;
        row.label = e.name ? e.name : e.label;
        row.kind = 5;
        if (index >= 0) {
            const Item& item = g_pages[static_cast<size_t>(e.page)].items[static_cast<size_t>(index)];
            row.kind = itemRightKind(item);
            row.value = itemValueText(item);
            row.on = item.flag && *item.flag;
            // Only a row's own text: the general "toggle this on or off" lines say nothing here.
            if (i == view.row && (!item.description.empty() || item.value == &g_loadout)) view.hint = selectedItemDescription(e.page, item);
            if (i == view.row && item.disabled) view.hint = "Locked: turn on SETTINGS > Labs (Experimental features) to use it.";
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
