// Round 41 (2026-12-18): three features ported from ACDevkit/Kerosene v0.13.5-alpha (MIT, commit 82374acb; see
// third_party/LICENSE-Kerosene.txt). Included by menu.cpp inside its namespace, after armour.inc.
//
//   1. Give items (Arsenal > Give Items): any item of the game's catalog a story character keeps (STAKS cards,
//      treasures, magazines, food, boosts, tools ...), with a count. Booked with the game's own "add items" function
//      that the wardrobe rows already use (vhwallet::kRvaInvAddItems, confirmed in game for clothing). Catalog:
//      Kerosene's items_catalog.inc (1,627 items, generated there from catalog_sp.zmt), copied unchanged.
//   2. Customize weapon (Arsenal > Customize Weapon): the parts, finishes and camos of the gun in your hands, the way
//      Kerosene 0.13 does it (src/weaponmods.cpp): a gun is an item in the weapon locker with slots of its own; a part
//      is booked into the slot of the gun's base part with the game's inventory transaction (slot search, change,
//      commit; the add request of Maxello1's PR #122 when the slot is full), then fitted with
//      _INVENTORY_EQUIP_ITEM_WITH_GUID. Catalog: Kerosene's weapon_mods_catalog.inc (85 weapons), copied unchanged.
//   3. Fix game weather [Lab] (World > Weather): Kerosene's src/weatherfix.cpp (0.13.0/0.13.1) - the season follows
//      the story, weather a mission left forced is handed back, timed weather ends as the script asked (a 3-byte patch,
//      undone when off), holds more than a day ahead are cleared. Every address is checked against the instruction
//      that uses it before anything is read or written.
// Every game call runs under SEH; a fault switches the feature off for the session.

namespace vhgaragegame { bool sehCopyBytes(uint64_t address, void* out, std::size_t bytes); }
#include "kerosene_items_catalog.inc"
#include "kerosene_weapon_mods_catalog.inc"

