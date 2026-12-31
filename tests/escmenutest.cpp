// Tests the page over the game's pause menu and the loading page without the game: the page (menu/esc_menu.h) is driven by
// key presses and clicks on a canvas that only records what is drawn, and the decisions (menu/esc_logic.h) get the times of
// real starts, loads, deaths and arrests from the logs of 2026-12-20 to 22, played round by round as the thread does it.
// With the source folder as its argument it draws every page in German and Spanish (no text may have to be cut to fit, every
// text of the page must have a translation), and looks up the rows of the page in the menu's source.
// What it cannot see: the game. That is the release test's part "Pause menu and loading page" (menu/esc_probe.inc).
#include "../menu/esc_logic.h"
#include "../menu/lang.h"
#include "../menu/launch_sound.h"
#include "../menu/theme.h"
#include "../tools/esc_sample.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

using namespace vhescui;
namespace lg = vhesclogic;

static int g_pass = 0, g_fail = 0;
static std::string g_which;  // the look the checks are about right now
static void check(const std::string& what, bool ok, const std::string& more = {}) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s%s%s\n", ok ? "PASS" : "FAIL", g_which.c_str(), what.c_str(), more.empty() || ok ? "" : ("   [" + more + "]").c_str());
}

// The page as the test wants it now: the look, the colours, the player's text size, how solid the ground is.
static int g_look = BEFORE;
static float g_size = 1.f, g_solid = 0.7f;
static vhpanel::Skin skinNow() { return vhpanel::panelSkin(vhtheme::mode() == vhtheme::DARK, vhtheme::colour); }
static State sample(bool games, bool mapOnly = false) {
    State s = escsample::state(games, mapOnly);
    s.look = g_look, s.size = g_size, s.solid = g_solid, s.skin = skinNow();
    return s;
}
// Every shape under a text is remembered as well when g_layers is on: what is behind the words is made of them.
struct Layer { std::vector<float> xy; uint32_t from, to; float x0, y0, x1, y1; size_t texts; };
static std::vector<Layer> g_layers;
static bool g_layered = false;

// ---- a canvas that records -------------------------------------------------------------------------------------
struct Drawn { std::string text; float x, y, size; int align; uint32_t rgba = 0; };
static std::vector<Drawn> g_texts;
static int g_cuts = 0, g_outside = 0;
static std::string g_firstOutside;
static void cBlend(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    if (g_layered) g_layers.push_back({{xy, xy + 2 * count}, from, to, x0, y0, x1, y1, g_texts.size()});
}
static void cPoly(const float* xy, int count, uint32_t rgba) { cBlend(xy, count, rgba, rgba, 0, 0, 1, 0); }
static void cRect(float x, float y, float w, float h, uint32_t rgba) {
    const float p[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
    cPoly(p, 4, rgba);
}
static void cImage(int, float, float, float, float, float) {}
static void cText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    g_texts.push_back({utf8, x, y, size, align, rgba});
    const float w = ui::textWidth(utf8, size), left = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
    if (left < 0.004f || left + w > 0.996f || y < 0.f || y + size * 1.33f > 1.f)
        if (!g_outside++) g_firstOutside = utf8;
}
static const ui::Canvas kCanvas{cRect, cPoly, cText, cImage, false, &g_cuts};
static const ui::Canvas kBlending{cRect, cPoly, cText, cImage, false, &g_cuts, cBlend};
static Action run(State& s, const ui::Input& in = {}, int wheel = 0, bool tab = false) {
    g_texts.clear();
    return frame(kCanvas, s, in, wheel, tab);
}
enum Key { ENTER, ESC, LEFT, RIGHT, UP, DOWN, SPACE };
static Action press(State& s, Key k, int times = 1) {
    Action last;
    for (int i = 0; i < times; ++i) {
        ui::Input in;
        (k == ENTER ? in.enter : k == ESC ? in.esc : k == LEFT ? in.left : k == RIGHT ? in.right : k == UP ? in.up : k == DOWN ? in.down : in.space) = true;
        last = run(s, in);
    }
    return last;
}
static Action click(State& s, float x, float y) {
    ui::Input in;
    in.mouse = in.click = true, in.mx = x, in.my = y;
    return run(s, in);
}
static bool shows(const std::string& part) {
    for (const auto& t : g_texts) if (t.text.find(part) != std::string::npos) return true;
    return false;
}
static bool draws(State s, const std::string& part) { run(s); return shows(part); }
static bool at(const State& s, const char* name) { const int i = pickedRow(s, s.area); return i >= 0 && s.rows[static_cast<size_t>(i)].name == name; }
static void go(State& s, const char* name) {
    for (size_t i = 0; i < s.rows.size(); ++i)
        if (s.rows[i].name == name) s.page = P_SETTINGS, s.area = s.rows[i].area, pickRow(s, s.area, static_cast<int>(i));
}
static Row* row(State& s, const char* name) {
    for (Row& r : s.rows) if (r.name == name) return &r;
    return nullptr;
}

static void pages() {
    State s = sample(true);
    run(s);
    check("home: Continue has the focus, all entries are there", s.sel == E_CONTINUE && entries(s).size() == ENTRIES && shows("Continue") && shows("Map") && shows("Save") && shows("Load") && shows("Progress") && shows("Mod library") && shows("The game's menu"));
    check("home: nothing happens by itself", run(s).what == NOTHING);
    check("home: Enter on Continue goes back into the game", press(s, ENTER).what == CONTINUE);
    check("home: Esc continues too", press(s, ESC).what == CONTINUE);
    press(s, UP);
    check("home: up from the first entry comes to the last", s.sel == E_GAME);
    check("the game's menu: the page goes, the player stays there", press(s, ENTER).what == GAME_MENU);
    press(s, DOWN);
    check("home: and down again to the first", s.sel == E_CONTINUE);
    for (const int e : {static_cast<int>(E_MAP), static_cast<int>(E_SAVE), static_cast<int>(E_LOAD), static_cast<int>(E_PROGRESS), static_cast<int>(E_HELP)}) {
        s.sel = e;
        const Action a = press(s, ENTER);
        check(std::string("home: ") + kEntry[e].name + " asks for the game's own page", a.what == OPEN && a.arg == e);
    }
    s.sel = E_MENU;
    check("home: our menu", press(s, ENTER).what == MENU);
    s.sel = E_LIBRARY;
    check("home: the mod library", press(s, ENTER).what == LIBRARY);
    s.sel = E_SAVE;
    run(s);
    check("Save: the saved games are listed, the automatic one by its kind", shows("Autosave") && shows("The long way to the lighthouse") && shows("never saves by itself"));

    State u = sample(false);  // the interface says "not available" to everything
    run(u);
    check("unknown build: no Progress and no Help, the rest stays", entries(u).size() == ENTRIES - 2 && !shows("Progress") && shows("Map") && shows("Load"));
    for (const int e : {static_cast<int>(E_MAP), static_cast<int>(E_SAVE), static_cast<int>(E_LOAD)}) {
        u.sel = e;
        check(std::string("unknown build: ") + kEntry[e].name + " leaves the player in the game's own menu and says so", draws(u, "cannot be opened directly yet") && press(u, ENTER).what == GAME_MENU);
    }
    u.sel = E_SETTINGS;
    press(u, ENTER);
    check("unknown build: Settings opens on our side", u.page == P_SETTINGS && u.area == OURS);
    run(u, {}, 0, true);
    check("unknown build: the game's side says that it cannot be read", u.area == GAME && draws(u, "cannot be read here yet"));
    check("unknown build: Enter there leads to the game's menu", press(u, ENTER).what == GAME_MENU);
    check("settings: Esc goes back, not out", press(u, ESC).what == NOTHING && u.page == P_HOME && u.sel == E_SETTINGS);

    // the bridge as it is: it opens the map by itself, everything else is chosen in the game's own menu
    State m = sample(true, true);
    m.sel = E_MAP;
    const bool map = draws(m, "Opens the game's own page.") && press(m, ENTER).what == OPEN;
    m.sel = E_SAVE;
    const bool save = draws(m, "cannot be opened directly yet") && press(m, ENTER).what == GAME_MENU;
    m.sel = E_LOAD;
    check("only the map can be opened: Map says so, Save and Load do not pretend it", map && save && draws(m, "cannot be opened directly yet") && press(m, ENTER).what == GAME_MENU);

    // a click on every entry does what Enter does
    bool same = true;
    for (const int e : entries(s)) {
        State a = sample(true), b = a;
        a.sel = e;
        run(b);
        float y = 0;
        for (const Drawn& t : g_texts) if (y == 0 && t.x < 0.3f && t.text == kEntry[e].name) y = t.y + t.size * 0.6f;
        const Action x = press(a, ENTER), z = click(b, 0.25f, y);
        same = same && y > 0 && x.what == z.what && x.arg == z.arg && a.page == b.page;
    }
    check("home: a click does the same as Enter, for every entry", same);
}

