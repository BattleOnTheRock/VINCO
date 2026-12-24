// The tables that tools/make_lists.py, make_clothes_words.py and gen_interior_sets.py write, and the goals: do they compile where the
// menu includes them, and do they keep what the code that reads them counts on (sorted for a search by halves, names once).
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <set>
#include <string>

#include "../menu/clothes_words.h"
#include "../menu/interior_sets_data.h"
#include "../menu/travel_goals.h"
#include "../menu/weaponlist.h"
#include "support/check.h"
#include "support/name_hash.h"

namespace vhup {
#include "../menu/landmarks.h"
#include "../menu/mission_starts.h"
}  // namespace vhup

template <class List, class Key>
static bool rising(const List& list, Key key) {  // strictly: sorted, and nothing twice
    return std::adjacent_find(std::begin(list), std::end(list), [&](const auto& a, const auto& b) { return !(key(a) < key(b)); }) == std::end(list);
}
static bool onTheMap(float x, float y, float z) { return x > -12000 && x < 6000 && y > -11000 && y < 12000 && z > -100 && z < 700; }

int main() {
    // ---- TRAVEL > Landmarks
    std::set<std::string> names;
    int places = 0;
    bool good = true;
    for (const auto& g : vhup::kLandmarkGroups) {
        good = good && g.title && *g.title && g.count > 0;
        for (int i = 0; i < g.count; ++i, ++places) {
            const auto& p = g.places[i];
            good = good && onTheMap(p.x, p.y, p.z);
            if (!names.insert(p.name).second) printf("  twice: %s\n", p.name);
        }
    }
    check("landmarks: four groups, 178 places on the map", std::size(vhup::kLandmarkGroups) == 4 && places == 178 && good);
    for (const auto& p : vhup::kMissionStarts) {
        good = good && onTheMap(p.x, p.y, p.z);
        if (!names.insert(p.name).second) printf("  twice: %s\n", p.name);
    }
    check("mission starts: 149, on the map", std::size(vhup::kMissionStarts) == 149 && good);
    check("no name twice on the page: a pin finds its row by the name", names.size() == 178 + 149);
    // ---- the row "Place"
    std::set<std::string> goals;
    for (const auto& g : kTravelGoals) good = good && onTheMap(g.x, g.y, g.z) && std::strlen(g.name) <= 40 && goals.insert(g.name).second;
    check("35 goals, on the map, each name once", std::size(kTravelGoals) == 35 && good);
    // ---- weapons
    using namespace vinco::arms;
    std::set<uint32_t> keys;
    std::set<std::string> labels, titles;
    std::set<Shelf> shelves;
    good = true;
    bool inOrder = true, noWeapons = true;
    Shelf last = Shelf::pistols;
    for (const Weapon& w : kWeapons) {
        good = good && w.item && w.label && *w.label && keys.insert(w.item).second;
        if (!labels.insert(w.label).second) printf("  twice: %s\n", w.label);
        inOrder = inOrder && last <= w.shelf && static_cast<size_t>(w.shelf) < std::size(kShelfTitles);
        last = w.shelf, shelves.insert(w.shelf);
        noWeapons = noWeapons && (w.handout == Handout::always || w.handout == Handout::single || w.shelf == Shelf::sports || w.shelf == Shelf::tools) &&
                    (w.handout != Handout::always || (w.shelf != Shelf::sports && w.shelf != Shelf::tools));
    }
    for (const char* title : kShelfTitles) titles.insert(title);
    check("117 weapons, each number once and under one heading", keys.size() == 117 && std::size(kWeapons) == 117 && good);
    check("no label twice on the page: a pin finds its row by it", labels.size() == 117);
    check("no label is a developer's word", std::none_of(labels.begin(), labels.end(), [](const std::string& l) {
              const size_t n = l.size();
              return (n > 3 && l[n - 3] == '0' && std::isdigit(static_cast<unsigned char>(l[n - 2])) && std::isalpha(static_cast<unsigned char>(l[n - 1]))) || l.find("mini") != std::string::npos;
          }));
    check("heading by heading, none empty, none twice", inOrder && shelves.size() == std::size(kShelfTitles) && titles.size() == std::size(kShelfTitles));
    check("no heading for leftovers", !titles.count("Other") && !titles.count("More") && !titles.count("Special"));
    check("tools and sports things are only given when asked for", noWeapons);
    // ---- clothes
    using namespace vhclothes;
    check("clothes: 31 kinds, sorted by type", std::size(kKinds) == 31 && rising(kKinds, [](const Kind& k) { return k.type; }));
    check("clothes: the split type is one of them", std::any_of(std::begin(kKinds), std::end(kKinds), [](const Kind& k) { return k.type == kTops; }));
    check("clothes: 452 tops, sorted, with a title that is there", std::size(kTopKinds) == 452 && rising(kTopKinds, [](const Top& t) { return t.item; }) &&
              std::all_of(std::begin(kTopKinds), std::end(kTopKinds), [](const Top& t) { return t.title < std::size(kTopTitles); }));
    check("clothes: 80 colour words, sorted, small letters", std::size(kColours) == 80 && rising(kColours, [](const Colour& c) { return std::string(c.word); }) &&
              std::all_of(std::begin(kColours), std::end(kColours), [](const Colour& c) { return c.rgb <= 0xFFFFFF && std::strspn(c.word, "abcdefghijklmnopqrstuvwxyz") == std::strlen(c.word); }));
    check("clothes: shades, sorted, none of them a colour", rising(kShades, [](const Shade& s) { return std::string(s.word); }) &&
              std::none_of(std::begin(kShades), std::end(kShades), [](const Shade& s) {
                  return s.share <= 0 || s.share >= 2 || std::any_of(std::begin(kColours), std::end(kColours), [&](const Colour& c) { return !std::strcmp(c.word, s.word); });
              }));
    // ---- interiors
    using namespace vhinterior;
    size_t next = 0;
    std::set<size_t> starts;
    bool fits = true, hashes = true;
    for (const auto& r : kInteriors) fits = fits && r.count > 0 && r.first + r.count <= kEntitySetCount && starts.insert(r.first).second, next += r.count;
    for (const auto& s : kEntitySets) hashes = hashes && s.hash && (!s.name || vtest::nameHash(s.name) == s.hash);
    check("interiors: 687, sorted by key, their sets share out the 8,389 rows",
          kInteriorCount == 687 && kEntitySetCount == 8389 && next == kEntitySetCount && fits && rising(kInteriors, [](const InteriorSetRow& r) { return r.nameHash; }));
    check("interiors: the key of a set is the checksum of its name", hashes);
    return vtest::finish("tablestest");
}
