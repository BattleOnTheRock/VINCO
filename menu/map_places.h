// Places of the mods on the map of the pause menu (vh.map_places, docs/map-places.md): which of them are shown for one view of the map, as a
// symbol or as a dot, which one the map's pointer is on, and what the legend says. No Windows, no game, no drawing in here:
// map_places_draw.h draws, map_names.inc runs it. Tested by tests/mapplacestest.cpp.
//
// How many are shown depends on the zoom alone. Each place knows from the start how much room it has: `apart` is the largest distance in metres
// at which it still keeps clear of everything more important than itself. It is a symbol as long as that is more than a symbol needs on the
// screen, below that a dot, below that nothing. So nothing jumps while the map is moved, and zooming in only ever adds.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "map_labels.h"

namespace vhmapplaces {
namespace ml = vhmaplabels;

inline constexpr size_t kMost = 12000;  // of all mods together

// As a mod gives it. icon: its place in vhplace::kIcons, colour: in vhmarker::kColours.
struct Place {
    std::string name, group, note;
    float x = 0, y = 0;
    int icon = 0, colour = 0;
    bool inside = false;  // you can walk in
    std::string kind;     // the group before it was translated: what the player's choice is kept by
};
struct Group {
    std::string word;
    int icon = 0, colour = 0, size = 0;  // of its first place; how many there are in all
    std::string kind;
};
struct Spot {
    Place is;
    int group = 0;
    float apart = 0;
};
struct Town {
    std::vector<Spot> spots;  // the most important first
    std::vector<Group> groups;  // in the order the mods gave them
};

// Rare kinds come first: the one hospital of a district before its thirty restaurants. Among those of one kind the ones you can walk into.
inline Town townOf(std::vector<Place> places) {
    Town t;
    if (places.size() > kMost) places.resize(kMost);
    std::unordered_map<std::string, int> known;
    t.spots.reserve(places.size());
    for (Place& p : places) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) continue;
        if (p.name.empty()) p.name = p.group;  // a room nobody gave a name is "Cafe", in the language of the menu
        const auto [it, fresh] = known.try_emplace(p.group, static_cast<int>(t.groups.size()));
        if (fresh) t.groups.push_back({p.group, p.icon, p.colour, 0, p.kind.empty() ? p.group : p.kind});
        ++t.groups[static_cast<size_t>(it->second)].size;
        t.spots.push_back({std::move(p), it->second, 0.f});
    }
    const auto rank = [&t](const Spot& s) { return t.groups[static_cast<size_t>(s.group)].size * (s.is.inside ? 1 : 3); };
    std::stable_sort(t.spots.begin(), t.spots.end(), [&](const Spot& a, const Spot& b) { return rank(a) < rank(b); });
    // From far apart to close together: in every round those join that keep clear of all who are there already.
    std::vector<size_t> rest(t.spots.size()), in;
    for (size_t i = 0; i < rest.size(); ++i) rest[i] = i;
    std::unordered_map<int64_t, std::vector<size_t>> grid;
    for (float gap = 6000.f; gap > 1.5f && !rest.empty(); gap /= 1.18f) {
        const auto cell = [gap](float v) { return static_cast<int64_t>(std::floor(v / gap)); };
        const auto key = [](int64_t x, int64_t y) { return x * 1000003 + y; };
        grid.clear();
        for (const size_t i : in) grid[key(cell(t.spots[i].is.x), cell(t.spots[i].is.y))].push_back(i);
        std::vector<size_t> later;
        for (const size_t i : rest) {
            Spot& s = t.spots[i];
            const int64_t cx = cell(s.is.x), cy = cell(s.is.y);
            bool clear = true;
            for (int64_t y = cy - 1; y <= cy + 1 && clear; ++y)
                for (int64_t x = cx - 1; x <= cx + 1 && clear; ++x)
                    if (const auto it = grid.find(key(x, y)); it != grid.end())
                        for (const size_t o : it->second)
                            if (std::hypot(t.spots[o].is.x - s.is.x, t.spots[o].is.y - s.is.y) < gap) { clear = false; break; }
            if (!clear) { later.push_back(i); continue; }
            s.apart = gap, in.push_back(i), grid[key(cx, cy)].push_back(i);
        }
        rest = std::move(later);
    }
    return t;  // who is still left stands on the same spot as another one: apart stays 0, it is counted and never drawn
}

