// The order of loading that the player has set (menu/mod_order.h): VINCO_ModOrder.txt beside the menu. It is read again before every
// loading, so what somebody writes into it by hand counts as well. Pulled in by mod_set.inc; tests/luarowstest.cpp runs it with the real
// host. Script thread only.
struct OrderFile {
    vhmods::Order order;
    bool unread = false;       // another program holds it, or it is far too large to be ours: it is left alone
    ULONGLONG at = 0;          // when it was read last
    bool started = false;
    vhmods::Order atStart;     // what the mods of other kinds were told when the game started
} g_orderFile;
std::filesystem::path orderPath() { return menuFile(L"VINCO_ModOrder.txt"); }
bool readOrder() {  // false: it cannot be read now, and the order known so far stays
    std::string text;
    const filecore::Read got = filecore::readWhole(orderPath(), text, vhmods::kOrderFileMost);
    g_orderFile.at = GetTickCount64();
    g_orderFile.unread = got != filecore::Read::done && got != filecore::Read::notThere;
    if (!g_orderFile.unread) g_orderFile.order = got == filecore::Read::done ? vhmods::parseOrder(text) : vhmods::Order();
    return !g_orderFile.unread;
}
const vhmods::Order& orderNow() {  // for whoever shows it in every frame: the file is looked at every two seconds
    if (!g_orderFile.at || GetTickCount64() - g_orderFile.at > 2000) readOrder();
    return g_orderFile.order;
}
void tellForeign() {  // they are loaded when the game starts next, so their loader hears every change at once
    std::vector<std::string> others;
    const std::string mark = vhmods::foreignKey({});
    for (const std::string& key : g_orderFile.order)
        if (key.compare(0, mark.size(), mark) == 0) others.push_back(key.substr(mark.size()));
    vhforeign::setOrder(others);
}
bool setPlayerOrder(const vhmods::Order& order) {  // it counts from the next loading. False: the player was told
    if (!readOrder()) return notify("Order of loading: VINCO_ModOrder.txt cannot be read just now, so nothing is changed"), false;
    if (!filecore::writeSoon(orderPath(), vhmods::writeOrder(order))) return notify("Order of loading: VINCO_ModOrder.txt could not be written"), false;
    g_orderFile.order = order;
    tellForeign();
    return true;
}
// Before every loading (tickLua): both loaders get the order.
void orderForLoading() {
    readOrder();
    if (!std::exchange(g_orderFile.started, true)) g_orderFile.atStart = g_orderFile.order;
    g_lua.setOrder(g_orderFile.order);
    tellForeign();
}
// Every mod in the normal order, for vhmods::arrange: the folders by their names, then the plugins for other loaders that can run.
std::vector<vhmods::Orderable> orderables() {
    std::vector<vhmods::Orderable> out;
    std::vector<const lh::Mod*> mods;
    for (const auto& m : g_lua.mods()) mods.push_back(m.get());
    std::sort(mods.begin(), mods.end(), [](const lh::Mod* a, const lh::Mod* b) { return a->folder < b->folder; });
    for (const lh::Mod* m : mods) out.push_back({m->folder, m->name.empty() ? m->folder : m->name, m->links, false, !m->switchedOff, {}});
    for (const auto& row : vhmods::foreignRows())
        if (row.can && std::none_of(mods.begin(), mods.end(), [&row](const lh::Mod* m) { return m->folder == row.id || m->links.id == vhmods::lower(row.id); }))
            out.push_back({vhmods::foreignKey(row.id), row.name.empty() ? row.id : row.name, {}, true, row.on, row.why});  // one that our host runs is in its list already
    return out;
}
// Whether the mods that are on were loaded in the order that is set now. Those of other kinds start once in a game.
bool loadedInOrder(const std::vector<vhmods::Orderable>& mods, const vhmods::Arranged& now, bool* others = nullptr) {
    std::vector<std::string> want, is, keys;
    for (const size_t i : now.shown)
        if (!mods[i].last) want.push_back(mods[i].key);
    for (const auto& m : g_lua.mods())
        if (!m->switchedOff) is.push_back(m->folder);
    for (const vhmods::Orderable& m : mods)
        if (m.last) keys.push_back(m.key);
    if (others) *others = vhmods::sameOrder(keys, g_orderFile.order, g_orderFile.atStart);
    return want == is;
}
