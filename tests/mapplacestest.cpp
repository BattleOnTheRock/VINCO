// The places of the mods on the map of the pause menu without the game (menu/map_places.h, map_places_draw.h, docs/map-places.md): which are
// shown at which zoom, that they do not cover each other and do not jump while the map moves, what the pointer finds and what the legend says.
//   mapplacestest <places.txt of Map markers> <its main.lua> [folder for pictures] [folder with pictures of the game's map]
// With a folder it paints them with the hook's own painter; with the release test's map-02, 03 and 05 pictures over these.
#include "paint_harness.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "../hook/drawing.h"
#include "../menu/map_places_draw.h"

#include <chrono>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

using namespace vhmapplaces;
namespace fs = std::filesystem;

namespace {
std::string number(double v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); return b; }
std::string whole(const fs::path& p) { std::stringstream s; s << std::ifstream(p, std::ios::binary).rdbuf(); return s.str(); }

// ---- views: three of the game's, as the release test of 2026-12-24 wrote them down (3840 x 2160), and plain ones from above
struct Recorded { const char* name; const char* picture; float c[4][4]; float x, y; };
const Recorded kSeen[] = {
    {"near", "map-02-crosses_near.jpg", {{8795.89f, 0, 0, 0}, {1361.75f, -5434.81f, -2.36422e-05f, 0.709243f}, {-1353.53f, -6999.79f, 2.34996e-05f, -0.704964f}, {4.52268e+07f, -8.95631e+06f, 0.834053f, 4979.23f}}, -4054.9f, -2337.3f},
    {"out", "map-03-crosses__zoomed_out.jpg", {{8795.89f, 0, 0, 0}, {0, -8795.89f, 0, 0}, {-1920, -1080, 3.33344e-05f, -1}, {9.79849e+07f, -1.01296e+07f, 0.173263f, 24802.3f}}, -5725.9f, -4197.f},
    {"in", "map-05-zoomed_in.jpg", {{8795.89f, 0, 0, 0}, {1740.11f, -2738.49f, -3.02113e-05f, 0.906308f}, {-811.427f, -8428.21f, 1.40877e-05f, -0.422618f}, {3.91658e+07f, -4.58489e+06f, 0.909351f, 2720.37f}}, -3858.9f, -2078.4f}};
ml::View viewOf(const Recorded& r) {
    ml::View v;
    std::memcpy(v.c, r.c, sizeof v.c), v.w = 3840, v.h = 2160, v.z = 25.5f;
    return v;
}
ml::View above(float x, float y, float metres, float w = 1920, float h = 1080) {  // metres to a pixel of a picture 1080 high
    ml::View v;
    v.w = w, v.h = h;
    const float m = metres * 1080.f / h;
    v.c[0][0] = 1.f / m, v.c[1][1] = -1.f / m, v.c[3][3] = 1.f, v.c[3][0] = w / 2 - x / m, v.c[3][1] = h / 2 + y / m;
    return v;
}
const Width kWidth = [](const std::string& s) { return vhfont::width(s, 1.f); };
Asked window(float w = 1920, float h = 1080) { Asked a; a.w = w, a.h = h, a.taken = ml::mapPage(w, h); return a; }