// How large things are, in pixels of a picture 1080 high, for a zoom of so many metres to such a pixel.
struct Sizes { float symbol, room, dot, dotRoom, names; };  // room: from middle to middle; names: how solid they are, 0 none
inline Sizes sizesAt(float metres) {
    const float away = std::clamp((metres - 1.2f) / 5.f, 0.f, 1.f), out = std::clamp((metres - 6.f) / 14.f, 0.f, 1.f);
    Sizes s;
    s.symbol = 27.f - 5.f * away - 2.f * out;
    s.room = s.symbol * (1.16f + 1.0f * away + 0.8f * out);
    s.dot = 6.2f - 1.4f * away - 0.6f * out;
    s.dotRoom = s.symbol * 0.5f + s.dot * (0.5f + 0.4f * out) + 2.5f;  // clear of the edge of a symbol
    s.names = std::clamp((1.25f - metres) / 0.25f, 0.f, 1.f);
    return s;
}

struct Shown {
    int spot = 0;         // in Town::spots
    float x = 0, y = 0;   // pixels of the window
    float size = 0;       // of the plate or the dot, in those pixels
    float opacity = 1;
    bool dot = false;
    float nameOpacity = 0;  // 0: no name
    ml::Taken name;         // where it stands
};
struct LegendRow { int group = 0, count = 0; };
struct Scene {
    std::vector<Shown> shown;                 // the most important first
    std::vector<std::array<float, 2>> hidden;  // in the picture as well, but there was no room
    std::vector<LegendRow> legend;            // the groups in the picture, in the order of Town::groups
    int total = 0, inside = 0, dots = 0;      // places in the picture; those of them you can walk into; those that are dots
};

struct Asked {
    float w = 0, h = 0;                    // of the window
    std::vector<ml::Taken> taken;          // where the game has something of its own
    const std::vector<ml::Placed>* names = nullptr;  // the names of the map that are drawn: no name of a place over them
};
using Width = std::function<float(const std::string&)>;  // of a name with a height of 1
inline constexpr float kNameHeight = 14.f;              // in pixels of a picture 1080 high
inline std::string nameOnMap(const std::string& s, size_t most = 26) {  // cut between two characters
    size_t at = 0, letters = 0, cut = s.size();
    while (at < s.size()) {
        if (letters == most - 1) cut = at;
        ml::nextChar(s, at), ++letters;
    }
    if (letters <= most) return s;
    std::string out = s.substr(0, cut);
    while (!out.empty() && (out.back() == ' ' || out.back() == ',')) out.pop_back();
    return out + "\xE2\x80\xA6";
}

inline float awayFrom(const std::vector<ml::Taken>& taken, float l, float t, float r, float b) {  // pixels to the nearest of them, below 0 inside
    float least = 1e9f;
    for (const ml::Taken& k : taken) least = std::min(least, std::max({k.left - r, l - k.right, k.top - b, t - k.bottom}));
    return least;
}

