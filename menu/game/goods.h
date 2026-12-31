// Everything the game knows as a good: food, cards, clothes, weapons and their parts, finishes, vehicle parts as goods. Read out of the
// running game, so it is complete, right for this version and in the player's language. We ship no list.
//
// Call texts::tick, goods::tick and carparts::tick once a tick. The list is there about a second after the player is; until then
// state() says why not, and every question below answers with nothing. Script thread, only list() and what it gives are for any thread.
// A view or a pointer is for this tick; keep hashes, or the Catalogue itself.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "goods_groups.h"
#include "goods_memory.h"

namespace vinco::goods {

template <class T>
class View {  // some entries in a row that somebody else holds
public:
    View() = default;
    View(const T* first, std::size_t count) : first_(first), count_(count) {}
    View(const std::vector<T>& list) : first_(list.data()), count_(list.size()) {}
    const T* begin() const { return first_; }
    const T* end() const { return first_ + count_; }
    std::size_t size() const { return count_; }
    bool empty() const { return !count_; }
    const T& operator[](std::size_t n) const { return first_[n]; }

private:
    const T* first_ = nullptr;
    std::size_t count_ = 0;
};

struct Good {
    uint32_t hash, cls, type, bits;
    uint32_t linked;  // the vehicle part or preset this good stands for, else 0
    Group group;      // of the page "Give items"
    bool named;       // the game has a name for it. Its words may still be missing: their file is not loaded
};

class Catalogue {  // the finished list. It never changes; a new one takes its place
public:
    struct Facts;
    Catalogue(std::shared_ptr<const Facts> facts, std::vector<uint32_t> order, const uint32_t (&ends)[kGroupCount]);
    View<Good> all() const;                      // by hash
    const Good* find(uint32_t hash) const;
    View<uint32_t> inGroup(int group) const;     // as Group, -1: all. Our order: subject (a card's, an animal), name; without a name last
    View<uint32_t> clothes() const;              // every piece of clothing, by hash like the next four
    View<uint32_t> cosmetics() const;            // hairstyles, make-up, tattoos
    View<uint32_t> weapons() const;
    View<uint32_t> standouts() const;            // versions of vehicles with a name: `linked` is the preset
    View<uint32_t> tyres() const;                // tyre sets: `linked` is the part
    uint32_t label(uint32_t hash, uint32_t kind) const;  // the text the good has there, 0: none
    bool hasTag(uint32_t hash, uint32_t tag) const;      // kept for clothes, cosmetics, collectibles, weapon parts and finishes
    const Good* standsFor(uint32_t linked) const;        // the good of a vehicle part or preset
    const Facts& facts() const { return *facts_; }
    const std::shared_ptr<const Facts>& shared() const { return facts_; }

private:
    std::shared_ptr<const Facts> facts_;
    std::vector<uint32_t> order_;
    uint32_t ends_[kGroupCount];
};

State state(int* percent = nullptr, std::string* why = nullptr);  // why: a sentence for the page while it is not ready
void tick(uint64_t ms);
std::shared_ptr<const Catalogue> list();  // null until ready; any thread
// Goes up when the list is there, when more names have come, with another language, and when words have come that somebody asked for when
// the tick had no more to give: who keeps what the questions below answered asks again then.
unsigned version();
// False without a list, and after a change of the language until the new words are together: a moment in which many goods have none.
bool wordsAreThere();

const Good* find(uint32_t hash);
View<uint32_t> inGroup(int group);
View<uint32_t> clothes();
View<uint32_t> cosmetics();
View<uint32_t> weapons();
View<uint32_t> standouts();
View<uint32_t> tyres();
bool hasTag(uint32_t hash, uint32_t tag);
const Good* standsFor(uint32_t linked);

std::string name(uint32_t hash);                  // name, short name, a weapon part's variant, title; else the hash "0x1234ABCD"
std::string wordsFor(uint32_t hash);              // the same, but "" where the game has no words (now)
std::string about(uint32_t hash);                 // the game's description, or ""
std::string said(uint32_t hash, uint32_t label);  // the words of one label (calibre, fire mode, subject ...), or ""
std::string wordsOfText(uint32_t text);           // the words of any text of the game, or ""
const char* kept(const std::string& words);       // the same words for good, for rows that hold a pointer: equal words, equal pointer
const char* keptWords(uint32_t hash);             // kept(wordsFor(hash)). For parts and finishes of weapons it is ready
std::string hashText(uint32_t hash);              // "0x1234ABCD"
std::string sortKey(const std::string& words);    // compare these to put names in order: letters without case and accents, numbers by value

// ---- Weapons ----------------------------------------------------------------------------------------------------------
struct WeaponPlace {
    uint32_t slot = 0;
    Kind kind = Kind::more;
    bool ownSlot = false;         // the gun's own: here sits its base part, and all other parts sit on that one
    bool finish = false;          // takes finishes
    uint32_t standard = 0;        // the part it is sold with, the first one below; 0: none is, so the place may also be empty
    std::vector<uint32_t> parts;  // by name
};
// The own slot first, then as in Kind. base: the base part it has now. The parts are in the order of their names a few seconds after the
// list is there (version() goes up then), before that in any.
std::vector<WeaponPlace> placesOf(uint32_t weapon, uint32_t base = 0);
uint32_t ownSlot(uint32_t weapon);                                      // 0: not a weapon with parts
uint32_t standardPart(uint32_t weapon);                                 // the normal base part, 0: not known
std::vector<uint32_t> namedVersions(uint32_t weapon);                   // base parts with a name of their own: a shop's, a story person's
bool fits(uint32_t part, uint32_t slot);
Kind kindOf(uint32_t part);
Change changes(uint32_t part);
const char* gunWords(uint32_t weapon);  // the game's own word ("pistol_service", "melee_bat"), the same in every language; "": not known
const char* placeWords(uint32_t slot);  // the same for a place on a gun ("mag", "hguard", "slide")
std::string placeName(uint32_t slot);   // what the game calls a place in the player's language, or ""

void startAnew();  // for tests, after useMemory()

}  // namespace vinco::goods