// ---- the real places, with the kinds of the part Map markers
std::vector<Place> realPlaces(const fs::path& places, const fs::path& kinds) {
    struct Kind { std::string word; int icon = 0, colour = 0; };
    static const char* const colours[] = {"red", "orange", "yellow", "gold", "green", "light_blue", "purple", "pink", "white", "grey"};
    std::map<std::string, Kind> by;
    const std::string code = whole(kinds);
    const std::regex row("\\{\"([a-z]+)\", \"([^\"]+)\", \"([a-z]+)\", (\\d+),");
    for (std::sregex_iterator it(code.begin(), code.end(), row), end; it != end; ++it) {
        const int c = std::stoi((*it)[4]);
        const auto* const colour = c >= 1 && c <= 10 ? vhmarker::colourNamed(colours[c - 1]) : nullptr;
        by[(*it)[1]] = {(*it)[2], std::max(0, vhplace::find(std::string((*it)[3]))), colour ? static_cast<int>(colour - vhmarker::kColours) : 9};
    }
    std::vector<Place> out;
    std::istringstream in(whole(places));
    unsigned seed = 5;
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> cell(1);
        for (const char c : line) if (c == '|' && cell.size() < 5) cell.emplace_back(); else cell.back() += c;
        const auto kind = by.find(cell[0]);
        if (cell.size() != 5 || kind == by.end()) continue;
        Place p;
        p.x = std::stof(cell[1]), p.y = std::stof(cell[2]), p.name = cell[4], p.group = kind->second.word, p.icon = kind->second.icon, p.colour = kind->second.colour;
        p.note = cell[0] == "hospital" || cell[0] == "police" ? "always open" : "usually open 9:00 to 20:00";
        seed = seed * 1664525u + 1013904223u;
        p.inside = (cell[0] == "food" || cell[0] == "hair" || cell[0] == "shop" || cell[0] == "hospital" || cell[0] == "police") && (seed >> 24) % 3 != 0;  // for the pictures only
        out.push_back(std::move(p));
    }
    return out;
}
Place made(const char* name, const char* group, float x, float y, bool inside = false) {
    Place p;
    p.name = name, p.group = group, p.x = x, p.y = y, p.inside = inside;
    return p;
}

