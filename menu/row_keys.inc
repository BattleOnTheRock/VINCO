// Row keys (2026-12-21): a key of your own, also with Ctrl, Alt or Shift, that runs a menu row while the menu is closed.
// A row is remembered like a pin ("GROUP / Tab", tab, row label), a
// merged row with the control that was chosen. Kept in VINCO_RowKeys.ini. Rows that ask first or carry a risk are refused.
namespace vhkeys {
enum { CTRL = 1, ALT = 2, SHIFT = 4 };
struct RowKey { int vk = 0, mods = 0, when = 0; std::string row, part; };  // when: 0 always, 1 on foot, 2 in a vehicle
constexpr size_t kMost = 24;
KeptFile g_file;
std::deque<RowKey> g_keys;  // a deque: the page's choice rows point into it
std::mutex g_lock;
std::vector<std::pair<int, int>> g_pressed;  // onKey -> tick
std::atomic<int> g_capture{0}, g_got{0};     // 1: the next key belongs to g_want
RowKey g_want;
bool g_dirty = false;
bool g_pageBehind = false;  // the page was built while another program held the file
int g_pickRow = 0;

int modsNow() {
    return (keyDownRaw(VK_CONTROL) ? CTRL : 0) | (keyDownRaw(VK_MENU) ? ALT : 0) | (keyDownRaw(VK_SHIFT) ? SHIFT : 0);
}
bool isModifier(int vk) {
    return vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT || (vk >= VK_LSHIFT && vk <= VK_RMENU) || vk == VK_LWIN || vk == VK_RWIN;
}
std::string keyText(int vk, int mods) {
    return std::string(mods & CTRL ? "Ctrl + " : "") + (mods & ALT ? "Alt + " : "") + (mods & SHIFT ? "Shift + " : "") + vkName(vk);
}
std::string rowText(const RowKey& k) {
    const size_t tab = k.row.find('\t');
    return (tab == std::string::npos ? k.row : k.row.substr(tab + 1)) + (k.part.empty() ? "" : " \xE2\x80\xBA " + k.part);
}
bool write() {  // false: the player was told that it did not work
    std::string text = "# VINCO row keys: virtual key, modifiers (1 Ctrl, 2 Alt, 4 Shift), when (0 always, 1 on foot, 2 in a vehicle), page or tab, row, control\n";
    for (const RowKey& k : g_keys)
        text += std::to_string(k.vk) + "\t" + std::to_string(k.mods) + "\t" + std::to_string(k.when) + "\t" + k.row + "\t" + k.part + "\n";
    if (g_file.write(menuFile(L"VINCO_RowKeys.ini"), text)) return true;
    notify("Row keys: VINCO_RowKeys.ini could not be written");
    return false;
}
bool read() {  // false: the keys in the file are not known yet, so none may be added
    const bool known = g_file.read(menuFile(L"VINCO_RowKeys.ini"), [](std::string_view line) {
        const std::vector<std::string> f = textcore::splitTabs(line);
        if (f.size() < 5 || g_keys.size() >= kMost) return;
        RowKey k{std::atoi(f[0].c_str()), std::atoi(f[1].c_str()) & 7, std::clamp(std::atoi(f[2].c_str()), 0, 2), rdPinToday(f[3], f[4]), f.size() > 5 ? rdLabelToday(f[5]) : ""};
        if (k.vk > 7 && k.vk < 256 && !isModifier(k.vk)) g_keys.push_back(std::move(k));
    });
    static bool told = false;
    if (!known && !std::exchange(told, true)) logLine("VINCO: VINCO_RowKeys.ini cannot be read just now: no row keys until it can, and the file is left alone");
    return known;
}

// The control a row key runs, or null with the reason.
MenuRow* target(const RowKey& k, std::string* why) {
    int page = -1, index = -1;
    if (!rdKeyRow(k.row, page, index)) return *why = "the row is not in the menu any more", nullptr;
    MenuRow& it = g_book.sheets[static_cast<size_t>(page)].rows[static_cast<size_t>(index)];
    MenuRow* leaf = nullptr;
    if (!it.stands.parts.empty()) {
        for (const RdPart& p : it.stands.parts)
            if (p.kind != 3 && (p.text.empty() ? p.label : p.text) == k.part) leaf = rdPartTarget(p);
    } else {
        leaf = rdRefTarget(it);
    }
    if (!leaf) return *why = "the row is not available right now", nullptr;
    if (leaf->opens >= 0) return *why = "the row only opens a page", nullptr;
    if (!leaf->held.reach.empty() || !leaf->held.question.empty()) return *why = "a row that asks first or can change your save stays in the menu", nullptr;
    if (!leaf->onOff.at && !leaf->oneOf.at && !leaf->button.run) return *why = "the row has nothing to run", nullptr;
    return leaf;
}
void run(const RowKey& k) {
    const bool inCar = myVehicle().valid();
    if ((k.when == 1 && inCar) || (k.when == 2 && !inCar)) return;
    std::string why;
    MenuRow* t = target(k, &why);
    if (!t) return notify(rowText(k) + ": " + why);
    if (t->held.locked) return notify(rowText(k) + (t->held.lab ? ": a Lab row, SETTINGS > Labs is OFF" : ": not available in this build"));
    logLine(("VINCO: row key " + keyText(k.vk, k.mods) + ": " + rowText(k)).c_str());
    const ByYourHand hand;
    if (t->onOff.at) {
        const bool want = *t->onOff.at = !*t->onOff.at;
        const std::string row = rowText(k);
        callRow(t->onOff.then, want);  // it may build the page again, and it may refuse: then the switch stands as before
        const MenuRow* const now = target(k, &why);
        notify(row + ((now && now->onOff.at ? *now->onOff.at : want) ? ": ON" : ": OFF"));
    } else if (t->oneOf.at && !t->oneOf.texts.empty()) {
        *t->oneOf.at = (*t->oneOf.at + 1) % static_cast<int>(t->oneOf.texts.size());
        const std::string said = rowText(k) + ": " + t->oneOf.texts[static_cast<size_t>(*t->oneOf.at)];
        callRow(t->oneOf.then, *t->oneOf.at);
        notify(said);
    } else if (t->button.run) {
        const auto run_ = t->button.run;
        run_();
    }
}

std::string refusal(int vk, int mods) {
    if (vk == VK_F4 || (g_secondKey[actMenu] && vk == g_secondKey[actMenu])) return "it opens the menu";
    if (vk == VK_INSERT) return "Insert reloads the plugins";
    if (vk >= VK_F5 && vk <= VK_F10) return "F5 to F10 belong to the game layer (VODKA, Larp)";
    if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_ESCAPE || vk == VK_RETURN) return "the game needs it";
    if (vk == VK_TAB && (mods & ALT)) return "Windows needs it";
    for (const RowKey& k : g_keys) if (k.vk == vk && k.mods == mods) return "it already runs " + rowText(k);
    return "";
}
// Starts with a row of the menu (NUM - on a row, or the page's "Set a key" row).
void ask(int page, int index) {
    if (!read()) return notify("Row keys: VINCO_RowKeys.ini could not be written");  // before the player looks for a key
    if (g_keys.size() >= kMost) return notify("Row keys: 24 is the most - take one off first (SETTINGS > Menu > Keys)");
    if (page == MAIN) {  // on Home: the row it points at
        const MenuRow* t = index >= 0 && static_cast<size_t>(index) < g_book.sheets[MAIN].rows.size() ? rdRefTarget(g_book.sheets[MAIN].rows[static_cast<size_t>(index)]) : nullptr;
        int p = -1, i = -1;
        if (!t || !rdLocate(t, p, i)) return;
        page = p, index = i;
    }
    if (page < 0 || rdIsStorage(page) || static_cast<size_t>(page) >= g_book.sheets.size()) return;
    const auto& items = g_book.sheets[static_cast<size_t>(page)].rows;
    if (index < 0 || static_cast<size_t>(index) >= items.size() || items[static_cast<size_t>(index)].read.heading) return;
    const MenuRow& it = items[static_cast<size_t>(index)];
    RowKey k;
    k.row = rdRowKey(page, index);
    if (!it.stands.parts.empty()) {
        int focus = std::clamp(rdFocusFor(page, index, it), 0, static_cast<int>(it.stands.parts.size()) - 1);
        if (it.stands.parts[static_cast<size_t>(focus)].kind == 1) focus = rdPrimary(it);  // a value: the row's first button
        const RdPart& p = it.stands.parts[static_cast<size_t>(focus)];
        k.part = p.text.empty() ? p.label : p.text;
    }
    std::string why;
    if (!target(k, &why)) return notify("Row keys: " + rowText(k) + " - " + why);
    g_want = k;
    g_got = 0;
    g_capture = 1;
    notify("Press the key for \"" + rowText(k) + "\" (with Ctrl, Alt or Shift if you like, Esc cancels)");
}
// In onKey. True: the key was taken by the capture.
bool onKeyDown(int vk, bool repeat, bool menuOpen) {
    if (menuOpen) {
        if (!g_capture.load() || isModifier(vk)) return false;
        if (vk == VK_F4) { g_capture = 0; return false; }
        if (!g_got.load()) g_got = vk | (modsNow() << 8);
        return true;
    }
    if (repeat || isModifier(vk)) return false;
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_pressed.size() < 8) g_pressed.emplace_back(vk, modsNow());
    return false;
}
void forget() {  // presses that nobody has run yet
    std::lock_guard<std::mutex> lock(g_lock);
    g_pressed.clear();
}
void page(std::vector<MenuRow>& items) {  // the rows of SETTINGS > Menu > Keys
    g_pageBehind = !read();
    items.push_back(headline("Keys for menu rows (menu closed)"));
    std::vector<std::string> names;
    rdLoadPins();
    for (const std::string& pin : g_rdPins) { RowKey k; k.row = pin; names.push_back(rowText(k)); }
    if (names.empty()) names.push_back("(pin a row to Home first)");
    g_pickRow = std::clamp(g_pickRow, 0, static_cast<int>(names.size()) - 1);
    items.push_back(oneOf("Pinned row", &g_pickRow, names).explain(
        "Your rows on Home. Any other row works too: put the cursor on it and press NUM - (minus)."));
    items.push_back(buttonFor("Set a key for it", [] {
        int p = -1, i = -1;
        if (static_cast<size_t>(g_pickRow) >= g_rdPins.size() || !rdKeyRow(g_rdPins[static_cast<size_t>(g_pickRow)], p, i))
            return notify("Row keys: pin a row to Home first (right click or NUM +)");
        ask(p, i);
    }).explain("Then press the key, alone or with Ctrl, Alt or Shift. With the menu closed it runs the row: a switch turns on or "
        "off, a value goes to the next one, a button is pressed. A row with several controls takes the marked one. Rows "
        "that ask first or can change your save are refused. The game sees the key too, so pick one it does not use. "
        "In testing."));
    for (size_t n = 0; n < g_keys.size(); ++n) {
        RowKey& k = g_keys[n];
        items.push_back(oneOf(keyText(k.vk, k.mods) + ":  " + rowText(k), &k.when, {"Always", "On foot", "In a vehicle", "Take it off"},
            [](int) { g_dirty = true; }).explain("When this key works, or take it off. Kept in VINCO_RowKeys.ini."));
    }
}
void tick() {
    const vhpanels::ByPlayer answer;  // a key of a row was pressed
    static ULONGLONG look = 0;
    if ((g_pageBehind || !g_file.known()) && GetTickCount64() >= look) {
        look = GetTickCount64() + 1000;  // a file that is held is not opened again in every tick
        if (read() && g_pageBehind) rebuildKeysPage();
    }
    if (const int got = g_got.exchange(0)) {
        g_capture = 0;
        const int vk = got & 0xFF, mods = got >> 8 & 7;
        const std::string why = vk == VK_ESCAPE ? "cancelled" : refusal(vk, mods);
        if (!why.empty()) {
            notify("Row keys: " + (vk == VK_ESCAPE ? why : keyText(vk, mods) + " refused - " + why));
        } else {
            g_want.vk = vk, g_want.mods = mods;
            g_keys.push_back(g_want);
            const bool kept = write();
            rebuildKeysPage();
            if (kept) notify(keyText(vk, mods) + " now runs \"" + rowText(g_want) + "\" while the menu is closed");
        }
    }
    if (g_capture.load() && !g_open) g_capture = 0;
    if (g_dirty) {
        g_dirty = false;
        std::deque<RowKey> keep;
        for (RowKey& k : g_keys) if (k.when != 3) keep.push_back(k);
        const bool gone = keep.size() != g_keys.size();
        if (gone) g_keys.swap(keep);
        const bool kept = write();
        if (gone) {
            rebuildKeysPage();
            if (kept) notify("Row keys: taken off");
        }
    }
    std::vector<std::pair<int, int>> keys;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        keys.swap(g_pressed);
    }
    for (const auto& [vk, mods] : keys)
        for (const RowKey& k : g_keys)
            if (k.vk == vk && k.mods == mods) { run(k); break; }
}
}  // namespace vhkeys