// The page is laid out for 16:9. On any other window it keeps its proportions, as the launch screen does: every text stands where the
// fit puts it, and a click lands on what is drawn under the pointer.
static void otherWindows() {
    for (const float wide : {21.f / 9.f, 16.f / 10.f, 4.f / 3.f}) {
        char name[32];
        snprintf(name, sizeof name, "window %.2f", static_cast<double>(wide));
        for (const int page : {P_HOME, P_SETTINGS}) {
            State a = sample(true), b = a;
            a.page = b.page = page, b.base.wide = wide;
            run(a);
            const std::vector<Drawn> plain = g_texts;
            run(b);
            const ui::Fit f = ui::fitFor(wide);
            bool same = plain.size() == g_texts.size() && !plain.empty();
            std::string first;
            for (size_t i = 0; same && i < plain.size(); ++i) {
                const bool here = plain[i].text == g_texts[i].text && std::fabs(g_texts[i].x - (plain[i].x * f.kx + f.ox)) < 0.0005f &&
                                  std::fabs(g_texts[i].y - (plain[i].y * f.ky + f.oy)) < 0.0005f && std::fabs(g_texts[i].size - plain[i].size * f.ky) < 0.00005f;
                if (!here) same = false, first = plain[i].text;
            }
            check(std::string(name) + (page == P_HOME ? ", home" : ", settings") + ": every text keeps its place in the layout", same, first);
        }
        bool clicks = true;
        for (const int e : entries(sample(true))) {
            State a = sample(true), b = a;
            a.sel = e, b.base.wide = wide;
            run(a);
            float y = 0;
            for (const Drawn& t : g_texts) if (y == 0 && t.x < 0.3f && t.text == kEntry[e].name) y = t.y + t.size * 0.6f;
            ui::Input in;
            in.mouse = in.click = true, in.mx = g_look == BEFORE ? 0.39f : 0.30f, in.my = y;  // the right part of the entry, in the layout
            const Action x = press(a, ENTER), z = run(b, ui::onWindow(in, wide));
            clicks = clicks && y > 0 && x.what == z.what && x.arg == z.arg && a.page == b.page;
        }
        check(std::string(name) + ": a click lands on the entry under the pointer", clicks);
    }
}

static void settings() {
    State s = sample(true);
    s.page = P_SETTINGS, s.area = GAME;
    run(s);
    check("settings: the first row has the focus", at(s, "Brightness"));
    Action a = press(s, RIGHT);
    check("slider: right is one step more", a.what == SET && s.rows[static_cast<size_t>(a.arg)].name == "Brightness" && a.value == 7);
    a = press(s, RIGHT, 9);
    check("slider: it stops at its end and asks for nothing more", a.what == NOTHING && row(s, "Brightness")->now == 10);
    press(s, DOWN);
    check("a value only the game can change is shown, with its page", at(s, "Screen area") && draws(s, "In the game's menu") && draws(s, "Medium"));
    check("... and cannot be changed here", press(s, RIGHT).what == NOTHING && row(s, "Screen area")->now == 1);
    a = press(s, ENTER);
    check("... Enter opens the game's own page", a.what == OPEN && a.arg == E_SETTINGS);
    const uint32_t all = s.opens;
    s.opens = 1u << E_MAP;
    check("... or leaves the player in the game's menu", press(s, ENTER).what == GAME_MENU);
    s.opens = all;
    press(s, DOWN);
    check("down goes on into the next group", at(s, "Minimap") && draws(s, "Reticle"));
    a = press(s, ENTER);
    check("switch: Enter turns it", a.what == SET && a.value == 0);
    check("switch: left when it is off already does nothing", press(s, LEFT).what == NOTHING);
    check("switch: right turns it on", press(s, RIGHT).value == 1);
    go(s, "Subtitle size");
    a = press(s, RIGHT, 2);
    check("choice: it goes round", a.what == SET && a.value == 0);
    a = press(s, LEFT);
    check("choice: and back", a.what == SET && a.value == 2);
    run(s, {}, 0, true);
    check("Tab changes the side", s.area == OURS && at(s, "Language"));
    run(s, {}, 0, true);
    check("... and each side keeps its row", s.area == GAME && at(s, "Subtitle size"));
    run(s, {}, -1);
    check("the wheel moves the focus", at(s, "Music volume"));
    run(s, {}, 3);
    check("... in both directions", at(s, "Reticle"));
    go(s, "Copy for bug report");
    a = press(s, ENTER);
    check("an action row is run", a.what == RUN && s.rows[static_cast<size_t>(a.arg)].name == "Copy for bug report");
    // clicks
    go(s, "Minimap");
    run(s);
    float y = 0;
    for (const Drawn& t : g_texts) if (t.text == "Minimap") y = t.y + t.size * 0.6f;
    const double before = row(s, "Minimap")->now;
    a = click(s, 0.45f, y);
    check("switch: a click on its row turns it once", a.what == SET && row(s, "Minimap")->now != before);
    go(s, "Music volume");
    run(s);
    for (const Drawn& t : g_texts) if (t.text == "Music volume") y = t.y + t.size * 0.6f;
    a = click(s, 0.45f, y);
    check("slider: a click on its name changes nothing", a.what == NOTHING);
    a = click(s, g_look == BEFORE ? ui::kR - 0.016f - 0.044f - 0.073f : OpenPage::sliderMiddle(g_size) / OpenPage::kW, y);
    check("slider: a click in its middle sets the middle", a.what == SET && a.value == 5, number(a.value, 1));
    for (const Drawn& t : g_texts) if (t.text == "HUD") y = t.y + t.size * 0.6f;
    click(s, 0.20f, y);
    check("groups: a click goes to the group's first row", at(s, "Minimap"));
    // the row list: every row can be reached with the arrows, and the focus is always drawn
    for (const int area : {static_cast<int>(GAME), static_cast<int>(OURS)}) {
        State w = sample(true);
        w.page = P_SETTINGS, w.area = area;
        std::set<uint64_t> met;
        bool drawn = true;
        const size_t n = rowsOf(w, area, -1).size();
        run(w);
        for (size_t i = 0; i < n; ++i) {
            const Row& r = w.rows[static_cast<size_t>(pickedRow(w, area))];
            met.insert(r.id), drawn = drawn && shows(r.name);
            press(w, DOWN);
        }
        check(area == GAME ? "the game's rows are all reached and drawn" : "our rows are all reached and drawn", met.size() == n && drawn && n >= 10, std::to_string(met.size()) + " of " + std::to_string(n));
    }
    // rows read anew
    State f = sample(true);
    go(f, "Speedometer");
    press(f, ENTER);
    const uint64_t id = row(f, "Speedometer")->id;
    const double want = row(f, "Speedometer")->now;
    std::vector<Row> fresh = escsample::ourRows();
    takeRows(f, fresh, {{id, want}});
    check("a change that is still on its way does not jump back", row(f, "Speedometer")->now == want && at(f, "Speedometer"));
    takeRows(f, fresh, {});
    check("... and the menu's own value counts once it has answered", row(f, "Speedometer")->now != want);
    fresh.erase(std::remove_if(fresh.begin(), fresh.end(), [](const Row& r) { return r.name == "Speedometer"; }), fresh.end());
    takeRows(f, fresh, {});
    run(f);
    check("a row that has gone leaves the focus on another one", pickedRow(f, OURS) >= 0 && !shows("Speedometer"));
    f.trouble = "The change was not taken: see the log for the reason.";
    check("a refused change is said", draws(f, "was not taken"));
    press(f, DOWN);
    check("... until the focus moves on", f.trouble.empty());
    f.asleep = true;
    check("scripts that stand still are said", draws(f, "stand still right now"));
    ui::Input in;
    in.enter = in.esc = true;
    State l = sample(true);
    check("on its way out the page takes no key", frame(kCanvas, l, in, 1, true, true).what == NOTHING && l.sel == E_CONTINUE);
}

