# Weapon Library

## Included entries

The library contains 81 weapon model-name / 32-bit JOAAT hash candidates in
`menu/weapon_catalog.h`, grouped by category for search and display. The source reference is the
SixStarMods GTA VI weapon list: <https://www.sixstarmods.com/gta-6-weapon-list/>.

The hashes are not treated as guaranteed on every build. Before equipping, ViceMenu calls
`WEAPON::IS_WEAPON_VALID(hash)`. It then checks `WEAPON::HAS_PED_GOT_WEAPON` and only calls
`WEAPON::SET_CURRENT_PED_WEAPON` for a weapon the player already owns.

## Why “Add to inventory” is disabled

The 1794606036 NativeDB contains the weapon-collection give operation used by the existing presets
(`_GIVE_WEAPON_COLLECTION_TO_PED`) and selected-weapon/equipped checks. It does not expose a
verified single-weapon give operation or a safe generic inventory-add operation. A collection hash
is not the same thing as an individual weapon hash. The menu therefore shows the grant limitation
instead of passing a weapon hash to a collection native or calling an undocumented signature.

To implement single-item grant later, the required native/signature must be confirmed for build
1794606036 and tested on a disposable offline save. Until then, “Equip if owned” is the only
individual action.

## Existing collections

| Preset | Description shown in menu | What the SDK exposes |
|---|---|---|
| Basic | General starter collection | Collection key only; not the individual item list |
| Gunslinger | Sidearm-focused collection by name | Collection key only; not the individual item list |
| Heavy | Heavy-weapon collection by name | Collection key only; not the individual item list |
| Stealth | Stealth-oriented collection by name | Collection key only; not the individual item list |

The descriptions identify the preset theme implied by the collection identifier. They are not a
claim that the underlying collection has been reverse-enumerated item by item.