inline Scene sceneOf(const Town& town, const ml::View& view, const Asked& asked, const Width& width) {
    Scene out;
    const float w = asked.w, h = asked.h, ui = h / 1080.f, margin = 60.f * ui;
    std::vector<int> counts(town.groups.size());
    for (size_t i = 0; i < town.spots.size(); ++i) {
        const Spot& s = town.spots[i];
        float x, y, ex, ey, nx, ny;
        if (!view.project(s.is.x, s.is.y, w, h, x, y) || x < -margin || y < -margin || x > w + margin || y > h + margin) continue;
        constexpr float kStep = 20.f;  // metres: how the ground lies here, also on a tilted map
        if (!view.project(s.is.x + kStep, s.is.y, w, h, ex, ey) || !view.project(s.is.x, s.is.y + kStep, w, h, nx, ny)) continue;
        // the shorter side of what a square of the ground becomes: there things come closest to each other
        const float a = std::hypot(ex - x, ey - y), b = std::hypot(nx - x, ny - y), area = std::fabs((ex - x) * (ny - y) - (ey - y) * (nx - x));
        if (!(area > 1e-6f)) continue;
        const float metres = kStep * h / 1080.f * std::max(a, b) / area;  // to a pixel of a picture 1080 high
        const bool within = x >= 0 && y >= 0 && x <= w && y <= h;
        const float free = awayFrom(asked.taken, x, y, x, y);
        const bool counts1 = within && free > 0;
        if (counts1) ++counts[static_cast<size_t>(s.group)], ++out.total, out.inside += s.is.inside;
        const Sizes z = sizesAt(metres);
        const float room = s.apart / std::max(metres, 1e-4f);  // what it has, in those pixels
        if (room < z.dotRoom) {
            if (counts1) out.hidden.push_back({x, y});
            continue;
        }
        Shown p;
        p.spot = static_cast<int>(i), p.x = x, p.y = y;
        p.dot = room < z.room;
        p.opacity = p.dot ? std::clamp((room - z.dotRoom) / (z.dotRoom * 0.15f), 0.f, 1.f) : 1.f;
        const float grown = p.dot ? 0.f : std::clamp((room - z.room) / (z.room * 0.14f), 0.f, 1.f);
        p.size = (p.dot ? z.dot : z.dot + (z.symbol - z.dot) * (0.35f + 0.65f * grown)) * ui;
        p.opacity = std::min(p.opacity, std::clamp((free - p.size / 2) / (14.f * ui), 0.f, 1.f));  // gone before it touches what is the game's
        if (p.opacity <= 0) continue;
        if (!p.dot && s.apart > 0 && z.names > 0 && room > z.room * 1.14f) p.nameOpacity = z.names * p.opacity;
        out.dots += p.dot && counts1;
        out.shown.push_back(p);
    }
    for (size_t g = 0; g < counts.size(); ++g) if (counts[g]) out.legend.push_back({static_cast<int>(g), counts[g]});

    // names beside the symbols, where there is room. In the fixed order, so that a name does not jump while the map moves.
    using Box = ml::Taken;
    std::vector<Box> boxes;
    std::unordered_map<int64_t, std::vector<size_t>> grid;
    const float cell = 120.f * ui;
    const auto over = [&](const Box& k, const std::function<bool(size_t)>& f) {
        for (int y = static_cast<int>(std::floor(k.top / cell)); y <= static_cast<int>(std::floor(k.bottom / cell)); ++y)
            for (int x = static_cast<int>(std::floor(k.left / cell)); x <= static_cast<int>(std::floor(k.right / cell)); ++x)
                if (f(static_cast<size_t>(static_cast<int64_t>(y + 4096) * 65536 + x + 4096))) return true;
        return false;
    };
    const auto put = [&](const Box& k) {
        const size_t n = boxes.size();
        boxes.push_back(k);
        over(k, [&](size_t c) { grid[static_cast<int64_t>(c)].push_back(n); return false; });
    };
    if (std::any_of(out.shown.begin(), out.shown.end(), [](const Shown& s) { return s.nameOpacity > 0; })) {
        for (const Shown& s : out.shown) put({s.x - s.size / 2, s.y - s.size / 2, s.x + s.size / 2, s.y + s.size / 2});
        for (Shown& s : out.shown) {
            if (s.nameOpacity <= 0) continue;
            const float solid = std::exchange(s.nameOpacity, 0.f);
            const float tall = kNameHeight * ui, wide = width(nameOnMap(town.spots[static_cast<size_t>(s.spot)].is.name)) * tall, gap = 4.f * ui, half = tall * 0.6f;
            const float r = s.size / 2;
            const Box tries[3] = {{s.x + r + gap, s.y - half, s.x + r + gap + wide, s.y + half}, {s.x - r - gap - wide, s.y - half, s.x - r - gap, s.y + half},
                                  {s.x - wide / 2, s.y + r + gap * 0.5f, s.x + wide / 2, s.y + r + gap * 0.5f + 2 * half}};
            for (const Box& k : tries) {
                const bool hits = over(k, [&](size_t c) {
                    const auto it = grid.find(static_cast<int64_t>(c));
                    return it != grid.end() && std::any_of(it->second.begin(), it->second.end(), [&](size_t n) {
                        const Box& o = boxes[n];
                        return k.left < o.right && o.left < k.right && k.top < o.bottom && o.top < k.bottom;
                    });
                });
                if (hits) continue;
                const float corner[4][2] = {{k.left, k.top}, {k.right, k.top}, {k.right, k.bottom}, {k.left, k.bottom}};
                if (asked.names && std::any_of(asked.names->begin(), asked.names->end(), [&](const ml::Placed& n) { return !ml::apart(corner, n.corner); })) continue;
                const float free = awayFrom(asked.taken, k.left, k.top, k.right, k.bottom);
                s.name = k, s.nameOpacity = std::min(solid, std::clamp(free / (14.f * ui), 0.f, 1.f));
                put(k);
                break;
            }
        }
    }
    return out;
}