// ---- the open look: can everything be read, whatever the game shows behind it? ------------------------------------
static uint32_t over(uint32_t below, uint32_t rgba, float more = 1.f) { return vhpanel::mixed(below, rgba | 0xFFu, static_cast<float>(rgba & 0xFF) / 255.f * more); }
static bool inside(const std::vector<float>& p, float x, float y) {
    bool in = false;
    for (size_t i = 0, j = p.size() / 2 - 1; i < p.size() / 2; j = i++)
        if ((p[2 * i + 1] > y) != (p[2 * j + 1] > y) && x < (p[2 * j] - p[2 * i]) * (y - p[2 * i + 1]) / (p[2 * j + 1] - p[2 * i + 1]) + p[2 * i]) in = !in;
    return in;
}
static uint32_t behind(const Drawn& t, size_t index, uint32_t game) {  // the colour in the middle of a text, before it was written
    const float w = ui::textWidth(t.text.c_str(), t.size), x = (t.align == 1 ? t.x : t.align == 2 ? t.x - w / 2 : t.x + w / 2), y = t.y + t.size * 0.66f;
    for (const Layer& l : g_layers) {
        if (l.texts > index || !inside(l.xy, x, y)) continue;
        const float dx = l.x1 - l.x0, dy = l.y1 - l.y0, way = std::clamp(((x - l.x0) * dx + (y - l.y0) * dy) / std::max(1e-6f, dx * dx + dy * dy), 0.f, 1.f);
        const uint32_t alpha = static_cast<uint32_t>(std::lround(static_cast<float>(l.from & 0xFF) * (1.f - way) + static_cast<float>(l.to & 0xFF) * way));
        game = over(game, (l.from & ~0xFFu) | alpha);
    }
    return game;
}
static void readable() {
    for (const bool games : {false, true}) for (int page = 0; page < 6; ++page) {
        State s = sample(games);
        if (page < 3) s.sel = page == 0 ? E_CONTINUE : page == 1 ? E_SAVE : E_MENU;
        else s.page = P_SETTINGS, s.area = page == 3 ? GAME : OURS;
        if (page == 5) s.trouble = "The change was not taken: see the log for the reason.";
        s.asleep = page == 4;
        for (int mode = 0; mode < vhtheme::kModeCount; ++mode) {
            vhtheme::mode() = mode, vhtheme::skin() = vhtheme::SLATE, s.skin = skinNow();
            double worst = 99;
            std::string where;
            for (int solid = 0; solid <= 10; ++solid) {
                s.solid = static_cast<float>(solid) / 10.f;
                State now = s;
                g_texts.clear(), g_layers.clear(), g_layered = true;
                frame(kBlending, now, {});
                g_layered = false;
                for (size_t i = 0; i < g_texts.size(); ++i)
                    for (const uint32_t game : {0xFFFFFFFFu, 0x000000FFu, 0x808080FFu}) {
                        const double c = vhpanel::contrast(g_texts[i].rgba, behind(g_texts[i], i, game));
                        if (c < worst) worst = c, where = g_texts[i].text + " at " + std::to_string(solid * 10) + " %";
                    }
            }
            check(std::string("readable over a white, a grey and a black game, ") + vhtheme::modeName(mode) + (games ? ", " : ", unknown build, ") + "page " + std::to_string(page), worst >= 4.5, where + ": " + number(worst, 0.01));
        }
    }
    vhtheme::mode() = 0;
    // the game stays in sight, and more of it the less solid the row says
    const auto seen = [](float solid) {
        State s = sample(true);
        s.solid = solid;
        g_texts.clear(), g_layers.clear(), g_layered = true;
        frame(kBlending, s, {});
        g_layered = false;
        const Drawn beside{"", 0.95f, 0.5f, 0.f, 0};  // right of the card
        return static_cast<int>(behind(beside, 0, 0xFFFFFFFFu) >> 24) - static_cast<int>(behind(beside, 0, 0x000000FFu) >> 24);
    };
    check("the game is seen beside the card: all of it at 0 %, a third at 70 %, nothing at 100 %", seen(0.f) == 255 && seen(0.7f) > 65 && seen(0.7f) < 90 && seen(1.f) == 0, std::to_string(seen(0.7f)));
}
// No word on another one, none smaller than can be read from a sofa.
static std::string g_crossed;
static int g_crossings = 0;
static float g_smallest = 1.f;
static void crossings() {
    struct Box { float l, t, r, b; };
    std::vector<Box> boxes;
    for (const Drawn& t : g_texts) {
        const float w = ui::textWidth(t.text.c_str(), t.size), l = t.align == 1 ? t.x - w / 2 : t.align == 2 ? t.x - w : t.x;
        boxes.push_back({l + 0.0005f, t.y + t.size * 0.25f, l + w - 0.0005f, t.y + t.size * 1.15f});
        g_smallest = std::min(g_smallest, t.size);
    }
    for (size_t i = 0; i < boxes.size(); ++i)
        for (size_t j = i + 1; j < boxes.size(); ++j)
            if (boxes[i].l < boxes[j].r && boxes[j].l < boxes[i].r && boxes[i].t < boxes[j].b && boxes[j].t < boxes[i].b)
                if (!g_crossings++) g_crossed = g_texts[i].text + " / " + g_texts[j].text;
}
static void openLook() {
    State s = sample(true);
    run(s);
    check("Continue: money, account, play time and the saved games", shows("Where you stand") && shows("$4,350") && shows("$128,400") && shows("63 h") && shows("Autosave") && shows("Garage"));
    check("... the day, how old the newest save is, the keys of our menu, the mods that are on", shows("Tuesday, 14:35") && shows("12 min ago") && shows("F4 / B") && shows("7 on"));
    s.cash.clear(), s.account.clear(), s.day = -1, s.played = -1, s.saves.clear(), s.modsOn = -1;
    run(s);
    check("what the game does not say is not shown", !shows("Cash") && !shows("Account") && !shows("Played") && !shows("ago") && !shows(" on") && shows("14:35") && !shows(", 14:35"));
    s = sample(true);
    for (const auto& [age, said] : std::vector<std::pair<int64_t, std::string>>{{0, "0 min ago"}, {59, "59 min ago"}, {60, "1 h ago"}, {47 * 60 + 59, "47 h ago"}, {48 * 60, "2 days ago"}}) {
        s.saves.front().age = age;
        run(s);
        check("the age of a save: " + said, shows(said));
    }
    s.saves.front().name = std::string(200, 'W'), s.saves.front().automatic = false;
    g_cuts = g_outside = 0, g_crossings = 0;
    run(s), crossings();
    check("a save with a very long name stays in its line", g_outside == 0 && g_crossings == 0, g_crossed);
    s = sample(true);
    check("on its way out the first page is still there", frame(kCanvas, s, {}, 0, false, true).what == NOTHING);
    const State fresh;
    check("the open look is what a page has that nobody told anything", fresh.look == OPEN_LOOK);
}
static void drawEverything(const State& base) {
    for (const bool games : {false, true}) {
        State s = sample(games);
        s.base = base.base;
        for (const int e : entries(s)) s.sel = e, s.page = P_HOME, run(s), crossings();
        for (const int area : {static_cast<int>(GAME), static_cast<int>(OURS)}) {
            const auto rows = rowsOf(s, area, -1);
            s.page = P_SETTINGS, s.area = area;
            if (rows.empty()) run(s);
            for (const int i : rows) {
                pickRow(s, area, i);
                Row& r = s.rows[static_cast<size_t>(i)];
                for (size_t c = 0; c < std::max<size_t>(1, r.choices.size()); ++c) {
                    if (!r.choices.empty()) r.now = static_cast<double>(c);
                    run(s), crossings();
                }
            }
            s.asleep = true, run(s), crossings(), s.asleep = false;
            s.trouble = "The change was not taken: see the log for the reason.", run(s), s.trouble.clear();
        }
    }
    ui::State c = base.base;
    c.page = ui::COVER;
    for (const bool load : {false, true})
        for (int phase = 1; phase < lg::Cover::FADING; ++phase)
            for (const int screen : {static_cast<int>(lg::NO_PLAYER), static_cast<int>(lg::PAUSED)}) {
                lg::Cover v;
                v.load = load, v.phase = phase;
                c.coverTitle = lg::coverTitle(v), c.coverLine = lg::coverLine(v, screen), c.coverWaits = phase == lg::Cover::READY, c.coverKey = "Backspace";
                ui::frame(kCanvas, c, {});
            }
}

// ---- the game's sound, with a mixer of our own ------------------------------------------------------------------
namespace vq = vhquiet;
struct Mixer {  // does what menu/launch_sound_win.h does, on sessions that are only numbers
    std::vector<vq::Session> list{{"s1", "music"}, {"s2", "effects"}};
    vq::Quiet q;
    vq::Signs s;
    bool marker = false, markerFails = false, markerLate = false;
    void round(uint64_t now) {
        s.now = now;
        const vq::Do d = q.step(s, list);
        std::vector<std::string> quiet = d.quiet;
        if (d.mark && markerFails) q.notMuted(quiet), quiet.clear();
        else if (d.mark) marker = true;
        if (!quiet.empty() && !marker) markerLate = true;  // nothing may be muted without it
        for (vq::Session& x : list) {
            for (const auto& id : d.loud) if (id == x.id) x.muted = false;
            for (const auto& id : quiet) if (id == x.id) x.muted = true;
        }
        if (d.unmark) marker = false;
    }
    void say(int page, uint64_t now) { s.page = page, s.saidAt = now; }
    int muted() const { return static_cast<int>(std::count_if(list.begin(), list.end(), [](const vq::Session& x) { return x.muted; })); }
    void run(uint64_t from, uint64_t to, int page = -1) { for (uint64_t t = from; t < to; t += 250) { if (page >= 0) say(page, t); round(t); } }
};

