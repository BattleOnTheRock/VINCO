// MODS > Library > Made for other loaders: what lies in the mods folder and was not made for VINCO, what it is, why it does not run and what to
// do about it; and the switch of a native plugin, behind a plain warning. Pulled in by mod_library.inc where the lists are drawn. The work is in
// menu/foreign_host.cpp, the words are in menu/foreign_book.h.
// old names on purpose, whole file: it names the loaders those mods were made for
constexpr int kForeignShown = 9;        // files on screen
constexpr float kForeignPitch = 44.f;   // of a plugin's own rows
std::string g_foreignSel;               // the id of the chosen file
int g_foreignFirst = 0, g_foreignRow = 0;
bool g_foreignInRows = false;           // the keys are in the plugin's own rows
float g_foreignScroll = 0;
std::vector<VincoForeignRow> g_foreignRows;  // of the chosen one, a tenth of a second old at most

int foreignAt(const std::vector<vhforeign::Row>& rows) {
    for (size_t i = 0; i < rows.size(); ++i) if (rows[i].id == g_foreignSel) return static_cast<int>(i);
    return rows.empty() ? -1 : 0;
}
void readForeignRows(const vhforeign::Row& r) {
    static ULONGLONG next = 0;
    static std::string of;
    if (GetTickCount64() < next && of == r.id) return;
    next = GetTickCount64() + 100, of = r.id;
    g_foreignRows = r.on ? vhforeign::rowsOf(r.id) : std::vector<VincoForeignRow>();
}
void chooseForeign(const std::string& id) {
    if (id != g_foreignSel) g_foreignRow = 0, g_foreignScroll = 0, g_foreignInRows = false;
    g_foreignSel = id;
}
void switchForeign(const vhforeign::Row& r, int want) {  // -1: the other way
    const bool asksAgain = r.state == "Asks again";
    if (!r.can) return notify("It cannot be switched on: " + r.why);
    if (want == (r.on && !asksAgain)) return;
    if (r.on && !asksAgain) {
        vhforeign::switchOff(r.id);
        return notify(r.name + ": off");
    }
    g_foreignAsk = r.id;
    ask(ROW_FOREIGN_ON, "Switch on \"" + r.name + "\"? It is a program made by someone else. It can do everything on this PC that you can do: read, change and send your "
                        "files. VINC\xC3\x98 cannot check it or fence it in. Say yes only if you trust the place it comes from, and back up your save first.");
}
std::vector<std::string> optionsOf(const VincoForeignRow& r) {
    std::vector<std::string> out(1);
    for (const char* c = r.options; *c; ++c) {
        if (*c == '\n') out.emplace_back();
        else out.back() += *c;
    }
    return out;
}
void useForeignRow(int index, int dir) {  // dir 0: the row is pressed
    if (index < 0 || static_cast<size_t>(index) >= g_foreignRows.size()) return;
    VincoForeignRow& r = g_foreignRows[static_cast<size_t>(index)];
    if (r.item < 0) return;
    int to = r.value;
    switch (r.kind) {
        case VINCO_ROW_SWITCH: to = dir == 0 ? !r.value : dir > 0; break;
        case VINCO_ROW_CHOICE: to = vhhub::wrap(r.value + (dir < 0 ? -1 : 1), static_cast<int>(optionsOf(r).size())); break;
        case VINCO_ROW_SLIDER: to = std::clamp(r.value + (dir < 0 ? -1 : 1) * std::max(1, r.step), std::min(r.min, r.max), std::max(r.min, r.max)); break;
        case VINCO_ROW_LINK:  // all pages of a plugin are one below the other here: the cursor goes there
            for (size_t i = 0; dir >= 0 && i < g_foreignRows.size(); ++i)
                if (g_foreignRows[i].item < 0 && g_foreignRows[i].page == r.link) g_foreignRow = std::min(static_cast<int>(i) + 1, static_cast<int>(g_foreignRows.size()) - 1);
            return;
        case VINCO_ROW_ACTION: if (dir) return; break;
        default: return;
    }
    r.value = to;
    vhforeign::useRow(r.page, r.item, to);
}
void drawForeignRows(const Rect& area) {
    const int n = static_cast<int>(g_foreignRows.size());
    g_foreignRow = std::clamp(g_foreignRow, 0, std::max(0, n - 1));
    const int fits = std::max(1, static_cast<int>(area.h / kForeignPitch));
    int first = static_cast<int>(g_foreignScroll);
    if (g_foreignInRows) first = std::clamp(first, g_foreignRow - fits + 1, g_foreignRow);
    first = std::clamp(first, 0, std::max(0, n - fits));
    g_foreignScroll = static_cast<float>(first);
    float y = area.y;
    for (int i = first; i < n && i < first + fits; ++i, y += kForeignPitch) {
        const VincoForeignRow& row = g_foreignRows[static_cast<size_t>(i)];
        const vhlang::Shown label{row.label};  // the plugin's own words, as they are
        const Rect r{area.x, y, area.w - 12, kForeignPitch - 6};
        if (row.item < 0) {
            TC(fit(label, r.w, 13.5f), r.x + 2, r.y + 4, r.h, 13.5f, vhui::kMint);
            continue;
        }
        softR(r, mouseIn(r) ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
        if (g_foreignInRows && i == g_foreignRow) softFrame(r, vhui::kMint, vhui::kRadControl);
        const float xr = r.x + r.w - 12;
        std::string value;
        if (row.kind == VINCO_ROW_SWITCH) vhhub::switchGraphic(xr, r.y + r.h / 2, row.value != 0);
        else if (row.kind == VINCO_ROW_LINK || row.kind == VINCO_ROW_ACTION) TC("\xE2\x80\xBA", xr, r.y, r.h, 18, vhui::kMuted, 2);
        else if (row.kind == VINCO_ROW_SLIDER) value = std::to_string(row.value);
        else if (row.kind == VINCO_ROW_CHOICE)
            if (const auto all = optionsOf(row); row.value >= 0 && static_cast<size_t>(row.value) < all.size()) value = all[static_cast<size_t>(row.value)];
        float room = r.w - 90;
        if (row.kind != VINCO_ROW_INFO) hit(r, C_FOREIGN_ROW, i * 4);
        if (row.kind == VINCO_ROW_SLIDER || row.kind == VINCO_ROW_CHOICE) {
            const Rect less{xr - 160, r.y, 30, r.h}, more{xr - 24, r.y, 30, r.h};
            TC("\xE2\x80\xB9", less.x + 15, r.y, r.h, 18, vhui::kSoft, 1), TC("\xE2\x80\xBA", more.x + 15, r.y, r.h, 18, vhui::kSoft, 1);
            TC(fit(vhlang::Shown{value}, 100, 13), xr - 76, r.y, r.h, 13, vhui::kText, 1);
            hit(less, C_FOREIGN_ROW, i * 4 + 1), hit(more, C_FOREIGN_ROW, i * 4 + 2);
            room = r.w - 190;
        }
        TC(fit(label, room, 13.5f), r.x + 12, r.y, r.h, 13.5f, row.kind == VINCO_ROW_INFO ? vhui::kMuted : vhui::kText);
    }
    scrollBar(area, static_cast<float>(first) * kForeignPitch, static_cast<float>(n) * kForeignPitch);
}
uint32_t foreignColour(const vhforeign::Row& r) {
    if (r.state == "On") return vhui::kGreen;
    if (r.state == "Stopped") return vhui::kRed;
    return r.can && r.state != "Off" ? vhui::kAmber : vhui::kMuted;
}
void drawForeign() {
    const std::vector<vhforeign::Row> rows = vhforeign::list();
    const int n = static_cast<int>(rows.size()), sel = foreignAt(rows);
    if (sel >= 0) chooseForeign(rows[static_cast<size_t>(sel)].id);
    T("Made for other loaders", kMidX + 4, kY + 4, 20, vhui::kText);
    T(fit("Files in your mods folder that were not made for VINC\xC3\x98. None of them has been tried in the game with VINC\xC3\x98 yet.", kMidW - 20, 12.5f), kMidX + 4, kY + 32, 12.5f, vhui::kMuted);
    const float top = kY + kStripH + 8, w = kMidW - 12;
    g_foreignFirst = std::clamp(g_foreignFirst, 0, std::max(0, n - kForeignShown));
    for (int i = g_foreignFirst; i < n && i < g_foreignFirst + kForeignShown; ++i) {
        const vhforeign::Row& row = rows[static_cast<size_t>(i)];
        const Rect r{kMidX, top + static_cast<float>(i - g_foreignFirst) * 62.f, w, 56};
        const bool chosen = i == sel;
        softR(r, chosen ? vhui::kSelected : mouseIn(r) ? vhui::kCardAlt : vhui::kCard, vhui::kRadCard);
        if (chosen) softFrame(r, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadCard);
        hit(r, C_FOREIGN, i);
        float right = r.x + r.w - 14;
        if (row.can) {
            vhhub::switchGraphic(right, r.y + r.h / 2, row.on);
            hit({right - 60, r.y, 74, r.h}, C_FOREIGN_SWITCH, i);
            right -= 64;
        }
        right = chipLeft(right, r.y + 16, 24, foreignColour(row), row.state) - 12;
        T(fit(vhlang::Shown{row.name}, right - r.x - 20, 14.5f), r.x + 16, r.y + 9, 14.5f, vhui::kText);
        T(fit(row.kind, right - r.x - 20, 12.5f), r.x + 16, r.y + 32, 12.5f, vhui::kMuted);
    }
    scrollBar({kMidX, top, kMidW, kForeignShown * 62.f - 6}, static_cast<float>(g_foreignFirst) * 62.f, static_cast<float>(n) * 62.f);
    if (n == 0) {
        T(vhforeign::looking() || !g_luaLoaded ? "Looking through the mods folder" : "NOTHING FOUND", kMidX + 20, top + 16, 18, vhui::kAmber);
        float y = top + 50;
        for (const auto& line : wrap("Plugins for ViceHook, VISE and ScriptHook VI go into mods\\plugins, scripts for VISE and ViceHook into mods\\scripts. Then choose Look again. "
                                     "Scripts that VINC\xC3\x98 can run stand under All mods.", kMidW - 40, 14, 5)) {
            T(line, kMidX + 20, y, 14, vhui::kMuted);
            y += 22;
        }
    }
    const Rect c{kRightX, kY, kRightW, kH};
    column(c);
    const float x = c.x + 22, cw = c.w - 44;
    const Rect again{x, c.y + c.h - 54, 200, 38};
    static ULONGLONG asked = 0;
    static bool missing = false;
    if (const ULONGLONG now = GetTickCount64(); !asked || now - asked > 1000) asked = now, missing = vhforeign::partMissing();
    if (missing) {  // above the button, whatever is chosen
        float below = again.y - 96;
        for (const auto& line : wrap("Plugins need one more file, an extra download: VINCO-...-other-loaders.zip. The release page says when it is there. Lua scripts do not need it.", cw, 12.5f, 4)) {
            T(line, x, below, 12.5f, vhui::kAmber);
            below += 19;
        }
    }
    vhui::button(again, "LOOK AGAIN", vhui::kOutline, 12);
    hit(again, C_FOREIGN_LOOK);
    if (sel < 0) return;
    const vhforeign::Row& r = rows[static_cast<size_t>(sel)];
    readForeignRows(r);
    float y = c.y + 24;
    T(fit(vhlang::Shown{r.name}, cw, 19), x, y, 19, vhui::kText);
    T(fit(vhlang::Shown{say(r.kind) + "  \xC2\xB7  mods/" + r.path}, cw, 12.5f), x, y + 30, 12.5f, vhui::kMuted);
    y += 58;
    vhui::chipAt(x, y, 24, foreignColour(r), caps(r.state));
    y += 40;
    for (const auto& line : wrap(r.why, cw, 14, 6)) {
        T(line, x, y, 14, vhui::kSoft);
        y += 21;
    }
    if (!r.todo.empty()) {
        y += 8;
        vhui::kicker("What to do", x, y);
        y += 22;
        for (const auto& line : wrap(r.todo, cw, 13.5f, 5)) {
            T(line, x, y, 13.5f, vhui::kSoft);
            y += 20;
        }
    }
    if (!r.can) return;
    const bool waits = r.state == "Waits", on = r.on && r.state != "Asks again";
    if (!on) {
        y += 8;
        for (const auto& line : wrap("It stays off until you switch it on. A plugin is a program: it can do everything on this PC that you can do, and VINC\xC3\x98 cannot fence it in.", cw, 13, 4)) {
            T(line, x, y, 13, vhui::kAmber);
            y += 20;
        }
    }
    y += 12;
    const Rect b{x, y, 200, 42};
    if (waits) {
        const Rect all{x + 210, y, 200, 42};
        vhui::button(all, "START THEM NOW", vhui::kPrimary, 12);
        hit(all, C_SAFE_END);
    }
    vhui::button(b, on ? "SWITCH OFF" : "SWITCH ON", on ? vhui::kOutline : vhui::kPrimary, 12.5f);
    hit(b, C_FOREIGN_SWITCH, sel);
    y += 60;
    if (g_foreignRows.empty() || y + 100 > again.y) return;
    vhui::kicker("Its own rows", x, y);
    y += 24;
    drawForeignRows({x, y, cw + 12, again.y - y - (missing ? 108 : 12)});
}
void foreignInput(int dy, int dx, bool run, bool alt, int wheel) {
    const std::vector<vhforeign::Row> rows = vhforeign::list();
    const int sel = foreignAt(rows);
    if (sel < 0) return;
    if (alt) g_foreignInRows = !g_foreignInRows && !g_foreignRows.empty();
    if (g_foreignInRows && !g_foreignRows.empty()) {
        const int last = static_cast<int>(g_foreignRows.size()) - 1;
        const int step = dy ? dy : wheel ? (wheel > 0 ? -1 : 1) : 0;
        if (step) g_foreignRow = std::clamp(g_foreignRow + step, 0, last);
        while (step && g_foreignRow > 0 && g_foreignRow < last && g_foreignRows[static_cast<size_t>(g_foreignRow)].item < 0) g_foreignRow += step;  // over the headings
        if (dx) useForeignRow(g_foreignRow, dx);
        if (run) useForeignRow(g_foreignRow, 0);
        return;
    }
    if (dy || wheel) {
        const int to = std::clamp(sel + dy - wheel, 0, static_cast<int>(rows.size()) - 1);
        chooseForeign(rows[static_cast<size_t>(to)].id);
        g_foreignFirst = std::clamp(g_foreignFirst, to - kForeignShown + 1, to);
        return;
    }
    if (dx || run) switchForeign(rows[static_cast<size_t>(sel)], dx ? dx > 0 : -1);
}
void foreignClick(int code, int index) {
    if (code == C_FOREIGN_LOOK) return vhforeign::lookAgain();
    if (code == C_FOREIGN_ROW) {
        g_foreignRow = index / 4, g_foreignInRows = true;
        return useForeignRow(index / 4, index % 4 == 0 ? 0 : index % 4 == 1 ? -1 : 1);
    }
    const std::vector<vhforeign::Row> rows = vhforeign::list();
    if (index < 0 || static_cast<size_t>(index) >= rows.size()) return;
    chooseForeign(rows[static_cast<size_t>(index)].id);
    g_foreignInRows = false;
    if (code == C_FOREIGN_SWITCH) switchForeign(rows[static_cast<size_t>(index)], -1);
}
// From tickLua, behind the loading of the Lua mods and in every tick after it.
void foreignLoaded(bool first) {
    if (!first) return vhforeign::lookAgain();
    vhforeign::Around a;
    a.hook = vinco::hook;
    a.mods = scriptsFolder().parent_path().wstring(), a.data = dataFolder().wstring();
    a.safe = g_modStart.safe != ModStart::NOT;
    a.notify = [](const std::string& text) { notify(text); };
    a.log = [](const std::string& text) { logLine(("VINCO: " + text).c_str()); };
    a.event = [](const std::string& name, const std::string& json) { g_lua.event(name, json); };
    a.luaMods = [] {
        std::vector<std::string> out;
        for (const auto& m : g_lua.mods()) out.push_back(m->folder);
        return out;
    };
    vhforeign::begin(std::move(a));
}
void tickForeign() {
    vhforeign::tick();
    const std::string id = vhforeign::takeOpen();
    if (id.empty()) return;
    setMenuOpen(true);
    selectMenuPage(MODS_LIBRARY_P);
    g_screen = S_FOREIGN;
    chooseForeign(id);
}
