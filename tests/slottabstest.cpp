// The tabs of the weapon workshop: every slot name lands where it has always been (menu/slot_tabs.h). The names are the 60 of the last
// VINCO_Workshop.tsv that listed weapon parts; today the menu reads them from the running game, so there is no file to compare with.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "../menu/slot_tabs.h"
#include "../menu/text_core.h"

using namespace vhslots;

static int g_failed = 0;
static void check(bool ok, const std::string& what) {
    if (ok) return;
    ++g_failed;
    std::printf("slottabstest FAIL: %s\n", what.c_str());
}

// The names as the list spelled them.
static const std::map<std::string, Tab> kExpected = {
    {"accessory", LIGHT}, {"accessory_mount", LIGHT}, {"accs", LIGHT}, {"Barrel", BARREL}, {"barrel_rail", RAIL},
    {"Bolt", MORE}, {"carry_handle", SIGHTS}, {"charge", MORE}, {"Charge", MORE}, {"cheekriser", STOCK},
    {"dustcover", MORE}, {"flashlight", LIGHT}, {"follower", MAGAZINE}, {"foregrip", UNDERBARREL}, {"Frame", MORE},
    {"front_rail", RAIL}, {"frontrail", RAIL}, {"frontrail_mount", RAIL}, {"grip", GRIP}, {"handguard", HANDGUARD},
    {"heatshield", HANDGUARD}, {"hguard", HANDGUARD}, {"hshield", HANDGUARD}, {"forend", HANDGUARD}, {"lid", MAGAZINE}, {"mag_assist", MAGAZINE}, {"Magazine", MAGAZINE},
    {"magtube", MAGAZINE}, {"magwell", MAGAZINE}, {"muzzle", MUZZLE}, {"muzzle_2", MUZZLE}, {"optic", OPTIC},
    {"optic_rail", RAIL}, {"optics", OPTIC}, {"pgrip", GRIP}, {"pump", HANDGUARD}, {"rail", RAIL}, {"rail_bottom", RAIL},
    {"rail_side", RAIL}, {"railmount", RAIL}, {"railplate", RAIL}, {"receiver", MORE}, {"reflexmount", OPTIC},
    {"riser", OPTIC}, {"SADDLE", MORE}, {"safety", MORE}, {"scopemount", OPTIC}, {"sear", MORE}, {"selector", MORE},
    {"Sight", SIGHTS}, {"sight_front", SIGHTS}, {"sight_optic", OPTIC}, {"sight_rear", SIGHTS}, {"slide", MORE},
    {"slide_cover", MORE}, {"stock", STOCK}, {"stock_modular", STOCK}, {"TRIGGER", MORE}, {"Under", UNDERBARREL},
    {"under", UNDERBARREL}, {"underbarrel", UNDERBARREL}, {"underslung", UNDERBARREL},
};

int main() {
    for (const auto& [name, tab] : kExpected) {
        const Tab got = tabOfSlot(textcore::lower(name));
        check(got == tab, name + " is under " + kTabNames[got] + " instead of " + kTabNames[tab]);
        check(!newUnderMore(textcore::lower(name)), name + " is known and is called a new name");
    }
    // Where two tabs fit, the more particular one wins; an unknown or empty name is "More".
    static_assert(tabOfSlot("barrel_rail") == RAIL && tabOfSlot("underbarrel") == UNDERBARREL && tabOfSlot("foregrip") == UNDERBARREL);
    static_assert(tabOfSlot("cheekriser") == STOCK && tabOfSlot("riser") == OPTIC && tabOfSlot("slide") == MORE && tabOfSlot("lid") == MAGAZINE);
    static_assert(tabOfPlace("hguard", "handschutz") == HANDGUARD && tabOfPlace("slide", "guardamanos") == MORE && tabOfPlace("", "rail plate") == RAIL);
    static_assert(titleOfPlace("slide", "Schlitten") == "Schlitten" && titleOfPlace("hguard", "") == "Handguard" && titleOfPlace("slide", "") == "More" && titleOfPlace("", "") == "More");
    static_assert(tabOfSlot("") == MORE && tabOfSlot("ejector") == MORE);
    static_assert(newUnderMore("ejector") && newUnderMore("") && !newUnderMore("muzzle_brake"));  // what the release test names
    // Every rule is needed by a name, so none hides behind another one.
    for (const WordRule& rule : slotRules)
        for (const std::string_view word : rule.words) {
            const auto usedBy = [&](const auto& row) {
                const std::string name = textcore::lower(row.first);
                return row.second == rule.group && fits(rule, name) && name.find(word) != std::string::npos;
            };
            check(word.empty() || std::any_of(kExpected.begin(), kExpected.end(), usedBy), "no name needs the word " + std::string(word));
        }
    // The sorter with rules of other people: the first that fits, and what a rule does not want.
    constexpr WordRule paint[] = {{7, {"door", "hood"}, "handle"}, {8, {"handle"}}};
    static_assert(groupByWords(paint, "door_left", 0) == 7 && groupByWords(paint, "door_handle", 0) == 8 && groupByWords(paint, "wheel", 3) == 3);
    for (int a = 0; a < kTabCount; ++a)
        for (int b = 0; b < a; ++b) check(std::strcmp(kTabNames[a], kTabNames[b]) != 0, "two tabs with one name");

    if (g_failed) return 1;
    std::printf("slottabstest PASS (%zu names)\n", kExpected.size());
    return 0;
}
