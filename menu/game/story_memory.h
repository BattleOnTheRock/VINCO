// Values of the two story persons that live in the memory of the story's script machine: found through its map of persons, never by a
// fixed address. The way: block of the machine -> a map in it -> the entry of a person -> its owner object -> the record.
// Knows nothing of the menu and of what the record means; features/training.cpp says that. Script thread only.
//
// The machine moves its things about. So nobody keeps an address: record() walks the whole way again, each time, and compares every
// step. What a search found by chance or left over from an older story does not pass, or passes twice, and then nobody is found.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include "image.h"

namespace vinco::story {

// ---- What is where, build 1.0.2.1 -------------------------------------------------------------------------------------
constexpr uint32_t kBlockAt = 0xABCE178, kBlockSizeAt = 0xABCE1B0;  // pointer and u64 size of the machine's block
constexpr uint32_t kMapType = 0xABC4750;                            // its address stands at the start of each map of this type
constexpr uint64_t kLeastBlock = 0x1000, kMostBlock = 0x4000000;    // 4 KB to 64 MB

struct Person {
    uint32_t character, scope;
    int32_t number;
};
constexpr int kPersons = 2;
constexpr Person kPerson[kPersons] = {{0x072B3FF4u, 0x25350E5Cu, 0}, {0xD058819Fu, 0xB3634B85u, 1}};  // Jason, Lucia

struct Map {  // the entries follow at once
    uint64_t type;
    uint32_t count, room;
    uint64_t entrySize;
    uint64_t flags, descriptor;
};
struct Entry {
    uint64_t bucket, key, owner;
};
static_assert(sizeof(Map) == 40 && sizeof(Entry) == 24, "as the machine writes them");
constexpr uint32_t kMostRoom = 256;
constexpr std::size_t kOwnerCharacter = 0x0C, kOwnerNumber = 0x10, kOwnerScope = 0x14, kOwnerSize = 0x100;

// Which value of a person is meant.
struct Wanted {
    std::size_t pointerAt;  // in the owner: the pointer to the thing that holds the record
    std::size_t recordAt;   // in that thing
    std::size_t size;       // of the record, at most kMostRecord
    bool (*fits)(int person, const void* record);  // every value within its limits?
};
constexpr std::size_t kMostRecord = 256;

// ---- Finding ----------------------------------------------------------------------------------------------------------
class Finder {
public:
    enum class State {
        notHere,    // another build of the game
        resting,    // nothing to be found now; it looks again later
        searching,
        ready       // everybody who is wanted is there; whether for certain says sure()
    };
    explicit Finder(const Wanted& what) : what_(what) {}

    // One step, at most 1 MB of memory looked at. Only to be called while somebody needs a value; `people`: bit 1 << person.
    State tick(uint64_t now, unsigned people);
    // The address of the person's record, the whole way walked and compared just now; 0: not known, or no longer there.
    uint64_t record(int person);
    // The last search saw the whole block, so nobody is there twice. While one is under way, and before the first one has ended, a place
    // may be read, but not written: somebody was not where he belongs, so what was found earlier has to be confirmed as well.
    bool sure() const { return sure_; }
    bool passing() const { return passing_; }  // a search is under way: let it come to its end
    bool knows() const { return block_.at != 0; }  // something is remembered that a load makes worthless
    void hurry(uint64_t now);  // somebody asks: no long rest
    void forget();             // a load, another person, a dark screen: nothing known counts any more
    std::string news();        // what happened since the last question, for the log; "" nothing

private:
    struct Block {
        uint64_t at = 0, size = 0;
        bool operator==(const Block& o) const { return at == o.at && size == o.size; }
    };
    struct Place {
        uint64_t map = 0, record = 0;
        uint32_t index = 0;
        bool twice = false;
    };
    bool readBlock(Block& out) const;
    bool inside(uint64_t at, uint64_t bytes) const;
    bool checkPages();                                     // false: not finished yet, or not usable (pages_ says which)
    void lookAtMap(uint64_t at);
    uint64_t walk(int person, const Entry& entry) const;   // the record's address, 0: something does not fit
    void startPass();
    bool search();                                         // true: the pass is over
    void tell(const std::string& text) { (news_ += news_.empty() ? "" : "; ") += text; }

    Wanted what_;
    Block block_;
    enum class Pages : uint8_t { unknown, good, bad } pages_ = Pages::unknown;
    uint64_t pageAt_ = 0;
    int regions_ = 0;
    Place place_[kPersons], pass_[kPersons];
    bool passing_ = false, sure_ = false, hinted_ = false;
    uint64_t next_ = 0;       // where the search goes on
    uint64_t again_ = 0;      // no new pass before
    uint64_t passEnd_ = 0;
    int tries_ = 0, faults_ = 0;
    uint64_t hint_ = 0;       // where in its block the map was last time; survives forget()
    std::string news_;
};

}  // namespace vinco::story
