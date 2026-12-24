// Parts and finishes for the gun in your hand, the way a shop fits them: the part is booked into its place on the gun, marked as worn,
// and the gun is put away and drawn again, so that the game builds what you see. What was booked stays with the gun, in the save too.
// Script thread only. gunIn() and inPlace() decide without the game; tests/gunsmithtest.cpp tries them and the whole way.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "../game/bag.h"
#include "../game/goods.h"
#include "small.h"  // Answer

namespace vinco::gunsmith {

constexpr uint32_t kUnarmed = 0x5595784F;                                  // what the game calls empty hands
constexpr uint32_t kCarried[] = {0x7A78C04D, 0xB0D77466, 0x1D2757A5};  // the places of the guns you carry
constexpr int kDeepest = 3;
constexpr std::size_t kMostParts = 256;

struct Part {
    Guid guid, owner;
    uint32_t goods = 0, slot = 0;
    uint32_t top = 0;  // the place, on the gun itself, of the part this one hangs on. Its own slot when it sits on the gun
    int level = 1;     // 1: on the gun itself
    bool said = false;  // the game's own word: worn
    bool worn = false;  // it counts as fitted. settle() below decides that, everybody else asks for this one
};
struct Gun {
    uint32_t weapon = 0, slot = 0;  // slot: where this one lies among your things
    uint32_t own = 0, standard = 0; // the place of its base part, and the part it is sold with there. 0: not in the catalogue
    Guid guid;
    int copies = 0;                 // how many of this weapon you have
    std::vector<Part> parts;        // those on the gun itself first, then what hangs on them
};
using IsWorn = std::function<bool(const Guid&)>;  // the game's word
// who: as host::bodyWho() counts. Of several copies: a carried one that is worn, else a carried one, else any.
std::optional<Gun> gunIn(const Bag& bag, int who, uint32_t weapon, uint32_t own, uint32_t standard, const IsWorn& worn, std::string* why);
const Part* basePart(const Gun& gun);                // all other parts sit on it; null: none
const Part* inPlace(const Gun& gun, uint32_t slot);  // what this place holds, a worn part before one that only lies there
std::vector<Guid> othersIn(const Gun& gun, uint32_t slot, const Guid& stays);  // worn in the same place: only one may be

// ---- What counts as fitted: decided here and nowhere else --------------------------------------------------------------
// A gun cannot be without its base part. So where the game calls that one worn, its word is kept for this gun and counts for every part.
// Where it calls none worn (seen on 2026-12-24 at a gun that was complete and shot), it still counts for a place in which it names a part;
// in any other place counts, of what lies there: what we left on in this session, else the part the gun is sold with, else the only one.
struct Left {
    Guid owner;
    uint32_t slot = 0;
    Guid on;  // none: we left the place empty
};
void settle(Gun& gun, const std::vector<Left>& left);  // after gunIn(), which only notes the game's word

// The normal version of this gun: the part it is sold with. Where the list does not know that one, a base part without a name of its own
// that is with the gun. 0: not known either.
uint32_t normalPart(const Gun& gun);
std::vector<goods::WeaponPlace> placesOn(const Gun& gun);  // the gun's places with the base part it has now: a named version may have others

// Now, out of your inventory. A fault in the game's code gives nothing, says so once, and no part is fitted any more in this session.
std::optional<Gun> read(uint32_t weapon, std::string* why);
uint32_t ownSlot(uint32_t weapon);                           // 0: not in the catalogue
uint32_t inHand();                                           // 0: empty hands, or not known

// ---- For the release test ---------------------------------------------------------------------------------------------
int roundsIn(const std::string& name);  // the first number in the name of a magazine ("20 rounds"), 0: none
// A part of this place that makes a difference one can count: a magazine for another number of rounds than the gun takes now, else a part
// with other values than the one that is on, else any other. on: 0 stands for the part the gun is sold with. 0: there is none.
uint32_t unlike(const goods::WeaponPlace& place, uint32_t on, int rounds);
// Log lines "probe: weapon part: <when>: ...": every copy of the gun, every part that lies with the one we read, and what each question that
// can be asked without a change says of it. It tells whether settle() is right.
void probe(uint32_t weapon, const char* when);

// ---- One job at a time ------------------------------------------------------------------------------------------------
enum class Phase { idle, booking, wearing, redrawing };
// Outcome::waiting: begun, tick() carries it out and tells the player how it ended. Everything else: not begun, and the text says why.
// Once the hands are empty for the redrawing, a save or a scene no longer ends the job: the gun comes back into them.
// Taking off leaves the part with the gun. A gun is never left without its base part: there the standard one takes the place.
Answer fit(uint32_t part, uint32_t slot, const std::string& name, bool takeOff);
const std::string& refusal();  // why the last fit() began nothing, "": it did begin
void tick(uint64_t now);  // each tick; does nothing when idle
Phase state();
inline bool busy() { return state() != Phase::idle; }

void startAnew();  // forgets the job and a fault, as if the menu had just been loaded. Tests only

}  // namespace vinco::gunsmith
