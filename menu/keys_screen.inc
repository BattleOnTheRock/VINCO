// SETTINGS > Menu > Keys > "All keys on a picture": the setup's pages about the keys (launch_keys_page.h) over the running game. What they change is
// decided there; here is what is different once the menu runs: its own second keys and the keys of the running mods are in memory, so they are
// changed there and saved the way the menu always does. The files of mods that are off, and the layer's, are written as the setup writes them.
//
// While it is up the menu is open underneath and keeps the game's input; no key and no click reaches the menu but F4, which closes both. Nothing is
// changed before "Save".
namespace vhkeyscreen {
struct Screen {
    vhlaunchui::State s;
    std::map<std::string, std::string> dict;
    vhkeyfiles::Places at;
    vhlaunch::Presses presses;
    bool front = false;
    ULONGLONG since = GetTickCount64();
};
std::unique_ptr<Screen> g_screen;
bool isOpen() { return g_screen != nullptr; }

void open() {
    if (!vinco::has(&VincoHook::polygon)) return notify("This needs a newer VINCOHook.dll");
    auto next = std::make_unique<Screen>();
    vhlaunchui::State& s = next->s;
    s.alone = true, s.page = vhlaunchui::KEYS_BOARD;
    s.lang = vhlang::current().load(), s.tongues = vhtongues::choicesNow();
    vhlang::loadWords(dataFolder(), s.lang, next->dict);
    s.version = std::string(vhcompat::kVersion).substr(0, std::string(vhcompat::kVersion).rfind('.'));
    s.mods = vhlaunch::findMods();
    s.hud.choice = {};
    for (auto& m : s.mods)
        for (const auto& mod : g_lua.mods())
            if (mod->folder == m.id) m.on = mod->on;
    const std::vector<vhkeyset::Func> rows = vhkeys::offer();
    next->at = vhlaunch::readKeys(s, true, &rows);
    s.keys.model.running = true;
    s.sel = s.keys.board;
    g_screen = std::move(next);
    g_screen->s.dict = &g_screen->dict;
}
void close() {
    if (!g_screen) return;
    if (vhkeyset::changes(g_screen->s.keys.model)) notify("Keys: closed without saving, so nothing is changed");
    g_screen.reset();
}

// The rows of the running mods take their keys from the host. First all that change let go of theirs, or two that swap would be in each other's way.
std::string bindMods(vhkeyset::Model& model) {
    struct Row { vhkeyset::Func* func; size_t mod, page, row; int was; };
    std::vector<Row> rows;
    const auto& mods = g_lua.mods();
    for (vhkeyset::Func& f : model.all) {
        if (f.from != vhkeyset::MOD || !f.changed() || f.locked) continue;
        for (size_t m = 0; m < mods.size(); ++m)
            for (size_t p = 0; mods[m]->on && mods[m]->folder == f.mod && p < mods[m]->pages.size(); ++p)
                for (size_t i = 0; i < mods[m]->pages[p].rows.size(); ++i)
                    if (const auto& it = mods[m]->pages[p].rows[i]; it.kind == lh::Item::KEY && it.id == f.id) rows.push_back({&f, m, p, i, it.vk});
    }
    std::string bad;
    const uint32_t gen = g_lua.generation();
    for (const Row& r : rows) g_lua.bindKey(gen, r.mod, r.page, r.row, 0);
    for (const Row& r : rows) {
        const int want = r.func->keys.empty() ? 0 : r.func->keys[0];
        // a key the mod works out by itself is not known here: the row keeps what it had
        const std::string why = g_lua.bindKey(gen, r.mod, r.page, r.row, want == vhkeyset::kUnknownKey ? r.was : want);
        if (!why.empty()) bad = r.func->name + ": " + why, g_lua.bindKey(gen, r.mod, r.page, r.row, r.was), r.func->keys = r.func->was;
        r.func->was = r.func->keys;
    }
    return bad;
}
void save() {
    using namespace vhkeyset;
    Model& m = g_screen->s.keys.model;
    const int wanted = changes(m);
    std::string bad = wanted ? bindMods(m) : std::string();
    const auto ofMenu = [](const Func& f) { return f.from == MENU && f.changed(); };
    if (std::any_of(m.all.begin(), m.all.end(), ofMenu)) {
        if (mayChangeSecondKeys()) {
            for (const Func& f : m.all)
                for (const auto& k : kMenuKeys)
                    if (ofMenu(f) && f.id == k.name) g_secondKey[k.does] = f.keys.empty() ? 0 : f.keys[0];
            if (!writeSecondKeys()) bad = "VINCO_Keys.ini";
        } else {
            bad = "VINCO_Keys.ini";
        }
        for (Func& f : m.all) if (f.from == MENU) f.was = f.keys;
    }
    const bool rows = std::any_of(m.all.begin(), m.all.end(), [](const Func& f) { return f.from == ROW && f.changed(); });
    const vhkeyfiles::Written files = vhkeyfiles::write(g_screen->at, m);
    if (files.failed) bad = files.what;
    logLine(("VINCO: keys on a picture: " + std::to_string(wanted) + " changed" + (files.what.empty() ? "" : ", " + files.what) + (bad.empty() ? "" : ", not everything: " + bad)).c_str());
    if (rows) vhkeys::readAgain();
    g_screen.reset();
    rebuildKeysPage();
    rebuildLuaPage();
    notify(!wanted ? std::string("Keys: unchanged") : bad.empty() ? std::string("Keys: saved") : "Keys: not everything could be saved - " + bad);
}
// In place of the menu's own pages, once a frame.
void frame() {
    Screen& k = *g_screen;
    vhgs::g_pageOverAt = GetTickCount64();  // it covers everything: no display, no mark on it
    vhlaunchui::Input in;
    in.mouse = overlayMousePosition(&in.mx, &in.my);
    const bool front = gameInFront();
    k.presses.read(in, front && k.front);
    k.front = front;
    k.s.t = static_cast<float>(GetTickCount64() - k.since) / 1000.f, k.s.wide = vhlaunch::windowWide();
    k.s.keys.numLockOff = !(GetKeyState(VK_NUMLOCK) & 1);
    const vhlaunchui::Canvas canvas{vhlaunch::cRect, vhlaunch::cPoly, vhlaunch::cText, vhlaunch::cImage, false, nullptr, vhlaunch::blendFn()};
    const vhlaunchui::Action act = vhlaunchui::frame(canvas, k.s, in);
    if (act == vhlaunchui::SAVE) save();
    else if (act == vhlaunchui::CLOSE) close();
}
}  // namespace vhkeyscreen
