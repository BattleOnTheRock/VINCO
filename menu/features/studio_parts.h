// Which models a weapon or a vehicle consists of with the parts it carries, for the 3D module. Out of the game's own tables, which
// tools/make_studio_parts.py turned into studio/data/studio_parts.inc: conditions, sockets, bones and finishes stand there, nothing is guessed.
// Plain data and no game calls: any thread, any time.
#pragma once
#include <cstdint>
#include <vector>

#include "../../studio/src/pieces.h"

namespace vinco::studioparts {

struct Built {
    std::vector<VsPiece> pieces;   // empty: this weapon or vehicle is not in the tables
    int unknown = 0;               // weapon: parts that change nothing we could show (ammunition, camouflage pictures)
};

bool hasWeapon(uint32_t weapon);   // the weapon's item, as in the shop
bool hasVehicle(uint32_t model);   // the hash of the vehicle's name

// The weapon with these part items on it. Of several finishes the last one counts, so a preview goes to the end.
Built weapon(uint32_t weapon, const std::vector<uint32_t>& items);
// The part items it is sold with. Without any items a gun is only its bare body.
std::vector<uint32_t> soldWith(uint32_t weapon);
// Every part item the weapon's own table asks about, each once.
std::vector<uint32_t> partsOf(uint32_t weapon);
// The part item changes a model or a colour of this weapon.
bool changesWeapon(uint32_t weapon, uint32_t item);
// Up to eight colours of a finish, 0xRRGGBB, each once, in the order of the zones. Empty: the item is no finish or has only a picture.
std::vector<uint32_t> coloursOf(uint32_t item);

// The vehicle with these part items on it.
Built vehicle(uint32_t model, const std::vector<uint32_t>& items);
// The part item adds, swaps or hides something on a vehicle.
bool changesVehicle(uint32_t item);

struct Counts { int models, weapons, weaponParts, finishes, vehicleParts, vehicles; };
Counts counts();

}  // namespace vinco::studioparts