namespace vhports {

// ---------------------------------------------------------------------------------------------------------------
// Inventory records (Kerosene src/inventory.cpp): +0x00 GUID, +0x10 item, +0x14 parent GUID, +0x24 slot,
// +0x28 worn / fitted, +0x38 child count.
// ---------------------------------------------------------------------------------------------------------------
constexpr uint64_t kGuidFromItem = 0xE7A37576779202C1ull, kGetItem = 0x3B546F7668FF1710ull,
                   kGetChild = 0xD4C7C4BB3265B7A0ull, kEquipByGuid = 0x7AD89F2F8CBCEE1Dull;
constexpr uint32_t kCharacterItem = 0x4F31C2D3u, kWardrobeItem = 0x350BCC77u, kWardrobeSlot = 0x3DABBFA7u;
constexpr uint32_t kBodyMale = 0x28B9713Fu, kBodyFemale = 0xF31883A7u;

struct alignas(16) Rec {
    uint8_t b[128] = {};
    uint32_t u32(int o) const { uint32_t v; memcpy(&v, b + o, 4); return v; }
    uint32_t item() const { return u32(0x10); }
    uint32_t slot() const { return u32(0x24); }
    uint32_t kids() const { return std::min<uint32_t>(u32(0x38), 8192); }
    bool worn() const { return b[0x28] != 0; }
};
bool nativesOk() {
    for (uint64_t h : {kGuidFromItem, kGetItem, kGetChild, kEquipByGuid})
        if (!nativeExists(h)) return false;
    return true;
}
bool recOf(int inv, const uint64_t guid[2], Rec* r) {
    alignas(16) uint64_t g[4] = {guid[0], guid[1], 0, 0};
    *r = Rec{};
    return vh::invoke<BOOL>(kGetItem, inv, g, r->b, FALSE) != FALSE;
}
bool childOf(int inv, const uint64_t guid[2], uint32_t i, Rec* r) {
    alignas(16) uint64_t g[4] = {guid[0], guid[1], 0, 0};
    *r = Rec{};
    return vh::invoke<BOOL>(kGetChild, inv, g, static_cast<int>(i), r->b) != FALSE;
}
void guidOf(const Rec& r, uint64_t out[2]) { memcpy(out, r.b, 16); }
int equipGuid(int inv, const uint64_t guid[2], bool on, uint32_t reason) {
    alignas(16) uint64_t g[4] = {guid[0], guid[1], 0, 0};
    return vh::invoke<int>(kEquipByGuid, inv, g, on ? TRUE : FALSE, reason);
}
// The root that holds both story characters, climbed to from the wardrobe.
bool rootOf(int inv, uint64_t root[2]) {
    alignas(16) uint64_t zero[4] = {}, g[4] = {};
    if (!vh::invoke<BOOL>(kGuidFromItem, inv, zero, kWardrobeItem, kWardrobeSlot, g)) return false;
    Rec r;
    for (int up = 0; up < 16 && recOf(inv, g, &r); ++up) {
        if (!(r.u32(0x14) | r.u32(0x18) | r.u32(0x1C) | r.u32(0x20))) break;
        memcpy(g, r.b + 0x14, 16);
    }
    root[0] = g[0], root[1] = g[1];
    return true;
}
// The character node of the character you are: the one whose wardrobe holds your body item (as armour.inc finds it).
bool characterNode(int inv, uint64_t out[2]) {
    const int who = bodyWho();
    if (who < 0) return false;
    uint64_t root[2];
    if (!rootOf(inv, root)) return false;
    Rec r;
    if (!recOf(inv, root, &r)) return false;
    const uint32_t body = who ? kBodyFemale : kBodyMale;
    for (uint32_t i = 0; i < r.kids() && i < 64; ++i) {
        Rec c;
        if (!childOf(inv, root, i, &c) || c.item() != kCharacterItem) continue;
        uint64_t cg[2];
        guidOf(c, cg);
        for (uint32_t j = 0; j < c.kids() && j < 256; ++j) {
            Rec w;
            if (!childOf(inv, cg, j, &w) || w.item() != kWardrobeItem) continue;
            uint64_t wg[2];
            guidOf(w, wg);
            for (uint32_t n = 0; n < w.kids() && n < 8192; ++n) {
                Rec piece;
                if (childOf(inv, wg, n, &piece) && piece.item() == body) {
                    memcpy(out, cg, 16);
                    return true;
                }
            }
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------
// 1. Give items
// ---------------------------------------------------------------------------------------------------------------
int g_itemCat = 0, g_itemAmount = 0, g_itemShow = 0;
const int kItemAmounts[] = {1, 5, 10, 25, 100};
bool g_itemsDirty = false, g_itemsFaulted = false;
struct ItemCheck { uint32_t item = 0; int before = 0, asked = 0; std::string name; ULONGLONG due = 0; };
std::vector<ItemCheck> g_itemChecks;

const CatItem* findItem(uint32_t hash) {
    for (const CatItem& c : kItems)
        if (c.hash == hash) return &c;
    return nullptr;
}
void giveItem(uint32_t item, const std::string& name) {
    using namespace vhwallet;
    if (g_itemsFaulted) return notify("Give items: switched off for this session after a fault (see the ViceHook log)");
    if (bodyWho() < 0) return notify("Give items: only as Jason or Lucia (not in a borrowed body)");
    const int amount = kItemAmounts[std::clamp(g_itemAmount, 0, 4)];
    uint64_t base = 0, inventory = 0;
    std::string why = localInventory("Give items", base, inventory);
    if (!why.empty()) return notify(why);
    if (!gameCodeMatches(base + kRvaInvAddItems, kInvAddItemsBytes, sizeof(kInvAddItemsBytes)))
        return notify("Give items: game code differs from build 1794606036 - nothing called");
    uint64_t inner = 0;
    if (!readGame(inventory + kInventoryInnerOffset, inner) || !plausiblePointer(inner))
        return notify("Give items: player inventory not available (load a save first)");
    AddResult result{};
    if (!readGame(base + kRvaTxnNone, result.txn)) return notify("Give items: game value not readable");
    const int before = wardrobeCount(item);
    const int fault = sehInvAddItem(reinterpret_cast<InvAddItemsFn>(base + kRvaInvAddItems), inner, &result, item,
                                    static_cast<uint64_t>(amount));
    char b[220];
    snprintf(b, sizeof(b), "ViceMenu: give item 0x%08X %s x%d (had %d) -> %s (txn 0x%08X)", item, name.c_str(), amount, before,
             fault ? "FAULTED" : "called", static_cast<unsigned>(result.txn));
    logLine(b);
    if (fault) {
        g_itemsFaulted = true;
        return notify("Give items: the game's add function faulted - switched off for this session");
    }
    g_itemChecks.push_back({item, before, amount, name, GetTickCount64() + 1200});
    notify("Give items: " + name + " x" + std::to_string(amount) + " requested");
}
void tickItemChecks() {
    const ULONGLONG now = GetTickCount64();
    for (size_t i = 0; i < g_itemChecks.size();) {
        if (now < g_itemChecks[i].due) { ++i; continue; }
        const ItemCheck c = g_itemChecks[i];
        g_itemChecks.erase(g_itemChecks.begin() + static_cast<std::ptrdiff_t>(i));
        const int after = wardrobeCount(c.item);
        char b[220];
        snprintf(b, sizeof(b), "ViceMenu: give item 0x%08X %s: %d -> %d (asked %d)", c.item, c.name.c_str(), c.before, after, c.asked);
        logLine(b);
        if (after > c.before) notify(c.name + ": you have " + std::to_string(after) + " now");
        else notify(c.name + ": the count did not change (the game may keep only one, or refused it)");
        g_itemsDirty = true;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// 2. Customize weapon (Kerosene src/weaponmods.cpp, src/wallet.cpp addItemTo / addItemAt)
// ---------------------------------------------------------------------------------------------------------------
constexpr uint32_t kLockerSlots[] = {0x7A78C04Du, 0xB0D77466u, 0x1D2757A5u};  // where the weapon locker keeps guns
bool lockerSlot(uint32_t s) { return s == kLockerSlots[0] || s == kLockerSlots[1] || s == kLockerSlots[2]; }
struct Part { uint64_t guid[2] = {}, parent[2] = {}; uint32_t item = 0, slot = 0, rootSlot = 0; int depth = 0; bool fitted = false; };
struct Gun { int inv = -1; uint64_t guid[2] = {}; uint32_t weapon = 0, slot = 0; int copies = 0; std::vector<Part> parts; };

const WmWeapon* catalogWeapon(uint32_t weapon) {
    for (const WmWeapon& w : kWmWeapons)
        if (w.weapon == weapon) return &w;
    return nullptr;
}
// The gun in the character's inventory: of every copy, a carried one marked equipped, else a carried one, else any.
bool readGun(uint32_t weapon, Gun* g, std::string* why) {
    *g = Gun{};
    g->weapon = weapon;
    if (!nativesOk()) return *why = "inventory natives missing", false;
    g->inv = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(me());
    if (g->inv == 0 || g->inv == -1) return *why = "no inventory", false;
    uint64_t ch[2];
    if (!characterNode(g->inv, ch)) return *why = "only as Jason or Lucia", false;
    struct Copy { uint64_t g[2]; uint32_t slot; bool worn; };
    std::vector<Copy> copies;
    struct Node { uint64_t g[2]; int depth; };
    std::vector<Node> stack{{{ch[0], ch[1]}, 0}};
    int visited = 0;
    while (!stack.empty() && visited < 30000) {
        const Node nd = stack.back();
        stack.pop_back();
        Rec cur;
        if (!recOf(g->inv, nd.g, &cur)) continue;
        for (uint32_t i = 0; i < cur.kids() && i < 512; ++i) {
            Rec c;
            if (!childOf(g->inv, nd.g, i, &c)) continue;
            ++visited;
            if (c.item() == weapon) {
                Copy k;
                guidOf(c, k.g);
                k.slot = c.slot();
                k.worn = c.worn();
                if (copies.size() < 64) copies.push_back(k);
                continue;
            }
            if (c.kids() && nd.depth < 6) {
                Node k;
                guidOf(c, k.g);
                k.depth = nd.depth + 1;
                stack.push_back(k);
            }
        }
    }
    if (copies.empty()) return *why = "this weapon is not in your inventory", false;
    int pick = -1;
    for (size_t i = 0; i < copies.size() && pick < 0; ++i) if (lockerSlot(copies[i].slot) && copies[i].worn) pick = static_cast<int>(i);
    for (size_t i = 0; i < copies.size() && pick < 0; ++i) if (lockerSlot(copies[i].slot)) pick = static_cast<int>(i);
    if (pick < 0) pick = 0;
    memcpy(g->guid, copies[static_cast<size_t>(pick)].g, 16);
    g->slot = copies[static_cast<size_t>(pick)].slot;
    g->copies = static_cast<int>(copies.size());
    struct Q { uint64_t g[2]; int depth; uint32_t rootSlot; };
    std::vector<Q> todo{{{g->guid[0], g->guid[1]}, 0, 0}};
    while (!todo.empty() && g->parts.size() < 256) {
        const Q q = todo.back();
        todo.pop_back();
        Rec cur;
        if (!recOf(g->inv, q.g, &cur)) continue;
        for (uint32_t i = 0; i < cur.kids() && i < 128; ++i) {
            Rec k;
            if (!childOf(g->inv, q.g, i, &k)) continue;
            Part p;
            p.item = k.item();
            p.slot = k.slot();
            p.fitted = k.worn();
            p.depth = q.depth;
            guidOf(k, p.guid);
            p.parent[0] = q.g[0], p.parent[1] = q.g[1];
            p.rootSlot = q.depth == 0 ? p.slot : q.rootSlot;
            g->parts.push_back(p);
            if (q.depth < 2 && k.kids()) todo.push_back({{p.guid[0], p.guid[1]}, q.depth + 1, p.rootSlot});
        }
    }
    return true;
}
// The gun's base part: the standard one in the gun's own slot, else a fitted one there, else any there.
const Part* basePart(const Gun& g) {
    const WmWeapon* w = catalogWeapon(g.weapon);
    const uint32_t slot = w ? w->baseSlot : 0, standard = w ? w->basePart : 0;
    const Part *std_ = nullptr, *fitted = nullptr, *any = nullptr;
    for (const Part& p : g.parts) {
        if (p.depth != 0 || (slot && p.slot != slot)) continue;
        if (standard && p.item == standard && !std_) std_ = &p;
        if (p.fitted && !fitted) fitted = &p;
        if (!any) any = &p;
    }
    return std_ ? std_ : fitted ? fitted : any;
}
// What `slot` holds where it counts (on the base part, or the gun's own slot), the fitted one first.
const Part* partIn(const Gun& g, uint32_t slot) {
    const WmWeapon* w = catalogWeapon(g.weapon);
    const uint32_t bs = w ? w->baseSlot : 0;
    const Part* base = basePart(g);
    auto counts = [&](const Part& p) {
        if (p.slot != slot) return false;
        if (bs && slot == bs) return p.depth == 0;
        if (!base) return true;
        return p.depth == 1 && p.parent[0] == base->guid[0] && p.parent[1] == base->guid[1];
    };
    for (const Part& p : g.parts) if (counts(p) && p.fitted) return &p;
    for (const Part& p : g.parts) if (counts(p)) return &p;
    return nullptr;
}
// `item` as a direct child of `owner` (in `slot` unless 0), the fitted one first.
bool childIn(int inv, const uint64_t owner[2], uint32_t item, uint32_t slot, Part* out) {
    Rec r;
    if (!recOf(inv, owner, &r)) return false;
    bool found = false;
    for (uint32_t i = 0; i < r.kids() && i < 256; ++i) {
        Rec c;
        if (!childOf(inv, owner, i, &c) || c.item() != item || (slot && c.slot() != slot)) continue;
        guidOf(c, out->guid);
        out->slot = c.slot();
        out->item = item;
        out->fitted = c.worn();
        found = true;
        if (out->fitted) break;
    }
    return found;
}

// addItemTo: one item booked into a slot of the given owner, through the game's own transaction (the steps our bank
// deposit takes, vhbank). The slot search writes owner GUIDs with the two words of each half swapped.
uint64_t swapWords(uint64_t v) { return (v << 32) | (v >> 32); }
int sehAddItemTo(uint64_t base, uint64_t inventory, uint64_t query, uint32_t item, const uint64_t parent[2], uint32_t slotType,
                 int* offered) {
    using namespace vhbank;
    *offered = 0;
    __try {
        if (!reinterpret_cast<ReadyFn>(base + kRvaReady)(*reinterpret_cast<const uint32_t*>(inventory + 0x0C),
                                                         *reinterpret_cast<const uint64_t*>(inventory + 0x10)))
            return 1;
        const uint32_t none = *reinterpret_cast<const uint32_t*>(base + vhwallet::kRvaTxnNone);
        uint32_t transaction = none;
        SlotList slots;
        slots.capacity = 4;
        slots.count = 0;
        slots.data = slots.own;
        const bool found = reinterpret_cast<FindSlotsFn>(base + kRvaFindSlots)(query, item, 1, &slots, nullptr, nullptr) != 0;
        const uint64_t want[2] = {swapWords(parent[0]), swapWords(parent[1])};
        alignas(16) uint8_t slotCopy[kSlotSize] = {};
        uint32_t slotId = 0;
        int64_t slotFits = 0;
        for (uint32_t k = 0; found && slots.data && k < slots.count && k < 256; ++k) {
            const uint8_t* slot = slots.data + k * kSlotSize;
            uint64_t owner[2];
            memcpy(owner, slot, 16);
            const uint32_t id = *reinterpret_cast<const uint32_t*>(slot + 0x30);
            ++*offered;
            const bool mine = (owner[0] == want[0] && owner[1] == want[1]) || (owner[0] == parent[0] && owner[1] == parent[1]);
            if (!id || (slotType && id != slotType) || slotId || !mine) continue;
            memcpy(slotCopy, slot, kSlotSize);
            slotId = id;
            slotFits = *reinterpret_cast<const int64_t*>(slot + 0x20);
        }
        if (slots.data && slots.data != slots.own) reinterpret_cast<FreeFn>(base + kRvaFree)(slots.data);
        if (!slotId) return 5;
        if (slotFits <= 0) return 6;
        uint64_t tx = reinterpret_cast<NewTransactionFn>(base + kRvaNewTransaction)(query, kPayReason, 0, 0);
        if (!tx) return 2;
        alignas(16) uint8_t change[0x200] = {};
        alignas(16) uint8_t id[16];
        memcpy(id, reinterpret_cast<const void*>(base + kRvaNoItemId), 16);
        reinterpret_cast<MakeChangeFn>(base + kRvaMakeChange)(change, item, 1, slotCopy, slotId, 0, kPayReason, id, 0, 1);
        reinterpret_cast<AddChangeFn>(base + kRvaAddChange)(tx, change, 0);
        reinterpret_cast<FreeChangeFn>(base + kRvaFreeChange)(change);
        if (*reinterpret_cast<const uint32_t*>(tx + kTxChangesOff))
            reinterpret_cast<CommitFn>(base + kRvaCommit)(query, &transaction, &tx);
        else
            (*reinterpret_cast<DeleteTransactionFn**>(tx))[3](tx, 1);
        return transaction != none ? 0 : 3;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 4;
    }
}

// addItemAt: the build's add-item request with a parent GUID and a slot (Maxello1's PR #122 to Kerosene, MIT): the
// engine builds and submits its own transaction. Every RVA is checked against the game's bytes first; the inventory's
// mutex is held around it.
struct AddRequestFields {
    uint32_t reason = 0xE4DF46D5u;  // joaat("default")
    uint32_t reserved[6] = {};
    uint32_t item = 0;
    int32_t quantity = 0;
    uint32_t parent[4] = {};
    uint32_t slot = 0;
    uint32_t flags = 0;
    uint32_t options = 0;
    uintptr_t additionalData = 0;
};
static_assert(offsetof(AddRequestFields, quantity) == 0x20 && offsetof(AddRequestFields, parent) == 0x24 &&
              offsetof(AddRequestFields, slot) == 0x34 && offsetof(AddRequestFields, additionalData) == 0x40, "add request layout");
constexpr uint64_t kAddManager = 0x0A922BD8, kAddMutex = 0x0AAD44E0, kAddLock = 0x00004B40, kAddUnlock = 0x04D9DAB0;
constexpr uint64_t kAddFind = 0x00B44D50, kAddConstruct = 0x05A76220, kAddFill = 0x03EA46A0, kAddValidate = 0x03EA4B70;
constexpr uint64_t kAddThread = 0x055DB994, kAddSubmit = 0x0583D700, kAddSubmitImpl = 0x01B111B0, kAddDestroy = 0x00BFE920;
struct AddSig { uint64_t rva; uint8_t b[12]; };
constexpr AddSig kAddSigs[] = {
    {kAddFind, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB1, 0x00, 0x78}},
    {kAddConstruct, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC}},
    {kAddFill, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x8B, 0x01, 0x48, 0x8D, 0x5C}},
    {kAddValidate, {0x48, 0x83, 0xEC, 0x28, 0x89, 0xCA, 0xB1, 0x01, 0xE8, 0xA3, 0x13, 0x01}},
    {kAddThread, {0x45, 0x33, 0xC0, 0x33, 0xC9, 0x41, 0x8D, 0x50, 0x02, 0xE9, 0x52, 0x1B}},
    {kAddSubmit, {0xE9, 0xAB, 0x3A, 0x2D, 0xFC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
    {kAddSubmitImpl, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00}},
    {kAddDestroy, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48}},
    {kAddLock, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28}},
    {kAddUnlock, {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8, 0x00, 0x00}},
};
int sehAddItemAt(uint64_t base, int invId, uint32_t item, const uint64_t parent[2], uint32_t slot) {
    __try {
        void* const mutex = reinterpret_cast<void*>(base + kAddMutex);
        reinterpret_cast<void (*)(void*)>(base + kAddLock)(mutex);
        int r = 1;
        __try {
            void* const manager = *reinterpret_cast<void* const*>(base + kAddManager);
            void* const inventory = manager ? reinterpret_cast<void* (*)(void*, int)>(base + kAddFind)(manager, invId) : nullptr;
            if (!inventory) {
                r = -1;
            } else {
                AddRequestFields f;
                memcpy(f.parent, parent, 16);
                f.item = item;
                f.quantity = 1;
                f.slot = slot;
                if (reinterpret_cast<bool (*)(uint32_t)>(base + kAddValidate)(f.reason)) {
                    alignas(16) uint8_t request[0x200] = {};
                    reinterpret_cast<void (*)(void*)>(base + kAddConstruct)(request);
                    reinterpret_cast<void (*)(const AddRequestFields*, void*)>(base + kAddFill)(&f, request);
                    reinterpret_cast<void (*)()>(base + kAddThread)();
                    const uint32_t none = *reinterpret_cast<const uint32_t*>(base + vhwallet::kRvaTxnNone);
                    uint32_t id = none;
                    reinterpret_cast<void (*)(void*, uint32_t*, const void*, bool)>(base + kAddSubmit)(inventory, &id, request, false);
                    reinterpret_cast<void (*)(void*)>(base + kAddDestroy)(request);
                    r = id == none ? 1 : 0;
                }
            }
        } __finally {
            reinterpret_cast<void (*)(void*)>(base + kAddUnlock)(mutex);
        }
        return r;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 4;
    }
}

int g_wmSlot = 0, g_wmClick = 0;
bool g_wmDirty = false, g_wmFaulted = false;
uint32_t g_wmWeapon = 0;  // the weapon in hand the page shows
ULONGLONG g_wmNextRead = 0;
Gun g_wmGun;               // read when the page is built
bool g_wmGunOk = false;
std::string g_wmGunWhy;

// A fitting in steps over frames, so the menu never waits: book -> find it on the gun -> fit -> check -> redraw.
struct Fit {
    int stage = 0;  // 0 idle, 1 waiting for the booked part, 2 waiting for fitted, 3 redraw the gun
    uint32_t weapon = 0, part = 0, slot = 0, before = 0;
    uint64_t owner[2] = {};
    Part found;
    std::string name, steps;
    bool takeOff = false;
    int tries = 0;
    ULONGLONG next = 0;
} g_fit;

void fitDone(const std::string& text) {
    char b[300];
    snprintf(b, sizeof(b), "ViceMenu: customize weapon: %s 0x%08X on 0x%08X slot 0x%08X (held 0x%08X): %s; %s", g_fit.takeOff ? "take off" : "fit",
             g_fit.part, g_fit.weapon, g_fit.slot, g_fit.before, text.c_str(), g_fit.steps.c_str());
    logLine(b);
    notify(g_fit.name + ": " + text);
    g_fit.stage = 0;
    g_wmDirty = true;
}
void startFit(uint32_t part, uint32_t slot, const std::string& name, bool takeOff) {
    if (g_wmFaulted) return notify("Customize weapon: switched off for this session after a fault (see the ViceHook log)");
    if (g_fit.stage) return notify("Customize weapon: the last part is still being fitted - a moment");
    const uint32_t weapon = wsReadWeaponInHand();
    if (!weapon) return notify("Customize weapon: take the weapon in your hands first");
    Gun g;
    std::string why;
    if (!readGun(weapon, &g, &why)) return notify("Customize weapon: " + why);
    g_fit = {};
    g_fit.weapon = weapon, g_fit.part = part, g_fit.slot = slot, g_fit.name = name, g_fit.takeOff = takeOff;
    const Part* had = slot ? partIn(g, slot) : nullptr;
    g_fit.before = had ? had->item : 0;
    if (takeOff) {
        const Part* on = partIn(g, slot);
        if (!on || on->item != part || !on->fitted) return notify(name + ": not fitted on this gun");
        const int r = equipGuid(g.inv, on->guid, false, 0);
        g_fit.steps = "equip(off) answered " + std::to_string(r);
        g_fit.found = *on;
        g_fit.stage = 2;
        g_fit.next = GetTickCount64() + 100;
        return;
    }
    const WmWeapon* w = catalogWeapon(weapon);
    const uint32_t gunSlot = w ? w->baseSlot : 0;
    const Part* base = basePart(g);
    const bool onGun = !base || (slot && slot == gunSlot);
    if (onGun) memcpy(g_fit.owner, g.guid, 16);
    else memcpy(g_fit.owner, base->guid, 16);
    Part f;
    if (childIn(g.inv, g_fit.owner, part, slot, &f)) {  // booked already: only fit it
        g_fit.found = f;
        g_fit.steps = "on the gun already";
        g_fit.stage = 2;
        g_fit.tries = 0;
        if (!f.fitted) g_fit.steps += ", equip answered " + std::to_string(equipGuid(g.inv, f.guid, true, f.slot));
        g_fit.next = GetTickCount64() + 50;
        return;
    }
    uint64_t gameBase = 0, inventory = 0;
    why = localInventory("Customize weapon", gameBase, inventory);
    if (!why.empty()) return notify(why);
    for (const vhbank::Sig& sg : vhbank::kSigs)
        if (!gameCodeMatches(gameBase + sg.rva, sg.b, sizeof(sg.b))) return notify("Customize weapon: game code differs - nothing changed");
    uint64_t query = 0;
    if (!readGame(inventory + vhwallet::kInventoryInnerOffset, query) || !vhwallet::plausiblePointer(query))
        return notify("Customize weapon: player inventory not available (load a save first)");
    int offered = 0;
    int r = sehAddItemTo(gameBase, inventory, query, part, g_fit.owner, slot, &offered);
    g_fit.steps = "transaction " + std::to_string(r) + ", " + std::to_string(offered) + " slots offered";
    if ((r == 6 || r == 3) && slot) {  // slot full or not taken: the add request names parent and slot
        bool sigs = true;
        for (const AddSig& s : kAddSigs) sigs = sigs && gameCodeMatches(gameBase + s.rva, s.b, sizeof(s.b));
        if (sigs) {
            const int at = sehAddItemAt(gameBase, g.inv, part, g_fit.owner, slot);
            g_fit.steps += ", add request " + std::to_string(at);
            if (at == 4) r = 4;
            else if (at == 0) r = 0;
        } else {
            g_fit.steps += ", add request: code differs";
        }
    }
    if (r == 4) {
        g_wmFaulted = true;
        return fitDone("the game's inventory call faulted - switched off for this session");
    }
    if (r != 0) return fitDone(r == 5 ? "the gun has no slot for this part" : "the game did not take it");
    g_fit.stage = 1;
    g_fit.tries = 0;
    g_fit.next = GetTickCount64() + 100;
}
void tickFit() {
    if (!g_fit.stage || GetTickCount64() < g_fit.next) return;
    g_fit.next = GetTickCount64() + 100;
    const int inv = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(me());
    if (g_fit.stage == 1) {
        Part f;
        if (childIn(inv, g_fit.owner, g_fit.part, g_fit.slot, &f)) {
            g_fit.found = f;
            if (!f.fitted) g_fit.steps += ", equip answered " + std::to_string(equipGuid(inv, f.guid, true, f.slot));
            g_fit.stage = 2;
            g_fit.tries = 0;
        } else if (++g_fit.tries > 20) {
            fitDone("booked, but it never showed on the gun");
        }
        return;
    }
    if (g_fit.stage == 2) {
        Rec rec;
        const bool on = recOf(inv, g_fit.found.guid, &rec) && rec.worn();
        if (on == !g_fit.takeOff) {
            if (!g_fit.takeOff) {  // one fitted part a slot: what the slot held before comes off (the game keeps it)
                Gun now;
                std::string why;
                int offs = 0;
                if (readGun(g_fit.weapon, &now, &why))
                    for (const Part& o : now.parts)
                        if (o.slot == g_fit.found.slot && o.fitted && (o.guid[0] != g_fit.found.guid[0] || o.guid[1] != g_fit.found.guid[1])) {
                            equipGuid(now.inv, o.guid, false, 0);
                            ++offs;
                        }
                g_fit.steps += ", " + std::to_string(offs) + " taken off";
            }
            g_fit.stage = 3;
            return;
        }
        if (++g_fit.tries > 10) fitDone(g_fit.takeOff ? "still on" : "booked but not fitted");
        return;
    }
    // Put the gun away and draw it again, so the game builds what you see from its parts.
    if (wsReadWeaponInHand() == g_fit.weapon) {
        WEAPON::SET_CURRENT_PED_WEAPON(me(), 0x5595784Fu, TRUE, 0, FALSE, FALSE, 0);  // unarmed
        WEAPON::SET_CURRENT_PED_WEAPON(me(), g_fit.weapon, TRUE, 0, FALSE, FALSE, 0);
    }
    fitDone(g_fit.takeOff ? "taken off" : "fitted");
}

// ---------------------------------------------------------------------------------------------------------------
// 3. Fix game weather (Kerosene src/weatherfix.cpp). Addresses: the game's weather state on Xbox 1.0.2.1.
// ---------------------------------------------------------------------------------------------------------------
namespace wfix {
constexpr uint32_t kForced = 0x0AB461CC, kFrozen = 0x0AB461D0, kOver = 0x0AB461B0, kStayAfter = 0x0AB461C5,
                   kReleasing = 0x0AB461C6, kHold = 0x0AB461C8, kScripted = 0x0AB461E8, kOverride = 0x0AB46418,
                   kDayOffset = 0x0AB46140, kTimeOffset = 0x0AB46144, kSets = 0x0AB46538, kSetCount = 0x0AB46540,
                   kActiveSet = 0x0AB46548, kActiveCycle = 0x0AB4654C, kCondSlots = 0x09DF7A28, kCondTable = 0x09DF7A30,
                   kActivity = 0x09E40E38, kMission = 0x098F84A8, kAtmosMgr = 0x0856E340;
struct Ref { uint32_t insn; uint8_t dispAt, len; uint32_t target; };
constexpr Ref kRefs[] = {
    {0x02370F62, 2, 7, kFrozen},  {0x02370F9B, 2, 7, kForced},     {0x02370FA8, 2, 6, kActiveSet},
    {0x02370FAE, 3, 7, kSets},    {0x02370FB5, 2, 6, kActiveCycle}, {0x02371055, 2, 10, kHold},
    {0x02371079, 2, 6, kOverride}, {0x02370976, 2, 6, kScripted},   {0x02370ECF, 2, 6, kOver},
    {0x02370EEC, 3, 7, kStayAfter}, {0x02370E28, 2, 7, kReleasing}, {0x023710A9, 2, 6, kDayOffset},
    {0x023710C3, 4, 8, kTimeOffset}, {0x02370891, 4, 8, kSetCount}, {0x000FCE84, 3, 7, kCondSlots},
    {0x000FCE93, 3, 7, kCondTable}, {0x03E95DE0, 2, 6, kActivity},  {0x03EB0740, 2, 6, kMission},
    {0x017F9695, 3, 7, kAtmosMgr},
};
constexpr uint32_t kPatchRva = 0x03E95141, kStayArgRva = 0x03E950FF, kTimedCallRva = 0x03E95144, kTimedChangeRva = 0x02370EB0;
constexpr uint8_t kPatchOld[] = {0x41, 0xB0, 0x01};  // mov r8b, 1
constexpr uint8_t kPatchNew[] = {0x41, 0x88, 0xD8};  // mov r8b, bl
constexpr uint64_t kSetSeason = 0xA1AFF1EBFAAD1345ull, kSetWeather = 0x01F6A4A5A6E8B0E5ull, kFreeze = 0x247EEB5028B53208ull,
                   kClockEpoch = 0xED1BC94D87027417ull;
struct Stage { uint32_t cond; int rank; };
constexpr Stage kStages[] = {{0x98175B29u, 6}, {0x47B03A5Cu, 4}, {0x35C1167Eu, 3}, {0x63F7F2EBu, 2}, {0x01612DBBu, 1}};
const char* const kRankNames[] = {"Early winter", "Late winter", "Early spring", "Late spring",
                                  "Early summer", "Late summer", "Early autumn", "Late autumn"};

int g_state = 0;  // 0 unchecked, 1 ready, -1 not available
std::string g_why;
uint8_t* g_base = nullptr;
bool g_on = false, g_letGo = true, g_timedFix = true;
int g_seasonPick = 0;  // 0 follow the story, 1..8 a season
bool g_patched = false, g_patchSeen = false, g_patchFail = false;
ULONGLONG g_next = 0, g_readyAt = 0, g_nextSeason = 0, g_epochChanged = 0, g_lastTick = 0;
ULONGLONG g_missionEnd = 0, g_loadEnd = 0, g_storyAt = 0;
bool g_wasBusy = false, g_wasFaded = false;
int64_t g_lastEpoch = 0;
double g_held = 0;
uint64_t g_heldKey = ~0ull;
int g_seasons = 0, g_releases = 0, g_holds = 0, g_story = -1, g_setCount = 0;
ULONGLONG g_setTimes[8] = {};
std::string g_last;

bool readAt(uint64_t p, void* out, size_t n) { return p >= 0x10000 && vhgaragegame::sehCopyBytes(p, out, n); }
template <class T> T rd(uint32_t rva) { T v{}; readAt(reinterpret_cast<uint64_t>(g_base) + rva, &v, sizeof v); return v; }
template <class T> void wr(uint32_t rva, T v) { memcpy(g_base + rva, &v, sizeof v); }

bool writeCode(uint32_t rva, const uint8_t* bytes, size_t n) {
    void* at = g_base + rva;
    DWORD old = 0;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, bytes, n);
    DWORD tmp = 0;
    VirtualProtect(at, n, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}
bool ready() {
    if (g_state) return g_state > 0;
    g_state = -1;
    if (getGameVersion() != vhwallet::kGameBuild) { g_why = "only for game build 1794606036"; return false; }
    g_base = static_cast<uint8_t*>(getGameBase());
    if (!g_base) { g_why = "game image not found"; return false; }
    for (const Ref& r : kRefs) {
        int32_t disp = 0;
        if (!readAt(reinterpret_cast<uint64_t>(g_base) + r.insn + r.dispAt, &disp, 4) ||
            static_cast<uint32_t>(static_cast<int64_t>(r.insn) + r.len + disp) != r.target) {
            g_why = "the weather code is not where 1.0.2.1 has it";
            char b[128];
            snprintf(b, sizeof(b), "ViceMenu: weather fix: off - the instruction at 0x%X does not point at 0x%X", r.insn, r.target);
            logLine(b);
            return false;
        }
    }
    if (!nativeExists(kSetSeason) || !nativeExists(kSetWeather) || !nativeExists(kClockEpoch) || !nativeExists(kFreeze)) {
        g_why = "a weather native is missing";
        return false;
    }
    g_state = 1;
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: weather fix: ready (season %u part %u, forced %d, frozen %u, timed %d, hold %d)",
             rd<uint32_t>(kActiveSet), rd<uint32_t>(kActiveCycle), rd<int32_t>(kForced), unsigned(rd<uint8_t>(kFrozen)),
             rd<int32_t>(kOver), rd<int32_t>(kHold));
    logLine(b);
    return true;
}
bool patchContextOk() {
    uint8_t ctx[0x50];
    if (!readAt(reinterpret_cast<uint64_t>(g_base) + kStayArgRva, ctx, sizeof(ctx))) return false;
    static const uint8_t stay[] = {0x44, 0x89, 0xC3};
    int32_t rel = 0;
    memcpy(&rel, g_base + kTimedCallRva + 1, 4);
    return memcmp(g_base + kStayArgRva, stay, 3) == 0 && g_base[kPatchRva - 2] == 0x89 && g_base[kPatchRva - 1] == 0xC1 &&
           g_base[kTimedCallRva] == 0xE8 && static_cast<uint32_t>(static_cast<int64_t>(kTimedCallRva) + 5 + rel) == kTimedChangeRva;
}
void setPatch(bool on) {
    if (g_state <= 0) return;
    if (on && !g_patched) {
        if (!patchContextOk()) { g_patchFail = true; logLine("ViceMenu: weather fix: timed weather left alone - the code around it differs"); return; }
        if (memcmp(g_base + kPatchRva, kPatchNew, 3) == 0) { g_patchSeen = true; return; }
        if (memcmp(g_base + kPatchRva, kPatchOld, 3) != 0) { g_patchFail = true; logLine("ViceMenu: weather fix: timed weather - unexpected bytes, left alone"); return; }
        g_patched = writeCode(kPatchRva, kPatchNew, 3);
        if (!g_patched) g_patchFail = true;
        logLine(g_patched ? "ViceMenu: weather fix: timed weather now ends as the script asked (3 bytes patched)"
                          : "ViceMenu: weather fix: the 3-byte patch FAILED");
    } else if (!on && g_patched) {
        if (memcmp(g_base + kPatchRva, kPatchNew, 3) == 0) writeCode(kPatchRva, kPatchOld, 3);
        g_patched = false;
        logLine("ViceMenu: weather fix: timed weather back as the game has it");
    }
}
// VODKA's own "Dynamic weather fix" (launcher, off by default) writes the same 3 bytes before the game starts and
// hooks the game's weather update at 0x2370F50, which its Rain Fix hooks as well. Our fix stays usable (other
// layers lack it), and the row says when the layer acts on the weather too, so a jumping weather can be traced.
constexpr uint32_t kUpdateDynamicRva = 0x02370F50;
std::string layerNote() {
    if (g_state <= 0 || !g_base) return {};
    if (!g_patched && memcmp(g_base + kPatchRva, kPatchNew, 3) == 0)
        return "the layer's own weather fix is on as well (VODKA: Dynamic weather fix); switch one of them off if the weather jumps";
    uint8_t first = 0;
    if (readAt(reinterpret_cast<uint64_t>(g_base) + kUpdateDynamicRva, &first, 1) && first == 0xE9)
        return "the layer hooks the weather update as well (VODKA: Dynamic weather fix or Rain Fix)";
    return {};
}
int condState(uint32_t h) {
    const uint32_t slots = rd<uint32_t>(kCondSlots);
    const uint64_t table = rd<uint64_t>(kCondTable);
    if (!slots) return 0;
    if ((slots & (slots - 1)) || slots > (1u << 22)) return -1;
    const uint32_t mask = slots - 1;
    for (uint32_t i = h & mask, n = 0; n < slots; ++n, i = (i + 1) & mask) {
        uint32_t e = 0;
        if (!readAt(table + uint64_t(i) * 12, &e, 4)) return -1;
        if (e == h) return 1;
        if (!e) return 0;
    }
    return 0;
}
int storyRank() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_storyAt < 5000 && g_storyAt) return g_story;
    g_storyAt = now;
    g_story = 0;
    for (const Stage& s : kStages) {
        const int st = condState(s.cond);
        if (st < 0) { g_story = -1; break; }
        if (st) { g_story = s.rank; break; }
    }
    return g_story;
}
int seasonRank() {
    const uint32_t s = rd<uint32_t>(kActiveSet), c = rd<uint32_t>(kActiveCycle);
    return s < 4 && c < 2 ? static_cast<int>(s * 2 + c) : -1;
}
bool rankHashes(int rank, uint32_t* set, uint32_t* cycle) {
    const uint16_t count = rd<uint16_t>(kSetCount);
    const uint64_t sets = rd<uint64_t>(kSets);
    if (rank < 0 || rank > 7 || count < 4 || count > 16) return false;
    uint8_t e[0x18];
    if (!readAt(sets + uint64_t(rank / 2) * 0x18, e, sizeof e)) return false;
    uint64_t parts = 0;
    uint16_t n = 0;
    memcpy(set, e, 4);
    memcpy(&parts, e + 8, 8);
    memcpy(&n, e + 0x10, 2);
    if (n < 2 || n > 16 || !readAt(parts + uint64_t(rank % 2) * 0x28, cycle, 4)) return false;
    return *set && *cycle;
}
bool setSeason(int rank, const char* why) {
    uint32_t set = 0, cycle = 0;
    const int before = seasonRank();
    if (!rankHashes(rank, &set, &cycle)) return false;
    vh::invoke<void>(kSetSeason, set, cycle);
    const int after = seasonRank();
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: weather fix: season %s -> %s (%s)%s", before >= 0 ? kRankNames[before] : "?",
             after >= 0 ? kRankNames[after] : "?", why, after == rank ? "" : " NOT TAKEN");
    logLine(b);
    if (after != rank) return false;
    ++g_seasons;
    g_last = std::string("season set to ") + kRankNames[rank];
    return true;
}
bool busy() {
    if (rd<uint8_t>(kMission) || rd<uint8_t>(kActivity)) return true;
    const uint64_t mgr = rd<uint64_t>(kAtmosMgr);
    uint32_t presets = 0;
    return mgr && readAt(mgr + 4, &presets, 4) && presets > 0 && presets < 1000;
}
uint64_t lockKey() {
    const int32_t forced = rd<int32_t>(kForced), over = rd<int32_t>(kOverride);
    const bool frozen = rd<uint8_t>(kFrozen) != 0;
    if (forced < 0 && over < 0 && !frozen) return 0;
    return (uint64_t(uint32_t(forced)) << 32) ^ (uint64_t(uint32_t(over)) << 1) ^ (frozen ? 1 : 0) ^ 0x8000000000000000ull;
}
void letGo(const char* why) {
    const int32_t forced0 = rd<int32_t>(kForced), override0 = rd<int32_t>(kOverride);
    const bool frozen0 = rd<uint8_t>(kFrozen) != 0;
    if (frozen0) vh::invoke<void>(kFreeze, 0);
    if (override0 >= 0) MISC::CLEAR_OVERRIDE_WEATHER();
    if (rd<int32_t>(kOver) != -1 && rd<uint8_t>(kStayAfter)) wr<uint8_t>(kStayAfter, 0);
    if (rd<int32_t>(kForced) >= 0) MISC::CLEAR_WEATHER_TYPE_PERSIST();
    if (rd<int32_t>(kForced) >= 0 && rd<int32_t>(kOver) == -1) {
        const uint32_t h = MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME();
        if (h) vh::invoke<void>(kSetWeather, h, 1, 0, 0, 0.0f, 0, 0);
    }
    char b[220];
    snprintf(b, sizeof(b), "ViceMenu: weather fix: let go of a stuck weather (%s): forced %d -> %d, override %d -> %d, frozen %d -> %u",
             why, forced0, rd<int32_t>(kForced), override0, rd<int32_t>(kOverride), frozen0 ? 1 : 0, unsigned(rd<uint8_t>(kFrozen)));
    logLine(b);
    ++g_releases;
    g_last = "let go of a stuck weather";
    g_held = 0;
    g_heldKey = ~0ull;
}
void changed() {
    if (g_on && !ready()) {
        g_on = false;
        notify("Fix game weather: not available - " + g_why);
        return;
    }
    g_readyAt = GetTickCount64() + 5000;
    g_storyAt = 0;
    g_lastTick = 0;
    g_patchFail = false;
    setPatch(g_on && g_timedFix);
    g_held = 0;
    g_heldKey = ~0ull;
    logLine(g_on ? "ViceMenu: weather fix: on" : "ViceMenu: weather fix: off");
    if (g_on) {
        if (const std::string note = layerNote(); !note.empty()) logLine(("ViceMenu: weather fix: " + note).c_str());
    }
}
std::string statusText() {
    if (!g_on) return "off";
    if (!ready()) return "not available: " + g_why;
    const int s = seasonRank(), st = storyRank();
    std::string t = std::string("season ") + (s >= 0 ? kRankNames[s] : "?") + ", story " + (st >= 0 ? kRankNames[st] : "?");
    if (busy()) t += "; waiting: a mission or activity has the weather";
    else if (lockKey()) t += "; weather held by a script";
    t += "; " + std::to_string(g_seasons) + " season changes, " + std::to_string(g_releases) + " weathers let go, " +
         std::to_string(g_holds) + " holds cleared";
    if (const std::string note = layerNote(); !note.empty()) t += "; " + note;
    return t;
}
void tick() {
    if (!g_on) return;
    const ULONGLONG now = GetTickCount64();
    if (now < g_next) return;
    g_next = now + 1000;
    const double dt = g_lastTick && now > g_lastTick ? std::min(2.0, (now - g_lastTick) / 1000.0) : 1.0;
    g_lastTick = now;
    if (!ready()) { g_on = false; return; }
    if (g_timedFix != g_patched && !g_patchSeen && !(g_timedFix && g_patchFail)) setPatch(g_timedFix);
    const bool isBusy = busy();
    if (g_wasBusy && !isBusy) g_missionEnd = now;
    g_wasBusy = isBusy;
    const bool faded = CAM::IS_SCREEN_FADED_OUT() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
    if (g_wasFaded && !faded) g_loadEnd = now;
    g_wasFaded = faded;
    const int64_t epoch = vh::invoke<int>(kClockEpoch);
    if (epoch != g_lastEpoch) { g_lastEpoch = epoch; g_epochChanged = now; }
    const bool clockRuns = now - g_epochChanged < 5000;
    if (now < g_readyAt || faded || isBusy) { g_held = 0; return; }
    const bool scripted = rd<int32_t>(kScripted) != -1;
    const bool timed = rd<int32_t>(kOver) != -1 || rd<uint8_t>(kReleasing);
    const bool ours = g_weatherOwned || S.holdWeather;
    const int32_t hold = rd<int32_t>(kHold);
    if (hold > 0 && !scripted && !timed && epoch > 0) {
        const int64_t t = epoch + int64_t(rd<int32_t>(kDayOffset)) * 86400 + int64_t(rd<float>(kTimeOffset) * 86400.f);
        if (hold < t || hold > t + 86400) {
            wr<int32_t>(kHold, 0);
            ++g_holds;
        }
    }
    const int season = seasonRank();
    const uint64_t key = lockKey();
    const bool lockedByScript = key && !ours;
    if (season >= 0 && !scripted && !timed && !lockedByScript && now >= g_nextSeason) {
        int want = -1;
        if (g_seasonPick > 0) want = g_seasonPick - 1;
        else if (const int story = storyRank(); story > season) want = story;
        if (want >= 0 && want != season) {
            g_nextSeason = now + 10000;
            const bool loop = g_setCount >= 8 && now - g_setTimes[g_setCount & 7] < 600000;
            if (loop) {
                g_nextSeason = now + 600000;
                g_setCount = 0;
                logLine("ViceMenu: weather fix: the season keeps changing back - waiting 10 minutes");
            } else {
                g_setTimes[g_setCount & 7] = now;
                ++g_setCount;
                setSeason(want, g_seasonPick > 0 ? "picked" : "as the story stands");
            }
        }
    }
    if (!g_letGo || !lockedByScript || scripted || timed) { g_held = 0; g_heldKey = ~0ull; return; }
    if (key != g_heldKey) { g_heldKey = key; g_held = 0; }
    if (clockRuns) g_held += dt;
    const bool afterMission = g_missionEnd && now - g_missionEnd < 600000, afterLoad = g_loadEnd && now - g_loadEnd < 600000;
    const double target = afterMission ? 20.0 : afterLoad ? 30.0 : 180.0;
    if (g_held >= target) letGo(afterMission ? "after a mission" : afterLoad ? "after loading" : "left behind");
}
}  // namespace wfix

}  // namespace vhports