// ---- the loading page, played through ---------------------------------------------------------------------------
static int g_plays = 0, g_heard = 0, g_leftSilent = 0;  // every timeline below carries the sound along
struct Step { double at; std::function<void(lg::CoverSigns&)> change; };
struct Ended { std::string why; double at = 0; int phases = 0; double ready = 0; bool hid = false; uint64_t held = 0; int breaks = 0, returns = 0; std::string stages; bool early = false; };
// 30 rounds a second; TICKS false: the script stands still.
static Ended play(bool load, std::vector<Step> steps, double end, uint64_t limit = lg::kLimit, bool questionBefore = false, bool brief = false) {
    lg::Cover c;
    Mixer mixer;
    lg::CoverSigns s;
    bool ticks = false;
    s.screen = load ? lg::PAUSED : lg::NO_PLAYER;
    c.begin(load, 1000, limit, questionBefore);
    c.brief = brief;
    Ended out;
    ++g_plays;
    int round = 0;
    size_t next = 0;
    for (double t = 0; t <= end; t += 0.033) {
        s.key = s.cut = s.away = s.click = false;
        while (next < steps.size() && steps[next].at <= t) steps[next++].change(s);
        ticks = s.ticks != 0;
        if (ticks) ++s.ticks;
        s.now = 1000 + static_cast<uint64_t>(t * 1000);
        s.player = s.screen == lg::WORLD;
        c.step(s);
        if (c.leaves() && (s.loading || s.fade)) out.early = true;  // the game's loading can be seen under the fade
        out.phases |= 1 << c.phase, out.hid = out.hid || c.hidden;
        if (c.phase == lg::Cover::READY && !out.ready) out.ready = t;
        out.held = c.held, out.breaks = c.breaks, out.returns = c.returns, out.stages = lg::stages(c);
        mixer.say(c.leaves() ? vq::NONE : vq::COVER, s.now);
        if (round++ % 8 == 0) mixer.round(s.now);
        if (!c.leaves() && round > 1 && !mixer.muted()) ++g_heard;  // never a sound before the page begins to go
        if (!c.up()) {
            mixer.run(s.now, s.now + 600);
            if (mixer.muted() || mixer.marker || mixer.markerLate) ++g_leftSilent;
            out.why = c.why, out.at = t;
            return out;
        }
    }
    out.why = "still up", out.at = end;
    return out;
}
using S = lg::CoverSigns;
static Step screen(double at, int v) { return {at, [v](S& s) { s.screen = v; }}; }
static Step loads(double at, bool on) { return {at, [on](S& s) { s.loading = on; }}; }
static Step fade(double at, bool on) { return {at, [on](S& s) { s.fade = on; }}; }
static Step runs(double at, bool on) { return {at, [on](S& s) { s.ticks = on ? 1u : 0u; }}; }
static Step key(double at) { return {at, [](S& s) { s.key = true; }}; }
static Step camera(double at) { return {at, [](S& s) { s.camera = true; }}; }
static Step plays(double at) { return {at, [](S& s) { s.playing = s.display = true; }}; }
static std::vector<Step> with(std::vector<Step> a, const std::vector<Step>& b) {
    a.insert(a.end(), b.begin(), b.end());
    std::stable_sort(a.begin(), a.end(), [](const Step& x, const Step& y) { return x.at < y.at; });
    return a;
}
static std::string told(const Ended& e) { return e.why + " at " + number(e.at, 0.1); }

