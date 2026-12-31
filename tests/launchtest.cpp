// Tests the launch screen without the game: the pages (menu/launch_ui.h) are driven by key presses and clicks on a
// canvas that only records what is drawn, and the files (menu/launch_files.h) are run on a folder of its own.
// With the source folder as its argument it also draws every page in German and Spanish from lang/de.txt and
// lang/es.txt (no text may have to be cut to fit) and checks the assistant's mod names against the shipped mods.
// What it cannot see: the game, the real overlay, the hand-over. Those need a start of the game.
#include "../menu/cheats.h"
#include "../menu/launch_files.h"
#include "../menu/lang.h"
#include "support/key_example.h"

#include <cstdio>
#include <fstream>

using namespace vhlaunchui;
namespace files = vhlaunchfiles;
namespace fs = std::filesystem;

static int g_pass = 0, g_fail = 0;
static void check(const char* what, bool ok, const std::string& detail = {}) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok && !detail.empty()) printf("  %s\n", detail.c_str());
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
// The page about the files in each of its states: 0 the question, 1 the bar, 2-14 what came of it.
static State aboutFiles(State s, int kind) {
    namespace fc = vhfilecheck;
    fc::View& v = s.files;
    fc::Result& r = v.result;
    v.asks = true, v.doneAt = s.t;
    if (kind == 0) return s;
    if (kind == 1) return v.phase = fc::View::RUN, v.part = 0.34f, v.at = 812, v.of = 2287, v.file = "VINCO/thumbs/vehicles/a-folder-with-a-long-name/vehicle_812.webp", s;
    v.phase = fc::View::DONE, r.end = fc::WHOLE, r.proof = kind == 3 ? fc::UNSIGNED : fc::SIGNED, r.at = r.of = 2287, r.version = "1.1.0";
    r.hookSum = std::string(64, 'a'), r.menuSum = std::string(64, 'd');
    const auto many = [&](fc::Kind k, const char* path, int n) { for (int i = 0; i < n; ++i) fc::add(r, k, path + std::to_string(i) + ".webp"); };
    if (kind == 4 || kind == 9 || kind == 10) fc::add(r, fc::PROGRAM, "VINCO/VINCO.asi");
    if (kind == 5) fc::add(r, fc::MOD, "scripts/taxi/main.lua");
    if (kind == 6) many(fc::MISSING, "VINCO/thumbs/", 3);
    if (kind == 7) fc::add(r, fc::EXTRA, "VINCO/version.dll");
    if (kind == 8) fc::add(r, fc::UNREAD, "VINCO/lang/de.txt");
    if (kind == 9) r.count[fc::PROGRAM] = 0, r.found.clear(), many(fc::DATA, "VINCO/thumbs/vehicle_", 40);
    if (kind == 10) many(fc::EXTRA, "scripts/taxi/a-long-folder-name/and-one-more-of-them/", 2), many(fc::DATA, "VINCO/thumbs/", 9), many(fc::MOD, "scripts/pet/", 4), many(fc::MISSING, "VINCO/lang/", 2);
    if (kind == 11) r.end = fc::TOO_LONG, r.at = 900;
    if (kind == 12) r.end = fc::FAULT, r.at = 900, r.hookSum.clear(), r.menuSum.clear();
    if (kind == 13) r.end = fc::NOTHING, r.proof = fc::NOT_OURS, r.at = 0;
    if (kind == 14) r.end = fc::NOTHING, r.proof = fc::UNREADABLE, r.at = r.of = 0;
    fc::sort(r);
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
    press(s, ENTER), press(s, DOWN), press(s, ENTER);  // over "How do you want to play?", all of it yourself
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
    check("interface: Enter leads to the designs, still step 3 of 10", s.page == DESIGNS && draws(s, "Step 3 of 10") && draws(s, "How should it look?"));
    press(s, ENTER);
    run(s);
    check("designs: Enter leads to the ground, step 4 of 10", s.page == PLACE && draws(s, "Step 4 of 10") && draws(s, "Where should it be?"));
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
    check("ground: Enter leads to the kind of game, step 5 of 10", s.page == PROFILE && draws(s, "Step 5 of 10"));
    press(s, ESC);
    check("profile: Esc leads back to the ground, with the places as they were", s.page == PLACE && s.hud.moved == placed.moved && hudSpots(s)[MONEY].mid);
    press(s, ESC);
    check("ground: Esc leads back to the designs", s.page == DESIGNS);
    press(s, ESC);
    check("designs: ... and from there to the choice", s.page == SEE);
    press(s, ENTER, 2);
    run(s);
    check("interface: the same choice again keeps your places", s.page == PLACE && s.hud.moved == placed.moved && nothingCovered(s));
    // the choice changed after arranging
    const auto movedOf = [](const vhiface::Interface& i) {
        const On there = widgetsOf(i.choice);
        int n = 0;
        for (size_t k = 0; k < kCount; ++k) n += there[k] && i.moved[k];
        return n;
    };
    press(s, ESC, 2);
    {
        Choice next = s.hud.choice;
        next[static_cast<size_t>(partOf("minimap"))] = true, next[static_cast<size_t>(partOf("weather"))] = true, next[static_cast<size_t>(partOf("weapon"))] = false;
        hudChoose(s, next);
    }
    press(s, ENTER, 2);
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
    press(s, DOWN);
    press(s, ENTER);
    run(s);
    check("mods: the bundle is on and says that it belongs to the interface", s.page == MODS && mod(s, "better-life").on && shows("Belongs to your interface:") && shows("The game's own displays away"));
    mod(s, "better-life").on = false;
    check("mods: switched off it says what the interface then lacks", draws(s, "Off: your interface then lacks"));
    mod(s, "better-life").on = true;
    s.page = SUMMARY;
    check("summary: it names the interface, its displays and the places given by hand", draws(s, "Interface") && draws(s, "Your own choice") && draws(s, "Placed by hand:") && draws(s, "Step 10 of 10"));
    check("summary: Enter saves", press(s, ENTER) == SAVE);
    {
        State t = fresh();
        t.page = SEE, t.sel = 2;
        press(t, SPACE);
        check("interface: \"Only the game's own\" has nothing of ours", setOf(t.hud.choice) == GAME && hudCount(t.hud.choice) == 0);
        press(t, ENTER);
        check("designs: with nothing of ours the page says what it is for", t.page == DESIGNS && draws(t, "You chose no display of ours"));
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
                                    textcore::Lines::of("[places]\nstatus=0.0000,0.5000\nmoney=0.0500,0.4500\ncompass=mid,0.2000\n[known]\ncentred=1\n"), false, "", vhiface::Interface{});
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
    press(s, ENTER, 2);
    run(s);
    check("there: on the ground everything stands where it stood, also two of yours that lie on each other", s.page == PLACE && hudMovedCount(s) == 3 && hudSpots(s)[STATUS].y == 0.5000f && vhiface::samePlace(hudSpots(s)[MONEY], {0.05f, 0.45f}));
    check("there: ... and the page says that they do", draws(s, "Some of your displays lie on each other"));
    {  // at the corner of the game's minimap, which is there: beside it, as in the game, and the place is kept
        State m = have();
        m.hud.spots[STATUS].y = m.hudNow.is.spots[STATUS].y = 0.7600f, m.page = PLACE;
        run(m);
        const Spot at = hudSpots(m)[STATUS];
        const Size& z = m.hudNow.size[STATUS];
        check("there: a display on the game's minimap is shown beside it, and its place is kept", hudAround(m).gameMap && !onGameMap(at.x, at.y, z.w, z.h) && m.hud.moved[STATUS] && hudAsItIs(m));
    }
    check("there: looking at it changes nothing", hudAsItIs(s) && hudToWrite(s, 3).empty());
    const float ow = buttonWidth("Put in order", vhslate::kButton, 0.15f);
    point(s, 0.5f - ow / 2 + 0.02f, kActY + 0.03f, true);
    check("there: \"Put in order\" can be taken back as well", hudMovedCount(s) == 0 && nothingCovered(s) && draws(s, "Put my places back"));
    const vhiface::Ini lines = hudToWrite(s, 3);
    check("there: put in order it is something new to take over", lines.size() > 5 && lines.at("hud_apply") == "4" && lines.at("hud_kept") == "1" && lines.at("hud_places").empty());
    point(s, 0.5f, kActY + 0.03f, true);
    check("there: ... your places are back", hudMovedCount(s) == 3 && hudAsItIs(s));
    // your own choice, then a set by mistake
    press(s, ESC, 2);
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

// "How should it look?": every design is on the page, one press for everything, single things beside it, the way back, what is written.
static void designsPage() {
    using namespace vhdesigns;
    State s = fresh();
    turnTo(s, DESIGNS), run(s);
    bool named = true;
    for (const auto& d : vhwlook::kAll) named = named && shows(d.name);
    for (const auto& k : kKinds) named = named && shows(k.row) && shows(k.choices[static_cast<size_t>(k.from)]);
    check("designs: every design and every single kind is there by its name", named);
    check("designs: the one there is now is marked, and nothing is chosen", shows("as it is now") && shows("As it is now") && allNow(s.designNow) == vhplaces::kStart && designToWrite(s, 0).empty());
    press(s, DOWN, 3), press(s, ENTER);
    check("designs: only looked at, nothing is written", s.page == PLACE && s.design.all < 0 && designToWrite(s, 0).empty());
    turnTo(s, DESIGNS);
    const HudBox pulse = designRow(5);
    point(s, pulse.x + 0.1f, pulse.y + 0.02f, false);
    check("designs: the pointer tells what it is and changes nothing", shows("pink to orange") && designToWrite(s, 0).empty());
    point(s, pulse.x + 0.1f, pulse.y + 0.02f, true);
    check("designs: a click gives everything that design", s.design.all == 5 && designToWrite(s, 2).at("design") == "pulse" && designToWrite(s, 2).at("design_apply") == "3" && draws(s, "Back to how it is now"));
    point(s, 0.5f, kActY + 0.02f, true);
    check("designs: the button leads back to how it is", designToWrite(s, 2).empty() && draws(s, "As it is now"));
    s.sel = 5, press(s, DOWN), press(s, SPACE);
    check("designs: Slate takes the skin of the menu with it", s.design.all == vhwlook::kSlate && valueOf(s.designNow, s.design, SKIN) == 1 && lookOf(s.designNow, s.design, vhlayout::MONEY) == vhwlook::kSlate &&
                                                                 lookOf(s.designNow, s.design, vhlayout::STATUS) == vhplaces::kStart);
    press(s, DOWN, vhwlook::kLooks - vhwlook::kSlate);
    check("designs: down leads to the single ones", s.sel == kOneSel);
    press(s, RIGHT), press(s, SPACE, 2);
    check("designs: Space goes through the looks of the navigation, and the next page has its size",
          s.design.one[NAVI] == 2 && s.hudNow.nav == vhlayout::NAV_CARD && std::fabs(s.hudNow.size[vhlayout::NAV].w - vhlayout::kNavSizes[2].w) < 1e-5f && std::fabs(s.hudNow.size[vhlayout::NAV].h - vhlayout::kNavSizes[2].h) < 1e-5f);
    check("designs: the file names what was chosen", designToWrite(s, 0).at("design") == "slate" && designToWrite(s, 0).at("design_one") == "navigation:2");
    s.page = PLACE, run(s);
    check("designs: with it nothing covers anything on the ground", !hudCovers(s, vhlayout::NAV, hudSpots(s)));
    check("designs: the summary names it", (s.page = SUMMARY, draws(s, "Slate")));
    designWritten(s);
    check("designs: saved, it is how it is now", designToWrite(s, 1).empty() && allNow(s.designNow) == vhwlook::kSlate && s.designNow.one[NAVI] == 2 && s.designNow.one[SKIN] == 1);
    turnTo(s, DESIGNS), s.sel = kOneSel + 1, press(s, SPACE);
    check("designs: a turn leads from the last one to the first", s.design.one[NAVI] == 0 && s.hudNow.nav == 0);
    s.sel = kHudBackSel, press(s, SPACE);
    check("designs: ... the keys can take it back, too", s.design.one[NAVI] < 0 && s.hudNow.nav == 2);
    press(s, ESC);
    check("designs: Esc leads to the choice of the displays", s.page == SEE);
}

// ---- the pages about the keys ----------------------------------------------------------------------------------
static fs::path g_source;  // the project's folder, when it was given
static State withKeys(int layer = vhkeyset::VODKA) {
    static const vhkeyset::Model vodka = vtest::exampleKeys(g_source), larp = vtest::exampleKeys(g_source, vhkeyset::LARP), none = vtest::exampleKeys(g_source, vhkeyset::NO_FILE);
    State s = fresh();
    s.keys.model = layer == vhkeyset::VODKA ? vodka : layer == vhkeyset::LARP ? larp : none;
    return s;
}
static Action pressKey(State& s, int vk) {  // as the runner tells a real key: its number, and what the pages know it as
    Input in;
    in.key = vk;
    in.enter = vk == VK_RETURN, in.esc = vk == VK_ESCAPE, in.space = vk == VK_SPACE;
    in.left = vk == VK_LEFT, in.right = vk == VK_RIGHT, in.up = vk == VK_UP, in.down = vk == VK_DOWN;
    return run(s, in);
}
static Action pressPad(State& s, bool Input::*what) {
    Input in;
    in.pad = true, in.*what = true;
    return run(s, in);
}
static std::vector<vhboard::Cap> bigPicture(const State& s) {
    std::vector<vhboard::Cap> caps = vhboard::capsOf(s.keys.board, s.keys.codes);
    const auto mouse = vhboard::mouseParts();
    caps.insert(caps.end(), mouse.begin(), mouse.end());
    return caps;
}
static bool says(State s, const std::string& part) {  // also when the words stand in several lines
    run(s);
    std::string all;
    for (const auto& t : g_texts) all += t.text + " ";
    return all.find(part) != std::string::npos;
}
static bool clickCap(State& s, int code, bool click = true) {
    for (const auto& cap : bigPicture(s))
        if (cap.code == code) {
            const KeyBox b = boxOf(cap);
            return point(s, b.x + b.w / 2, b.y + b.h / 2, click), true;
        }
    return false;
}
static bool clickText(State& s, const std::string& text) {
    run(s);
    const std::vector<Drawn> now = g_texts;
    for (const auto& t : now)
        if (t.text == text) {
            const float w = textWidth(text.c_str(), t.size);
            return point(s, (t.align == 1 ? t.x : t.align == 2 ? t.x - w / 2 : t.x + w / 2), t.y + t.size * 0.6f, true), true;
        }
    return false;
}
template <class At, class Shot> void keyPages(At&& at, Shot&& shot) {
    for (int sel = 0; sel < 2; ++sel) { State s = at(KEYS_ASK, sel); shot(s); }
    for (int board = 0; board < vhboard::kBoards; ++board) {
        State s = at(KEYS_BOARD, board);
        s.keys.windows = (board + 1) % vhboard::kBoards;
        shot(s);
    }
    for (const int layer : {vhkeyset::VODKA, vhkeyset::LARP, vhkeyset::NO_FILE}) {
        State b = at(KEYS);
        b.keys.model = withKeys(layer).keys.model;
        for (auto& m : b.mods) m.on = true;
        for (auto& [id, parts] : b.keys.model.parts) for (auto& p : parts) p.on = true;
        keysNow(b);
        const auto& all = b.keys.model.all;
        for (const auto& f : all) b.keys.open.insert(keyGroup(f));
        const auto caps = bigPicture(b);
        int rows = 0;
        for (int func = 0; func < static_cast<int>(all.size()); ++func) {  // every function chosen, many of them waiting and asked about
            const vhkeyset::Func& f = all[static_cast<size_t>(func)];
            const bool row = f.from == vhkeyset::ROW;
            if (!f.on || (row && layer != vhkeyset::VODKA)) continue;
            b.keys.tab = keyTab(f), b.keys.func = func, b.keys.head.clear(), b.keys.phase = KeyPage::LOOKING, b.keys.note.clear();
            const auto& lines = keyLines(b);
            for (int l = 0; l < static_cast<int>(lines.size()); ++l) if (lines[static_cast<size_t>(l)].kind == KeyPage::Line::FUNC && lines[static_cast<size_t>(l)].func == func) b.keys.top = std::max(0, l - 6);
            shot(b);
            if (row && rows++ % 40) continue;
            State s = b;
            keyWait(s, func, 0);
            s.keys.numLockOff = true;
            shot(s);
            if (layer != vhkeyset::VODKA || s.keys.phase != KeyPage::WAITING) continue;
            for (const int code : {int{'F'}, VK_F4, VK_NUMPAD9, VK_SPACE}) {
                State t = s;
                keyTake(t, code, caps);
                shot(t);
            }
        }
        b.keys.func = -1, b.keys.top = 0, b.keys.phase = KeyPage::LOOKING, b.keys.note.clear(), b.keys.tab = KeyPage::OF_GAME;
        for (int tab = 0; tab < 3; ++tab)
            for (int how = 0; how < 5; ++how) {  // closed groups, a heading with the focus, only what has a key, a search that finds and one that does not
                State s = b;
                s.keys.tab = tab, s.keys.open.clear(), s.keys.given = how == 2;
                if (how > 2) s.keys.query = how == 3 ? "a" : "there is no such row", s.keys.phase = KeyPage::TYPING;
                run(s);
                shot(s);
                for (int i = 0; how == 1 && i < 45; ++i) press(s, DOWN), shot(s);
            }
        State one = b;
        for (int board = 0; board < vhboard::kBoards; ++board)
            for (const auto& cap : vhboard::capsOf(board)) {  // the pad's cursor on every key: what it is called and who has it
                if (board != vhboard::DE && layer != vhkeyset::NO_FILE) continue;
                State& s = one;
                s.keys.board = board, s.keys.tab = layer == vhkeyset::NO_FILE ? KeyPage::OF_MENU : KeyPage::OF_GAME, s.keys.func = -1, s.keys.phase = KeyPage::LOOKING, s.keys.cap = -1;
                run(s);
                s.keys.phase = KeyPage::WAITING;
                const auto now = bigPicture(s);
                for (int i = 0; i < static_cast<int>(now.size()); ++i) if (now[static_cast<size_t>(i)].place == cap.place) s.keys.cap = i;
                shot(s);
            }
        for (const float wide : {21.f / 9.f, 4.f / 3.f}) {
            State s = b;
            s.wide = wide, shot(s);
            s.keys.phase = KeyPage::SURE, shot(s);
        }
    }
}
static void keysThroughTheSetup() {
    using namespace vhkeyset;
    // the question
    State s = withKeys();
    for (auto& m : s.mods) m.on = m.id == "photo-mode";
    turnTo(s, KEYS_ASK);
    check("keys: the question is step 7 of 10, and No is chosen", s.sel == 0 && draws(s, "Change the keys?") && draws(s, "Step 7 of 10"));
    check("keys: No goes on and changes nothing", press(s, ENTER) == NONE && s.page == SETTINGS && changes(s.keys.model) == 0);
    press(s, ESC);
    check("keys: Esc in the settings leads back to it", s.page == KEYS_ASK);
    press(s, DOWN), press(s, ENTER);
    check("keys: Yes asks for the keyboard", s.page == KEYS_BOARD && draws(s, "Which keyboard do you have?"));
    // the board
    s.keys.windows = s.keys.board = vhboard::DE, turnTo(s, KEYS_BOARD);
    check("keyboard: that of Windows is chosen, and marked", s.sel == vhboard::DE && draws(s, "Set in Windows"));
    press(s, RIGHT), press(s, DOWN);
    check("keyboard: the arrows choose another one", s.sel == 4 && s.keys.board == vhboard::ES);
    press(s, UP), press(s, LEFT);
    check("keyboard: ... and back", s.sel == vhboard::DE);
    press(s, ENTER);
    check("keyboard: Enter leads to the keys", s.page == KEYS && draws(s, "Your keys") && draws(s, "Strg"));
    run(s);  // draws() looks at a copy: the page itself chooses with its first picture, before that nothing is chosen (-1)
    // the game's keys, with the real key
    const int horn = vtest::keyFunc(s.keys.model, GAME, "Horn"), handbrake = vtest::keyFunc(s.keys.model, GAME, "Handbrake");
    check("keys: the first tab is the game's, with the layer's name, and its first function is chosen", s.keys.tab == KeyPage::OF_GAME && s.keys.func >= 0 && s.keys.func == vtest::keyFunc(s.keys.model, GAME, "Forwards, accelerate") && draws(s, "VODKA") && draws(s, "Forwards, accelerate"));
    for (int i = 0; i < 60 && s.keys.func != horn; ++i) press(s, DOWN);
    check("keys: down reaches the horn, and the list goes along", s.keys.func == horn && draws(s, "Horn"));
    const auto keysOf = [&](int f) { return s.keys.model.all[static_cast<size_t>(f)].keys; };
    pressKey(s, VK_RETURN);
    check("keys: Enter waits for the new key", s.keys.phase == KeyPage::WAITING && draws(s, "Now press the new key"));
    pressKey(s, VK_ESCAPE);
    check("keys: Esc stops the waiting, and only that", s.page == KEYS && s.keys.phase == KeyPage::LOOKING && keysOf(horn) == std::vector<int>{'N'});
    pressKey(s, VK_RETURN), pressKey(s, 'Z');
    check("keys: a free key is taken at once", keysOf(horn) == std::vector<int>{'Z'} && s.keys.phase == KeyPage::LOOKING && changes(s.keys.model) == 1);
    check("keys: on a German keyboard it says that Z was not measured", says(s, "has not been measured"));
    pressKey(s, VK_RETURN), pressKey(s, VK_F4);
    check("keys: a refused key is not taken, with the reason", keysOf(horn) == std::vector<int>{'Z'} && s.keys.phase == KeyPage::WAITING && draws(s, "it opens the menu"));
    pressKey(s, VK_ESCAPE);
    // with the pointer; the list goes along until the next one can be seen, too
    press(s, DOWN), press(s, UP);
    check("keys: a click on the function waits for its key", clickText(s, "Handbrake") && s.keys.func == handbrake && s.keys.phase == KeyPage::WAITING);
    check("keys: a click on the picture is the key", clickCap(s, 'P') && keysOf(handbrake) == std::vector<int>{'P'} && s.keys.phase == KeyPage::LOOKING);
    clickCap(s, 'P', false);
    check("keys: over a key it says who has it", shows("Handbrake (Game)"));
    clickCap(s, 'O', false);
    check("keys: ... or that it is free", shows("O: not used"));
    clickCap(s, 'Z');
    check("keys: a click on a key leads to its function", s.keys.func == horn && s.keys.phase == KeyPage::LOOKING);
    // somebody has it already
    const auto asked = [&] { State t = s; keyWait(t, horn, 0), clickCap(t, 'P'); return t; };
    {
        State t = asked();
        const auto of = [&](int f) { return t.keys.model.all[static_cast<size_t>(f)].keys; };
        check("taken: nothing is changed before the answer", t.keys.phase == KeyPage::ASKING && of(horn) == std::vector<int>{'Z'} && of(handbrake) == std::vector<int>{'P'});
        check("taken: it says who has it and offers three ways", draws(t, "This key is taken") && draws(t, "Handbrake (Game)") && draws(t, "Swap the two") && draws(t, "Keep both") && draws(t, "Cancel"));
        State c = t;
        pressKey(c, VK_RETURN);
        check("taken: Enter alone is Cancel", c.keys.phase == KeyPage::LOOKING && c.keys.model.all[static_cast<size_t>(horn)].keys == std::vector<int>{'Z'});
        State x = t;
        pressKey(x, VK_ESCAPE);
        check("taken: Esc is Cancel, too, and stays on the page", x.page == KEYS && x.keys.model.all[static_cast<size_t>(horn)].keys == std::vector<int>{'Z'});
        State w = t;
        check("taken: swapped, each has the other's key", clickText(w, "Swap the two") && w.keys.model.all[static_cast<size_t>(horn)].keys == std::vector<int>{'P'} &&
                                                              w.keys.model.all[static_cast<size_t>(handbrake)].keys == std::vector<int>{'Z'});
        State b = t;
        pressKey(b, VK_LEFT), pressKey(b, VK_RETURN);
        check("taken: both keep it, by the keyboard", b.keys.model.all[static_cast<size_t>(horn)].keys == std::vector<int>{'P'} && b.keys.model.all[static_cast<size_t>(handbrake)].keys == std::vector<int>{'P'});
    }
    // back to the factory, one and all
    s.keys.func = horn, s.keys.zone = 0;
    check("factory: one function", clickText(s, "Factory key") && keysOf(horn) == std::vector<int>{'N'} && keysOf(handbrake) == std::vector<int>{'P'});
    check("factory: no key at all", clickText(s, "No key") && keysOf(horn).empty());
    check("factory: all of them asks first", clickText(s, "All keys to factory") && s.keys.phase == KeyPage::SURE && keysOf(horn).empty());
    pressKey(s, VK_RETURN);
    check("factory: ... and Enter alone does nothing", s.keys.phase == KeyPage::LOOKING && keysOf(horn).empty());
    clickText(s, "All keys to factory"), clickText(s, "Yes, all of them");
    check("factory: all of them", changes(s.keys.model) == 0 && keysOf(horn) == std::vector<int>{'N'});
    // without a mouse: Tab leads to the buttons, and on
    {
        State t = s;
        t.keys.func = horn;
        pressKey(t, VK_TAB);
        check("keyboard only: Tab leads to the function's buttons", t.keys.zone == 1);
        pressKey(t, VK_RIGHT), pressKey(t, VK_RETURN), pressKey(t, VK_F9);
        check("keyboard only: + takes one key more, when the layer knows it", t.keys.model.all[static_cast<size_t>(horn)].keys.size() == 1 && t.keys.phase == KeyPage::WAITING);
        pressKey(t, 'P');
        check("keyboard only: ... a letter it does", t.keys.model.all[static_cast<size_t>(horn)].keys == std::vector<int>({'N', 'P'}));
        pressKey(t, VK_TAB), pressKey(t, VK_TAB), pressKey(t, VK_RETURN);
        check("keyboard only: twice more, and Enter goes on", t.page == SETTINGS && changes(t.keys.model) == 1);
    }
    // with a pad: the cursor walks over the picture
    {
        State t = s;
        t.keys.func = horn;
        pressPad(t, &Input::enter);
        check("pad: A waits, with the cursor on the picture", t.keys.phase == KeyPage::WAITING && t.keys.cap >= 0 && says(t, "Cancel B Set a key A "));
        pressPad(t, &Input::down), pressPad(t, &Input::down), pressPad(t, &Input::right), pressPad(t, &Input::right);
        const auto caps = bigPicture(t);
        const int code = caps[static_cast<size_t>(t.keys.cap)].code;
        std::set<int> reached{0};
        for (bool more = true; more;) {
            more = false;
            for (const int from : std::vector<int>(reached.begin(), reached.end()))
                for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) more = reached.insert(capBeside(caps, from, dx, dy)).second || more;
        }
        check("pad: every key and every part of the mouse can be reached", reached.size() == caps.size());
        t.keys.cap = 0;
        for (int i = 0; i < static_cast<int>(caps.size()); ++i) if (caps[static_cast<size_t>(i)].code == 'P') t.keys.cap = i;
        pressPad(t, &Input::enter);
        check("pad: A takes the key under it", code > 0 && t.keys.model.all[static_cast<size_t>(horn)].keys == std::vector<int>{'P'});
        pressPad(t, &Input::esc);
        check("pad: B leads back", t.page == KEYS_BOARD);
    }
    // the rows of the menu
    {
        State t = s;
        const auto of = [&](int f) { return t.keys.model.all[static_cast<size_t>(f)].keys; };
        const int god = vtest::keyFunc(t.keys.model, ROW, "God mode"), heal = vtest::keyFunc(t.keys.model, ROW, "Heal completely");
        t.keys.phase = KeyPage::LOOKING, t.keys.zone = 0;
        press(t, RIGHT);
        check("rows: right leads to the menu's tab: its own keys, then its pages", t.keys.tab == KeyPage::OF_MENU && draws(t, "Keys of the menu") && draws(t, "Open / close menu"));
        for (int i = 0; i < 80 && t.keys.head != "t:ME / Vitals"; ++i) press(t, DOWN);
        check("rows: a page is a group that is closed at first", t.keys.head == "t:ME / Vitals" && !draws(t, "God mode"));
        press(t, ENTER);
        check("rows: Enter opens it, with its headings", draws(t, "God mode") && draws(t, "Health") && draws(t, "none"));
        press(t, DOWN);
        check("rows: down goes past the heading to its first row", t.keys.func == god);
        pressKey(t, VK_RETURN), pressKey(t, VK_CONTROL);
        check("rows: Ctrl alone is not the key", t.keys.phase == KeyPage::WAITING && of(god).empty());
        Input in;
        in.key = 'K', in.mods = WITH_CTRL;
        run(t, in);
        check("rows: Ctrl and K together are", t.keys.phase == KeyPage::ASKING && draws(t, "This key is taken"));  // the layer has K for the right stick
        clickText(t, "Keep both");
        check("rows: ... and it says so in the list", of(god) == std::vector<int>{'K' | WITH_CTRL} && draws(t, "Ctrl + K") && changes(t.keys.model) == changes(s.keys.model) + 1);
        keyWait(t, heal, 0), clickCap(t, VK_MENU), clickCap(t, 'T');
        check("rows: the same by the pointer: Alt in the picture, then T", of(heal) == std::vector<int>{'T' | WITH_ALT} && t.keys.phase == KeyPage::LOOKING);
        keyWait(t, heal, 0), clickCap(t, 'T');
        check("rows: T alone is another key", of(heal) == std::vector<int>{'T'});
        keyWait(t, god, 0), clickCap(t, 'T');
        check("rows: one key for two rows: swap, but never both", t.keys.phase == KeyPage::ASKING && draws(t, "Swap the two") && !draws(t, "Keep both") && draws(t, "Heal completely (ME / Vitals)"));
        pressKey(t, VK_ESCAPE);
        const auto risky = std::find_if(t.keys.model.all.begin(), t.keys.model.all.end(), [](const Func& f) { return f.tag == ASKS; });
        keyWait(t, static_cast<int>(risky - t.keys.model.all.begin()), 0);
        check("rows: one that asks first takes no key, and says why", t.keys.phase == KeyPage::LOOKING && says(t, "asks first or can change your save"));
        // the filter
        clickText(t, "With a key");
        check("filter: only what has a key", t.keys.given && !t.keys.lines.empty() && std::all_of(t.keys.lines.begin(), t.keys.lines.end(), [&](const KeyPage::Line& l) { return !t.keys.model.all[static_cast<size_t>(l.func)].keys.empty() || l.kind != KeyPage::Line::FUNC; }));
        clickText(t, "With a key");
        // the search
        t.keys.zone = 0;
        const int before = changes(t.keys.model);
        for (const char ch : {'H', 'O', 'R', 'N'}) pressKey(t, ch);
        check("search: a letter begins it, and it goes through all tabs", t.keys.phase == KeyPage::TYPING && t.keys.query == "horn" && t.keys.func >= 0 && draws(t, "Horn"));
        check("search: typing gives no key and changes none", changes(t.keys.model) == before);
        pressKey(t, VK_RETURN);
        check("search: Enter leads to what was found", t.keys.phase == KeyPage::LOOKING && t.keys.func == horn);
        pressKey(t, VK_RETURN), pressKey(t, 'U');
        check("search: what is pressed then is the key, not a letter of the search", of(horn) == std::vector<int>{'U'} && t.keys.query == "horn" && t.keys.phase == KeyPage::LOOKING);
        pressKey(t, VK_ESCAPE);
        check("search: Esc leads out of it, and not out of the page", t.page == KEYS && t.keys.query.empty());
        clickText(t, "Search: just type");
        for (const char ch : {'V', 'I', 'T', 'A', 'L', 'S'}) pressKey(t, ch);
        check("search: a page by its name, from the field", std::any_of(t.keys.lines.begin(), t.keys.lines.end(), [&](const KeyPage::Line& l) { return l.func == god; }));
        for (int i = 0; i < 6; ++i) pressKey(t, VK_BACK);
        check("search: Backspace empties it and takes no key away", t.keys.query.empty() && of(god) == std::vector<int>{'K' | WITH_CTRL});
        // more than one can remember
        State full = s;
        int n = 0;
        for (Func& f : full.keys.model.all) if (f.from == ROW && !f.locked && &f != &full.keys.model.all[static_cast<size_t>(god)] && n < 64) f.keys = {'A' + n % 26 + (n / 26 << 12)}, ++n;
        keyWait(full, god, 0);
        check("rows: the 65th is told before it looks for a key", full.keys.phase == KeyPage::LOOKING && says(full, "64 rows have a key"));
    }
    // the mods that are on, and only those
    if (!g_source.empty()) {
        State t = s;
        t.keys.phase = KeyPage::LOOKING, t.keys.zone = 0;
        check("mods: a click on their tab", clickText(t, "Mods") && t.keys.tab == KeyPage::OF_MODS);
        run(t);
        const auto& lines = t.keys.lines;
        check("mods: a mod that is on has its group, the others do not", lines.size() == 1 && lines[0].id == "m:photo-mode/" && t.keys.head == lines[0].id);
        press(t, ENTER);
        check("mods: Enter opens it: its keys and its other rows by their names", draws(t, "Photo mode on / off") && lines.size() > 10 && std::any_of(lines.begin(), lines.end(), [&](const KeyPage::Line& l) {
            return l.kind == KeyPage::Line::FUNC && t.keys.model.all[static_cast<size_t>(l.func)].from == ROW; }));
        press(t, ENTER);
        check("mods: ... and closes it again", lines.size() == 1);
        State b = withKeys();
        for (auto& m : b.mods) m.on = m.id == "better-life";
        for (auto& [id, parts] : b.keys.model.parts) for (auto& p : parts) p.on = false;
        const auto count = [&] { keysNow(b); int n = 0; for (const auto& f : b.keys.model.all) n += f.mod == "better-life" && !f.part.empty() && f.on; return n; };
        b.hud.choice = vhlayout::choiceOf(vhlayout::GAME);
        const int none = count();
        for (auto& p : b.keys.model.parts["better-life"]) p.on = true;
        check("mods: of the bundle only the parts that are on", none == 0 && count() > 5);
    }
    // back, and out
    keyWait(s, handbrake, 0), pressKey(s, 'P');
    pressKey(s, VK_ESCAPE);
    check("back: Esc leads to the keyboards, and the change stays for now", s.page == KEYS_BOARD && changes(s.keys.model) == 1);
    press(s, ESC);
    check("back: the question then has Yes chosen, and says what No does", s.page == KEYS_ASK && s.sel == 1 && draws(s, "nothing is written"));
    {
        State t = s;
        press(t, ENTER), press(t, ENTER), press(t, ENTER), t.page = SUMMARY;
        check("summary: it says how many keys are changed", draws(t, "Keys changed: 1"));
        check("summary: the save is what writes them", press(t, ENTER) == SAVE);
    }
    press(s, UP), press(s, ENTER);
    check("back: No takes it back", s.page == SETTINGS && changes(s.keys.model) == 0);
    State e = withKeys(NO_FILE);
    e.page = KEYS;
    run(e);
    check("no key file: it begins with the menu's own keys", e.keys.tab == KeyPage::OF_MENU);
    press(e, LEFT);
    check("no key file: the tab of the game says so", e.keys.tab == KeyPage::OF_GAME && draws(e, "No key file of the game's layer was found"));
}

