// Tests the launch screen without the game: the pages (menu/launch_ui.h) are driven by key presses and clicks on a
// canvas that only records what is drawn, and the files (menu/launch_files.h) are run on a folder of its own.
// With the source folder as its argument it also draws every page in German and Spanish from lang/de.txt and
// lang/es.txt (no text may have to be cut to fit) and checks the assistant's mod names against the shipped mods.
// What it cannot see: the game, the real overlay, the hand-over. Those need a start of the game.
#include "../menu/launch_files.h"
#include "../menu/lang.h"

#include <cstdio>
#include <fstream>

using namespace vhlaunchui;
namespace files = vhlaunchfiles;
namespace fs = std::filesystem;

static int g_pass = 0, g_fail = 0;
static void check(const char* what, bool ok) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
}

// ---- a canvas that records -------------------------------------------------------------------------------------
struct Drawn {
    std::string text;
    float x, y, size;
    int align;
};
static std::vector<Drawn> g_texts;
static int g_rects = 0, g_polys = 0, g_images = 0, g_cuts = 0, g_outside = 0;
static std::string g_firstOutside;
static void cRect(float, float, float, float, uint32_t) { ++g_rects; }
static void cPoly(const float*, int, uint32_t) { ++g_polys; }
static void cImage(int, float, float, float, float, float) { ++g_images; }
static void cText(const char* utf8, float x, float y, float size, uint32_t, int align) {
    g_texts.push_back({utf8, x, y, size, align});
    const float w = textWidth(utf8, size), left = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
    if (left < 0.004f || left + w > 0.996f || y < 0.f || y + size * 1.33f > 1.f) {
        if (!g_outside++) g_firstOutside = utf8;
    }
}
static const Canvas kCanvas{cRect, cPoly, cText, cImage, false, &g_cuts};

static Action run(State& s, const Input& in = Input{}) {
    g_texts.clear();
    return frame(kCanvas, s, in);
}
enum Key { ENTER, ESC, LEFT, RIGHT, UP, DOWN, SPACE };
static Action press(State& s, Key k, int times = 1) {
    Action last = NONE;
    for (int i = 0; i < times; ++i) {
        Input in;
        (k == ENTER ? in.enter : k == ESC ? in.esc : k == LEFT ? in.left : k == RIGHT ? in.right : k == UP ? in.up : k == DOWN ? in.down : in.space) = true;
        last = run(s, in);
    }
    return last;
}
static Action point(State& s, float x, float y, bool click) {
    Input in;
    in.mouse = true, in.mx = x, in.my = y, in.click = click;
    return run(s, in);
}
static bool shows(const std::string& part) {
    for (const auto& t : g_texts)
        if (t.text.find(part) != std::string::npos) return true;
    return false;
}
static bool draws(State s, const std::string& part) {  // on a copy: looking does not change anything
    run(s);
    return shows(part);
}

// Words into lines: launch_ui.h wrap, and the same with a limit for the menu's panels.
static void wrapping() {
    const std::string text = "Drive to the yellow marker and walk up to the customer, then wait a moment";
    const auto joined = [](const std::vector<std::string>& lines) {
        std::string all;
        for (const auto& l : lines) all += (all.empty() ? "" : " ") + l;
        return all;
    };
    const float size = 0.02f, width = 0.16f;
    const auto lines = wrap(text, width, size);
    bool fit = lines.size() > 1;
    for (const auto& l : lines) fit = fit && textWidth(l.c_str(), size) <= width;
    check("wrap: every line fits and no word is lost", fit && joined(lines) == text);
    check("wrap: no text, no line", wrap("", width, size).empty() && wrap("   ", width, size).empty());
    check("wrap: several blanks are one", joined(wrap("  one   two  ", width, size)) == "one two");
    const std::string wide(60, 'M');
    const auto alone = wrap("a " + wide + " b", width, size);
    check("wrap: a word that is too wide stands alone and uncut", alone.size() == 3 && alone[1] == wide);
    const auto letters = [](const std::string& t) { return static_cast<float>(t.size()); };
    const auto cut = wrapWords("aaaa bbbb cccc dddd eeee", 9.f, letters, 2);
    check("wrap: a limit of lines, the last one says that it goes on", cut.size() == 2 && cut[0] == "aaaa bbbb" && cut[1] == "cccc ...");
    check("wrap: a limit that is enough changes nothing", wrapWords("aaaa bbbb cccc", 9.f, letters, 2) == std::vector<std::string>{"aaaa bbbb", "cccc"});
    const auto one = wrapWords("Stra\xC3\x9F" "e nach Norden", 9.f, letters, 1);
    check("wrap: a letter of two bytes is not cut in half", one.size() == 1 && one[0] == "Stra ...");
    using Lines = std::vector<std::string>;
    check("box: a word that is too wide goes on in the next line", wrapBox("at abcdefghijkl no", 5.f, letters, 9) == Lines{"at", "abcde", "fghij", "kl no"});
    check("box: between two letters, never inside one", wrapBox("aa\xC3\x9F\xC3\x9F\xC3\x9F", 5.f, letters, 9) == Lines{"aa\xC3\x9F", "\xC3\x9F\xC3\x9F"});
    check("box: narrower than a letter: one each", wrapBox("abc", 0.5f, letters, 9) == Lines{"a", "b", "c"} && wrapBox("  ", 5.f, letters, 9).empty());
    check("box: else as before", wrapBox("  aaaa  bbbb cccc dddd", 9.f, letters, 2) == Lines{"aaaa bbbb", "cccc dddd"} && wrapBox("aaaa bbbb cccc dddd eeee", 9.f, letters, 2) == cut);
}
// The texts of the mod library in the size of a card there: 404 px at 13 px, four lines.
static void libraryTexts(const std::filesystem::path& root) {
    const float w = 404.f;
    const auto wide = [](const std::string& t) { return vhfont::width(t, 13.f); };
    for (const char* language : {"de.txt", "es.txt"}) {
        textcore::Lines file(root / "lang" / language);
        int texts = 0;
        std::string tooWide, lost;
        for (std::string_view line; file.next(line);) {
            const size_t eq = line.find(" => ");
            const std::string text(eq == std::string_view::npos ? line : line.substr(eq + 4));
            if (text.size() < 60 || text.size() > 240) continue;
            ++texts;
            std::string all;
            for (const auto& l : wrapBox(text, w, wide, 4)) {
                if (wide(l) > w) tooWide = l;
                all += (all.empty() ? "" : " ") + l;
            }
            if (wrapWords(text, w, wide).size() <= 4 && all != text && text.find("  ") == std::string::npos && text.back() != ' ') lost = text;
        }
        check("library: no line of a text is wider than its card", texts > 500 && tooWide.empty());
        if (!tooWide.empty()) printf("  %s: %s\n", language, tooWide.c_str());
        check("library: what fits into four lines is all there", lost.empty());
        if (!lost.empty()) printf("  %s: %s\n", language, lost.c_str());
    }
    std::string source;
    check("library: it breaks its lines that way", filecore::readWhole(root / "menu" / "mod_library.inc", source) == filecore::Read::done && source.find("wrapText(") == std::string::npos &&
                                                       source.find("vhhub::wrapTo(") != std::string::npos);
}