static void cover() {
    // 2026-12-22 18:10:56 to 18:11:39: Start at 0
    const std::vector<Step> start = {screen(2.04, lg::PAUSED), screen(4.08, lg::SYSTEM_PAUSE), screen(4.45, lg::PAUSED), runs(6.20, true), fade(6.21, true), screen(8.76, lg::WORLD), fade(9.4, false),
                                     fade(16.70, true), screen(17.75, lg::SYSTEM_PAUSE), screen(18.00, lg::WORLD), fade(19.66, false)};
    Ended e = play(false, with(start, {key(24.0), camera(24.3), plays(27.7)}), 60);
    check("start: it stays past the world, the fade and the short stop, says \"press any key\", and goes when you play and the display is there",
          e.why == "you play and the display is there" && e.at > 29.4 && e.at < 29.8 && e.ready > 20.2 && e.ready < 20.5, told(e) + ", ready at " + number(e.ready, 0.1));
    check("... after a hold of 1.5 s without a break, and a fade of 0.3 s", e.held >= 1500 && e.held < 1600 && !e.breaks && e.stages.find("the hold 1.5 s, the fade 0.3 s") != std::string::npos, e.stages);
    check("... and the log says how long each stage took", e.stages.find("the game 8.8 s, the place ") == 0 && e.stages.find("your key ") != std::string::npos && e.stages.find("your display ") != std::string::npos, e.stages);
    e = play(false, with(start, {key(24.0), camera(24.3), plays(27.7), fade(28.6, true), fade(28.9, false)}), 60);
    check("a dark or loading screen in the hold: the 1.5 s begin again", e.why == "you play and the display is there" && e.breaks == 1 && e.held >= 1500 && e.at > 32.0 && e.at < 32.4, told(e) + " " + e.stages);
    e = play(false, with(start, {key(24.0), camera(24.3), plays(27.7), screen(28.6, lg::NO_PLAYER), screen(29.0, lg::WORLD)}), 60);
    check("... the game's loading page in the hold: the same", e.breaks == 1 && e.held >= 1500 && e.at > 32.1 && e.at < 32.5, told(e) + " " + e.stages);
    e = play(false, with(start, {key(24.0), camera(24.3), plays(27.7), fade(28.6, true), screen(28.6, lg::PAUSED), screen(32.0, lg::WORLD), fade(32.1, false)}), 60);
    check("... and for longer than 1.5 s: it stays over it", e.breaks == 1 && e.held >= 1500 && e.at > 35.2 && e.at < 35.6, told(e) + " " + e.stages);
    {
        std::vector<Step> flicker = with(start, {key(24.0), camera(24.3), plays(27.7)});
        for (double t = 28.5; t < 200; t += 1.0) flicker.push_back(fade(t, true)), flicker.push_back(fade(t + 0.1, false));
        e = play(false, flicker, 200);
        check("a picture that never holds: the limit of three minutes ends it, and nothing before", e.why == "the limit" && e.held == 0 && e.at > 180 && e.at < 181, told(e) + " " + e.stages);
    }
    e = play(false, with(start, {key(24.0), camera(24.3), plays(27.7), {28.2, [](S& s) { s.question = true; }}}), 60);
    check("a question in the hold: it goes at once", e.why == "the game asks something" && e.at < 28.3 && !e.held, told(e));
    e = play(false, start, 60, lg::kLimit, false, true);
    check("the row off: it goes when the game is there and nothing of loading was seen for 3 s", e.why.find("is off") != std::string::npos && e.held >= 1500 && e.at > 12.5 && e.at < 12.9, told(e) + " " + e.stages);
    e = play(false, with({start.begin(), start.begin() + 6}, {fade(15.0, false)}), 60, lg::kLimit, false, true);
    check("... not while it is dark or loads", e.held >= 1500 && !e.early && e.at > 18.1 && e.at < 18.5, told(e));
    e = play(false, start, 90);
    check("start with nobody at the keyboard: 15 s after it said so it goes", e.why == "nobody pressed a key" && e.at > 35.5 && e.at < 36.2, told(e));
    e = play(false, with(start, {camera(18.2), plays(21.5)}), 60);
    check("start with somebody steering already: no \"press any key\" in between", e.why == "you play and the display is there" && !(e.phases & 1 << lg::Cover::READY) && e.at < 23.6, told(e));
    // The ten starts of 2026-12-22 that say it: "in game", this many seconds later the loading screen or a fade once more, and
    // for how long (the lines "garages: pause menu, loading screen or fade" and "the game runs again", 15 s after its end).
    static const double again[][2] = {{8.023, 3.03}, {7.967, 3.02}, {8.162, 2.98}, {7.941, 2.96}, {7.746, 2.99}, {7.916, 3.00}, {7.789, 2.94}, {7.914, 3.06}, {8.148, 2.84}, {8.045, 2.88}};
    int right = 0, seenBefore = 0;
    std::string wrong;
    for (const auto& a : again) for (const bool byLoading : {true, false}) for (const double steers : {1.0, 6.0, 9.0, 14.0, 90.0}) {
        const double world = 29.97, from = world + a[0], to = from + a[1];  // as at 23:00:21.463, 29.97 s after "Start"
        const auto dark = byLoading ? loads : fade;
        std::vector<Step> t = with({screen(23.19, lg::PAUSED), screen(25.59, lg::SYSTEM_PAUSE), screen(25.86, lg::PAUSED), runs(26.0, true), loads(26.0, true), screen(world, lg::WORLD), loads(world + 0.05, false)},
                                   {dark(from, true), screen(from + 1.0, lg::SYSTEM_PAUSE), screen(from + 1.2, lg::WORLD), dark(to, false), key(world + steers), camera(world + steers + 0.3), plays(world + steers + 3.3)});
        const Ended x = play(false, t, 200);
        const bool good = !x.early && x.at > to + 1.8 && (steers > 60 ? x.why == "nobody pressed a key" : x.why == "you play and the display is there" && x.held >= 1500);
        right += good;
        if (!good) wrong += "\n    " + number(a[0], 0.001) + (byLoading ? " loading" : " fade") + ", steers after " + number(steers, 0.1) + ": " + told(x) + "; " + x.stages;
        seenBefore += world < from;  // the page of builds up to 25 went with "in game"
    }
    check("paused, in game, loading screen again, in game: in none of the ten real starts it goes before the end of the second one", right == 100, std::to_string(right) + " of 100" + wrong);
    check("... with the old rule (gone with \"in game\") it was seen every time", seenBefore == 100);
    e = play(false, with(start, {key(9.8), camera(10.0), plays(10.5)}), 60);
    check("start: you steer and the display is there long before the second loading: it waits for that", e.at > 22.8 && e.at < 23.2 && !e.early && e.held >= 1500, told(e) + " " + e.stages);
    e = play(false, with(start, {key(20.4), camera(20.4), loads(20.9, true), loads(21.9, false), loads(23.0, true), loads(24.0, false), plays(25.0)}), 60);
    check("a third and a fourth loading: each leads back, none is seen", !e.early && e.returns == 2 && e.why == "you play and the display is there" && e.at > 26.7, told(e) + " " + e.stages);
    e = play(false, with(start, {key(24.0), camera(24.3), plays(27.7), {28.0, [](S& s) { s.fadeIn = true; }}, {28.5, [](S& s) { s.fadeIn = false; }}}), 60);
    check("a picture that still comes back from the dark is not there yet", e.breaks == 1 && e.held >= 1500 && e.at > 30.8, told(e) + " " + e.stages);
    e = play(false, with(start, {{19.0, [](S& s) { s.fadeIn = true; }}, key(26.0), camera(26.3), plays(27.7)}), 60);
    check("... but a sign that is stuck holds it for 5 s only", e.why == "you play and the display is there" && e.held >= 1500 && e.at < 30, told(e) + " " + e.stages);
    // 23:17:43: "in game", and the game's loading screen is drawn for 1 to 2 s more while none of the answers says so
    for (const bool brief : {false, true}) {
        e = play(false, {screen(20.0, lg::PAUSED), runs(26.0, true), screen(33.05, lg::WORLD), key(33.3), camera(33.4), plays(33.5)}, 90, lg::kLimit, false, brief);
        check(std::string("no answer of the game says that it still loads: the page stays 3 s after \"in game\" at least") + (brief ? ", with the row off" : ", and 12 s for the second loading"),
              e.held >= 1500 && (brief ? e.at > 36.2 && e.at < 36.7 : e.at > 46.4 && e.at < 47.5), told(e) + " " + e.stages);
    }
    // 22:12:08 the second start of that day
    e = play(false, {screen(1.0, lg::PAUSED), screen(3.04, lg::SYSTEM_PAUSE), screen(3.40, lg::PAUSED), runs(4.94, true), screen(7.93, lg::WORLD), fade(15.84, true), screen(17.04, lg::SYSTEM_PAUSE), screen(17.30, lg::WORLD),
                     fade(18.90, false), key(20), camera(20.2), plays(23.4)}, 60);
    check("start, 22:12", e.why == "you play and the display is there" && e.at < 25.5, told(e));
    e = play(false, with({start.begin(), start.begin() + 7}, {key(30), camera(30.1), plays(33.3)}), 60);
    check("start without the second fade: it waits 12 s for one, not longer", e.ready > 20.5 && e.ready < 21.5 && e.why == "you play and the display is there", told(e));
    // a scene of the story after the start or the load
    e = play(false, with(start, {{22.0, [](S& s) { s.cut = true; }}}), 60);
    check("a scene that begins with another picture is not covered", e.why.find("a scene") == 0 && e.at < 22.1, told(e));
    for (const bool talk : {true, false}) {
        e = play(true, with({runs(0.0, false), runs(8.0, true), screen(10.8, lg::WORLD)}, {{11.5, [talk](S& s) { (talk ? s.talk : s.prompt) = true; }}}), 60);
        check(talk ? "a scene that speaks right after a load is not covered" : "a prompt of the game right after a load is not covered", e.at < 11.6 && e.why != "still up", told(e));
    }
    e = play(true, with({runs(8.0, true), screen(10.8, lg::WORLD), fade(18.9, true), fade(20.2, false)}, {key(23.0)}), 60);
    check("a scene without words: after a key without the game's camera it goes within 3 s", e.why.find("perhaps a scene") != std::string::npos && e.at < 26.6, told(e));
    // a question of the game
    const Step ask{5.0, [](S& s) { s.question = true; }}, answer{9.0, [](S& s) { s.question = false; }};
    e = play(false, with(start, {ask, answer, key(24.0), camera(24.3), plays(27.7)}), 60);
    check("a question while loading: the page makes room at once and comes back", e.hid && e.why == "you play and the display is there", told(e));
    e = play(false, with(start, {{10.0, [](S& s) { s.question = true; }}}), 60);
    check("a question in the world: the page goes and stays away", e.why == "the game asks something" && e.at < 10.1, told(e));
    e = play(false, with(start, {{0.0, [](S& s) { s.question = true; }}, {3.0, [](S& s) { s.question = false; }}, key(24.0), camera(24.3), plays(27.7)}), 60, lg::kLimit, true);
    check("a question that was said to be open before is not believed at first", !e.hid && e.why == "you play and the display is there", told(e));
    e = play(false, {{0.0, [](S& s) { s.question = true; }}}, 13.0, lg::kLimit, true);
    check("... but after 12 s the player can answer it", e.hid);
    // the limits
    e = play(false, {screen(2, lg::PAUSED)}, 300);
    check("a game that never comes up: the page goes after three minutes", e.why.find("the limit") == 0 && e.at > 180 && e.at < 181, told(e));
    e = play(false, with({start.begin(), start.begin() + 6}, {runs(12.0, false)}), 60);
    check("scripts that hang in the world: 20 s", e.why.find("do not answer") != std::string::npos && e.at > 31.9 && e.at < 32.6, told(e));
    e = play(false, with({start.begin(), start.begin() + 6}, {}), 200);
    check("a screen that stays dark: up to the limit, no 30 or 45 s before it", e.why == "the limit" && e.at > 180 && e.at < 181, told(e));
    e = play(false, with({start.begin(), start.begin() + 6}, {{30.0, [](S& s) { s.click = true; }}, {61.0, [](S& s) { s.click = true; }}}), 200);
    check("a click takes it away once it has been up for a minute, not before", e.why == "you took it away with a click" && e.at > 60.9 && e.at < 61.3, told(e));
    e = play(false, with(start, {{3.0, [](S& s) { s.away = true; }}}), 60);
    check("the key takes it away at any time", e.why.find("you took it away") == 0 && e.at < 3.4, told(e));
    e = play(false, with(start, {{10.0, [](S& s) { s.ourMenu = true; }}}), 60);
    check("our menu goes before it", e.why == "our menu was opened" && e.at < 10.1);
    for (const int v : {static_cast<int>(lg::PAUSE_MENU), static_cast<int>(lg::SHOP), static_cast<int>(lg::UNKNOWN)}) {
        e = play(false, with(start, {screen(12.0, v)}), 60);
        check("a screen of the game in the world is not covered (" + std::to_string(v) + ")", e.why == "a screen of the game is open" && e.at < 12.1, told(e));
    }
    e = play(true, {runs(0, true), screen(1.0, lg::PAUSE_MENU)}, 60);
    check("it was no load: back in the pause menu it goes at once", e.why.find("no load") == 0 && e.at < 1.1, told(e));
    e = play(true, {runs(0, false), screen(0.3, lg::NO_PLAYER), screen(9.8, lg::PAUSED), runs(9.9, true), screen(12.5, lg::WORLD), fade(20.5, true), fade(21.8, false), key(24), camera(24.3), plays(27.6)}, 60);
    check("a load in which there is no player for as long as the scripts are silent: it stays", e.why == "you play and the display is there", told(e));
    e = play(true, {runs(0, false), screen(0.3, lg::NO_PLAYER)}, 60);
    check("back to the start screen instead of a load: it goes", e.why.find("start screen") != std::string::npos && e.at < 12.6, told(e));
    e = play(true, {runs(0, false), screen(0.3, lg::FRONT_END)}, 60);
    check("... at once when the game says so", e.why.find("start screen") != std::string::npos && e.at < 2.0, told(e));
    lg::Cover c;
    c.begin(false, 0);
    c.phase = lg::Cover::FADING, c.since = 1000, c.fadeMs = 450;
    check("the fade runs from full to nothing", c.alpha(1000) == 1.f && c.alpha(1225) > 0.45f && c.alpha(1225) < 0.55f && c.alpha(1450) == 0.f);
    check("in every one of these " + std::to_string(g_plays) + " courses no sound was heard while the page was up", g_heard == 0, std::to_string(g_heard) + " rounds");
    check("... and whatever ended it, the game is heard again within 0.6 s and the marker is gone", g_leftSilent == 0, std::to_string(g_leftSilent));
}