// ---------------------------------------------------------------------------------------------------------------
// Pages
// ---------------------------------------------------------------------------------------------------------------
std::string wmWeaponName(uint32_t hash) {
    const std::string n = wsWeaponName(hash);
    if (n.find("(no part list)") == std::string::npos) return n;
    for (const auto& w : vhweapons::kWeapons)
        if (w.hash == hash) return wsPretty(w.modelName);
    return n;
}

void buildItemsPage() {
    using namespace vhports;
    std::vector<Item> rows;
    std::vector<std::string> cats;
    for (const char* c : kItemCats) cats.push_back(c);
    g_itemCat = std::clamp(g_itemCat, 0, static_cast<int>(cats.size()) - 1);
    rows.push_back(described(choice("Category", &g_itemCat, cats, [](int) { g_itemsDirty = true; }),
        "The game's own item catalogue for what a story character keeps (1,627 items, from Kerosene 0.13's catalogue, MIT)."));
    rows.push_back(described(choice("Amount", &g_itemAmount, {"1", "5", "10", "25", "100"}),
        "How many a click gives. The game decides how many it keeps: for one-of-a-kind items it stays at one."));
    rows.push_back(described(choice("Show", &g_itemShow, {"All", "Only what I don't have"}, [](int) { g_itemsDirty = true; }),
        "Only what I don't have: items you hold none of (read with _INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID)."));
    size_t shown = 0;
    for (const CatItem& c : kItems) {
        if (c.cat != g_itemCat) continue;
        if (g_itemShow == 1 && wardrobeCount(c.hash) > 0) continue;
        const uint32_t item = c.hash;
        const std::string name = c.name;
        std::string desc = std::string(c.desc ? c.desc : "");
        if (c.group && c.group < std::size(kItemGroups)) desc = std::string(kItemGroups[c.group]) + (desc.empty() ? "" : " - " + desc);
        rows.push_back(risky(described(action(name, [item, name] { giveItem(item, name); }),
            (desc.empty() ? std::string() : desc + ". ") + "Item " + wsHex(item) + ". Given with the game's own add-items "
            "function (the one the wardrobe rows use); the count is read back after a second and logged."),
            "the item goes into your inventory and so into the save; there is no undo.",
            "Give " + name + "? It goes into your inventory and the save."));
        ++shown;
    }
    if (!shown) { Item i; i.label = "Nothing to show here"; i.description = "Every item of this category is in your inventory."; rows.push_back(i); }
    g_pages[ITEMS_P] = {"Give Items", std::move(rows)};
}

