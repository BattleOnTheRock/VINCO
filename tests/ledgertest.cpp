// The one booking module: its rules, then every booking against a made-up game. The numbers R1 to R32 are the requirements of the
// module's specification (chapter 4.2).   ledgertest <menu folder> <an empty folder> [<rounds of storm()> <seed>]
#include <windows.h>
#pragma warning(disable : 4324)  // what the game reads has to stand at a multiple of 16
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "../menu/game/image.h"
#include "../menu/game/ledger.h"
#include "../menu/host.h"
#include "../menu/money_queue.h"
#include "../menu/save_guard.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/stand_in.h"
#include "vinco/calls.h"

namespace fs = std::filesystem;
namespace image = vinco::image;
namespace ledger = vinco::ledger;
using ledger::Booked;
using ledger::Kind;
using vinco::Answer;
using vinco::Guid;
using vinco::Outcome;

// ---- The menu's side ----------------------------------------------------------------------------------------------------
namespace {
VincoHook g_table;
std::string g_notes, g_log, g_below;  // below: texts that name an amount below nothing
int g_who = 0;
bool g_saving = false, g_fadedOut = false, g_loading = false, g_switching = false, g_fadingIn = false, g_fadingOut = false;
uint64_t g_silent = 0;  // this native does not answer
uint64_t g_clock = 1000000;
Ped g_you{5, 6};
fs::path g_work, g_menu;
std::function<void(const std::string&)> g_onLog;  // for a test that has to act in the middle of something
std::string num(int64_t n) { return std::to_string(n); }
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
int times(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}
}  // namespace
namespace host {
void notify(const std::string& text) {
    g_notes += text + "\n";
    if (has(text, "$-")) g_below += text + "\n";
}
void logLine(const std::string& text) {
    g_log += text + "\n";
    if (g_onLog) g_onLog(text);
}
void logForNotify(const std::string& text) { g_log += text + "\n"; }
Ped me() { return g_you; }
int bodyWho() { return g_who; }
bool gameIsSaving() { return g_saving; }
bool nativeExists(uint64_t) { return true; }
std::string utf8Path(const fs::path& path) { return path.u8string(); }
}  // namespace host

namespace {

// ---- A made-up game -----------------------------------------------------------------------------------------------------
constexpr uint32_t kImageSize = 0xB06D000, kNone = 0xFFFFFFFF, kTable = 0x9000000, kDelete = 0x5000000;
struct Pages {  // the image: reserved as a whole, only some pages are there
    uint8_t* at = static_cast<uint8_t*>(VirtualAlloc(nullptr, kImageSize, MEM_RESERVE, PAGE_NOACCESS));
    ~Pages() { vtest::nobodyIn(at, kImageSize), VirtualFree(at, 0, MEM_RELEASE); }
    uint8_t* page(uint32_t rva, DWORD access = PAGE_READWRITE) { return VirtualAlloc(at + (rva & ~0xFFFu), 0x2000, MEM_COMMIT, access) ? at + rva : nullptr; }
    template <class T>
    void put(uint32_t rva, const T& value) { std::memcpy(page(rva), &value, sizeof value); }
};
struct Thing {  // as it stands in the game's memory
    uint8_t bytes[0x90] = {};
    uint8_t definition[0x10] = {};
};
struct Entry {  // what the made-up game knows of one entry of a transaction
    uint32_t goods, slot, reason;
    int64_t amount;
    Guid owner, id;
};
struct Game {
    std::unique_ptr<Pages> pages = std::make_unique<Pages>();
    // Its memory
    alignas(16) uint8_t inv[0x400] = {}, bodies[0x40] = {}, body[4 * 0x200] = {}, transaction[0x400] = {}, inventories[0x40] = {};
    uint32_t flags[4] = {};
    uint8_t* query = inv;
    std::vector<ledger::Room> rooms;  // what findRoom offers for money and for a given owner
    std::map<uint32_t, int> space;    // goods without owner: how many more of each find room
    std::vector<std::unique_ptr<Thing>> stacks;  // money in the account
    std::unique_ptr<Thing> foreign;              // money in a place that is visited, but in another slot than the one that is asked for
    // What it says
    int64_t wallet = 1000, account = 50000, savings = 7, stash = 11, getterWallet = -100;
    std::map<uint32_t, int> bag;
    uint32_t usable = 1, number = 0x500;
    int adds = 1;        // 0: accepts no entry, -n: only the first n of a transaction
    bool quiet = false;  // says nothing when it accepts one
    std::set<uint32_t> picky, never;  // goods no entry is accepted for; goods with which it does not take the whole transaction
    bool opens = true, takes = true, removes = true, requests = true, requestTurned = true, books = true, known = true;
    // What happened
    std::string calls;
    std::vector<Entry> entries;
    std::vector<std::pair<Guid, int64_t>> removals;
    std::size_t entriesDone = 0, removalsDone = 0;  // those of earlier transactions
    int open = 0, committed = 0, deleted = 0, live = 0, grown = 0, freed = 0, wrongFree = 0, locks = 0, badOrder = 0;
    std::string faultIn;
    int faultAfter = 0;  // so many calls of it go well before
    bool forgets = false;  // storm(): what faulted while it was given back does not count as open any more, others book on
    uint64_t late = 0;     // ms from a booking to the moment its numbers show it
    std::vector<std::pair<uint64_t, std::function<void()>>> later;  // when, and what
    std::vector<uint8_t*> heap;
    ~Game() {
        for (uint8_t* p : heap) delete[] p;
    }
};
Game* g_game = nullptr;

void soon(std::function<void()> change) {
    if (g_game->late) g_game->later.push_back({g_clock + g_game->late, std::move(change)});
    else change();
}
void settle() {  // what has shown by now
    auto& later = g_game->later;
    while (!later.empty() && g_clock >= later.front().first) later.front().second(), later.erase(later.begin());
}
void call(const char* name) {
    Game& g = *g_game;
    settle();
    g.calls += g.calls.empty() ? name : std::string(" ") + name;
    if (g.faultIn != name || g.faultAfter-- > 0) return;
    if (g.forgets) {
        const std::string what = g.faultIn;
        if (what == "commit" || what == "delete") g.open = 0, g.entriesDone = g.entries.size(), g.removalsDone = g.removals.size();
        if (what == "dropEntry") g.live = 0;
        if (what == "heapFree") g.freed = g.grown;
        g.faultIn.clear(), g.faultAfter = 0;
    }
    RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
}
template <class T>
T at(const void* p, std::size_t offset) {
    T v;
    std::memcpy(&v, static_cast<const uint8_t*>(p) + offset, sizeof v);
    return v;
}
template <class T>
void put(void* p, std::size_t offset, const T& v) { std::memcpy(static_cast<uint8_t*>(p) + offset, &v, sizeof v); }
uint64_t address(const void* p) { return reinterpret_cast<uint64_t>(p); }

uint64_t inventoryOf(uint32_t id) { return call("inventoryOf"), id == 42 || !id ? address(g_game->inv) : 0; }  // 0 is a place in the game's table like any other
uint32_t usable(uint32_t first, uint64_t second) { return call("usable"), first == 0x77 && second ? g_game->usable : 0; }
uint64_t bucketRules(uint32_t bucket) { return call("bucketRules"), bucket == ledger::kWallet || bucket == ledger::kAccount || bucket == ledger::kSavings ? 0x20000ull + bucket : 0; }
uint64_t openOne(uint64_t query, uint32_t reason, uint8_t a, uint64_t b) {
    call("open");
    Game& g = *g_game;
    if (!g.opens) return 0;
    if (g.open || query != address(g.query) || a || b) ++g.badOrder;
    ++g.open;
    std::memset(g.transaction, 0, sizeof g.transaction);
    put(g.transaction, 0, address(g.pages->at + kTable)), put(g.transaction, 0x100, reason);
    return address(g.transaction);
}
uint8_t findRoom(uint64_t query, uint32_t goods, int64_t amount, void* list, uint64_t rules, uint64_t last) {
    call("findRoom");
    Game& g = *g_game;
    if (query != address(g.query) || last || (address(list) & 15) || at<uint32_t>(list, 0) != 4 || at<uint32_t>(list, 4) != 0 || at<uint64_t>(list, 8) != address(list) + 0x10) ++g.badOrder;
    std::vector<ledger::Room> rooms;
    if (rules || !g.space.count(goods)) rooms = g.rooms;
    else if (g.space[goods] > static_cast<int>(std::count_if(g.entries.begin(), g.entries.end(), [&](const Entry& e) { return e.goods == goods; }))) {
        ledger::Room r{};
        r.owner = {0x11, 0x22}, r.free = amount, r.slot = 0x33;
        rooms.push_back(r);
    }
    void* to = static_cast<uint8_t*>(list) + 0x10;
    if (rooms.size() > 4) {  // more than its own four places: from the game's heap
        g.heap.push_back(new uint8_t[rooms.size() * sizeof(ledger::Room)]);
        to = g.heap.back(), ++g.grown;
        put(list, 8, address(to)), put(list, 0, static_cast<uint32_t>(rooms.size()));
    }
    if (!rooms.empty()) std::memcpy(to, rooms.data(), rooms.size() * sizeof(ledger::Room));
    put(list, 4, static_cast<uint32_t>(rooms.size()));
    return !rooms.empty();
}
void makeEntry(void* entry, uint32_t goods, int64_t amount, uint64_t room, uint32_t slot, uint8_t a, uint32_t reason, const void* id, uint64_t b, uint8_t c) {
    call("makeEntry");
    Game& g = *g_game;
    if ((address(entry) & 15) || (address(id) & 15) || a || b || c != 1) ++g.badOrder;
    for (std::size_t i = 0; i < 0x240; ++i)
        if (static_cast<uint8_t*>(entry)[i]) { ++g.badOrder; break; }
    Entry* const e = new Entry{goods, slot, reason, amount, at<Guid>(reinterpret_cast<const void*>(room), 0), at<Guid>(id, 0)};
    put(entry, 0x100, address(e)), ++g.live;
}
uint8_t addEntry(uint64_t transaction, void* entry, uint8_t a) {
    call("addEntry");
    Game& g = *g_game;
    if (transaction != address(g.transaction) || g.open != 1 || a) ++g.badOrder;
    if (g.picky.count(reinterpret_cast<const Entry*>(at<uint64_t>(entry, 0x100))->goods)) return 0;
    if (g.adds == 0 || (g.adds < 0 && g.entries.size() + 1 > g.entriesDone + static_cast<std::size_t>(-g.adds))) return 0;
    g.entries.push_back(*reinterpret_cast<Entry*>(at<uint64_t>(entry, 0x100)));
    put(g.transaction, 0x16C, static_cast<uint32_t>(g.entries.size() - g.entriesDone));
    return g.quiet ? uint8_t{0} : uint8_t{1};
}
uint8_t addRemoval(uint64_t transaction, void* removal, uint8_t a) {
    call("addRemoval");
    Game& g = *g_game;
    if (transaction != address(g.transaction) || (address(removal) & 15) || a || at<uint32_t>(removal, 0x30) != ledger::kMoney || at<uint32_t>(removal, 0x10) != ledger::kReasonOut) ++g.badOrder;
    if (!g.removes) return 0;
    g.removals.push_back({at<Guid>(removal, 0x18), at<int64_t>(removal, 0x28)});
    return put(g.transaction, 0x16C, static_cast<uint32_t>(g.removals.size() - g.removalsDone)), static_cast<uint8_t>(1);
}
void dropEntry(void* entry) {
    call("dropEntry");
    if (const uint64_t e = at<uint64_t>(entry, 0x100)) delete reinterpret_cast<Entry*>(e), --g_game->live;
    put(entry, 0x100, uint64_t{0});
}
void bookAll() {
    Game& g = *g_game;
    if (!g.books) return;
    for (std::size_t i = g.entriesDone; i < g.entries.size(); ++i) {
        soon([&g, e = g.entries[i]] {
            if (e.goods == ledger::kMoney) g.account += e.amount;
            else g.bag[e.goods] += static_cast<int>(e.amount);
        });
    }
    for (std::size_t i = g.removalsDone; i < g.removals.size(); ++i)
        soon([&g, guid = g.removals[i].first, amount = g.removals[i].second] {
            g.account -= amount;
            for (auto& s : g.stacks)
                if (at<Guid>(s->bytes, 0x20) == guid) put(s->bytes, 0x18, at<int64_t>(s->bytes, 0x18) - amount);
        });
}
void commit(uint64_t query, uint32_t* number, uint64_t* transaction) {
    call("commit");
    Game& g = *g_game;
    if (query != address(g.query) || *number != kNone || *transaction != address(g.transaction) || g.open != 1) ++g.badOrder;
    --g.open;
    const bool spoilt = std::any_of(g.entries.begin() + static_cast<std::ptrdiff_t>(g.entriesDone), g.entries.end(), [&](const Entry& e) { return g.never.count(e.goods) != 0; });
    if (g.takes && !spoilt) ++g.committed, *number = ++g.number, bookAll();
    g.entriesDone = g.entries.size(), g.removalsDone = g.removals.size();
}
void deleteOne(uint64_t transaction, uint32_t how) {
    call("delete");
    Game& g = *g_game;
    if (transaction != address(g.transaction) || how != 1 || g.open != 1) ++g.badOrder;
    --g.open, ++g.deleted;
    g.entriesDone = g.entries.size(), g.removalsDone = g.removals.size();  // what was in it is gone
}
void heapFree(uint64_t p) {
    call("heapFree");
    Game& g = *g_game;
    const auto it = std::find(g.heap.begin(), g.heap.end(), reinterpret_cast<uint8_t*>(p));
    if (it == g.heap.end()) return void(++g.wrongFree);
    delete[] *it;
    g.heap.erase(it), ++g.freed;
}
uint64_t goodsInSlot(uint64_t things, uint16_t count, uint32_t goods, uint32_t slot) {
    for (uint16_t i = 0; i < count; ++i) {
        const uint64_t t = at<uint64_t>(reinterpret_cast<const void*>(things), i * 8u);
        const uint64_t d = at<uint64_t>(reinterpret_cast<const void*>(t), 0x38);
        if (at<uint32_t>(reinterpret_cast<const void*>(d), 8) == goods && (slot == ledger::kAnySlot || at<uint32_t>(reinterpret_cast<const void*>(t), 0x40) == slot)) return t;
    }
    return 0;
}
void visitorCopy() {}
void visitorEnd() {}
void walk(uint64_t inv, uint64_t rules, void* visitor) {
    call("walk");
    Game& g = *g_game;
    if (inv != address(g.inv) || rules != 0x20000ull + ledger::kAccount || (address(visitor) & 15) || at<uint64_t>(visitor, 0x58) != address(reinterpret_cast<void*>(&visitorCopy)) ||
        at<uint64_t>(visitor, 0x60) != address(reinterpret_cast<void*>(&visitorEnd)))
        ++g.badOrder;
    void* copy[2];  // the game keeps only 16 bytes of it
    std::memcpy(copy, visitor, sizeof copy);
    const auto step = reinterpret_cast<uint32_t (*)(void* const*, const uint8_t*, uint32_t)>(at<uint64_t>(visitor, 0x50));
    for (const auto& s : g.stacks) {
        const uint64_t things[1] = {address(s->bytes)};
        uint8_t element[0x18] = {};
        put(element, 0x08, address(things)), put(element, 0x10, static_cast<uint16_t>(1));
        if (step(copy, element, at<uint32_t>(s->bytes, 0x40)) != 1) ++g.badOrder;
    }
    if (g.foreign) {
        const uint64_t things[1] = {address(g.foreign->bytes)};
        uint8_t element[0x18] = {};
        put(element, 0x08, address(things)), put(element, 0x10, static_cast<uint16_t>(1));
        if (step(copy, element, 0x4321) != 1) ++g.badOrder;
    }
    uint8_t empty[0x18] = {};
    step(copy, empty, 0);
}
int64_t balance(uint64_t inv, uint32_t goods, uint32_t bucket) {
    call("balance");
    const Game& g = *g_game;
    if (inv != address(g.inv) || goods != ledger::kMoney) return -1;
    return bucket == ledger::kWallet ? g.wallet : bucket == ledger::kAccount ? g.account : bucket == ledger::kSavings ? g.savings : bucket == ledger::kStash ? g.stash : -1;
}
int64_t cashNow() { return call("cash"), g_game->getterWallet == -100 ? g_game->wallet : g_game->getterWallet; }
int64_t bothNow() { return call("both"), g_game->account + g_game->savings; }
int64_t stashNow() { return call("stash"), g_game->stash; }
int64_t totalNow() { return call("total"), g_game->wallet + g_game->account + g_game->savings + g_game->stash; }
void payIn(uint64_t query, void* paid, uint32_t goods, uint64_t amount, uint32_t reason, uint8_t* flag) {
    call("payIn");
    Game& g = *g_game;
    if (query != address(g.query) || at<uint32_t>(paid, 0) != kNone || address(flag) != address(paid) + 4 || reason != ledger::kReasonIn) ++g.badOrder;
    if (!g.takes) return;
    put(paid, 0, ++g.number), *flag = 1;
    if (g.books) soon([&g, goods, amount] { goods == ledger::kMoney ? g.wallet += static_cast<int64_t>(amount) : g.bag[goods] += static_cast<int>(amount); });
}
void payOut(uint64_t purse, uint32_t* number, uint32_t goods, int64_t amount, uint32_t reason, uint64_t last) {
    call("payOut");
    Game& g = *g_game;
    if (purse != address(g.inv) + 0x190 || *number != kNone || reason != ledger::kReasonUsedUp || last) ++g.badOrder;
    if (!g.takes) return;
    *number = ++g.number;
    if (g.books) soon([&g, goods, amount] { goods == ledger::kMoney ? g.wallet -= amount : g.bag[goods] -= static_cast<int>(amount); });
}
void lockTake(uint64_t lock) { call("lockTake"), g_game->locks += lock == address(g_game->pages->at) + 0xAAD44E0 ? 1 : 100; }
void lockGive(uint64_t) { call("lockGive"), --g_game->locks; }
uint64_t inventoryById(uint64_t all, uint32_t id) { return call("inventoryById"), all == address(g_game->inventories) && id == 42 && g_game->locks == 1 ? address(g_game->inv) : 0; }
uint8_t reasonKnown(uint32_t reason) { return call("reasonKnown"), static_cast<uint8_t>(g_game->known && reason == ledger::kReasonDefault); }
void newRequest(void* request) { call("newRequest"), g_game->badOrder += (address(request) & 15) != 0, put(request, 0x100, uint64_t{0}); }
const Guid g_gun{0x1111111122222222ull, 0x3333333344444444ull};
void fillRequest(void* fields, void* request) {
    call("fillRequest");
    const bool right = at<uint32_t>(fields, 0) == ledger::kReasonDefault && at<uint32_t>(fields, 0x1C) == 0xBEEF && at<int32_t>(fields, 0x20) == 1 && at<uint32_t>(fields, 0x34) == 0x99 && !at<uint64_t>(fields, 0x40);
    put(request, 0x08, right && at<Guid>(fields, 0x24) == (g_game->requestTurned ? g_gun.turned() : g_gun));
}
void thisThread() { call("thisThread"); }
void submit(uint64_t inventory, uint32_t* number, void* request, uint8_t a) {
    call("submit");
    if (inventory != address(g_game->inv) || *number != kNone || a) ++g_game->badOrder;
    if (g_game->requests && at<bool>(request, 0x08)) *number = ++g_game->number, ++g_game->bag[0xBEEF];
}
const std::map<uint32_t, void*> kFunctions = {
    {0x1BAE8BD, reinterpret_cast<void*>(&thisThread)}, {0x50AB0D0, reinterpret_cast<void*>(&inventoryOf)}, {0x0129270, reinterpret_cast<void*>(&usable)}, {0x3338D40, reinterpret_cast<void*>(&bucketRules)},
    {0x2EC2410, reinterpret_cast<void*>(&openOne)}, {0x08F8C70, reinterpret_cast<void*>(&findRoom)}, {0x2EBA520, reinterpret_cast<void*>(&makeEntry)}, {0x15A4F20, reinterpret_cast<void*>(&addEntry)},
    {0x1D82990, reinterpret_cast<void*>(&addRemoval)}, {0x0BFE920, reinterpret_cast<void*>(&dropEntry)}, {0x0DAABA0, reinterpret_cast<void*>(&commit)}, {0x4D9C130, reinterpret_cast<void*>(&heapFree)},
    {0x2EB7360, reinterpret_cast<void*>(&walk)}, {0x2EB6CA0, reinterpret_cast<void*>(&goodsInSlot)}, {0x08D04C0, reinterpret_cast<void*>(&visitorCopy)}, {0x0004380, reinterpret_cast<void*>(&visitorEnd)},
    {0x0B1EF00, reinterpret_cast<void*>(&balance)}, {0x11FC930, reinterpret_cast<void*>(&payIn)}, {0x11FC840, reinterpret_cast<void*>(&payOut)}, {0x11FC853, reinterpret_cast<void*>(&thisThread)},
    {0x0B7C9E0, reinterpret_cast<void*>(&cashNow)}, {0x0B7C910, reinterpret_cast<void*>(&bothNow)}, {0x0B7C990, reinterpret_cast<void*>(&stashNow)}, {0x0B7CA30, reinterpret_cast<void*>(&totalNow)},
    {0x0004B40, reinterpret_cast<void*>(&lockTake)}, {0x4D9DAB0, reinterpret_cast<void*>(&lockGive)}, {0x0B44D50, reinterpret_cast<void*>(&inventoryById)}, {0x3EA4B70, reinterpret_cast<void*>(&reasonKnown)},
    {0x5A76220, reinterpret_cast<void*>(&newRequest)}, {0x3EA46A0, reinterpret_cast<void*>(&fillRequest)}, {0x55DB994, reinterpret_cast<void*>(&thisThread)}, {0x583D700, reinterpret_cast<void*>(&submit)},
    {0x1B111B0, reinterpret_cast<void*>(&thisThread)}};
uint32_t g_missing = 0;  // this one is "changed by somebody"
uint64_t finder(uint32_t id) {
    const auto it = kFunctions.find(id);
    return it == kFunctions.end() || id == g_missing || !image::known() ? 0 : address(it->second);
}
uint64_t theClock() { return g_clock; }
int native(uint64_t id, const uint64_t* cells, int, uint64_t* result, uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    if (g_game) settle();
    if (id == g_silent) return VINCO_CALL_CUT_OFF;
    if (id == 0x20D007B80AB8D37Full) result[0] = g_fadedOut;
    if (id == 0x184772FFFD0C6410ull) result[0] = g_fadingOut;
    if (id == 0x005D10DBF313339Cull) result[0] = g_fadingIn;
    if (id == 0x6F9A64F38E2B40A7ull) result[0] = g_loading;
    if (id == 0xAD6886E212DF34E0ull) result[0] = g_switching;
    if (id == 0x5C09919CEC2DCB5Dull) result[0] = 77;
    if (id == 0x0368842118780FA2ull && cells[0] == 77 && g_game) result[0] = static_cast<uint32_t>(g_game->bag[static_cast<uint32_t>(cells[1])]);
    return VINCO_CALL_DONE;
}

void addStack(Game& g, int64_t count, uint32_t goods = ledger::kMoney) {
    auto t = std::make_unique<Thing>();
    const uint64_t n = g.stacks.size() + 1;
    put(t->definition, 8, goods), put(t->bytes, 0x18, count), put(t->bytes, 0x20, Guid{n, n + 100}), put(t->bytes, 0x38, address(t->definition)), put(t->bytes, 0x40, 0x4321u);
    g.stacks.push_back(std::move(t));
}
ledger::Room room(int64_t free, uint32_t slot = 0x33, Guid owner = {0x11, 0x22}) {
    ledger::Room r{};
    return r.owner = owner, r.free = free, r.slot = slot, r;
}
fs::path copiesIn() { return g_work / "mods" / "VINCO" / ledger::kCopiesFolder; }  // VINCO's own folder: nothing is made beside the saves
int savesMade() {
    int n = 0;
    std::error_code e;
    for (const auto& one : fs::directory_iterator(copiesIn(), e)) n += one.path().filename().wstring().rfind(L"saves.before-vinco-", 0) == 0;
    return n;
}
// A fresh game and a fresh session.
std::unique_ptr<Game> fresh(bool copied = true) {
    auto game = std::make_unique<Game>();
    Game& g = *(g_game = game.get());
    Pages& p = *g.pages;
    p.put(0xAB56E38, address(g.body + 0x200)), p.put(0xABB6918, address(g.bodies)), p.put(0xAB3CD80, kNone), p.put(0xABB6900, Guid{0xA1, 0xB2}), p.put(0xA922BD8, address(g.inventories)), p.put(0xAAD44E0, uint64_t{0});
    put(g.bodies, 0, address(g.body)), put(g.bodies, 8, 0x200u), put(g.bodies, 0xC, 4u), put(g.bodies, 0x28, address(g.flags)), put(g.bodies, 0x30, 0x6u);
    g.flags[1] = 0x7, put(g.body + 0x200, 0x9C, 42u);
    put(g.inv, 0x0C, 0x77u), put(g.inv, 0x10, uint64_t{0x55555}), put(g.inv, 0x198, address(g.inv));
    // The table of functions of a transaction, whose fourth one deletes it: a jump inside of the image
    p.put(kTable + 0x18, address(p.at + kDelete));
    uint8_t* const jump = p.page(kDelete, PAGE_EXECUTE_READWRITE);
    const uint8_t code[] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};  // mov rax, function; jmp rax
    std::memcpy(jump, code, sizeof code), put(jump, 2, address(reinterpret_cast<void*>(&deleteOne)));
    FlushInstructionCache(GetCurrentProcess(), jump, sizeof code);
    addStack(g, 50000);
    g.rooms = {room(1000000)};
    g_table.gameBase = p.at, g_table.gameSize = kImageSize, g_table.gameBuild = 1794606036u;
    g_who = 0, g_saving = g_fadedOut = g_loading = g_switching = g_fadingIn = g_fadingOut = false, g_missing = 0, g_silent = 0, g_you = {5, 6};
    ledger::startAnew(finder, theClock);
    g_clock += 1000000;
    if (copied) {  // the copy is a test of its own; here it is made once and out of the way
        std::string where;
        check("saves: copied for the test", ledger::copySaves(&where, L"test").empty(), g_log);
        std::error_code e;
        fs::remove_all(copiesIn() / fs::u8path(where), e);
    }
    g_notes.clear(), g_log.clear();
    return game;
}
// While it loads the menu's side has no body for you, and so nobody you are: host::bodyWho() says -1, not the last one.
void nobody(bool gone, int who = 0) { g_you = gone ? Ped{} : Ped{5, 6}, g_who = gone ? -1 : who; }
void load(bool on, int who = 0) { g_loading = on, nobody(on, who); }
void pass(uint64_t ms) {  // time goes by, with a tick every 50 ms
    for (const uint64_t end = g_clock + ms; g_clock < end; g_clock += 50) ledger::tick();
    settle();
}
std::string end(const Game& g) {
    return "open " + num(g.open) + ", committed " + num(g.committed) + ", deleted " + num(g.deleted) + ", entries alive " + num(g.live) + ", grown " + num(g.grown) + ", freed " + num(g.freed) + ", wrong frees " +
           num(g.wrongFree) + ", locks " + num(g.locks) + ", bad " + num(g.badOrder) + ", calls: " + g.calls;
}
bool tidy(const Game& g) { return g.open == 0 && g.live == 0 && g.grown == g.freed && !g.wrongFree && g.locks == 0 && !g.badOrder; }
bool booksNothing(const Game& g) { return !has(g.calls, "open") && !has(g.calls, "pay") && !has(g.calls, "commit") && !has(g.calls, "submit"); }

