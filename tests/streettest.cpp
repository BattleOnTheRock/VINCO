// Street names without the game (menu/street_names.h, street_data.h, region_data.h): the tables hold together, places known from elsewhere
// come out right, and the line neither flickers at a junction nor keeps a road that is long gone.
#include <cstdio>

#include "../menu/street_names.h"
#include "support/name_hash.h"

using namespace vhstreet;
static int g_bad = 0, g_done = 0;
static void check(bool ok, const char* what) {
    ++g_done;
    if (!ok) ++g_bad, printf("FAIL: %s\n", what);
}
static bool same(const char* a, const char* b) { return a && b ? !std::strcmp(a, b) : a == b; }

int main() {
    // ---- the tables
    bool sorted = true, words = true, tree = true, names = true, borders = true, whole = true;
    for (size_t i = 0; i < std::size(kRoads); ++i) {
        sorted = sorted && (!i || kRoads[i - 1].code < kRoads[i].code);
        words = words && kRoads[i].name[0] && std::strlen(kRoads[i].name) < 40 && roadName(kRoads[i].code) == kRoads[i].name;
    }
    const int places = static_cast<int>(std::size(kPlaces));
    for (int i = 0; i < places; ++i) {
        int up = i, steps = 0;
        while (up >= 0 && steps < 6) up = kPlaces[up].parent, ++steps;
        tree = tree && up == -1 && steps <= 4 && kPlaces[i].parent < places;
        names = names && (!i || std::strcmp(kPlaces[i - 1].name, kPlaces[i].name) < 0) && std::strlen(kPlaces[i].name) < 40;
    }
    size_t next = 0;
    std::set<int> bordered;
    for (const Border& b : kBorders) {
        whole = whole && b.first == next && b.count >= 3 && b.first + b.count <= std::size(kCorners);
        if (!whole) break;
        next += b.count, bordered.insert(b.place);
        int x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768;
        for (int i = 0; i < b.count; ++i) {
            const Corner &c = kCorners[b.first + i], &d = kCorners[b.first + (i + 1) % b.count];
            x0 = std::min<int>(x0, c.x), x1 = std::max<int>(x1, c.x), y0 = std::min<int>(y0, c.y), y1 = std::max<int>(y1, c.y);
            borders = borders && (c.x != d.x || c.y != d.y);  // an edge without a length would divide by zero
        }
        borders = borders && b.place < places && x0 == b.x0 && x1 == b.x1 && y0 == b.y0 && y1 == b.y1;
    }
    check(std::size(kRoads) == 409 && sorted && words, "409 roads, sorted by code, each found again");
    check(places == 113 && tree && names, "113 places, sorted by name, in places without a circle, at most three steps up");
    check(std::size(kBorders) == 109 && std::size(kCorners) == 3096 && whole && next == std::size(kCorners), "109 borders share out all the corners");
    check(borders, "each border belongs to a place that is there and fits its box");
    // The one pair both sources publish: joaat of the road's key in the game's list is the code of Shore Drive.
    check(same(roadName(vtest::nameHash("CustomEntity19_2030")), "Shore Dr"), "the code of a road is the joaat of its key");
    check(!roadName(0) && !roadName(0xFFFFFFFFu) && !roadName(1), "a code that is not there has no name");
    // ---- parts of town
    const auto at = [](float x, float y, const char* area, const char* region) {
        const int p = placeAt(x, y);
        const bool ok = same(placeName(p), area) && same(regionName(p), region);
        if (!ok) printf("  %.0f %.0f: %s, %s\n", x, y, placeName(p) ? placeName(p) : "-", regionName(p) ? regionName(p) : "-");
        return ok;
    };
    check(at(-2762.f, -3392.f, "Hamlet", "Vice-Dale County"), "Hamlet");
    check(at(-6330.f, 4108.f, "Port Gellhorn", "Kelly County"), "Port Gellhorn");
    check(at(-2372.f, -6130.f, "Key Lento", "Mariana County"), "Key Lento");
    check(at(1804.f, 725.f, "Ocean Beach", "Vice Beach"), "Ocean Beach");
    check(at(-2780.f, 950.f, "Tisha-Wocka", "Balsero"), "a quarter");
    const int quarter = placeAt(-2780.f, 950.f), town = quarter >= 0 ? kPlaces[quarter].parent : -1, city = town >= 0 ? kPlaces[town].parent : -1;
    check(same(regionName(town), "Vice City") && same(regionName(city), "Vice-Dale County"), "a quarter: three steps up to the county");
    check(at(780.f, 520.f, "Starfish Island", "Vice Beach"), "an island with a border of its own");
    check(at(-1950.f, 4910.f, "Lake Leonida", "Leonard County"), "a lake in two counties: the one with more of it");
    check(at(-2670.f, -740.f, "Vice City International Airport", "Vice-Dale County"), "the longest name");
    check(at(-9240.f, 510.f, "Belpoint", "Mariana County") && placeAround(-9240.f, 510.f) == -1, "161 m outside of a border: the place still counts");
    check(placeAt(-9240.f, 510.f, 150.f) == -1 && placeAt(-9240.f, 510.f, 0.f) == -1 && placeAt(-9240.f, 510.f, -1.f) == -1, "not when that is farther than asked for");
    check(placeAt(-9500.f, 510.f) == -1 && same(placeName(placeAt(-9500.f, 510.f, 430.f)), "Belpoint"), "420 m outside: none");
    // Each spot counts for one place only, and where a box alone would say yes the border decides.
    int spots = 0, twice = 0, differ = 0;
    for (int y = -8200; y <= 9700; y += 97)
        for (int x = -9800; x <= 2600; x += 97) {
            const float fx = static_cast<float>(x) + 0.5f, fy = static_cast<float>(y) + 0.25f;
            std::set<int> in;
            for (const Border& b : kBorders) {  // the plain rule: how often a ray to the east crosses the border
                bool odd = false;
                for (int i = 0; i < b.count; ++i) {
                    const Corner &c = kCorners[b.first + i], &d = kCorners[b.first + (i + 1) % b.count];
                    if ((c.y > fy) != (d.y > fy) && fx < c.x + (static_cast<double>(fy) - c.y) * (d.x - c.x) / (d.y - c.y)) odd = !odd;
                }
                if (odd && !in.insert(b.place).second) in.erase(b.place);
            }
            spots += !in.empty(), twice += in.size() > 1;
            const int is = placeAround(fx, fy);
            differ += is != (in.empty() ? -1 : *in.begin()) || (is >= 0 && placeAt(fx, fy) != is);
        }
    check(spots > 10000 && !twice, "places do not overlap");
    check(!differ, "the box around a border changes no answer");
    check(placeAround(20000.f, 20000.f) == -1 && placeAround(0.f, NAN) == -1 && placeAt(0.f, INFINITY) == -1, "no place far out or without a position");
    check(placeAt(20000.f, 20000.f) == -1 && placeAt(NAN, 0.f) == -1 && !placeName(-1) && !regionName(-1) && !placeName(places), "the open sea and no position have no name");
    // ---- an answer of the game
    const uint32_t A = kRoads[0].code, B = kRoads[1].code;
    const char *a = kRoads[0].name, *b = kRoads[1].name;
    check(same(answer(A, B).street, a) && same(answer(A, B).crossing, b) && !answer(A, B).unknown, "a road and its crossing");
    check(same(answer(0, B).street, b) && !answer(0, B).crossing, "only the crossing: that is the road");
    check(!answer(A, A).crossing && !answer(0, 0).street && !answer(0, 0).unknown, "a road does not cross itself; off the road there is nothing");
    check(answer(1, B).unknown == 1 && same(answer(1, B).street, b) && answer(A, 2).unknown == 2, "a code without a name is told");
    check(newUnknown(77) && !newUnknown(77) && !newUnknown(0) && newUnknown(78), "each unknown code once");
    int told = 0;
    for (uint32_t i = 1000; i < 2000; ++i) told += newUnknown(i);
    check(told == 98, "and at most a hundred");
    // ---- the line, fed every half second
    Line l;
    uint64_t t = 100000;
    const auto feed = [&](uint32_t road, uint32_t crossing, int place) { l.feed(t += 500, answer(road, crossing), place); };
    check(!l.any() && l.top().empty() && l.below().empty() && !l.changed, "nothing at first");
    feed(A, 0, 0);
    check(l.top() == a && l.changed == t, "the first road shows at once");
    const uint64_t first = l.changed;
    feed(0, B, 0);
    check(l.top() == std::string(a) + "  /  " + b && l.changed == first, "at a junction the other road is the crossing");
    feed(A, 0, 0);
    check(l.top() == a && l.changed == first, "and over the junction it is the same road, without a change");
    for (int i = 0; i < 6; ++i) feed(i % 2 ? A : B, i % 2 ? B : A, 0);
    check(l.changed == first && l.street == a, "two roads that swap at a junction do not flicker");
    feed(B, 0, 0), feed(B, 0, 0);
    check(l.top() == b && l.changed == t, "turned off: the new road after a second");
    for (int i = 0; i < 8; ++i) feed(0, 0, 0);
    check(l.top() == b, "a moment without a road keeps the last one");
    feed(0, 0, 0);
    check(!l.street && l.top() == placeName(0) && l.any(), "then the part of town takes its place");
    const uint64_t before = l.changed;
    feed(0, 0, 1), feed(0, 0, 0), feed(0, 0, 1), feed(0, 0, 0);
    check(l.place == 0 && l.changed == before, "along a border the part of town does not flicker");
    feed(0, 0, 1), feed(0, 0, 1);
    check(l.place == 1 && l.changed == t, "a new part of town counts as a change");
    feed(A, 0, 1);
    check(l.below() == std::string(placeName(1)) + ", " + regionName(1), "the second line: the part of town and what it lies in");
    feed(0, 0, -1), feed(0, 0, -1);
    check(l.place == -1 && l.below().empty(), "out at sea there is none");
    printf(g_bad ? "streettest: %d FAILED of %d\n" : "streettest: PASS, %d failed of %d\n", g_bad, g_done);
    return g_bad ? 1 : 0;
}
