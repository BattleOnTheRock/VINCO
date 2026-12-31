// What the numbers of the game's goods mean: classes, the groups of the page "Give items", kinds of weapon parts and finishes.
// The game holds the goods and their names (goods.h); only these few rules are ours. Pure: no Windows, no game, no menu.
// tests/tables_test.py reads this file as text: keep one entry per pair of braces.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>
#include "../text_core.h"

namespace vinco::goods {

// The game's hash of a word. Classes, places and many goods are hashes of words.
constexpr uint32_t joaat(std::string_view word) { return textcore::nameHash(word); }

// ---- Classes ----------------------------------------------------------------------------------------------------------
namespace cls {
inline constexpr uint32_t collectible = joaat("collectible"), document = joaat("document"), valuable = joaat("valuable"), mission = joaat("mission"),
                          consumable = joaat("consumable"), tool = joaat("tool"), commodity = joaat("commodity"), voucher = joaat("voucher"),
                          vehicle = joaat("vehicle"), weapon = joaat("weapon"), weaponPart = joaat("weapon_mod"),
                          discoverable = joaat("discoverable"),       // films, plants, hiding places
                          weaponDecoration = joaat("weapon_decoration"),  // finishes, and 246 weapon parts without a name
                          vehiclePart = joaat("vehiclemod"),          // vehicle parts and versions as goods
                          cosmetic = joaat("cosmetic"),               // hairstyles, beards, make-up, nails, tattoos (features/salon.rules.h)
                          clothing = 0xC2286F01;                      // the word is not known
}  // namespace cls
namespace type {
inline constexpr uint32_t food = 0x64A6B900, health = 0x79AE5982, collectible = 0x927516A1, passA = 0xFA55CB78, passB = 0x8293E9C3, valuable = 0xAFE0B0D0,
                          carry = 0x6960DBE2, standout = 0x336F2D56, tyres = 0xDC8B32CB;
}
namespace tag {
inline constexpr uint32_t card = 0x2021E20B, jason = 0xBA83522E, lucia = 0x207EC4AF;  // the last two: who may wear a piece of clothing or a hairstyle
}

// ---- Labels: what the game says about a good. Each is the hash of a text ----------------------------------------------
namespace label {
inline constexpr uint32_t shortName = 0x73186832, name = 0x1E32A1BB, description = 0x6BB4C3BC, variant = 0x00DCA6E6, cls = 0x6226C767, maker = 0x5AE7CC58,
                          calibre = 0x15E1EF00, group = 0x52024954, fireMode = 0xB1359FD7, cardFront = 0xD9C9E275, cardBack = 0x78BA8F75, title = 0x5417D16B,
                          chapter = 0x66CC76D4;
inline constexpr uint32_t kept[] = {shortName, name, description, variant, cls, maker, calibre, group, fireMode, cardFront, cardBack, title, chapter};
}  // namespace label

// ---- Groups of the page "Give items" ----------------------------------------------------------------------------------
enum class Group : uint8_t { food, health, tools, cards, finds, passes, reading, films, valuables, story, carry, hunting, loot, vouchers, other, none = 0xFF };
struct GroupText {
    const char *key, *title;  // the word mods use, and what the page says
};
inline constexpr GroupText kGroups[] = {
    {"food", "Food and drinks"},   {"health", "Health and boosts"}, {"tools", "Tools and bait"}, {"cards", "Trading cards"}, {"finds", "Finds"},
    {"passes", "Memberships"},     {"reading", "Things to read"},   {"films", "Films"},          {"valuables", "Valuables"}, {"story", "Story"},
    {"carry", "Things to carry"},  {"hunting", "Hunting"},          {"loot", "Goods to sell"},   {"vouchers", "Vouchers"},   {"other", "Other collectibles"}};
inline constexpr int kGroupCount = static_cast<int>(sizeof kGroups / sizeof *kGroups);

// The first rule that fits decides; 0 = any. A film is a discoverable good with the type of the collectibles or with a name, and it has
// to be asked before the finds, which have that type too. Hunting: a commodity that names its animal.
struct GroupRule {
    Group group;
    uint32_t cls, type, tag;
};
inline constexpr GroupRule kGroupRules[] = {
    {Group::food, 0, type::food, 0},
    {Group::health, 0, type::health, 0},
    {Group::tools, cls::tool, 0, 0},
    {Group::films, cls::discoverable, 0, 0},
    {Group::cards, 0, type::collectible, tag::card},
    {Group::finds, 0, type::collectible, 0},
    {Group::passes, 0, type::passA, 0},
    {Group::passes, 0, type::passB, 0},
    {Group::reading, cls::document, 0, 0},
    {Group::valuables, cls::valuable, 0, 0},
    {Group::valuables, 0, type::valuable, 0},
    {Group::story, cls::mission, 0, 0},
    {Group::carry, 0, type::carry, 0},
    {Group::hunting, cls::commodity, 0, 0},
    {Group::loot, cls::commodity, 0, 0},
    {Group::vouchers, cls::voucher, 0, 0},
    {Group::other, cls::collectible, 0, 0},
};
// Never offered: money, the character, the wardrobe, the two bodies, and three the game's own search refuses.
inline constexpr uint32_t kNeverOffered[] = {0x7C407083, 0x4F31C2D3, 0x350BCC77, 0x28B9713F, 0xF31883A7, 0x86C4F67D, 0x06210773, 0x38586BE1};

struct Traits {  // what the rules ask about a good
    uint32_t hash, cls, type;
    bool card, named, animal;  // carries the tag of the cards; has a name; has the label "group"
};
constexpr Group groupOf(const Traits& g) {
    for (const uint32_t never : kNeverOffered)
        if (g.hash == never) return Group::none;
    if (g.cls == cls::vehicle || g.cls == cls::weapon) return Group::none;  // they have pages of their own
    for (const GroupRule& r : kGroupRules) {
        if ((r.cls && r.cls != g.cls) || (r.type && r.type != g.type) || (r.tag && !g.card)) continue;
        if (r.group == Group::films && g.type != type::collectible && !g.named) continue;
        if (r.group == Group::hunting && !g.animal) continue;
        return r.group;
    }
    return Group::none;
}

// ---- Weapon parts and finishes ----------------------------------------------------------------------------------------
// What a place of a gun takes, in the order in which places are shown.
enum class Kind : uint8_t {
    magazine, barrel, muzzle, optic, sights, light, foregrip, stock, grip, trigger, more,
    frameCoating, frameColour, partsCoating, partsColour, metalCoating, metalColour, detailsCoating, detailsColour,
    polymerCoating, polymerColour, polymer2Coating, polymer2Colour, wood, pattern, patternA, patternB, finish
};
struct KindText {
    Kind kind;
    const char* title;  // lang/ has them as "gun: <title>": alone, "Grip" and "Stock" mean something else in the rest of the menu
    uint32_t tag;       // a part with this tag is of this kind
    uint32_t place;     // a finish goes in here
};
inline constexpr KindText kKinds[] = {
    {Kind::magazine, "Magazine", 0x79FF1C54, 0},
    {Kind::barrel, "Barrel", 0xA2F2410C, 0},
    {Kind::muzzle, "Muzzle", 0x862FEA23, 0},
    {Kind::optic, "Optic", 0xD8FB41AB, 0},
    {Kind::sights, "Iron sights", 0x526DB5AA, 0},
    {Kind::light, "Light / laser", 0x29C82683, 0},
    {Kind::foregrip, "Foregrip", 0x7B71EFEA, 0},
    {Kind::stock, "Stock", 0x4461AA29, 0},
    {Kind::grip, "Pistol grip", 0x85B25A13, 0},
    {Kind::trigger, "Trigger", 0xBF529E34, 0},
    {Kind::more, "More", 0, 0},
    {Kind::frameCoating, "Frame coating", 0, 0x45302DEC},
    {Kind::frameColour, "Frame colour", 0, 0xCB1BAF9F},
    {Kind::partsCoating, "Parts coating", 0, 0xAA5F82D3},
    {Kind::partsColour, "Parts colour", 0, 0x3DAD1679},
    {Kind::metalCoating, "Metal coating", 0, 0x02474CD2},
    {Kind::metalColour, "Metal colour", 0, 0x6C9AA1B6},
    {Kind::detailsCoating, "Details coating", 0, 0x197D1EB0},
    {Kind::detailsColour, "Details colour", 0, 0x79F7931E},
    {Kind::polymerCoating, "Polymer coating", 0, 0x9D70DBEB},
    {Kind::polymerColour, "Polymer colour", 0, 0xC312A58A},
    {Kind::polymer2Coating, "Polymer 2 coating", 0, 0x8D89D952},
    {Kind::polymer2Colour, "Polymer 2 colour", 0, 0xCF468D2A},
    {Kind::wood, "Wood stain", 0, 0x8CF182E6},
    {Kind::pattern, "Pattern", 0, 0x06FF21B4},
    {Kind::patternA, "Pattern A", 0, 0xE52C5697},
    {Kind::patternB, "Pattern B", 0, 0xEE5C0DB9},
    {Kind::finish, "Weapon finish", 0, 0},
};
inline constexpr int kKindCount = static_cast<int>(sizeof kKinds / sizeof *kKinds);
constexpr const KindText& textOf(Kind k) { return kKinds[static_cast<int>(k) < kKindCount ? static_cast<int>(k) : static_cast<int>(Kind::more)]; }
constexpr bool isFinish(Kind k) { return k >= Kind::frameCoating; }
constexpr Kind kindOfTag(uint32_t hash) {
    for (const KindText& k : kKinds)
        if (k.tag && k.tag == hash) return k.kind;
    return Kind::more;
}
constexpr Kind kindOfPlace(uint32_t slot) {  // only places for finishes are known by their number
    for (const KindText& k : kKinds)
        if (k.place && k.place == slot) return k.kind;
    return Kind::more;
}

// The type of a finish says what it is made of. A good of the class weapon_decoration with another type is a weapon part.
enum class Family : uint8_t { none, colour, coating, polymer, pattern, wood };
struct FinishType {
    uint32_t type;
    Family family;
};
inline constexpr FinishType kFinishTypes[] = {
    {0x9C86F6B6, Family::colour},  {0x641BF9A2, Family::colour},  {0x5357A2C2, Family::colour},  {0xC387AF9C, Family::colour},
    {0xDE643DF8, Family::colour},  {0xD188648B, Family::colour},  {0x2F5E5DB8, Family::coating}, {0xB793F612, Family::coating},
    {0x8BA553A9, Family::coating}, {0xD97EA54E, Family::coating}, {0x0FD1B8A0, Family::polymer}, {0x8FCCB5E2, Family::polymer},
    {0xF0EEF9A1, Family::pattern}, {0xE576E3C4, Family::pattern}, {0xFA892906, Family::pattern}, {0xA4BCBFB3, Family::wood},
};
constexpr Family familyOf(uint32_t goodsType) {
    for (const FinishType& f : kFinishTypes)
        if (f.type == goodsType) return f.family;
    return Family::none;
}

// What a part changes: signed whole numbers, by the type of the effect.
struct Change {
    int handling = 0, accuracy = 0, range = 0, damage = 0;
    bool any() const { return handling || accuracy || range || damage; }
};
namespace effect {
inline constexpr uint32_t handling = 0x0E0EA75B, accuracy = 0x923A16FE, range = 0x1D7F9A9E, damage = 0x274FD2E4;
}

// The game's own words. A gun is "weaponspec_<gun>_default" (some without the ending), the normal part of its own slot
// "weaponkit_<gun>_001", the normal part of another place "weaponmod_<gun>_<place>_regular_01". The numbers are the hashes of the words.
inline constexpr const char* kGuns[] = {
    "autorifle_assault", "autorifle_assault_short", "autorifle_battle", "autorifle_bullpup", "autorifle_carbine", "autorifle_special", "heavy_combatmg", "heavy_gpmg",
    "launched_compactgl", "launched_grenade", "launched_rpg", "launched_rpg_homing", "launched_speargun", "melee_bat", "melee_bat_metal", "melee_baton", "melee_knife",
    "melee_knife_combat", "melee_knife_diver", "melee_knife_edc", "melee_knife_fixed", "melee_knife_survival", "melee_knife_switchblade", "melee_knuckle", "melee_machete",
    "melee_poolcue", "pistol_civilian", "pistol_fiftycal", "pistol_military", "pistol_military_burst", "pistol_polymer", "pistol_polymer_auto", "pistol_service",
    "pistol_tactical", "revolver_civilian", "revolver_compact", "revolver_heavy", "revolver_long", "revolver_magnum", "shotgun_assault", "shotgun_auto", "shotgun_combat",
    "shotgun_double", "shotgun_double_short", "shotgun_pumpaction", "shotgun_pumpaction_short", "shotgun_sbs", "shotgun_sbs_short", "shotgun_semiauto",
    "shotgun_semiauto_short", "smg_assault", "smg_combatpdw", "smg_compact", "smg_compact_short", "smg_heavy", "smg_machine", "smg_micro", "smg_tactical", "sniper_country",
    "sniper_heavy", "sniper_hunter", "sniper_hunter_adv", "sniper_service", "sports_basketball", "sports_fishingrod", "tacrifle_carbine", "tacrifle_hunting",
    "tacrifle_marksman", "tacrifle_sporting", "thrown_bomb", "tool_flashlight"};
inline constexpr const char* kPlaceWords[] = {"mag", "magazine", "magwell", "barrel", "muzzle", "optic", "sight", "accs", "accessory", "light", "under", "stock", "pgrip",
                                              "trigger", "hguard", "forend", "slide", "bolt", "frame", "rcvr", "dcover", "follower", "decoration", "lid", "hshield",
                                              "magassist"};
// Bats, balls and rackets have one own slot together. The versions in it that belong to one of them only: "weaponkit_<gun>_<whose>".
struct SharedVersion {
    const char *gun, *whose;
};
inline constexpr SharedVersion kSharedVersions[] = {{"melee_bat", "character_baelux_01"}, {"melee_bat_metal", "excon_discodw_01"}};

}  // namespace vinco::goods
