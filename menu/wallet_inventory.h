#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// Wallet cash through the game's inventory, for game build 1794606036 only.
//
// Source: the user's FearLess Cheat Engine table "gta6_v6.5.CT" ("Give Cash"). It does not use a
// native: it takes the local CPed* from a global, asks the inventory system for the ped's
// inventory (by the 32-bit id at CPed+0x9C) and adds CURRENCY_CASH items to it. Checked against
// larp-image-b99f876b74d4a77f.dll (PE timestamp 1794606036): .text ends at 0x5F40966 as the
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

// Code bytes expected at the RVAs (build 1794606036). A mismatch blocks the call.
constexpr std::uint8_t kBuildCheckBytes[] = {0xB1, 0x01, 0x83, 0xCE, 0x08, 0xE8, 0x49, 0xEA, 0x40, 0x03};
constexpr std::uint8_t kInvGetBytes[] = {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0,
                                         0x74, 0x09, 0x48, 0x8B, 0x40, 0x18, 0x48, 0x83, 0xC4, 0x28, 0xC3};
// "test r9,r9 / jg body / mov eax,[TXN_NONE] / mov [rdx],eax / ret": amount <= 0 only writes TXN_NONE.
constexpr std::uint8_t kInvAddItemsBytes[] = {0x4D, 0x85, 0xC9, 0x0F, 0x8F, 0xA7, 0x7E, 0xCC, 0x01,
                                              0x8B, 0x05, 0x41, 0x04, 0x94, 0x09, 0x89, 0x02, 0xC3};

// ---- Second source: oakboat/gta6master (MIT, same build 1794606036, static analysis) ----------
// Its "cash owner" 0x02EDE700 is `mov rax,[0x0AB56E38]` (our kRvaLocalPed) + `mov ecx,[rax+0x9C]` +
// jump to 0x004DD470, whose bytes equal kInvGetBytes: both sources resolve the same inventory.
constexpr std::uintptr_t kRvaInvBalance = 0x00B1EF00;    // int64 balance(inventory, item, account)
constexpr std::uintptr_t kRvaWeaponSubmit = 0x02EE4C60;  // weapon inventory request (game's own equip path)
constexpr std::uint32_t kBalanceAccount = 0x96F2DE61u;   // 3rd argument exactly as gta6master passes it (meaning unverified)
constexpr std::uint32_t kInventoryWeaponOffset = 0x190;  // inventory+0x190: first argument of the weapon submit
constexpr std::uint32_t kWeaponReason = 0xE5191663u;     // reason the game's own caller sets (+0x70)
constexpr std::uint32_t kWeaponSlotKey = 0xA1212100u;    // slot key as gta6master sets it (+0x78)
constexpr std::uint32_t kWeaponAmmo = 100;               // ammo quantity with the weapon (gta6master allows 1..999)

// Prologue bytes read from larp-image-b99f876b74d4a77f.dll at the RVAs (build 1794606036).
constexpr std::uint8_t kInvBalanceBytes[] = {0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00,
                                             0x48, 0x89, 0xCE, 0x89, 0x54, 0x24, 0x2C};
constexpr std::uint8_t kWeaponSubmitBytes[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57,
                                               0x55, 0x53, 0x48, 0x81, 0xEC, 0xD8, 0x00, 0x00, 0x00};

// The 0x90-byte request of the game's own equip caller (RVA 0x033C65C8), layout as in gta6master.
struct alignas(16) WeaponRequest {
    std::uint8_t reserved[0x28]{};
    std::uint64_t slotOverride = 0x100000001ull;
    std::uint8_t context[0x34]{};
    std::uint32_t weapon = 0;       // +0x64
    std::uint32_t sourceContext = 0;
    std::uint32_t sourceInventory = 0;
    std::uint32_t reason = kWeaponReason;  // +0x70
    std::uint32_t ammo = 0;                // +0x74
    std::uint32_t slotKey = kWeaponSlotKey;  // +0x78
    std::uint32_t reservedAfterSlot = 0;
    std::uint8_t flags[16]{};  // +0x80..+0x8F (flags, then the rest of the 0x90 bytes)
};
static_assert(offsetof(WeaponRequest, weapon) == 0x64 && offsetof(WeaponRequest, reason) == 0x70, "request layout");
static_assert(offsetof(WeaponRequest, ammo) == 0x74 && offsetof(WeaponRequest, flags) == 0x80, "request layout");
static_assert(sizeof(WeaponRequest) == 0x90, "request size");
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

}  // namespace vhwallet