// ---- did it go too early? ----------------------------------------------------------------------------------------
static void after() {
    const auto watch = [](const std::vector<std::pair<double, std::function<void(lg::CoverSigns&)>>>& steps, int menuAt = -1) {
        lg::After a;
        lg::CoverSigns s;
        s.screen = lg::WORLD;
        a.begin(1000);
        std::vector<std::string> said;
        size_t next = 0;
        for (int t = 0; t <= 12000; t += 25) {
            while (next < steps.size() && steps[next].first * 1000 <= t) steps[next++].second(s);
            const std::string news = a.step(1000 + static_cast<uint64_t>(t), s.screen, s.loading, s.fade, menuAt >= 0 && t >= menuAt);
            if (!news.empty()) said.push_back(news);
        }
        return std::make_pair(a.first, said);
    };
    auto r = watch({});
    check("after the page: nothing came, said once after 10 s", r.first == -1 && r.second.size() == 1 && r.second[0] == "nothing came back in the 10 s after the cover: no loading screen, no fade", r.second.empty() ? "" : r.second[0]);
    r = watch({{8.045, [](S& s) { s.loading = true; }}, {9.0, [](S& s) { s.fade = true; }}});
    check("after the page: a loading screen after 8 s is said at once, a fade after it too, and both in the end", r.first == 8050 && r.second.size() == 3 && r.second[0] == "came back after the cover: a loading screen, 8050 ms after it went" &&
          r.second[1].find("a fade") != std::string::npos && r.second[2].find("something had come back, first after 8050 ms") != std::string::npos, r.second.empty() ? "" : r.second[0]);
    r = watch({{3.0, [](S& s) { s.screen = lg::PAUSED; }}}, 2000);
    check("after the page: your own pause menu is no loading", r.first == -1 && r.second.size() == 1);
}

// ---- silent while loading: every way out ------------------------------------------------------------------------
static void sound() {
    const auto loud = [](const Mixer& m) { return m.muted() == 0 && !m.marker && !m.markerLate && !m.q.pending(); };
    struct Way { const char* name; const char* why; std::function<void(Mixer&)> out; };
    const Way ways[] = {
        {"the page goes", "the page has gone", [](Mixer& m) { m.say(vq::NONE, 10000); m.run(10000, 11000); }},
        {"the row is switched off while the page is up", "the row was switched off", [](Mixer& m) { m.s.on = false; m.run(10000, 11000, vq::LAUNCH); }},
        {"the page's thread hangs", "the page does not answer", [](Mixer& m) { m.run(10000, 16000); }},
        {"the game's window has gone", "the game's window has gone", [](Mixer& m) { m.s.window = false; m.run(10000, 11000, vq::LAUNCH); }},
        {"the menu is unloaded while the page is up", "the menu is unloaded", [](Mixer& m) { m.s.stop = true; m.run(10000, 11000, vq::LAUNCH); }},
        {"ten minutes on one page", "the limit", [](Mixer& m) { m.run(10000, 602000, vq::LAUNCH); }},
    };
    for (const Way& w : ways) {
        Mixer m;
        m.run(1000, 10000, vq::LAUNCH);
        const bool silent = m.muted() == 2 && m.marker;
        w.out(m);
        check(std::string("sound: off while the page is up, on again when ") + w.name, silent && loud(m) && m.q.why == w.why, m.q.why + ", " + std::to_string(m.muted()) + " muted");
    }
    {
        Mixer m;
        m.run(1000, 6000, vq::LAUNCH), m.run(6000, 60000, vq::COVER);
        check("sound: from the launch screen to the loading page without a gap", m.muted() == 2);
        m.run(60000, 400000, vq::COVER);
        check("sound: a long loading page stays silent", m.muted() == 2);
    }
    {
        Mixer m;
        m.list[1].muted = true;
        m.run(1000, 5000, vq::LAUNCH);
        const size_t ours = m.q.count();
        m.say(vq::NONE, 5000), m.run(5000, 6000);
        check("sound: what the player had muted stays muted", ours == 1 && !m.list[0].muted && m.list[1].muted && !m.marker);
    }
    {
        Mixer m;
        m.list.clear();
        m.run(1000, 5000, vq::LAUNCH);
        const bool none = !m.marker && m.q.count() == 0;
        m.list = {{"s1", "music"}};
        m.run(5000, 5250, vq::LAUNCH);
        const bool first = m.muted() == 1;
        m.list.push_back({"s2", "effects"});
        m.run(5250, 5500, vq::LAUNCH);
        check("sound: a game that opens its sound late, and more of it later: each is off in the next round", none && first && m.muted() == 2);
        m.say(vq::NONE, 6000), m.run(6000, 7000);
        check("... and all are on again", loud(m));
    }
    {
        Mixer m;
        m.run(1000, 5000, vq::LAUNCH);
        m.list[0] = {"s3", "music", true};  // closed and opened anew: Windows hands on the mute with the name
        m.run(5000, 6000, vq::LAUNCH);
        m.say(vq::NONE, 6000), m.run(6000, 7000);
        check("sound: a session that came back with our mute is switched on as well", loud(m));
    }
    {
        Mixer m;
        m.run(1000, 5000, vq::LAUNCH);
        const vq::Session gone = m.list[0];
        m.list.erase(m.list.begin());
        m.say(vq::NONE, 5000), m.run(5000, 20000);
        const bool waits = m.marker && m.q.names() == std::vector<std::string>{"music"} && !m.list[0].muted;
        m.list.push_back({"s9", gone.name, true});
        m.run(20000, 21000);
        check("sound: one that has gone meanwhile is remembered until it can be put right", waits && loud(m));
    }
    {  // the game ended while it was muted: the next start
        for (const bool page : {false, true}) for (const bool on : {true, false}) {
            Mixer m;
            m.marker = true, m.q.left({"music", "effects"});
            m.s.on = on;
            m.list = {{"n1", "music", true}, {"n2", "effects", true}, {"n3", "voice", true}};  // the third: another name, as on another output
            m.run(1000, 5000, page ? vq::LAUNCH : -1);
            const bool during = page && on ? m.muted() == 3 && m.marker : m.muted() == 0;
            m.say(vq::NONE, 5000), m.run(5000, 6000);
            const bool soon = m.muted() == 0;
            m.list.push_back({"n4", "late", true});  // opened later, still with the mute of the last run
            m.run(6000, 80000);
            check(std::string("sound: a marker of the last run, ") + (page ? "with" : "without") + " a page, the row " + (on ? "on" : "off") + ": every session is loud again, whatever its name",
                  during && soon && m.muted() == 0 && !m.marker);
        }
        Mixer m;
        m.marker = true, m.q.left({"music"}), m.list.clear();
        m.run(1000, 5000);
        const bool kept = m.marker;
        m.list = {{"n1", "music", true}};
        m.run(5000, 80000);
        check("sound: ... and the marker stays until the session is there", kept && loud(m));
    }
    {
        Mixer m;
        m.markerFails = true;
        m.run(1000, 5000, vq::LAUNCH);
        check("sound: no marker, no mute", m.muted() == 0 && !m.markerLate);
    }
    {
        Mixer m;
        m.run(1000, 5000, vq::LAUNCH);
        m.list[0].muted = false;  // the player, in Windows' mixer
        m.run(5000, 9000, vq::LAUNCH);
        const bool let = !m.list[0].muted && m.list[1].muted;
        m.s.front = false, m.run(9000, 12000, vq::LAUNCH);
        m.s.front = true, m.list[1].muted = false;  // the game layer, when the window comes back
        m.run(12000, 13000, vq::LAUNCH);
        check("sound: loud by the player's hand: let be; by the layer when the window comes back: off again", let && !m.list[0].muted && m.list[1].muted);
        m.say(vq::NONE, 13000), m.run(13000, 14000);
        check("... and on at the end", loud(m));
    }
    {
        Mixer m;
        int fights = 0;
        m.run(1000, 2000, vq::LAUNCH);
        for (uint64_t t = 2000; t < 60000; t += 250) {
            if (t % 1000 == 0) m.s.front = false; else if (t % 1000 == 250) m.s.front = true, m.list[0].muted = false;
            const bool before = m.list[0].muted;
            m.say(vq::LAUNCH, t), m.round(t);
            fights += !before && m.list[0].muted;
        }
        check("sound: no endless quarrel with somebody who keeps switching it on", fights <= vq::kAgain, std::to_string(fights));
    }
}

