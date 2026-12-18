#include "../menu/weapon_catalog.h"
#include "../menu/guard_combat.h"

namespace vhup {
#include "../menu/weaponlist.h"
}

#include <cstdio>
#include <cstdint>
#include <set>
#include <string>

bool set_differs() {  // the second gun is the fallback: it must be another one
    for (const auto& set : vhguard::kGuardGuns)
        if (set[0].key == set[1].key) return true;
    return false;
}

int main() {
    if (vhweapons::kWeaponCount != 81) return 1;
    std::set<std::uint32_t> hashes;
    for (const auto& weapon : vhweapons::kWeapons) {
        if (!weapon.modelName || !*weapon.modelName || !weapon.category || !*weapon.category || !weapon.hash) return 2;
        if (!hashes.insert(weapon.hash).second) return 3;
    }
    // Bodyguards: each combat id once, never both on and off, and only guns the game's item list has.
    std::set<int> flags;
    for (const int f : vhguard::kFlagsOn)
        if (f < 0 || f > 200 || !flags.insert(f).second) return 4;
    for (const int f : vhguard::kFlagsOff)
        if (f < 0 || f > 200 || !flags.insert(f).second) return 5;
    std::set<int> floats;
    for (const auto& f : vhguard::kFloats)
        if (!floats.insert(f.id).second) return 6;
    std::set<std::uint32_t> items;
    for (const auto& g : vhup::kWeapons)
        for (int i = 0; i < g.count; ++i) items.insert(g.weapons[i].key);
    for (const auto& set : vhguard::kGuardGuns)
        for (const auto& gun : set)
            if (!items.count(gun.key)) return 7;
    if (set_differs()) return 8;
    std::puts("weaponcatalogtest PASS: 81 entries, unique hashes, names and categories present");
    return 0;
}