void choosing(const Town& town) {
    // a symbol keeps clear of every other symbol, at every zoom
    float worst = 1e9f;
    size_t symbols = 0, drawn = 0, before = 0;
    bool grows = true, dots = false;
    std::string each;
    std::set<int> had;
    for (const float metres : {14.f, 7.f, 4.f, 2.5f, 1.5f, 0.9f, 0.5f, 0.25f}) {
        const Scene s = sceneOf(town, above(-1100, 1000, metres), window(), kWidth);
        size_t here = 0;
        std::set<int> now;
        for (size_t i = 0; i < s.shown.size(); ++i) {
            const Shown& a = s.shown[i];
            dots |= a.dot;
            if (a.dot) continue;
            ++here;
            for (size_t k = 0; k < i; ++k) if (!s.shown[k].dot) worst = std::min(worst, std::hypot(a.x - s.shown[k].x, a.y - s.shown[k].y) - (a.size + s.shown[k].size) / 2);
        }
        symbols = std::max(symbols, here), drawn = std::max(drawn, s.shown.size());
        // whoever had a symbol further out still has one when it is in the picture
        for (const Shown& a : s.shown) if (!a.dot) now.insert(a.spot);
        for (const int i : had) {
            float x, y;
            const Place& p = town.spots[static_cast<size_t>(i)].is;
            above(-1100, 1000, metres).project(p.x, p.y, 1920, 1080, x, y);
            const bool clear = x > 260 && x < 1500 && y > 150 && y < 1000;
            grows &= !clear || now.count(i);
        }
        had = now;
        each += number(metres) + ": " + std::to_string(here) + " symbols, " + std::to_string(s.shown.size() - here) + " dots, " + std::to_string(s.total) + " places; ";
        before = here;
    }
    std::printf("      %s\n", each.c_str());
    check("choosing: no symbol touches another one, at any zoom", worst >= 0, number(worst));
    check("choosing: further out there are dots", dots);
    check("choosing: never more than the painter can take", symbols > 60 && symbols < 420 && drawn < 1300, each);
    check("choosing: zooming in never takes a symbol away", grows);

    // the map moves: nothing comes or goes in the middle of it
    std::map<int, bool> was;
    bool still = true;
    for (int step = 0; step < 60; ++step) {
        const Scene s = sceneOf(town, above(-1100.f + static_cast<float>(step) * 3.7f, 1000.f + static_cast<float>(step) * 1.9f, 2.f), window(), kWidth);
        std::map<int, bool> now;
        for (const Shown& a : s.shown) if (a.x > 300 && a.x < 1400 && a.y > 200 && a.y < 900) now[a.spot] = a.dot;
        for (const auto& [spot, dot] : was) {
            const auto it = now.find(spot);
            if (it != now.end()) still &= it->second == dot;
        }
        was = now;
    }
    check("choosing: moving the map changes no symbol into a dot", still);

    const Town few = townOf({made("A", "Food", 0, 0), made("B", "Food", 5, -3), made("C", "Food", 200, 0), made("Clinic", "Hospitals", 6, 3), made("Same", "Food", 0, 0), made("Nowhere", "Food", NAN, 0)});
    check("choosing: a place without a position is left out, the rare kind comes first", few.spots.size() == 5 && few.spots[0].is.name == "Clinic" && few.groups.size() == 2 && few.groups[0].word == "Food" && few.groups[0].size == 4);
    const Scene off = sceneOf(few, above(0, 0, 3.f), window(), kWidth), close = sceneOf(few, above(0, 0, 0.12f), window(), kWidth);
    const auto symbolsOf = [](const Scene& s) { return std::count_if(s.shown.begin(), s.shown.end(), [](const Shown& a) { return !a.dot; }); };
    check("choosing: of four in one spot one is left far out, close by three stand side by side", off.total == 5 && symbolsOf(off) == 2 && off.hidden.size() == 3 && close.total == 4 && symbolsOf(close) == 3 && close.hidden.size() == 1,
          std::to_string(symbolsOf(off)) + " " + std::to_string(off.hidden.size()) + ", " + std::to_string(symbolsOf(close)) + " " + std::to_string(close.hidden.size()));
    const Town rooms = townOf({made("Shut", "Food", 0, 0), made("Open", "Food", 4, 0, true)});
    const Scene one = sceneOf(rooms, above(0, 0, 2.f), window(), kWidth);
    check("choosing: of one kind the one you can walk into stays", one.shown.size() == 1 && rooms.spots[static_cast<size_t>(one.shown[0].spot)].is.name == "Open" && one.inside == 1);

    // nothing over what the game shows there
    bool clear = true;
    for (const float metres : {6.f, 2.f, 0.7f}) {
        const Asked a = window();
        const Scene s = sceneOf(town, above(-1100, 1000, metres), a, kWidth);
        for (const Shown& p : s.shown) clear &= awayFrom(a.taken, p.x - p.size / 2, p.y - p.size / 2, p.x + p.size / 2, p.y + p.size / 2) >= -0.5f;
    }
    check("choosing: nothing over the tabs, the list, the money and the key prompts", clear);

    std::vector<Place> many;
    for (int i = 0; i < 13000; ++i) many.push_back(made("P", "Food", static_cast<float>(i % 100) * 40.f, static_cast<float>(i / 100) * 40.f));
    const auto t0 = std::chrono::steady_clock::now();
    const Town big = townOf(many);
    const double build = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const auto t1 = std::chrono::steady_clock::now();
    const Scene all = sceneOf(big, above(2000, 1800, 3.8f), window(), kWidth);
    const double look = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
    check("choosing: 12,000 at most, and quick", big.spots.size() == kMost && all.total > 6000 && build < 1500 && look < 60, number(build) + " ms once, " + number(look) + " ms a picture");
    std::printf("      12,000 places: %.1f ms once, %.1f ms a picture\n", build, look);
}

