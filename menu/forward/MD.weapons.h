// The type a weapon belongs to. The inventory and the lists of the game go by the item ("weaponspec_melee_knife_edc"); the pictures go by
// the type ("weapon_melee_knife_folding"). For most the words are the same: item = "weaponspec_<words>_default". The others stand here.
#pragma once
#include <cstdint>
#include "../game/goods.h"

namespace vhweapons {
struct Exception {
    uint32_t item;
    const char* type;
};
constexpr Exception of(const char* item, const char* type) { return {vinco::goods::joaat(item), type}; }
inline constexpr Exception kExceptions[] = {
    // another version of a weapon: the same type
    of("weaponspec_autorifle_assault_short", "autorifle_assault"),
    of("weaponspec_autorifle_special_arcade_topdown", "autorifle_special"),
    of("weaponspec_launched_rpg_homing", "launched_rpg"),
    of("weaponspec_melee_bat_metal", "melee_bat"),
    of("weaponspec_pistol_fiftycal_arcade_topdown", "pistol_fiftycal"),
    of("weaponspec_pistol_military_burst", "pistol_military"),
    of("weaponspec_pistol_polymer_auto", "pistol_polymer"),
    of("weaponspec_shotgun_assault_arcade_topdown", "shotgun_assault"),
    of("weaponspec_shotgun_double_short", "shotgun_double"),
    of("weaponspec_shotgun_pumpaction_short", "shotgun_pumpaction"),
    of("weaponspec_shotgun_sbs_short", "shotgun_sbs"),
    of("weaponspec_shotgun_semiauto_short", "shotgun_semiauto"),
    of("weaponspec_smg_compact_short", "smg_compact"),
    of("weaponspec_sniper_hunter_adv", "sniper_hunter"),
    of("weaponspec_tacrifle_marksman_adv", "tacrifle_marksman"),
    // knives and tools to hit with
    of("weaponspec_melee_knife_chef_01a", "melee_knife"),
    of("weaponspec_melee_knife_combat", "melee_knife"),
    of("weaponspec_melee_knife_diver", "melee_knife"),
    of("weaponspec_melee_knife_edc", "melee_knife_folding"),
    of("weaponspec_melee_knife_fillet", "melee_knife"),
    of("weaponspec_melee_knife_fixed", "melee_knife"),
    of("weaponspec_melee_knife_survival", "melee_knife"),
    of("weaponspec_melee_knife_switchblade", "melee_knife_spring"),
    of("weaponspec_melee_knife_vegetable_01a", "melee_knife"),
    of("weaponspec_melee_crowbar_01a", "melee_crowbar"),
    of("weaponspec_melee_hammer_01a", "melee_hammer"),
    of("weaponspec_melee_hammer_03a", "melee_hammer"),
    of("weaponspec_melee_sledgehammer_01a", "melee_sledgehammer"),
    // things that are no guns: the live list has no words for them
    of("weaponspec_special_flaregun_default", "special_flaregun"),
    of("weaponspec_special_stungun_default", "special_stungun"),
    of("weaponspec_sports_american_football_default", "sports_american_football"),
    of("weaponspec_sports_american_football_egg", "sports_american_football"),
    of("weaponspec_sports_american_football_mini", "sports_american_football"),
    of("weaponspec_sports_flying_disc_default", "sports_flying_disc"),
    of("weaponspec_sports_golf_driver_default", "sports_golfclub"),
    of("weaponspec_sports_golf_iron_default", "sports_golfclub"),
    of("weaponspec_sports_golf_putter_default", "sports_golfclub"),
    of("weaponspec_sports_golf_putter_mini", "sports_golfclub"),
    of("weaponspec_sports_golf_wedge_default", "sports_golfclub"),
    of("weaponspec_sports_tennis_racket_default", "sports_tennis_racket"),
    of("weaponspec_sports_volleyball_default", "sports_volleyball"),
    of("weaponspec_thrown_flashbang_default", "thrown_flashbang"),
    of("weaponspec_thrown_grenade_default", "thrown_grenade"),
    of("weaponspec_thrown_molotov_default", "thrown_molotov"),
    of("weaponspec_tool_binoculars_default", "tool_binoculars"),
    of("weaponspec_tool_binoculars_hightech", "tool_binoculars"),
    of("weaponspec_tool_camera_default", "tool_camera"),
    of("weaponspec_tool_detector_default", "tool_detector"),
    of("weaponspec_tool_fuelcan_default", "tool_fuelcan"),
};
inline const char* typeWords(uint32_t item) {  // without "weapon_"; "" where nobody knows the type
    for (const Exception& e : kExceptions)
        if (e.item == item) return e.type;
    return vinco::goods::gunWords(item);
}
inline uint32_t typeOf(uint32_t item) {  // the key of its picture; 0: none
    const char* const words = typeWords(item);
    return *words ? vinco::goods::joaat((std::string("weapon_") + words).c_str()) : 0;
}
}  // namespace vhweapons
