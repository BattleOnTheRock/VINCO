#pragma once

#include <cstddef>
#include <cstdint>

namespace vhweapons {

struct WeaponRecord {
    const char* modelName;
    const char* category;
    std::uint32_t hash;
};

// Model names and joaat hashes transcribed from the 81-entry GTA VI weapon
// reference list published by SixStarMods (see docs/WEAPON-LIBRARY.md).
// They are lookup candidates only: runtime WEAPON::IS_WEAPON_VALID is checked
// before an equip operation. Weapon inventory insertion is not exposed by the
// current 1794606036 SDK, so this catalogue does not pretend to grant weapons.
inline constexpr WeaponRecord kWeapons[] = {
    {"weapon_autorifle_assault", "Assault rifle", 0x77CB0C4D},
    {"weapon_autorifle_battle", "Assault rifle", 0x2DC278D6},
    {"weapon_autorifle_bullpup", "Assault rifle", 0x9FDF45FC},
    {"weapon_autorifle_carbine", "Assault rifle", 0x90B5D44C},
    {"weapon_autorifle_special", "Assault rifle", 0x99099ECD},
    {"weapon_heavy_combatmg", "Machine gun", 0x65DCF7A5},
    {"weapon_heavy_gpmg", "Machine gun", 0x13B12163},
    {"weapon_launched_compactgl", "Launcher", 0x75086B75},
    {"weapon_launched_grenade", "Launcher", 0xCCE1EA26},
    {"weapon_launched_rpg", "Launcher", 0x81F9D8A3},
    {"weapon_launched_speargun", "Launcher", 0xC2053771},
    {"weapon_melee_bat", "Melee", 0x9F870712},
    {"weapon_melee_baton", "Melee", 0x42E64E68},
    {"weapon_melee_crowbar", "Melee", 0x0365E128},
    {"weapon_melee_davy_lantern", "Melee", 0x4A59E501},
    {"weapon_melee_golfclub", "Melee", 0x389A13C6},
    {"weapon_melee_hammer", "Melee", 0xEE655336},
    {"weapon_melee_hatchet_hewing", "Melee", 0x1C02870C},
    {"weapon_melee_knife", "Melee", 0xDB21AC8C},
    {"weapon_melee_knife_folding", "Melee", 0xDCB2C88F},
    {"weapon_melee_knife_spring", "Melee", 0x69F8257C},
    {"weapon_melee_knuckle", "Melee", 0xA219CC0B},
    {"weapon_melee_lantern", "Melee", 0xF62FB3A3},
    {"weapon_melee_lantern_electric", "Melee", 0x3155643F},
    {"weapon_melee_machete", "Melee", 0x28950C71},
    {"weapon_melee_poolcue", "Melee", 0x252AA32C},
    {"weapon_melee_sledgehammer", "Melee", 0xE5A93A13},
    {"weapon_melee_torch", "Melee", 0x67DC3FDE},
    {"weapon_pistol_civilian", "Pistol", 0x809294A5},
    {"weapon_pistol_fiftycal", "Pistol", 0xDF1F5308},
    {"weapon_pistol_military", "Pistol", 0xD5DC4865},
    {"weapon_pistol_polymer", "Pistol", 0x63573CFA},
    {"weapon_pistol_service", "Pistol", 0x62FDA717},
    {"weapon_pistol_tactical", "Pistol", 0x20BEE50F},
    {"weapon_revolver_civilian", "Revolver", 0xF1C1575A},
    {"weapon_revolver_compact", "Revolver", 0x904E93C4},
    {"weapon_revolver_heavy", "Revolver", 0xDF7BBA8C},
    {"weapon_revolver_long", "Revolver", 0xA5DBC466},
    {"weapon_revolver_magnum", "Revolver", 0x02D20B5C},
    {"weapon_shotgun_assault", "Shotgun", 0x69CBA836},
    {"weapon_shotgun_auto", "Shotgun", 0xC619B3F6},
    {"weapon_shotgun_combat", "Shotgun", 0x78FC1023},
    {"weapon_shotgun_double", "Shotgun", 0x77710C3E},
    {"weapon_shotgun_pumpaction", "Shotgun", 0x24690BAA},
    {"weapon_shotgun_sbs", "Shotgun", 0x3D2B5E55},
    {"weapon_shotgun_semiauto", "Shotgun", 0x6D9BB970},
    {"weapon_smg_assault", "SMG", 0x3841E9AE},
    {"weapon_smg_combatpdw", "SMG", 0xE0C9BF6C},
    {"weapon_smg_compact", "SMG", 0x2600A487},
    {"weapon_smg_heavy", "SMG", 0xE0F3BAF0},
    {"weapon_smg_machine", "SMG", 0x1808B7E2},
    {"weapon_smg_micro", "SMG", 0x19849D5C},
    {"weapon_smg_tactical", "SMG", 0x25C3E55B},
    {"weapon_sniper_country", "Sniper", 0x785B75A9},
    {"weapon_sniper_heavy", "Sniper", 0xA1AF081F},
    {"weapon_sniper_hunter", "Sniper", 0xFE6C6C73},
    {"weapon_sniper_service", "Sniper", 0x681AF4EE},
    {"weapon_special_flaregun", "Special", 0xBD241CA3},
    {"weapon_special_stungun", "Special", 0x4B741DB7},
    {"weapon_sports_american_football", "Sports", 0x056AB8BD},
    {"weapon_sports_basketball", "Sports", 0x2CB4FDBE},
    {"weapon_sports_fishingrod", "Sports", 0xF71EAF88},
    {"weapon_sports_flying_disc", "Sports", 0x19B78236},
    {"weapon_sports_golfclub", "Sports", 0x0B7318B4},
    {"weapon_sports_tennis_racket", "Sports", 0x359273AB},
    {"weapon_sports_volleyball", "Sports", 0xD5AC2328},
    {"weapon_tacrifle_carbine", "Rifle", 0xABAAB924},
    {"weapon_tacrifle_hunting", "Rifle", 0xDA6EA1DD},
    {"weapon_tacrifle_marksman", "Rifle", 0x26CE0483},
    {"weapon_tacrifle_sporting", "Rifle", 0x1EF1556B},
    {"weapon_thrown_bomb", "Throwable", 0xCF9294B8},
    {"weapon_thrown_flashbang", "Throwable", 0x19CCE48B},
    {"weapon_thrown_grenade", "Throwable", 0xE973717C},
    {"weapon_thrown_item", "Throwable", 0xA7AC1261},
    {"weapon_thrown_molotov", "Throwable", 0x7067E7A7},
    {"weapon_tool_binoculars", "Tool", 0x39E0C0CD},
    {"weapon_tool_camera", "Tool", 0xD0F2F2E7},
    {"weapon_tool_detector", "Tool", 0x0A79C7CC},
    {"weapon_tool_flashlight", "Tool", 0xE7085172},
    {"weapon_tool_fuelcan", "Tool", 0x018F98F8},
    {"weapon_unarmed", "Melee", 0xA2719263},
};
inline constexpr std::size_t kWeaponCount = sizeof(kWeapons) / sizeof(kWeapons[0]);
static_assert(kWeaponCount == 81, "Weapon Library reference table count changed; re-audit before release");

} // namespace vhweapons