void buildWeaponCustomPage() {
    using namespace vhports;
    std::vector<Item> rows;
    auto info = [](std::string label, std::string d) { Item i; i.label = std::move(label); i.description = std::move(d); return i; };
    const uint32_t weapon = g_wmWeapon;
    const WmWeapon* w = catalogWeapon(weapon);
    g_wmGunOk = weapon && w && readGun(weapon, &g_wmGun, &g_wmGunWhy);
    rows.push_back(info("In hand: " + (weapon ? wmWeaponName(weapon) : std::string("nothing")),
        "Parts, finishes and camos for the gun in your hands, the game's own way (Kerosene 0.13, MIT): the part is booked "
        "into the gun's slot with the game's inventory transaction, then fitted with _INVENTORY_EQUIP_ITEM_WITH_GUID. "
        "Changes your gun in the save. Catalogue: 85 weapons."));
    if (!w) {
        rows.push_back(info(weapon ? "This weapon has no parts in the catalogue" : "Take a weapon in your hands",
                            "Only guns with part or finish slots in the game's item catalogue can be customized."));
        g_pages[WEAPON_CUSTOM_P] = {"Customize Weapon", std::move(rows)};
        return;
    }
    if (!g_wmGunOk) rows.push_back(info("Gun not read: " + g_wmGunWhy, "The gun must be in your own inventory, as Jason or Lucia."));
    std::vector<std::string> slots;
    for (uint16_t i = 0; i < w->count; ++i) {
        const WmSlot& s = kWmSlots[w->first + i];
        std::string kind = s.kind < std::size(kWmKinds) ? kWmKinds[s.kind] : "Slot";
        std::replace(kind.begin(), kind.end(), '|', ':');
        const Part* on = g_wmGunOk ? partIn(g_wmGun, s.slot) : nullptr;
        slots.push_back(kind + (on && on->fitted ? " *" : ""));
    }
    g_wmSlot = std::clamp(g_wmSlot, 0, static_cast<int>(slots.size()) - 1);
    rows.push_back(described(choice("Slot", &g_wmSlot, slots, [](int) { g_wmDirty = true; }),
        "The gun's part and finish slots (* = something fitted there)."));
    rows.push_back(described(choice("Click on a part", &g_wmClick, {"Fit it", "Take it off"}),
        "What a click on a part row does. Taking off keeps the part with the gun, unfitted."));
    const WmSlot& s = kWmSlots[w->first + static_cast<uint16_t>(g_wmSlot)];
    const Part* on = g_wmGunOk ? partIn(g_wmGun, s.slot) : nullptr;
    const uint32_t slot = s.slot;
    auto add = [&](uint32_t hash, std::string name, std::string d) {
        const bool fitted = on && on->item == hash && on->fitted;
        rows.push_back(risky(described(action((fitted ? "[ON] " : "") + name, [hash, slot, name] { startFit(hash, slot, name, g_wmClick == 1); }),
            d + " Part " + wsHex(hash) + ", slot " + wsHex(slot) + "."),
            "changes your gun in the save (parts stay with the gun).", ""));
    };
    if (s.palette >= 0 && static_cast<size_t>(s.palette) < std::size(kWmPalettes)) {
        const WmPalette& pl = kWmPalettes[s.palette];
        for (uint16_t i = 0; i < pl.count; ++i) {
            const WmFinish& f = kWmFinishes[pl.first + i];
            add(f.hash, std::string(f.name) + " " + std::to_string(i + 1), "A finish from the game's own palette.");
        }
    } else {
        for (uint16_t i = 0; i < s.count; ++i) {
            const WmPart& p = kWmParts[s.first + i];
            char stats[64];
            snprintf(stats, sizeof(stats), "  (H %+d A %+d R %+d)", p.handling, p.accuracy, p.range);
            add(p.hash, std::string(p.name) + ((p.handling | p.accuracy | p.range) ? stats : ""),
                std::string(p.flags & 1 ? "The standard part. " : "") + "Handling, accuracy and range change as shown.");
        }
    }
    g_pages[WEAPON_CUSTOM_P] = {"Customize Weapon", std::move(rows)};
}

