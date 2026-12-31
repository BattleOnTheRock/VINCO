// The snapshot of an inventory from made-up memory, and the natives that are asked about one thing.
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../menu/game/bag.h"
#include "../menu/host.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "vinco/calls.h"

using vinco::Bag;
using vinco::Guid;

namespace {
Ped g_you{5, 6};
VincoHook g_table;
}  // namespace
namespace host {
Ped me() { return g_you; }
bool nativeExists(uint64_t) { return true; }
}  // namespace host

namespace {

// Things and groups as they stand in the game's memory.
struct Memory {
    std::vector<std::unique_ptr<uint8_t[]>> blocks;
    uint8_t* take(std::size_t bytes) {
        blocks.push_back(std::make_unique<uint8_t[]>(bytes));
        std::memset(blocks.back().get(), 0, bytes);
        return blocks.back().get();
    }
    template <class T>
    static void put(uint8_t* at, std::size_t offset, const T& value) { std::memcpy(at + offset, &value, sizeof value); }
    static uint64_t address(const uint8_t* p) { return reinterpret_cast<uint64_t>(p); }
    uint8_t* thing(uint32_t goods, uint32_t slot, const uint8_t* owner, int64_t count, Guid guid) {
        uint8_t* const t = take(0x90);
        uint8_t* const definition = take(0x10);
        put(definition, 8, goods), put(t, 0x18, count), put(t, 0x20, guid), put(t, 0x30, address(owner)), put(t, 0x38, address(definition)), put(t, 0x40, slot);
        return t;
    }
    // One group after the other, 16 places each; a null place is an empty one.
    uint8_t* inventory(const std::vector<uint64_t>& places) {
        uint8_t *const inv = take(0x200), *const map = take(0x80);
        const uint32_t groups = static_cast<uint32_t>((places.size() + 15) / 16);
        uint8_t* const table = take(groups * 400u + 1);
        for (uint32_t i = 0; i < groups * 16; ++i) {
            uint8_t* const group = table + i / 16 * 400;
            const uint64_t at = i < places.size() ? places[i] : 0;
            group[i % 16] = at ? static_cast<uint8_t>(i % 128) : 0xFF;
            put(group, 16 + i % 16 * 24 + 16, at);
        }
        put(map, 0x60, groups), put(map, 0x68, address(table)), put(inv, 0x10, address(map));
        return inv;
    }
};
uint8_t* groupOf(uint8_t* inv, uint32_t group) {
    uint64_t map, table;
    std::memcpy(&map, inv + 0x10, 8), std::memcpy(&table, reinterpret_cast<uint8_t*>(map) + 0x68, 8);
    return reinterpret_cast<uint8_t*>(table) + group * 400;
}
Guid name(uint64_t n) { return {0x1111111100000000ull + n, 0x2222222200000000ull + n}; }

void names() {
    const Guid g{0x1122334455667788ull, 0x99AABBCCDDEEFF00ull};
    check("name: turned", g.turned() == Guid{0x5566778811223344ull, 0xDDEEFF0099AABBCCull} && g.turned().turned() == g);
    check("name: the same in either spelling", vinco::sameName(g, g.turned()) && vinco::sameName(g, g) && !vinco::sameName(g, Guid{g.a, g.a}));
    check("name: none", Guid{}.none() && !g.none() && !Guid{0, 1}.none());
}

void snapshot() {
    Memory m;
    uint8_t* const root = m.thing(0xAAAA, 1, nullptr, 1, name(1));
    uint8_t* const alone = m.thing(0xAAAB, 1, nullptr, 1, name(2));
    // Jason and Lucia stand in one inventory; hers comes first in memory order or not, that must not matter.
    uint8_t *const jason = m.thing(Bag::kCharacter, 7, root, 1, name(10)), *const lucia = m.thing(Bag::kCharacter, 7, root, 1, name(20));
    uint8_t *const his = m.thing(Bag::kWardrobe, Bag::kWardrobeSlot, jason, 1, name(11)), *const hers = m.thing(Bag::kWardrobe, Bag::kWardrobeSlot, lucia, 1, name(21));
    uint8_t *const man = m.thing(Bag::kBodyMan, 3, his, 1, name(12)), *const woman = m.thing(Bag::kBodyWoman, 3, hers, 1, name(22));
    uint8_t* const removed = m.thing(0xF7680B7A, 4, jason, 9, name(30));
    std::vector<uint64_t> places = {m.address(woman), m.address(root), m.address(removed), m.address(jason), m.address(man), m.address(his), m.address(alone)};
    while (places.size() < 20) places.push_back(0);
    places.push_back(0x7FF000000000ull);  // a wild pointer in the second group
    places.push_back(m.address(lucia)), places.push_back(m.address(hers));
    while (places.size() < 33) places.push_back(0);
    for (int i = 0; i < 5; ++i) places.push_back(m.address(m.thing(0xF7680B7A, 4, jason, 2, name(40 + static_cast<uint64_t>(i)))));  // the third
    uint8_t* const inv = m.inventory(places);
    groupOf(inv, 0)[2] = 0xFE;  // taken out: the pointer still stands there

    const Bag bag = Bag::read(m.address(inv));
    check("bag: read", bag.ok() && bag.why().empty(), bag.why());
    check("bag: three groups, without the one that was taken out and the wild pointer", bag.all().size() == 13 && bag.lost() == 1, std::to_string(bag.all().size()) + ", lost " + std::to_string(bag.lost()));
    check("bag: the root is the one that holds something", bag.root() && bag.root()->at == m.address(root));
    check("bag: found by its goods", bag.find(0xF7680B7A).size() == 5 && bag.count(0xF7680B7A) == 10 && bag.find(0).empty() && bag.find(0x1234).empty());
    const Bag::Thing* const he = bag.at(m.address(jason));
    check("bag: what is in it", he && bag.children(*he).size() == 6 && bag.ownerOf(*he) == bag.root());
    bool all = he != nullptr;
    if (he)
        for (const Bag::Thing& t : bag.children(*he)) all = all && t.ownerAt == he->at;
    check("bag: and nothing else", all && bag.children(*bag.at(m.address(woman))).empty());
    check("bag: by name, in either spelling", bag.byName(name(21)) && bag.byName(name(21)) == bag.byName(name(21).turned()) && !bag.byName(name(99)) && !bag.byName({}));
    check("bag: yours is Jason's as Jason", bag.yours(0) && bag.yours(0)->at == m.address(jason));
    check("bag: yours is Lucia's as Lucia", bag.yours(1) && bag.yours(1)->at == m.address(lucia));
    check("bag: another body has none", !bag.yours(-1) && !bag.yours(2));

    m.put(his, 0x40, 5u);  // his wardrobe in another slot is no wardrobe of a character
    check("bag: none is guessed", Bag::read(m.address(inv)).yours(0) == nullptr);
    uint8_t own[0x38];
    his[0x50] = 0x42, his[0x87] = 0x43;
    check("bag: what a thing keeps about itself", bag.ownBytes(*bag.at(m.address(his)), own) && own[0] == 0x42 && own[0x37] == 0x43);
}

void broken() {
    Memory m;
    check("bag: no inventory", !Bag::read(0).ok() && !Bag::read(0x700000000000ull).ok() && !Bag::read(0).why().empty() && !Bag::read(0).root());
    uint8_t* const inv = m.inventory({m.address(m.thing(1, 2, nullptr, 3, name(1)))});
    check("bag: one thing", Bag::read(m.address(inv)).ok() && Bag::read(m.address(inv)).all().size() == 1);
    uint64_t map;
    std::memcpy(&map, inv + 0x10, 8);
    uint8_t* const p = reinterpret_cast<uint8_t*>(map);
    m.put(p, 0x60, 4097u);
    check("bag: more groups than there can be", !Bag::read(m.address(inv)).ok());
    m.put(p, 0x60, 0u);
    check("bag: an empty one", Bag::read(m.address(inv)).ok() && Bag::read(m.address(inv)).all().empty());
    m.put(p, 0x60, 1u), m.put(p, 0x68, uint64_t{0x700000000000});
    check("bag: its table leads nowhere", !Bag::read(m.address(inv)).ok() && Bag::read(m.address(inv)).all().empty());
    // A thing without a definition is there, one whose definition leads nowhere is not.
    uint8_t *const bare = m.thing(1, 2, nullptr, 3, name(1)), *const wild = m.thing(1, 2, nullptr, 3, name(2));
    m.put(bare, 0x38, uint64_t{0}), m.put(wild, 0x38, uint64_t{0x700000000000});
    const Bag bag = Bag::read(m.address(m.inventory({m.address(bare), m.address(wild)})));
    check("bag: without a definition", bag.ok() && bag.all().size() == 1 && bag.all()[0].goods == 0 && bag.lost() == 1);
}

// ---- Natives: a game that spells names the other way round than its memory ----------------------------------------------
struct Known {
    vinco::bag::Record record{};
    int wearCalls = 0;
};
std::map<uint64_t, Known> g_known;  // by the first number, as natives spell it
int g_asked = 0, g_count = 3, g_answer = VINCO_CALL_DONE;
bool g_aligned = true, g_noNumber = false;  // g_noNumber: the game names no inventory for the body you have
uint64_t g_cutOff = 0;                      // this native is not asked any more (it faulted three times in a row)
int native(uint64_t id, const uint64_t* cells, int count, uint64_t* result, uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    if (id == g_cutOff) return VINCO_CALL_CUT_OFF;
    const auto known = [&](uint64_t cell) -> Known* {
        g_aligned = g_aligned && (cell & 15) == 0;
        const auto it = g_known.find(*reinterpret_cast<const uint64_t*>(cell));
        return it == g_known.end() ? nullptr : &it->second;
    };
    const auto answer = [&](uint64_t cell, const vinco::bag::Record& r) { g_aligned = g_aligned && (cell & 15) == 0, std::memcpy(reinterpret_cast<void*>(cell), &r, sizeof r), result[0] = 1; };
    switch (id) {
    case 0x5C09919CEC2DCB5Dull: result[0] = count == 2 && cells[0] == g_you.a && !g_noNumber ? 77 : 0; break;
    case 0x3B546F7668FF1710ull:
        ++g_asked;
        if (const Known* const k = known(cells[1]); k && cells[0] == 77 && count == 4) answer(cells[2], k->record);
        break;
    case 0xD4C7C4BB3265B7A0ull:
        if (const Known* const k = known(cells[1]); k && cells[2] < k->record.children && count == 4)
            for (const auto& [first, other] : g_known)
                if (std::memcmp(other.record.owner, &k->record.guid, 16) == 0) answer(cells[3], other.record);
        break;
    case 0xE7A37576779202C1ull:
        if (known(cells[1]) && count == 5)
            for (const auto& [first, other] : g_known)
                if (other.record.goods == cells[2] && other.record.slot == cells[3]) std::memcpy(reinterpret_cast<void*>(cells[4]), &other.record.guid, 16), result[0] = 1;
        break;
    case 0x7AD89F2F8CBCEE1Dull:
        if (Known* const k = known(cells[1]); k && count == 4) k->record.worn = static_cast<uint32_t>(cells[2]), k->wearCalls = static_cast<int>(cells[3]), result[0] = 1;
        break;
    case 0x0368842118780FA2ull: result[0] = cells[0] == 77 && cells[1] == 0xF7680B7A ? static_cast<uint32_t>(g_count) : 0; return g_answer;
    default: break;
    }
    return VINCO_CALL_DONE;
}
void natives() {
    using namespace vinco::bag;
    startAnew();
    const Guid gun = name(1), sight = name(2);  // as in memory
    Record a{}, b{};
    a.guid = gun.turned(), a.goods = 0x10, a.slot = 0x11, a.children = 1;
    b.guid = sight.turned(), b.goods = 0x20, b.slot = 0x21, b.worn = 1;
    std::memcpy(b.owner, &a.guid, 16);
    g_known[a.guid.a].record = a, g_known[b.guid.a].record = b;
    check("natives: your number", inventoryId() == 77);
    Record r{};
    check("natives: one thing", record(77, gun.turned(), &r) && r.goods == 0x10 && r.slot == 0x11);
    check("natives: not under another name", !record(77, gun, &r) && !record(77, {}, &r));
    check("natives: what is in it", child(77, gun.turned(), 0, &r) && r.goods == 0x20 && ownerIn(r) == gun.turned() && !child(77, gun.turned(), 1, &r) && !child(77, gun.turned(), -1, &r));
    Guid spelled;
    check("natives: the name of a good", nameOf(77, gun.turned(), 0x20, 0x21, &spelled) && spelled == sight.turned() && !nameOf(77, gun.turned(), 0x20, 0x22, &spelled));
    check("natives: a name out of memory is spelled as natives do", nativeName(77, sight, &spelled) && spelled == sight.turned());
    check("natives: worn", worn(77, sight) && !worn(77, gun) && !worn(77, name(9)));
    check("natives: not worn is something else than not known", wornBy(77, sight) == Word::yes && wornBy(77, gun) == Word::no && wornBy(77, name(9)) == Word::unknown);
    check("natives: under another number of the inventory nothing is known", wornBy(78, sight) == Word::unknown && !worn(78, sight));
    check("natives: put on and off", wear(77, sight, false, 0) == 1 && !worn(77, sight) && wear(77, sight, true, 0x21) == 1 && worn(77, sight) && g_known[b.guid.a].wearCalls == 0x21);
    check("natives: a thing that is not there", wear(77, name(9), true, 0) == 0);
    g_asked = 0;
    worn(77, gun);
    check("natives: the spelling is remembered", g_asked == 2, std::to_string(g_asked));

    // A game that spells them as its memory does.
    startAnew(), g_known.clear();
    a.guid = gun;
    g_known[a.guid.a].record = a;
    check("natives: the other spelling is found as well", nativeName(77, gun, &spelled) && spelled == gun);
    check("natives: addresses are multiples of 16", g_aligned);
    check("natives: how many you have", count(0xF7680B7A) == 3 && count(0x1234) == 0);
    g_count = -1;
    check("natives: a count that is none", count(0xF7680B7A) == -1);
    g_count = 3, g_answer = VINCO_CALL_FAULT;
    check("natives: a count that faulted", count(0xF7680B7A) == -1);
    g_answer = VINCO_CALL_DONE, g_noNumber = true;
    check("natives: a body without an inventory: no count, and not the 0 of \"you have none\"", count(0xF7680B7A) == -1 && inventoryId() == 0);
    g_noNumber = false;
    check("natives: and counted again when it has one", count(0xF7680B7A) == 3);
    // A native the hook does not ask any more answers nothing at all. Nothing is read out of that: no count, no "not worn", nothing put on.
    const auto faultsBefore = faults().count;
    g_cutOff = 0x0368842118780FA2ull;
    check("natives: a count that is not answered", count(0xF7680B7A) == -1);
    g_cutOff = 0x5C09919CEC2DCB5Dull;
    check("natives: a number of the inventory that is not answered: no count", count(0xF7680B7A) == -1);
    g_cutOff = 0x3B546F7668FF1710ull;
    check("natives: a thing that is not answered is not known, and not \"not worn\"", wornBy(77, gun) == Word::unknown && !worn(77, gun) && wear(77, gun, true, 0) == 0 && g_known[a.guid.a].wearCalls == 0);
    g_cutOff = 0;
    check("natives: and all of it again when the game answers", count(0xF7680B7A) == 3 && wornBy(77, gun) == Word::no && wear(77, gun, true, 0x31) == 1 && g_known[a.guid.a].wearCalls == 0x31);
    check("natives: only what faulted is counted as a fault", faults().count == faultsBefore && faults().count >= 1 && faults().native == 0x0368842118780FA2ull, std::to_string(faults().count));
    g_you = {};
    check("natives: no body, no count", count(0xF7680B7A) == -1 && inventoryId() == 0);
}

}  // namespace

int main() {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    vinco::hook = &g_table;
    names();
    snapshot();
    broken();
    natives();
    return vtest::finish("bagtest");
}
