// Release test, part "Screens of the mods" (2026-12-24, word screens): the five looks (menu/screens_look.h) with the made-up shops of
// screens_sample.h, each opened in the world, used with its keys and photographed as a card, a strip and a full page; then what closes them: Esc, stars, the menu, the
// row that is switched off. While one is up W must not move you, afterwards it must. Nothing is bought and no money moves.
//
// Over the game's own shop this can only be tried while a shop is open: if you stand in one with its menu open when this part begins,
// ours is laid over it and left again, and it is measured whether the game's shop goes with it. Without one the last time a mod did it counts.
// Part of the release test. Included by release_test.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kWindowRow = "View" VH_IN "Shop windows";
const char* const kScreenRow = "View" VH_IN "Screens of the mods";
const char* const kScreenRows[] = {"View" VH_IN "Screens for shops", "View" VH_IN "Screens for cash machines", "View" VH_IN "Screens for other places"};
struct ScreensRun {
    bool set = false, open = false;
    int closes = 0, key = 0, times = 0;
    std::string over;
    float way = 0.f;
    Vector3 from{};
} g_screensRun;
void screensKey(int vk) {  // held or let go; always let go in the end
    int& key = g_screensRun.key;
    if (key && key != vk) sendKey(static_cast<WORD>(key), false), key = 0;
    if (vk && !key && gameInFront()) sendKey(static_cast<WORD>(vk), true), key = vk;
}
void screensEnd() {
    if (!g_screensRun.set) return;
    screensKey(0);
    vhscreens::g_testStars = -1;
    vhscreens::g_screens.shutNow(vhscreen::CLOSED);
    for (int look = 0; look < vhscreen::kLooks; ++look)
        for (const char* over : {"", "shop_menu", "atm"}) vhscreens::g_screens.remove(vhscreen::sample::def(look, over).key);
    vhscreen::sample::g_state = {};
    putBack(kScreenRow), putBack(kWindowRow);
    for (const char* row : kScreenRows) putBack(row);
    g_screensRun = ScreensRun{};
}
bool screensUp() { return vhscreens::g_screens.phase() == vhscreen::Screens::UP; }
void openSample(int look, const std::string& over = {}) {
    auto& r = g_screensRun;
    std::string why;
    const vhscreen::Def d = vhscreen::sample::def(look, over);
    vhscreens::g_screens.add(d);
    r.closes = vhscreen::sample::g_state.closes;
    r.open = vhscreens::open(d.key, "", false, &why);
    if (!r.open) result(FAIL, std::string("Screens: ") + vhscreen::lookWord(look) + " opens", why);
}
void addScreenKey(int vk) {
    once("screens: a key", [vk] { if (g_screensRun.open && !vhscreens::onKey(vk, false)) result(FAIL, "Screens: the keys are ours", fmt("key 0x%02X went past it", vk)); });
    wait(320, "screens: a key");
}
// Holds W for a second. MOVES: you have to walk now, or must not.
void addScreenWalk(const char* say, bool moves) {
    add(std::string("screens: ") + say, 4000, [say = std::string(say), moves](ULONGLONG t) {
        auto& r = g_screensRun;
        if (!moves && !r.open) return true;
        if (rehearsal()) return result(SKIP, "Screens: " + say, "a rehearsal: nobody walks here"), true;
        g_quiet = true;
        if (t == 0) r.from = ENTITY::GET_ENTITY_COORDS(me(), FALSE), r.way = 0.f;
        r.way = std::max(r.way, distanceBetween(ENTITY::GET_ENTITY_COORDS(me(), FALSE), r.from));
        if (t < 1100) return screensKey('W'), false;
        screensKey(0);
        if (t < 1400) return false;
        result(!gameInFront() ? SKIP : (r.way > 0.5f) == moves ? PASS : FAIL, "Screens: " + say, fmt("%.2f m with W held for a second", r.way));
        return true;
    });
}
void addScreens() {
    using vhscreens::g_screens;
    once("screens: ready", [] {
        setMenuOpen(false);
        screensEnd();
        auto& r = g_screensRun;
        r.set = true;
        vhscreen::sample::g_state = {};
        bool rows = press(kScreenRow, 1) && press(kWindowRow, vhscreen::W_DESIGNED);
        for (const char* row : kScreenRows) rows = press(row, 1) && rows;
        result(rows ? PASS : FAIL, "Screens: their four rows", rows ? "found and switched on" : "not all of them were found in ME > View");
        std::vector<std::string> names;
        const bool told = vhscreens::partsNow(&names);
        std::string all;
        for (const std::string& n : names) all += (all.empty() ? "" : ", ") + n;
        result(told ? PASS : rehearsal() ? SKIP : FAIL, "Screens: the game's own can be read", told ? "open now: " + (all.empty() ? std::string("none") : all) : "not in this build of the game");
        for (const std::string& n : names) if (n == "shop_menu" || n == "atm") r.over = n;
    });
    // over the game's own, when one is there
    once("screens: over the game's shop", [] {
        auto& r = g_screensRun;
        if (r.over.empty()) return;
        r.times = g_screens.left().times;
        openSample(r.over == "atm" ? vhscreen::MACHINE : vhscreen::SHELF, r.over);
    });
    wait(700, "screens: over the game's shop");
    shot("screens-over-the-game", [] { return !g_screensRun.over.empty(); });
    once("screens: leave the game's shop", [] { if (!g_screensRun.over.empty()) vhscreens::onKey(VK_ESCAPE, false); });
    add("screens: does the game's shop go", 6000, [](ULONGLONG t) {
        auto& r = g_screensRun;
        if (!r.over.empty() && g_screens.left().times == r.times && t < 5000) return false;
        const auto& l = g_screens.left();
        if (!l.tried) result(SKIP, "Screens: leaving ours closes the game's shop", "not measured: stand in a shop with its menu open when the test begins, or use a shop of a mod before");
        else result(l.gone ? PASS : FAIL, "Screens: leaving ours closes the game's shop", l.over + (l.gone ? " went" : " did NOT go") + fmt(" within %d ms, %d press(es) of the game's pause key", l.ms, vhscreens::g_leftBy.load()));
        r.over.clear();
        return true;
    });
    wait(1200, "screens: back in the world");
    // the five looks
    for (int look = 0; look < vhscreen::kLooks; ++look) {
        const std::string name = vhscreen::lookWord(look);
        once("screens: " + name, [look] { openSample(look); });
        wait(900, "screens: it arrives");
        once("screens: " + name + " is there", [name] {
            if (!g_screensRun.open) return;
            const bool there = screensUp() && g_screens.blocks() && vhgs::pageOver();
            result(there ? PASS : FAIL, "Screens: " + name + " opens", fmt("up %d, keeps the keys %d, %zu things on it; fitted into a window of %.3f to 1", screensUp(), g_screens.blocks(), g_screens.page().items.size(),
                                                                          static_cast<double>(vhlaunch::windowWide())));
        });
        shot("screens-" + name, screensUp);
        if (look == vhscreen::SHELF) addScreenWalk("W does not reach the game while one is up", false);
        for (const int vk : look == vhscreen::SHELF ? std::vector<int>{'2', VK_RIGHT, '1', VK_DOWN, '3'} : look == vhscreen::COUNTER ? std::vector<int>{'5'} : look == vhscreen::MACHINE ? std::vector<int>{'2'} : std::vector<int>{VK_DOWN, VK_RETURN}) addScreenKey(vk);
        once("screens: " + name + " takes its keys", [name, look] {
            if (!g_screensRun.open) return;
            const bool took = look == vhscreen::SHELF ? !vhscreen::sample::g_state.basket.empty() : look == vhscreen::COUNTER ? !g_screens.asks().empty() : g_screens.focus() != nullptr;
            result(screensUp() && took ? PASS : FAIL, "Screens: " + name + " takes its keys", fmt("up %d, %zu kinds in the basket, a question %d", screensUp(), vhscreen::sample::g_state.basket.size(), !g_screens.asks().empty()));
        });
        shot("screens-" + name + "-used", screensUp);
        for (const int window : {vhscreen::W_STRIP, vhscreen::W_FULL, vhscreen::W_CARD}) {  // chosen anew while it is open
            const std::string say = window == vhscreen::W_STRIP ? "strip" : window == vhscreen::W_FULL ? "full page" : "card";
            once("screens: " + name + " as a " + say, [window] { if (screensUp()) press(kWindowRow, window); });
            wait(400, "screens: another window");
            once("screens: " + name + " is a " + say, [name, say, window, look] {
                if (!g_screensRun.open) return;
                const vhscreen::Box& at = g_screens.plan().panel;
                const bool one = look == vhscreen::HALL;  // its stage has one size: whatever is chosen, it stays a full page
                result(screensUp() && g_screens.window() == (one ? vhscreen::W_FULL : window) ? PASS : FAIL, "Screens: " + name + (one ? " stays a full page when a " + say + " is chosen" : " turns into a " + say + " while it is open"),
                       fmt("up %d, its window is number %d and lies at %.0f, %.0f, %.0f wide and %.0f high", screensUp(), g_screens.window(), at.x, at.y, at.w, at.h));
            });
            if (window != vhscreen::W_CARD) shot("screens-" + name + "-as-a-" + (window == vhscreen::W_STRIP ? "strip" : "full-page"), screensUp);
        }
        for (int i = 0; i < 4; ++i)  // back out of the question, the receipt and the page
            once("screens: Esc", [] { if (screensUp()) vhscreens::onKey(VK_ESCAPE, false); }), wait(350, "screens: Esc");
        once("screens: " + name + " is gone", [name] {
            if (!g_screensRun.open) return;
            const auto& s = vhscreen::sample::g_state;
            const bool gone = !g_screens.up() && !vhscreens::g_pointer && s.closes == g_screensRun.closes + 1 && s.closed == vhscreen::CLOSED;
            result(gone ? PASS : FAIL, "Screens: Esc closes " + name, fmt("up %d, pointer ours %d, its mod was told %d time(s), \"%s\"", g_screens.up(), vhscreens::g_pointer.load(), s.closes - g_screensRun.closes, vhscreen::whyWord(s.closed)));
        });
    }
    // what closes them by itself
    struct Way { const char* say; int why; void (*begin)(); void (*end)(); };
    static const Way ways[] = {
        {"stars close it at once", vhscreen::DANGER, [] { vhscreens::g_testStars = 1; }, [] { vhscreens::g_testStars = -1; }},
        {"the menu closes it", vhscreen::CLOSED, [] { setMenuOpen(true); }, [] { setMenuOpen(false); }},
        {"its row closes it", vhscreen::OFF, [] { press(kScreenRows[vhscreen::PLACES], 0); }, [] { press(kScreenRows[vhscreen::PLACES], 1); }},
        {"the row for all closes it", vhscreen::OFF, [] { press(kScreenRow, 0); }, [] { press(kScreenRow, 1); }},
    };
    for (const Way& w : ways) {
        once(std::string("screens: ") + w.say, [] { openSample(vhscreen::MACHINE); });
        wait(600, "screens: one more");
        once(std::string("screens: ") + w.say, [&w] { if (g_screensRun.open) g_screensRun.open = screensUp(), w.begin(); });
        wait(120, "screens: is it gone");
        once(std::string("screens: ") + w.say, [&w] {
            const auto& s = vhscreen::sample::g_state;
            result(g_screensRun.open && !g_screens.up() && s.closed == w.why ? PASS : FAIL, std::string("Screens: ") + w.say, fmt("was up %d, is up %d, its mod was told \"%s\"", g_screensRun.open, g_screens.up(), vhscreen::whyWord(s.closed)));
            w.end();
        });
        wait(500, "screens: the next");
    }
    addScreenWalk("W walks again afterwards", true);
    once("screens: everything is given back", [] {
        std::string held;
        for (const int vk : {int{'W'}, VK_RETURN, VK_ESCAPE, VK_LBUTTON}) if (!rehearsal() && keyDownRaw(vk)) held += fmt(" 0x%02X", vk);
        const bool clean = !g_screens.up() && !vhscreens::g_up && !vhscreens::g_pointer && held.empty();
        result(clean ? PASS : FAIL, "Screens: keys, pointer and picture are the game's again", fmt("up %d, pointer ours %d, still down:%s", g_screens.up(), vhscreens::g_pointer.load(), held.empty() ? " none" : held.c_str()));
        screensEnd();
    });
}
}  // namespace vhrt
#undef VH_IN
