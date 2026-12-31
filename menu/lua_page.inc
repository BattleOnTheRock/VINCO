// The page of a Lua mod: its rows as rows of the menu. Included by platform_pages.inc, which has the state (g_luaMod, g_luaPage, LuaRowRef);
// tests/luamodpagetest.cpp runs this file over stand-ins.
void rebuildLuaPage();
void useLuaRow(const LuaRowRef& r) { g_lua.select(r.gen, r.mod, r.page, r.item); }  // the mod hears of it
void openLuaPage(uint32_t gen, int page) {  // another page of the same mod; below 0: its first one
    if (gen != g_lua.generation()) return;
    g_luaPage = page > 0 ? static_cast<size_t>(page) : 0;
    rebuildLuaPage();
}
void askLuaKey(const LuaRowRef& r) {  // the next key belongs to this row (onKey, tickLuaKeyCapture)
    g_luaKeyRow = r;
    g_luaKeyGot = 0;
    g_luaKeyAsk = true;
    notify("Press the new key (Backspace: none, Esc: keep)");
    rebuildLuaPage();
}
MenuRow luaNote(const std::string& text) {  // text over as many lines as it needs
    MenuRow n;
    n.caption = n.help = text;
    n.read.lines = true;
    return n;
}
// One row of the mod. The menu's row points at the mod's own value: HELD keeps that alive as long as the row is there.
// False: the row has no value to show, and there is none for it.
bool luaRow(const lh::Item& it, const LuaRowRef& at, std::vector<std::shared_ptr<void>>& held, MenuRow& row) {
    const auto withHelp = [&it](MenuRow i, const char* other) { return std::move(i).explain(it.help.empty() ? std::string(other) : it.help); };
    constexpr const char* kKept = "Changed at once and kept by the mod.";
    switch (it.kind) {
        case lh::Item::ACTION:
            row = withHelp(buttonFor(it.label, [at] { useLuaRow(at); }), "Runs at once. The mod's answer comes as a message.");
            if (!it.says.empty()) row.button.word = it.says;  // a text that is typed
            return true;
        case lh::Item::STATUS: {
            MenuRow i;
            i.caption = it.label;
            i.read.live = it.text;
            row = withHelp(std::move(i), "Shown live while this page is open.");
            return true;
        }
        case lh::Item::KEY: {
            row = buttonFor(it.label, [at] { askLuaKey(at); });
            row.button.word = g_luaKeyAsk && g_luaKeyRow == at ? "PRESS A KEY" : it.vk ? keyLabel(it.vk) : "NO KEY";
            row.help = (it.help.empty() ? "" : it.help + " ") +
                              "Works while the menu is closed. Press the button, then the new key: Backspace takes the key off, Esc keeps it.";
            return true;
        }
        case lh::Item::TOGGLE:
            if (!it.on) return false;
            held.push_back(it.on);
            row = withHelp(onOff(it.label, it.on.get(), [at](bool) { useLuaRow(at); }), kKept);
            return true;
        case lh::Item::CHOICE:
        case lh::Item::SLIDER:
            if (!it.value || it.options.empty()) return false;
            held.push_back(it.value);
            *it.value = std::clamp(*it.value, 0, static_cast<int>(it.options.size()) - 1);
            row = withHelp(oneOf(it.label, it.value.get(), it.options, [at](int) { useLuaRow(at); }), kKept);
            return true;
        case lh::Item::SECTION: row = headline(it.label); return true;
        case lh::Item::LINK: row = withHelp(buttonFor(it.label + "  >", [gen = at.gen, page = it.page] { openLuaPage(gen, page); }), kKept); return true;
        default: row = luaNote(it.label); return true;
    }
}
// What stands at the end of the first page of every mod: its guide, its switch, its version.
void addAboutThisMod(const lh::Mod& m, std::vector<MenuRow>& items) {
    items.push_back(headline("This mod"));
    // Read once, and again only when guide.txt is another file or half a minute has gone: this page is built anew with every change of a row.
    static vhonce::Stamp stamp;
    static std::string title, of;
    static std::vector<std::string> steps;
    static bool guide = false;
    if (!stamp.fresh(std::filesystem::path(m.dir) / L"guide.txt", vhonce::nowMs()) || of != m.name) of = m.name, guide = vhguide::readFile(m.dir, m.name, &title, &steps);
    if (guide) {
        MenuRow play = buttonFor("Guide in the game", [folder = m.folder] {
            for (const auto& mod : g_lua.mods())
                if (mod->folder == folder && vhguide::playMod(*mod)) return notify("Guide: close the menu (F4) to see it");
        });
        play.button.word = "START";
        items.push_back(std::move(play).explain("Plays the guide step by step on a card in the game. Some steps wait until you did what they say."));
    }
    MenuRow off = buttonFor("Switch this mod off", [folder = m.folder] { g_luaOffAsk = folder; });  // the next tick does it: this row is the mod's
    off.button.word = "OFF";
    items.push_back(std::move(off).explain("Takes back what the mod changed and gives its keys free. Its settings and records are kept. Its switch under MODS brings it back."));
    MenuRow version;
    version.caption = "Version";
    version.read.live = std::make_shared<std::string>((m.version.empty() ? "?" : m.version) + "  (in testing)");
    items.push_back(std::move(version));
    if (!guide) return;
    items.push_back(headline("How it works"));
    for (const std::string& step : steps) items.push_back(luaNote(vhguide::plainStep(step, m)));
}
// The row an answer for a mod is typed into (vh.ask_text): the first on the page, and in sight.
void luaQuestionRow(const std::string& title) {
    std::vector<MenuRow>& rows = g_book.sheets[LUA_P].rows;
    rows.insert(rows.begin(), buttonFor(title, [] {}));
    if (static_cast<size_t>(LUA_P) < g_book.chosen.size()) g_book.chosen[LUA_P] = 0;
}
void rebuildLuaPage() {
    std::vector<MenuRow> items;
    std::vector<std::shared_ptr<void>> held;
    std::string title = "Lua Mod";
    const auto& mods = g_lua.mods();
    const lh::Mod* m = g_luaMod < mods.size() ? mods[g_luaMod].get() : nullptr;
    if (!m || !m->on || g_luaPage >= m->pages.size()) {
        MenuRow none;
        none.caption = "No mod page open";
        none.help = "Open a mod from its row under MODS.";
        items.push_back(std::move(none));
    } else {
        const uint32_t gen = g_lua.generation();
        const lh::ModPage& page = m->pages[g_luaPage];
        title = page.heading.empty() || page.heading == m->name ? m->name : m->name + ": " + page.heading;
        if (g_luaPage) {
            const std::string& first = m->pages[0].heading;
            items.push_back(buttonFor("< " + (first.empty() ? m->name : first), [gen] { openLuaPage(gen, 0); }));
        }
        for (size_t i = 0; i < page.rows.size(); ++i) {
            MenuRow row;
            if (luaRow(page.rows[i], {gen, g_luaMod, g_luaPage, i}, held, row)) items.push_back(std::move(row));
        }
        if (page.rows.empty()) {
            MenuRow empty;
            empty.caption = "(empty page)";
            empty.help = "The mod added no items here.";
            items.push_back(std::move(empty));
        }
        if (!g_luaPage) addAboutThisMod(*m, items);
    }
    g_book.sheets[LUA_P].heading = title;
    replacePageItems(LUA_P, std::move(items));
    g_luaHeld.swap(held);  // the values of the rows before go here, after those rows
    // Somebody is just typing: what he types is shown in the first row, whichever page of a mod comes meanwhile.
    if (g_textEditPage == LUA_P) luaQuestionRow(g_textEditLabel);
}