void names(const Town& town) {
    const Scene s = sceneOf(town, above(-1100, 1000, 0.5f), window(), kWidth), out = sceneOf(town, above(-1100, 1000, 1.5f), window(), kWidth);
    std::vector<ml::Taken> boxes;
    int named = 0;
    for (const Shown& p : s.shown) {
        const float r = p.size / 2;
        boxes.push_back({p.x - r, p.y - r, p.x + r, p.y + r});
        if (p.nameOpacity > 0) ++named, boxes.push_back(p.name);
    }
    int hits = 0;
    for (size_t a = 0; a < boxes.size(); ++a)
        for (size_t b = 0; b < a; ++b) hits += boxes[a].left < boxes[b].right && boxes[b].left < boxes[a].right && boxes[a].top < boxes[b].bottom && boxes[b].top < boxes[a].bottom;
    check("names: close by most symbols have theirs, and none lies over another thing", named > 5 && hits == 0, std::to_string(named) + " names, " + std::to_string(hits) + " over something");
    check("names: none further out", std::none_of(out.shown.begin(), out.shown.end(), [](const Shown& p) { return p.nameOpacity > 0; }));
    const Town one = townOf({made("Sandbar", "Food", 0, 0)});
    std::vector<ml::Placed> street(1);
    const float corner[4][2] = {{970, 530}, {1200, 530}, {1200, 550}, {970, 550}};
    std::memcpy(street[0].corner, corner, sizeof corner);
    Asked asked = window();
    const Shown alone = sceneOf(one, above(0, 0, 0.5f), asked, kWidth).shown[0];
    asked.names = &street;
    const Shown beside = sceneOf(one, above(0, 0, 0.5f), asked, kWidth).shown[0];
    check("names: a street's name lies there: it goes to the other side", alone.nameOpacity > 0 && alone.name.left > 960 && beside.nameOpacity > 0 && beside.name.right < 960);
    Scene by = sceneOf(one, above(0, 0, 0.5f), window(), kWidth), under = by, away = by;
    keepClear(by, {980, 500, 1300, 600}, 1080), keepClear(under, {900, 500, 1300, 600}, 1080), keepClear(away, {900, 600, 1300, 700}, 1080);
    check("names: nothing is cut off by the legend: it fades out before", by.shown[0].opacity > 0 && by.shown[0].nameOpacity == 0 && under.shown[0].opacity == 0 && away.shown[0].nameOpacity == alone.nameOpacity);
    check("names: a long one is cut between two letters", nameOnMap("short") == "short" && nameOnMap("\xC3\xBC\xC3\xBC\xC3\xBC\xC3\xBC", 3) == "\xC3\xBC\xC3\xBC\xE2\x80\xA6" && nameOnMap("Restaurant of the old harbour") == "Restaurant of the old har\xE2\x80\xA6", nameOnMap("Restaurant of the old harbour"));
}

void pointing() {
    const Town t = townOf({made("A", "Food", 0, 0), made("B", "Shops", 40, 0), made("C", "Food", 1, 0), made("D", "Food", 0, 1)});
    const Scene s = sceneOf(t, above(0, 0, 1.f, 2560, 1440), window(2560, 1440), kWidth);  // 1.33 px a metre
    const auto name = [&](float x, float y) {
        const int i = pointedAt(s, x, y, 1440);
        return i < 0 ? std::string("-") : t.spots[static_cast<size_t>(s.shown[static_cast<size_t>(i)].spot)].is.name;
    };
    const std::string at = name(1280, 720), beside = name(1280 + 40 * 4 / 3.f + 23, 720), off = name(1280 + 40 * 4 / 3.f + 26, 720);
    check("pointing: on it, 23 pixels beside it, and not 26", (at == "A" || at == "C" || at == "D") && beside == "B" && off == "-", at + " " + beside + " " + off);
    check("pointing: between two the nearer one", name(1280 + 30, 720) == "B" && name(1280 + 22, 720) != "B", name(1310, 720));
    Scene covered = s;
    keepClear(covered, {1200, 600, 1400, 800}, 1440);
    check("pointing: not through the legend, not without a pointer", pointedAt(covered, 1280, 720, 1440) == -1 && name(NAN, 720) == "-");
    check("pointing: how many more stand there", hiddenNear(s, s.shown[static_cast<size_t>(pointedAt(s, 1280, 720, 1440))], 1440) == 2);
}

