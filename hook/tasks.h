// New people, vehicles, things and weapons (block "tasks" of inner.h): what a test needs besides.
//
// The game has no call that makes a thing and answers with it. A native starts a task of the game's script engine and gives its address.
// The task wants a number for its type out of the tables of the script that runs, and it has to be held, or the engine takes it away
// within a frame. Some frames later the new thing stands in it. All addresses and offsets are those of build 1794606036.
#pragma once
#include <cstddef>
#include <cstdint>

#include "vinco/hook.h"

namespace vinco::tasks {

constexpr int kAtOnce = 96;               // tickets, with the answers nobody has asked for yet
constexpr uint64_t kGiveUpAfter = 20000;  // ms; the task stays held for good then
constexpr uint64_t kThingWaits = 60000;   // ms an answer waits to be asked for
constexpr uint64_t kWeaponWaits = 2000;
constexpr uint64_t kSearchAgainAfter = 5000;  // ms after a search that found nothing

enum Kind : int { kObject, kVehicle, kPed, kGive, kKinds };

struct TaskType {
    uint64_t type;    // the hash of the task's type
    uint64_t native;
    int cells;        // the last one is the type's number in the running script
    const char* name;
};
constexpr TaskType kTypes[kKinds] = {
    {0x5A67CA801EB43EC7ull, 0xB5D931480F975EE7ull, 11, "thing"},
    {0xB160382E3F59FF92ull, 0xE964952958DEF7B3ull, 14, "vehicle"},
    {0x50C400F33D4A0D55ull, 0x84FAC91ED5FE7B56ull, 14, "person"},
    {0x8DD851918FCDCCA4ull, 0xF6B90B9A3B4F8493ull, 10, "weapon"},
};
constexpr int kMostCells = 14;

// What the native gets. `out` has room for kMostCells and is written whole.
void objectCells(uint64_t* out, uint64_t model, const float* at, uint32_t token);
void vehicleCells(uint64_t* out, uint64_t model, const float* at, float heading, uint32_t token);
void pedCells(uint64_t* out, uint64_t model, const float* at, float heading, uint32_t token);
void giveCells(uint64_t* out, const VincoRef& ped, uint32_t weapon, uint32_t token);

// Fixed places from the start of the game.
constexpr uint64_t kHold = 0x381A110;   // (holder, task): the engine keeps the task, holder[0] gets its handle
constexpr uint64_t kLetGo = 0x205D410;  // (holder): only for a task that is done

struct Seams {  // the hook leaves them as they are
    void* const* (*threadSlots)();  // the storage slots of this thread
    uint64_t (*now)();              // ms, never goes back
};
extern Seams seams;
void forgetAll();  // as if the hook had just started. Tests only: tasks under way stay held

}  // namespace vinco::tasks