// ---- states to start from --------------------------------------------------------------------------------------
constexpr int kBuiltin = static_cast<int>(sizeof(kModTexts) / sizeof(kModTexts[0]));  // the player's own mods come after these
static State fresh(int own = 0, bool summaries = false) {
    State s;
    s.version = "1.0";
    for (const auto& m : kModTexts) s.mods.push_back({m.id, std::string("Mod ") + m.id, false, ""});
    for (int k = 1; k <= own; ++k)
        s.mods.push_back({"own-" + std::to_string(k), "Own mod " + std::to_string(k), false, summaries ? "A line from this mod's manifest." : ""});
    return s;
}
static std::vector<bool> switches(const State& s) {
    std::vector<bool> on;
    for (const auto& m : s.mods) on.push_back(m.on);
    return on;
}
static int tourPages(const State& s) {
    int n = 0;
    for (const auto& m : s.mods) n += m.on && hasTour(m);
    return n;
}

// The two pages about the interface: a walk through them, back and forth, a choice changed after arranging, the file.
static bool nothingCovered(const State& s, bool say = true) {
    const vhlayout::On on = vhlayout::widgetsOf(s.hud.choice);
    const vhlayout::Spots at = hudSpots(s);
    const vhlayout::Sizes size = vhlayout::sizes();
    for (int k = 0; k < vhlayout::kCount; ++k) {
        const size_t w = static_cast<size_t>(k);
        if (!on[w]) continue;
        if (hudCovers(s, k, at) || at[w].x < -0.0001f || at[w].y < -0.0001f || at[w].x + size[w].w > 1.0001f || at[w].y + size[w].h > 1.0001f) {
            if (say) printf("  display %d at %.4f, %.4f, size %.4f x %.4f, on a screen of %.3f to 1\n", k, at[w].x, at[w].y, size[w].w, size[w].h, s.wide);
            return false;
        }
    }
    return true;
}
static void interfacePages() {
    using namespace vhlayout;
    const auto widget = [](const char* key) { return kParts[partOf(key)].widget; };
    const auto on = [](const State& s, const char* key) { return s.hud.choice[static_cast<size_t>(partOf(key))]; };
    const auto mod = [](State& s, const char* id) -> ModInfo& {
        for (auto& m : s.mods)
            if (m.id == id) return m;
        return s.mods[0];
    };
    // where the middle of a display is on the page, for the pointer
    const auto middleOf = [](const State& s, int w, float& x, float& y) {
        const HudGround g = hudGround(s.wide);
        const Spot p = hudSpots(s)[static_cast<size_t>(w)];
        const Size z = vhlayout::sizes()[static_cast<size_t>(w)];
        x = g.x + (p.x + z.w / 2) * g.w, y = g.y + (p.y + z.h / 2) * g.h;
    };
    const auto drag = [&](State& s, int w, float toX, float toY) {  // the middle of W to this place of the player's screen
        float x, y;
        middleOf(s, w, x, y);
        const HudGround g = hudGround(s.wide);
        Input in;
        in.mouse = true, in.mx = x, in.my = y, in.click = in.held = true;
        run(s, in);
        in.click = false;
        for (int i = 1; i <= 4; ++i) in.mx = x + (g.x + toX * g.w - x) * i / 4, in.my = y + (g.y + toY * g.h - y) * i / 4, run(s, in);
        in.held = false;
        run(s, in);
    };
    State s = fresh();
    s.page = WELCOME;
    press(s, ENTER);
    run(s);
    check("interface: the first page shows the sets, Standard is chosen and recommended",
          s.page == SEE && setOf(s.hud.choice) == STANDARD && shows("What do you want to see?") && shows("Recommended") && shows("Standard with help"));
    check("interface: Standard has no minimap and no mirror", !on(s, "minimap") && !on(s, "mirror") && on(s, "status") && on(s, "compass"));
    {
        int parts = 0;
        for (int g = 0; g < 3; ++g) parts += static_cast<int>(hudGroupParts(g).size());
        bool rows = true, shown = true;
        for (int g = 0; g < 3; ++g) rows = rows && static_cast<int>(hudGroupParts(g).size()) <= kHudRows;
        for (int i = 0; i < kPartCount; ++i) shown = shown && shows(kParts[i].name);
        check("interface: every part of the rules is on the page, once, by its name", parts == kPartCount && rows && shown);
    }
    press(s, RIGHT);
    press(s, SPACE);
    check("interface: right and Space choose \"Standard with help\", which has the minimap", setOf(s.hud.choice) == HELP && on(s, "minimap"));
    press(s, LEFT);
    press(s, SPACE);
    press(s, DOWN);
    check("interface: down leads into the parts, and the line under them says what the first one is", s.sel == 100 && draws(s, "Health, stamina and focus"));
    check("interface: ... and which mods it shows more with", draws(s, "Needs, Injuries"));
    press(s, SPACE);
    check("interface: Space switches a part off, the choice is then your own", !on(s, "status") && setOf(s.hud.choice) == OWN && draws(s, "Your own choice"));
    press(s, SPACE);
    check("interface: switched on again it is the set again", setOf(s.hud.choice) == STANDARD);
    press(s, UP);
    check("interface: up from the first line leads back to the sets", s.sel < 4);
    {
        State h = s;
        const HudBox line = hudLineOf(partOf("arrows"));
        point(h, line.x + line.w / 2, line.y + line.h / 2, true);
        check("interface: a click switches the part under the pointer", on(h, "arrows") && setOf(h.hud.choice) == OWN);
        check("interface: a part that is a mod says that it needs the bundle", shows("Needs Better Life with:"));
        point(h, kL + 0.02f, 0.240f + 0.04f, true);
        check("interface: a click on a set takes the set", setOf(h.hud.choice) == STANDARD);
    }
    mod(s, "better-life").on = false;
    press(s, ENTER);
    run(s);
    check("interface: Enter leads to the ground, step 3 of 7", s.page == PLACE && draws(s, "Step 3 of 7") && draws(s, "Where should it be?"));
    check("interface: the game's displays away is a part of the bundle, so the bundle is on for the mods page", mod(s, "better-life").on);
    check("ground: the first time everything stands by itself and nothing covers anything", s.hudArranged && hudMovedCount(s) == 0 && nothingCovered(s) && shows("Arranged by itself"));
    {
        bool all = true;
        for (int set = 0; set < OWN; ++set)
            for (const float wide : {16.f / 9.f, 21.f / 9.f, 32.f / 9.f, 16.f / 10.f, 4.f / 3.f}) {
                State t = fresh();
                t.page = PLACE, t.wide = wide, t.hud.choice = choiceOf(set);
                run(t);
                all = all && nothingCovered(t);
            }
        check("ground: so it is for every set on 16:9, 21:9, 32:9, 16:10 and 4:3", all);
        unsigned seed = 7;
        bool own = true;
        for (int round = 0; round < 300; ++round) {
            State t = fresh();
            t.page = PLACE;
            for (auto&& part : t.hud.choice) seed = seed * 1664525u + 1013904223u, part = (seed >> 13) % 3 != 0;
            run(t);
            own = own && nothingCovered(t);
        }
        check("ground: and for 300 choices of your own", own);
    }
    // the keyboard
    press(s, SPACE);
    check("ground: Space takes the first display, its name is shown", s.hudPick >= 0 && widgetsOf(s.hud.choice)[static_cast<size_t>(s.hudPick)] && shows(kParts[vhiface::partOfWidget(s.hudPick)].name));
    s.hudPick = widget("compass");
    check("ground: the compass stands in the middle and says so", hudSpots(s)[COMPASS].mid && draws(s, "centred"));
    press(s, LEFT);
    check("ground: an arrow key takes it out of the middle in one step", s.hud.moved[COMPASS] && !hudSpots(s)[COMPASS].mid && nothingCovered(s) && draws(s, "Placed by hand:"));
    press(s, RIGHT);
    check("ground: ... and back near it, it is centred again", hudSpots(s)[COMPASS].mid && std::fabs(hudSpots(s)[COMPASS].x - midX(vhlayout::sizes()[COMPASS].w)) < 1e-5f);
    s.hudPick = widget("weapon");
    {
        const Spot before = hudSpots(s)[WEAPON];
        press(s, UP, 3);  // towards the money above it: the first step is free, the next one would lie on it
        check("ground: a step onto another display is not taken, and the page says so", std::fabs(hudSpots(s)[WEAPON].y - (before.y - kHudStepY)) < 1e-5f && s.hudNote == 1 && draws(s, "No room there"));
        press(s, LEFT, 3);
        check("ground: a free step is taken", hudSpots(s)[WEAPON].x < before.x - 0.01f && nothingCovered(s));
    }
    // the pointer
    drag(s, widget("money"), 0.30f, 0.50f);
    check("ground: a display is dragged to where the pointer lets it go", s.hud.moved[MONEY] && std::fabs(hudSpots(s)[MONEY].x + vhlayout::sizes()[MONEY].w / 2 - 0.30f) < 0.012f && s.hudGrab < 0 && nothingCovered(s));
    drag(s, widget("money"), 0.512f, 0.50f);
    check("ground: let go near the middle it is centred", hudSpots(s)[MONEY].mid && draws(s, "centred"));
    {
        const Spot before = hudSpots(s)[MONEY];
        float x, y;
        middleOf(s, widget("status"), x, y);
        const HudGround g = hudGround(s.wide);
        drag(s, widget("money"), (x - g.x) / g.w, (y - g.y) / g.h);
        check("ground: let go on another display it goes back", std::fabs(hudSpots(s)[MONEY].x - before.x) < 1e-5f && std::fabs(hudSpots(s)[MONEY].y - before.y) < 1e-5f && s.hudNote == 1 && nothingCovered(s));
    }
    {
        State t = s;
        const Size z = vhlayout::sizes()[FINDS];
        drag(t, widget("finds"), 0.25f, kEdgeY + z.h / 2 + 0.003f);
        check("ground: near the upper edge it catches on the edge", std::fabs(hudSpots(t)[FINDS].y - kEdgeY) < 1e-5f);
    }
    // back and forth
    const vhiface::Interface placed = s.hud;
    press(s, ENTER);
    check("ground: Enter leads to the kind of game, step 4 of 7", s.page == PROFILE && draws(s, "Step 4 of 7"));
    press(s, ESC);
    check("profile: Esc leads back to the ground, with the places as they were", s.page == PLACE && s.hud.moved == placed.moved && hudSpots(s)[MONEY].mid);
    press(s, ESC);
    check("ground: Esc leads back to the choice", s.page == SEE);
    press(s, ENTER);
    run(s);
    check("interface: the same choice again keeps your places", s.page == PLACE && s.hud.moved == placed.moved && nothingCovered(s));
    // the choice changed after arranging
    const auto movedOf = [](const vhiface::Interface& i) {
        const On there = widgetsOf(i.choice);
        int n = 0;
        for (size_t k = 0; k < kCount; ++k) n += there[k] && i.moved[k];
        return n;
    };
    press(s, ESC);
    {
        Choice next = s.hud.choice;
        next[static_cast<size_t>(partOf("minimap"))] = true, next[static_cast<size_t>(partOf("weather"))] = true, next[static_cast<size_t>(partOf("weapon"))] = false;
        hudChoose(s, next);
    }
    press(s, ENTER);
    run(s);
    check("interface: a changed choice keeps the places you gave, puts the new ones by themselves, and the one that is gone counts no more",
          s.page == PLACE && s.hud.moved[MONEY] && s.hud.moved[COMPASS] == placed.moved[COMPASS] && !s.hud.moved[MINIMAP] && nothingCovered(s) && hudMovedCount(s) == movedOf(placed) - 1);
    {
        State t = s;
        t.hud.choice[static_cast<size_t>(partOf("weapon"))] = true;
        run(t);
        check("interface: ... it had its place all along, for when it comes back", t.hud.moved[WEAPON] && vhiface::samePlace(t.hud.spots[WEAPON], placed.spots[WEAPON]) && nothingCovered(t));
    }
    {
        State t = s;  // a place given by hand where a new display now stands by itself: the old one gives way
        const Spot map = hudSpots(t)[MINIMAP];
        t.hud.choice[static_cast<size_t>(partOf("minimap"))] = false;
        t.hud.spots[RADIO] = {map.x, hudSpots(t)[STATUS].y - t.hudNow.size[RADIO].h - 0.002f, false}, t.hud.moved[RADIO] = true;  // just above the status, where the map will stand
        run(t);
        const bool alone = t.hud.moved[RADIO] && nothingCovered(t);
        t.hud.choice[static_cast<size_t>(partOf("minimap"))] = true;
        run(t);
        check("interface: a place of yours that a new display needs is given up, nothing covers anything", alone && !t.hud.moved[RADIO] && nothingCovered(t));
    }
    {
        State t = s;
        const float ow = buttonWidth("Put in order", vhslate::kButton, 0.15f);
        point(t, 0.5f - ow / 2 + 0.02f, kActY + 0.03f, true);
        check("ground: \"Put in order\" puts everything back by itself", hudMovedCount(t) == 0 && nothingCovered(t) && draws(t, "Arranged by itself"));
    }
    // on to the mods and the summary
    press(s, ENTER);
    press(s, ENTER);
    run(s);
    check("mods: the bundle is on and says that it belongs to the interface", s.page == MODS && mod(s, "better-life").on && shows("Belongs to your interface:") && shows("The game's own displays away"));
    mod(s, "better-life").on = false;
    check("mods: switched off it says what the interface then lacks", draws(s, "Off: your interface then lacks"));
    mod(s, "better-life").on = true;
    s.page = SUMMARY;
    check("summary: it names the interface, its displays and the places given by hand", draws(s, "Interface") && draws(s, "Your own choice") && draws(s, "Placed by hand:") && draws(s, "Step 7 of 7"));
    check("summary: Enter saves", press(s, ENTER) == SAVE);
    {
        State t = fresh();
        t.page = SEE, t.sel = 2;
        press(t, SPACE);
        check("interface: \"Only the game's own\" has nothing of ours", setOf(t.hud.choice) == GAME && hudCount(t.hud.choice) == 0);
        press(t, ENTER);
        run(t);
        check("interface: ... needs no mod, and the ground says that it is empty", !mod(t, "better-life").on && shows("Nothing of ours is on the screen"));
        State u = fresh();
        u.page = HOME;
        press(u, DOWN);
        check("home: \"Just the menu\" leaves the interface alone", press(u, ENTER) == SKIP && !u.hud.known && u.hud.choice == choiceOf(STANDARD) && !mod(u, "better-life").on);
    }
    // the file
    {
        const vhiface::Interface none = vhiface::read({{"lang", "de"}, {"setup", "1"}, {"profile", "2"}});
        check("file: an older one without the keys says nothing: Standard is proposed, nothing is to take over",
              !none.known && none.choice == choiceOf(STANDARD) && !vhiface::pending(none));
        State old = fresh();
        old.hud = none, old.page = PLACE;
        run(old);
        check("file: with it the ground arranges everything by itself", hudMovedCount(old) == 0 && nothingCovered(old));
        vhiface::Interface out = s.hud;
        const On there = widgetsOf(out.choice);
        for (size_t k = 0; k < kCount; ++k) out.moved[k] = out.moved[k] && there[k];  // the file has the places of what is chosen
        out.apply = 4;
        const vhiface::Ini ini = vhiface::written(out);
        vhiface::Interface in = vhiface::read(ini);
        bool same = in.known && in.choice == out.choice && in.moved == out.moved && in.apply == 4 && in.applied == 0 && vhiface::pending(in);
        for (size_t k = 0; k < kCount; ++k)
            if (out.moved[k]) same = same && in.spots[k].mid == out.spots[k].mid && std::fabs(in.spots[k].y - out.spots[k].y) < 0.0001f && (in.spots[k].mid || std::fabs(in.spots[k].x - out.spots[k].x) < 0.0001f);
        check("file: what the assistant writes is read back the same, and is to take over once", same && ini.at("hud_set") == "own" && ini.at("hud_places").find("money:mid,") != std::string::npos);
        State again = fresh();
        again.hud = in, again.page = PLACE;
        run(again);
        check("file: a setup done again starts with the places of the last one", again.hud.moved == out.moved && hudSpots(again)[MONEY].mid && nothingCovered(again));
    }
}