void legend(const Town& town) {
    const Scene s = sceneOf(town, above(-1100, 1000, 3.f), window(), kWidth);
    int sum = 0;
    for (const LegendRow& r : s.legend) sum += r.count;
    check("legend: every place in the picture counts once", sum == s.total && s.total > 300, std::to_string(sum));
    const Legend l = legendOf(s);
    int listed = 0;
    bool sorted = true;
    for (size_t i = 0; i < l.rows.size(); ++i) listed += l.rows[i].count, sorted &= !i || l.rows[i - 1].group < l.rows[i].group;
    check("legend: many groups: the most frequent seventeen in two columns, the rest is counted", s.legend.size() > 20 && l.columns == 2 && l.rows.size() == 17 && l.more == static_cast<int>(s.legend.size()) - 17 && listed + l.morePlaces == s.total && sorted,
          std::to_string(l.rows.size()) + " rows, " + std::to_string(l.more) + " more");
    Scene few;
    few.legend = {{0, 4}, {3, 1}};
    check("legend: few groups: one column", legendOf(few).columns == 1 && legendOf(few).rows.size() == 2 && !legendOf(few).more);
    for (int i = 0; i < 9; ++i) few.legend.push_back({4 + i, 1});
    check("legend: eleven groups: two columns", legendOf(few).columns == 2 && legendOf(few).rows.size() == 11);
}

// ---- pictures -----------------------------------------------------------------------------------------------------------------
vtest::Stage* g_stage = nullptr;
VincoHook drawingHook() {
    VincoHook h = vtest::makeHook();
    h.fill = [](const VincoArea* area, uint32_t rgba) { vinco::addFill(g_stage->list, area, rgba); };
    h.text = [](const char* s, float x, float y, const VincoTextLook* look) { vinco::addText(g_stage->list, s, x, y, look, nullptr); };
    h.polygon = [](const float* xy, int corners, uint32_t rgba) { g_stage->list.shape(xy, corners, rgba); };
    return h;
}
const Words kGerman{"In diesem Teil der Karte", "Du kannst hineingehen", "Kleine Punkte: n\xC3\xA4her heran", "Weitere Arten", "Mehr hier, wenn du n\xC3\xA4her gehst"};

