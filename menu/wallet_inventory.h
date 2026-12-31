#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// Wallet cash through the game's inventory, for game build 1794606036 only.
//
// The way is the one of "Give Cash" in a public table for a memory editor (CREDITS.md), below "the table". It uses no
// native: it takes the local CPed* from a global, asks the inventory system for the ped's
// inventory (by the 32-bit id at CPed+0x9C) and adds CURRENCY_CASH items to it. Checked against
// the game file (PE timestamp 1794606036): .text ends at 0x5F40966 as the
// table expects, the table's build-check bytes match, both functions start at the given RVAs and
// the add function reads TXN_NONE from exactly the RVA the table uses. The argument meaning is the
// table's; nothing beyond it is assumed.
//
// Nothing here touches game memory: the menu copies the values (VirtualQuery + ReadProcessMemory)
// and passes them to these checks. Calls happen only when every check passed.
namespace vhwallet {

constexpr std::uint32_t kGameBuild = 1794606036u;  // the build these RVAs belong to; which builds are supported at all: menu/compat.h

constexpr std::uintptr_t kRvaBuildCheck = 0x01BAE8BD;  // the table's "is this the right DLL" bytes
constexpr std::uintptr_t kRvaLocalPed = 0x0AB56E38;    // CPed* of the local player
constexpr std::uintptr_t kRvaPedPool = 0x0ABB6918;     // ped pool descriptor pointer
constexpr std::uintptr_t kRvaInvGet = 0x050AB0D0;      // inventory* (uint32 inventory id)
constexpr std::uintptr_t kRvaInvAddItems = 0x011FC930; // add items (see InvAddItemsFn)
constexpr std::uintptr_t kRvaTxnNone = 0x0AB3CD80;     // dword "no transaction" value

constexpr std::uint32_t kPedInventoryIdOffset = 0x9C;  // CPed+0x9C: id passed to kRvaInvGet
constexpr std::uint32_t kInventoryInnerOffset = 0x198; // inventory+0x198: first argument of add

constexpr std::uint32_t kCurrencyCash = 0x7C407083u;   // CURRENCY_CASH item hash (32-bit, as in the table)
constexpr std::uint32_t kItemAddReason = 0xBC9403C8u;  // ITEM_ADD_REASON hash (32-bit, as in the table)
constexpr std::int64_t kMaxAmount = 10000000;          // the table clamps to 0x989680

// The first bytes of these functions stand in game/first_bytes.h, longer stretches in wallet_code.h: a difference blocks the call.

// ---- The second way to the same inventory, read in the game file of build 1794606036 (who described it first: CREDITS.md) ----
// The game's own "cash owner" 0x02EDE700 is `mov rax,[0x0AB56E38]` (our kRvaLocalPed) + `mov ecx,[rax+0x9C]` +
// jump to 0x004DD470, whose bytes are those of kRvaInvGet: both ways end at the same inventory.
constexpr std::uintptr_t kRvaInvBalance = 0x00B1EF00;    // int64 balance(inventory, item, account)
constexpr std::uintptr_t kRvaWeaponSubmit = 0x02EE4C60;  // weapon inventory request (game's own equip path)
constexpr std::uint32_t kBalanceAccount = 0x96F2DE61u;   // 3rd argument; what it means is not known
constexpr std::uint32_t kInventoryWeaponOffset = 0x190;  // inventory+0x190: first argument of the weapon submit
constexpr std::uint32_t kWeaponReason = 0xE5191663u;     // reason the game's own caller sets (+0x70)
constexpr std::uint32_t kWeaponSlotKey = 0xA1212100u;    // slot key (+0x78)
constexpr std::uint32_t kWeaponAmmo = 100;               // rounds that come with the weapon (1 to 999 are allowed)

// The request the game's own code builds on its stack before it gives a weapon. What the two fields hold that are not named here is not
// known; everything else in the block is 0. The game reads 16 bytes at once in it: it has to lie on a multiple of 16.
struct alignas(16) WeaponRequest {
    std::uint8_t zero0[0x28] = {};
    std::uint64_t head = 0x0000000100000001ull;  // +0x28: two times 1, as the game sets it
    std::uint8_t zero1[0x34] = {};
    std::uint32_t weapon = 0;                    // +0x64: hash of the weapon
    std::uint8_t zero2[0x08] = {};
    std::uint32_t reason = kWeaponReason;        // +0x70
    std::uint32_t ammo = 0;                      // +0x74
    std::uint32_t slot = kWeaponSlotKey;         // +0x78
    std::uint8_t zero3[0x14] = {};
};
static_assert(sizeof(WeaponRequest) == 0x90 && alignof(WeaponRequest) == 16, "size of the game's request");
static_assert(offsetof(WeaponRequest, head) == 0x28 && offsetof(WeaponRequest, weapon) == 0x64 && offsetof(WeaponRequest, reason) == 0x70 &&
                  offsetof(WeaponRequest, ammo) == 0x74 && offsetof(WeaponRequest, slot) == 0x78,
              "places in the game's request");
using InvBalanceFn = std::int64_t (*)(std::uint64_t inventory, std::uint32_t item, std::uint32_t account);
using WeaponSubmitFn = void (*)(std::uint64_t inventoryWeapons, std::uint32_t* txn, WeaponRequest* request, void* callbacks);

// Signatures as the table calls them (Microsoft x64). The return values are not used by the table.
using InvGetFn = std::uint64_t (*)(std::uint32_t inventoryId);
struct AddResult {
    std::uint32_t txn;  // written by the game (TXN_NONE when nothing was added)
    std::uint8_t flag;  // 6th argument points here (the table passes &txn + 4)
    std::uint8_t pad[3];
};
static_assert(sizeof(AddResult) == 8 && offsetof(AddResult, flag) == 4, "matches the table's [rsp+40]/[rsp+44]");
using InvAddItemsFn = void (*)(std::uint64_t inventoryInner, AddResult* result, std::uint32_t itemHash,
                               std::uint64_t amount, std::uint32_t reason, std::uint8_t* flag);

inline bool bytesMatch(const std::uint8_t* got, std::size_t gotSize, const std::uint8_t* want, std::size_t wantSize) {
    return got && gotSize >= wantSize && std::memcmp(got, want, wantSize) == 0;
}

// Same range check as the table (>= 0x10000) plus the x64 user-mode limit.
inline bool plausiblePointer(std::uint64_t v) { return v >= 0x10000ull && v <= 0x00007FFFFFFEFFFFull; }

inline std::int64_t clampAmount(std::int64_t amount) {
    return amount <= 0 ? 0 : amount > kMaxAmount ? kMaxAmount : amount;
}

// Ped pool descriptor as the table reads it (pool_slot_of).
struct PedPool {
    std::uint64_t base = 0;    // +0x00 first slot
    std::uint32_t stride = 0;  // +0x08 bytes per slot
    std::uint32_t count = 0;   // +0x0C slots
    std::uint64_t flags = 0;   // +0x28 uint32 per slot
    std::uint32_t mask = 0;    // +0x30 bits a live slot must have
};

// Slot index of `ped` in `pool`, or -1 when it is not a slot start. Liveness (flags & mask) is
// checked by the caller with the copied flag word: see slotAlive.
inline std::int64_t pedSlot(std::uint64_t ped, const PedPool& pool) {
    if (!plausiblePointer(ped) || !plausiblePointer(pool.base) || !plausiblePointer(pool.flags)) return -1;
    if (pool.stride == 0 || pool.count == 0 || ped < pool.base) return -1;
    const std::uint64_t offset = ped - pool.base;
    if (offset % pool.stride) return -1;
    const std::uint64_t slot = offset / pool.stride;
    return slot < pool.count ? static_cast<std::int64_t>(slot) : -1;
}
inline bool slotAlive(std::uint32_t flagWord, std::uint32_t mask) { return (~flagWord & mask) == 0; }  // as the table

// ---- Topping up things of the bag ("Food and drinks: top up", menu/extra_rows.inc) ----
// How many are missing up to MOST. HAVE is what the game counts, and -1 when that cannot be read: then nothing is missing, for nobody
// knows what is there. Taken for "none", five of each were given on top of what you had.
constexpr int missingUpTo(int have, int most) { return have < 0 || have >= most ? 0 : most - have; }

}  // namespace vhwallet