// ---- The rules alone ------------------------------------------------------------------------------------------------------
void amounts() {
    using namespace ledger;
    // R7: the wallet
    check("R7: into the wallet, what still fits", walletMove(20000, 0, 0).amount == 20000 && walletMove(20000, 19000, 19000).amount == 1000 && walletMove(1, 19999, 19999).amount == 1 && walletMove(5000000, 1, 1).amount == 19999);
    check("R7: a full wallet takes nothing", walletMove(1, 20000, 20000).outcome == Outcome::refused && walletMove(1, 25000, 25000).outcome == Outcome::refused);
    check("R7: out, never more than is there", walletMove(-1000, 1000, 1000).amount == 1000 && walletMove(-1001, 1000, 1000).outcome == Outcome::refused && walletMove(-20001, 90000, 90000).outcome == Outcome::refused);
    check("R7: nothing is nothing", walletMove(0, 1000, 1000).outcome == Outcome::nothing);
    // R11, R12
    check("R11: two readers that differ stop it", walletMove(1, 1000, 1001).outcome == Outcome::unreadable && walletMove(-1, 1000, 999).outcome == Outcome::unreadable && has(walletMove(1, 1000, 1001).text, "$1000, game getter $1001"));
    check("R12: a wallet that cannot be read stops it", walletMove(1, -1, 5).outcome == Outcome::unreadable && walletMove(1, 5, -1).outcome == Outcome::unreadable && walletMove(-1, -1, -1).outcome == Outcome::unreadable);
    // R8: the account
    check("R8: into the account, up to two millions", accountIn(100000, 0).amount == 100000 && accountIn(2000000, 1999000).amount == 1000 && accountIn(2000000, 0).amount == 2000000);
    check("R8: amounts that are none", accountIn(0, 5).outcome == Outcome::refused && accountIn(-5, 5).outcome == Outcome::refused && accountIn(2000001, 5).outcome == Outcome::refused);
    check("R8: a full account", accountIn(1, 2000000).outcome == Outcome::refused && accountIn(1, 3000000).outcome == Outcome::refused);
    check("R12: an account that cannot be read", accountIn(1, -1).outcome == Outcome::unreadable && accountOut(1, -1, {}).outcome == Outcome::unreadable);
    check("R12: account and savings apart, and their sum", accountHolds(100, 50, 150).holds == 100 && accountHolds(100, 50, 150).agree && accountHolds(100, 50, 170).holds == 170 && !accountHolds(100, 50, 170).agree &&
          accountHolds(-1, 50, 150).holds == -1 && accountHolds(100, 50, -1).holds == -1 && accountHolds(100, -1, 150).holds == 150);
    // R10: goods
    check("R10: goods, limits for a click and for a mod", goodsMove(100, 0, kPiecesPerClick).amount == 100 && goodsMove(101, 0, kPiecesPerClick).outcome == Outcome::refused && goodsMove(10, 0, kPiecesForMod).ok() &&
          goodsMove(11, 0, kPiecesForMod).outcome == Outcome::refused && goodsMove(-11, 50, kPiecesForMod).outcome == Outcome::refused && goodsMove(0, 5, 10).outcome == Outcome::nothing);
    check("R10: out only what is there", goodsMove(-3, 3, 10).amount == 3 && goodsMove(-4, 3, 10).outcome == Outcome::refused && goodsMove(-1, -1, 10).outcome == Outcome::unreadable && goodsMove(1, -1, 10).ok());
    check("limits: the numbers", kWalletLimit == 20000 && kAccountLimit == 2000000 && kPiecesInOne == 25 && kPiecesPerClick == 100 && kPiecesForMod == 10 && kMoneyRooms == 64 && kGoodsRooms == 256 && kMostStacks == 16 && kModCashIn == 5000);
}
void outOfStacks() {
    using namespace ledger;
    const auto stack = [](int64_t n) { return Stack{1, n, {static_cast<uint64_t>(n), 1}, 2}; };
    std::vector<Stack> one = {stack(100)};
    check("R9: one dollar always stays", accountOut(100, 100, one).amount == 99 && accountOut(5000, 100, one).amount == 99 && accountOut(99, 100, one).amount == 99 && accountOut(98, 100, one).amount == 98);
    check("R9: a single dollar is not taken", accountOut(1, 1, {stack(1)}).outcome == Outcome::refused && accountOut(1, 1, {}).outcome == Outcome::refused);
    check("R24: stacks that hold more than the account are not the account", accountOut(1, 99, one).outcome == Outcome::unreadable);
    auto t = takeFrom(one, 99);
    check("R9: the stack keeps its last dollar", t.size() == 1 && t[0].amount == 99);
    std::vector<Stack> many = {stack(10), stack(5000), stack(300), stack(20)};
    t = takeFrom(many, 4999);
    check("R25: the largest stack first, alone when it is enough", t.size() == 1 && many[t[0].stack].count == 5000 && t[0].amount == 4999);
    t = takeFrom(many, 5200);
    check("R25: several when it is not", t.size() == 2 && t[0].amount == 4999 && many[t[1].stack].count == 300 && t[1].amount == 201);
    t = takeFrom(many, 1000000);
    int64_t sum = 0;
    for (const Take& x : t) sum += x.amount;
    check("R25: all of them, and one dollar stays in total", t.size() == 4 && sum == 5329 && accountOut(1000000, 5330, many).amount == 5329, num(sum));
    check("R24: what counts as a stack", stackCounts(stack(5), kMoney, 5) && !stackCounts(stack(5), 0x1234, 5) && !stackCounts(stack(1), kMoney, 5) && !stackCounts(stack(6), kMoney, 5) && !stackCounts(Stack{1, 5, {}, 2}, kMoney, 5));
}
void rooms() {
    using namespace ledger;
    check("R19: a room counts with slot, owner and space", counts(room(5)) && !counts(room(0)) && !counts(room(-5)) && !counts(room(5, 0)) && !counts(room(5, 1, {0, 1})) && !counts(room(5, 1, {1, 0})));
    const std::vector<Share> s = spread(100, {room(0), room(30), room(50, 0), room(1000), room(5)});
    check("R8: an amount goes into the rooms, each at most what fits", s.size() == 2 && s[0].room == 1 && s[0].amount == 30 && s[1].room == 3 && s[1].amount == 70);
    check("R8: and less when there is not enough room", spread(100, {room(10), room(20)}).size() == 2 && spread(100, {}).empty());
    const Guid gun{0x1122334455667788ull, 0x99AABBCCDDEEFF00ull};
    check("room of an owner: in either spelling", roomOf(gun, 7, {room(1, 7), room(1, 7, gun)}).room == 1 && roomOf(gun, 7, {room(1, 7, gun.turned())}).room == 0);
    check("room of an owner: its slot", roomOf(gun, 7, {room(1, 8, gun)}).room == -1 && roomOf(gun, 0, {room(1, 8, gun)}).room == 0);
    check("room of an owner: there and full", roomOf(gun, 7, {room(0, 7, gun)}).room == -1 && roomOf(gun, 7, {room(0, 7, gun)}).full && !roomOf(gun, 7, {room(0, 8, gun)}).full);
    const BodyList list{0x10000, 0x200, 4, 0x1, 6};
    check("R3: your body is the start of an entry of the list", entryOf(0x10000, list) == 0 && entryOf(0x10600, list) == 3 && entryOf(0x10800, list) == -1 && entryOf(0x10601, list) == -1 && entryOf(0xFE00, list) == -1);
    check("R3: a list that is none", entryOf(0x10000, {0x10000, 0, 4, 1, 6}) == -1 && entryOf(0x10000, {0x10000, 0x200, 0, 1, 6}) == -1 && entryOf(0, {0, 0x200, 4, 1, 6}) == -1);
    check("R3: alive with all its bits", isAlive(7, 6) && !isAlive(4, 6) && !isAlive(7, 0));
}
void waiting() {
    using namespace ledger;
    const uint64_t t = 1000;
    const Kind all6[] = {Kind::wallet, Kind::account, Kind::goods, Kind::wardrobe, Kind::garage, Kind::parts};
    static_assert(std::size(all6) == ledger::kKinds);
    for (const Kind k : all6) {
        Gate gate;
        bool all = !gate.shut(t);
        gate.take(k, t);
        for (const Kind other : all6) all = all && !gate.allows(other, false, t + 1) && gate.allows(other, true, t + 1) == (other == k);
        check("R13: one booking at a time over all ways, kind " + num(static_cast<int>(k)), all && gate.shut(t + 1));
    }
    const auto shutFor = [&](Kind k, bool seen) {
        Gate gate;
        gate.take(k, t);
        if (seen) gate.seen();
        uint64_t n = 0;
        while (gate.shut(t + n)) ++n;
        return n == gate.opens(t) - t ? n : 0;
    };
    check("R14: wallet 1.5 s when it was read back, else 4 s", shutFor(Kind::wallet, true) == 1500 && shutFor(Kind::wallet, false) == 4000);
    check("R14: account 2.5 s and 5 s", shutFor(Kind::account, true) == 2500 && shutFor(Kind::account, false) == 5000);
    check("R14: goods 1.2 s", shutFor(Kind::goods, true) == 1200 && shutFor(Kind::goods, false) == 1200);

    GoodsLine line;
    line.add({1, 60, "a"}, 1, false, 5), line.add({2, 10, "b"}, 1, false, 5);
    auto p = line.next();
    check("R10: 25 pieces in one transaction", p.size() == 1 && p[0].count == 25);
    line.list[0].left = 10;
    p = line.next();
    check("R10: several goods share one", p.size() == 2 && p[0].count == 10 && p[1].count == 10);
    line.add({1, -3, "a"}, 2, true, 5), line.add({1, 1, "a"}, 3, true, 5);
    check("goods that wait: in and out apart", line.next().size() == 2);
    check("goods that wait: what comes in is not there yet", line.after(1, 5) == 5 && line.after(3, 5) == 5);
    line.drop(9), line.drop(9);
    p = line.next();
    check("goods that wait: out alone", p.size() == 1 && line.list[p[0].order].wish.count == -3 && line.list.front().since == 9);
    check("goods that wait: patience", !line.impatient(9 + 19999) && line.impatient(9 + 20000));
    GoodsLine crowd;
    for (int i = 0; i < 8; ++i) crowd.add({1, 1, ""}, 1, true, 0);
    check("goods that wait: eight of mods, 64 in all", !crowd.room(true, 1) && crowd.room(false, 56) && !crowd.room(false, 57));
    GoodsLine out;
    out.add({1, -3, ""}, 1, true, 0), out.add({1, -10, ""}, 2, true, 0), out.add({1, -1, ""}, 3, true, 0), out.add({2, -4, ""}, 4, true, 0);
    check("goods that wait: who wants more than there is takes none from the others", out.after(1, 5) == 1 && out.after(1, 14) == 0 && out.after(1, 2) == 1 && out.after(2, 4) == 0 && out.after(3, 7) == 7);

    vhqueue::Queue q;
    q.wait(-15000, 0);
    check("R15: what a wallet cannot pay takes nothing from it", q.after(1000) == 1000 && q.after(15000) == 0 && q.add(-50, 1000, 0).empty() && q.after(1000) == 950 && q.after(0) == 0);
    check("R15: but what it can pay does", !q.add(-951, 1000, 0).empty() && has(q.add(-951, 1000, 0), "($950 of $951)") && q.add(-950, 1000, 0).empty() && q.after(1000) == 0);
    vhqueue::Queue full;
    full.wait(5000, 0), full.wait(-500, 0);
    check("R15: no more goes in than the wallet holds", full.after(19000) == 19500 && full.after(25000) == 24500 && full.after(0) == 4500);
    for (int i = 0; i < 6; ++i) full.wait(-20000, 0);
    check("R15: eight wait, also of those nobody can judge yet", full.list.size() == 8 && !full.wait(-1, 0).empty() && full.list.size() == 8);
}
// Goods the game has taken and still counts: how many are really left?
void leaving() {
    using ledger::Leaving;
    constexpr uint64_t kLong = Leaving::kPatience;
    {
        Leaving l;
        check("leaving: nothing is on its way", !l.any() && l.left(1, 5, 0) == 5 && l.left(1, -1, 0) == -1);
        l.booked(1, 5, 5, 0);
        check("leaving: gone, whatever the count says", l.left(1, 5, 0) == 0 && l.left(1, 5, 300) == 0 && l.left(2, 5, 300) == 5);
        check("leaving: a count that cannot be read says nothing", l.left(1, -1, 400) == -1 && l.any());
        check("leaving: until it has shown", l.left(1, 0, 500) == 0 && !l.any() && l.left(1, 3, 600) == 3);
    }
    {
        Leaving l;  // two on their way: 2 of 5, then 1 of the 3 that stay
        l.booked(1, 5, 2, 0), l.booked(1, 5, 1, 1200);
        check("leaving: both are taken off", l.left(1, 5, 1300) == 2);
        check("leaving: one has shown, the other one not", l.left(1, 3, 1400) == 2 && l.any());
        check("leaving: and the other one", l.left(1, 2, 1500) == 2 && !l.any());
        l.booked(1, 5, 2, 0), l.booked(1, 5, 2, 0);
        check("leaving: both at once", l.left(1, 1, 100) == 1 && !l.any());
    }
    {
        Leaving l;
        l.booked(1, 5, 5, 0);
        check("leaving: found some more, they are yours", l.left(1, 8, 100) == 3 && l.left(1, 8, 200) == 3 && l.any());
        check("leaving: the fall counts, whatever else came", l.left(1, 3, 300) == 3 && !l.any());
        l.booked(1, 5, 2, 0);
        check("leaving: one that was eaten is not the booking", l.left(1, 4, 100) == 2 && l.any() && l.left(1, 2, 200) == 2 && !l.any());
        l.booked(1, 5, 2, 0);
        check("leaving: found and gone between two looks: fewer count, for a while", l.left(1, 5, 100) == 3 && l.left(1, 5, kLong - 1) == 3);
        check("leaving: and then those that are there", l.left(1, 5, kLong) == 5 && !l.any());
        l.booked(1, 6, 4, 0), l.booked(1, 6, 2, 1600);
        check("leaving: a large one that is half hidden is not the small one behind it", l.left(1, 3, 2150) == 0 && l.left(1, 5, 3250) == 0 && l.left(1, 3, 3700) == 0 && l.left(1, 3, 1600 + kLong) == 3 && !l.any());
        l.booked(1, 5, 1, 0), l.left(1, 10, 50), l.booked(1, 10, 1, 1200);
        check("leaving: when one has shown those before it have as well", l.left(1, 8, 1300) == 8 && !l.any());
        l.booked(1, 5, 2, 0), l.booked(2, 9, 1, 100), l.booked(1, 5, 1, 150);
        std::string asked;
        l.look([&](uint32_t goods) { return asked += num(goods) + " ", goods == 1 ? 2 : 9; }, 200);
        check("leaving: every tick each of them is looked at once", asked == "1 2 " && l.left(1, 4, 300) == 4 && l.left(2, 9, 300) == 8, asked);
    }
    {
        ledger::GoodsLine line;  // 9 there, 4 on their way out, the other 5 promised to one that waits; then one is found in the moment the 4 go
        line.leaving.booked(1, 9, 4, 0), line.add({1, -5, ""}, 1, true, 0);
        check("leaving: what was promised stays promised", line.left(1, 9, 100) == 0 && line.left(1, 6, 200) == 0 && line.left(1, 6, kLong) == 1);
        line.add({1, -10, ""}, 2, true, 0);
        check("leaving: who cannot be served takes nothing", line.left(1, 6, kLong) == 1 && line.left(2, 3, kLong) == 3);
    }
}
// Against a bag that shows it later, while more is found.
void leavingInAnyOrder() {
    std::mt19937 dice(3);
    const auto roll = [&dice](int n) { return static_cast<int>(dice() % static_cast<unsigned>(n)); };
    int more = 0, fewer = 0, looks = 0, all = 0;
    for (int round = 0; round < 3000; ++round) {
        ledger::Leaving l;
        std::vector<std::pair<int, int>> later;  // when, how many
        const int late = 100 * roll(31);
        int have = roll(12), next = 0;
        for (int t = 0; t < 12000; t += 50) {
            while (!later.empty() && t >= later.front().first) have -= later.front().second, later.erase(later.begin());
            if (!roll(25)) have += 1 + roll(2);
            int really = have;
            for (const auto& one : later) really -= one.second;
            const int left = static_cast<int>(l.left(1, have, static_cast<uint64_t>(t))), n = 1 + roll(4);
            ++looks, more += left > really, fewer += left < really;
            if (t >= next && !roll(4) && left >= n) l.booked(1, have, n, static_cast<uint64_t>(t)), later.push_back({t + late, n}), next = t + 1200, ++all;
        }
    }
    check("leaving: never more than there are, and seldom fewer", !more && all > 3000 && fewer * 5 < looks, num(more) + " times more, " + num(fewer) + " times fewer in " + num(looks) + " looks, " + num(all) + " bookings");
}
// The numbers of the account from a booking out on: which moment is it that a load has brought?
void moments() {
    using ledger::Past;
    {
        Past p;
        p.booked(100, 50, 0), p.read(150, 0), p.load(true);
        check("past: without money out there is nothing to remember", !p.any() && !p.stillThere());
        p.booked(1000, -300, 1000);
        check("past: out, not seen yet", p.openBefore() == 1000 && p.stillThere() == 300);
        p.read(1000, 1200);
        check("past: still the old number", p.openBefore() == 1000 && p.stillThere() == 300);
        p.read(690, 1400);
        check("past: gone, and ten dollars more", !p.openBefore() && !p.stillThere());
        p.booked(690, 500, 2000), p.read(1190, 2200), p.read(-1, 2300);
        p.load(true), p.read(1190, 9000);
        check("past: the same game after a load", !p.stillThere());
        p.load(true), p.read(1000, 10000);
        check("past: the save from before", p.stillThere() == 300);
        p.load(true), p.read(1000, 11000);
        check("past: twice", p.stillThere() == 300);
        p.load(true), p.read(700, 12000);
        check("past: and the newer one again", !p.stillThere());
        p.load(true), p.read(20, 13000);
        check("past: a number nobody knows is from an older save", p.stillThere() == 300);
        p.settled(200);
        check("past: what was kept back counts once", p.stillThere() == 100);
        p.expire(13000 + Past::kMinute - 1);
        check("past: for a minute", p.any() && p.stillThere() == 100);
        p.expire(13000 + Past::kMinute);
        check("past: and then no longer", !p.any() && !p.stillThere());
    }
    {
        Past p;
        p.booked(1000, -300, 0), p.seen(), p.load(false), p.read(650, 500);
        check("past: without a loading screen the game went on, and the return to life cost something", !p.stillThere());
        p.load(false), p.read(1010, 900);
        check("past: or it paid something in, however much", !p.stillThere());
        p.load(false), p.read(1000, 1200);
        check("past: but the very number from before is a save from before", p.stillThere() == 300);
        Past spent;
        spent.booked(1000, -300, 0);
        check("past: until it has shown nothing has left for BankLater", spent.forLater(1000) == 1000 && spent.forLater(1500) == 1500);
        spent.read(990, 300);
        check("past: whatever else was spent", spent.openBefore() == 1000 && spent.forLater(990) == 1000 && spent.forLater(-1) == -1);
        spent.read(690, 600);
        check("past: then the number itself counts", spent.forLater(690) == 690);
        Past open;
        open.booked(1000, -300, 0), open.load(false), open.read(1000, 300);
        check("past: the game may still book it", open.openBefore() == 1000 && open.stillThere() == 300);
        open.load(true), open.read(1000, 600);
        check("past: after a loading screen it does not", !open.openBefore() && open.stillThere() == 300);
        Past parts;
        parts.booked(1000, -300, 0), parts.read(1000, 6000), parts.settled(100), parts.expire(6000);
        check("past: a part was asked for, the rest is still there", parts.openBefore() == 1000 && parts.stillThere() == 200, num(parts.stillThere()));
        parts.read(790, 6500);
        check("past: and only the whole booking counts as leaving", parts.openBefore() == 1000 && parts.stillThere() == 200);
        parts.settled(200);
        check("past: until all of it was asked for", !parts.openBefore() && !parts.stillThere());
        Past hidden;
        hidden.booked(1000, -300, 0), hidden.read(1000, 100), hidden.away(), hidden.read(1000, 3000);
        check("past: nobody could look, and the number is the same: still there", hidden.openBefore() == 1000 && hidden.stillThere() == 300);
        hidden.away(), hidden.read(1500, 4000);
        check("past: another number: it has left, whatever was earned", !hidden.openBefore() && !hidden.stillThere());
        Past earned;
        earned.booked(1000, -300, 0), earned.read(1500, 100), earned.read(1200, 200);
        check("past: it leaves after something was earned", !earned.openBefore() && !earned.stillThere());
        Past never;
        never.booked(1000, -300, 0), never.read(1000, Past::kShows), never.away(), never.read(1500, 20000), never.read(1150, 20250);
        check("past: watched long enough it never leaves, whatever comes then", never.openBefore() == 1000 && never.stillThere() == 300);
        Past bills;  // one every half minute
        for (uint64_t t = 0; t < 20; ++t) bills.booked(100000 - static_cast<int64_t>(t) * 10, -10, t * 30000), bills.seen(), bills.expire(t * 30000);
        bills.load(true), bills.read(5, 19 * 30000);
        check("past: only the last minute counts", bills.stillThere() == 20, num(bills.stillThere()));
        bills.booked(5, -1, 20 * 30000), bills.seen(), bills.expire(20 * 30000), bills.booked(4, -1, 21 * 30000), bills.seen(), bills.expire(21 * 30000);
        check("past: also of what a load has brought back", !bills.stillThere(), num(bills.stillThere()));
    }
    // Against a game that saves and loads as it likes: what the numbers say is what happened. The amounts are large, so that no number comes twice.
    std::mt19937 dice(7);
    const auto roll = [&dice](int n) { return static_cast<int64_t>(dice() % static_cast<unsigned>(n)); };
    struct Now {
        int64_t holds, left;
    };
    int wrong = 0, loads = 0, back = 0;
    for (int round = 0; round < 2000; ++round) {
        Past p;
        Now now{1000000000 + roll(1000000000), 0};
        std::vector<Now> saves{now};
        int64_t taken = 0;
        for (int turn = 0; turn < 30; ++turn) {
            const uint64_t t = static_cast<uint64_t>(turn) * 1000;
            const int64_t amount = 1 + roll(90000000);
            switch (roll(6)) {
            case 0: p.booked(now.holds, -amount, t), now.holds -= amount, now.left += amount, taken += amount; break;
            case 1: p.booked(now.holds, amount, t), now.holds += amount; break;
            case 2: now.holds += roll(2) ? amount : -amount; break;
            case 3: saves.push_back(now); break;
            case 4: p.load(false); break;  // back to life, with everything as it was
            default: p.load(true), now = saves[static_cast<std::size_t>(roll(static_cast<int>(saves.size())))], ++loads;
            }
            p.read(now.holds, t);
            wrong += p.any() ? p.stillThere() != taken - now.left : taken != now.left;
            back += taken != now.left;
        }
    }
    check("past: in any order of bookings, saves and loads", !wrong && loads > 5000 && back > 5000, num(wrong) + " wrong, " + num(loads) + " loads, " + num(back) + " with money that came back");
}
void seen() {
    using ledger::Watch;
    Watch in{1000, 500, 90000, 1000};
    check("R29: not yet", !in.look(1000, 90000) && !in.look(-1, 90000));
    check("R29: there", in.look(1500, 90000));
    Watch spent{1000, 500, 90000, 1000};
    check("R29: spent before the look, but the step was seen", !spent.look(800, 90000) && spent.look(1300, 90000));
    Watch moved{1000, 500, 90000, 1000};
    check("R29: the money went on into the other purse", moved.look(1000, 90500));
    Watch out{1000, -500, 90000, 1000};
    check("R29: out", !out.look(1000, 90000) && !out.look(501, 90000) && out.look(500, 90000));
    Watch earned{1000, -500, 90000, 1000};
    check("R29: out while something came in", !earned.look(1300, 90000) && earned.look(800, 90000));
}