// The legend lies on the map: what comes near its edge fades out instead of being cut off.
inline void keepClear(Scene& scene, const ml::Taken& box, float h) {
    if (!(box.right > box.left)) return;
    const std::vector<ml::Taken> one{box};
    const float soft = 14.f * h / 1080.f;
    for (Shown& s : scene.shown) {
        const float r = s.size / 2;
        s.opacity = std::min(s.opacity, std::clamp(awayFrom(one, s.x - r, s.y - r, s.x + r, s.y + r) / soft, 0.f, 1.f));
        if (s.nameOpacity > 0) s.nameOpacity = std::min({s.nameOpacity, s.opacity, std::clamp(awayFrom(one, s.name.left, s.name.top, s.name.right, s.name.bottom) / soft, 0.f, 1.f)});
    }
}

// The place the pointer is on: the nearest one shown within REACH pixels of a picture 1440 high; a large symbol a little further. -1: none.
inline constexpr float kReach = 24.f;
inline int pointedAt(const Scene& scene, float x, float y, float h) {
    if (!std::isfinite(x) || !std::isfinite(y)) return -1;
    const float u = h / 1440.f;
    int best = -1;
    float closest = 1e9f;
    for (size_t i = 0; i < scene.shown.size(); ++i) {
        const Shown& s = scene.shown[i];
        const float d = std::hypot(s.x - x, s.y - y);
        if (s.opacity < 0.3f || d > std::max(kReach * u, s.size / 2 + 4.f * u) || d >= closest) continue;
        closest = d, best = static_cast<int>(i);
    }
    return best;
}
inline int hiddenNear(const Scene& scene, const Shown& at, float h) {  // how many more stand there and find no room now
    const float reach = std::max(kReach * h / 1440.f * 0.75f, at.size / 2);
    return static_cast<int>(std::count_if(scene.hidden.begin(), scene.hidden.end(), [&](const std::array<float, 2>& p) { return std::hypot(p[0] - at.x, p[1] - at.y) <= reach; }));
}

// The rows of the legend: all groups when there is room for them, else the most frequent ones and how many are left out. The order stays that of
// the groups, so that rows do not change places while the map moves.
struct Legend {
    std::vector<LegendRow> rows;
    int columns = 1, more = 0, morePlaces = 0;  // more: groups that found no row, and their places
};
inline constexpr int kColumn = 9;
inline Legend legendOf(const Scene& scene, int column = kColumn) {
    Legend l;
    l.rows = scene.legend;
    const size_t most = static_cast<size_t>(column) * 2;
    if (l.rows.size() > most) {
        std::vector<LegendRow> by = l.rows;
        std::stable_sort(by.begin(), by.end(), [](const LegendRow& a, const LegendRow& b) { return a.count > b.count; });
        std::vector<int> keep;
        for (size_t i = 0; i < by.size(); ++i) {
            if (i < most - 1) keep.push_back(by[i].group);
            else ++l.more, l.morePlaces += by[i].count;
        }
        l.rows.erase(std::remove_if(l.rows.begin(), l.rows.end(), [&](const LegendRow& r) { return std::find(keep.begin(), keep.end(), r.group) == keep.end(); }), l.rows.end());
    }
    l.columns = l.rows.size() + (l.more ? 1 : 0) > static_cast<size_t>(column) ? 2 : 1;
    return l;
}

