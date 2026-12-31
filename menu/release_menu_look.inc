// The word "menulook" (question 917): the whole menu in the look Modern over the running game. A page of each of the ten groups with a picture,
// the full-screen look of a catalogue, and how many pictures a second the game makes with the menu shut and open. Presses no row and saves nothing.
namespace vhrt {
struct MenuLookRun { bool on = false; int look = 0, frames = 0; double shut = 0, open = 0; };
MenuLookRun g_menuLook;
void menuLookEnd() {  // however the run ends
    if (!g_menuLook.on) return;
    g_menuLook.on = false;
    vhtheme::look() = g_menuLook.look;  // not saved: the file still says what you chose
    g_workspaceOpen = false;
    setMenuOpen(false);
}
void addMenuLookRate(const char* say, double MenuLookRun::*into) {
    add(say, 5000, [into](ULONGLONG t) {
        if (t == 0) g_menuLook.frames = 0;
        ++g_menuLook.frames;
        if (t < 4000) return false;
        g_menuLook.*into = g_menuLook.frames * 1000.0 / static_cast<double>(t);
        return true;
    });
}
void addMenuLook() {
    if (rehearsal()) return once("menu look", [] { result(SKIP, "Menu in the look Modern", "only in the game"); });
    quietPlace();
    once("menu look: begin", [] {
        g_menuLook = {};
        g_menuLook.on = true, g_menuLook.look = vhtheme::look();
        line(std::string("menu look: yours is ") + vhtheme::lookName(vhtheme::look()));
        setMenuOpen(false);
    });
    wait(1500);
    addMenuLookRate("menu look: pictures a second, shut", &MenuLookRun::shut);
    once("menu look: open", [] { vhtheme::look() = vhtheme::MODERN, setMenuOpen(true), selectMenuPage(ME_VITALS_P); });
    wait(1500);
    addMenuLookRate("menu look: pictures a second, open", &MenuLookRun::open);
    static const std::pair<int, const char*> kPages[] = {{MAIN, "home"}, {ME_VITALS_P, "me"}, {INV_WEAPONS_P, "inventory"}, {VEH_THIS_P, "vehicle"}, {GO_TO_P, "travel"}, {NEARBY_P, "people"},
        {TIME_WEATHER_P, "world"}, {MODS_LIBRARY_P, "mods"}, {RES_DISCOVERY_P, "research"}, {SET_MENU_P, "settings"}, {VEHICLE_HANGAR_P, "hangar"}};
    static int right = 0;
    once("menu look: the pages", [] { right = 0; });
    for (const auto& [page, name] : kPages) {
        once(std::string("menu look: ") + name, [page = page] { setMenuOpen(true), selectMenuPage(page); });
        wait(900, std::string("menu look: ") + name);
        once(std::string("menu look: ") + name, [page = page, name = name] {
            const bool there = g_open && currentPage() == page;
            right += there;
            if (!there) line(fmt("menu look: %s: page %d stands there, not %d", name, currentPage(), page));
        });
        shot(std::string("menu-look-") + name, [] { return bool(g_open); });
    }
    once("menu look: end", [] {
        const MenuLookRun m = g_menuLook;
        const int all = static_cast<int>(std::size(kPages));
        result(right == all ? PASS : FAIL, "Menu in the look Modern: every group opens", fmt("%d of %d pages", right, all));
        result(LOOK, "Menu in the look Modern: pictures a second", fmt("%.1f shut, %.1f open", m.shut, m.open));
        line(fmt("measure: M%d %s %d of %d pages; pictures a second: %.1f shut, %.1f open", g_round.now ? g_round.now : 917, right == all ? "yes" : "no", right, all, m.shut, m.open));
        g_menuHow = "answered";
        menuLookEnd();
    });
}
}  // namespace vhrt