// ---- Bookings against the made-up game --------------------------------------------------------------------------------------
const std::string kMoneyIn = "inventoryOf usable bucketRules open findRoom makeEntry addEntry dropEntry commit";
ledger::Result moneyIn(int64_t amount) { return ledger::bookIn(address(g_game->inv), 0, {{ledger::kMoney, amount, ledger::kAccount, nullptr, 0}}, ledger::kReasonIn, Kind::account); }

void orderOfCalls() {
    {
        const auto g = fresh();
        const auto r = moneyIn(500);
        check("order: exactly the game's own", r.ok() && g->calls == kMoneyIn, g->calls);
        check("order: every argument as expected", tidy(*g) && g->committed == 1 && g->entries.size() == 1 && r.amount == 500 && r.rooms == 1 && r.number == g->number, end(*g));
        const Entry& e = g->entries[0];
        check("order: the entry", e.goods == ledger::kMoney && e.amount == 500 && e.slot == 0x33 && e.reason == ledger::kReasonIn && e.owner == Guid{0x11, 0x22} && e.id == Guid{0xA1, 0xB2});
    }
    {
        const auto g = fresh();
        g->rooms = {room(100), room(200), room(300), room(400), room(5000)};
        const auto r = moneyIn(1200);
        check("R18: a list that has grown is freed once, after its last use", r.ok() && tidy(*g) && g->grown == 1 && g->calls == "inventoryOf usable bucketRules open findRoom makeEntry addEntry dropEntry makeEntry addEntry dropEntry makeEntry addEntry dropEntry makeEntry addEntry dropEntry makeEntry addEntry dropEntry heapFree commit", end(*g));
        check("R8: five rooms, each its part", g->entries.size() == 5 && g->entries[3].amount == 400 && g->entries[4].amount == 200 && r.amount == 1200 && r.rooms == 5);
    }
    {
        const auto g = fresh();
        g->rooms.clear();
        const auto r = moneyIn(500);
        check("R17: no room, the transaction is deleted", r.what == Booked::full && r.amount == 0 && tidy(*g) && g->deleted == 1 && g->committed == 0 && g->calls == "inventoryOf usable bucketRules open findRoom delete", end(*g));
    }
    {
        const auto g = fresh();
        g->rooms.assign(100, room(1));
        const auto r = moneyIn(100);
        check("R19: at most 64 rooms for money", r.ok() && r.amount == 64 && r.rooms == 64 && tidy(*g), num(r.amount));
        const auto h = fresh();
        h->rooms.assign(300, room(1, 9, {1, 1})), h->rooms[255] = room(1, 7, g_gun), h->rooms[256] = room(1, 8, g_gun);
        check("R19: 256 for goods", ledger::bookIn(address(h->inv), 0, {{0xBEEF, 1, 0, &g_gun, 7}}).ok() && tidy(*h), end(*h));
        const auto i = fresh();
        i->rooms = h->rooms;
        check("R19: and not one more", ledger::bookIn(address(i->inv), 0, {{0xBEEF, 1, 0, &g_gun, 8}}).what == Booked::noRoom && tidy(*i));
    }
    for (const auto& [what, bad] : std::vector<std::pair<const char*, ledger::Room>>{{"slot", room(9, 0)}, {"first half of the owner", room(9, 1, {0, 5})}, {"second half of the owner", room(9, 1, {5, 0})}, {"space", room(0)}}) {
        const auto g = fresh();
        g->rooms = {bad};
        const auto r = moneyIn(5);
        check(std::string("R19: a room with a zero as its ") + what, !r.ok() && g->entries.empty() && tidy(*g) && g->deleted == 1, end(*g));
    }
    {
        const auto g = fresh();
        g->space = {{0xF00D, 3}};
        const auto r = ledger::bookIn(address(g->inv), 0, {{0xF00D, 5}});
        check("goods: one piece after the other, the room asked again", r.ok() && r.amount == 3 && r.each[0] == 3 && g->entries.size() == 3 && g->entries[2].amount == 1 && times(g->calls, "findRoom") == 4 && tidy(*g), end(*g));
        const auto h = fresh();
        h->space = {{1, 5}, {2, 5}, {3, 0}};
        const auto s = ledger::bookIn(address(h->inv), 0, {{1, 2}, {3, 2}, {2, 1}});
        check("goods: several in one transaction", s.ok() && s.amount == 3 && s.each == std::vector<int64_t>{2, 0, 1} && h->committed == 1 && tidy(*h), end(*h));
        const auto i = fresh();
        check("R10: 26 pieces are too many for one", ledger::bookIn(address(i->inv), 0, {{1, 26}}).what == Booked::notReady && i->calls.empty());
        check("goods: nothing to book", ledger::bookIn(address(i->inv), 0, {}).what == Booked::notReady && ledger::bookIn(address(i->inv), 0, {{1, 0}}).what == Booked::notReady && i->calls.empty());
    }
    {
        const auto g = fresh();
        g->rooms = {room(5, 7), room(5, 7, g_gun.turned())};
        const auto r = ledger::bookIn(address(g->inv), 0, {{0xBEEF, 1, 0, &g_gun, 7}});
        check("part: into the room of its owner", r.ok() && r.amount == 1 && g->entries.size() == 1 && g->entries[0].owner == g_gun.turned() && g->entries[0].slot == 7 && tidy(*g), end(*g));
        g->rooms = {room(0, 7, g_gun)};
        g_clock += 5000;
        check("part: its place is full", ledger::bookIn(address(g->inv), 0, {{0xBEEF, 1, 0, &g_gun, 7}}).what == Booked::full && tidy(*g));
        g->rooms = {room(5, 8, g_gun)};
        check("part: no such place", ledger::bookIn(address(g->inv), 0, {{0xBEEF, 1, 0, &g_gun, 7}}).what == Booked::noRoom && tidy(*g));
    }
    {
        const auto g = fresh();
        const auto r = ledger::bookInto(address(g->inv), 0, 0xCA5, 1, g_gun, 0x55, ledger::kReasonIn, Kind::garage);
        check("straight into a place: the game is not asked for room", r.ok() && g->calls == "inventoryOf usable open makeEntry addEntry dropEntry commit" && g->entries[0].owner == g_gun && g->entries[0].slot == 0x55 && tidy(*g), end(*g));
        check("straight into a place: only with one", ledger::bookInto(address(g->inv), 0, 0xCA5, 1, {}, 0x55).what == Booked::notReady && ledger::bookInto(address(g->inv), 0, 0xCA5, 1, g_gun, 0).what == Booked::notReady);
        const auto s = ledger::bookOut(address(g->inv), 0, {{g_gun, ledger::kMoney, 1}}, ledger::kReasonOut, Kind::garage);
        check("R13: the garage books several times in a row", s.ok() && tidy(*g), s.text);
        check("R13: and nobody else in between", moneyIn(5).what == Booked::notReady && g->committed == 2);
    }
    for (const bool pieces : {true, false}) {  // R21: a heap that has faulted is left alone, and the log names the fault itself
        const auto g = fresh();
        g->rooms.assign(5, room(9, 7, g_gun)), g->faultIn = "heapFree", g->forgets = true;  // only the first time
        const auto r = pieces ? ledger::bookIn(address(g->inv), 0, {{0x77, 5}, {0x78, 5}}) : ledger::bookIn(address(g->inv), 0, {{0x77, 1, 0, &g_gun, 7}, {0x78, 1, 0, &g_gun, 7}});
        check(std::string("R21: after a fault while a room list is given back nothing more is asked: ") + (pieces ? "pieces" : "things of an owner"),
              r.what == Booked::fault && g->calls == "inventoryOf usable open findRoom makeEntry addEntry dropEntry heapFree delete" && times(g_log, "FAULT 0x") == 1 && has(g_log, "FAULT 0xC0000005 in heapFree") && tidy(*g), end(*g) + g_log);
    }
    {  // An entry the game does not accept is not booked, and nobody says it was
        const auto g = fresh();
        g->adds = 0;
        const auto r = moneyIn(500);
        check("R17: an entry that was not accepted, the transaction is deleted", r.what == Booked::refused && r.amount == 0 && g->calls == "inventoryOf usable bucketRules open findRoom makeEntry addEntry dropEntry delete" && tidy(*g), end(*g));
        g_clock += 5000;
        check("R17: the same straight into a place", ledger::bookInto(address(g->inv), 0, 0xCA5, 1, g_gun, 0x55, ledger::kReasonIn, Kind::garage).what == Booked::refused && !g->committed && tidy(*g), end(*g));
        const auto h = fresh();
        h->adds = -2, h->rooms = {room(100), room(200), room(300)};
        const auto s = moneyIn(600);
        check("R27: of three entries two were accepted", s.ok() && s.amount == 300 && h->account == 50300 && tidy(*h), num(s.amount) + end(*h));
        const auto i = fresh();
        i->adds = -1, i->space[1] = 9;
        const auto t = ledger::bookIn(address(i->inv), 0, {{1, 5}});
        check("R27: of five pieces one", t.ok() && t.amount == 1 && t.each[0] == 1 && i->bag[1] == 1 && times(i->calls, "addEntry") == 2 && tidy(*i), end(*i));
        const auto j = fresh();
        j->quiet = true;
        check("an entry that was counted counts, whatever the game answers", moneyIn(500).amount == 500 && j->account == 50500 && tidy(*j));
    }
    {  // R3: whoever books hands over your inventory of this moment, nothing else
        const auto g = fresh();
        alignas(16) uint8_t other[0x400];
        std::memcpy(other, g->inv, sizeof other);
        const auto r = ledger::bookIn(address(other), 0, {{ledger::kMoney, 5, ledger::kAccount, nullptr, 0}}, ledger::kReasonIn, Kind::account);
        const auto s = ledger::bookOut(address(g->inv), address(other), {{g_gun, ledger::kMoney, 1}});
        check("R3: another inventory than yours is refused", r.what == Booked::notReady && s.what == Booked::notReady && !r.text.empty() && booksNothing(*g) && !has(g->calls, "usable"), end(*g));
    }
    {
        const auto g = fresh();
        g->takes = false;
        const auto r = moneyIn(500);
        check("R20: no number, not taken", r.what == Booked::refused && r.amount == 0 && tidy(*g), end(*g));
        g->takes = true, g->opens = false;
        check("no transaction", moneyIn(500).what == Booked::noTransaction && tidy(*g));
        g->opens = true, g->usable = 0, g->calls.clear();
        check("inventory not ready", moneyIn(500).what == Booked::notReady && g->calls == "inventoryOf usable", g->calls);
        g->usable = 1, g->removes = false, g->calls.clear();
        const auto s = ledger::bookOut(address(g->inv), 0, {{g_gun, ledger::kMoney, 1}});
        check("R17: a removal that was not taken, the transaction is deleted", s.what == Booked::refused && g->calls == "inventoryOf usable open addRemoval delete" && tidy(*g), end(*g));
    }
}

// R21: a fault in each single call, in each kind of booking.
void faults() {
    struct Way {
        const char* name;
        Kind kind;
        std::vector<const char*> calls;
        std::function<Booked()> book;
        std::function<void(Game&)> before;
    };
    const auto raw = [](const ledger::Result& r) { return r.what; };
    const std::vector<Way> ways = {
        {"money in", Kind::account, {"usable", "bucketRules", "open", "findRoom", "makeEntry", "addEntry", "dropEntry", "heapFree", "commit"}, [&] { return raw(moneyIn(50)); }, [](Game& g) { g.rooms.assign(5, room(10)); }},
        {"no room", Kind::account, {"delete"}, [&] { return raw(moneyIn(50)); }, [](Game& g) { g.rooms.clear(); }},
        {"goods in", Kind::goods, {"usable", "open", "findRoom", "makeEntry", "addEntry", "dropEntry", "commit"}, [&] { return raw(ledger::bookIn(address(g_game->inv), 0, {{0xF00D, 2}})); }, [](Game& g) { g.space[0xF00D] = 5; }},
        {"straight in", Kind::garage, {"usable", "open", "makeEntry", "addEntry", "dropEntry", "commit"}, [&] { return raw(ledger::bookInto(address(g_game->inv), 0, 0xCA5, 1, g_gun, 1, ledger::kReasonIn, Kind::garage)); }, [](Game&) {}},
        {"out", Kind::garage, {"usable", "open", "addRemoval", "commit"}, [&] { return raw(ledger::bookOut(address(g_game->inv), 0, {{g_gun, ledger::kMoney, 1}}, ledger::kReasonOut, Kind::garage)); }, [](Game&) {}},
        {"second way", Kind::parts, {"lockTake", "inventoryById", "reasonKnown", "newRequest", "fillRequest", "thisThread", "submit", "dropEntry", "lockGive"}, [&] { return raw(ledger::requestInto(0xBEEF, 1, g_gun, 0x99)); }, [](Game&) {}},
    };
    for (const Way& w : ways)
        for (const char* const name : w.calls) {
            const auto g = fresh();
            w.before(*g);
            g->faultIn = name;
            const std::string what = std::string(w.name) + ", fault in " + name;
            const Booked first = w.book();
            check("R21: " + what + ": said", first == Booked::fault, end(*g));
            const bool lost = !std::strcmp(name, "commit") || !std::strcmp(name, "delete");  // then the transaction is the game's, or nobody can delete it
            check("R17, R18: " + what + ": what was opened is deleted", (lost || g->open == 0) && g->wrongFree == 0 && !g->badOrder && has(g_log, "FAULT 0xC0000005 in"), end(*g) + g_log);
            if (std::strcmp(name, "dropEntry") && std::strcmp(name, "newRequest")) check("R18: " + what + ": the entries are dropped", g->live == 0, end(*g));
            if (std::strcmp(name, "heapFree") && std::strcmp(name, "findRoom")) check("R18: " + what + ": the list is freed", g->grown == g->freed, end(*g));
            if (w.name == std::string("second way") && std::strcmp(name, "lockGive")) check("R32: " + what + ": the lock is free", g->locks == 0, end(*g));
            g->faultIn.clear(), g->calls.clear(), g_clock += 60000;
            check("R21: " + what + ": off for the session", w.book() == Booked::notReady && g->calls.find("open") == std::string::npos && !has(g->calls, "lockTake") && !ledger::mayBook(w.kind, nullptr), g->calls);
        }
    // The short ways, as menu and mods use them.
    for (const bool in : {true, false}) {
        const auto g = fresh();
        g->faultIn = in ? "payIn" : "payOut";
        const Answer a = ledger::wallet(in ? 5 : -5);
        check("R21: the wallet: do not save", a.outcome == Outcome::fault && has(a.text, "do not save, load your save") && a.amount == 0, a.text);
        g->faultIn.clear(), g->calls.clear(), g_clock += 60000;
        check("R21: the wallet is off, both ways", ledger::wallet(5).outcome == Outcome::refused && ledger::wallet(-5).outcome == Outcome::refused && booksNothing(*g), g->calls);
        check("R21: the account is not", ledger::accountIn(5).ok(), g->calls);
        const auto h = fresh();
        h->faultIn = in ? "payIn" : "payOut";
        check("R21: a mod's booking: the player is told as well", ledger::walletForMod(in ? 5 : -5).outcome == Outcome::fault && has(g_notes, "do not save, load your save"), g_notes);
    }
    {
        const auto g = fresh();
        g->bag[0xF00D] = 9, g->faultIn = "payOut";
        check("R21: goods out", ledger::moveGoods(0xF00D, -2).outcome == Outcome::fault && has(g_notes, "do not save"));
        g->faultIn.clear(), g->space[0xF00D] = 9, g_clock += 60000;
        check("R21: goods are off, both ways", !ledger::moveGoods(0xF00D, -2).ok() && !ledger::give(0xF00D, 1, "Apple").ok() && g->bag[0xF00D] == 9);
        const auto l = fresh();
        l->space[0xF00D] = 9, l->faultIn = "commit";
        check("R21: goods in", has(ledger::give(0xF00D, 1, "Apple").text, "do not save") && ledger::giveSoon({{0xF00D, 1, "Apple"}}, "Apple").outcome == Outcome::refused);
        pass(100);
        check("R21: said once", g_notes.empty(), g_notes);
        const auto h = fresh();
        h->faultIn = "payIn";
        check("R21: clothes", ledger::wardrobeIn(0xC10).outcome == Outcome::fault);
        h->faultIn.clear();
        check("R21: clothes are off", ledger::wardrobeIn(0xC10).outcome == Outcome::refused);
        const auto i = fresh();
        i->faultIn = "walk";
        check("R21: the walk through the account", ledger::accountForMod(-5).outcome == Outcome::fault && ledger::accountForMod(-5).outcome == Outcome::refused && booksNothing(*i));
        const auto j = fresh();
        j->faultIn = "balance";
        check("R12: a fault while reading is a balance that cannot be read", ledger::wallet(5).outcome == Outcome::unreadable && booksNothing(*j) && ledger::cash() == -1);
        const auto k = fresh();
        k->faultIn = "inventoryOf";
        check("R3: a fault while the inventory is looked for", !ledger::open("Wallet").ok && has(ledger::open("Wallet").text, "0xC0000005"));
    }
}

