// One look at everything the player has: the things of an inventory, copied out of the game's memory in one pass. And the few questions
// about one thing that only the game itself can answer (is it worn, put it on, how many are there).
//
// Script thread only. A Bag is never kept over a tick: the game moves and frees things. A Guid may be kept; look the thing up again.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vinco {

// The 16 bytes that name one thing, in the order the game keeps them in its memory: in a thing, in a room, in an entry of a booking. The
// natives spell the same name with the two 32-bit halves of each number the other way round.
struct Guid {
    uint64_t a = 0, b = 0;
    constexpr bool none() const { return (a | b) == 0; }
    constexpr Guid turned() const { return {a << 32 | a >> 32, b << 32 | b >> 32}; }
    friend constexpr bool operator==(const Guid& l, const Guid& r) { return l.a == r.a && l.b == r.b; }
    friend constexpr bool operator!=(const Guid& l, const Guid& r) { return !(l == r); }
};
constexpr bool sameName(const Guid& l, const Guid& r) { return l == r || l == r.turned(); }  // in either spelling

class Bag {
public:
    struct Thing {
        uint64_t at = 0;       // its place in the game's memory
        uint64_t ownerAt = 0;  // the thing it is in, 0: in none
        int64_t count = 0;
        Guid guid;
        uint32_t goods = 0, slot = 0;
    };
    struct Range {
        const Thing *first = nullptr, *last = nullptr;
        const Thing* begin() const { return first; }
        const Thing* end() const { return last; }
        std::size_t size() const { return static_cast<std::size_t>(last - first); }
        bool empty() const { return first == last; }
    };
    static constexpr uint32_t kCharacter = 0x4F31C2D3, kWardrobe = 0x350BCC77, kWardrobeSlot = 0x3DABBFA7, kBodyMan = 0x28B9713F, kBodyWoman = 0xF31883A7;

    static Bag read(uint64_t inventory);
    bool ok() const { return ok_; }                       // false: nothing was read, why() says it for the log
    const std::string& why() const { return why_; }
    const std::vector<Thing>& all() const { return all_; }  // those of one owner stand together
    int lost() const { return lost_; }                    // pointers that led nowhere: left out
    const Thing* root() const;                            // the thing without an owner that holds the most
    const Thing* at(uint64_t address) const;
    const Thing* byName(const Guid& guid) const;          // in either spelling
    const Thing* ownerOf(const Thing& thing) const { return at(thing.ownerAt); }
    Range children(const Thing& thing) const { return childrenOf(thing.at); }
    std::vector<const Thing*> find(uint32_t goods) const;
    int64_t count(uint32_t goods) const;                  // of all things with these goods together
    const Thing* yours(int who) const;                    // your character's things, as host::bodyWho() counts: 0 Jason, 1 Lucia
    static bool marked(const Thing& thing);               // it is worn or fitted, by the mark in the thing itself; asks no native
    static bool ownBytes(const Thing& thing, uint8_t (&out)[0x38]);  // what a thing keeps about itself, for example a car

private:
    Range childrenOf(uint64_t address) const;
    std::vector<Thing> all_;            // sorted by ownerAt, then by at
    std::vector<uint32_t> byPlace_;     // the same, by at
    std::string why_ = "not read";
    int lost_ = 0;
    bool ok_ = false;
};

// ---- What only the game knows -----------------------------------------------------------------------------------------
namespace bag {

struct alignas(16) Record {  // what the natives tell about one thing. Names in here are spelled as natives do
    Guid guid;
    uint32_t goods;
    uint32_t owner[4];  // no multiple of 8, so not a Guid
    uint32_t slot;
    uint32_t worn;
    uint32_t unknown1[3];
    uint32_t children;
    uint32_t unknown2[17];
};
static_assert(sizeof(Record) == 128 && offsetof(Record, slot) == 0x24 && offsetof(Record, children) == 0x38, "128 bytes, as the natives write them");
Guid ownerIn(const Record& record);

// The number natives know your inventory by, 0: none. Give the natives below this one, not the number out of memory (ledger::Access::id):
// in the run of 2026-12-24 "is it worn" came back as no for every part of a complete gun when asked with that one, and as yes for a part
// of it when asked with this one.
int inventoryId();
bool record(int inventory, const Guid& spelled, Record* out);    // `spelled` as natives do
bool child(int inventory, const Guid& spelled, int index, Record* out);
bool nameOf(int inventory, const Guid& owner, uint32_t goods, uint32_t slot, Guid* spelled);  // owner spelled as natives do
int putOn(int inventory, const Guid& spelled, bool on, uint32_t reason);  // the game's answer
bool nativeName(int inventory, const Guid& guid, Guid* spelled); // a name out of memory, as natives spell it: asked, not assumed
enum class Word { unknown, no, yes };                            // unknown: under this number the game knows no such thing
Word wornBy(int inventory, const Guid& guid);                    // what the game says of a thing by its name out of memory
bool worn(int inventory, const Guid& guid);                      // the same, unknown counts as no
int wear(int inventory, const Guid& guid, bool on, uint32_t reason);  // the same; 0 also when the thing is not there
int count(uint32_t goods);                                       // how many you have, -1: cannot be read
struct Faults {
    unsigned count = 0;   // since the start
    uint32_t code = 0;    // of the last one: the exception, and the native it came out of
    uint64_t native = 0;
};
// The game's code faulted inside one of the calls above. Each of them asks the game two or three times, and vinco::lastCall tells only of
// the last question: whoever has to know compares `count` before and after.
const Faults& faults();
void startAnew();                                                // for tests

}  // namespace bag
}  // namespace vinco
