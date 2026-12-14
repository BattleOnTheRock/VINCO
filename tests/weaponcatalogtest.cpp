#include "../menu/weapon_catalog.h"

#include <cstdio>
#include <cstdint>
#include <set>
#include <string>

int main() {
    if (vhweapons::kWeaponCount != 81) return 1;
    std::set<std::uint32_t> hashes;
    for (const auto& weapon : vhweapons::kWeapons) {
        if (!weapon.modelName || !*weapon.modelName || !weapon.category || !*weapon.category || !weapon.hash) return 2;
        if (!hashes.insert(weapon.hash).second) return 3;
    }
    std::puts("weaponcatalogtest PASS: 81 entries, unique hashes, names and categories present");
    return 0;
}