// Somebody who has an interface already: the two pages begin with it, and there is a way back from every change.
static void interfaceThatIsThere() {
    using namespace vhlayout;
    const auto have = [] {
        State s = fresh();
        s.hudNow = vhiface::present(textcore::Lines::of("toggle\tDisplay\tStatus widget\t1\nchoice\tDisplay\tMoney widget\t1\nchoice\tDisplay\tCompass widget\t1\n"),
                                    textcore::Lines::of("[places]\nstatus=0.0000,0.7000\nmoney=0.0500,0.6500\ncompass=mid,0.2000\n[known]\ncentred=1\n"), false, "", vhiface::Interface{});
        s.hud = s.hudNow.is, s.page = SEE;
        run(s);
        return s;
    };
    State s = have();
    const vhiface::Interface mine = s.hud;
    check("there: the page begins with it and says so", s.hudNow.there && draws(s, "As it is now") && hudCount(s.hud.choice) == 5 && !hudBackName(s));
    const HudBox help = hudCard(HELP);
    point(s, help.x + 0.02f, help.y + 0.03f, true);
    check("there: another set can be taken back", setOf(s.hud.choice) == HELP && draws(s, "Back to how it is now"));
    point(s, 0.5f, kActY + 0.02f, true);
    check("there: ... and then nothing has changed", vhiface::sameInterface(s.hud, mine) && draws(s, "As it is now") && hudToWrite(s, 3).empty());
    press(s, ENTER);
    run(s);
    check("there: on the ground everything stands where it stood, also two of yours that lie on each other", s.page == PLACE && hudMovedCount(s) == 3 && hudSpots(s)[STATUS].y == 0.7000f && vhiface::samePlace(hudSpots(s)[MONEY], {0.05f, 0.65f}));
    check("there: ... and the page says that they do", draws(s, "Some of your displays lie on each other"));
    check("there: looking at it changes nothing", hudAsItIs(s) && hudToWrite(s, 3).empty());
    const float ow = buttonWidth("Put in order", vhslate::kButton, 0.15f);
    point(s, 0.5f - ow / 2 + 0.02f, kActY + 0.03f, true);
    check("there: \"Put in order\" can be taken back as well", hudMovedCount(s) == 0 && nothingCovered(s) && draws(s, "Put my places back"));
    const vhiface::Ini lines = hudToWrite(s, 3);
    check("there: put in order it is something new to take over", lines.size() > 5 && lines.at("hud_apply") == "4" && lines.at("hud_kept") == "1" && lines.at("hud_places").empty());
    point(s, 0.5f, kActY + 0.03f, true);
    check("there: ... your places are back", hudMovedCount(s) == 3 && hudAsItIs(s));
    // your own choice, then a set by mistake
    press(s, ESC);
    const HudBox clock = hudLineOf(partOf("clock"));
    point(s, clock.x + 0.1f, clock.y + 0.02f, true);
    const Choice own = s.hud.choice;
    point(s, hudCard(GAME).x + 0.02f, help.y + 0.03f, true);
    check("there: a set over your own choice: the way back leads to that choice", hudCount(s.hud.choice) == 0 && draws(s, "Back to your own choice"));
    s.sel = 200 + static_cast<int>(hudGroupParts(1).size()) - 1;
    press(s, DOWN);
    press(s, SPACE);
    check("there: ... by the keys, too", s.hud.choice == own && draws(s, "Back to how it is now"));
    hudWritten(s);
    check("there: saved, it is the one there is", hudAsItIs(s) && hudToWrite(s, 4).empty() && draws(s, "As it is now"));
    // a new player: nothing to go back to but his own choice
    State n = fresh();
    n.page = SEE;
    run(n);
    check("new: a proposal is always written, also unchanged", !hudAsItIs(n) && hudToWrite(n, 0).at("hud_apply") == "1" && hudToWrite(n, 0).at("hud_kept") == "0" && !hudBackName(n));
}

