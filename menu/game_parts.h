// The names of the game's full-screen parts (vh.game_screens, the event game_screen, the screens of the mods). No Windows in here.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace vhstate {
constexpr uint32_t kHudPauseMenu = 0x01C46AD2, kHudShopMenu = 0x4CE02008;  // hashes of parts of the display

// The full-screen parts by name, each one the game's own word for it (its hash is the joaat of that word). The game's list had 29 entries
// on 2026-12-21; the twelve others have no known word. 440059D3 stands inside the pause menu as well.
struct PartName { uint32_t hash; const char* name; };
inline constexpr PartName kPartNames[] = {
    {kHudPauseMenu, "pause_menu"}, {0x8646B488, "map"}, {0x72417E17, "settings_menu"}, {0xD18A333E, "help_menu"}, {0x40F57733, "progress"},
    {0x89979773, "rockstar_store"}, {0xA053BDA2, "credits"}, {kHudShopMenu, "shop_menu"}, {0x81B00DFB, "atm"}, {0x2C790E9C, "hud_quick_select"},
    {0x4BE46800, "laptop"}, {0x232632EB, "arcade_game"}, {0x440059D3, "photo_mode"}, {0xC44A10D7, "cellphone"}, {0x85F484DE, "cellphone_camera"},
    {0xC2DA7498, "read_overlay"}, {0xB16658E1, "saveload_menu"}};
inline std::string partName(uint32_t hash) {  // without a known word "0x04802F75"
    for (const PartName& p : kPartNames) if (p.hash == hash) return p.name;
    char b[16];
    std::snprintf(b, sizeof b, "0x%08X", hash);
    return b;
}
inline uint32_t partHash(const std::string& name) {  // the other way round; 0: no name of a part
    for (const PartName& p : kPartNames) if (name == p.name) return p.hash;
    if (name.size() != 10 || name.compare(0, 2, "0x") != 0 || name.find_first_not_of("0123456789abcdefABCDEF", 2) != std::string::npos) return 0;
    return static_cast<uint32_t>(std::strtoul(name.c_str(), nullptr, 16));
}
// May a screen of a mod lie on it? A shop, a cash machine, or one of those without a word, of which some are shops as well. The others are
// the player's phone, the pause menu and its pages, saving and loading: they stay the game's.
inline bool mayLieOver(const std::string& name) {
    const uint32_t hash = partHash(name);
    if (hash == kHudShopMenu || hash == 0x81B00DFB) return hash != 0;
    for (const PartName& p : kPartNames) if (p.hash == hash) return false;
    return hash != 0;
}
}  // namespace vhstate