// ---------------------------------------------------------------------------------------------------------------
// 2026-12-18: two more from Kerosene v0.13.5-alpha (MIT).
//   Fast health regeneration (Player & Vitals): Kerosene src/player.cpp regenTick, from SixEyedVixen's pull request
//   #68 - 1.5 s after the last hit, 1/25 of max health every 0.5 s (empty to full in about 13 s), never while dead.
//   The game's recharge multiplier native did nothing in game (Kerosene 2026-12-09), so it is not used. VINCO asks
//   IS_ENTITY_DEAD instead of IS_PED_DEAD_OR_DYING (see alivePed).
//   Police siren on any car (Vehicles > This vehicle): Kerosene src/siren.cpp, from Gamen0ut's pull request #70 - the
//   four parts every police preset shares are the siren; on a plain car or motorbike the horn then runs it. VINCO puts
//   them on with ViceHook.dll's addVehiclePart (the Workshop's routine, the game's own add); Kerosene's memory search
//   for parts the catalogue lacks is not ported, so a part the catalogue lacks is reported, not searched for.
// ---------------------------------------------------------------------------------------------------------------
namespace regen {
Ped g_ped;
int g_hp = 0;
ULONGLONG g_waitUntil = 0, g_next = 0;
void tick() {
    const ULONGLONG now = GetTickCount64();
    if (now < g_next) return;
    g_next = now + 500;
    const Ped p = me();
    if (!p.valid()) return;
    const int hp = ENTITY::GET_ENTITY_HEALTH(p), max = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
    if (!(p == g_ped)) g_ped = p, g_hp = hp;
    if (hp < g_hp) g_waitUntil = now + 1500;  // hit since the last step: wait first
    g_hp = hp;
    if (hp <= 0 || max <= 0 || hp >= max || now < g_waitUntil || ENTITY::IS_ENTITY_DEAD(p)) return;
    const int next = std::min(max, hp + std::max(1, max / 25));
    ENTITY::SET_ENTITY_HEALTH(p, next, Entity{}, FALSE, FALSE);  // as Heal does
    g_hp = next;
}
}  // namespace regen