// Every page in the states that matter, drawn once each: counts cut texts and texts outside the screen.
static void drawEverything(State base, int& pages) {
    const auto shot = [&](State s) {
        const int before = g_cuts, page = s.page, sel = s.sel;
        run(s);
        if (g_cuts > before) printf("  cut on page %d, focus %d, screen %.2f to 1\n", page, sel, s.wide);
        ++pages;
    };
    const auto at = [&](int page, int sel = 0) {
        State s = base;
        s.page = page, s.sel = sel;
        return s;
    };
    for (int sel = 0; sel < 3; ++sel) shot(at(LANG, sel));
    for (int done = 0; done < 2; ++done)
        for (int note = 0; note < 4; ++note)
            for (int profile = -1; profile < 4; ++profile) {
                State s = at(HOME, note % 3);
                s.setupDone = done != 0, s.profile = profile, applyProfile(s);
                s.saved = note == 1, s.newVersion = note == 2, s.saveFailed = note == 3, s.modsLate = note == 0 && profile == 0;
                shot(s);
            }
    shot(at(WELCOME));
    for (int set = 0; set <= vhlayout::OWN; ++set)  // the interface: every set, the focus on a set and on parts of each group
        for (const int sel : {0, 3, 100, 207, 306}) {
            State s = at(SEE, sel);
            s.hud.choice = vhlayout::choiceOf(set);
            if (set == vhlayout::OWN) s.hud.choice = vhlayout::choiceOf(vhlayout::ALL), s.hud.choice[3] = false;
            shot(s);
        }
    for (int set = 0; set < vhlayout::OWN; ++set)
        for (const float wide : {16.f / 9.f, 21.f / 9.f, 4.f / 3.f})
            for (int pick = -1; pick < vhlayout::kCount; pick += 3) {
                State s = at(PLACE);
                s.hud.choice = vhlayout::choiceOf(set), s.wide = wide, s.hudPick = pick, s.hudNote = pick == 2;
                shot(s);
            }
    for (const int page : {SEE, PLACE})  // ... and of somebody who has displays already: as it is now, and after a set over his own choice
        for (const int then : {0, 1, 2}) {
            State s = at(page);
            s.hudNow = vhiface::present(textcore::Lines::of("toggle\tDisplay\tStatus widget\t1\nchoice\tDisplay\tMoney widget\t1\n"),
                                        textcore::Lines::of("[places]\nstatus=0.0000,0.7000\nmoney=0.0500,0.6500\n[known]\ncentred=1\n"), false, "", vhiface::Interface{});
            s.hud = s.hudNow.is;
            if (then == 1) hudChoose(s, vhlayout::choiceOf(vhlayout::ALL));
            if (then == 2) s.hud.choice[3] = !s.hud.choice[3], hudChoose(s, vhlayout::choiceOf(vhlayout::HELP));
            shot(s);
        }
    for (int sel = 0; sel < 4; ++sel) shot(at(PROFILE, sel));
    for (int profile = -1; profile < 4; ++profile) {
        State s = at(MODS, 3);
        s.profile = profile, applyProfile(s);
        const int pagesOfMods = (static_cast<int>(s.mods.size()) + kModsPerPage - 1) / kModsPerPage;
        for (int p = 0; p < std::max(1, pagesOfMods); ++p) s.modPage = p, shot(s);
    }
    {
        State s = at(MODS);
        s.mods.clear();
        shot(s);
    }
    {
        State s = at(TOUR);
        for (auto& m : s.mods) m.on = true;
        for (s.tour = nextTour(s, 0, 1); s.tour >= 0; s.tour = nextTour(s, s.tour + 1, 1)) {
            s.sel = s.tour % 2;
            shot(s);
            s.page = TOUR;
        }
    }
    for (int sel = 0; sel < 5; ++sel)
        for (int v = 0; v < 3; ++v) {
            State s = at(SETTINGS, sel);
            s.look = v % 2, s.theme = v, s.style = v % 2, s.calm = v == 1;
            shot(s);
        }
    for (int profile = -1; profile < 4; ++profile)
        for (int v = 0; v < 3; ++v) {
            State s = at(SUMMARY);
            s.profile = profile, applyProfile(s);
            if (v == 2)
                for (auto& m : s.mods) m.on = true;
            s.look = v % 2, s.theme = v, s.style = v % 2, s.calm = v == 1;
            shot(s);
        }
    shot(at(COVER));
}

