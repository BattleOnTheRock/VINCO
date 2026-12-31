// vh.row and vh.row_state (SPEC 1.9): a row of the menu by the names on the screen, with the same switch the player has.
// VincoLuaGame::runRow in platform_pages.inc hands on to useRow. Pulled in by forward/L-F.inc behind game_side.inc;
// tests/luarowstest.cpp runs it with the real host over a small menu. Script thread only.

namespace vhlua {

// The row that does the work: ROW in the tab TAB, or one control of a merged row, by its own name or as "Mix › PART". Null: none.
MenuRow* menuRow(const std::string& tab, const std::string& row) {
    MenuRow* leaf = nullptr;
    for (const RdTab& t : g_rdTabs) {
        if (t.name != tab || t.page < 0 || static_cast<size_t>(t.page) >= g_book.sheets.size()) continue;
        for (const MenuRow& it : g_book.sheets[static_cast<size_t>(t.page)].rows) {
            if (it.read.heading) continue;
            if (!it.stands.parts.empty()) {
                for (const RdPart& p : it.stands.parts)
                    if (p.kind != 3 && (it.caption + " \xE2\x80\xBA " + (p.text.empty() ? p.label : p.text) == row || vhui::stripLab(p.label) == row))
                        leaf = rdPartTarget(p);
            } else if (it.stands.page >= 0 && vhui::stripLab(it.caption) == row) {
                leaf = rdRefTarget(it);
            }
            if (leaf) return leaf;
        }
    }
    return nullptr;
}

// MODE: 0 use, 1 set to VALUE, 2 only read. STATE: a switch 0 or 1, a choice its place from 0, a button -1. False: WHY says why not.
// Never a risky row or one with a question, Lab rows only with Labs on.
bool useRow(const std::string& tab, const std::string& row, int mode, int value, int* state, std::string* why) {
    MenuRow* const leaf = menuRow(tab, row);
    if (!leaf) return *why = "no row \"" + row + "\" in the tab \"" + tab + "\"", false;
    if (!leaf->held.reach.empty() || !leaf->held.question.empty()) return *why = "risky or confirmed rows can only be used in the menu", false;
    if (leaf->held.locked && !leaf->held.lab) return *why = "the row is not available", false;
    if (leaf->held.lab && !g_labsEnabled) return *why = "a Lab row: SETTINGS > Labs > Experimental features is OFF", false;
    if (mode != 2 && !(mode == 1 && leaf->onOff.at && !value) && !vhsaves::rowMay(*leaf, why)) return false;
    // The menu looks for updates only when the player says so (docs/PRIVACY.md): no mod says it for them.
    if (mode != 2 && asksForUpdates(*leaf))
        return *why = "the search for updates is the player's own", false;
    const std::string line = "VINCO: lua: row " + tab + " > " + row;
    // The row's own function may build its page again, and LEAF with everything in it is gone then: from there on only copies count.
    // What came of it says the row that stands there now (the function may have refused), or what was wanted when there is none.
    if (leaf->onOff.at) {
        bool on = *leaf->onOff.at;
        const bool want = mode == 1 ? value != 0 : !on;
        if (mode != 2 && want != on) {
            *leaf->onOff.at = want;
            if (want) g_rdByMod.insert(leaf->onOff.at); else g_rdByMod.erase(leaf->onOff.at);
            callRow(leaf->onOff.then, want);
            logLine((line + (want ? " = ON" : " = OFF")).c_str());
            const MenuRow* const now = menuRow(tab, row);
            on = now && now->onOff.at ? *now->onOff.at : want;
        }
        *state = on ? 1 : 0;
        *why = "switch";
        return true;
    }
    if (leaf->oneOf.at && !leaf->oneOf.texts.empty()) {
        int at = *leaf->oneOf.at, count = static_cast<int>(leaf->oneOf.texts.size());
        if (mode != 2) {
            const int next = mode == 1 ? value : (at + 1) % count;
            if (next < 0 || next >= count) return *why = "option " + std::to_string(next + 1) + " is not there (1 to " + std::to_string(count) + ")", false;
            if (next != at) {
                const std::string words = leaf->oneOf.texts[static_cast<size_t>(next)];
                *leaf->oneOf.at = next;
                callRow(leaf->oneOf.then, next);
                logLine((line + " = " + words).c_str());
                const MenuRow* const now = menuRow(tab, row);
                const bool there = now && now->oneOf.at && !now->oneOf.texts.empty();
                at = there ? *now->oneOf.at : next;
                if (there) count = static_cast<int>(now->oneOf.texts.size());
            }
        }
        *state = std::clamp(at, 0, count - 1);
        *why = "choice";
        return true;
    }
    if (leaf->button.run) {
        if (mode != 2) {
            logLine((line + " runs").c_str());
            const auto run = leaf->button.run;
            run();
        }
        *state = -1;
        return true;
    }
    return *why = "the row has nothing to run", false;
}

}  // namespace vhlua