// ---- is a save being loaded? ------------------------------------------------------------------------------------
struct LStep { double at; std::function<void(lg::LoadSigns&)> change; };
static double watch(std::vector<LStep> steps, double end, std::string* why = nullptr) {  // when it is said, -1 never; twice: -2
    lg::LoadWatch w;
    lg::LoadSigns s;
    s.player = 0x1000, s.body = 77, s.ticks = 1;
    bool ticks = true;
    size_t next = 0;
    double said = -1;
    for (double t = -3; t <= end; t += 0.05) {
        while (next < steps.size() && steps[next].at <= t) steps[next++].change(s);
        ticks = s.ticks != 0;
        if (ticks) ++s.ticks;
        s.now = static_cast<uint64_t>((t + 10) * 1000);
        lg::LoadSigns seen = s;
        static uint32_t last = 0;
        if (ticks) last = s.ticks;
        else seen.ticks = last;
        if (w.step(seen)) said = said < 0 ? t : -2;
        if (said >= 0 && why) *why = w.why;
    }
    return said;
}
using L = lg::LoadSigns;
static LStep lscreen(double at, int v, int menu = 0, int pages = 0) { return {at, [=](L& s) { s.screen = v, s.pauseMenu = menu, s.pages = pages; }}; }
static LStep lruns(double at, bool on) { return {at, [on](L& s) { s.ticks = on ? 1000000u + static_cast<uint32_t>(s.now) : 0u; }}; }
static void loads() {
    // Ten loads of 2026-12-20 and 21, seconds after the game's pause: "paused" for good, the script's last tick ("no script tick
    // for ..." counted back), its return, the world. Where the log has no line for "paused", the last tick stands for it: in the
    // five loads that have both they are at most 0.3 s apart.
    static const double kLoads[][4] = {{8.06, 8.26, 17.26, 20.02}, {10.49, 10.49, 20.29, 23.09}, {13.94, 13.94, 23.94, 26.45}, {28.52, 28.57, 37.97, 41.47}, {9.57, 9.57, 18.97, 21.54},
                                       {7.32, 7.32, 16.82, 20.09}, {6.91, 7.19, 16.29, 19.33}, {8.59, 8.59, 17.99, 21.14}, {5.97, 5.97, 16.37, 19.0}, {7.15, 7.16, 16.36, 18.89}};
    int good = 0, gone = 0, late = 0;
    std::string why;
    for (const auto& l : kLoads) {
        // the pause menu with its short "paused" after a second, the load, another character, the world
        const std::vector<LStep> load = {lscreen(0, lg::SYSTEM_PAUSE, 1), lscreen(1.0, lg::PAUSED, 0, 1), lscreen(2.6, lg::SYSTEM_PAUSE, 1), lscreen(l[0], lg::PAUSED), lruns(l[1], false), lruns(l[2], true),
                                         {l[2], [](L& s) { s.body = 78; }}, lscreen(l[3], lg::WORLD)};
        const double t = watch(load, l[3] + 20);
        good += t >= l[0] && t <= l[1] + 2.7;
        auto pointer = load;  // and with the character's pointer going at once
        pointer.insert(pointer.begin() + 5, {l[1] + 0.1, [](L& s) { s.player = 0; }});
        const double p = watch(pointer, l[3] + 20, &why);
        gone += p >= l[0] && p <= l[1] + 0.5;
        auto page = load;  // and with a page that says it is open all the while: known when the scripts are back
        page[3] = lscreen(l[0], lg::PAUSED, 0, 1);
        const double q = watch(page, l[3] + 20);
        late += q >= l[2] && q < l[3];
    }
    check("ten loads from the logs: each is known within 2.7 s, once", good == 10, std::to_string(good));
    check("... and within half a second when the character goes", gone == 10 && why == "the character has gone", std::to_string(gone) + " " + why);
    check("... and at the latest when the scripts come back with another character", late == 10, std::to_string(late));
    check("a death (18:26:43): nothing", watch({lscreen(5, lg::SYSTEM_PAUSE), lscreen(5.13, lg::WORLD), {5.0, [](L& s) { s.body = 80, s.player = 0x2000; }}}, 60) == -1);
    check("an arrest (22:14:49): nothing", watch({lscreen(18.9, lg::SYSTEM_PAUSE), lscreen(19.1, lg::WORLD)}, 60) == -1);
    check("a death with the game standing still for long: nothing without the pause menu before", watch({lscreen(5, lg::PAUSED), lruns(5, false), lruns(15, true), lscreen(17, lg::WORLD)}, 60) == -1);
    check("\"paused\" in the pause menu with a page of its own (12-21 16:38:53): nothing", watch({lscreen(0, lg::SYSTEM_PAUSE, 1), lscreen(0.8, lg::PAUSED, 0, 1), lscreen(7.9, lg::SYSTEM_PAUSE, 1), lscreen(9, lg::WORLD)}, 60) == -1);
    check("the pause menu for ten minutes with silent scripts: nothing", watch({lscreen(0, lg::PAUSE_MENU, 1), lruns(1, false), lruns(600, true), lscreen(601, lg::WORLD)}, 620) == -1);
    check("a question in the pause menu (\"load this game?\"): nothing yet", watch({lscreen(0, lg::PAUSE_MENU, 1), {3, [](L& s) { s.screen = lg::PAUSED, s.pauseMenu = 0, s.question = true; }}, lruns(3, false)}, 60) == -1);
    check("a page that cannot be read: nothing", watch({lscreen(0, lg::PAUSE_MENU, 1), lscreen(3, lg::PAUSED, -1), lruns(3, false)}, 60) == -1);
}

// ---- over the pause menu ----------------------------------------------------------------------------------------
struct Game {  // 100 rounds a second
    lg::Mask m;
    lg::MaskSigns s;
    std::string log;
    Game() { s.now = 1000, s.on = s.front = s.played = true; pass(500); }
    void pass(int ms) {
        for (int t = 0; t < ms; t += 10) {
            s.now += 10;
            if (m.step(s)) log += std::to_string(m.phase);
            s.key = false;
        }
    }
    void pause(bool byKey = true) {
        s.key = byKey;
        pass(20);
        s.screen = lg::SYSTEM_PAUSE, s.played = false;
        pass(40);
        s.screen = lg::PAUSE_MENU, s.pauseMenu = 1;
        pass(20);
    }
    void world() { s.screen = lg::WORLD, s.pauseMenu = 0, s.pages = s.question = false; pass(200), s.played = true, pass(500); }
};
static void mask() {
    using M = lg::Mask;
    {
        Game g;
        g.pause();
        check("the pause key while you play: our page", g.m.phase == M::UP);
        g.s.key = true, g.pass(100);
        g.world();
        check("... and away with the pause", g.m.phase == M::AWAY && g.log == "10", g.log);
        g.pause();
        check("... and again the next time", g.m.phase == M::UP);
    }
    const auto stays = [](const char* what, const std::function<void(Game&)>& f) {
        Game g;
        f(g);
        g.pass(1500);
        check(std::string("the game's own menu stays: ") + what, g.m.phase != M::UP && g.log.find('1') == std::string::npos, g.log);
    };
    stays("the row is off", [](Game& g) { g.s.on = false; g.pause(); });
    stays("opened by the game itself", [](Game& g) { g.pause(false); });
    stays("a scene runs", [](Game& g) { g.s.played = false; g.pass(1000); g.pause(); });
    stays("our menu is open", [](Game& g) { g.s.ourMenu = true; g.pass(500); g.pause(); });
    stays("another window is in front", [](Game& g) { g.s.front = false; g.pause(); });
    stays("a shop", [](Game& g) { g.s.screen = lg::SHOP; g.s.pages = true; g.s.played = false; g.pass(1000); g.s.key = true; g.pass(100); });
    stays("a message box", [](Game& g) { g.s.key = true; g.pass(20); g.s.screen = lg::QUESTION, g.s.question = true, g.s.pauseMenu = 1; });
    stays("an unknown screen", [](Game& g) { g.s.key = true; g.pass(20); g.s.screen = lg::UNKNOWN, g.s.pauseMenu = 1; });
    stays("the map by its own key", [](Game& g) { g.s.screen = lg::PAUSE_MENU, g.s.pauseMenu = 1, g.s.pages = true; });
    stays("the pause menu cannot be read", [](Game& g) { g.s.key = true; g.pass(20); g.s.screen = lg::PAUSED, g.s.pauseMenu = -1; });
    stays("the key was long before", [](Game& g) { g.s.key = true; g.pass(2000); g.pause(false); });
    {
        Game g;
        g.pause();
        g.s.question = true, g.pass(20);
        check("a question of the game over our page: ours goes at once", g.m.phase == M::BACK);
        g.s.question = false, g.pass(400);
        check("... and comes back when it is answered", g.m.phase == M::UP);
        g.m.let(true, "the map");
        g.s.pauseMenu = 0, g.s.pages = true, g.pass(3000);
        check("the game's map, opened from our page: ours stays away", g.m.phase == M::BACK);
        g.s.pauseMenu = 1, g.s.pages = false, g.pass(400);
        check("... Esc in the map leads back to our page", g.m.phase == M::UP);
        g.m.let(true, "the map");
        g.world();
        check("... or, if the game closes everything, into the world", g.m.phase == M::AWAY);
    }
    {
        Game g;
        g.pause();
        g.m.let(false, "you went to the game's own menu");
        g.pass(3000);
        check("the game's own menu, chosen on our page: it stays the game's until the pause ends", g.m.phase == M::GAME);
        g.world();
        g.m.quiet(g.s.now + 2500);
        g.pause();
        check("our own press of the pause key does not bring our page", g.m.phase == M::GAME);
    }
    for (const int wait : {150, 250, 400, 900, 2000}) {  // reported 2026-12-28: Esc pressed fast, and the game's own menu was there
        Game g;
        g.pause();
        g.m.quiet(g.s.now + 2500);
        g.m.let(false, "the game goes on");
        g.s.screen = lg::WORLD, g.s.pauseMenu = 0, g.s.played = true, g.pass(wait);
        g.pause();
        check(("Esc again " + std::to_string(wait) + " ms after the last one: our page once more").c_str(), g.m.phase == M::UP);
    }
    {
        Game g;
        g.pause();
        g.s.on = false, g.pass(500);
        check("switched off on the page itself: the page goes with the pause, not before", g.m.phase == M::UP);
        g.s.pauseMenu = -1, g.pass(20);
        check("a menu that cannot be read any more: ours goes", g.m.phase == M::GAME);
    }
}