static std::string readAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
static void writeAll(const fs::path& p, const std::string& text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}

int main(int argc, char** argv) {
    wrapping();
    if (argc > 1) libraryTexts(argv[1]);
    // ---- first start: language, then home
    {
        State s = fresh();
        s.page = LANG, s.firstLang = true;
        check("language: the page shows all three, each in its own words",
              draws(s, "English") && draws(s, "Deutsch") && draws(s, "Espa\xC3\xB1ol") && draws(s, "Weiter auf Deutsch"));
        check("language: Esc does nothing here", press(s, ESC) == NONE && s.page == LANG);
        press(s, RIGHT);
        const Action act = press(s, ENTER);
        check("language: right and Enter choose German, load its table and lead to home",
              act == LANG_CHANGED && s.lang == DE && s.page == HOME && !s.firstLang);
        State t = fresh();
        t.page = LANG, t.firstLang = true;
        press(t, LEFT);
        check("language: the arrows wrap around", t.sel == ES);
        check("language: no step counter and no language marks on this page", !draws(t, "Step") && !draws(t, "DE  "));
    }
    // ---- home, first start
    {
        State s = fresh();
        check("home, first start: the main action, the skip and its hint are there",
              draws(s, "Set up your experience") && draws(s, "Skip: just the menu") && draws(s, "For everyone who only wants"));
        check("home, first start: no step counter", !draws(s, "Step"));
        check("home: Enter on the main action opens the assistant", press(s, ENTER) == NONE && s.page == WELCOME);
        check("welcome: Esc goes back to home", press(s, ESC) == NONE && s.page == HOME);
        s.mods[2].on = true;
        press(s, DOWN);
        const Action act = press(s, ENTER);
        check("home: skip takes \"Just the menu\", switches every mod off and asks for the save and the hand-over",
              act == SKIP && s.profile == 3 && modsOn(s) == 0 && s.setupDone);
        State t = fresh();
        press(t, DOWN, 2);
        const Action tick = press(t, SPACE);
        check("home: the tick is reached with the arrows, Space switches it and it is written at once", tick == PREFS && !t.show && t.sel == 2);
        check("home: Esc closes the screen", press(t, ESC) == CLOSE);
        State u = fresh();
        check("home: Space does nothing on a button", press(u, SPACE) == NONE && u.page == HOME && u.show);
    }
    // ---- home, set up before
    {
        State s = fresh();
        s.setupDone = true, s.profile = 0, applyProfile(s);
        const std::vector<bool> before = switches(s);
        check("home, set up: Start and the saved setup are shown", draws(s, "Start") && draws(s, "Saved setup") && draws(s, "More to do"));
        State t = s;
        check("home, set up: Enter starts the game", press(t, ENTER) == START);
        press(s, DOWN);
        check("home, set up: the second action opens the assistant again", press(s, ENTER) == NONE && s.page == WELCOME);
        check("setup again: profile and mods are as they were saved", s.profile == 0 && switches(s) == before && s.setupDone);
        State n = fresh();
        n.setupDone = true, n.saveFailed = true, n.saved = true, n.newVersion = true;
        check("home: a failed save is said, before anything else", draws(n, "Saving failed") && !draws(n, "New version") && !draws(n, "Saved."));
        n.saveFailed = false;
        check("home: \"saved\" comes before \"new version\"", draws(n, "Saved. Start loads") && !draws(n, "New version"));
        n.modsLate = true;
        check("home: mods that could not be switched any more are said", draws(n, "already running"));
    }
    // ---- the profile
    {
        State s = fresh();
        s.page = WELCOME;
        press(s, ENTER);
        check("welcome: Enter leads to the interface, step 2 of 7", s.page == SEE && draws(s, "Step 2 of 7"));
        s.page = PROFILE, s.sel = 0;
        check("profile: it is step 4 of 7", draws(s, "Step 4 of 7"));
        press(s, RIGHT);
        press(s, DOWN);
        check("profile: the arrows move the choice in the grid", s.sel == 3);
        press(s, UP);
        press(s, ENTER);
        check("profile: Enter takes it and proposes its mods", s.page == MODS && s.profile == 1 && modsOn(s) > 0);
        bool right = true;
        for (const auto& m : s.mods) right = right && m.on == (inProfile(1, m.id) || hudNeeds(s, m.id));
        check("profile: the proposal is exactly the profile's mods, and what the interface cannot do without", right && hudNeeds(s, "better-life"));
        // own ticks survive when the profile stays
        s.mods[0].on = !s.mods[0].on, s.mods[5].on = !s.mods[5].on;
        const std::vector<bool> mine = switches(s);
        press(s, ESC);
        check("mods: Esc goes back to the profile, with the choice on the saved one", s.page == PROFILE && s.sel == 1);
        press(s, ENTER);
        check("profile: the same profile again keeps the player's own ticks", s.page == MODS && switches(s) == mine);
        press(s, ESC);
        press(s, LEFT);
        press(s, ENTER);
        check("profile: another profile proposes anew", s.profile == 0 && switches(s) != mine);
        State h = fresh();
        h.page = PROFILE, h.sel = 0;
        point(h, 0.70f, 0.60f, false);
        check("profile: the pointer alone does not choose", h.sel == 0);
        point(h, 0.70f, 0.60f, true);
        check("profile: a click does", h.sel == 3);
    }
    // ---- the mods' list
    {
        State s = fresh(40 - kBuiltin);  // 40 mods: three pages
        s.page = MODS, s.profile = 3;
        check("mods: 40 mods make three pages", draws(s, "1 / 3") && draws(s, "0 of 40 on") && draws(s, "Step 5 of 7"));
        press(s, DOWN, 2);
        press(s, SPACE);
        check("mods: Space switches the line the focus is on", s.mods[2].on && modsOn(s) == 1);
        press(s, DOWN, 14);
        check("mods: the focus crosses to the next page", s.modPage == 1 && s.sel == 0);
        press(s, SPACE);
        press(s, RIGHT);
        check("mods: right turns the page", s.modPage == 2);
        press(s, DOWN, 20);
        check("mods: the focus stops at the last mod", s.modPage == 2 && s.sel == 7);
        press(s, SPACE);
        press(s, LEFT, 5);
        press(s, UP, 40);
        check("mods: back at the top, the ticks of all pages are kept", s.modPage == 0 && s.sel == 0 && s.mods[2].on && s.mods[16].on && s.mods[39].on && modsOn(s) == 3);
        const std::vector<bool> mine = switches(s);
        press(s, ESC);
        press(s, ENTER);
        check("mods: back and forth through the profile keeps them too", s.page == MODS && switches(s) == mine);
        State second = s;
        second.modPage = 1;
        check("mods: a mod without a text gets the plain line", draws(second, "Your own mod from the scripts folder.") && draws(second, "Own mod 1"));
        State e = fresh();
        e.mods.clear(), e.page = MODS;
        check("mods: none found is said, with what to do", draws(e, "No mods were found") && draws(e, "The menu works without them"));
        press(e, DOWN), press(e, SPACE), press(e, RIGHT);
        check("mods: none found: Enter goes on to the settings", press(e, ENTER) == NONE && e.page == SETTINGS);
        check("settings: back from there leads to the list again", press(e, ESC) == NONE && e.page == MODS);
        State c = fresh();
        c.page = MODS;
        float rowY = 0.f;
        run(c);
        for (const auto& t : g_texts)
            if (t.text == c.mods[4].name) rowY = t.y + t.size * 0.73f;
        point(c, 0.5f, rowY, true);
        check("mods: a click on a line switches that mod", rowY > 0.f && c.mods[4].on && modsOn(c) == 1 && c.sel == 4);
    }
    // ---- the tour
    {
        State s = fresh(3, true);  // three mods of the player's own, with a summary each
        s.page = MODS, s.profile = 0, applyProfile(s);
        s.mods[kBuiltin + 1].on = true;  // "Own mod 2"
        const int pages = tourPages(s);
        std::vector<int> order;
        press(s, ENTER);
        check("tour: starts at the first switched-on mod", s.page == TOUR && s.tour == nextTour(s, 0, 1));
        check("tour: the top bar counts its pages", draws(s, "Tour") && draws(s, "1 of " + std::to_string(pages)));
        check("tour: what it does, how it works and where to find it", draws(s, "What it does") && draws(s, "How it works") && draws(s, "Where to find it") && draws(s, "MODS"));
        int guard = 0;
        while (s.page == TOUR && guard++ < 60) {
            order.push_back(s.tour);
            press(s, ENTER);
        }
        bool rising = static_cast<int>(order.size()) == pages;
        for (size_t i = 1; i < order.size(); ++i) rising = rising && order[i] > order[i - 1];
        for (int i : order) rising = rising && s.mods[static_cast<size_t>(i)].on;
        check("tour: one page for every switched-on mod, in the list's order, then the settings", rising && s.page == SETTINGS && pages == modsOn(s) && pages > 8);
        check("tour: a mod of the player's own with a summary is in it", std::find(order.begin(), order.end(), kBuiltin + 1) != order.end());
        press(s, ESC);
        check("settings: back leads to the tour's last page", s.page == TOUR && s.tour == order.back());
        check("tour: a mod without the assistant's steps shows its summary and no steps", draws(s, "A line from this mod's manifest.") && !draws(s, "How it works"));
        press(s, LEFT, 3);
        check("tour: left steps back inside the tour", s.page == TOUR && s.tour == order[order.size() - 4]);
        press(s, DOWN);
        press(s, ENTER);
        check("tour: \"Skip the tour\" skips all of it", s.page == SETTINGS);
        State n = fresh();
        n.page = MODS, n.profile = 3;
        press(n, ENTER);
        check("tour: no mod switched on, no tour", n.page == SETTINGS);
        State o = fresh(2);  // own mods without a summary have nothing to say
        o.page = MODS, o.profile = 3, o.mods[kBuiltin].on = true;
        press(o, ENTER);
        check("tour: a mod with nothing to say about it gets no page", o.page == SETTINGS);
        State g = fresh();
        g.page = TOUR, g.tour = 3;  // a page for a mod that is off cannot be shown
        run(g);
        check("tour: a page that no longer fits leaves for the settings", g.page == SETTINGS);
    }
    // ---- the settings and the summary
    {
        State s = fresh();
        s.page = SETTINGS, s.profile = 2, applyProfile(s);
        check("settings: step 6 of 7, five lines", draws(s, "Step 6 of 7") && draws(s, "Panel colours") && draws(s, "Calm start screen"));
        check("settings: right on the language changes it at once", press(s, RIGHT) == LANG_CHANGED && s.lang == DE);
        s.lang = EN;
        press(s, DOWN);
        press(s, LEFT);
        check("settings: left and right change the focused line", s.look == 0);
        press(s, DOWN);
        press(s, RIGHT, 2);
        press(s, DOWN);
        press(s, RIGHT);
        press(s, DOWN);
        press(s, SPACE);
        check("settings: colours, size and the calm screen", s.theme == 2 && s.style == 1 && s.calm);
        press(s, DOWN, 3);
        check("settings: the focus stops at the last line", s.sel == 4);
        const Action none = press(s, ENTER);
        check("settings: Enter leads to the summary, nothing is saved yet", none == NONE && s.page == SUMMARY && !s.setupDone);
        check("summary: it shows what was chosen", draws(s, "Step 7 of 7") && draws(s, "Depth and role-play") && draws(s, std::to_string(modsOn(s)) + " mods on") &&
                                                     draws(s, "Classic") && draws(s, "High contrast") && draws(s, "Mini bar") && draws(s, "English"));
        bool names = true;
        int listed = 0;
        for (const auto& m : s.mods)
            if (m.on && listed < 8) names = names && draws(s, m.name), ++listed;
        check("summary: the first mods by name, the rest as a number", names && listed == 8 && modsOn(s) > 8 && draws(s, "+ " + std::to_string(modsOn(s) - 8)));
        check("summary: Esc goes back", press(s, ESC) == NONE && s.page == SETTINGS);
        press(s, ENTER);
        const Action save = press(s, ENTER);
        check("summary: Enter saves and leads home", save == SAVE && s.page == HOME && s.setupDone && s.saved && !s.newVersion);
        check("home: after the save Start is the main action and the save is confirmed", draws(s, "Start") && draws(s, "Saved. Start loads") && s.sel == 0);
        s.saved = false, s.saveFailed = true;  // what the runtime sets when a file could not be written
        check("home: a failed save is not called saved", draws(s, "Saving failed") && !draws(s, "Saved. Start loads"));
        State own = fresh();
        own.page = SUMMARY;
        check("summary: without a profile it says so", draws(own, "Your own choice") && draws(own, "0 mods on"));
    }
    // ---- the top bar's languages, the loading page, a canvas without shapes
    {
        State s = fresh();
        s.page = WELCOME;
        Action act = NONE;
        for (float x = 0.70f; x < 0.96f && s.lang == EN; x += 0.004f) act = point(s, x, kTop / 2, true);
        check("top bar: a click on another language's mark changes it, on every page", act == LANG_CHANGED && s.lang != EN && s.page == WELCOME);
        State c = fresh();
        c.page = COVER, c.t = 3.2f;
        run(c);
        bool plain = !g_texts.empty();
        for (const auto& t : g_texts)
            for (char ch : t.text) plain = plain && ch != '%' && !(ch >= '0' && ch <= '9');
        check("loading: no number, no percentage, no promise of time", plain && shows("Loading your game"));
        check("loading: no top bar", !shows("PREVIEW"));
        Canvas bare = kCanvas;
        bare.poly = nullptr;
        bool ok = true;
        for (int page = LANG; page <= COVER; ++page) {
            State p = fresh();
            p.page = page, p.profile = 2, applyProfile(p), p.tour = nextTour(p, 0, 1);
            g_texts.clear();
            frame(bare, p, Input{});
            ok = ok && !g_texts.empty();
        }
        check("a VINCOHook.dll without polygons: every page still draws", ok);
        State b = fresh();
        Canvas pic = kCanvas;
        pic.hasBack = true;
        g_images = 0;
        frame(pic, b, Input{});
        const int home = g_images;
        b.page = MODS, frame(pic, b, Input{});
        const int mods = g_images - home;
        b.page = HOME, b.calm = true, frame(pic, b, Input{});
        check("background picture: on the home page only, and not on the calm screen", home == 1 && mods == 0 && g_images == home);
    }
    // ---- every page in every language: nothing cut, nothing outside the screen
    {
        const fs::path source = argc > 1 ? fs::path(argv[1]) : fs::path();
        static const char* const names[3] = {"English", "German", "Spanish"};
        static const char* const codes[3] = {"en", "de", "es"};
        for (int lang = 0; lang < 3; ++lang) {
            std::map<std::string, std::string> dict;
            size_t loaded = 0;
            if (lang != EN) {
                if (source.empty()) continue;  // without the source folder only English can be drawn
                loaded = vhlang::loadFile((source / "lang" / (std::string(codes[lang]) + ".txt")).string(), dict);
                check((std::string(names[lang]) + ": the lang file is there").c_str(), loaded > 100);
            }
            g_cuts = g_outside = 0, g_firstOutside.clear();
            int pages = 0;
            for (int own : {0, 24}) {
                State s = fresh(own, true);
                s.lang = lang, s.dict = lang == EN ? nullptr : &dict;
                drawEverything(s, pages);
            }
            printf("%s: %d pages drawn, %d texts cut, %d outside the screen%s%s\n", names[lang], pages, g_cuts, g_outside,
                   g_firstOutside.empty() ? "" : ", first: ", g_firstOutside.c_str());
            check((std::string(names[lang]) + ": no text has to be cut to fit").c_str(), g_cuts == 0);
            check((std::string(names[lang]) + ": no text leaves the screen").c_str(), g_outside == 0);
        }
        if (!source.empty()) {
            // the assistant names no mod that is not shipped, and reads the shipped ones as the game's folder has them
            const auto shipped = files::findMods({}, source / "mods-builtin" / "scripts");
            std::string missing;
            for (const auto& m : kModTexts) {
                bool found = false;
                for (const auto& x : shipped) found = found || x.id == m.id;
                if (!found) missing += std::string(" ") + m.id;
            }
            for (const auto& p : kProfiles) {
                std::string ids = p.ids, id;
                for (char ch : ids + " ") {
                    if (ch != ' ') { id += ch; continue; }
                    bool found = id.empty();
                    for (const auto& x : shipped) found = found || x.id == id;
                    if (!found) missing += " " + id;
                    id.clear();
                }
            }
            printf("shipped mods: %zu found%s%s\n", shipped.size(), missing.empty() ? "" : ", named but not shipped:", missing.c_str());
            check("shipped: every mod the assistant names is there", shipped.size() >= 16 && missing.empty());
            bool namesOk = true;
            for (const auto& x : shipped) namesOk = namesOk && !x.name.empty() && x.name != x.id;
            check("shipped: each mod is shown by its manifest's name", namesOk);
        }
    }
    // ---- the files
    {
        std::error_code ec;
        const fs::path dir = fs::temp_directory_path() / ("vinco-launchtest-" + std::to_string(GetCurrentProcessId()));
        fs::remove_all(dir, ec);
        fs::create_directories(dir / "scripts" / "alpha", ec);
        fs::create_directories(dir / "scripts" / "beta", ec);
        fs::create_directories(dir / "scripts" / "no-code", ec);
        // as in the game: the switches among our files, the mods in a folder beside them
        const fs::path ini = dir / "VINCO_Launch.ini", modsFile = dir / "VINCO" / "VINCO_LuaMods.ini", scripts = dir / "scripts";
        fs::create_directories(dir / "VINCO", ec);

        check("launch file: a first write makes the file", files::changeIni(ini, {{"lang", "de"}, {"show", "1"}}) == files::WRITTEN && fs::exists(ini));
        check("launch file: what was written is read", files::readIni(ini) == files::Ini({{"lang", "de"}, {"show", "1"}}));
        writeAll(ini, "# my own note\r\nfuture=7\r\nlang=en\r\n\r\nkeep=1\r\nsharp=1\r\nnot a line\r\n");
        check("launch file: a change sets its keys", files::changeIni(ini, {{"lang", "es"}, {"calm", "1"}}) == files::WRITTEN);
        const std::string after = readAll(ini);
        check("launch file: unknown keys, notes and the order stay",
              after == "# my own note\nfuture=7\nlang=es\n\nkeep=1\nsharp=1\nnot a line\ncalm=1\n");
        const auto stamp = fs::last_write_time(ini, ec);
        Sleep(30);
        check("launch file: nothing to change, nothing written",
              files::changeIni(ini, {{"lang", "es"}, {"calm", "1"}}) == files::UNCHANGED && fs::last_write_time(ini, ec) == stamp && readAll(ini) == after);
        const files::Ini read = files::readIni(ini);
        check("launch file: read back", read.size() == 5 && read.at("future") == "7" && read.at("lang") == "es" && read.at("sharp") == "1");
        check("launch file: a folder that is not there is a failure, not a crash",
              files::changeIni(dir / "missing" / "x.ini", {{"lang", "de"}}) == files::FAILED && files::changeIni(fs::path(), {{"a", "b"}}) == files::FAILED);
        check("launch file: no file reads as nothing", files::readIni(dir / "none.ini").empty());
        {
            const std::string whole = readAll(ini);
            const HANDLE held = CreateFileW(ini.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            const auto got = files::changeIni(ini, {{"lang", "de"}});
            bool known = true, gone = false;
            const bool nothing = files::readIni(ini, &known).empty() && files::readIni(dir / "none.ini", &gone).empty();
            CloseHandle(held);
            check("launch file: held is told apart from not there, so nobody takes its switches for the usual ones", nothing && !known && gone);
            check("launch file: held by another program it is left alone, its other lines are not lost", got == files::FAILED && readAll(ini) == whole);
            check("launch file: and changed as soon as it can be", files::changeIni(ini, {{"lang", "de"}}) == files::WRITTEN && files::readIni(ini).at("keep") == "1");
            files::changeIni(ini, {{"lang", "es"}});
            writeAll(dir / "mark.ini", "\xEF\xBB\xBFlang=es\r\nshow=0\r\n");
            check("launch file: a UTF-8 mark in front does no harm", files::readIni(dir / "mark.ini").count("lang") == 1);
        }

        {  // what the pages about the interface begin with, from a folder with letters no code page has all of
            const fs::path data = dir / L"\u0418\u0433\u0440\u0430 \u4E2D \u00FC", life = data / "scripts";
            fs::create_directories(life / "better-life", ec);
            State s = fresh();
            check("interface: nothing there: a new player", files::beginInterface(s, data, life).empty() && !s.hudNow.there && vhlayout::setOf(s.hud.choice) == vhlayout::STANDARD);
            writeAll(data / "VINCO_Settings.ini", "toggle\tDisplay\tStatus widget\t1\nchoice\tDisplay\tMoney widget\t1\n");
            writeAll(data / "VINCO_Widgets.ini", "[places]\nmoney=0.0500,0.6500\n[known]\ncentred=1\n");
            writeAll(life / "better-life" / "store.json", "{\"on.route-arrows\":true}");
            State mine = fresh();
            check("interface: it is read in a folder with any letters", files::beginInterface(mine, data, life).empty() && mine.hudNow.there && mine.hud.moved[vhlayout::MONEY] && hudAsItIs(mine));
            for (const fs::path& one : {data / "VINCO_Settings.ini", data / "VINCO_Widgets.ini", life / "better-life" / "store.json"}) {
                const HANDLE held = CreateFileW(one.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
                State h = fresh();
                for (auto& m : h.mods) m.on = true;
                const std::string unread = files::beginInterface(h, data, life);
                CloseHandle(held);
                check("interface: a file another program holds is named, and then a proposal is never written over what is there",
                      unread == textcore::utf8Path(one.filename()) && hudToWrite(h, 3).empty());
            }
        }

        writeAll(dir / "scripts" / "alpha" / "main.lua", "-- test\n");
        writeAll(dir / "scripts" / "alpha" / "manifest.ini",
                 "id = alpha\r\nname = Zebra crossing\r\ndefault = off\r\nsummary = Paints the roads. And a second sentence that is not shown.\r\n");
        writeAll(dir / "scripts" / "beta" / "main.lua", "-- test\n");
        writeAll(dir / "scripts" / "no-code" / "manifest.ini", "name = Nothing\n");
        check("mods: no switches' file yet: the manifests decide", [&] {
            const auto m = files::findMods(modsFile, scripts);
            return m.size() == 2 && m[0].id == "alpha" && m[0].name == "Zebra crossing" && !m[0].on && m[1].id == "beta" && m[1].name == "beta" && m[1].on;
        }());
        writeAll(modsFile, "# a note of the player\r\nalpha=on\r\nforeign-mod=on\r\nstrange line\r\n");
        auto mods = files::findMods(modsFile, scripts);
        check("mods: found by their main.lua, named by the manifest, sorted, switched as the file says",
              mods.size() == 2 && mods[0].on && mods[1].on && mods[0].summary == "Paints the roads." && mods[1].summary.empty());
        check("mods: a mod with a summary gets a tour page, one without does not", hasTour(mods[0]) && !hasTour(mods[1]));
        mods[1].on = false;
        check("mods' switches: a change is written", files::writeMods(modsFile, mods) == files::WRITTEN);
        const std::string switched = readAll(modsFile);
        check("mods' switches: foreign lines and notes stay", switched == "# a note of the player\nalpha=on\nforeign-mod=on\nstrange line\nbeta=off\n");
        const auto modsStamp = fs::last_write_time(modsFile, ec);
        Sleep(30);
        check("mods' switches: nothing to change, nothing written",
              files::writeMods(modsFile, mods) == files::UNCHANGED && fs::last_write_time(modsFile, ec) == modsStamp && readAll(modsFile) == switched);
        check("mods' switches: read back as written", [&] {
            const auto m = files::findMods(modsFile, scripts);
            return m.size() == 2 && m[0].on && !m[1].on;
        }());
        check("mods' switches: no mods, no file made", files::writeMods(dir / "other.ini", {}) == files::UNCHANGED && !fs::exists(dir / "other.ini"));
        check("mods' switches: a folder that is not there is a failure", files::writeMods(dir / "missing" / "m.ini", mods) == files::FAILED);
        check("mods: no folder, no mods", files::findMods(modsFile, dir / "missing").empty() && files::findMods(modsFile, {}).empty());
        check("mods: no path for the switches: the manifests decide", [&] {
            const auto m = files::findMods({}, scripts);
            return m.size() == 2 && !m[0].on && m[1].on;
        }());
        check("summary: the first sentence, and a long one is cut between characters",
              files::oneLine("One. Two.") == "One." && files::oneLine(std::string(179, 'a') + "\xC3\xB6" "b").size() == 179 &&
                  files::oneLine(std::string(300, 'a')).size() == 180);
        check("no half-written file is left behind", !fs::exists(dir / "VINCO_Launch.ini.part") && !fs::exists(dir / "VINCO" / "VINCO_LuaMods.ini.part"));
        fs::remove_all(dir, ec);
    }
    interfacePages();
    interfaceThatIsThere();
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