// Every page in the states that matter, drawn once each: counts cut texts and texts outside the screen.
static void drawEverything(State base, int& pages) {
    const auto look = [&](State& s) {
        const int before = g_cuts, page = s.page, sel = s.sel;
        run(s);
        if (g_cuts > before) printf("  cut on page %d, focus %d, screen %.2f to 1\n", page, sel, s.wide);
        ++pages;
    };
    const auto shot = [&](State s) { look(s); };
    const auto at = [&](int page, int sel = 0) {
        State s = base;
        s.page = page, s.sel = sel;
        return s;
    };
    for (int sel = 0; sel < 3; ++sel) shot(at(LANG, sel));
    for (int done = 0; done < 2; ++done)
        for (int note = 0; note < 4; ++note)
            for (int profile = -1; profile < kProfileCount; ++profile) {
                State s = at(HOME, note % 3);
                s.setupDone = done != 0, s.profile = profile, applyProfile(s);
                s.saved = note == 1, s.newVersion = note == 2, s.saveFailed = note == 3, s.modsLate = note == 0 && profile == 0;
                shot(s);
            }
    for (int b = 0; b < 3; ++b)
        for (int sel = 0; sel < 2; ++sel) {
            State s = at(WELCOME, sel);
            s.backup = b, s.backupName = "saves.before-vinco-setup-20261230-073000";
            shot(s);
        }
    for (int sel = 0; sel < 3; ++sel) shot(at(HOW, sel));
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
    for (const int tab : {0, 1})  // "What's new": every row folded out, from wherever the list then stands
        for (int row = -1; row < static_cast<int>(tab ? std::size(kPlans) : std::size(kNews)); ++row) {
            State s = at(HOME);
            s.setupDone = true, openNews(s, false), s.win.tab = tab, s.win.unfolded = row, s.win.sel = std::max(0, row), s.win.top = std::max(0, row);
            shot(s);
        }
    for (const bool done : {false, true}) {
        State s = at(HOME);
        s.setupDone = done, s.locked = true;
        shot(s);
    }
    for (int design = -1; design < vhwlook::kLooks; ++design)  // the designs: each of them for everything, every value of the single ones
        for (int one = 0; one < 4; ++one) {
            State s = at(DESIGNS, design < 0 ? kOneSel + one : one == 3 ? kHudBackSel : design);
            s.design.all = design;
            for (int k = 0; k < vhdesigns::kOnes; ++k) s.design.one[static_cast<size_t>(k)] = one % vhdesigns::kKinds[k].count;
            if (one == 1) s.hud.choice = vhlayout::choiceOf(vhlayout::GAME);
            shot(s);
            s.hud.choice = vhlayout::choiceOf(vhlayout::ALL), s.page = PLACE, shot(s), s.page = SUMMARY, shot(s);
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
    for (int sel = 0; sel < kProfileCount; ++sel) shot(at(PROFILE, sel));
    for (int sel = 0; sel < 4; ++sel)
        for (const int profile : {kRolePlay, kCreators}) {
            State s = at(LIFE, sel);
            s.profile = profile, s.life.start = sel == 1, s.life.own = sel * 9;
            shot(s);
        }
    for (int profile = -1; profile < kProfileCount; ++profile) {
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
    keyPages(at, look);
    for (int sel = 0; sel < 5; ++sel)
        for (int v = 0; v < 3; ++v) {
            State s = at(SETTINGS, sel);
            s.look = v, s.theme = v, s.style = v % 2, s.calm = v == 1;
            shot(s);
        }
    for (int sel = 0; sel < 4; ++sel)
        for (int v = 0; v < 3; ++v) {
            State s = at(SAVES, sel);
            s.start = sel % 3, s.guard = v;
            shot(s);
        }
    for (int profile = -1; profile < kProfileCount; ++profile)
        for (int v = 0; v < 3; ++v) {
            State s = at(SUMMARY);
            s.start = v;
            s.profile = profile, applyProfile(s);
            if (v == 2)
                for (auto& m : s.mods) m.on = true;
            s.look = v, s.theme = v, s.style = v % 2, s.calm = v == 1;
            shot(s);
        }
    shot(at(COVER));
    for (int sel = -1; sel < 5; ++sel) shot(at(REPORTS, sel));  // the question about the test reports, its example and its details
    for (const float wide : {21.f / 9.f, 4.f / 3.f}) {
        State s = at(REPORTS);
        s.wide = wide, shot(s);
    }
    shot(at(REPORT_SAMPLE)), shot(at(REPORT_DETAILS));
    for (const size_t many : {size_t{1}, size_t{2}, size_t{7}, size_t{12}, size_t{13}, std::size(vhcheats::kCheats)})
        for (int sel = -1; sel < 2; ++sel) {
            State s = at(CHEATS, sel);
            for (size_t i = 0; i < many; ++i) s.cheats.push_back(vhcheats::kCheats[i].row);
            shot(s);
        }
    for (int kind = 0; kind < 15; ++kind)  // the files: the question, the bar, every result
        for (int sel = -1; sel < 2; ++sel) shot(aboutFiles(at(FILES, sel), kind));
    for (const int how : {vhlastrun::NOT_REACHED, vhlastrun::CRASHED_EARLY})
        for (int sel = -1; sel < 2; ++sel) {
            State s = at(TROUBLE, sel);
            s.last.how = how, s.last.action = "Built-in > Creator's Choice > Switch on whatever belongs to it, with a name that is far too long for one line of this page and goes on and on until it has to be cut";
            s.last.file = "VINCO\\logs\\VINCO_crash_2026-12-31_14-03-11.log";
            shot(s);
        }
    for (const bool done : {false, true}) {
        State s = at(HOME);
        s.setupDone = done, s.withoutMods = true, shot(s);
        s.withoutMods = false, s.last.how = vhlastrun::CRASHED_LATER, shot(s);
    }
    for (const char* note : {"Thank you. From the next session on a fault is reported to us.", "Your answer about the test reports could not be written. Nothing is sent."})
        for (const bool done : {false, true}) {
            State s = at(HOME);
            s.setupDone = done, s.reportsNote = note, shot(s);
        }
}

// The question about the test reports: an answer only comes from somebody who chose one.
static void reportsQuestion() {
    const auto open = [] {
        State s = fresh();
        s.firstLang = true, s.askReports = true, s.page = LANG;
        press(s, ENTER);
        return s;
    };
    State s = open();
    check("reports: after the language the question comes, with nothing chosen", s.page == REPORTS && s.sel == -1);
    check("reports: Enter and Space alone say nothing", press(s, ENTER, 3) == NONE && press(s, SPACE, 3) == NONE && s.page == REPORTS);
    check("reports: Esc is no answer", press(s, ESC) == NONE && s.page == HOME);
    const auto by = [&open](std::initializer_list<Key> keys) {
        State q = open();
        Action a = NONE;
        for (const Key k : keys) a = press(q, k);
        return a != NONE && q.page != HOME ? NONE : a;
    };
    check("reports: yes", by({LEFT, ENTER}) == REPORTS_YES);
    check("reports: no", by({RIGHT, ENTER}) == REPORTS_NO && by({LEFT, RIGHT, ENTER}) == REPORTS_NO);
    check("reports: don't ask again", by({LEFT, DOWN, ENTER}) == REPORTS_NEVER && by({LEFT, DOWN, RIGHT, LEFT, ENTER}) == REPORTS_NEVER);
    for (const int page : {REPORT_SAMPLE, REPORT_DETAILS}) {
        State q = open();
        press(q, RIGHT), press(q, DOWN);
        if (page == REPORT_DETAILS) press(q, RIGHT);
        press(q, ENTER);
        const bool there = q.page == page;
        check("reports: the example and the details open, and lead back to the question with nothing chosen", there && press(q, ESC) == NONE && q.page == REPORTS && q.sel == -1);
    }
    check("reports: the contact stands in the details", [&] { State q = open(); q.page = REPORT_DETAILS; return draws(q, kContact); }());
    State without = fresh();
    without.firstLang = true, without.page = LANG;
    press(without, ENTER);
    check("reports: no question when there is nothing to ask", without.page == HOME);
    State quick = open();
    quick.motion = true, quick.shown = LANG, quick.t = 5.f;
    run(quick);
    quick.t = 5.3f, press(quick, LEFT);
    check("reports: a key that came with the page answers nothing", press(quick, ENTER) == NONE && quick.page == REPORTS);
    quick.t = 5.7f;
    check("... a moment later it does", press(quick, ENTER) == REPORTS_YES);
    // both answers are of one size, the third is smaller
    State seen = open();
    run(seen);
    float yes = 0, no = 0, never = 0;
    for (const auto& t : g_texts) (t.text == "Yes, send reports" ? yes : t.text == "No" ? no : t.text == "Don't ask again" ? never : no) = t.text == "Yes, send reports" || t.text == "No" || t.text == "Don't ask again" ? t.size : no;
    check("reports: yes and no are written alike, don't ask again smaller", yes > 0 && yes == no && never > 0.015f && never < yes);
}

static std::string readAll(const fs::path& p);
static void cheatsQuestion(const fs::path& source) {
    using vhcheats::on;
    const std::string file = "# VINCO saved settings\r\ntoggle\tPlayer & Vitals\tGod mode\t0\r\ntoggle\tWanted & Police\tNever wanted\t1\r\nchoice\tDriving\tTop speed  [Lab]\t3\r\n"
                             "toggle\tDisplay\tSpeedometer\t1\r\ntoggle\tPlayer & Vitals\tNever wanted\t1\r\nchoice\tTime\tGame speed\tx\r\ntoggle\tPlayer & Vitals\r\n\r\ntoggle\tPlayer & Vitals\tFast run\t1";
    check("cheats: what is on in the settings, by page and name, also a row of the Labs and a last line without an end",
          on(file) == std::vector<std::string>{"Never wanted", "Fast run", "Top speed"});
    check("cheats: none in an empty file and in rubbish", on("").empty() && on("\t\t\t\n\n1").empty());
    check("cheats: a later line of the same row counts", on("toggle\tTime\tStop the clock\t1\ntoggle\tTime\tStop the clock\t0\n").empty());
    check("cheats: the key of the menu", vhcheats::isCheatKey("Driving\x1fTop speed  [Lab]") && !vhcheats::isCheatKey("Display\x1fSpeedometer") && !vhcheats::isCheatKey("God mode"));
    // every name of the list is a row of the menu: a renamed row would be forgotten here without a word
    if (!source.empty()) {
    const std::string rows = readAll(source / "menu" / "menu.cpp") + readAll(source / "menu" / "kept_switches.inc");
    std::string missing;
    for (const auto& c : vhcheats::kCheats) {
        if (rows.find("onOff(\"" + std::string(c.row) + "\"") == std::string::npos && rows.find("oneOf(\"" + std::string(c.row) + "\"") == std::string::npos &&
            rows.find("keptRow(\"" + std::string(c.row) + "\"") == std::string::npos) missing += std::string(c.row) + "; ";
        if (rows.find("= {\"" + std::string(c.page) + "\"") == std::string::npos) missing += "page " + std::string(c.page) + "; ";
    }
    check("cheats: every one is a row of the menu", missing.empty(), missing);
    }

    const auto open = [] { State s = fresh(); s.setupDone = true, turnTo(s, CHEATS), s.cheats = {"Never wanted", "God mode"}; return s; };
    State s = open();
    check("cheats: nothing is chosen, and Enter and Space alone say nothing", s.sel == -1 && press(s, ENTER, 3) == NONE && press(s, SPACE, 3) == NONE && s.page == CHEATS);
    check("cheats: Esc leads back to the first page", press(s, ESC) == NONE && s.page == HOME);
    s = open(), press(s, LEFT);
    check("cheats: yes keeps them", press(s, ENTER) == CHEATS_KEEP);
    s = open(), press(s, RIGHT);
    check("cheats: no takes them all off", press(s, ENTER) == CHEATS_OFF);
    s = open(), run(s);
    int names = 0;
    for (const auto& t : g_texts) names += t.text.find("Never wanted") != std::string::npos || t.text.find("God mode") != std::string::npos;
    check("cheats: they are named", names >= 2);
}

// "The last start did not end well": when it comes, what it says, and that nobody answers it by accident.
static void lastStart() {
    using namespace vhlastrun;
    check("last start: seconds between two times, over a day, a month and a leap year",
          secondsOf("2026-12-31 14:03:11") - secondsOf("2026-12-31 14:01:11") == 120 && secondsOf("2027-01-01 00:00:05") - secondsOf("2026-12-31 23:59:55") == 10 &&
              secondsOf("2028-03-01 00:00:00") - secondsOf("2028-02-28 00:00:00") == 2 * 86400 && secondsOf("2027-03-01 00:00:00") - secondsOf("2027-02-28 00:00:00") == 86400);
    check("last start: what is no time", secondsOf("") < 0 && secondsOf("2026-13-01 00:00:00") < 0 && secondsOf("2026-12-31T14:03:11") < 0 && secondsOf("yesterday, at noon..") < 0);
    const std::string from = "2026-12-31 14:00:00";
    check("last start: a good one, and one from before this version", judge(false, from, "") == FINE && judge(false, "", "2026-12-31 14:01:00") == FINE && judge(false, "", "") == FINE);
    check("last start: handed over and never there", judge(true, from, "") == NOT_REACHED && judge(true, from, "2026-12-30 09:00:00") == NOT_REACHED && judge(true, "", "") == NOT_REACHED);
    check("last start: a crash soon after it, and one much later", judge(false, from, "2026-12-31 14:04:59") == CRASHED_EARLY && judge(false, from, "2026-12-31 16:30:00") == CRASHED_LATER);
    check("last start: a report from before it is an old story", judge(false, from, "2026-12-31 13:59:59") == FINE);
    check("last start: a crash while the game still loads counts as soon, however long that took", judge(true, from, "2026-12-31 14:20:00") == CRASHED_EARLY);
    const std::string report = "File: VINCO\\logs\\VINCO_crash_x.log\nVINCO crash report\r\nTime: 2026-12-31 14:01:00\r\nLast action: Built-in > Taxi\r\nDetours: -\r\n";
    check("last start: lines out of the crash report", lineOf(report, "File: ") == "VINCO\\logs\\VINCO_crash_x.log" && lineOf(report, "Last action: ") == "Built-in > Taxi" && lineOf(report, "Detours: ").empty() && lineOf(report, "Nothing: ").empty() && lineOf("", "File: ").empty());

    const auto open = [](int how) { State s = fresh(); s.setupDone = true, s.last = {how, true, "Built-in > Taxi", "VINCO\\logs\\VINCO_crash_x.log"}, turnTo(s, nextQuestion(s)); return s; };
    State s = open(CRASHED_EARLY);
    check("last start: it comes first, with nothing chosen, and Enter and Space alone say nothing", s.page == TROUBLE && s.sel == -1 && press(s, ENTER, 3) == NONE && press(s, SPACE, 3) == NONE && s.page == TROUBLE);
    check("last start: a crash names what was chosen last and where the report is", draws(s, "Built-in > Taxi") && draws(s, "VINCO_crash_x.log") && draws(s, "crashed"));
    check("last start: one that only never arrived speaks of no crash", !draws(open(NOT_REACHED), "crashed") && !draws(open(NOT_REACHED), "Crash report"));
    check("last start: Esc is as usual", press(s, ESC) == NONE && s.page == HOME && !s.withoutMods && !s.last.asks);
    s = open(NOT_REACHED), press(s, LEFT);
    check("last start: as usual leads on, the game does not start by itself", press(s, ENTER) == NONE && s.page == HOME && !s.withoutMods);
    s = open(CRASHED_EARLY);
    const auto before = switches(s);
    press(s, RIGHT);
    check("last start: without mods is one answer, no switch is changed by it, and the first page says so",
          press(s, ENTER) == WITHOUT_MODS && s.page == HOME && s.withoutMods && switches(s) == before && draws(s, "without mods"));
    s = open(CRASHED_EARLY), s.askReports = true, press(s, RIGHT), press(s, ENTER);
    check("last start: the question about the reports comes behind it", s.page == REPORTS);
    s = open(CRASHED_EARLY), s.page = LANG, s.firstLang = true, press(s, ENTER);
    check("last start: the language comes before it", s.page == TROUBLE);
    s = open(CRASHED_EARLY), s.motion = true, s.shown = LANG, s.t = 5.f, run(s), s.t = 5.3f, press(s, RIGHT);
    check("last start: a key that came with the page answers nothing", press(s, ENTER) == NONE && press(s, ESC) == NONE && s.page == TROUBLE);
    s = fresh(), s.setupDone = true, s.last.how = CRASHED_LATER;
    check("last start: a crash later on is one line on the first page, no page", nextQuestion(s) == HOME && draws(s, "The game crashed last time"));
}

// The files of the release: asked once, before the news. What came of it leads on, and no key falls through to the page behind.
static void theFiles() {
    namespace fc = vhfilecheck;
    using fc::View;
    const auto open = [](int kind) { State s = fresh(); s.setupDone = true, turnTo(s, FILES); return aboutFiles(s, kind); };
    State s = fresh();
    s.setupDone = true, s.last.asks = true, s.files.asks = true, s.news = true, s.askReports = true;
    check("files: behind the last start, before the news and the reports", nextQuestion(s) == TROUBLE && (s.last.asks = false, nextQuestion(s)) == FILES && (s.files.asks = false, nextQuestion(s)) == REPORTS);
    s = fresh(), s.setupDone = true, s.files.asks = true, s.news = true, s.seen = "1.0.0", turnTo(s, nextQuestion(s)), run(s), run(s);
    const bool waited = s.page == FILES && !s.win.open;
    press(s, ESC), run(s);
    check("files: the window of what is new waits until this page is through", waited && s.page == HOME && s.win.open && s.news);
    s = open(0);
    check("files: nothing is chosen beforehand, and Enter alone says nothing", s.sel == -1 && press(s, ENTER) == NONE && press(s, SPACE) == NONE && s.page == FILES && s.files.phase == View::ASK);
    check("files: it says what it cannot find, that nothing is sent, and where to download", draws(s, "cannot find a menu") && draws(s, "Nothing is sent") && draws(s, "GitHub"));
    press(s, LEFT);
    check("files: Yes begins, and the page stays with the bar", press(s, ENTER) == FILES_YES && s.page == FILES && s.files.phase == View::RUN && draws(s, "Skip (Esc)"));
    s = open(0), press(s, RIGHT);
    check("files: No leads to the first page", press(s, ENTER) == FILES_NO && s.page == HOME && !s.files.asks);
    s = open(0);
    check("files: Esc is No", press(s, ESC) == FILES_NO && s.page == HOME && !s.files.asks);
    s = open(1);
    check("files: running, it names the file and how many of how many", draws(s, "812 of 2287") && draws(s, "vehicle_812.webp") && press(s, ENTER) == NONE && s.page == FILES);
    check("files: running, Esc is Skip", press(s, ESC) == FILES_SKIP && s.page == HOME && !s.files.asks);
    s = open(1);
    run(s);
    float sx = 0, sy = 0;
    for (const Drawn& d : g_texts) if (d.text == "Skip (Esc)") sx = d.x, sy = d.y;
    check("files: running, a click on Skip", sy > 0.5f && point(s, sx, sy + 0.01f, true) == FILES_SKIP && s.page == HOME);
    s = open(1), s.motion = true, s.shown = FILES, s.turnedAt = 0.f, s.t = 5.f;
    const bool atOnce = press(s, ESC) == FILES_SKIP && s.page == HOME;
    bool quiet = true;
    for (int i = 0; i < 40; ++i) {  // Esc stays down, and Windows repeats it
        Input held;
        held.busy = true, held.esc = i % 2 == 0, s.t += 0.03f;
        quiet = quiet && run(s, held) == NONE && s.page == HOME;
    }
    check("files: Skip counts at once, and its Esc, held down, does not reach the page behind", atOnce && quiet && s.win.waits);
    run(s);
    check("files: let go, the page behind has its keys again", !s.win.waits && press(s, ESC) == CLOSE);
    s = open(2);
    check("files: all well and signed, one line, the two sums, and any key leads on", draws(s, "The list is signed by us") && draws(s, "VINCO.asi  ") && press(s, ENTER) == FILES_ON && s.page == HOME);
    s = open(2), s.t = 10.f, s.files.doneAt = 10.f;
    const bool stays = run(s) == NONE && (s.t = 11.5f, run(s)) == NONE && s.page == FILES;
    check("files: all well, it goes on by itself after two seconds", stays && (s.t = 12.5f, run(s)) == FILES_ON && s.page == HOME);
    s = open(3), s.files.doneAt = 0.f, s.t = 60.f;
    check("files: without a signature it does not say that the list is ours, and it waits to be read", !draws(s, "signed by us") && draws(s, "is not signed") && run(s) == NONE && s.page == FILES);
    s = open(4), s.files.doneAt = 0.f, s.t = 60.f;
    check("files: a program file that is not ours: said first, with the advice, and it does not go by itself", draws(s, "A program file is not the one we made") && draws(s, "download") && run(s) == NONE && s.page == FILES && press(s, ENTER) == NONE);
    press(s, RIGHT);
    check("files: the folder is shown, and the page stays", press(s, ENTER) == FILES_FOLDER && s.page == FILES);
    press(s, LEFT);
    check("files: Go on leads to the first page", press(s, ENTER) == FILES_ON && s.page == HOME);
    s = open(5);
    check("files: a changed mod is no alarm", draws(s, "Did you change the mods yourself?") && !draws(s, "A program file is not"));
    s = open(9), run(s);
    int rows = 0;
    for (const Drawn& d : g_texts) rows += d.text.find("vehicle_") != std::string::npos;
    check("files: eight files are named, the others counted", rows == kFilesShown && shows("and more: 32"));
    s = open(11);
    check("files: too long is no sign of a manipulated version", draws(s, "This takes too long here") && draws(s, "no sign of a manipulated version"));
    s = open(4), s.files.result.end = vhfilecheck::TOO_LONG;
    check("files: a changed program file is said first, also when the time was over", draws(s, "A program file is not the one we made"));
    s = open(13);
    check("files: a signature that is not ours is serious", draws(s, "The list of the files is not the one we made") && draws(s, "download"));
}

// The window "What's new" over the home page: when it comes, what it does, and above all that nothing pressed for it reaches the page behind it.
static State homeOf(const std::string& seen, bool news, bool through) {  // somebody who has a setup
    State s = fresh();
    s.version = "1.1.0", s.setupDone = true, s.seen = seen, s.news = news, s.newVersion = !through, s.profile = 0;
    turnTo(s, nextQuestion(s));
    return s;
}
static State newsOpen() {  // opened with the button, everything let go
    State s = homeOf("99.0", false, true);
    openNews(s, false), run(s);
    return s;
}
static void whatIsNew() {
    check("news: versions are compared by their numbers", newerThan("1.1.0", "1.0.0") && newerThan("1.1.0", "1.0.0.1205") && newerThan("1.10.0", "1.9.9") && newerThan("1.1.0", "") && !newerThan("1.1.0", "1.1.0") &&
                                                              !newerThan("1.1.0", "1.1.0.7") && !newerThan("1.1.0", "2") && !newerThan("", ""));
    check("news: there are some for an older version and none for a later one", newsSince("1.0.0") && newsSince("") && !newsSince("99.0"));
    // ---- it comes by itself, once
    {
        State s = homeOf("1.0.0", true, false);
        run(s);
        check("news: after an update it comes by itself over the home page, the designs first", s.page == HOME && s.win.open && shows("There are several designs") && shows("Roadmap"));
        run(s);
        check("news: Esc closes it, and it is told that it was read", press(s, ESC) == NEWS_READ && !s.win.open && !s.news && s.page == HOME);
        run(s), run(s);
        check("news: it does not come again", !s.win.open && homeOf("1.1.0.12", true, false).page == HOME);
        State t = homeOf("1.1.0.12", true, false);
        run(t);
        check("news: whoever has seen this version does not get it by itself", !t.win.open && !t.news);
        State first = fresh();
        run(first);
        check("news: a first start is not met with it, but has the button", !first.win.open && shows("What's new"));
        State q = homeOf("1.0.0", true, false);
        q.last.asks = true, q.askReports = true;
        check("news: the questions come before it", nextQuestion(q) == TROUBLE && (q.last.asks = false, nextQuestion(q)) == REPORTS && (q.askReports = false, nextQuestion(q)) == HOME);
        State m = homeOf("1.0.0", true, false);
        m.motion = true, m.shown = REPORTS, m.t = 5.f, run(m), m.t = 5.1f, run(m), m.t = 5.3f;
        check("news: a key meant for the page before does not close it", press(m, ESC) == NONE && m.win.open);
        m.t = 5.8f, run(m);
        check("news: a moment later it does", press(m, ESC) == NEWS_READ && !m.win.open);
    }
    // ---- the button, the rows, the tabs
    {
        State s = homeOf("99.0", false, true);
        press(s, DOWN, 2);
        check("news: the button is reached with the arrows", press(s, ENTER) == NONE && s.win.open && s.page == HOME);
        run(s);
        check("news: every row begins folded", s.win.unfolded < 0 && !shows("SETTINGS > Designs"));
        press(s, ENTER), run(s);
        check("news: Enter folds a row out", s.win.unfolded == 0 && shows("SETTINGS > Designs"));
        press(s, DOWN), press(s, ENTER), run(s);
        check("news: one at a time", s.win.unfolded == 1 && !shows("SETTINGS > Designs") && shows("Phone size"));
        press(s, ENTER);
        check("news: and in again", s.win.unfolded < 0);
        press(s, DOWN, 40), run(s);
        const int last = static_cast<int>(std::size(kNews)) - 1;
        check("news: the arrows go down to the last row, and it is on the screen", s.win.sel == last && shows(kNews[last].title));
        press(s, ENTER), run(s);
        check("news: folded out at the end, all of it is on the screen", shows(kNews[last].title) && shows(std::string(kNews[last].more[0]).substr(0, 20)));
        Input wheel;
        wheel.wheel = 1.f;
        for (int i = 0; i < 20; ++i) run(s, wheel);
        check("news: the wheel goes back to the first row and leaves the choice alone", s.win.top == 0 && s.win.sel == last && shows(kNews[0].title));
        press(s, RIGHT), run(s);
        check("news: right is the roadmap, with its word on dates", s.win.tab == 1 && s.win.sel == 0 && shows("Planned, not promised") && shows(kPlans[0].title));
        Input shoulder;
        shoulder.next = shoulder.pad = true;
        run(s, shoulder);
        check("news: a shoulder of the pad changes the tab as well", s.win.tab == 0);
        const float rowY = newswin::kListY + newswin::kRow / 2;
        run(s), point(s, 0.5f, rowY, true);
        check("news: a click folds a row out", s.win.unfolded == 0);
        run(s);
        check("news: a click on the x closes it", point(s, newswin::kX0 + newswin::kXw / 2, newswin::kX1 + newswin::kXh / 2, true) == NONE && !s.win.open);
    }
    // ---- nothing reaches the page behind it
    {
        const auto held = [](Key k, bool again) {  // the key is down; AGAIN: Windows repeats it, or a pad reports it once more
            Input in;
            in.busy = true;
            if (again) (k == ENTER ? in.enter : in.esc) = true;
            return in;
        };
        State s = newsOpen();
        Action act = run(s, held(ESC, true));
        bool quiet = act == NONE && !s.win.open;
        for (int i = 0; i < 200; ++i) s.t += 0.03f, quiet = quiet && run(s, held(ESC, i % 2 == 0)) == NONE && s.page == HOME;
        check("news: Esc held down after closing it, repeated for six seconds: the start screen stays", quiet && s.win.waits);
        quiet = run(s) == NONE && !s.win.waits;
        check("news: letting go of Esc does nothing either", quiet && s.page == HOME);
        check("news: only a new Esc closes the start screen", press(s, ESC) == CLOSE);

        s = newsOpen(), press(s, ESC);
        check("news: a second Esc in the very next picture is not taken for a new one", press(s, ESC) == NONE);

        s = homeOf("99.0", false, true), press(s, DOWN, 2);
        run(s, held(ENTER, true));
        quiet = s.win.open;
        for (int i = 0; i < 60; ++i) quiet = quiet && run(s, held(ENTER, true)) == NONE && s.win.open && s.win.unfolded < 0;
        check("news: the Enter that opens it, held and repeated, folds nothing out", quiet);
        run(s), run(s, held(ENTER, true));
        check("news: the next Enter does", s.win.unfolded == 0);

        s = homeOf("99.0", false, true);
        Input both;  // the click that opens it, with Esc in the same picture
        both.mouse = both.click = both.held = both.busy = both.esc = true, both.mx = 0.5f, both.my = 0.855f;
        check("news: Esc in the picture that opens it neither closes it nor the start screen", run(s, both) == NONE && s.win.open);
        both.click = both.esc = false, both.my = newswin::kListY + newswin::kRow / 2;
        run(s, both), run(s, both);
        check("news: the click that opened it chooses nothing under it", s.win.open && s.win.unfolded < 0);

        s = newsOpen();
        const bool show = s.show;
        const int lang = s.lang;
        bool still = true;
        for (float y = 0.02f; y < 1.f; y += 0.02f)
            for (float x = 0.01f; x < 1.f; x += 0.02f) {
                if (x > newswin::kX - 0.01f && x < newswin::kX + newswin::kW + 0.01f && y > newswin::kY - 0.01f && y < newswin::kY + newswin::kH + 0.01f) continue;
                still = still && point(s, x, y, true) == NONE && s.win.open && s.page == HOME && s.show == show && s.lang == lang && s.win.unfolded < 0, run(s);
            }
        check("news: clicks all around the window change nothing, and it stays open", still);
        const int sel = s.sel;
        for (const Key k : {UP, DOWN, LEFT, RIGHT, ENTER, SPACE}) still = still && press(s, k) == NONE, run(s);
        check("news: no key moves anything on the page behind it", still && s.sel == sel && s.page == HOME && s.show == show);

        s = newsOpen();
        Input padB;
        padB.esc = padB.pad = padB.busy = true;
        check("news: B on the pad closes only the window", run(s, padB) == NONE && !s.win.open && (padB.esc = false, run(s, padB)) == NONE && s.page == HOME);

        s = newsOpen(), press(s, ESC);
        Input hangs;
        hangs.busy = true;
        s.t += 1.f, run(s, hangs);
        const bool waits = s.win.waits;
        s.t += 1.5f, run(s, hangs);
        check("news: a button that hangs does not lose the page: after two seconds it answers again", waits && !s.win.waits && press(s, ENTER) == START);
    }
    // ---- the hint on the home page
    {
        State s = homeOf("99.0", false, false);
        check("hint: whoever has not gone through the setup in this version is asked to", draws(s, "go through the setup once"));
        State t = s;
        press(t, DOWN, 2);
        check("hint: Enter on it starts the setup", press(t, ENTER) == NONE && t.page == WELCOME);
        t = s;
        check("hint: a click on it does the same", point(t, 0.5f, 0.779f, true) == NONE && t.page == WELCOME);
        check("hint: gone through, it is gone", !draws(homeOf("99.0", false, true), "go through the setup once"));
        check("hint: a first start has the setup itself", !draws(fresh(), "go through the setup once"));
    }
    State s = fresh();
    s.locked = true;
    check("home: a folder that cannot be written is said, first and later", draws(s, "cannot write into its folder") && (s.setupDone = true, draws(s, "cannot write into its folder")));
}

static std::string readAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
static void writeAll(const fs::path& p, const std::string& text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}

// tests/wholetest.cpp reads these numbers in the log. The page about the test reports comes only once the built-in release time has passed:
// a wrong number there stays unseen until then (2026-12-31).
static_assert(HOME == 1 && REPORTS == 17 && TROUBLE == 21, "change the page numbers in tests/wholetest.cpp as well");
static void mods_of_others() {  // 2026-12-31: a kind of game chosen anew had switched the recorder off, which is a download of its own
    State s;
    for (const auto& [id, was] : {std::pair{"taxi", false}, {"chaos", true}, {"recorder", true}, {"someones-mod", false}}) {
        ModInfo m;
        m.id = m.name = id, m.on = m.was = was;
        s.mods.push_back(m);
    }
    const auto now = [&](int profile) { std::string t; s.profile = profile, applyProfile(s); for (const auto& m : s.mods) t += m.on ? '1' : '0'; return t; };
    check("kind of game: a mod that is not ours stays as the player had it", now(kCreators) == "1010" && now(1) == "0110", now(kCreators));
    check("just the menu: no mod at all, and going back brings the player's own back", now(kJustTheMenu) == "0000" && now(kCreators) == "1010");
    for (const char* const ours : {"better-life", "film", "photo-mode", "speed-records", "outbreak"}) check("kind of game: this one is ours", modText(ours) != nullptr, ours);
}
int main(int argc, char** argv) {
    wrapping();
    reportsQuestion();
    mods_of_others();
    lastStart();
    theFiles();
    whatIsNew();
    cheatsQuestion(argc > 1 ? fs::path(argv[1]) : fs::path());
    if (argc > 1) libraryTexts(argv[1]), g_source = argv[1];
    keysThroughTheSetup();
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
        {
            State b = fresh();
            b.page = WELCOME;
            check("welcome: the story first, and the button for the backup", draws(b, "STORY FIRST") && draws(b, "Back up now"));
            check("welcome: one key down, and Enter makes the backup and stays here", press(b, DOWN) == NONE && press(b, ENTER) == BACKUP && b.page == WELCOME);
            b.backup = 1, b.backupName = "saves.before-vinco-setup-x";
            check("welcome: a backup that is made is named, and Enter goes on", draws(b, "saves.before-vinco-setup-x") && press(b, ENTER) == NONE && b.page == HOW);
            b.page = WELCOME, b.backup = 2;
            check("welcome: one that failed says so", draws(b, "The backup did not work"));
        }
        check("welcome: Esc goes back to home", press(s, ESC) == NONE && s.page == HOME);
        s.mods[2].on = true;
        press(s, DOWN);
        const Action act = press(s, ENTER);
        check("home: skip takes \"Just the menu\", switches every mod off and asks for the save and the hand-over",
              act == SKIP && s.profile == 3 && modsOn(s) == 0 && s.setupDone);
        State t = fresh();
        press(t, DOWN, 3);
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
        check("home: a failed save is said, before anything else", draws(n, "Saving failed") && !draws(n, "Saved."));
        n.saveFailed = false;
        check("home: \"saved\" is said", draws(n, "Saved. Start loads"));
        n.backup = 2;
        check("home: a backup that failed at the end of the setup is said", draws(n, "The backup did not work") && !draws(n, "Saved. Start loads"));
        n.backup = 0, n.modsLate = true;
        check("home: mods that could not be switched any more are said", draws(n, "already running"));
    }
    // ---- the profile
    {
        State s = fresh();
        s.page = WELCOME;
        press(s, ENTER);
        check("welcome: Enter leads to the first question, step 2 of 10", s.page == HOW && s.sel == 1 && draws(s, "Step 2 of 10") && draws(s, "How do you want to play?"));
        check("how: Esc goes back", press(s, ESC) == NONE && s.page == WELCOME);
        {
            State q = fresh();
            q.page = HOW, turnTo(q, HOW), press(q, UP);
            check("how: like the game, straight to the last page", press(q, ENTER) == NONE && q.page == SUMMARY && q.profile == 3 && modsOn(q) == 0 && hudCount(q.hud.choice) == hudCount(vhlayout::choiceOf(vhlayout::GAME)));
            check("how: nothing is saved yet, and Esc leads back to the choice", !q.setupDone && press(q, ESC) == NONE && q.page == HOW && q.sel == 0);
            check("how: like the game hands Better Life nothing", lifeToWrite(q, 0).empty());
            press(q, DOWN), press(q, ENTER);
            check("how: a life in the city asks how it begins", q.page == LIFE && q.sel == 0 && !q.life.start && draws(q, "Start from the beginning") && draws(q, "Step 5 of 10"));
            press(q, DOWN), press(q, ENTER);
            check("life: Esc on the last page leads back to it, with the choice as it was", q.page == SUMMARY && press(q, ESC) == NONE && q.page == LIFE && q.sel == 1 && q.life.start);
            press(q, ENTER);
            bool right = true;
            for (const auto& m : q.mods) right = right && m.on == (inProfile(kCreators, m.id) || hudNeeds(q, m.id));
            check("how: a life in the city takes Creator's Choice and every display", right && q.page == SUMMARY && q.profile == kCreators && vhlayout::setOf(q.hud.choice) == vhlayout::ALL);
            const auto told = lifeToWrite(q, 6);
            check("life: what Better Life is told", told.at("life") == "creator" && told.at("life_start") == "1" && told.at("life_replace") == "0" && told.at("life_apply") == "7");
            check("how: saved on the last page only", press(q, ENTER) == SAVE && q.setupDone);
            State own = fresh();
            own.setupDone = true, own.profile = 0, applyProfile(own);
            const std::vector<bool> mine = switches(own);
            turnTo(own, HOW);
            check("how: set up before, Enter changes nothing and goes through every page", own.sel == 2 && press(own, ENTER) == NONE && own.page == SEE && switches(own) == mine && own.profile == 0);
            check("how: from there Esc leads back to it", press(own, ESC) == NONE && own.page == HOW);
            State pt = fresh();
            turnTo(pt, HOW), point(pt, 0.5f, 0.33f, false);
            check("how: the pointer alone does not choose", pt.sel == 1);
            point(pt, 0.5f, 0.33f, true);
            check("how: a click does", pt.sel == 0 && pt.page == HOW);
        }
        press(s, ENTER), press(s, DOWN), press(s, ENTER);
        check("how: all of it yourself leads to the interface, step 3 of 10", s.page == SEE && draws(s, "Step 3 of 10"));
        s.page = PROFILE, s.sel = 0;
        check("profile: it is step 5 of 10", draws(s, "Step 5 of 10"));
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
        check("profile: Creator's Choice lies on top", (press(h, UP), h.sel == 1) && (press(h, UP), h.sel == kCreators) && (press(h, UP), h.sel == kCreators) && (press(h, DOWN), h.sel == 0));
        point(h, 0.5f, 0.33f, true);
        check("profile: ... and is where newcomers begin", h.sel == kCreators && (turnTo(h, PROFILE), h.sel == kCreators));
        press(h, ENTER);
        check("profile: it asks how life begins", h.page == LIFE && h.profile == kCreators && modsOn(h) > 10 && draws(h, "In the middle of it") && draws(h, "Every display on the screen"));
        check("life: no question about own switches where there are none", !draws(h, "Replace my own switches in Better Life"));
        State own = h;
        readLife(own, {{"life", "creator"}, {"life_start", "1"}, {"life_apply", "3"}}, "{\"on.needs\":true,\"on.home\":false,\"needs.food\":1}");
        turnTo(own, LIFE);
        check("life: it begins with what was said the last time", own.sel == 1 && own.life.own == 2 && draws(own, "Replace my own switches in Better Life (2)"));
        check("life: nothing new, nothing told: a start is not made twice", lifeToWrite(own, 3).empty());
        press(own, DOWN, 2);
        check("life: the ticks are reached with the arrows and leave the choice alone", own.sel == 3 && own.life.start);
        press(own, SPACE);
        check("life: his own switches only go when he ticks it", own.life.replace && lifeToWrite(own, 3).at("life_replace") == "1");
        lifeWritten(own);
        check("life: told once", lifeToWrite(own, 4).empty());
        {
            State gone = own;  // VINCO_Launch.ini was deleted, the store of Better Life was not
            readLife(gone, {}, "{\"style.fine\":{},\"style.told\":3,\"on.needs\":true}");
            check("life: without the setup's file the number goes on after the last one Better Life has heard", lifeToWrite(gone, 0).at("life_apply") == "4" && lifeToWrite(gone, 7).at("life_apply") == "8");
            readLife(gone, {}, "{\"style.told\":\"x\"}");
            check("life: a store without a number counts from the beginning", lifeToWrite(gone, 0).at("life_apply") == "1");
        }
        {
            State other = own;
            other.profile = 0;
            const auto none = lifeToWrite(other, 4);
            check("life: another kind of game takes back what was not told yet", none.size() == 1 && none.at("life").empty());
            lifeWritten(other);
            check("life: ... once, and a life chosen after that is told again", lifeToWrite(other, 4).empty() && (other.profile = kCreators, lifeToWrite(other, 4).at("life") == "creator"));
            readLife(other, {{"life", "creator"}, {"life_apply", "3"}, {"life_applied", "3"}}, ""), other.profile = 0;
            check("life: what was told already stays as it is", lifeToWrite(other, 3).empty());
        }
        press(own, UP), press(own, SPACE);
        press(own, ENTER);
        check("life: without the tick the displays stay as they were chosen", own.page == MODS && vhlayout::setOf(own.hud.choice) == vhlayout::STANDARD);
        press(own, ESC);
        check("mods: Esc leads back to how it begins", own.page == LIFE);
        press(h, ENTER);
        check("life: with the tick every display comes", h.page == MODS && vhlayout::setOf(h.hud.choice) == vhlayout::ALL);
        State broken = fresh();
        readLife(broken, {{"life", "???"}, {"life_start", "yes"}}, "{\"on.");
        check("life: damaged lines are no start", !broken.life.start && broken.life.own == 1);
    }
    // ---- the mods' list
    {
        State s = fresh(40 - kBuiltin);  // 40 mods: three pages
        s.page = MODS, s.profile = 3;
        check("mods: 40 mods make three pages", draws(s, "1 / 3") && draws(s, "0 of 40 on") && draws(s, "Step 6 of 10"));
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
        second.modPage = kBuiltin / kModsPerPage;
        check("mods: a mod without a text gets the plain line", draws(second, "Your own mod from the scripts folder.") && draws(second, "Own mod 1"));
        State e = fresh();
        e.mods.clear(), e.page = MODS;
        check("mods: none found is said, with what to do", draws(e, "No mods were found") && draws(e, "The menu works without them"));
        check("mods: plugins for other loaders need an extra download, and it is said until the file is there",
              [&] { State with = e; with.loadersPart = true; return draws(e, "other-loaders.zip") && !draws(with, "other-loaders.zip"); }());
        press(e, DOWN), press(e, SPACE), press(e, RIGHT);
        check("mods: none found: Enter goes on to the question about the keys", press(e, ENTER) == NONE && e.page == KEYS_ASK);
        check("keys: back from there leads to the list again", press(e, ESC) == NONE && e.page == MODS);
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
        check("tour: one page for every switched-on mod, in the list's order, then the keys", rising && s.page == KEYS_ASK && pages == modsOn(s) && pages > 8);
        check("tour: a mod of the player's own with a summary is in it", std::find(order.begin(), order.end(), kBuiltin + 1) != order.end());
        press(s, ESC);
        check("keys: back leads to the tour's last page", s.page == TOUR && s.tour == order.back());
        check("tour: a mod without the assistant's steps shows its summary and no steps", draws(s, "A line from this mod's manifest.") && !draws(s, "How it works"));
        press(s, LEFT, 3);
        check("tour: left steps back inside the tour", s.page == TOUR && s.tour == order[order.size() - 4]);
        press(s, DOWN);
        press(s, ENTER);
        check("tour: \"Skip the tour\" skips all of it", s.page == KEYS_ASK);
        State n = fresh();
        n.page = MODS, n.profile = 3;
        press(n, ENTER);
        check("tour: no mod switched on, no tour", n.page == KEYS_ASK);
        State o = fresh(2);  // own mods without a summary have nothing to say
        o.page = MODS, o.profile = 3, o.mods[kBuiltin].on = true;
        press(o, ENTER);
        check("tour: a mod with nothing to say about it gets no page", o.page == KEYS_ASK);
        State g = fresh();
        g.page = TOUR, g.tour = 3;  // a page for a mod that is off cannot be shown
        run(g);
        check("tour: a page that no longer fits leaves for the keys", g.page == KEYS_ASK);
    }
    // ---- the settings and the summary
    {
        State s = fresh();
        s.page = SETTINGS, s.profile = 2, applyProfile(s);
        check("settings: step 8 of 10, five lines", draws(s, "Step 8 of 10") && draws(s, "Panel colours") && draws(s, "Calm start screen"));
        check("settings: right on the language changes it at once", press(s, RIGHT) == LANG_CHANGED && s.lang == DE);
        s.lang = EN;
        press(s, DOWN);
        press(s, LEFT);
        check("settings: left and right change the focused line", s.look == 1);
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
        check("settings: Enter leads to loading and saving, step 9 of 10", none == NONE && s.page == SAVES && draws(s, "Step 9 of 10") && draws(s, "Where you saved, at once") && draws(s, "Where the game puts you") && draws(s, "Ask me"));
        check("saves: the whole scene is only announced", draws(s, "In development") && draws(s, "The whole scene"));
        {
            State one = s;
            bool reached = false;
            for (float y = 0.600f; y < 0.654f; y += 0.004f) point(one, 0.5f, y, true), reached = reached || one.start != 0 || one.sel != 0 || one.page != SAVES;
            check("saves: ... and a click on it does nothing", !reached);
        }
        check("saves: at first where you saved, and the protection is off", s.start == 0 && s.sel == 0 && s.guard == 0);
        for (auto& m : s.mods) if (m.id == "come-back") m.on = false;
        press(s, DOWN);
        check("saves: down moves the choice", s.start == 1 && !draws(s, "nothing that stays"));
        press(s, DOWN);
        bool on = false, there = false;
        for (const auto& m : s.mods) if (m.id == "come-back") there = true, on = m.on;
        check("saves: \"Ask me\" switches its mod on", s.start == 2 && (on || !there));
        press(s, DOWN);
        press(s, RIGHT, 2);
        check("saves: the fourth line is the protection, and the choice above stays", s.sel == 3 && s.start == 2 && s.guard == 2 && draws(s, "nothing that stays"));
        press(s, UP, 3);
        press(s, LEFT);
        check("saves: back at the first card; left and right change nothing there", s.sel == 0 && s.start == 0 && s.guard == 2);
        press(s, DOWN);
        check("saves: Esc goes back to the settings, and the choice is still there", press(s, ESC) == NONE && s.page == SETTINGS && press(s, ENTER) == NONE && s.sel == 1 && s.start == 1);
        check("saves: Enter leads to the summary, nothing is saved yet", press(s, ENTER) == NONE && s.page == SUMMARY && !s.setupDone && draws(s, "Where the game puts you"));
        check("summary: it shows what was chosen", draws(s, "Step 10 of 10") && draws(s, "Depth and role-play") && draws(s, std::to_string(modsOn(s)) + " mods on") &&
                                                     draws(s, "Studio") && draws(s, "High contrast") && draws(s, "Mini bar") && draws(s, "English"));
        bool names = true;
        int listed = 0;
        for (const auto& m : s.mods)
            if (m.on && listed < 8) names = names && draws(s, m.name), ++listed;
        check("summary: the first mods by name, the rest as a number", names && listed == 8 && modsOn(s) > 8 && draws(s, "+ " + std::to_string(modsOn(s) - 8)));
        check("summary: Esc goes back", press(s, ESC) == NONE && s.page == SAVES);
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
    {   // who sees the screen at the start (issue 16)
        using files::Ini;
        check("shown: by itself, but not on a layer with a loading screen of its own", files::shows(Ini{}, false) && !files::shows(Ini{}, true));
        check("shown: an old file with show=1 does not bring it there either", files::shows(Ini{{"show", "1"}}, false) && !files::shows(Ini{{"show", "1"}}, true));
        check("shown: off is off everywhere", !files::shows(Ini{{"show", "0"}}, false) && !files::shows(Ini{{"show", "0"}}, true));
        for (const bool own : {false, true})
            check("shown: what the switch writes is read back", files::shows(Ini{{"show", files::showWord(true, own)}}, own) && !files::shows(Ini{{"show", files::showWord(false, own)}}, own));
        check("shown: taken along to another layer it still shows", files::shows(Ini{{"show", files::showWord(true, true)}}, false));
        check("unfinished starts: counted, and nonsense is none", files::unfinished(Ini{}) == 0 && files::unfinished(Ini{{"unfinished", "2"}}) == 2 && files::unfinished(Ini{{"unfinished", "-1"}}) == 0 && files::unfinished(Ini{{"unfinished", "x"}}) == 0);
    }
    interfacePages();
    interfaceThatIsThere();
    designsPage();
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
