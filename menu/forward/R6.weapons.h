// What the menu asks its list of weapons (menu/weaponlist.h): one of them, those under a heading, those a set hands out. No game in here.
#pragma once
#include <cstdint>
#include <iterator>
#include <vector>

#include "../weaponlist.h"

namespace vinco::arms {
constexpr int kShelfCount = static_cast<int>(std::size(kShelfTitles));
using Weapons = std::vector<const Weapon*>;

constexpr const char* titleOf(Shelf shelf) { return kShelfTitles[static_cast<int>(shelf)]; }

inline const Weapon* find(std::uint32_t item) {  // null: not in our list
    for (const Weapon& w : kWeapons)
        if (w.item == item) return &w;
    return nullptr;
}
inline Weapons onShelf(Shelf shelf) {  // every weapon under a heading, in the order of the page
    Weapons out;
    for (const Weapon& w : kWeapons)
        if (w.shelf == shelf) out.push_back(&w);
    return out;
}
inline Weapons handedOut(Shelf shelf) {  // "Give all ...": without the single pieces
    Weapons out;
    for (const Weapon& w : kWeapons)
        if (w.shelf == shelf && w.handout != Handout::single) out.push_back(&w);
    return out;
}
inline Weapons everyWeapon() {  // the row "Give every weapon"
    Weapons out;
    for (const Weapon& w : kWeapons)
        if (w.handout == Handout::always) out.push_back(&w);
    return out;
}

// The player's weapon sets, in the order of kLoadoutNames: Basic, Gunslinger, Heavy, Stealth. Given in this order.
struct SetShelf {
    int set;
    Shelf shelf;
};
inline constexpr SetShelf kSetShelves[] = {
    {0, Shelf::pistols},       {0, Shelf::smgs},           {0, Shelf::shotguns},                                 // Basic
    {1, Shelf::pistols},       {1, Shelf::revolvers},                                                            // Gunslinger
    {2, Shelf::assaultRifles}, {2, Shelf::machineGuns},    {2, Shelf::launchers}, {2, Shelf::explosives},        // Heavy
    {3, Shelf::sniperRifles},  {3, Shelf::tacticalRifles}, {3, Shelf::pistols},   {3, Shelf::melee}};            // Stealth
inline Weapons ofSet(int set) {  // empty: there is no such set
    Weapons out;
    for (const SetShelf& s : kSetShelves)
        for (const Weapon& w : kWeapons)
            if (s.set == set && w.shelf == s.shelf && w.handout == Handout::always) out.push_back(&w);
    return out;
}
}  // namespace vinco::arms