static void keys() {
    const auto of = [](const char* text) { std::istringstream in(text); return lg::pauseKeys(in); };
    check("key file: Menu = Esc", of("[keys]\nMap = V\nMenu = Esc\n").keys == std::vector<int>{0x1B});
    check("key file: two keys, blanks, a comment", of("menu = P , Escape ; the pause\r\n").keys == std::vector<int>{'P', 0x1B});
    check("key file: the pad's Start counts when there is no Menu", of("Start=F10\nOptions=O\n").keys == std::vector<int>{0x79});
    check("key file: Menu goes before Start wherever it stands", of("Start=F10\nMenu=Tab\n").keys == std::vector<int>{0x09});
    check("key file: a line that is commented out does not count", of("#menu = P\n").from.empty() && of("#menu = P\n").keys == std::vector<int>{0x1B});
    check("key file: nothing in it, or a mouse button only: Esc", of("").keys == std::vector<int>{0x1B} && of("menu = mouse5\n").keys == std::vector<int>{0x1B});
    check("the key we press is Esc if it is bound, else the first", lg::pressFor({{'P', 0x1B}, ""}) == 0x1B && lg::pressFor({{'P', 'O'}, ""}) == 'P');
    check("screens by name", lg::screenOf(nullptr) == lg::WORLD && lg::screenOf("pause menu") == lg::PAUSE_MENU && lg::screenOf("message box") == lg::QUESTION && lg::screenOf("something new") == lg::UNKNOWN);
}

static std::string readAll(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
static void withSource(const std::filesystem::path& root) {
    // the rows exist, by exactly this name
    std::string source;
    for (const char* f : {"menu.cpp", "launch_screen.inc", "hud_widgets.inc", "platform_pages.inc", "esc_menu.inc"}) source += readAll(root / "menu" / f);
    std::string missing;
    for (const Pick& p : kPicks) {
        if (p.special) continue;
        std::string name = p.row;
        if (const auto o = name.find("\xC3\x98"); o != std::string::npos) name.replace(o, 2, "\\xC3\\x98");
        bool found = false;
        for (const char* kind : {"onOff(\"", "oneOf(\"", "buttonFor(\"", "keptRow(\""}) found = found || source.find(kind + name + "\"") != std::string::npos;
        if (!found) missing += std::string(" | ") + p.row;
    }
    check("every row of our side is a row of the menu", missing.empty(), missing);
    // the game's groups in the order of game_bridge.h
    check("the groups are those of the interface", readAll(root / "menu/game_bridge.h").find("enum Group { GENERAL, DISPLAY, HUD, NAVIGATION, SUBTITLES, AUDIO, CAMERA, CONTROLS, GROUPS };") != std::string::npos);
    // three languages
    g_cuts = g_outside = 0;
    State base = sample(true);
    const auto whole = [&base](const std::string& language) {
        g_look = BEFORE;
        g_cuts = g_outside = 0;
        drawEverything(base);
        check(language + ": nothing cut, nothing outside", g_cuts == 0 && g_outside == 0, std::to_string(g_cuts) + " cut, " + std::to_string(g_outside) + " outside " + g_firstOutside);
        g_look = OPEN_LOOK;
        for (const float size : {0.9f, 1.f, 1.15f, 1.3f}) {
            g_size = size, g_cuts = g_outside = g_crossings = 0, g_smallest = 1.f;
            drawEverything(base);
            check(language + ", open look, text size " + number(size, 0.01) + ": nothing cut, nothing outside, no word on another one, none too small",
                  g_cuts == 0 && g_outside == 0 && g_crossings == 0 && g_smallest * 1080.f > 17.f,
                  std::to_string(g_cuts) + " cut, " + std::to_string(g_outside) + " outside " + g_firstOutside + ", " + std::to_string(g_crossings) + " crossed " + g_crossed + ", smallest " + number(g_smallest * 1080.f, 0.1));
        }
        g_size = 1.f, g_look = BEFORE;
    };
    whole("English");
    std::set<std::string> texts = {"Paused", "The game stands still until you continue.", "Time in the game", "in the game's own menu", "Key while you play", "Mods on", "Your saved games", "Autosave",
                                   "Opens the game's own page.", "It cannot be opened directly yet: choose it in the game's own pause menu.", "In the game's menu",
                                   "What you change here is changed in the game's own menu too.", "The settings you need most. All of them: F4 > SETTINGS.", "The game's settings cannot be read here yet",
                                   "They are all in the game's own menu. It opens with the button, and the game's Esc brings you back into the game.", "Open the game's menu",
                                   "The game's scripts stand still right now. What you change is set as soon as they go on.", "The change was not taken: see the log for the reason.",
                                   "Show the game now", "Backspace", "Loading your game", "Your game is ready", "Settings", "Game", "Back", "Change", "Select", "Navigate", "Nothing to show yet",
                                   "Where you stand", "Cash", "Account", "Played with VINC\xC3\x98", "# on", "{} min ago", "# h ago", "# days ago", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
                                   "Look of the pause page", "See-through", "As before", "How solid the pause page is"};
    for (const EntryText& e : kEntry) texts.insert({e.name, e.what});
    for (const int area : {static_cast<int>(GAME), static_cast<int>(OURS)}) for (int g = 0; g < (area == GAME ? 8 : 5); ++g) texts.insert(groupName(area, g));
    for (const Pick& p : kPicks) {
        if (p.special != S_KEY && p.special != S_IDLE) texts.insert(p.row);
        texts.insert({p.shown(), p.help});
        if (p.verb) texts.insert(p.verb);
        if (p.done) texts.insert(p.done);
    }
    for (int phase = 1; phase < lg::Cover::FADING; ++phase) for (const bool load : {false, true}) for (const int v : {1, 3}) { lg::Cover c; c.load = load, c.phase = phase; texts.insert(lg::coverLine(c, v)); }
    for (const Row& r : escsample::ourRows()) for (const std::string& c : r.choices) texts.insert(c);
    for (const char* code : {"de", "es"}) {
        std::map<std::string, std::string> dict;
        vhlang::loadFile((root / "lang" / (std::string(code) + ".txt")).string(), dict);
        std::string none;
        int n = 0;
        for (const std::string& t : texts)
            if (!dict.count(t) && t.find("VINC\xC3\x98") != 0 && t != "English" && t != "Deutsch" && t != "Espa\xC3\xB1ol" && t.find("\xC2\xB0") == std::string::npos && ++n < 40) none += "\n    " + t;
        check(std::string(code) + ": every text of the page has a translation", none.empty(), std::to_string(n) + none);
        base.base.dict = &dict, base.base.lang = code[0] == 'd' ? 1 : 2;
        whole(code);
        const std::string stable = dict["PARTLY STABLE"];
        check(std::string(code) + ": the version says in this language how stable it is",
              !stable.empty() && std::any_of(g_texts.begin(), g_texts.end(), [&](const Drawn& t) { return t.text.find(stable) != std::string::npos; }));
    }
}

int main(int argc, char** argv) {
    for (const int look : {static_cast<int>(BEFORE), static_cast<int>(OPEN_LOOK)}) {  // what it does is the same in both
        g_look = look, g_which = look == BEFORE ? "" : "open look: ";
        pages();
        otherWindows();
        settings();
    }
    for (const float size : {0.9f, 1.15f, 1.3f}) g_size = size, g_which = "open look, text " + number(size, 0.01) + ": ", pages(), otherWindows(), settings();
    g_size = 1.f, g_which = "open look: ";
    openLook();
    readable();
    g_which.clear(), g_look = BEFORE;
    cover();
    after();
    sound();
    loads();
    mask();
    keys();
    if (argc > 1) withSource(argv[1]);
    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