// ---- our list of the kinds, at the left where the game has its own list: it lies over that one, solid, and takes the clicks on itself
struct Choice {  // what the player wants to see
    std::vector<std::string> hidden;  // kinds, in English, sorted
    bool insideOnly = false;
    bool hides(const std::string& kind) const { return std::binary_search(hidden.begin(), hidden.end(), kind); }
    void turn(const std::string& kind) {
        const auto at = std::lower_bound(hidden.begin(), hidden.end(), kind);
        if (at != hidden.end() && *at == kind) hidden.erase(at);
        else hidden.insert(at, kind);
    }
    bool shows(const Place& p) const { return !hides(p.kind.empty() ? p.group : p.kind) && (!insideOnly || p.inside); }
    bool operator==(const Choice& o) const { return hidden == o.hidden && insideOnly == o.insideOnly; }
};
// The places that are left, so that each has the room of those that are gone: a kind that is shown alone is not a cloud of dots.
inline std::vector<Place> chosen(const std::vector<Place>& all, const Choice& c) {
    std::vector<Place> out;
    std::copy_if(all.begin(), all.end(), std::back_inserter(out), [&](const Place& p) { return c.shows(p); });
    return out;
}
struct ListItem {
    enum What { KIND, ONLY, OPEN, PLACE, UP, ALL, NONE, INSIDE, BACK, NEXT, GAME } what = KIND;  // ONLY: this kind and no other; OPEN: its places; UP: back to the kinds; GAME: the game's own list, and back
    int group = 0;  // PLACE: which of the places
    ml::Taken box;
};
struct ListState { int page = 0, kind = -1; bool game = false; };  // kind: whose places are listed, -1 the kinds; game: the game's own list is there, ours is a small tab
struct KindList {
    ml::Taken box, clear;  // clear: no symbols here. The game's list is wider when a kind is open in it
    std::vector<ListItem> items;
    int page = 0, pages = 1;
};
inline KindList listOf(const std::vector<Group>& groups, const ListState& state, float h, int places = 0) {
    KindList l;
    if (groups.empty()) return l;
    if (state.game) {
        const float u = h / 1440.f;
        l.box = {12 * u, 846 * u, 172 * u, 892 * u}, l.clear = {0, 60 * u, 735 * u, h};
        l.items.push_back({ListItem::GAME, 0, l.box});
        return l;
    }
    const bool one = state.kind >= 0;
    const float u = h / 1440.f, left = 12 * u, wide = 470 * u, top = 128 * u, bottom = h - 24 * u, row = 34 * u, first = top + 158 * u, foot = bottom - 58 * u;
    l.box = l.clear = {left, top, left + wide, bottom};
    const int fit = std::max(1, static_cast<int>((foot - first) / row)), n = one ? places : static_cast<int>(groups.size());
    l.pages = std::max(1, (n + fit - 1) / fit), l.page = std::clamp(state.page, 0, l.pages - 1);
    const float in = left + 14 * u, out = left + wide - 14 * u, third = (out - in - 16 * u) / 3;
    if (one) l.items.push_back({ListItem::UP, 0, {in, top + 94 * u, out, top + 136 * u}});
    for (int i = 0; i < 3 && !one; ++i) {
        static constexpr ListItem::What kTop[3] = {ListItem::ALL, ListItem::NONE, ListItem::INSIDE};
        const float x = in + static_cast<float>(i) * (third + 8 * u);
        l.items.push_back({kTop[i], 0, {x, top + 94 * u, x + third, top + 136 * u}});
    }
    for (int i = l.page * fit; i < std::min(n, (l.page + 1) * fit); ++i) {
        const float y = first + static_cast<float>(i - l.page * fit) * row;
        if (one) {
            l.items.push_back({ListItem::PLACE, i, {in, y, out, y + row}});
            continue;
        }
        l.items.push_back({ListItem::KIND, i, {in, y, out - 112 * u, y + row}});
        l.items.push_back({ListItem::ONLY, i, {out - 112 * u, y, out - 40 * u, y + row}});
        l.items.push_back({ListItem::OPEN, i, {out - 40 * u, y, out, y + row}});
    }
    l.items.push_back({ListItem::GAME, 0, {in + 70 * u, bottom - 50 * u, out - 70 * u, bottom - 10 * u}});
    if (l.pages > 1) {
        l.items.push_back({ListItem::BACK, 0, {in, bottom - 50 * u, in + 60 * u, bottom - 10 * u}});
        l.items.push_back({ListItem::NEXT, 0, {out - 60 * u, bottom - 50 * u, out, bottom - 10 * u}});
    }
    return l;
}
inline bool within(const ml::Taken& b, float x, float y) { return x >= b.left && x < b.right && y >= b.top && y < b.bottom; }
inline int itemAt(const KindList& l, float x, float y) {
    for (size_t i = 0; i < l.items.size(); ++i) if (within(l.items[i].box, x, y)) return static_cast<int>(i);
    return -1;
}
// A click on ITEM. True: other places are to be seen.
inline bool clicked(const ListItem& item, const std::vector<Group>& groups, Choice& c, ListState& state) {
    int& page = state.page;
    const Choice was = c;
    const auto all = [&](int but) {
        c.hidden.clear();
        for (size_t i = 0; i < groups.size(); ++i) if (static_cast<int>(i) != but) c.hidden.push_back(groups[i].kind);
        std::sort(c.hidden.begin(), c.hidden.end());
    };
    switch (item.what) {
        case ListItem::KIND: c.turn(groups[static_cast<size_t>(item.group)].kind); break;
        case ListItem::ONLY: all(item.group); break;
        case ListItem::OPEN:  // a kind whose places are listed is to be seen as well
            state = {0, item.group, false};
            if (c.hides(groups[static_cast<size_t>(item.group)].kind)) c.turn(groups[static_cast<size_t>(item.group)].kind);
            break;
        case ListItem::PLACE: break;  // the map goes there: map_places.inc
        case ListItem::UP: state = {}; break;
        case ListItem::GAME: state.game = !state.game; break;
        case ListItem::ALL: c = {}; break;
        case ListItem::NONE: all(-1); break;
        case ListItem::INSIDE: c.insideOnly = !c.insideOnly; break;
        case ListItem::BACK: page = std::max(0, page - 1); break;
        case ListItem::NEXT: ++page; break;  // listOf keeps it within
    }
    return !(c == was);
}

// The places of one kind, the nearest to the player first.
struct Near { std::string name; float x = 0, y = 0, away = 0; bool inside = false; };
inline std::vector<Near> placesOf(const std::vector<Place>& all, const std::string& kind, bool insideOnly, float x, float y) {
    std::vector<Near> out;
    for (const Place& p : all)
        if ((p.kind.empty() ? p.group : p.kind) == kind && (p.inside || !insideOnly)) out.push_back({p.name.empty() ? p.group : p.name, p.x, p.y, std::hypot(p.x - x, p.y - y), p.inside});
    std::stable_sort(out.begin(), out.end(), [](const Near& a, const Near& b) { return a.away < b.away; });
    return out;
}
inline std::string awayText(float metres) {
    char b[32];
    if (metres < 1000) std::snprintf(b, sizeof b, "%.0f m", metres);
    else std::snprintf(b, sizeof b, "%.1f km", metres / 1000);
    return b;
}

}  // namespace vhmapplaces
