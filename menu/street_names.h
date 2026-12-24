// Street names (2026-12-22): the road you are on, the crossing one and the part of town. No game calls in here, so the tests
// use it as it is; the widget (hud_widgets.inc) and vh.street (menu/lua/) share it.
//
// PATHFIND::GET_STREET_NAME_AT_COORD (0x4B3E1B3FD14BEF8D) writes two 32-bit codes: the road and, at a junction, the crossing
// one; off the road both are 0, and at a junction it may give only the crossing. A code is the joaat of the road's key in the
// game's own list, not a text label, so the game's text lookup does not know it; the table with all 409 roads is in
// street_data.h. It was tested in the game.
// The game has no native for the name of an area. That comes from the borders of the towns and districts in region_data.h.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <set>
#include <string>

#include "region_data.h"
#include "street_data.h"

namespace vhstreet {
constexpr uint64_t kNative = 0x4B3E1B3FD14BEF8Dull;

inline const char* roadName(uint32_t code) {  // nullptr: not in the table
    const Road* end = std::end(kRoads);
    const Road* r = std::lower_bound(std::begin(kRoads), end, code, [](const Road& a, uint32_t c) { return a.code < c; });
    return r != end && r->code == code ? r->name : nullptr;
}
// The place whose borders go around a spot (an odd number of them: a lake in a town is a hole), an index into kPlaces; -1: none.
inline int placeAround(float x, float y) {
    if (!std::isfinite(x) || !std::isfinite(y)) return -1;
    bool odd[std::size(kPlaces)] = {};
    for (const Border& b : kBorders) {
        if (x < b.x0 || x > b.x1 || y < b.y0 || y > b.y1) continue;
        const Corner* c = kCorners + b.first;
        bool inside = false;
        for (int i = 0, last = b.count - 1; i < b.count; last = i++) {
            const double ax = c[last].x, ay = c[last].y, bx = c[i].x, by = c[i].y;
            if ((ay > y) != (by > y) && x < ax + (y - ay) * (bx - ax) / (by - ay)) inside = !inside;
        }
        if (inside) odd[b.place] = !odd[b.place];
    }
    const bool* found = std::find(std::begin(odd), std::end(odd), true);
    return found == std::end(odd) ? -1 : static_cast<int>(found - odd);
}
// The place a spot belongs to: the one around it, else the one with the nearest border within `most` metres, so that a pier or a
// beach has a name, too. -1 far from everything (the open sea) or without a position.
inline int placeAt(float x, float y, float most = 300.f) {
    const int around = placeAround(x, y);
    if (around >= 0 || !std::isfinite(x) || !std::isfinite(y) || !(most >= 0)) return around;
    double best = static_cast<double>(most) * most;
    int place = -1;
    for (const Border& b : kBorders) {
        const double wide = std::max({b.x0 - static_cast<double>(x), x - static_cast<double>(b.x1), 0.0}), high = std::max({b.y0 - static_cast<double>(y), y - static_cast<double>(b.y1), 0.0});
        if (wide * wide + high * high > best) continue;  // its whole box is farther away
        const Corner* c = kCorners + b.first;
        for (int i = 0, last = b.count - 1; i < b.count; last = i++) {
            const double ax = c[last].x, ay = c[last].y, dx = c[i].x - ax, dy = c[i].y - ay;
            const double t = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.0, 1.0);
            const double ex = ax + t * dx - x, ey = ay + t * dy - y, d = ex * ex + ey * ey;
            if (d < best || (d == best && place < 0)) best = d, place = b.place;
        }
    }
    return place;
}
inline const char* placeName(int place) { return place >= 0 && place < static_cast<int>(std::size(kPlaces)) ? kPlaces[place].name : nullptr; }
inline const char* regionName(int place) { return placeName(place) ? placeName(kPlaces[place].parent) : nullptr; }  // the town or county around it

// What the game gave for a spot, as names. Only a crossing: that is the road then.
struct Answer { const char* street = nullptr; const char* crossing = nullptr; uint32_t unknown = 0; };
inline Answer answer(uint32_t street, uint32_t crossing) {
    Answer a;
    a.street = roadName(street), a.crossing = roadName(crossing);
    a.unknown = street && !a.street ? street : crossing && !a.crossing ? crossing : 0;
    if (!a.street) a.street = a.crossing, a.crossing = nullptr;
    if (a.street && a.crossing && !std::strcmp(a.street, a.crossing)) a.crossing = nullptr;  // a road of several pieces
    return a;
}
// True once for each code the table does not have, for the log; at most 100 in a session.
inline bool newUnknown(uint32_t code) {
    static std::set<uint32_t> told;
    return code && told.size() < 100 && told.insert(code).second;
}

// The line on the screen, fed about twice a second. A new road has to be there twice before it counts, so a junction or a
// bridge does not make the line jump; without a road the last one stays for four seconds; the area works the same way.
struct Line {
    const char* street = nullptr;
    const char* crossing = nullptr;
    int place = -1;
    uint64_t changed = 0;  // when the road or the area last changed, 0: never

    void feed(uint64_t now, Answer a, int at) {
        if (street && a.street && std::strcmp(a.street, street)) {
            // At a junction the game may name only the other road, or swap the two: that is the crossing until it was so twice.
            if (nextStreet && !std::strcmp(nextStreet, a.street)) set(a, now);
            else nextStreet = a.street, crossing = a.street;
        } else if (a.street) set(a, now);
        else if (street && now - seen > 4000) street = crossing = nullptr, nextStreet = nullptr;
        if (a.street) seen = now;
        if (at == place) nextPlace = at;
        else if (place < 0 || at == nextPlace) {
            place = nextPlace = at;
            if (at >= 0) changed = now;
        } else nextPlace = at;
    }
    bool any() const { return street || place >= 0; }
    std::string top() const {  // the larger line; the area alone where there is no road
        if (!street) return placeName(place) ? placeName(place) : "";
        return crossing ? std::string(street) + "  /  " + crossing : street;
    }
    std::string below() const {
        const char *area = street ? placeName(place) : nullptr, *region = regionName(place);
        if (!area) return region ? region : "";
        return region ? std::string(area) + ", " + region : area;
    }

private:
    const char* nextStreet = nullptr;
    int nextPlace = -1;
    uint64_t seen = 0;
    void set(const Answer& a, uint64_t now) {
        if (!street || std::strcmp(street, a.street)) changed = now;
        street = a.street, crossing = a.crossing, nextStreet = nullptr;
    }
};
}  // namespace vhstreet