void secondWay() {
    const std::string round = "newRequest fillRequest thisThread submit dropEntry";
    {
        const auto g = fresh();
        const auto r = ledger::requestInto(0xBEEF, 1, g_gun, 0x99);
        check("second way: booked", r.ok() && r.amount == 1 && r.number && tidy(*g) && g->calls == "inventoryOf lockTake inventoryById reasonKnown " + round + " lockGive", end(*g));
        g_clock += 5000, g->requestTurned = false, g->calls.clear();
        check("second way: the other spelling of the name", ledger::requestInto(0xBEEF, 1, g_gun, 0x99).ok() && g->calls == "inventoryOf lockTake inventoryById reasonKnown " + round + " " + round + " lockGive" && tidy(*g), end(*g));
        g_clock += 5000, g->requests = false;
        check("second way: not taken", ledger::requestInto(0xBEEF, 1, g_gun, 0x99).what == Booked::refused && tidy(*g), end(*g));
        g->known = false;
        check("second way: a reason the game does not know", ledger::requestInto(0xBEEF, 1, g_gun, 0x99).what == Booked::notReady && tidy(*g), end(*g));
        check("second way: only with a place", ledger::requestInto(0xBEEF, 1, g_gun, 0).what == Booked::notReady && ledger::requestInto(0xBEEF, 1, {}, 0x99).what == Booked::notReady);
    }
}

// Before anything is called.
void before() {
    const auto books = [](const char* what, const std::function<void(Game&)>& change) {
        const auto g = fresh();
        g->bag[0xF00D] = 9, g->space[0xF00D] = 9;
        change(*g);
        const bool none = !ledger::wallet(5).ok() && !ledger::wallet(-5).ok() && !ledger::accountIn(5).ok() && !ledger::give(0xF00D, 1, "Apple").ok() && !ledger::wardrobeIn(0xC10).ok() && !moneyIn(5).ok() &&
                          !ledger::bookOut(address(g->inv), 0, {{g_gun, ledger::kMoney, 1}}).ok() && !ledger::bookInto(address(g->inv), 0, 1, 1, g_gun, 1, ledger::kReasonIn, Kind::garage).ok() &&
                          !ledger::requestInto(0xBEEF, 1, g_gun, 0x99).ok();
        check(what, none && booksNothing(*g), end(*g));
    };
    books("R1: another build of the game", [](Game&) { g_table.gameBuild = 1794606037u; });
    books("R5: in the body of somebody else", [](Game&) { g_who = -1; });
    books("R6: while the game saves", [](Game&) { g_saving = true; });
    books("R6: while the screen is dark", [](Game&) { g_fadedOut = true; });
    books("R6: while it becomes dark", [](Game&) { g_fadingOut = true; });
    books("R6: while it becomes bright again", [](Game&) { g_fadingIn = true; });
    for (const uint64_t id : {0x6F9A64F38E2B40A7ull, 0xAD6886E212DF34E0ull, 0x20D007B80AB8D37Full, 0x184772FFFD0C6410ull, 0x005D10DBF313339Cull}) books("R6: a question the game does not answer counts as yes", [id](Game&) { g_silent = id; });
    books("R6: while it loads", [](Game&) { g_loading = true; });
    books("R6: while the character changes", [](Game&) { g_switching = true; });
    books("R6: without a body", [](Game&) { g_you = {}; });
    books("R6: without a body, as the menu's side says it", [](Game&) { nobody(true); });
    books("R4: a second inventory pointer that leads nowhere", [](Game& g) { put(g.inv, 0x198, uint64_t{0x99}); });
    // R3: only the ways through open() look for the inventory
    const auto lost = [](const char* what, const std::function<void(Game&)>& change) {
        const auto g = fresh();
        change(*g);
        check(what, !ledger::open("Wallet").ok && !ledger::open("Wallet").text.empty() && !ledger::wallet(5).ok() && !ledger::accountIn(5).ok() && booksNothing(*g) && ledger::cash() == -1, ledger::open("Wallet").text);
    };
    lost("R3: a body that is no entry of the list", [](Game& g) { g.pages->put(0xAB56E38, address(g.body + 0x208)); });
    lost("R3: a body that is gone", [](Game& g) { g.flags[1] = 0x4; });
    lost("R3: an inventory that is not there", [](Game& g) { put(g.body + 0x200, 0x9C, 43u); });
    lost("R3: a body without a number", [](Game& g) { put(g.body + 0x200, 0x9C, 0u); });
    {
        const auto g = fresh();
        put(g->body + 0x200, 0x9C, 0u), g->calls.clear();
        const ledger::Access a = ledger::open("Wallet");
        check("R3: the number 0 is not looked up", !a.ok && has(a.text, "player inventory not available") && g->calls.empty(), a.text + " | " + g->calls);
    }
    {  // the game's own functions for your money look the number up themselves, 0 as well
        const auto g = fresh();
        put(g->body + 0x200, 0x9C, 0u), g->calls.clear();
        const int64_t both = ledger::accountAndSavings();
        check("R3: without a number the game's own functions are not asked either", both == -1 && ledger::cash() == -1 && g->calls.empty(), num(both) + " | " + g->calls);
        const Answer in = ledger::walletForMod(5), out = ledger::walletForMod(-7);
        check("R3: a mod's money waits until you have one", in.outcome == Outcome::waiting && out.outcome == Outcome::waiting && booksNothing(*g) && g->calls.empty(), in.text + " | " + out.text + " | " + g->calls);
        put(g->body + 0x200, 0x9C, 42u);
        pass(6000);
        check("R3: then it is booked", g->wallet == 998 && ledger::accountAndSavings() == 50007, num(g->wallet));
    }
    lost("R3: a list that leads nowhere", [](Game& g) { g.pages->put(0xABB6918, uint64_t{0x55}); });
    {
        const auto g = fresh();
        const ledger::Access a = ledger::open("Wallet");
        check("R3: your inventory", a.ok && a.inv == address(g->inv) && a.query == address(g->inv) && a.id == 42 && a.base == address(g->pages->at) && a.text.empty());
    }
    // R30: from a thread that is no script
    {
        const auto g = fresh();
        ledger::cash();
        g->calls.clear();
        static bool refused;
        static int64_t read;
        const HANDLE thread = CreateThread(nullptr, 0, [](void*) -> DWORD {
            g_clock += 1000;
            refused = !ledger::wallet(5).ok() && !ledger::accountForMod(5).ok() && !ledger::moveGoods(1, 1).ok() && !moneyIn(5).ok() && !ledger::open("Wallet").ok;
            read = ledger::cash();
            ledger::tick();
            return 0;
        }, nullptr, 0, nullptr);
        if (thread) WaitForSingleObject(thread, INFINITE), CloseHandle(thread);
        check("R30: only on the script thread, elsewhere the last value read", thread && refused && read == 1000 && g->calls.empty(), g->calls);
        g->wallet = 1200;
        ledger::tick();
        check("read: for another thread the tick reads", has(g->calls, "balance"));
    }
}

// R2: in the made-up image with the real first bytes. Only for the look for your inventory somebody stands there (support/stand_in.h). A
// call of anything else would fault, and nothing else may be tried.
void bytes() {
    const auto ways = std::vector<std::pair<const char*, std::function<ledger::Result()>>>{
        {"in", [] { return ledger::bookIn(address(g_game->inv), 0, {{0xF00D, 1}}); }},
        {"out", [] { return ledger::bookOut(address(g_game->inv), 0, {{g_gun, ledger::kMoney, 1}}); }},
        {"into", [] { return ledger::bookInto(address(g_game->inv), 0, 1, 1, g_gun, 1); }}};
    const std::map<std::string, std::vector<uint32_t>> needs = {{"in", {0x0129270, 0x3338D40, 0x2EC2410, 0x08F8C70, 0x2EBA520, 0x15A4F20, 0x0BFE920, 0x0DAABA0, 0x4D9C130}},
                                                                {"out", {0x0129270, 0x2EC2410, 0x1D82990, 0x0DAABA0}},
                                                                {"into", {0x0129270, 0x2EC2410, 0x2EBA520, 0x15A4F20, 0x0BFE920, 0x0DAABA0}}};
    const auto g = fresh();
    int rows = 0;
    for (std::size_t i = 0; i < image::kRowCount; ++i)
        if (kFunctions.count(image::kRows[i].id)) {
            rows += vtest::putFirstBytes(g->pages->at, image::kRows[i].id) != nullptr;
        }
    vtest::standIn(g->pages->at, 0x50AB0D0, &inventoryOf);
    ledger::startAnew(nullptr, theClock);
    check("R3: the function at its place finds your inventory", ledger::open("Wallet").ok && ledger::open("Wallet").inv == address(g->inv), ledger::open("Wallet").text);
    check("R2: every function we call has its first bytes in the table", rows == static_cast<int>(kFunctions.size()), num(rows) + " of " + num(static_cast<int64_t>(kFunctions.size())));
    bool all = true;
    for (const auto& [id, function] : kFunctions) all = all && image::atNow(id) == address(g->pages->at) + id;
    check("R2: found by them", all);
    for (const auto& [name, book] : ways)
        for (const uint32_t id : needs.at(name)) {
            ledger::startAnew(nullptr, theClock);
            std::string where;
            ledger::copySaves(&where, L"test");
            std::error_code e;
            fs::remove_all(copiesIn() / fs::u8path(where), e);
            g->pages->at[id] ^= 1;
            const auto r = book();  // reaching the first call would fault: the pages cannot run
            g->pages->at[id] ^= 1;
            check(std::string("R2: one wrong byte, nothing called: ") + name + " " + num(id), r.what == Booked::notHere && has(r.text, "game code differs"), r.text);
        }
    // The same through the menu's ways, where a booking needs more than one step
    for (const uint32_t id : {0x11FC930u, 0x11FC840u, 0x11FC853u, 0x2EB7360u, 0x2EB6CA0u, 0x08D04C0u, 0x0004380u, 0x0B1EF00u, 0x0B7C9E0u, 0x0B7C910u, 0x50AB0D0u, 0x1BAE8BDu}) {
        const auto h = fresh();
        g_missing = id;
        ledger::wallet(5), ledger::wallet(-5), ledger::accountForMod(-5);
        const bool in = has(h->calls, "payIn"), out = has(h->calls, "payOut"), walked = has(h->calls, "addRemoval");
        const bool right = id == 0x11FC930 ? !in : id == 0x11FC840 || id == 0x11FC853 ? !out : id == 0x2EB7360 || id == 0x2EB6CA0 || id == 0x08D04C0 || id == 0x0004380 ? !walked : id == 0x0B7C910 ? !walked : !in && !out && (id == 0x0B7C9E0 || !walked);
        check("R2: a function that was changed is not used: " + num(id), right, h->calls);
    }
    for (const uint32_t id : {0x0004B40u, 0x4D9DAB0u, 0x0B44D50u, 0x3EA4B70u, 0x5A76220u, 0x3EA46A0u, 0x55DB994u, 0x583D700u, 0x1B111B0u, 0x0BFE920u}) {
        const auto h = fresh();
        g_missing = id;
        check("R2: second way, a function that was changed: " + num(id), ledger::requestInto(0xBEEF, 1, g_gun, 0x99).what == Booked::notHere && h->calls == "inventoryOf", h->calls);
    }
}

void walletWays() {
    {
        const auto g = fresh();
        const Answer a = ledger::wallet(500);
        check("wallet in: taken", a.outcome == Outcome::done && a.amount == 500 && g->wallet == 1500 && has(a.text, "Wallet: added $500 cash via inventory (txn 0x") && has(a.text, "balance was $1000"), a.text);
        check("R28: one line in the log", has(g_log, "wallet in: asked $500, before $1000, booked $500, transaction 0x"), g_log);
        check("R13: the next one waits", ledger::wallet(1).outcome == Outcome::busy && ledger::accountIn(1).outcome == Outcome::busy && ledger::give(1, 1, "x").outcome == Outcome::busy && ledger::wardrobeIn(1).outcome == Outcome::busy && times(g->calls, "payIn") == 1);
        pass(1400);
        check("R26: not before 1.5 s", g_notes.empty() && ledger::busy(), g_notes);
        pass(300);
        check("R26: read back", g_notes == "Wallet: balance now $1500 (game getter $1500; was $1000, +$500 requested) - booked\n" && !ledger::busy(), g_notes);
        check("R28: and a second line", has(g_log, "wallet: after 1.") && has(g_log, "the balance reads $1500 (before $1000, booked +500): seen"), g_log);
        check("R14: then the way is free", ledger::wallet(-1500).ok() && g->wallet == 0 && tidy(*g), end(*g));
        pass(2000);
        check("wallet out: read back", has(g_notes, "was $1500, -$1500 requested) - booked"), g_notes);
    }
    {
        const auto g = fresh();
        g->books = false;  // the game says yes and does nothing
        ledger::wallet(500);
        pass(3800);
        check("R14: a number that never comes keeps the way shut", g_notes.empty() && ledger::wallet(1).outcome == Outcome::busy);
        pass(600);
        check("R26: what cannot be seen is not called booked", has(g_notes, "balance now $1000") && has(g_notes, "check the wallet in game") && !has(g_notes, "booked") && !ledger::busy(), g_notes);
    }
    {
        const auto g = fresh();
        g->takes = false;
        check("R20: no transaction is no payment", ledger::wallet(500).outcome == Outcome::failed && ledger::wallet(-500).outcome == Outcome::failed && !ledger::busy(), end(*g));
        g->takes = true, g->getterWallet = 999;
        check("R11: two readers that differ", ledger::wallet(500).outcome == Outcome::unreadable && !has(g->calls, "payIn payIn"));
        g->getterWallet = -100, g->wallet = 19900;
        const Answer a = ledger::wallet(500);
        check("R27: the amount that was booked", a.amount == 100 && has(a.text, "added $100 cash"), a.text);
    }
    {  // Mods
        const auto g = fresh();
        check("mod: a payment", ledger::walletForMod(300).outcome == Outcome::done && g->wallet == 1300);
        check("R15: the next ones wait", ledger::walletForMod(-100).outcome == Outcome::waiting && ledger::walletForMod(50).outcome == Outcome::waiting && g->wallet == 1300);
        check("R15: what waits is counted", ledger::cashWithWaiting() == 1250, num(ledger::cashWithWaiting()));
        g->books = true;
        check("R15: never more than will be there", ledger::walletForMod(-1251).outcome == Outcome::refused);
        pass(6000);
        check("R15: and come in their turn", g->wallet == 1250 && times(g->calls, "payIn") == 2 && times(g->calls, "payOut") == 1 && !ledger::busy(), end(*g) + g_log);
        check("mod: limits", ledger::walletForMod(5001).outcome == Outcome::refused && ledger::walletForMod(-20001).outcome == Outcome::refused && ledger::walletForMod(0).outcome == Outcome::nothing && ledger::walletForMod(5001, ledger::kWalletLimit).ok());
    }
    {  // R15: what a mod has spent it never sees again, also while a widget reads the wallet in every picture
        const auto g = fresh();
        g->books = false;
        ledger::walletForMod(-20);
        bool all = true;
        for (int ms = 0; ms < 3000; ms += 50) {
            if (ms == 200) g->wallet = 980;  // now the game has booked
            ledger::tick();
            const int64_t widget = ledger::cash(), mod = ledger::cashWithWaiting();
            all = all && mod == 980 && widget == (ms < 200 ? 1000 : 980);
            g_clock += 50;
        }
        check("R15: vh.cash stays where it is while the booking shows, and the wallet is read at once", all && has(g_notes, "balance now $980"), g_notes);
    }
    {
        const auto g = fresh();
        g->books = false;
        ledger::walletForMod(1);
        int waits = 0;
        while (ledger::walletForMod(1).outcome == Outcome::waiting) ++waits;
        check("R15: eight wait at most", waits == 8 && ledger::walletForMod(1).outcome == Outcome::busy, num(waits));
    }
    {
        const auto g = fresh();
        g_saving = true;
        check("R6: a mod's booking waits while the game saves", ledger::walletForMod(100).outcome == Outcome::waiting && g->wallet == 1000 && ledger::wallet(5).outcome == Outcome::busy && has(ledger::wallet(5).text, "in a moment"), ledger::wallet(5).text);
        pass(3000);
        check("R6: as long as it does", g->wallet == 1000);
        g_saving = false;
        pass(100);
        check("R6: and is made then", g->wallet == 1100);
        const auto h = fresh();
        g_saving = true;
        ledger::walletForMod(100);
        pass(20100);
        g_saving = false;
        pass(200);
        check("R15: after 20 s it is given up", h->wallet == 1000 && has(g_log, "a mod's booking of $100 was given up"), g_log);
        const auto i = fresh();
        g_saving = true;
        ledger::walletForMod(100);
        g_saving = false, g_who = 1;
        pass(1000);
        check("mod: money for Jason does not go to Lucia", i->wallet == 1000);
    }
    {  // for the account book: what really came of a booking that waited
        std::map<uint32_t, int64_t> came;
        static std::map<uint32_t, int64_t>* to;
        to = &came;
        ledger::setSettled([](uint32_t ticket, int64_t sum) { (*to)[ticket] = sum; });
        const auto g = fresh();
        ledger::walletForMod(300, ledger::kModCashIn, 1), ledger::walletForMod(-100, ledger::kModCashIn, 2), ledger::walletForMod(50);
        check("settled: at once is in the answer, not here", came.empty() && g->wallet == 1300);
        pass(12000);
        check("settled: the one that waited, the one without a number not", came.size() == 1 && came[2] == -100 && g->wallet == 1250, num(g->wallet));
        ledger::holdMods(true);
        ledger::walletForMod(10, ledger::kModCashIn, 3), ledger::walletForMod(20, ledger::kModCashIn, 4);
        pass(30000);
        check("held: nothing of a mod is booked and nothing is given up", came.size() == 1 && g->wallet == 1260, num(g->wallet));
        ledger::holdMods(false);
        pass(200);
        check("held: and then it is", came[4] == 20 && g->wallet == 1280, num(g->wallet));
        const auto h = fresh();
        g_saving = true;
        ledger::walletForMod(100, ledger::kModCashIn, 5);
        pass(20100);
        g_saving = false;
        pass(200);
        check("settled: given up is nothing", came.count(5) && came[5] == 0 && h->wallet == 1000);
        const auto i = fresh();
        ledger::accountForMod(-2000, 6), ledger::accountForMod(2000, 7);
        pass(30000);
        check("settled: the account", !came.count(6) && came.count(7) && came[7] == 2000 && i->account == 50000, num(came[7]) + " " + num(i->account));
        // What the menu itself held back has not waited for the game: its 20 seconds begin when the menu lets it go.
        const auto j = fresh();
        ledger::walletForMod(100), ledger::walletForMod(40, ledger::kModCashIn, 8);
        ledger::holdMods(true);
        pass(30000);
        g_saving = true;  // and right then the game saves for a moment
        ledger::holdMods(false);
        pass(1000);
        g_saving = false;
        pass(500);
        check("held: a payment is not given up in the first moment after", came.count(8) && came[8] == 40 && j->wallet == 1140 && !has(g_log, "given up"), num(j->wallet) + " " + g_log);
        const auto k = fresh();
        ledger::accountForMod(-2000, 9), ledger::accountForMod(2000, 10);
        k->opens = false;  // its turn comes, and the game makes no transaction
        pass(8000);
        check("held: an amount for the account was tried once", !came.count(10) && has(g_log, "for the account of a mod: Bank:"), g_log);
        ledger::holdMods(true);
        pass(30000);
        ledger::holdMods(false);
        pass(1500);
        k->opens = true;
        pass(15000);
        check("held: nor is an amount for the account", came.count(10) && came[10] == 2000 && k->account == 50000 && !has(g_log, "given up"), num(k->account) + " " + g_log);
        // A payment for Jason while Lucia is played: it waits 20 seconds for him, is his when he is back in time, and else is given up,
        // with a word to the player and a 0 for whoever keeps a book.
        const auto l = fresh();
        g_saving = true;
        ledger::walletForMod(100, ledger::kModCashIn, 11);
        g_saving = false, g_who = 1;
        pass(10000);
        check("other person: nothing is booked into her wallet and nothing is given up yet", l->wallet == 1000 && !came.count(11) && g_notes.empty(), g_notes);
        g_who = 0;
        pass(500);
        check("other person: back in time, it is paid", l->wallet == 1100 && came.count(11) && came[11] == 100 && !has(g_log, "given up"), num(l->wallet) + " " + g_log);
        const auto m = fresh();
        g_saving = true;
        ledger::walletForMod(100, ledger::kModCashIn, 12);
        g_saving = false, g_who = 1;
        pass(20100);
        check("other person: after 20 s it is given up, told and settled with nothing", m->wallet == 1000 && came.count(12) && came[12] == 0 && has(g_log, "was given up: its person was not played") &&
                                                                                              g_notes == "Wallet: $100 could not be paid in (see the VINCOHook log)\n", g_notes + g_log);
        g_who = 0;
        pass(5000);
        check("other person: and it does not come later after all", m->wallet == 1000 && !ledger::busy(), num(m->wallet));
        ledger::setSettled(nullptr);
    }
}

