// Parts of a vehicle (block "parts" of inner.h): what a test needs besides.
//
// Every look of a vehicle (paint, wheels, tint, neon, livery, body, performance) is a part with a 32-bit id in the game's catalogue. The
// game's own natives refuse most of them; the routine behind them takes all. No address is fixed: they are read out of the code of the two
// natives, and every step looks for the bytes it expects. The first step that does not find them switches the three functions off.
#pragma once
#include <cstdint>

namespace vinco::parts {

constexpr uint64_t kAddNative = 0xF8D9720AB9633C40ull, kRemoveNative = 0xBAF45734DD937C4Eull;
constexpr uint32_t kMostParts = 4096;  // more in one list: not a list

struct Code {  // addresses in memory, and offsets in the game's objects
    uint64_t lock = 0, take = 0, give = 0;          // the lock nearly every native holds, and its two functions
    uint64_t objectOf = 0;                          // (entity*) -> the vehicle's object; null for everything else
    uint64_t componentOf = 0;                       // (id) -> its part component
    uint64_t putOn = 0, takeOff = 0;                // (component, record, 0, expand), (component, id, 0)
    uint64_t catalogue = 0, records = 0;            // two globals: pointers to the catalogue and to the first record
    uint32_t componentId = 0;                       // in the object
    uint32_t count = 0, list = 0, off = 0, on = 0;  // in the component: the parts, waiting to come off, waiting to go on
};

// Reads the code of the two natives, which lie in the game between base and base + size. False: *why is what was not found.
bool decode(uint64_t add, uint64_t remove, uint64_t base, uint64_t size, Code* out, const char** why);

void forgetAll();  // tests only: decide() decides again

}  // namespace vinco::parts
