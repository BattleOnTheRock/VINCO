// The bodyguards' guns (menu/guard_combat.h): only ones the menu can give. Their combat settings: tests/guardstest.cpp.
#include "../menu/guard_combat.h"
#include "../menu/weaponlist.h"

#include <cstdint>
#include <set>
#include "support/check.h"

int main() {
    std::set<std::uint32_t> items;
    for (const auto& w : vinco::arms::kWeapons) items.insert(w.item);
    bool known = true, spare = true;
    for (const auto& set : vinco::people::kGuns) {
        for (const auto& gun : set) known &= items.count(gun.key) != 0;
        spare &= set[0].key != set[1].key;  // the second one is what they get when the first is refused
    }
    check("the menu can give each of their guns", known);
    check("two different guns in each set", spare);
    return vtest::finish("guardlisttest");
}