void accountWays() {
    {
        const auto g = fresh();
        const Answer a = ledger::accountIn(100000);
        check("account in: taken", a.ok() && a.amount == 100000 && g->account == 150000 && tidy(*g) && has(a.text, "deposit handed to the game"), end(*g));
        check("R28: before, asked, rooms, answer", has(g_log, "account in: asked $100000, before $50007 (account $50000, savings $7), 1 rooms, booked $100000, transaction 0x"), g_log);
        pass(400);
        check("R26: seen within the first looks", g_notes == "Bank: $50007 -> $150007 - booked by the game. Save the game to keep it.\n", g_notes);
        check("R14: and the way still shut for 2.5 s", ledger::accountIn(1).outcome == Outcome::busy && ledger::wallet(1).outcome == Outcome::busy);
        pass(2200);
        check("R14: then free", ledger::accountIn(1).ok());
    }
    {
        const auto g = fresh();
        g->account = 1990000, g->rooms = {room(3000)};
        const Answer a = ledger::accountIn(500000);
        check("R8, R27: only what fits", a.amount == 3000 && g->account == 1993000);
        pass(400);
        check("R27: and it is said", has(g_notes, "(only what still fitted into the account)"), g_notes);
        const auto h = fresh();
        h->rooms = {room(0)};
        const Answer b = ledger::accountIn(5);
        check("R8: the story's limit", b.outcome == Outcome::refused && has(b.text, "full for now") && tidy(*h), b.text);
        h->account = 2000000;
        check("R8: the last limit", ledger::accountIn(5).outcome == Outcome::refused && !has(h->calls, "open open"));
        const auto i = fresh();
        i->books = false;
        ledger::accountIn(5);
        pass(5200);
        check("R26: a balance that does not move", has(g_notes, "but the balance reads $50007 (was $50007)") && !ledger::busy(), g_notes);
    }
    {  // Out
        const auto g = fresh();
        const Answer a = ledger::accountForMod(-2000);
        check("account out: one stack", a.outcome == Outcome::done && a.amount == 2000 && g->account == 48000 && g->calls == "inventoryOf balance balance both cash usable bucketRules walk inventoryOf usable open addRemoval commit" && tidy(*g), end(*g));
        check("R23: money of a mod is not announced as a deposit", g_notes.empty());
        const auto h = fresh();
        h->stacks.clear(), addStack(*h, 300), addStack(*h, 40000), addStack(*h, 9000), addStack(*h, 700, 0x1234);
        h->account = 49300;
        check("R25: several stacks, one transaction", ledger::accountForMod(-45000).amount == 45000 && h->removals.size() == 2 && h->removals[0].second == 39999 && h->removals[1].second == 5001 && h->committed == 1 && tidy(*h), end(*h));
        const auto i = fresh();
        check("R9: all of it is all but a dollar", ledger::accountForMod(-2000000).amount == 49999 && i->account == 1);
        g_clock += 60000, pass(100);
        check("R9: and that dollar stays", ledger::accountForMod(-1).outcome == Outcome::refused && i->account == 1);
        const auto j = fresh();
        j->account = 400;
        check("R24: a stack larger than the account is not touched", !ledger::accountForMod(-5).ok() && j->removals.empty() && booksNothing(*j));
        const auto k = fresh();
        k->removes = false;
        check("R20: not taken", ledger::accountForMod(-5).outcome == Outcome::failed && tidy(*k) && k->account == 50000, end(*k));
    }
    {  // One after the other
        const auto g = fresh();
        ledger::accountForMod(-2000);
        check("R15: out during another booking is refused", ledger::accountForMod(-5).outcome == Outcome::busy);
        check("R15: in is kept, one amount", ledger::accountForMod(2000).outcome == Outcome::waiting && ledger::accountForMod(7).outcome == Outcome::busy && g->account == 48000);
        pass(4000);
        check("R15: and booked", g->account == 50000 && tidy(*g), end(*g) + g_log);
        const auto h = fresh();
        ledger::walletForMod(5);
        check("R13: also behind the wallet", ledger::accountForMod(100).outcome == Outcome::waiting && h->account == 50000);
        pass(5000);
        check("R13: then it is there", h->account == 50100 && h->wallet == 1005);
        const auto i = fresh();
        i->books = false;
        ledger::accountForMod(-2000);
        ledger::accountForMod(2000);
        pass(30000);
        check("R15: what never left is not paid back", i->committed == 1 && has(g_log, "never left the account") && !ledger::busy(), g_log);
        const auto l = fresh();
        ledger::accountForMod(-2000);
        pass(5000);
        l->account = 70000;  // earned since
        ledger::walletForMod(5);
        check("R15: what waits behind another booking has nothing to do with money taken long ago", ledger::accountForMod(300).outcome == Outcome::waiting);
        pass(5000);
        check("R15: and is paid in", l->account == 70300 && !has(g_log, "never left") && !ledger::busy(), end(*l) + g_log);
        const auto j = fresh();
        ledger::accountForMod(-2000), ledger::accountForMod(2000);
        g_who = 1;
        pass(8000);
        check("R15: it waits for the right character", j->account == 48000);
        check("R15: and is in nobody's way meanwhile", !ledger::busy() && ledger::accountForMod(500).outcome == Outcome::done && ledger::accountForMod(500).outcome == Outcome::waiting && j->account == 48500);
        check("R15: one amount of each person", ledger::accountForMod(500).outcome == Outcome::busy);
        pass(5000);
        check("R15: out for the other one as well", j->account == 49000 && ledger::accountForMod(-1000).outcome == Outcome::done && j->account == 48000);
        pass(3000);
        g_who = 0;
        pass(3000);
        check("R15: and comes then", j->account == 50000);
        const auto k = fresh();
        ledger::accountForMod(-2000), ledger::accountForMod(2000);
        k->takes = false;
        pass(14000);
        check("R15: what the game does not take stays, and is not tried every second", ledger::busy() && times(k->calls, "open") <= 3 && tidy(*k), end(*k));
        k->takes = true, k->account = 70000;  // earned since
        pass(11000);
        check("R15: until the game takes it", k->account == 72000 && !has(g_log, "never left") && !ledger::busy() && tidy(*k), end(*k) + g_log);
        check("mod: limits of the account", ledger::accountForMod(0).outcome == Outcome::refused && ledger::accountForMod(2000001).outcome == Outcome::refused && ledger::accountForMod(-2000001).outcome == Outcome::refused);
    }
    {
        const auto g = fresh();
        ledger::accountIn(100);
        g_loading = true;
        pass(1000);
        g_loading = false;
        pass(5000);
        check("a load while it runs: nothing is said about another save", g_notes.empty() && has(g_log, "not read back") && !ledger::busy() && g->committed == 1, g_notes);
    }
}

void goodsWays() {
    constexpr uint32_t kApple = 0xF7680B7A;
    {
        const auto g = fresh();
        g->space[kApple] = 100, g->bag[kApple] = 2;
        const Answer a = ledger::give(kApple, 3, "Apple");
        check("goods: given", a.ok() && a.amount == 3 && g->bag[kApple] == 5 && a.text == "Give items: Apple x3 booked", a.text);
        check("R28: one line", has(g_log, "goods in: asked 0xF7680B7A x3, before 2, 1 rooms, booked 3, transaction 0x"), g_log);
        pass(1100);
        check("R26: not before 1.2 s", g_notes.empty());
        pass(200);
        check("R26: counted", g_notes == "Apple: you have 5 now\n" && !ledger::busy(), g_notes);
    }
    {
        const auto g = fresh();
        g->space[kApple] = 100;
        check("R10: a hundred in one click", ledger::give(kApple, 100, "Apple").amount == 25 && ledger::give(kApple, 101, "Apple").outcome != Outcome::done);
        pass(6000);
        check("R10: in four transactions", g->bag[kApple] == 100 && g->committed == 4 && g_notes == "Apple: you have 100 now\n" && tidy(*g), g_notes + end(*g));
        const auto h = fresh();
        h->space[kApple] = 3;
        const Answer a = ledger::give(kApple, 10, "Apple");
        check("R27: only three found room, and three are named", a.amount == 3 && a.text == "Give items: Apple x3 booked", a.text);
        pass(3000);
        check("R27: and it stops there", h->bag[kApple] == 3 && h->committed == 1 && has(g_notes, "you have 3 now"));
        const auto i = fresh();
        i->space[kApple] = 0;
        check("goods: no room", !ledger::give(kApple, 1, "Apple").ok() && tidy(*i));
        pass(100);
        check("goods: and it is said", g_notes == "Apple: the game has no place for it (no slot for it)\n", g_notes);
        const auto n = fresh();
        n->space[kApple] = 5, n->takes = false;
        check("R20: goods the game did not take", ledger::give(kApple, 1, "Apple").outcome == Outcome::failed && tidy(*n));
        pass(100);
        check("R20: and it is said", g_notes == "Give items: the game did not take it - nothing changed\n" && !n->bag[kApple], g_notes);
        const auto j = fresh();
        j->space[kApple] = 5, j->books = false;
        ledger::give(kApple, 1, "Apple");
        pass(1500);
        check("goods: the count did not move", has(g_notes, "Apple: the count did not change"), g_notes);
    }
    {  // Six goods, as "Food and drinks: top up" asks for
        const auto g = fresh();
        std::vector<ledger::Wish> list;
        for (uint32_t i = 1; i <= 6; ++i) g->space[i] = 5, list.push_back({i, 5, "x"});
        g->space[4] = 2;
        check("goods: a list", ledger::giveSoon(list, "Food and drinks").ok());
        pass(4000);
        check("goods: in as few transactions as possible", g->committed == 2 && g->bag[1] == 5 && g->bag[4] == 2 && g->bag[6] == 5 && g_notes == "Food and drinks: 27 of 30 are yours now\n" && tidy(*g), g_notes + end(*g));
        g->space[1] = 100;
        ledger::give(1, 1, "y");
        check("goods: a click that waits for its turn", ledger::giveSoon({{2, 1, "z"}}, "z").outcome == Outcome::waiting);
    }
    {  // Mods
        const auto g = fresh();
        g->space[kApple] = 100, g->bag[kApple] = 4;
        Answer a = ledger::moveGoods(kApple, 2);
        check("mod: given", a.outcome == Outcome::done && a.amount == 2 && has(a.text, "Items: ok") && g->bag[kApple] == 6, a.text);
        a = ledger::moveGoods(kApple, -6);
        check("mod: out waits for its turn", a.outcome == Outcome::waiting && has(a.text, "Items: ok") && g->bag[kApple] == 6, a.text);
        check("R10: never more than will be there", ledger::moveGoods(kApple, -1).outcome == Outcome::refused);
        pass(3000);
        check("mod: and is made", g->bag[kApple] == 0 && has(g->calls, "payOut") && g_notes.empty() && tidy(*g), end(*g));
        check("R10: ten at most", ledger::moveGoods(kApple, 11).outcome == Outcome::refused && ledger::moveGoods(kApple, -11).outcome == Outcome::refused && ledger::moveGoods(kApple, 0).outcome == Outcome::nothing);
        check("goods: nothing there to take", ledger::moveGoods(kApple, -1).outcome == Outcome::refused && ledger::takeGoods(kApple, 1).outcome == Outcome::refused && ledger::takeGoods(kApple, 0).outcome == Outcome::refused);
    }
    {  // R10, R13: the game books a moment later, and until then nobody gets the same goods a second time
        const auto g = fresh();
        g->bag[kApple] = 5, g->late = 300;
        const Answer a = ledger::moveGoods(kApple, -5), b = ledger::moveGoods(kApple, -5), c = ledger::moveGoods(kApple, -1), d = ledger::takeGoods(kApple, 1);
        check("R10: goods that are booked out and still counted are gone", a.outcome == Outcome::done && b.outcome == Outcome::refused && b.text == "Items: not there" && c.outcome == Outcome::refused && d.outcome == Outcome::refused && g->bag[kApple] == 5, b.text);
        pass(5000);
        check("R10: nothing is asked of the game for them", g->bag[kApple] == 0 && times(g->calls, "payOut") == 1 && !has(g_log, "not there") && !ledger::busy() && tidy(*g), end(*g) + g_log);
        for (const int late : {0, 50, 300, 600, 1000, 1500, 3000}) {  // a mod that buys one every picture until it is told no
            const auto h = fresh();
            h->bag[kApple] = 3, h->late = static_cast<uint64_t>(late);
            int sold = 0;
            for (int ms = 0; ms < 20000; ms += 50) {
                if (ledger::moveGoods(kApple, -1).ok()) ++sold;
                ledger::tick(), g_clock += 50;
            }
            check("R10: three there, three sold, shown after " + num(late) + " ms", sold == 3 && h->bag[kApple] == 0 && times(h->calls, "payOut") == 3 && g_notes.empty() && !ledger::busy() && tidy(*h), num(sold) + " " + end(*h) + g_log);
        }
        const auto i = fresh();
        i->bag[kApple] = 5, i->late = 400;
        ledger::moveGoods(kApple, -5);
        pass(200);
        i->bag[kApple] += 2;  // found on the way
        pass(100);
        check("R10: what is found meanwhile can be taken", ledger::moveGoods(kApple, -3).outcome == Outcome::refused && ledger::moveGoods(kApple, -2).outcome == Outcome::waiting);
        pass(3000);
        check("R10: and is", i->bag[kApple] == 0 && !ledger::busy(), end(*i) + g_log);
        i->bag[kApple] = 5;
        ledger::moveGoods(kApple, -5);
        pass(500);
        i->bag[kApple] += 5;  // found after they were gone
        pass(500);
        check("R10: also when nobody has asked in between", ledger::moveGoods(kApple, -5).outcome == Outcome::waiting, g_log);
        pass(3000);
        check("R10: all of them", i->bag[kApple] == 0 && !ledger::busy(), end(*i) + g_log);
        const auto j = fresh();
        j->bag[kApple] = 5, j->books = false;  // the game says yes and does nothing
        ledger::moveGoods(kApple, -5);
        pass(3000);
        check("R10: a booking that does not show", ledger::moveGoods(kApple, -1).outcome == Outcome::refused);
        j->books = true, pass(2100);
        check("R10: after five seconds it did not happen", ledger::moveGoods(kApple, -5).outcome == Outcome::done && j->bag[kApple] == 0, end(*j) + g_log);
        const auto k = fresh();
        k->bag[kApple] = 5, k->late = 3000;
        ledger::moveGoods(kApple, -3);
        g_saving = true, g_you = {};  // nobody can judge now
        check("R10: asked for while nobody can count", ledger::moveGoods(kApple, -4).outcome == Outcome::waiting && ledger::moveGoods(kApple, -2).outcome == Outcome::waiting);
        g_saving = false, g_you = {5, 6};
        pass(2900);
        check("R10: its turn comes when the count is right again", times(k->calls, "payOut") == 1 && ledger::busy(), end(*k));
        pass(4000);
        check("R10: who wants more than there is gets none, the other one gets his", k->bag[kApple] == 0 && times(k->calls, "payOut") == 2 && times(g_log, "(not there)") == 1 && !ledger::busy(), end(*k) + g_log);
        const auto l = fresh();
        l->bag[kApple] = 5, l->late = 3000;
        ledger::moveGoods(kApple, -5);
        load(true), l->later.clear(), pass(1000), load(false);  // a save from before
        pass(400);
        check("R10: after a load the count of the save is right", ledger::moveGoods(kApple, -5).outcome == Outcome::done && has(g_log, "before 5"), g_log);
        const auto m = fresh();
        m->bag[kApple] = 5, m->late = 3000;
        ledger::moveGoods(kApple, -5);
        g_who = 1, m->bag[kApple] = 7;  // the other one has a bag of her own
        pass(1300);
        check("R10: what one has given away the other one still has", ledger::moveGoods(kApple, -7).outcome == Outcome::done, g_log);
    }
    {  // The same with everything in any order: a mod is never told yes for more than there was
        std::mt19937 dice(11);
        const auto roll = [&dice](int n) { return static_cast<int>(dice() % static_cast<unsigned>(n)); };
        std::string wrong;
        int taken = 0, refused = 0;
        for (int round = 0; round < 60 && wrong.empty(); ++round) {
            const auto g = fresh();
            int64_t there = roll(20), told = 0;
            g->bag[kApple] = static_cast<int>(there), g->late = static_cast<uint64_t>(roll(4)) * 1000;
            for (int turn = 0; turn < 60 && wrong.empty(); ++turn) {
                if (!roll(6)) there += 1, g->bag[kApple] += 1;  // found
                if (roll(3)) {
                    const int n = 1 + roll(4);
                    const Answer a = ledger::moveGoods(kApple, -n);
                    a.ok() ? (told += n, ++taken) : ++refused;
                }
                if (told > there) wrong = num(told) + " of " + num(there) + " in round " + num(round);
                pass(static_cast<uint64_t>(roll(12)) * 50);
            }
            pass(30000);
            if (wrong.empty() && (g->bag[kApple] != there - told || ledger::busy() || !tidy(*g))) wrong = "in the end " + num(g->bag[kApple]) + " of " + num(there) + " less " + num(told) + " in round " + num(round) + g_log;
        }
        check("R10: yes means that it was there, and all that was promised is taken", wrong.empty() && taken > 300 && refused > 300, num(taken) + " taken, " + num(refused) + " refused, " + wrong);
    }
    {  // The usual shop: money out, then the thing
        const auto g = fresh();
        g->space[kApple] = 100, g->space[0xBAD] = 0;
        check("shop: paid", ledger::walletForMod(-20).outcome == Outcome::done);
        check("shop: the thing waits behind the money", ledger::moveGoods(kApple, 1).outcome == Outcome::waiting);
        check("shop: a thing without a place is refused at once, so the shop can pay back", ledger::moveGoods(0xBAD, 1).outcome == Outcome::refused && ledger::walletForMod(20).ok());
        pass(8000);
        check("shop: all of it happened", g->bag[kApple] == 1 && g->wallet == 1000 && tidy(*g) && !ledger::busy(), end(*g));
        const auto h = fresh();
        h->bag[kApple] = 3;
        check("tests of the menu: put back what they gave", ledger::takeGoods(kApple, 1).ok() && ledger::takeGoods(kApple, 2).outcome == Outcome::waiting);
        pass(3000);
        check("tests of the menu: all of it", h->bag[kApple] == 0);
    }
    {  // R13: a part of a gun does not slip in behind an apple
        const auto g = fresh();
        g->space[kApple] = 9, g->rooms = {room(9, 7, g_gun)};
        const auto part = [&] { return ledger::bookIn(address(g->inv), 0, {{0xBEEF, 1, 0, &g_gun, 7}}, ledger::kReasonIn, Kind::parts).what; };
        std::string why;
        const bool given = ledger::give(kApple, 1, "Apple").ok();
        check("R13: a part waits for goods", given && part() == Booked::notReady && !ledger::mayBook(Kind::parts, &why) && has(why, "Weapon: the last booking is still"), why);
        g_clock += 1200;
        check("R13: then parts follow each other", part() == Booked::done && part() == Booked::done && ledger::mayBook(Kind::parts, &why) && why.empty());
        check("R13: and goods wait for parts", ledger::give(kApple, 1, "Apple").outcome == Outcome::busy && ledger::moveGoods(kApple, 1).outcome == Outcome::waiting && g->bag[kApple] == 1);
        pass(1500);
        check("R13: until their turn comes", g->bag[kApple] == 2 && tidy(*g), end(*g));
    }
    {  // R13: what is booked by another function of the game counts as well
        const auto g = fresh();
        ledger::booked(Kind::parts);
        check("R13: a whole weapon by its own request", ledger::wallet(5).outcome == Outcome::busy && ledger::busy() && ledger::mayBook(Kind::parts, nullptr) && booksNothing(*g));
        g_clock += 1200;
        check("R13: and then the others", ledger::wallet(5).ok() && tidy(*g), end(*g));
    }
    {
        const auto g = fresh();
        const Answer a = ledger::wardrobeIn(0xC10);
        check("clothes: one", a.ok() && g->bag[0xC10] == 1);
        check("clothes: a list follows piece by piece", ledger::wardrobeIn(0xC11).ok() && ledger::wardrobeIn(0xC12).ok() && ledger::wallet(5).outcome == Outcome::busy);
        g->takes = false;
        check("R20: clothes the game did not take", ledger::wardrobeIn(0xC13).outcome == Outcome::failed);
    }
}

