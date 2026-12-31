// How the places of the mods look on the map of the pause menu: symbols on round plates, small dots, the card at the pointer and the legend.
// What is shown is worked out in map_places.h. map_names.inc draws it in the game, tests/mapplacestest.cpp over a real picture of the map.
#pragma once
#include "../sdk/vinco/calls.h"
#include "map_places.h"
#include "marker_colours.h"
#include "place_icons.h"

namespace vhmapplaces {

inline constexpr uint32_t kPlates[] = {0xE5484DFF, 0x2EA66FFF, 0x3B8FE0FF, 0xE0B400FF, 0xC99700FF, 0xF28C28FF, 0x8B5CF6FF, 0xE05297FF, 0xE8ECF2FF, 0x6B7684FF};
static_assert(std::size(kPlates) == std::size(vhmarker::kColours));  // in the order of its words
inline uint32_t plateOf(int colour) { return kPlates[static_cast<size_t>(std::clamp(colour, 0, static_cast<int>(std::size(kPlates)) - 1))]; }
inline uint32_t inkOn(int colour) { return colour == 3 || colour == 8 ? 0x10141AFF : 0xFFFFFFFF; }  // dark on yellow and white

// Made on the script's thread: the menu's colours and its language belong to it.
struct Colours { uint32_t panel = 0x0E1520F2, line = 0x2A3948FF, text = 0xF2F5F8FF, soft = 0xC4D0DCFF, dim = 0x8C97A8FF, accent = 0x7FD1B9FF, onAccent = 0x06231CFF; };
struct Words {  // a number follows behind a colon
    std::string title = "On this part of the map", inside = "You can walk in", dots = "Small dots: zoom in", kinds = "More kinds", here = "More here when you zoom in", other = "Other places";
    std::string list = "Places on the map", hint = "Click: show or hide a kind", all = "All", none = "None", walkIn = "Walk-in", only = "only", up = "All kinds", go = "Click: show it on the map", game = "The game's list", ours = "Our list", nearest = "The nearest to you first";
};

namespace drawing {
inline uint32_t faded(uint32_t rgba, float share) { return (rgba & 0xFFFFFF00u) | static_cast<uint32_t>(static_cast<float>(rgba & 0xFF) * std::clamp(share, 0.f, 1.f) + 0.5f); }

// The shapes of launch_ui.h are round on a window of 16:9. On any other they are drawn on one of that shape and the same height, and what is
// drawn is pushed together or apart at the last step.
inline float& squeeze() { thread_local float s = 1.f; return s; }
struct Pen {
    vhlaunchui::Canvas c{};
    float w, h, wide, u;  // of the window; of the picture in 16:9; a pixel of a picture 1440 high
    Pen(float winW, float winH) : w(winW), h(winH), wide(winH * 16.f / 9.f), u(winH / 1440.f) {
        squeeze() = wide / w;
        c.rect = [](float x, float y, float width, float height, uint32_t rgba) { vinco::draw::fill({x * squeeze(), y, width * squeeze(), height}, rgba); };
        c.poly = [](const float* xy, int n, uint32_t rgba) {
            float at[64];
            n = std::min(n, 32);
            for (int i = 0; i < n; ++i) at[2 * i] = xy[2 * i] * squeeze(), at[2 * i + 1] = xy[2 * i + 1];
            vinco::draw::polygon(at, n, rgba);
        };
    }
    void disc(float x, float y, float r, uint32_t rgba) const { vhlaunchui::disc(c, x / wide, y / h, r / h, rgba); }
    void box(float x, float y, float width, float height, float radius, uint32_t rgba) const { vhlaunchui::box(c, x / wide, y / h, width / wide, height / h, radius / h, rgba); }
    void symbol(int icon, float x, float y, float size, uint32_t ink) const {
        vhplace::symbol(c, vhplace::kIcons[static_cast<size_t>(std::clamp(icon, 0, static_cast<int>(std::size(vhplace::kIcons)) - 1))], x / wide, y / h, size / h, ink);
    }
    // One line with the middle of its capitals at y. side: 0 from x on, 2 up to x
    void say(const std::string& s, float x, float y, float size, uint32_t rgba, int weight = 400, int side = 0) const {
        vinco::draw::text(s.c_str(), x / w, (y - vhlaunchui::kCapMid * size) / h, vinco::draw::Look(size / h, rgba).at(side).bold(weight));
    }
    void door(float x, float y, float size, uint32_t ink, uint32_t hole) const {  // a door that stands open
        const float s = size / 2;
        box(x - s * 0.80f, y - s, s * 1.60f, s * 2, s * 0.1f, ink);                                 // the frame
        box(x - s * 0.44f, y - s * 0.66f, s * 0.88f, s * 1.70f, 0, hole);                           // the way in
        const float p[8] = {(x - s * 0.44f) / wide, (y - s * 0.66f) / h, (x + s * 0.10f) / wide, (y - s * 0.32f) / h, (x + s * 0.10f) / wide, (y + s * 1.2f) / h, (x - s * 0.44f) / wide, (y + s) / h};
        c.poly(p, 4, ink);                                                                         // the leaf
    }
};
inline constexpr uint32_t kRim = 0x0A1014FF, kMint = 0xA6F5E0FF;  // on the map: brighter than the menu's, its land is green itself

// The plate with its symbol. Walk-in places have a light ring with a dark one inside and out, and near by a small door.
inline void plate(const Pen& p, const Place& is, float x, float y, float size, float opacity, bool pointed) {
    const float r = size / 2, px = p.h / 1080.f;
    const auto f = [opacity](uint32_t c) { return faded(c, opacity); };
    if (pointed) p.disc(x, y, r + (is.inside ? 7.2f : 4.f) * px, f(0x0A101490)), p.disc(x, y, r + (is.inside ? 6.2f : 3.f) * px, f(0xFFFFFFFF));
    if (is.inside) p.disc(x, y, r + 4.4f * px, f(faded(kRim, 0.85f))), p.disc(x, y, r + 3.4f * px, f(kMint)), p.disc(x, y, r + 0.9f * px, f(kRim));
    else p.disc(x, y, r + 1.3f * px, f(faded(kRim, 0.72f)));
    p.disc(x, y, r, f(plateOf(is.colour)));
    p.symbol(is.icon, x, y, size * 0.60f, f(inkOn(is.colour)));
    if (is.inside && size > 19.f * px) {
        const float d = r * 0.50f, bx = x + r * 0.92f, by = y + r * 0.88f;
        p.disc(bx, by, d + 1.2f * px, f(kRim)), p.disc(bx, by, d, f(kMint));
        p.door(bx, by, d * 1.2f, f(kRim), f(kMint));
    }
}
}  // namespace drawing

inline void drawSymbols(const Town& town, const Scene& scene, int pointed, float w, float h) {
    const drawing::Pen p(w, h);
    const float px = h / 1080.f;
    for (const bool dots : {true, false})
        for (size_t i = scene.shown.size(); i-- > 0;) {  // the most important last: it lies on top
            const Shown& s = scene.shown[i];
            if (s.dot != dots || static_cast<int>(i) == pointed) continue;
            const Place& is = town.spots[static_cast<size_t>(s.spot)].is;
            if (!dots) { drawing::plate(p, is, s.x, s.y, s.size, s.opacity, false); continue; }
            p.disc(s.x, s.y, s.size / 2 + 0.9f * px, drawing::faded(is.inside ? drawing::kMint : drawing::kRim, s.opacity * (is.inside ? 0.95f : 0.6f)));
            p.disc(s.x, s.y, s.size / 2, drawing::faded(plateOf(is.colour), s.opacity));
        }
    for (size_t i = 0; i < scene.shown.size(); ++i) {
        const Shown& s = scene.shown[i];
        if (s.nameOpacity <= 0 || static_cast<int>(i) == pointed) continue;  // the card says that one
        vinco::draw::text(nameOnMap(town.spots[static_cast<size_t>(s.spot)].is.name).c_str(), (s.name.left + s.name.right) / 2 / w, (s.name.top + s.name.bottom) / 2 / h,
                          vinco::draw::Look(kNameHeight * px / h, drawing::faded(0xF6F8FAFF, s.nameOpacity)).around().rim(drawing::faded(0x0C0E12D0, s.nameOpacity)).bold(600));
    }
    if (pointed >= 0 && pointed < static_cast<int>(scene.shown.size())) {
        const Shown& s = scene.shown[static_cast<size_t>(pointed)];
        drawing::plate(p, town.spots[static_cast<size_t>(s.spot)].is, s.x, s.y, std::max(s.size * 1.18f, 27.f * px), 1.f, true);
    }
}

// The name of a kind in ROOM: one line at BIG, else at LEAST, else two of these. A mod names its kinds itself, and a name of forty letters lost
// its end until 2026-12-31. Gives the size; only a second line that is still too long is cut.
inline float nameLines(const std::string& name, float big, float least, float room, std::string (&line)[2]) {
    line[0] = name, line[1].clear();
    if (vhfont::width(name, big) <= room) return big;
    if (vhfont::width(name, least) <= room) return least;
    size_t at = std::string::npos;
    for (size_t i = name.find(' '); i != std::string::npos && vhfont::width(name.substr(0, i), least) <= room; i = name.find(' ', i + 1)) at = i;
    if (at == std::string::npos) return line[0] = vhfont::cut(name, least, room), least;
    line[0] = name.substr(0, at), line[1] = vhfont::cut(name.substr(at + 1), least, room);
    return least;
}
inline void sayName(const drawing::Pen& p, const std::string& name, float x, float y, float big, float least, float room, uint32_t rgba, int bold = 400) {
    std::string line[2];
    const float size = nameLines(name, big, least, room, line), step = line[1].empty() ? 0.f : size * 0.98f;
    p.say(line[0], x, y - step / 2, size, rgba, bold);
    if (step > 0.f) p.say(line[1], x, y + step / 2, size, rgba, bold);
}

// The legend at the lower left, where the game's page has nothing. Gives where it lies, without PAINT only that; an empty scene has none.
inline ml::Taken drawLegend(const Town& town, const Scene& scene, const Legend& l, const Words& words, const Colours& k, float w, float h, bool paint = true) {
    if (l.rows.empty()) return {};
    const drawing::Pen p(w, h);
    const float u = p.u, row = 31 * u, pad = 17 * u, text = 18.5f * u, mark = 23 * u;
    const auto digits = [&](int n) { return vhfont::width(std::to_string(n), text); };
    float word = 0, number = digits(l.morePlaces);
    for (const LegendRow& r : l.rows) word = std::max(word, vhfont::width(town.groups[static_cast<size_t>(r.group)].word, text)), number = std::max(number, digits(r.count));
    if (l.more) word = std::max(word, vhfont::width(words.kinds + ": " + std::to_string(l.more), text));
    word = std::clamp(word + 2 * u, 120 * u, 222 * u);
    const float one = mark + 10 * u + word + 14 * u + number, between = 30 * u;
    const int cells = static_cast<int>(l.rows.size()) + (l.more ? 1 : 0), high = l.columns == 1 ? cells : (cells + 1) / 2;
    const bool door = scene.inside > 0, dots = scene.dots > 0;
    const float foot = static_cast<float>(door + dots) * 31 * u;
    const float headWide = vhfont::width(words.title, 20 * u) * 1.05f + 26 * u + digits(scene.total);
    const float footWide = mark + 10 * u + std::max(door ? vhfont::width(words.inside, text) + 14 * u + digits(scene.inside) : 0.f, dots ? vhfont::width(words.dots, text) : 0.f);
    const float inner = std::max({one * static_cast<float>(l.columns) + between * static_cast<float>(l.columns - 1), headWide, footWide});
    const float left = 26 * u, wide = inner + 2 * pad, tall = 50 * u + static_cast<float>(high) * row + (foot > 0 ? foot + 15 * u : 0) + 12 * u, top = h - 30 * u - tall;
    const ml::Taken box{left, top, left + wide, top + tall};
    if (!paint) return box;
    p.box(left - 1.5f * u, top - 1.5f * u, wide + 3 * u, tall + 3 * u, 15.5f * u, k.line);
    p.box(left, top, wide, tall, 14 * u, k.panel | 0xFF);
    const float x = left + pad;
    p.say(words.title, x, top + 28 * u, 20 * u, k.text, 600);
    p.say(std::to_string(scene.total), left + wide - pad, top + 28 * u, text, k.accent, 600, 2);
    const float column = (inner - between * static_cast<float>(l.columns - 1)) / static_cast<float>(l.columns), first = top + 50 * u + row / 2;
    for (int i = 0; i < cells; ++i) {
        const float cx = x + static_cast<float>(i / high) * (column + between), cy = first + static_cast<float>(i % high) * row;
        if (i == static_cast<int>(l.rows.size())) {
            for (const float d : {-7.f, 0.f, 7.f}) p.disc(cx + mark / 2 + d * u, cy, 2.2f * u, k.dim);
            p.say(words.kinds + ": " + std::to_string(l.more), cx + mark + 10 * u, cy, text, k.soft);
            p.say(std::to_string(l.morePlaces), cx + column, cy, text, k.dim, 400, 2);
            break;
        }
        const LegendRow& r = l.rows[static_cast<size_t>(i)];
        const Group& g = town.groups[static_cast<size_t>(r.group)];
        p.disc(cx + mark / 2, cy, mark / 2, plateOf(g.colour));
        p.symbol(g.icon, cx + mark / 2, cy, mark * 0.60f, inkOn(g.colour));
        sayName(p, g.word, cx + mark + 10 * u, cy, text, 15.5f * u, column - mark - 24 * u - number, k.soft);
        p.say(std::to_string(r.count), cx + column, cy, text, k.dim, 400, 2);
    }
    if (foot > 0) {
        float y = top + 50 * u + static_cast<float>(high) * row + 7 * u;
        p.c.rect(x / p.wide, y / h, inner / p.wide, std::max(1.f, 1.5f * u) / h, k.line);
        y += 21 * u;
        if (door) {
            const float r = 8 * u;
            p.disc(x + mark / 2, y, r + 4 * u, k.accent), p.disc(x + mark / 2, y, r + 1.2f * u, k.panel | 0xFF), p.door(x + mark / 2, y, 11 * u, k.accent, k.panel | 0xFF);
            p.say(words.inside, x + mark + 10 * u, y, text, k.accent);
            p.say(std::to_string(scene.inside), left + wide - pad, y, text, k.accent, 400, 2);
            y += 31 * u;
        }
        if (dots) p.disc(x + mark / 2, y, 4.2f * u, k.dim), p.say(words.dots, x + mark + 10 * u, y, text, k.dim);
    }
    return box;
}

inline float kindRoom(const ml::Taken& b, float u, float number) { return b.right - b.left - (25 + 18 + 8 + 10) * u - number; }  // for the name, between its symbol and how many there are
// Our list of the kinds. COUNTS: how many of each are in the picture, by the word of the kind. AT: the item under the pointer, -1 none.
inline void drawList(const KindList& l, const ListState& state, const std::vector<Near>& places, const std::vector<Group>& groups, const std::map<std::string, int>& counts, const Choice& c, int at, float px, float py, const Words& words, const Colours& k, float w, float h) {
    if (l.items.empty()) return;
    const drawing::Pen p(w, h);
    const float u = p.u, text = 19 * u;
    const auto box = [&](const ml::Taken& b, float radius, uint32_t rgba) { p.box(b.left, b.top, b.right - b.left, b.bottom - b.top, radius, rgba); };
    box({l.box.left - 1.5f * u, l.box.top - 1.5f * u, l.box.right + 1.5f * u, l.box.bottom + 1.5f * u}, 15.5f * u, k.line);
    box(l.box, 14 * u, k.panel | 0xFF);  // solid: the game's own list lies under it
    const float in = l.box.left + 14 * u;
    if (state.game) {
        const ml::Taken& b = l.box;
        if (at == 0) box(b, 14 * u, k.accent);
        const std::string s = vhfont::cut(words.ours, text, b.right - b.left - 12 * u);
        p.say(s, (b.left + b.right - vhfont::width(s, text)) / 2, (b.top + b.bottom) / 2, text, at == 0 ? k.onAccent : k.text, 600);
        if (at == 0) p.disc(px, py, 7 * u, 0x0A1014FF), p.disc(px, py, 5 * u, k.onAccent);
        return;
    }
    const std::string sheet = l.pages > 1 ? std::to_string(l.page + 1) + " / " + std::to_string(l.pages) : "";
    sayName(p, state.kind >= 0 ? groups[static_cast<size_t>(state.kind)].word : words.list, in, l.box.top + 30 * u, 25 * u, 18 * u, 340 * u, k.text, 700);
    p.say(sheet, l.box.right - 14 * u, l.box.top + 30 * u, text, k.dim, 400, 2);
    p.say(state.kind >= 0 ? words.go : words.hint, in, l.box.top + 66 * u, 17 * u, k.dim);
    for (size_t i = 0; i < l.items.size(); ++i) {
        const ListItem& it = l.items[i];
        const ml::Taken& b = it.box;
        const bool on = static_cast<int>(i) == at;
        const float y = (b.top + b.bottom) / 2;
        if (it.what == ListItem::KIND) {
            const Group& g = groups[static_cast<size_t>(it.group)];
            const bool gone = c.hides(g.kind);
            const float share = gone ? 0.35f : 1.f, mark = 25 * u;
            if (on) box(b, 8 * u, k.line);
            p.disc(b.left + 6 * u + mark / 2, y, mark / 2, drawing::faded(plateOf(g.colour), share));
            p.symbol(g.icon, b.left + 6 * u + mark / 2, y, mark * 0.60f, drawing::faded(inkOn(g.colour), share));
            const auto n = counts.find(g.word);
            const std::string many = n == counts.end() || gone ? "" : std::to_string(n->second);
            sayName(p, g.word, b.left + mark + 18 * u, y, text, 16 * u, kindRoom(b, u, vhfont::width(many, 17 * u)), gone ? k.dim : on ? k.text : k.soft);
            p.say(many, b.right - 8 * u, y, 17 * u, k.dim, 400, 2);
        } else if (it.what == ListItem::PLACE) {
            const Near& one = places[static_cast<size_t>(it.group)];
            const std::string metres = awayText(one.away);
            if (on) box(b, 8 * u, k.line);
            if (one.inside) p.door(b.left + 14 * u, y, 15 * u, k.accent, k.panel | 0xFF);
            p.say(vhfont::cut(one.name, text, b.right - b.left - 48 * u - vhfont::width(metres, 17 * u)), b.left + 30 * u, y, text, on ? k.text : k.soft);
            p.say(metres, b.right - 8 * u, y, 17 * u, k.dim, 400, 2);
        } else if (it.what == ListItem::OPEN) {
            if (on) box(b, 8 * u, k.accent);
            p.say(">", (b.left + b.right - vhfont::width(">", text)) / 2, y, text, on ? k.onAccent : k.dim, 600);
        } else if (it.what == ListItem::ONLY) {
            const bool beside = at >= 0 && (l.items[static_cast<size_t>(at)].what == ListItem::KIND || l.items[static_cast<size_t>(at)].what == ListItem::OPEN || on) && l.items[static_cast<size_t>(at)].group == it.group;
            if (on) box(b, 8 * u, k.accent);
            if (beside) p.say(vhfont::cut(words.only, 17 * u, b.right - b.left - 8 * u), (b.left + b.right - vhfont::width(words.only, 17 * u)) / 2, y, 17 * u, on ? k.onAccent : k.accent, 600);
        } else {
            const bool lit = it.what == ListItem::INSIDE && c.insideOnly;
            box(b, 10 * u, lit ? k.accent : k.line);
            if (on && !lit) box({b.left + 2 * u, b.top + 2 * u, b.right - 2 * u, b.bottom - 2 * u}, 8 * u, k.panel | 0xFF);
            const std::string& s = it.what == ListItem::ALL ? words.all : it.what == ListItem::NONE ? words.none : it.what == ListItem::UP ? words.up : it.what == ListItem::GAME ? words.game : words.walkIn;
            const std::string say = it.what == ListItem::BACK ? "<" : it.what == ListItem::NEXT ? ">" : vhfont::cut(s, text, b.right - b.left - 10 * u);
            p.say(say, (b.left + b.right - vhfont::width(say, text)) / 2, y, text, lit ? k.onAccent : k.text, 600);
        }
    }
    if (within(l.box, px, py)) p.disc(px, py, 7 * u, 0x0A1014FF), p.disc(px, py, 5 * u, k.accent);  // the game's ring is under the list
}

// The card at the place the pointer is on. It keeps clear of the place and the game's ring round the pointer, of what the game shows and of the
// legend, and it stands still while the pointer moves a little.
inline ml::Taken drawCard(const Town& town, const Scene& scene, int pointed, const std::vector<ml::Taken>& taken, const Words& words, const Colours& k, float w, float h) {
    if (pointed < 0 || pointed >= static_cast<int>(scene.shown.size())) return {};
    const drawing::Pen p(w, h);
    const Shown& s = scene.shown[static_cast<size_t>(pointed)];
    const Spot& spot = town.spots[static_cast<size_t>(s.spot)];
    const float x = s.x, y = s.y, u = p.u, pad = 16 * u, big = 25 * u, usual = 20 * u, most = 430 * u;
    const int more = hiddenNear(scene, s, h);
    const std::string more_ = words.here + ": " + std::to_string(more);
    const auto fits = [&](const std::string& t, float size) { return vhfont::width(t, size); };
    std::vector<std::string> name = vhfit::wrapWords(spot.is.name, most, [&](const std::string& t) { return fits(t, big) * 1.05f; });
    if (name.size() > 2) name.resize(2), name[1] = vhfont::cutOpen(name[1], big, most);
    std::vector<std::string> note;
    if (!spot.is.note.empty()) note = vhfit::wrapWords(spot.is.note, most, [&](const std::string& t) { return fits(t, usual); });
    if (note.size() > 2) note.resize(2), note[1] = vhfont::cutOpen(note[1], usual, most);
    const std::string kind = town.groups[static_cast<size_t>(spot.group)].word;
    const bool says = !kind.empty() && kind != spot.is.name;
    float inner = 0;
    for (const auto& line : name) inner = std::max(inner, fits(line, big) * 1.05f);
    for (const auto& line : note) inner = std::max(inner, fits(line, usual));
    if (says) inner = std::max(inner, std::min(most, fits(kind, usual)));
    if (spot.is.inside) inner = std::max(inner, fits(words.inside, usual) + 24 * u);
    if (more) inner = std::max(inner, std::min(most, fits(more_, usual)));
    const float line = 28 * u;
    const float wide = inner + 2 * pad, tall = 2 * 12 * u + static_cast<float>(name.size()) * 32 * u + static_cast<float>(note.size() + says + spot.is.inside + (more > 0)) * line;
    // beside it first, then over and under it; the first place that is free
    const float clear = std::max(54 * u, s.size / 2 + 20 * u), edge = 14 * u;
    const float at[6][2] = {{x + clear, y - tall / 2}, {x - clear - wide, y - tall / 2}, {x - wide / 2, y - clear - tall}, {x - wide / 2, y + clear}, {x + clear, y + clear}, {x - clear - wide, y + clear}};
    float left = 0, top = 0, best = -1e9f;
    for (const auto& a : at) {
        const float l = std::clamp(a[0], edge, std::max(edge, w - edge - wide)), t = std::clamp(a[1], edge, std::max(edge, h - edge - tall));
        const float ring = std::max({l - x, x - l - wide, t - y, y - t - tall}) - 38 * u;  // pushed over the place by the edge of the window: below 0
        const float free = std::min({awayFrom(taken, l, t, l + wide, t + tall), ring, 0.f});
        if (free > best) best = free, left = l, top = t;
    }
    p.box(left + 1 * u, top + 4 * u, wide, tall, 14 * u, 0x00000050);
    p.box(left - 1.5f * u, top - 1.5f * u, wide + 3 * u, tall + 3 * u, 15.5f * u, k.accent);
    p.box(left, top, wide, tall, 14 * u, k.panel | 0xFF);
    float yy = top + 12 * u + 16 * u;
    for (const auto& one : name) p.say(one, left + pad, yy, big, k.text, 700), yy += 32 * u;
    yy -= 2 * u;
    if (says) p.say(vhfont::cut(kind, usual, most), left + pad, yy, usual, k.soft), yy += line;
    for (const auto& one : note) p.say(one, left + pad, yy, usual, k.dim), yy += line;
    if (spot.is.inside) p.door(left + pad + 7 * u, yy, 17 * u, k.accent, k.panel | 0xFF), p.say(words.inside, left + pad + 24 * u, yy, usual, k.accent, 600), yy += line;
    if (more) p.say(vhfont::cut(more_, usual, most), left + pad, yy, usual, k.dim);
    return {left, top, left + wide, top + tall};
}

}  // namespace vhmapplaces