struct Shot { const char* name; int view; float x, y; float px, py; int w, h; bool german; bool light; float turnTo; };  // x, y: which place lies in the middle; px, py: the pointer, parts of the window
void pictures(const std::vector<Place>& real, const fs::path& folder, const fs::path& game) {
    vtest::Stage stage;
    if (!stage.open()) { check("pictures: the painter starts", false); return; }
    g_stage = &stage;
    const VincoHook hook = drawingHook();
    const VincoHook* const before = vinco::hook;
    vinco::hook = &hook;
    const Shot shots[] = {{"out-real", 1, 0, 0, 0.75f, 0.36f, 2560, 1440, false, false, 0}, {"out-city", 1, -1100, 1000, 0.52f, 0.5f, 2560, 1440, true, false, 0}, {"near-city", 0, -1100, 1000, 0.55f, 0.55f, 2560, 1440, false, false, 0},
                          {"in-city", 2, -1150, 1050, 0.5f, 0.45f, 2560, 1440, true, false, 0}, {"near-real", 0, 0, 0, 0.7f, 0.5f, 2560, 1440, false, false, 0},
                          {"wide", 0, -1100, 1000, 0.95f, 0.5f, 3440, 1440, false, true, 0}, {"hd", 0, -1100, 1000, 0.1f, 0.62f, 1920, 1080, false, false, 0}, {"uhd", 1, -1100, 1000, 0.5f, 0.09f, 3840, 2160, false, false, 0}};
    double slowest = 0;
    size_t most = 0;
    for (const Shot& shot : shots) {
        const Recorded& r = kSeen[shot.view];
        std::vector<Place> places = real;
        const bool moved = shot.x != 0 || shot.y != 0;
        if (moved) for (Place& p : places) p.x += r.x - shot.x, p.y += r.y - shot.y;
        const Town town = townOf(std::move(places));
        const auto w = static_cast<float>(shot.w), h = static_cast<float>(shot.h);
        const fs::path under = game / r.picture, none;
        stage.size(shot.w, shot.h);
        if (!stage.ground(fs::exists(under) ? &under : &none)) { check("pictures: the ground", false); return; }
        const Asked asked = window(w, h);
        Scene s = sceneOf(town, viewOf(r), asked, kWidth);
        // the pointer on the shown symbol nearest to where it is wanted
        float x = shot.px * w, y = shot.py * h, best = 1e9f;
        for (const Shown& p : s.shown)
            if (const float d = std::hypot(p.x - shot.px * w, p.y - shot.py * h); !p.dot && d < best) best = d, x = p.x + 6, y = p.y + 4;
        const Words words = shot.german ? kGerman : Words{};
        Colours k;
        if (shot.light) k = {0xF2F4F7FF, 0xC0C8D2FF, 0x10141AFF, 0x2B3440FF, 0x5A6470FF, 0x1C6B55FF, 0xFFFFFFFF};
        ml::Taken box, card;
        const auto draw = [&] {
            stage.list.clear();
            box = drawLegend(town, s, legendOf(s), words, k, w, h, false);  // where it lies
            keepClear(s, box, h);
            const int at = pointedAt(s, x, y, h);
            drawSymbols(town, s, at, w, h);
            drawLegend(town, s, legendOf(s), words, k, w, h);
            std::vector<ml::Taken> taken = asked.taken;
            taken.push_back(box);
            card = drawCard(town, s, at, taken, words, k, w, h);
        };
        draw();
        vtest::Image seen;
        stage.paint(seen);
        const auto t0 = std::chrono::steady_clock::now();
        stage.paint(seen);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        slowest = std::max(slowest, ms), most = std::max(most, stage.list.items().size());
        std::printf("      %s: %zu items, %.1f ms to paint, %zu shown, %d places\n", shot.name, stage.list.items().size(), ms, s.shown.size(), s.total);
        const auto apart = [](const ml::Taken& a, const ml::Taken& b) { return a.left >= b.right || b.left >= a.right || a.top >= b.bottom || b.top >= a.bottom; };
        bool free = apart(box, card) && box.left >= 0 && box.bottom <= h && card.left >= 0 && card.top >= 0 && card.right <= w && card.bottom <= h && card.right > card.left;
        for (const ml::Taken& t : asked.taken) free &= apart(box, t) && apart(card, t);
        check(std::string("picture ") + shot.name + ": legend and card keep clear of the game's page and of each other", free);
        check(std::string("picture ") + shot.name + ": saved", folder.empty() || vtest::savePng(folder / (std::string("places-") + shot.name + ".png"), seen));
        stage.ground(nullptr);
    }
    check("pictures: they fit into a frame of the overlay", most > 500 && most < vinco::List::kMostItems * 2 / 3, std::to_string(most) + " items, " + number(slowest) + " ms");
    vinco::hook = before;
}
}  // namespace