// R6, R15: a load, a change of the character. Nobody has a body then; what a mod asks for waits for whoever asked.
void loads() {
    constexpr uint32_t kApple = 0xF7680B7A;
    {
        const auto g = fresh();
        g->space[kApple] = 9, g->bag[kApple] = 2;
        load(true);
        check("R15: money out of the account does not wait", ledger::accountForMod(-5).outcome == Outcome::busy && has(ledger::accountForMod(-5).text, "Bank: in a moment - the game saves, loads"), ledger::accountForMod(-5).text);
        check("R6: a mod's bookings wait while it loads", ledger::walletForMod(-20).outcome == Outcome::waiting && ledger::walletForMod(100).outcome == Outcome::waiting && ledger::accountForMod(300).outcome == Outcome::waiting &&
              ledger::moveGoods(kApple, 1).outcome == Outcome::waiting && ledger::moveGoods(kApple, -2).outcome == Outcome::waiting && booksNothing(*g), end(*g));
        for (const std::string& text : {ledger::wallet(5).text, ledger::accountIn(5).text, ledger::give(kApple, 1, "Apple").text, ledger::wardrobeIn(1).text, moneyIn(5).text})
            check("R6: the menu says 'in a moment'", has(text, "in a moment - the game saves, loads"), text);
        pass(3000);
        check("R6: and nothing is lost meanwhile", booksNothing(*g) && ledger::busy(), end(*g));
        load(false);
        pass(15000);
        check("R6: all of it comes then", g->wallet == 1080 && g->account == 50300 && g->bag[kApple] == 1 && !ledger::busy() && tidy(*g) && !has(g_notes, "could not"), end(*g) + g_log);
    }
    {
        const auto g = fresh();
        g->space[kApple] = 9;
        ledger::walletForMod(-20);
        check("R6: goods that wait already", ledger::moveGoods(kApple, 1).outcome == Outcome::waiting);
        load(true);
        pass(3000);
        load(false);
        pass(3000);
        check("R6: survive a load", g->bag[kApple] == 1 && !ledger::busy(), g_log);
    }
    {
        const auto g = fresh();
        g->wallet = -5, g_loading = true;  // the old body is still there, the numbers are not
        check("R6: a wallet that cannot be read during a load", ledger::walletForMod(-50).outcome == Outcome::waiting && ledger::walletForMod(100).outcome == Outcome::waiting);
        pass(2000);
        g->wallet = 1000, g_loading = false;
        pass(8000);
        check("R6: is asked again after it", g->wallet == 1050 && !ledger::busy(), g_log);
        g->wallet = 30;
        load(true);
        check("R6: nobody knows yet whether it is enough", ledger::walletForMod(-500).outcome == Outcome::waiting);
        load(false);
        pass(3000);
        check("R7: when it is known, no more leaves than is there", g->wallet == 30 && !ledger::busy() && has(g_log, "a mod's booking of $-500 was given up: Wallet: not enough cash"), g_log);
    }
    {
        const auto g = fresh();
        g->space[kApple] = 9;
        load(true);
        ledger::walletForMod(100), ledger::moveGoods(kApple, 3), ledger::accountForMod(70);
        pass(21000);
        check("R15: 20 seconds, then the player reads what did not come", has(g_notes, "Wallet: $100 could not be paid in (see the VINCOHook log)") && has(g_notes, "Items: 3 of 3 could not be given (see the VINCOHook log)"), g_notes);
        load(false);
        pass(3000);
        check("R15: only the account waits as long as it takes", g->wallet == 1000 && g->bag[kApple] == 0 && g->account == 50070 && !ledger::busy(), end(*g));
    }
    {  // One click of a hundred, and a load in the middle of it
        const std::string lost = "Items: 75 of 100 could not be given (see the VINCOHook log)\n";
        const auto g = fresh();
        g->space[kApple] = 1000;
        check("R27: a click in four parts", ledger::give(kApple, 100, "Apple").amount == 25);
        pass(200), load(true), pass(21000), load(false), pass(9000);
        check("R27: a long load ends it, and the player reads what did not come", g->bag[kApple] == 25 && g_notes == lost && !ledger::busy(), g_notes + g_log);
        const auto h = fresh();
        h->space[kApple] = 1000;
        ledger::give(kApple, 100, "Apple");
        pass(200), load(true), pass(5000), load(false), pass(9000);
        check("R27: after a short one the rest comes, and nothing is missing", h->bag[kApple] == 100 && !has(g_notes, "could not") && !ledger::busy(), g_notes + g_log);
        const auto i = fresh();
        i->space[kApple] = 3;
        ledger::give(kApple, 10, "Apple");
        load(true), pass(2000), load(false), pass(2000);
        check("R27: also when it was no more than found room", i->bag[kApple] == 3 && g_notes == "Items: 7 of 10 could not be given (see the VINCOHook log)\n" && !ledger::busy(), g_notes);
    }
    {  // A borrowed body is no load: the game is quiet, and it may stay so for an hour
        const auto g = fresh();
        g_who = -1;
        bool all = true;
        for (const Answer& a : {ledger::walletForMod(5), ledger::accountForMod(5), ledger::moveGoods(kApple, 1), ledger::giveSoon({{kApple, 1, "Apple"}}, "Apple"), ledger::wallet(5)})
            all = all && a.outcome == Outcome::refused && has(a.text, "only as Jason or Lucia");
        check("R5: in a borrowed body nothing waits", all && !ledger::busy() && booksNothing(*g), ledger::walletForMod(5).text);
    }
    {  // What waits for Jason is not Lucia's, and is not in her way
        const auto g = fresh();
        g->space[kApple] = 9;
        ledger::walletForMod(5), ledger::walletForMod(800), ledger::walletForMod(700), ledger::moveGoods(kApple, 4);
        check("R15: counted for the one it waits for", ledger::cashWithWaiting() == 2505, num(ledger::cashWithWaiting()));
        nobody(true), g_switching = true;
        pass(1000);
        nobody(false, 1), g_switching = false;
        check("R15: and not for the other one", ledger::cashWithWaiting() == g->wallet, num(ledger::cashWithWaiting()) + " of " + num(g->wallet));
        pass(3000);
        check("R15: whose mods book on", !ledger::busy() && ledger::walletForMod(-10).outcome == Outcome::done && ledger::moveGoods(kApple, 1).outcome == Outcome::waiting && g->wallet == 995, g_log);
        pass(3000);
        check("R15: goods as well", g->bag[kApple] == 1 && !ledger::busy(), g_log);
        g_who = 0;
        pass(9000);
        check("R15: and the other one's comes when he is back", g->wallet == 2495 && g->bag[kApple] == 5 && !ledger::busy() && !has(g_notes, "could not"), end(*g) + g_log);
    }
    {  // 4.8: money that comes back never comes from nothing, whatever was tried before the load
        for (const char* const way : {"after a refused try", "while it is on its way back", "when it was seen leaving before it was asked for"}) {
            const auto g = fresh();
            ledger::accountForMod(-2000);
            if (has(way, "seen")) pass(1000);
            check(std::string("R15: the money went out first, ") + way, ledger::accountForMod(2000).outcome == Outcome::waiting && g->account == 48000);
            if (has(way, "refused")) g->takes = false;
            else g_saving = true;
            pass(4000);
            load(true);
            g->account = 50000, g->stacks.clear(), addStack(*g, 50000);  // an older save
            pass(3000);
            load(false);
            g->takes = true, g_saving = false;
            pass(20000);
            check(std::string("R15: an older save is loaded ") + way, g->account == 50000 && has(g_log, "never left the account") && !ledger::busy(), end(*g) + g_log);
        }
        const auto h = fresh();
        ledger::accountForMod(-2000), ledger::accountForMod(2000), h->takes = false;
        pass(4000);
        load(true);
        pass(3000);
        load(false);
        h->takes = true;
        pass(20000);
        check("R15: a save in which it has left gets it back", h->account == 50000 && !has(g_log, "never left") && !ledger::busy(), end(*h) + g_log);
        const auto g = fresh();
        ledger::accountForMod(-2000), ledger::accountForMod(2000), g->takes = false;
        pass(4000);
        g->account = 70000;  // earned since
        nobody(true), g_switching = true;
        pass(1000);
        nobody(false), g_switching = false, g->takes = true;
        pass(15000);
        check("R15: a mere change of the character is no load", g->account == 72000 && !has(g_log, "never left"), end(*g) + g_log);
    }
}

// 4.8: a payment into the account over a load. It comes in full in the same game; only money that a mod took out a moment ago, and that is
// in the account all the same, is not paid in on top, and the player reads it.
void paidOverLoads() {
    const auto older = [](Game& g, int64_t holds) { g.account = holds, g.stacks.clear(), addStack(g, holds); };  // what a load brings
    const std::string kept = " not paid in - money that a mod had taken out is still in the account";
    struct Case {
        const char* name;
        std::function<void(Game&)> before;  // up to the load
        std::function<void(Game&)> load;    // what it changes
        int64_t pays, then;                 // asked for while it loads, and what the account holds in the end
        int64_t less;                       // of that not paid in
        bool screen;
    };
    const std::vector<Case> cases = {
        {"a bill, a wage, and a wage while the same game loads", [](Game&) { ledger::accountForMod(-10), pass(6000), ledger::accountForMod(300), pass(6000); }, {}, 3000, 53290, 0, true},
        {"the same, when only the body was gone for a moment", [](Game&) { ledger::accountForMod(-10), pass(6000), ledger::accountForMod(300), pass(6000); }, {}, 3000, 53290, 0, false},
        {"wages as large as the bill", [](Game&) { ledger::accountForMod(-300), pass(6000), ledger::accountForMod(300), pass(6000); }, {}, 300, 50300, 0, true},
        {"money back, and more earned in the game since", [](Game& g) { ledger::accountForMod(-2000), pass(1000), g.account = 70000, pass(1000); }, {}, 2000, 72000, 0, true},
        {"a save from after the booking, before something was bought", [](Game& g) { ledger::accountForMod(-2000), pass(1000), g.account = 70000, pass(1000), g.account = 69900, pass(1000); }, [&](Game& g) { older(g, 70000); }, 2000, 72000, 0, true},
        {"back to life, which cost something", [](Game&) { ledger::accountForMod(-2000), pass(1000); }, [&](Game& g) { older(g, 47500); }, 2000, 49500, 0, false},
        {"the body was gone for a moment, and the game paid something in", [](Game&) { ledger::accountForMod(-2000), pass(5000); }, [&](Game& g) { older(g, 53000); }, 3000, 56000, 0, false},
        {"the body was gone for a moment, and the very number from before is there again", [](Game&) { ledger::accountForMod(-2000), pass(5000); }, [&](Game& g) { older(g, 50000); }, 3000, 51000, 2000, false},
        {"money taken out long ago", [](Game&) { ledger::accountForMod(-2000), pass(70000); }, [&](Game& g) { older(g, 50000); }, 2000, 52000, 0, true},
        {"money back, a save from before, though more was earned since", [](Game& g) { ledger::accountForMod(-2000), pass(1000), g.account = 70000, pass(1000); }, [&](Game& g) { older(g, 50000); }, 2000, 50000, 2000, true},
        {"money back, a save from long before with less in it", [](Game&) { ledger::accountForMod(-2000), pass(1000); }, [&](Game& g) { older(g, 30000); }, 2000, 30000, 2000, true},
        {"a large wage, and a load that brings a small bill back", [](Game&) { ledger::accountForMod(-10), pass(6000); }, [&](Game& g) { older(g, 50000); }, 3000, 52990, 10, true},
        {"an old save when the booking had not shown yet", [](Game& g) { g.books = false, ledger::accountForMod(-2000), pass(100), g.books = true; }, {}, 2000, 50000, 2000, true},
        {"two loads of the same older save", [&](Game& g) { ledger::accountForMod(-2000), pass(1000), load(true), older(g, 50000), pass(1000), load(false), pass(5000); }, {}, 2000, 50000, 2000, true},
        {"the older save, then the newer one", [&](Game& g) { ledger::accountForMod(-2000), pass(1000), load(true), older(g, 50000), pass(1000), load(false), pass(5000); }, [&](Game& g) { older(g, 48000); }, 2000, 50000, 0, true},
    };
    for (const Case& c : cases) {
        const auto g = fresh();
        c.before(*g);
        g_notes.clear();
        c.screen ? load(true) : nobody(true);
        const Answer a = ledger::accountForMod(c.pays);
        if (c.load) c.load(*g);
        pass(c.screen ? 3000 : 200);
        c.screen ? load(false) : nobody(false);
        pass(30000);
        check(std::string("4.8: ") + c.name, a.outcome == Outcome::waiting && g->account == c.then && !ledger::busy() && tidy(*g), num(g->account) + " instead of " + num(c.then) + "\n" + g_log);
        check(std::string("4.8: and it is said: ") + c.name, g_notes == (c.less ? "Bank: $" + num(c.less) + " of $" + num(c.pays) + kept + "\n" : ""), g_notes);
    }
    {  // Without a load
        const auto g = fresh();
        ledger::accountForMod(-2000), ledger::accountForMod(2000);
        pass(300);
        g->account += 5000;  // earned the moment after it was seen leaving
        pass(25000);
        check("4.8: money that was seen leaving comes back, whatever is earned", g->account == 55000 && !has(g_notes, "not paid in"), num(g->account) + g_log);
        const auto h = fresh();
        h->books = false;
        ledger::accountForMod(-2000), ledger::accountForMod(2000);
        pass(8000);
        check("4.8: a booking out that does not show: nothing is paid in yet", h->account == 50000 && ledger::busy());
        h->books = true, older(*h, 48000);  // at last
        pass(5000);
        check("4.8: until it does", h->account == 50000 && !has(g_notes, "not paid in") && !ledger::busy(), num(h->account) + g_notes);
        const auto i = fresh();
        i->books = false;
        ledger::accountForMod(-10), ledger::accountForMod(3000);
        i->books = true;
        pass(30000);
        check("4.8: a wage loses no more than the bill that never left", i->account == 52990 && has(g_notes, ("Bank: $10 of $3000" + kept).c_str()) && !ledger::busy(), num(i->account) + g_notes);
        for (const int spent : {10, 1999}) {  // the game says yes to money out and does nothing, and the player buys something
            const auto p = fresh();
            p->books = false;
            ledger::accountForMod(-2000), ledger::accountForMod(2000);
            pass(1000);
            older(*p, 50000 - spent), p->books = true;
            pass(30000);
            check("4.8: what never left does not come back because something else was bought for $" + num(spent), p->account == 50000 - spent && p->committed == 1 && has(g_notes, ("Bank: $2000 of $2000" + kept).c_str()) && !ledger::busy(),
                  num(p->account) + g_notes + g_log);
        }
        const auto q = fresh();
        q->books = false;
        ledger::accountForMod(-2000);
        pass(8000);
        q->books = true;
        check("4.8: nor when it is asked for after the way is free", ledger::accountForMod(2000).outcome == Outcome::waiting && q->account == 50000);
        pass(30000);
        check("4.8: and the player reads it", q->account == 50000 && has(g_notes, ("Bank: $2000 of $2000" + kept).c_str()) && !ledger::busy(), num(q->account) + g_notes);
        for (const std::vector<int>& parts : {std::vector<int>{500, 1500}, {500, 500, 1000}, {500, 2000}}) {  // given back piece by piece
            const auto p = fresh();
            p->books = false;
            ledger::accountForMod(-2000);
            pass(6000);
            p->books = true;
            int all = 0;
            for (const int part : parts) ledger::accountForMod(part), all += part, pass(20000);
            check("4.8: what never left is not paid in piece by piece either, " + num(static_cast<int64_t>(parts.size())) + " pieces, $" + num(all), p->account == 50000 + all - 2000 && !ledger::busy(), num(p->account) + g_notes + g_log);
        }
        // Money that did leave comes back in full, also when nobody could look at the moment it left and the game paid something in.
        std::string cut;
        for (const int shows : {100, 300, 800})
            for (const int away : {50, 150, 300, 600, 900})
                for (const int wage : {1, 5000}) {
                    const auto p = fresh();
                    p->books = false;
                    ledger::accountForMod(-2000);
                    for (int ms = 0; ms < 15000; ms += 50, g_clock += 50) {
                        if (ms == shows) older(*p, 48000), p->books = true;
                        if (ms == 2000) older(*p, 48000 + wage);
                        if (ms == away || ms == away + 3000) nobody(ms == away);
                        ledger::tick();
                    }
                    ledger::accountForMod(3000);
                    pass(20000);
                    if (p->account != 51000 + wage || !g_notes.empty()) cut += "left after " + num(shows) + ", nobody from " + num(away) + ", earned " + num(wage) + ": " + num(p->account) + "; ";
                }
        check("4.8: the body was gone when the money left, and the game paid something in", cut.empty(), cut);
        const auto s = fresh();
        s->books = false;
        ledger::accountForMod(-2000);
        pass(100), older(*s, 48000), s->books = true, g_who = 1;
        pass(20000), older(*s, 53000), g_who = 0;
        pass(1000), ledger::accountForMod(3000), pass(20000);
        check("4.8: the character changed when it left, and he earned something meanwhile", s->account == 56000 && g_notes.empty(), num(s->account) + g_notes + g_log);
        cut.clear();
        for (int left = 50; left < 1000; left += 50) {  // earned right behind it
            const auto p = fresh();
            p->books = false;
            ledger::accountForMod(-2000);
            pass(static_cast<uint64_t>(left)), older(*p, 48000), p->books = true;
            pass(50), older(*p, 53000);
            pass(9000), ledger::accountForMod(3000), pass(20000);
            if (p->account != 56000) cut += num(left) + ": " + num(p->account) + "; ";
        }
        check("4.8: something was earned the very moment after it left", cut.empty(), cut);
        const auto w = fresh();
        w->books = false;
        ledger::accountForMod(-2000);
        pass(8000), nobody(true), pass(1000), older(*w, 49000), w->books = true, nobody(false);
        pass(1000), ledger::accountForMod(2000), pass(20000);
        check("4.8: what never left while everybody could look has not left either when the body was gone later", w->account == 49000 && times(g_notes, "not paid in") == 1, num(w->account) + g_notes + g_log);
        const auto r = fresh();
        r->late = 1000;
        ledger::accountForMod(-2000), ledger::accountForMod(2000);
        pass(500);
        r->account -= 10, put(r->stacks[0]->bytes, 0x18, int64_t{49990});
        pass(9000);
        check("4.8: money that leaves after something was bought comes back", r->account == 49990 && r->committed == 2 && !has(g_notes, "not paid in") && !ledger::busy(), num(r->account) + g_notes + g_log);
        const auto k = fresh();  // a loading screen that takes longer than a minute
        ledger::accountForMod(-2000);
        pass(3000);
        load(true), older(*k, 50000);
        pass(80000);
        ledger::accountForMod(2000);
        pass(3000), load(false), pass(9000);
        check("4.8: a long loading screen makes no money", k->account == 50000 && times(g_notes, "not paid in") == 1, num(k->account) + g_notes);
        const auto j = fresh();
        ledger::accountForMod(-500);
        pass(6000);
        load(true), older(*j, 50000);
        ledger::accountForMod(500);
        pass(1000), load(false), pass(9000), load(true);
        const bool waits = ledger::accountForMod(300).outcome == Outcome::waiting;
        pass(1000), load(false), pass(9000);
        check("4.8: what came back is kept once, the next wage comes in full", waits && j->account == 50300 && times(g_notes, "not paid in") == 1, num(j->account) + g_notes);
    }
}

