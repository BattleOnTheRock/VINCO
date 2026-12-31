#include "bag.h"
#include <algorithm>
#include <cstring>
#include "../../sdk/vinco/invoke.h"
#include "../host.h"
#include "image.h"

namespace vinco {
namespace {

constexpr uint32_t kMostGroups = 4096, kGroupBytes = 400, kInGroup = 16;
constexpr uint32_t kThingBytes = 0x44;  // up to and with the slot

template <class T>
T field(const uint8_t* bytes, std::size_t at) {
    T value;
    std::memcpy(&value, bytes + at, sizeof value);
    return value;
}
bool copyThing(uint64_t at, Bag::Thing& t) {
    uint8_t bytes[kThingBytes];
    if (!image::copyOut(at, bytes, sizeof bytes)) return false;
    t.at = at;
    t.count = field<int64_t>(bytes, 0x18);
    t.guid = field<Guid>(bytes, 0x20);
    t.ownerAt = field<uint64_t>(bytes, 0x30);
    t.slot = field<uint32_t>(bytes, 0x40);
    const uint64_t definition = field<uint64_t>(bytes, 0x38);
    return !definition || image::read(definition + 8, t.goods);  // one without a definition is there, but no goods
}

}  // namespace

Bag Bag::read(uint64_t inventory) {
    Bag bag;
    uint64_t map = 0, groups = 0;
    uint32_t count = 0;
    if (!image::plausible(inventory) || !image::read(inventory + 0x10, map) || !image::plausible(map)) return bag.why_ = "no inventory", bag;
    if (!image::read(map + 0x60, count) || !image::read(map + 0x68, groups)) return bag.why_ = "its list cannot be read", bag;
    if (count > kMostGroups || (count && !image::plausible(groups))) return bag.why_ = "its list is not as expected", bag;
    uint8_t group[kGroupBytes];
    for (uint32_t g = 0; g < count; ++g) {
        if (!image::copyOut(groups + static_cast<uint64_t>(g) * kGroupBytes, group, sizeof group)) return bag.all_.clear(), bag.why_ = "its list ends in the middle", bag;
        for (uint32_t i = 0; i < kInGroup; ++i) {
            if (group[i] >= 0x80) continue;  // empty, or taken out
            const uint64_t at = field<uint64_t>(group, 16 + i * 24 + 16);
            Thing t;
            if (image::plausible(at) && copyThing(at, t)) bag.all_.push_back(t);
            else ++bag.lost_;
        }
    }
    std::sort(bag.all_.begin(), bag.all_.end(), [](const Thing& l, const Thing& r) { return l.ownerAt != r.ownerAt ? l.ownerAt < r.ownerAt : l.at < r.at; });
    bag.byPlace_.resize(bag.all_.size());
    for (uint32_t i = 0; i < bag.byPlace_.size(); ++i) bag.byPlace_[i] = i;
    std::sort(bag.byPlace_.begin(), bag.byPlace_.end(), [&bag](uint32_t l, uint32_t r) { return bag.all_[l].at < bag.all_[r].at; });
    bag.ok_ = true, bag.why_.clear();
    return bag;
}
Bag::Range Bag::childrenOf(uint64_t address) const {
    const auto from = std::lower_bound(all_.begin(), all_.end(), address, [](const Thing& t, uint64_t a) { return t.ownerAt < a; });
    const auto to = std::upper_bound(from, all_.end(), address, [](uint64_t a, const Thing& t) { return a < t.ownerAt; });
    return {all_.data() + (from - all_.begin()), all_.data() + (to - all_.begin())};
}
const Bag::Thing* Bag::at(uint64_t address) const {
    if (!address) return nullptr;
    const auto it = std::lower_bound(byPlace_.begin(), byPlace_.end(), address, [this](uint32_t i, uint64_t a) { return all_[i].at < a; });
    return it != byPlace_.end() && all_[*it].at == address ? &all_[*it] : nullptr;
}
const Bag::Thing* Bag::root() const {
    const Thing* best = nullptr;
    std::size_t most = 0;
    for (const Thing& t : childrenOf(0)) {
        const std::size_t holds = children(t).size();
        if (!best || holds > most) best = &t, most = holds;
    }
    return best;
}
const Bag::Thing* Bag::byName(const Guid& guid) const {
    if (guid.none()) return nullptr;
    for (const Thing& t : all_)
        if (sameName(t.guid, guid)) return &t;
    return nullptr;
}
std::vector<const Bag::Thing*> Bag::find(uint32_t goods) const {
    std::vector<const Thing*> found;
    for (const Thing& t : all_)
        if (goods && t.goods == goods) found.push_back(&t);
    return found;
}
int64_t Bag::count(uint32_t goods) const {
    int64_t sum = 0;
    for (const Thing& t : all_)
        if (goods && t.goods == goods && t.count > 0) sum += t.count;
    return sum;
}
// Both characters may stand in one inventory. Yours is the one whose wardrobe holds your body; when none does, none is guessed.
const Bag::Thing* Bag::yours(int who) const {
    if (who != 0 && who != 1) return nullptr;
    const uint32_t body = who ? kBodyWoman : kBodyMan;
    for (const Thing* const character : find(kCharacter))
        for (const Thing& wardrobe : children(*character)) {
            if (wardrobe.goods != kWardrobe || wardrobe.slot != kWardrobeSlot) continue;
            for (const Thing& piece : children(wardrobe))
                if (piece.goods == body) return character;
        }
    return nullptr;
}
bool Bag::marked(const Thing& thing) {
    uint8_t mark = 0;
    return thing.at && image::read(thing.at + 0x44, mark) && mark != 0;
}
bool Bag::ownBytes(const Thing& thing, uint8_t (&out)[0x38]) { return thing.at && image::copyOut(thing.at + 0x50, out, sizeof out); }

// ---- What only the game knows -----------------------------------------------------------------------------------------
namespace bag {
namespace {

constexpr uint64_t kInventoryOfPed = 0x5C09919CEC2DCB5Dull, kRecord = 0x3B546F7668FF1710ull, kChild = 0xD4C7C4BB3265B7A0ull, kNameOf = 0xE7A37576779202C1ull,
                   kPutOn = 0x7AD89F2F8CBCEE1Dull, kCount = 0x0368842118780FA2ull;

struct alignas(16) NameCell {  // the game reads and writes 32 bytes there, of which 16 are the name
    Guid guid;
    uint64_t more[2] = {};
};
int g_turned = -1;  // how a name out of memory has to be spelled for natives: 1 turned, 0 as it is, -1 not seen yet
Faults g_faults;

template <class R, class... Args>
R ask(uint64_t native, Args... args) {
    const R answer = vh::invoke<R>(native, args...);
    if (vinco::lastCall == VINCO_CALL_FAULT) ++g_faults.count, g_faults.code = vinco::lastFault, g_faults.native = native;
    return answer;
}

}  // namespace

Guid ownerIn(const Record& record) {
    Guid g;
    std::memcpy(&g, record.owner, sizeof g);
    return g;
}
int inventoryId() {
    const Ped you = host::me();
    return you.valid() ? ask<int>(kInventoryOfPed, you) : 0;
}
bool record(int inventory, const Guid& spelled, Record* out) {
    NameCell name{spelled};
    Record answer{};
    if (spelled.none() || !ask<bool>(kRecord, inventory, &name, &answer, 0) || !answer.goods) return false;
    *out = answer;
    return true;
}
bool child(int inventory, const Guid& spelled, int index, Record* out) {
    NameCell name{spelled};
    Record answer{};
    if (spelled.none() || index < 0 || !ask<bool>(kChild, inventory, &name, index, &answer) || !answer.goods) return false;
    *out = answer;
    return true;
}
bool nameOf(int inventory, const Guid& owner, uint32_t goods, uint32_t slot, Guid* spelled) {
    NameCell from{owner}, name{};
    if (!ask<bool>(kNameOf, inventory, &from, goods, slot, &name) || name.guid.none()) return false;
    *spelled = name.guid;
    return true;
}
int putOn(int inventory, const Guid& spelled, bool on, uint32_t reason) {
    NameCell name{spelled};
    return spelled.none() ? 0 : ask<int>(kPutOn, inventory, &name, on ? 1 : 0, reason);
}
bool nativeName(int inventory, const Guid& guid, Guid* spelled) {
    if (guid.none()) return false;
    for (const int turned : {g_turned == 0 ? 0 : 1, g_turned == 0 ? 1 : 0}) {
        const Guid name = turned ? guid.turned() : guid;
        Record answer;
        if (!record(inventory, name, &answer) || !sameName(answer.guid, guid)) continue;
        g_turned = turned;
        *spelled = name;
        return true;
    }
    return false;
}
Word wornBy(int inventory, const Guid& guid) {
    Guid name;
    Record answer;
    if (!nativeName(inventory, guid, &name) || !record(inventory, name, &answer)) return Word::unknown;
    return answer.worn ? Word::yes : Word::no;
}
bool worn(int inventory, const Guid& guid) { return wornBy(inventory, guid) == Word::yes; }
int wear(int inventory, const Guid& guid, bool on, uint32_t reason) {
    Guid name;
    return nativeName(inventory, guid, &name) ? putOn(inventory, name, on, reason) : 0;
}
int count(uint32_t goods) {
    static const bool has = host::nativeExists(kCount);
    if (!host::me().valid() || !has) return -1;
    // Without a number for your inventory nothing is counted: "inventory 0" would answer 0, which reads like "you have none" - and
    // whoever tops up to five would give five more.
    const int inventory = inventoryId();
    if (vinco::lastCall != VINCO_CALL_DONE || !inventory) return -1;
    const int n = ask<int>(kCount, inventory, goods, 0);
    return vinco::lastCall == VINCO_CALL_DONE && n >= 0 ? n : -1;
}
const Faults& faults() { return g_faults; }
void startAnew() { g_turned = -1, g_faults = {}; }

}  // namespace bag
}  // namespace vinco