namespace siren {
constexpr uint32_t kParts[] = {0x4FD248B1u, 0xE98F6CA0u, 0xECEABCD5u, 0x8B99F1D5u};
using GetParts = int (*)(Vehicle, uint32_t*, int);
using PartCall = BOOL (*)(Vehicle, uint32_t);

int countOn(GetParts get, const Vehicle& v) {
    std::vector<uint32_t> ids(4096);
    const int n = get(v, ids.data(), static_cast<int>(ids.size()));
    if (n < 0) return -1;
    int on = 0;
    for (int i = 0; i < std::min(n, 4096); ++i)
        for (uint32_t k : kParts) on += ids[static_cast<size_t>(i)] == k;
    return on;
}

void toggleOnMyVehicle() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Police siren: get in a car or on a motorbike first");
    HMODULE dll = GetModuleHandleW(L"ViceHook.dll");
    const auto get = dll ? reinterpret_cast<GetParts>(GetProcAddress(dll, "getVehicleParts")) : nullptr;
    const auto add = dll ? reinterpret_cast<PartCall>(GetProcAddress(dll, "addVehiclePart")) : nullptr;
    const auto remove = dll ? reinterpret_cast<PartCall>(GetProcAddress(dll, "removeVehiclePart")) : nullptr;
    if (!get || !add || !remove) return notify("Police siren: needs the ViceHook.dll of 2026-12-13 or newer");
    const int before = countOn(get, v);
    if (before < 0) return notify("Police siren: the vehicle's parts could not be read");
    const bool takeOff = before == 4;
    int done = 0;
    for (uint32_t k : kParts) done += (takeOff ? remove(v, k) : add(v, k)) ? 1 : 0;
    const int after = countOn(get, v);
    char line[200];
    snprintf(line, sizeof(line), "ViceMenu: siren: %s, %d of 4 calls taken, siren parts on the car %d -> %d",
             takeOff ? "remove" : "add", done, before, after);
    logLine(line);
    if (takeOff) return notify(after == 0 ? "Police siren removed" : "Police siren: " + std::to_string(after) + " of 4 parts are still on (log)");
    if (after == 4) return notify("Police siren on: press the horn to switch it on and off");
    notify("Police siren: only " + std::to_string(std::max(after, 0)) + " of 4 parts went on - the game's catalogue lacks "
           "the others on this vehicle (log)");
}
}  // namespace siren

void buildPortPages() {
    buildItemsPage();
    buildWeaponCustomPage();
}

void tickPorts(int activePage) {
    using namespace vhports;
    tickItemChecks();
    tickFit();
    wfix::tick();
    if (g_fastRegen) regen::tick();
    if (g_hideFog) {
        static ULONGLONG next = 0;
        if (GetTickCount64() >= next) {
            next = GetTickCount64() + 2000;
            vh::invoke<void>(0x1B95E258670B3C14ull, TRUE);  // MAP SET_MINIMAP_HIDE_FOW (VISE 0.7, rage.tools: bool -> void)
        }
    }
    const ULONGLONG now = GetTickCount64();
    if (activePage == WEAPON_CUSTOM_P && now >= g_wmNextRead) {
        g_wmNextRead = now + 1000;
        const uint32_t w = wsReadWeaponInHand();
        if (w != g_wmWeapon) { g_wmWeapon = w; g_wmSlot = 0; g_wmDirty = true; }
    }
    if (g_itemsDirty && activePage == ITEMS_P) { g_itemsDirty = false; buildItemsPage(); }
    if (g_wmDirty && activePage == WEAPON_CUSTOM_P) { g_wmDirty = false; buildWeaponCustomPage(); }
}