// R7, R10, R15: a booking nobody could judge while it was asked for stands in the way of no other one.
void unpayable() {
    constexpr uint32_t kApple = 0xF7680B7A;
    {
        const auto g = fresh();
        load(true);
        check("R15: more than the wallet holds waits during a load", ledger::walletForMod(-15000).outcome == Outcome::waiting);
        pass(500);
        load(false), g_fadingIn = true;  // the numbers are right again, a booking has to wait still
        pass(100);
        check("R15: it takes nothing from what the others see", ledger::cashWithWaiting() == 1000, num(ledger::cashWithWaiting()));
        const Answer no = ledger::walletForMod(-1001), b = ledger::walletForMod(-50);
        check("R15: nor from what they may spend", b.outcome == Outcome::waiting && ledger::cashWithWaiting() == 950, b.text);
        check("R7: and a refusal names what is there", no.outcome == Outcome::refused && no.text == "Wallet: not enough cash ($1000 of $1001)", no.text);
        g_fadingIn = false;
        pass(9000);
        check("R15: theirs is made, the other one is given up", g->wallet == 950 && !ledger::busy() && has(g_log, "a mod's booking of $-15000 was given up"), g_log);
        const auto h = fresh();
        h->wallet = 10000;
        load(true);
        check("R15: also when both are asked for while it loads", ledger::walletForMod(-15000).outcome == Outcome::waiting && ledger::walletForMod(-8000).outcome == Outcome::waiting);
        pass(500), load(false), pass(9000);
        check("R15: the one that can be paid is paid", h->wallet == 2000 && !ledger::busy(), num(h->wallet));
    }
    {
        const auto g = fresh();
        g->bag[kApple] = 5;
        load(true);
        check("R10: more goods than there are wait during a load", ledger::moveGoods(kApple, -10).outcome == Outcome::waiting);
        pass(500);
        load(false), g_fadingIn = true;
        pass(100);
        const Answer all = ledger::moveGoods(kApple, -6), one = ledger::moveGoods(kApple, -1);
        check("R10: and take nothing from the others", all.outcome == Outcome::refused && one.outcome == Outcome::waiting, one.text);
        g_fadingIn = false;
        pass(5000);
        check("R10: whose order is made", g->bag[kApple] == 4 && !ledger::busy(), num(g->bag[kApple]));
    }
    {  // R15: 20 seconds of its own for everybody
        const auto g = fresh();
        g->space = {{1, 9}, {2, 9}};
        load(true);
        ledger::moveGoods(1, 1);
        pass(19000);
        check("R15: goods of a second mod wait", ledger::moveGoods(2, 1).outcome == Outcome::waiting);
        pass(1500);
        load(false);
        pass(3000);
        check("R15: they do not end with those of the first one", g->bag[1] == 0 && g->bag[2] == 1 && times(g_notes, "Items: 1 of 1 could not be given") == 1 && !ledger::busy(), g_notes + g_log);
        const auto h = fresh();
        std::vector<ledger::Wish> list;
        for (uint32_t i = 1; i <= 7; ++i) h->space[i] = 9;
        for (uint32_t i = 1; i <= 6; ++i) list.push_back({i, 5, "x"});
        g_saving = true;
        ledger::giveSoon(list, "Food and drinks"), ledger::moveGoods(7, 2);
        pass(20100);
        check("R15: one click ends as a whole, and is told once", g_notes == "Give items: it could not be booked in time - try again\n" && ledger::busy(), g_notes);
        g_saving = false;
        pass(3000);
        int have = 0;
        for (const auto& b : h->bag) have += b.second;
        check("R15: and the mod's goods behind it come", have == 2 && h->bag[7] == 2 && !ledger::busy(), num(have));
        const auto i = fresh();
        i->space = {{1, 9}, {2, 9}};
        ledger::walletForMod(-20), ledger::giveSoon({{1, 1, "Apple"}}, "Apple"), ledger::moveGoods(2, 1);
        put(i->body + 0x200, 0x9C, 43u);  // no inventory for a moment
        pass(6000);
        put(i->body + 0x200, 0x9C, 42u);
        pass(3000);
        check("R15: a click without an inventory does not end a mod's goods", i->bag[1] == 0 && i->bag[2] == 1 && has(g_notes, "Give items: player inventory not available") && !has(g_notes, "could not be given"), g_notes);
    }
}

// What the game refuses: it stops nobody else, it ends, and whoever was told that something comes is told that it did not.
void refusals() {
    constexpr uint32_t kApple = 0xF7680B7A;
    for (const uint32_t bad : {1u, 3u, 6u}) {
        const auto g = fresh();
        std::vector<ledger::Wish> list;
        for (uint32_t i = 1; i <= 6; ++i) g->space[i] = 9, list.push_back({i, 5, "x"});
        g->picky = {bad};
        ledger::giveSoon(list, "Food and drinks");
        pass(5000);
        int have = 0;
        for (const auto& b : g->bag) have += b.second;
        check("R27: one of six goods is refused, the others come: " + num(bad), have == 25 && g->bag[bad] == 0 && g_notes == "Food and drinks: 25 of 30 are yours now\n" && tidy(*g) && !ledger::busy(), num(have) + " " + g_notes + end(*g));
        const auto h = fresh();
        for (uint32_t i = 1; i <= 6; ++i) h->space[i] = 99;
        h->never = {bad};
        ledger::giveSoon(list, "Food and drinks");
        pass(12000);
        have = 0;
        for (const auto& b : h->bag) have += b.second;
        check("R20: one of six spoils the transaction, the others come: " + num(bad), have == 25 && h->bag[bad] == 0 && g_notes == "Food and drinks: 25 of 30 are yours now\n" && tidy(*h) && !ledger::busy(), num(have) + " " + g_notes + end(*h));
    }
    {
        const auto g = fresh();
        g->space = {{1, 9}, {2, 9}, {3, 0}, {4, 9}}, g->picky = {1};
        const auto r = ledger::bookIn(address(g->inv), 0, {{1, 2}, {2, 2}, {3, 1}, {4, 1}});
        check("R27: what the game said to each entry", r.ok() && r.amount == 3 && r.each == std::vector<int64_t>{0, 2, 0, 1} && r.said == std::vector<Booked>{Booked::refused, Booked::done, Booked::noRoom, Booked::done} && tidy(*g), end(*g));
        const auto h = fresh();
        h->space = {{1, 9}, {2, 9}}, h->picky = {1};
        ledger::walletForMod(-20);
        check("R27: things of two mods wait", ledger::moveGoods(1, 1).outcome == Outcome::waiting && ledger::moveGoods(2, 1).outcome == Outcome::waiting);
        pass(6000);
        check("R27: one mod's refused thing does not cost the other's", h->bag[1] == 0 && h->bag[2] == 1 && !ledger::busy(), g_log);
        check("R27: and the player reads that one did not come", has(g_notes, "Items: 1 of 1 could not be given (see the VINCOHook log)") && times(g_notes, "could not be given") == 1, g_notes);
    }
    {  // The account
        const auto g = fresh();
        g->takes = false;
        ledger::accountForMod(300);  // refused at once: the mod knows
        check("R20: said at once", g_notes.empty() && !ledger::busy());
        g->takes = true;
        ledger::walletForMod(5);
        check("R15: into the account, in its turn", ledger::accountForMod(300).outcome == Outcome::waiting);
        g->takes = false;
        pass(30000);
        check("R15: an amount the game keeps refusing is given up", !ledger::busy() && has(g_notes, "Bank: $300 could not be paid in (see the VINCOHook log)") && times(g->calls, "commit") <= 4, g_notes + g->calls);
        g->takes = true;
        check("R15: and blocks no other booking", ledger::accountForMod(-500).outcome == Outcome::done && g->account == 49500, g_log);
        const auto h = fresh();
        ledger::walletForMod(5), ledger::accountForMod(300);
        pass(1000);
        h->faultIn = "both";  // cannot be read any more
        pass(40000);
        check("R15: neither does one whose account cannot be read", !ledger::busy() && has(g_notes, "Bank: $300 could not be paid in"), g_notes + g_log);
        const auto i = fresh();
        g_saving = true;
        ledger::accountForMod(300);
        pass(40000);
        g_saving = false, i->takes = false;
        pass(1000);
        i->takes = true;
        pass(15000);
        check("R15: but its 20 seconds do not run before its turn", times(i->calls, "commit") == 2 && i->account == 50300 && !ledger::busy() && !has(g_notes, "could not"), g_notes);
    }
    {  // R27: only a part fits
        const auto g = fresh();
        g->rooms = {room(30)};
        ledger::walletForMod(5);
        check("R27: more than fits waits", ledger::accountForMod(1000).outcome == Outcome::waiting);
        pass(8000);
        check("R27: the account takes a part, and the player reads it", g->account == 50030 && has(g_notes, "Bank: $30 of $1000 paid in - more does not fit into the account for now") && !ledger::busy(), g_notes);
        const auto h = fresh();
        h->wallet = 19000;
        ledger::walletForMod(500);
        check("R27: into the wallet as well", ledger::walletForMod(4000).outcome == Outcome::waiting);
        pass(8000);
        check("R27: and there it is said, too", h->wallet == 20000 && has(g_notes, "Wallet: $500 of $4000 paid in - more does not fit into the wallet"), g_notes);
    }
    for (const char* const place : {"findRoom", "usable"}) {  // R21: also when the game is only asked
        const auto g = fresh();
        g->space[kApple] = 9;
        ledger::walletForMod(-20);
        g->faultIn = place;
        const Answer a = ledger::moveGoods(kApple, 1);
        check(std::string("R21: a fault in the look for a place: ") + place, a.outcome == Outcome::fault && has(a.text, "do not save, load your save") && has(g_notes, "Items: the game's transaction faulted") && times(g_notes, "faulted") == 1, a.text + g_notes);
        g->faultIn.clear();
        pass(5000);
        check(std::string("R21: and goods are off: ") + place, ledger::moveGoods(kApple, 1).outcome == Outcome::refused && !g->bag[kApple] && !ledger::busy(), end(*g));
    }
    {
        const auto g = fresh();
        g->faultIn = "walk";
        check("R21: a fault while only the stacks are read", ledger::stacksOf(ledger::kAccount).empty() && has(g_notes, "Bank: the game's transaction faulted") && has(g_notes, "do not save") && ledger::accountIn(5).outcome == Outcome::refused, g_notes);
    }
}

// R26: say what is, also when it cannot be read.
void unreadable() {
    constexpr uint32_t kApple = 0xF7680B7A;
    constexpr uint64_t kCount = 0x0368842118780FA2ull;  // the native that counts one thing
    {
        const auto g = fresh();
        g->space[kApple] = 9;
        ledger::give(kApple, 3, "Apple"), g_silent = kCount;
        pass(1500);
        check("R26: a count that cannot be read afterwards", g_notes == "Apple: 3 booked, but the count cannot be read right now - look into your bag in the game\n" && !ledger::busy(), g_notes);
        const auto h = fresh();
        h->space[kApple] = 9, g_silent = kCount;
        ledger::give(kApple, 3, "Apple"), g_silent = 0;
        pass(1500);
        check("R26: one that could not be read before", g_notes == "Apple: you have 3 now\n", g_notes);
        const auto j = fresh();
        j->space = {{1, 9}, {2, 9}}, j->bag[1] = 1, g_silent = kCount;
        ledger::giveSoon({{1, 3, "x"}, {2, 2, "y"}}, "Food and drinks"), g_silent = 0;
        pass(1500);
        check("R26: then no more is said than was booked", g_notes == "Food and drinks: 5 of 5 are yours now\n", g_notes);
        const auto i = fresh();
        i->space[kApple] = 9;
        ledger::give(kApple, 3, "Apple");
        load(true), pass(1500), load(false), pass(1500);
        check("R26: after a load it is another bag", !has(g_notes, "Apple") && has(g_log, "not counted, a load or another character came in between") && !ledger::busy(), g_notes);
    }
    for (const bool mod : {false, true}) {
        const auto g = fresh();
        mod ? ledger::accountForMod(5) : ledger::accountIn(5);
        g->faultIn = "both";
        pass(8000);
        check(std::string("R26: an account that cannot be read afterwards") + (mod ? ", a mod's booking" : ""), g_notes == "Bank: balance not readable after the booking - check the bank app before you save\n" && !ledger::busy(), g_notes);
    }
    {
        const auto g = fresh();
        ledger::wallet(5);
        g->faultIn = "cash";  // the second reader of the wallet
        pass(5000);
        check("R26: one of the two readers of the wallet is silent", g_notes == "Wallet: balance not readable after the booking - check the wallet in game\n" && !ledger::busy(), g_notes);
    }
    {
        const auto g = fresh();
        g->books = false;
        ledger::accountForMod(-2000);
        pass(8000);
        check("R26: money of a mod that did not leave", g_notes == "Bank: the game took $2000 out, but the balance reads $50007 (was $50007) - check the bank app before you save\n", g_notes);
    }
    for (const auto& [code, text] : std::vector<std::pair<int, const char*>>{{112, "the disk is full"}, {39, "the disk is full"}, {32, "another program holds a file"}, {33, "another program holds a file"}, {5, "Windows does not allow it"}, {3, "a file or folder is gone"}, {1392, "Windows error 1392"}})
        check("copy: why it failed, in our own words: " + num(code), ledger::fileTrouble(code) == text, ledger::fileTrouble(code));
}

void reading() {
    const auto g = fresh();
    check("read: each purse", ledger::cash() == 1000 && ledger::account() == 50000 && ledger::savings() == 7 && ledger::stash() == 11 && ledger::accountAndSavings() == 50007);
    g->calls.clear(), g->wallet = 1700;
    for (int i = 0; i < 100; ++i) ledger::cash(), ledger::accountAndSavings();
    check("read: not in every picture", g->calls.empty() && ledger::cash() == 1000);
    g_clock += 250;
    check("read: four times a second", ledger::cash() == 1700);
    ledger::wallet(-700);
    check("read: at once after a booking", ledger::cash() == 1000 && ledger::cashWithWaiting() == 1000);
    check("read: the row", ledger::balancesText() == "Balances: Cash $1000; Bank $50007; Stash $11; Total $51018" && ledger::walletText() == "Wallet balance: $1000", ledger::balancesText());
    g_missing = 0x0B7C990;
    check("read: a getter that was changed", has(ledger::balancesText(), "Stash code differs"));
    g_missing = 0;
    addStack(*g, 20), addStack(*g, 1);
    check("read: the stacks of the account", ledger::stacksOf(ledger::kAccount).size() == 2 && ledger::stacksOf(ledger::kAccount)[1].count == 20 && ledger::stacksOf(ledger::kAccount)[1].slot == 0x4321);
    // Money of another purse lies in the same container, in another slot. It is not the account's.
    addStack(*g, 777), put(g->stacks.back()->bytes, 0x40, 0x9999u), g->foreign = std::move(g->stacks.back()), g->stacks.pop_back();
    const auto mine = ledger::stacksOf(ledger::kAccount);
    check("read: money in another slot of the same container is not the account's", mine.size() == 2 && std::none_of(mine.begin(), mine.end(), [](const ledger::Stack& s) { return s.count == 777; }), num(static_cast<int64_t>(mine.size())));
    g->foreign.reset();
    for (int i = 0; i < 30; ++i) addStack(*g, 5);
    check("read: at most 16 of them", ledger::stacksOf(ledger::kAccount).size() <= 16 && tidy(*g), end(*g));
    g->wallet = -5, g_clock += 1000;
    check("R12: a negative balance is none", ledger::cash() == -1);
    {  // Faults while reading: three in a row, then quiet until a load
        const auto h = fresh();
        h->faultIn = "balance";
        for (int i = 0; i < 20; ++i) g_clock += 250, ledger::cash();
        check("read: a function that faults rests after three times", times(h->calls, "balance") == 3 && ledger::cash() == -1 && times(g_log, "reading: FAULT 0xC0000005 in balance") == 3 && has(g_log, "it rests until the next load"), h->calls + g_log);
        check("read: the others do not", ledger::accountAndSavings() == 50007);
        h->faultIn.clear(), g_clock += 250;
        pass(100);
        check("read: it stays so", ledger::cash() == -1);
        g_loading = true;
        pass(100);
        g_loading = false;
        g_clock += 250;
        check("read: after a load it is asked again", ledger::cash() == 1000);
        for (const char* const name : {"balance", "inventoryOf"}) {  // one bad moment of the game, in which several things are read
            const auto k = fresh();
            k->faultIn = name;
            check(std::string("read: not in this round: ") + name, ledger::cash() == -1 && ledger::account() == -1 && ledger::savings() == -1 && !ledger::wallet(5).ok() && times(k->calls, name) == 1 && times(g_log, "FAULT") == 1, k->calls + g_log);
            check(std::string("read: the reason stays the same: ") + name, has(ledger::wallet(5).text, name[0] == 'b' ? "balance not readable" : "inventory lookup faulted (0xC0000005)"), ledger::wallet(5).text);
            k->faultIn.clear(), g_clock += 250;
            check(std::string("read: one bad moment is one fault: ") + name, ledger::cash() == 1000 && ledger::account() == 50000 && ledger::savings() == 7 && ledger::wallet(5).ok(), g_log);
            const auto m = fresh();
            ledger::wallet(5), pass(1450);
            m->faultIn = name, ledger::stash(), m->faultIn.clear();
            pass(1000);
            check(std::string("read: a bad moment right before the wallet is read back: ") + name, has(g_notes, "balance now $1005") && !ledger::busy(), g_notes);
            const auto l = fresh();
            l->faultIn = name;
            for (int n = 0; n < 12; ++n) ledger::cash(), ledger::account(), ledger::tick(), g_clock += 50;
            l->faultIn.clear(), g_clock += 60000;
            check(std::string("read: but three rounds are three: ") + name, ledger::cash() == -1 && times(l->calls, name) == 3 && has(g_log, "it rests until the next load"), l->calls + g_log);
        }
        for (const char* const name : {"cash", "balance", "inventoryOf"}) {
            const auto m = fresh();
            m->faultIn = name;
            check(std::string("read: a mod's booking waits for a better moment: ") + name, ledger::walletForMod(-20).outcome == Outcome::waiting && ledger::walletForMod(5).outcome == Outcome::waiting, name);
            m->faultIn.clear();
            pass(8000);
            check(std::string("read: and is made in it: ") + name, m->wallet == 985 && !ledger::busy(), num(m->wallet));
        }
        for (const char* const name : {"both", "balance", "inventoryOf"}) {  // 2.5, 2.8: a load is when faults are most likely, and it may be a long one
            const auto n = fresh();
            const auto minute = [] {
                g_log.clear(), g_game->calls.clear();
                for (int ms = 0; ms < 60000; ms += 50) ledger::accountAndSavings(), ledger::cash(), ledger::tick(), g_clock += 50;
            };
            const auto quiet = [&](int most) { return times(g_log, "FAULT") >= 1 && times(g_log, "FAULT") <= most && times(n->calls, name) == times(g_log, "FAULT") && times(g_log, "it rests until the next load") == 1; };
            load(true), n->faultIn = name;
            minute();
            check(std::string("read: three rounds in a load, however long it takes: ") + name, quiet(3), g_log.substr(0, 600));
            load(false);
            minute();
            check(std::string("read: and three after it: ") + name, quiet(3), g_log.substr(0, 600));
            load(true), pass(1000), n->faultIn.clear(), load(false), pass(300);
            check(std::string("read: what rested in a load is asked again when it is over: ") + name, ledger::accountAndSavings() == 50007 && ledger::cash() == 1000 && ledger::wallet(5).ok(), g_log);
        }
        {  // One purse faults, the others answer
            const auto n = fresh();
            int64_t least = 1000;
            for (int ms = 0; ms < 60000; ms += 50) {
                least = std::min(least, ledger::cash());
                n->faultIn = "balance", ledger::stash(), n->faultIn.clear();
                g_clock += 50;
            }
            check("read: a purse that always faults rests, though the others answer", times(g_log, "FAULT") == 3 && times(g_log, "in balance of 0xA1768710 - it rests until the next load") == 1 && ledger::stash() == -1, g_log.substr(0, 600));
            check("read: and they do", least == 1000 && ledger::savings() == 7 && ledger::wallet(5).ok(), num(least));
            pass(100), load(true), pass(100), load(false), pass(300);
            check("read: after a load it answers again", ledger::stash() == 11);
        }
        const auto i = fresh();
        i->faultIn = "balance";
        ledger::cash(), g_clock += 250, ledger::cash(), i->faultIn.clear(), g_clock += 250;
        check("read: two faults are not three", ledger::cash() == 1000);
        i->faultIn = "inventoryOf";
        for (int n = 0; n < 5; ++n) ledger::open("Wallet"), g_clock += 250;
        check("read: the look for your inventory rests as well", times(i->calls, "inventoryOf") == 6 && has(ledger::open("Wallet").text, "load a save first") && !ledger::wallet(5).ok() && booksNothing(*i), i->calls);
    }
}

