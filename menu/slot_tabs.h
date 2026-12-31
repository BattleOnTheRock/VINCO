// Which tab of the weapon workshop a slot of a weapon belongs to, by the words in the slot's name. No access to the game;
// tests/slottabstest.cpp checks it with the names of slots known so far.
#pragma once
#include <array>
#include <cstddef>
#include <string_view>

#include "weapon_builds.h"  // the workshop's other header without the game: its saved builds

namespace vhslots {

// ---- The sorter, for any names: rules are read from top to bottom, the first one that fits counts.
struct WordRule {
    int group;
    std::array<std::string_view, 5> words;  // one of them stands in the name; small letters
    std::string_view unless = {};           // but not this one
};
constexpr bool fits(const WordRule& rule, std::string_view name) {
    if (!rule.unless.empty() && name.find(rule.unless) != std::string_view::npos) return false;
    for (const std::string_view word : rule.words)
        if (!word.empty() && name.find(word) != std::string_view::npos) return true;
    return false;
}
// name: in small letters. otherwise: the group of a name that fits no rule.
template <std::size_t N>
constexpr int groupByWords(const WordRule (&rules)[N], std::string_view name, int otherwise) {
    for (const WordRule& rule : rules)
        if (fits(rule, name)) return rule.group;
    return otherwise;
}

// ---- The slots of weapons.
enum Tab { MUZZLE, UNDERBARREL, RAIL, BARREL, OPTIC, SIGHTS, LIGHT, HANDGUARD, MAGAZINE, GRIP, STOCK, MORE, kTabCount };
// The names the tabs have on the shelf (lang/ has a line "gun: ..." for each).
inline constexpr const char* kTabNames[] = {"Muzzle",        "Underbarrel", "Rail plate", "Barrel", "Optic", "Sights",
                                            "Light & laser", "Handguard",   "Magazine",   "Grip",   "Stock", "More"};
static_assert(sizeof(kTabNames) / sizeof(kTabNames[0]) == kTabCount, "one name for each tab");

// The order counts where a name fits two tabs. (tools/lang_coverage.py takes the strings of a table named k... for texts of players.)
inline constexpr WordRule slotRules[] = {
    {MUZZLE, {"muzzle"}},
    {UNDERBARREL, {"under", "foregrip"}},  // before barrel and grip
    {RAIL, {"rail"}},                      // before barrel and optic: barrel_rail, optic_rail
    {BARREL, {"barrel"}},
    {OPTIC, {"optic", "scope", "reflex", "riser"}, "cheek"},  // before sights: sight_optic. The riser of a cheek rest is the stock's
    {SIGHTS, {"sight", "carry"}},
    {LIGHT, {"light", "access", "accs"}},
    {HANDGUARD, {"handguard", "hguard", "heatshield", "hshield", "pump"}},
    {HANDGUARD, {"forend"}},
    {MAGAZINE, {"mag", "follower", "lid"}, "slide"},  // the lid of a belt box, not the "lid" in "slide"
    {GRIP, {"grip"}},
    {STOCK, {"stock", "cheek"}},
};
constexpr Tab tabOfSlot(std::string_view name) { return static_cast<Tab>(groupByWords(slotRules, name, MORE)); }
// word: the game's own word for the place (goods::placeWords), the same in every language. name: what the player reads, in small letters;
// it only counts where the word is not known, and the rules know the English one alone.
constexpr Tab tabOfPlace(std::string_view word, std::string_view name) { return tabOfSlot(word.empty() ? name : word); }
// What a place of no known kind is called: the game's name for it, else the tab its word belongs to ("More" where that is not known either).
constexpr std::string_view titleOfPlace(std::string_view word, std::string_view name) { return name.empty() ? kTabNames[tabOfPlace(word, name)] : name; }

// The places that stand under "More" on purpose, in small letters: for the release test, which names every other one that ends there.
inline constexpr std::string_view moreOnPurpose[] = {"bolt", "charge", "dustcover", "frame", "receiver", "saddle", "safety", "sear", "selector", "slide", "slide_cover", "trigger"};
constexpr bool newUnderMore(std::string_view name) {
    if (tabOfSlot(name) != MORE) return false;
    for (const std::string_view known : moreOnPurpose)
        if (known == name) return false;
    return true;
}

}  // namespace vhslots
