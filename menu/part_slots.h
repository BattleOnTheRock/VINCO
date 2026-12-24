// The row "Slot" of the page Weapon Workshop: which names it offers for a list of parts, and which place is meant by the chosen one. The list and
// its names come and go with the game's texts and the language; the chosen place stays. No game in here; tests/weaponcatalogtest.cpp tries it.
//   parts: a list of something with `place` (a number) and `slot` (what the player reads for it).   shown(part): whether the page lists it
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace partslots {

template <class Parts, class Shown>
std::vector<std::string> choices(const Parts& parts, const Shown& shown) {  // the first one means all; then each name once, in the order of the parts
    std::vector<std::string> names{"All slots"};
    for (const auto& p : parts)
        if (shown(p) && std::find(names.begin() + 1, names.end(), p.slot) == names.end()) names.push_back(p.slot);
    return names;
}
template <class Parts, class Shown>
uint32_t placeAt(const Parts& parts, const Shown& shown, int choice) {  // 0: all of them, or no such choice
    const std::vector<std::string> names = choices(parts, shown);
    if (choice <= 0 || static_cast<std::size_t>(choice) >= names.size()) return 0;
    const auto at = std::find_if(parts.begin(), parts.end(), [&](const auto& p) { return shown(p) && p.slot == names[static_cast<std::size_t>(choice)]; });
    return at == parts.end() ? 0 : at->place;
}
template <class Parts, class Shown>
int choiceOf(const Parts& parts, const Shown& shown, uint32_t place) {  // 0: the list has no such place
    const auto at = std::find_if(parts.begin(), parts.end(), [&](const auto& p) { return place && p.place == place && shown(p); });
    if (at == parts.end()) return 0;
    const std::vector<std::string> names = choices(parts, shown);
    return static_cast<int>(std::find(names.begin() + 1, names.end(), at->slot) - names.begin());
}

}  // namespace partslots