// R16
void copies() {
    const fs::path title = g_work / "data" / "title", saves = title / "saves";
    const auto clean = [&] {
        std::error_code e;
        fs::remove_all(copiesIn(), e);
    };
    clean();
    {
        std::error_code e;
        fs::create_directories(saves / "SARC0001" / "deep" / "deeper", e), fs::create_directory(saves / "empty", e);  // for this copy only
        std::ofstream(saves / "SARC0001" / "deep" / "deeper" / "c.bin", std::ios::binary) << "deep";
        const auto g = fresh(false);
        ledger::cash(), ledger::open("Wallet"), ledger::balancesText();
        check("R16: reading copies nothing", savesMade() == 0);
        check("R16: neither does a booking that is refused", !ledger::wallet(-5000).ok() && savesMade() == 0);
        check("R16: the first booking of any kind", ledger::wallet(5).ok() && savesMade() == 1 && has(g_log, "saves copied to saves.before-vinco-wallet-"), g_log);
        check("R16: and before it", g_log.find("saves copied") < g_log.find("wallet in"));
        pass(5000);
        ledger::accountIn(5), pass(6000), ledger::wardrobeIn(1), pass(2000);
        std::string where;
        check("R16: once a session", ledger::copySaves(&where, L"garage").empty() && savesMade() == 1 && where.rfind("saves.before-vinco-wallet-", 0) == 0 && g->committed == 1, where);
        std::ifstream f(copiesIn() / fs::u8path(where) / "SARC0001" / "a.bin", std::ios::binary);
        std::stringstream text;
        text << f.rdbuf(), f.close();
        check("R16: every file as it was", text.str() == std::string(5000, 'a') && fs::file_size(copiesIn() / fs::u8path(where) / "b.bin") == 3);
        check("R16: folders in folders as well, and one without a file", fs::file_size(copiesIn() / fs::u8path(where) / "SARC0001" / "deep" / "deeper" / "c.bin", e) == 4 && fs::is_directory(copiesIn() / fs::u8path(where) / "empty", e));
        fs::remove_all(saves / "SARC0001" / "deep", e), fs::remove(saves / "empty", e);
        clean();
        const auto after = fresh(false);
        std::string early;
        check("R16: the setup makes its copy, once", ledger::anySaves() && ledger::backUp(&early, vhsave::kSetupCopy).empty() && ledger::backUp(&early, vhsave::kSetupCopy).empty() && savesMade() == 1, g_log);
        // The copy of an old setup that is whole and could not get its name, and what a game that ended in the middle left.
        const fs::path held = copiesIn() / "saves.before-vinco-setup-20200101-000000-incomplete", broken = copiesIn() / "saves.before-vinco-bank-20200102-000000-incomplete";
        fs::create_directories(held, e), fs::create_directories(broken, e);
        std::ofstream(held / "a.bin") << "first";
        std::ofstream(held.native() + vhsave::kWhole) << "x";
        const auto booked = ledger::wallet(5);
        check("R16: a whole copy that had no name yet gets it, one that is broken goes", fs::exists(copiesIn() / "saves.before-vinco-setup-20200101-000000" / "a.bin") && !fs::exists(held) && !fs::exists(held.native() + vhsave::kWhole) && !fs::exists(broken), g_log);
        fs::remove_all(copiesIn() / "saves.before-vinco-setup-20200101-000000", e);
        check("R16: the first booking after the setup is made", booked.ok(), g_log);
        check("R16: ... and gets a copy of its own", savesMade() == 2, g_log);
        check("R16: ... only one", ledger::copySaves(&where, L"garage").empty() && savesMade() == 2 && where != early, where);
        clean();
    }
    for (const char* const way : {"account", "goods", "clothes", "raw", "second", "mod"}) {
        const auto g = fresh(false);
        g->space[1] = 5;
        const std::string w = way;
        if (w == "account") ledger::accountIn(5);
        if (w == "goods") ledger::give(1, 1, "x");
        if (w == "clothes") ledger::wardrobeIn(1);
        if (w == "raw") ledger::bookInto(address(g->inv), 0, 1, 1, g_gun, 1, ledger::kReasonIn, Kind::garage);
        if (w == "second") ledger::requestInto(0xBEEF, 1, g_gun, 0x99);
        if (w == "mod") ledger::walletForMod(-5);
        check("R16: also for " + w, savesMade() == 1, g_log);
        clean();
    }
    {  // No folder, no booking
        std::error_code e;
        fs::rename(saves, title / "elsewhere", e);
        const auto g = fresh(false);
        const Answer a = ledger::wallet(5), b = ledger::accountIn(5);
        check("R16: when the copy fails nothing is booked", !e && !a.ok() && !b.ok() && has(a.text, "no save folder found") && booksNothing(*g), a.text + e.message());
        ledger::walletForMod(5);
        fs::rename(title / "elsewhere", saves, e);
        check("R16: it is not tried every tick", !ledger::wallet(5).ok());
        g_clock += 10000;
        check("R16: but again later", ledger::wallet(5).ok() && savesMade() == 1, g_log);
        clean();
        const auto h = fresh(false);
        const HANDLE locked = CreateFileW((saves / "b.bin").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        const Answer c = ledger::wallet(5);
        CloseHandle(locked);
        check("R16: a copy that is not whole does not count", locked != INVALID_HANDLE_VALUE && !c.ok() && has(c.text, "save backup failed") && booksNothing(*h), c.text);
        check("R16: and nothing of it stays", savesMade() == 0);
        clean();
    }
    const auto hold = [](const fs::path& p, DWORD share) { return CreateFileW(p.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); };
    {  // A disk that is full, a file somebody holds: whoever books, books again. Two minutes with a click every second
        const auto g = fresh(false);
        const HANDLE locked = hold(saves / "b.bin", 0);
        g_saving = true;
        check("R16: a mod's money waits for the copy", ledger::accountForMod(300).outcome == Outcome::waiting && ledger::walletForMod(-5).outcome == Outcome::waiting);
        g_saving = false;
        int most = 0;
        for (int i = 0; i < 120; ++i) pass(1000), ledger::wallet(5), most = std::max(most, savesMade());
        check("R16: copies that fail do not pile up", most == 0, num(most));
        check("R16: and are tried less and less often", times(g_log, "at the earliest") >= 3 && times(g_log, "at the earliest") <= 5, num(times(g_log, "at the earliest")));
        check("R16: the player reads why, once, in words of ours", times(g_notes, "save backup failed (another program holds a file) - nothing changed") == 1, g_notes);
        check("R15: and what became of a mod's money", has(g_notes, "Bank: $300 could not be paid in (see the VINCOHook log)") && booksNothing(*g), g_notes);
        CloseHandle(locked);
        pass(120000);
        check("R16: when the copy can be made, it goes on", ledger::wallet(5).ok() && savesMade() == 1 && ledger::copySaves(nullptr, L"test").empty(), g_log);
        clean();
    }
    {  // Even what failed is held by somebody
        const auto g = fresh(false);
        const HANDLE locked = hold(saves / "b.bin", 0);
        HANDLE part = INVALID_HANDLE_VALUE;
        g_onLog = [&](const std::string&) {
            std::error_code e;
            for (const auto& one : fs::directory_iterator(copiesIn(), e))
                if (part == INVALID_HANDLE_VALUE && one.is_directory()) part = hold(one.path(), FILE_SHARE_READ | FILE_SHARE_WRITE);
        };
        ledger::wallet(5);
        g_onLog = nullptr;
        CloseHandle(locked);
        int most = 0;
        for (int i = 0; i < 120; ++i) pass(1000), ledger::wallet(5), most = std::max(most, savesMade());
        std::error_code e;
        std::string name;
        for (const auto& one : fs::directory_iterator(copiesIn(), e))
            if (one.is_directory()) name = one.path().filename().u8string();
        check("R16: one that cannot be removed stays the only one, with a name nobody takes for a good copy", part != INVALID_HANDLE_VALUE && most == 1 && has(name, "-incomplete") && booksNothing(*g), num(most) + " " + name);
        CloseHandle(part);
        pass(120000);
        check("R16: and goes as soon as it can", ledger::wallet(5).ok() && savesMade() == 1 && !has(ledger::copySaves(nullptr, L"test"), "failed"), g_log);
        for (const auto& one : fs::directory_iterator(copiesIn(), e))
            if (one.is_directory()) name = one.path().filename().u8string();
        check("R16: a whole one has the name of a whole one", !has(name, "incomplete"), name);
        clean();
    }
    {  // 4.13: the copy beside what is there
        const auto g = fresh(false);
        const auto same = [](int a, int b, int c, int d) {
            const ledger::SavesNow n = ledger::compareSaves();
            return n.same == a && n.written == b && n.wrong == c && n.unread == d && n.first.empty() == !c;
        };
        check("copy beside the saves: none yet", same(0, 0, 0, 0));
        std::string where;
        ledger::copySaves(&where, L"test");
        const fs::path copy = copiesIn() / fs::u8path(where);
        check("copy beside the saves: as it was", same(2, 0, 0, 0));
        const auto write = [](const fs::path& file, const std::string& text, int hours) {  // hours: 0 leaves the time as it was
            std::error_code e;
            const fs::file_time_type at = fs::last_write_time(file, e);
            std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
            fs::last_write_time(file, (e ? fs::last_write_time(file) : at) + std::chrono::hours(hours), e);
        };
        write(saves / "b.bin", "abcd", 1), write(saves / "new.bin", "x", 1);
        check("copy beside the saves: what the game wrote since is no fault", same(1, 2, 0, 0));
        write(saves / "b.bin", "abc", -1), fs::remove(saves / "new.bin");
        check("copy beside the saves: and as before", same(2, 0, 0, 0));
        write(copy / "SARC0001" / "a.bin", std::string(4999, 'a') + "b", 0);
        check("copy beside the saves: one byte is wrong", same(1, 0, 1, 0));
        write(copy / "SARC0001" / "a.bin", std::string(5000, 'a'), 0), fs::remove(copy / "b.bin");
        check("copy beside the saves: one is missing", same(1, 0, 1, 0));
        const HANDLE locked = hold(saves / "SARC0001" / "a.bin", 0);
        fs::copy_file(saves / "b.bin", copy / "b.bin");
        check("copy beside the saves: one that is held says nothing", same(1, 0, 0, 1));
        CloseHandle(locked);
        clean();
    }
    {  // Bounded, beside nothing, and only names of ours go
        std::error_code e;
        fs::create_directories(copiesIn() / "mine", e);
        for (int i = 10; i < 25; ++i) fs::create_directories(copiesIn() / ("saves.before-vinco-bank-202001" + std::to_string(i) + "-120000") / "x", e);
        fs::create_directories(copiesIn() / "saves.before-vinco-bank-20200101-120000-incomplete" / "x", e);
        const auto g = fresh(false);
        int beside = 0;
        const bool good = ledger::wallet(5).ok();
        for (const auto& one : fs::directory_iterator(title, e)) beside += one.path() != saves;
        check("copies: ten at most, the oldest go, what is not ours stays", good && savesMade() == 10 && fs::exists(copiesIn() / "mine") && fs::exists(copiesIn() / "saves.before-vinco-bank-20200124-120000") &&
                                                                               !fs::exists(copiesIn() / "saves.before-vinco-bank-20200115-120000"), num(savesMade()));
        check("copies: nothing is made in the game's folder", beside == 0 && fs::exists(copiesIn() / "WHERE-THEY-BELONG.txt"));
        clean();
    }
    {  // The save protection of the player: asked right before the first change, also for what waits
        const auto g = fresh(false);
        static bool open = false;
        static std::wstring asked;
        ledger::setGuard([](const wchar_t* what, std::string* why) { return asked = what, open || (*why = "Save protection: no", false); });
        const Answer no = ledger::wallet(5);
        check("protection: nothing is booked and nothing copied", !no.ok() && has(no.text, "Save protection: no") && booksNothing(*g) && savesMade() == 0 && asked == L"wallet", no.text);
        open = true;
        check("protection: with a yes at once", ledger::wallet(5).ok() && savesMade() == 1);
        pass(5000), open = false;
        check("protection: and asked every time, not only before the copy", !ledger::accountIn(5).ok() && asked == L"bank");
        ledger::setGuard(nullptr);
        clean();
    }
    {  // The folder that was written last
        fs::create_directories(g_work / "roaming" / "app.skuza.vodka" / "data" / "title" / "saves");
        const fs::path newer = g_work / "roaming" / "app.skuza.vodka" / "data" / "title" / "saves" / "c.bin";
        std::ofstream(newer) << "newer";
        std::error_code e;
        fs::last_write_time(newer, fs::last_write_time(saves / "b.bin") + std::chrono::hours(48), e);
        const auto g = fresh(false);
        std::string where;
        const std::string why = ledger::copySaves(&where, L"garage");
        check("R16: of several folders the one written last", why.empty() && fs::exists(copiesIn() / fs::u8path(where) / "c.bin") && savesMade() == 1, why + where);
        fs::remove_all(g_work / "roaming", e);
        clean();
    }
}

// Everything in any order, with loads, silent natives, code changed by somebody and faults in between. Whatever happens: nothing stays open,
// the wallet stays within its limits, the account keeps its dollar, and two bookings of different kinds never follow each other at once.
void storm(int rounds, unsigned seed) {
    std::mt19937 dice(seed);
    const auto roll = [&dice](int n) { return static_cast<int>(dice() % static_cast<unsigned>(n)); };
    static const char* const kPlaces[] = {"inventoryOf", "usable", "bucketRules", "open", "findRoom", "makeEntry", "addEntry", "addRemoval", "dropEntry", "commit", "delete", "heapFree", "walk", "balance", "cash", "both", "payIn", "payOut", "submit", "newRequest", "lockTake"};
    std::string wrong;
    const auto say = [](const Answer& a) {
        if (has(a.text, "$-")) g_below += a.text + "\n";
    };
    int booked = 0, faults = 0;
    g_below.clear();
    for (int round = 0; round < rounds && wrong.empty(); ++round) {
        const auto game = fresh();
        Game& g = *game;
        g.wallet = roll(20001), g.stacks.clear(), g.forgets = true, g.late = roll(3) ? static_cast<uint64_t>(roll(3000)) : 0;
        int64_t money = 0;
        for (int i = roll(5); i >= 0; --i) {
            const int64_t n = 2 + roll(60000);
            money += n, addStack(g, n);
        }
        g.account = money;
        g.rooms.clear();
        for (int i = roll(8); i > 0; --i) g.rooms.push_back(room(roll(4) ? roll(400000) : 0, roll(5) ? 0x33u : 0u, roll(4) ? Guid{0x11, 0x22} : g_gun));
        for (uint32_t i = 1; i <= 4; ++i) g.space[i] = roll(40), g.bag[i] = roll(12);
        uint64_t lastAt = 0;
        int last = -1;
        std::string story;
        for (int turn = 0; turn < 60 && wrong.empty(); ++turn) {
            const uint32_t number = g.number;
            const int faultsBefore = times(g_log, "FAULT");
            if (!roll(40)) g.faultIn = kPlaces[roll(static_cast<int>(std::size(kPlaces)))], g.faultAfter = roll(3);
            if (!roll(25)) g_loading = !g_loading;
            else if (g_loading && !roll(3)) g_loading = false;
            if (g_loading) g.later.clear();  // another save: what had not shown yet never happens
            g_you = g_loading && roll(4) ? Ped{} : Ped{5, 6};
            g.picky.clear(), g.never.clear();
            if (!roll(6)) (roll(2) ? g.picky : g.never).insert(1u + static_cast<uint32_t>(roll(4)));
            if (!roll(30)) g_who = roll(4) ? 0 : roll(3) - 1;
            else if (!roll(4)) g_who = 0;
            if (!g_you.valid()) g_who = -1;
            if (!roll(30)) g_missing = roll(2) ? 0x2EC2410u : 0x11FC930u;
            else if (!roll(3)) g_missing = 0;
            g.takes = roll(12) != 0, g.opens = roll(15) != 0, g.adds = roll(10) ? 1 : -roll(3), g.usable = roll(20) != 0;
            const int act = roll(13), amount = 1 + roll(30000);
            const uint32_t goods = 1u + static_cast<uint32_t>(roll(4));
            int kind = -1;  // what may be booked by this call at once; the tick books what waits
            switch (act) {
            case 0: say(ledger::wallet(roll(2) ? amount : -amount)), kind = 0; break;
            case 1: say(ledger::walletForMod(roll(2) ? amount % 5000 + 1 : -amount)), kind = 0; break;
            case 2: say(ledger::accountIn(amount * 20)), kind = 1; break;
            case 3: say(ledger::accountForMod(roll(2) ? amount * 5 : -amount * 5)), kind = 1; break;
            case 4: ledger::give(goods, 1 + roll(60), "x"), kind = 2; break;
            case 5: ledger::moveGoods(goods, roll(21) - 10), kind = 2; break;
            case 6: ledger::takeGoods(goods, 1 + roll(5)), kind = 2; break;
            case 7: ledger::wardrobeIn(0xC10u + static_cast<uint32_t>(roll(9))), kind = 3; break;
            case 8: ledger::bookIn(address(g.inv), 0, {{0xBEEF, 1, 0, &g_gun, 0x33}}, ledger::kReasonIn, Kind::parts), kind = 5; break;
            case 9: ledger::requestInto(0xBEEF, 1, g_gun, 0x99), kind = 5; break;
            case 10: ledger::bookInto(address(g.inv), 0, 0xCA2, 1, g_gun, 7, ledger::kReasonIn, Kind::garage), kind = 4; break;
            case 11: ledger::balancesText(), ledger::cashWithWaiting(), ledger::accountAndSavings(), ledger::stacksOf(ledger::kAccount); break;
            default: kind = -2;
            }
            if (g.number != number) {  // the call itself booked
                ++booked;
                if (last >= 0 && last != kind && g_clock - lastAt < 1200) wrong = "two kinds within " + num(static_cast<int64_t>(g_clock - lastAt)) + " ms: " + num(last) + ", " + num(kind);
                last = kind, lastAt = g_clock;
            }
            for (int ms = roll(4) ? roll(3000) : 0; ms > 0; ms -= 50) {
                const uint32_t old = g.number;
                g_clock += 50, ledger::tick();
                if (g.number == old) continue;
                ++booked;
                if (g_clock - lastAt < 1200) wrong = "a tick booked " + num(static_cast<int64_t>(g_clock - lastAt)) + " ms after the last one";
                last = 6, lastAt = g_clock;  // one of those that waited
            }
            settle();
            if (times(g_log, "FAULT") > faultsBefore) ++faults;
            if (!tidy(g)) wrong = "not tidy: " + end(g).substr(0, 200);
            if (g.wallet < 0 || g.wallet > ledger::kWalletLimit) wrong = "wallet " + num(g.wallet);
            if (ledger::cashWithWaiting() < -1 || ledger::cashWithWaiting() > ledger::kWalletLimit) wrong = "vh.cash " + num(ledger::cashWithWaiting());
            if (g.account < 1 || g.account > ledger::kAccountLimit) wrong = "account " + num(g.account);
            for (const auto& s : g.stacks)
                if (at<int64_t>(s->bytes, 0x18) < 0) wrong = "a stack below nothing";
            for (const auto& b : g.bag)
                if (b.second < 0) wrong = "goods below nothing";
            if (!wrong.empty()) wrong += " (round " + num(round) + ", turn " + num(turn) + ", act " + num(act) + ") " + g.calls.substr(g.calls.size() > 300 ? g.calls.size() - 300 : 0);
        }
        g_loading = false, g_who = 0, g_you = {5, 6}, g_missing = 0, g.picky.clear(), g.never.clear(), g.faultIn.clear(), g.takes = g.opens = true, g.adds = 1, g.usable = 1;
        g_loading = true, pass(100), g_loading = false;  // what faulted while reading rests until a load
        for (g_who = 1; g_who >= 0; --g_who)  // what waits for one of the two waits as long as it takes
            for (int i = 0; i < 40 && (i < 3 || ledger::busy()); ++i) pass(2000);
        g_who = 0;
        if (wrong.empty() && (ledger::busy() || !tidy(g))) wrong = "it never comes to rest (round " + num(round) + ", busy " + num(ledger::busy()) + ", " + end(g).substr(0, 160) + ") " + g_log.substr(g_log.size() > 900 ? g_log.size() - 900 : 0);
    }
    check("everything in any order: nothing stays open, no number leaves its limits", wrong.empty() && booked > 500 && faults > 20, num(booked) + " bookings, " + num(faults) + " faults. " + wrong);
    check("texts: none names an amount below nothing", g_below.empty(), g_below.substr(0, 400));
}

// R22, R23, R31: what the source must not hold.
void source() {
    int files = 0;
    std::string message, writes, windows;
    std::error_code e;
    for (fs::recursive_directory_iterator f(g_menu, e), end; !e && f != end; f.increment(e)) {
        const std::string kind = f->path().extension().u8string();
        if (kind != ".cpp" && kind != ".h" && kind != ".inc") continue;
        std::ifstream in(f->path(), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        ++files;
        std::string upper = text;
        for (char& c : upper) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
        if (has(upper, "B7CA60")) message += f->path().filename().u8string() + " ";
        const std::string name = f->path().filename().u8string();
        if (name.rfind("ledger", 0) != 0 && name.rfind("bag", 0) != 0) continue;
        for (const char* const word : {"writeGame", "WriteProcessMemory", "VirtualProtect", "patchWord", "__try"})
            if (has(text, word)) writes += name + ": " + word + " ";
        for (const char* const word : {".message()", ".what()"})
            if (has(text, word)) windows += name + ": " + word + " ";
    }
    check("R23: the game's message about the account is sent nowhere", files > 50 && message.empty(), num(files) + " files " + message);
    check("R22, R31: the ledger writes no memory of the game, and guards a call only through the guard", writes.empty(), writes);
    check("texts: none in the language and the letters of Windows", windows.empty(), windows);
    const auto read = [](const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    check("4.13: the row in the release test compares the copy", has(read(g_menu / "release_money.inc"), "ledger::compareSaves()"));
    // RULES 6: no other project is named. In halves, or this file would name them itself.
    std::string named;
    int looked = 0;
    for (const fs::path& file : {g_menu / "game" / "ledger.cpp", g_menu / "game" / "ledger.h", g_menu / "game" / "ledger_rules.h", g_menu / "game" / "bag.cpp", g_menu / "game" / "bag.h", g_menu / "release_money.inc",
                                 g_menu.parent_path() / "tests" / "ledgertest.cpp", g_menu.parent_path() / "tests" / "bagtest.cpp"}) {
        std::string text = read(file);
        looked += !text.empty();
        for (char& c : text) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
        for (const char* const word : {"kero" "sene", "rip" "tide", "mango" "menu", "vice" "hook"})
            if (has(text, word)) named += file.filename().u8string() + ": " + word + " ";
    }
    check("names: no other project in the ledger, the bag and their tests", looked == 8 && named.empty(), num(looked) + " files " + named);
}

}  // namespace

int main(int count, char** args) {
    if (count < 3) return std::puts("ledgertest <menu folder> <an empty folder>"), 2;
    g_menu = args[1], g_work = fs::path(args[2]) / "ledger";
    std::error_code e;
    fs::remove_all(g_work, e);
    fs::create_directories(g_work / "data" / "title" / "saves" / "SARC0001"), fs::create_directories(g_work / "mods" / "VINCO");
    std::ofstream(g_work / "data" / "title" / "saves" / "SARC0001" / "a.bin", std::ios::binary) << std::string(5000, 'a');
    std::ofstream(g_work / "data" / "title" / "saves" / "b.bin", std::ios::binary) << "abc";
    // Never the saves of whoever runs this test.
    SetEnvironmentVariableW(L"LARP_DATA_DIR", nullptr), SetEnvironmentVariableW(L"APPDATA", (g_work / "roaming").c_str()), SetEnvironmentVariableW(L"LOCALAPPDATA", (g_work / "local").c_str());
    const std::wstring home = (g_work / "mods" / "VINCO").wstring();
    g_table = vtest::makeHook();
    g_table.callNative = native, g_table.folder = home.c_str();
    vinco::hook = &g_table;
    if (!ConvertThreadToFiber(nullptr)) return std::puts("no fiber"), 2;  // scripts run in fibers

    amounts();
    outOfStacks();
    rooms();
    waiting();
    leaving();
    leavingInAnyOrder();
    moments();
    seen();
    orderOfCalls();
    faults();
    secondWay();
    before();
    bytes();
    walletWays();
    accountWays();
    goodsWays();
    loads();
    paidOverLoads();
    unpayable();
    refusals();
    unreadable();
    reading();
    copies();
    storm(count > 3 ? std::atoi(args[3]) : 250, count > 4 ? static_cast<unsigned>(std::atoi(args[4])) : 20261223u);
    source();
    ledger::startAnew();
    fs::remove_all(g_work, e);
    return vtest::finish("ledgertest");
}