void paintList(const std::vector<Place>& real, const std::vector<Group>& groups, const fs::path& folder) {
    vtest::Stage stage;
    if (!stage.open()) { check("list: the painter starts", false); return; }
    g_stage = &stage;
    static const VincoHook hook = drawingHook();
    vinco::hook = &hook;
    const Recorded& r = kSeen[0];
    const float w = 2560, h = 1440;
    stage.size(2560, 1440);
    const fs::path none;
    if (!stage.ground(&none)) { check("list: the ground", false); return; }
    Choice c;
    for (const size_t i : {1u, 4u, 5u, 9u}) c.turn(groups[i].kind);
    std::vector<Place> places = real;
    for (Place& p : places) p.x += r.x + 1100, p.y += r.y - 1000;
    const Town town = townOf(chosen(places, c));
    Scene s = sceneOf(town, viewOf(r), window(w, h), kWidth);
    const KindList l = listOf(groups, {}, h);
    keepClear(s, l.box, h);
    std::map<std::string, int> counts;
    for (const LegendRow& row : s.legend) counts[town.groups[static_cast<size_t>(row.group)].word] = row.count;
    bool free = true;
    for (const Shown& p : s.shown) free &= p.opacity <= 0.01f || !within(l.box, p.x, p.y);
    check("list: no symbol lies on it", free && !s.shown.empty());
    drawSymbols(town, s, -1, w, h);
    const float x = 200, y = 480;
    drawList(l, {}, {}, groups, counts, c, itemAt(l, x, y), x, y, Words{}, Colours{}, w, h);
    vtest::Image seen;
    stage.paint(seen);
    check("list: picture saved", vtest::savePng(folder / "places-list.png", seen));
    stage.ground(nullptr);
}
// ---- our list of the kinds
void ourList(const std::vector<Place>& all, const fs::path& folder) {
    const std::vector<Group> groups = townOf(all).groups;
    for (const auto& [w, h] : {std::pair{1920.f, 1080.f}, {2560.f, 1440.f}, {3840.f, 2160.f}, {1280.f, 720.f}, {3440.f, 1440.f}}) {
        const std::string at = std::to_string(static_cast<int>(w));
        std::set<int> kinds;
        bool inside = true, clear = true;
        for (int page = 0; page < listOf(groups, {}, h).pages; ++page) {
            const KindList l = listOf(groups, {page}, h);
            for (size_t i = 0; i < l.items.size(); ++i) {
                const ml::Taken& a = l.items[i].box;
                if (l.items[i].what == ListItem::KIND) kinds.insert(l.items[i].group);
                inside &= a.left >= l.box.left && a.right <= l.box.right && a.top >= l.box.top && a.bottom <= l.box.bottom && l.box.bottom <= h;
                for (size_t j = 0; j < i; ++j) {
                    const ml::Taken& b = l.items[j].box;
                    clear &= a.left >= b.right - 0.01f || b.left >= a.right - 0.01f || a.top >= b.bottom - 0.01f || b.top >= a.bottom - 0.01f;
                }
            }
        }
        check("list " + at + ": every kind has its row, on one of the pages", kinds.size() == groups.size());
        check("list " + at + ": all of it lies in the box, nothing on anything else", inside && clear);
        const KindList l = listOf(groups, {}, h);
        const ml::Taken game = ml::mapPage(w, h)[1];
        check("list " + at + ": it covers the game's own", l.box.left <= 0.006f * h * 2 && l.box.right >= game.right && l.box.top <= game.top && l.box.bottom >= game.bottom);
    }
    {   // the longest names of Map markers in our three languages, beside the largest number there is
        const float u = 1.f;
        ml::Taken row{};
        for (const ListItem& i : listOf(groups, {}, 1440).items) if (i.what == ListItem::KIND) row = i.box;
        const float room = kindRoom(row, u, vhfont::width("888", 17 * u));
        std::string cut;
        const auto whole_ = [&](const std::string& name) {
            std::string line[2];
            const float px = nameLines(name, 19 * u, 16 * u, room, line);
            if (line[0] + (line[1].empty() ? "" : " " + line[1]) != name || std::max(vhfont::width(line[0], px), vhfont::width(line[1], px)) > room) cut += name + "; ";
        };
        for (const Group& g : groups) whole_(g.word);
        for (const char* name : {"Stunt jumps, knife flights and low bridges", "Stuntspr\xC3\xBCnge, Messerfl\xC3\xBCge und tiefe Br\xC3\xBC" "cken", "Saltos acrob\xC3\xA1ticos, vuelos de canto y puentes bajos",
                                 "Geldautomaten zum Abschleppen", "Ayuntamientos, correos y oficinas", "Town halls, post and offices", "Parachutes and base jumps"}) whole_(name);
        check("list: no name of a kind is cut", cut.empty(), cut);
        std::string line[2];
        nameLines(std::string(60, 'm'), 19, 16, room, line);
        check("list: one word that is too long still stays in its room", line[1].empty() && vhfont::width(line[0], 16) <= room);
    }
    Choice c;
    ListState page;
    const auto kindsOf = [](const std::vector<Place>& p) { return townOf(p).groups.size(); };
    check("list: from the start everything is shown", chosen(all, c).size() == all.size());
    check("list: a click hides one kind", clicked({ListItem::KIND, 2, {}}, groups, c, page) && kindsOf(chosen(all, c)) == groups.size() - 1 && c.hides(groups[2].kind));
    check("list: a second one brings it back", clicked({ListItem::KIND, 2, {}}, groups, c, page) && c.hidden.empty());
    check("list: only this one", clicked({ListItem::ONLY, 3, {}}, groups, c, page) && chosen(all, c).size() == static_cast<size_t>(groups[3].size));
    check("list: none", clicked({ListItem::NONE, 0, {}}, groups, c, page) && chosen(all, c).empty());
    check("list: and all again", clicked({ListItem::ALL, 0, {}}, groups, c, page) && chosen(all, c).size() == all.size());
    clicked({ListItem::INSIDE, 0, {}}, groups, c, page);
    const auto in = chosen(all, c);
    check("list: only where you can walk in", !in.empty() && in.size() < all.size() && std::all_of(in.begin(), in.end(), [](const Place& p) { return p.inside; }));
    check("list: turning the page changes no places", !clicked({ListItem::NEXT, 0, {}}, groups, c, page) && page.page == 1 && listOf(groups, {99}, 1080).page == listOf(groups, {}, 1080).pages - 1);
    check("list: without places there is none", listOf({}, {}, 1080).items.empty());
    c = {};
    c.turn(groups[2].kind);
    check("list: a kind that is opened is shown again, and its places are listed", clicked({ListItem::OPEN, 2, {}}, groups, c, page) && page.kind == 2 && c.hidden.empty());
    const auto close = placesOf(all, groups[2].kind, false, 0, 0);
    check("list: its places, the nearest first", close.size() == static_cast<size_t>(groups[2].size) && std::is_sorted(close.begin(), close.end(), [](const Near& a, const Near& b) { return a.away < b.away; }));
    const KindList open = listOf(groups, page, 1440, static_cast<int>(close.size()));
    check("list: a row for each of them, and a way back", std::count_if(open.items.begin(), open.items.end(), [](const ListItem& i) { return i.what == ListItem::PLACE; }) > 0 && open.items[0].what == ListItem::UP);
    clicked(open.items[0], groups, c, page);
    clicked({ListItem::GAME, 0, {}}, groups, c, page);
    const KindList shut = listOf(groups, page, 1440);
    check("list: the game's own can be had back, ours is a small tab under it, and no symbol lies on the game's", page.game && shut.items.size() == 1 && shut.box.top >= 832 && shut.clear.right >= 726);
    clicked(shut.items[0], groups, c, page);
    check("list: and ours comes back", !page.game && page.kind == -1);
    if (folder.empty()) return;
    const VincoHook* const before = vinco::hook;
    paintList(all, groups, folder);
    vinco::hook = before;
}
int main(int argc, char** argv) {
    if (argc < 3) return std::puts("mapplacestest <places.txt> <main.lua> [folder for pictures] [pictures of the game's map]"), 2;
    const std::vector<Place> real = realPlaces(argv[1], argv[2]);
    const Town town = townOf(real);
    check("the real places can be read", real.size() >= 2300 && town.groups.size() >= 40, std::to_string(real.size()) + " places, " + std::to_string(town.groups.size()) + " kinds");
    choosing(town);
    names(town);
    pointing();
    legend(town);
    ourList(real, argc > 3 ? fs::path(argv[3]) : fs::path());
    pictures(real, argc > 3 ? fs::path(argv[3]) : fs::path(), argc > 4 ? fs::path(argv[4]) : fs::path("none"));
    return vtest::finish("mapplacestest");
}
