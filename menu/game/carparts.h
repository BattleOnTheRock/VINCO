// Every vehicle part, version and vehicle goods the game knows, read out of the running game: which place a part sits in, what a
// vehicle's own list offers, which versions of a model there are. No list ships. Script thread only; see goods.h, which has to be
// ticked too: the good that stands for a part has its name. A view or a pointer is for this tick, keep numbers.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "goods.h"

namespace vinco::carparts {
using goods::State;
using goods::View;

// ---- Places: ours. The number of a place is the hash of its word --------------------------------------------------------
enum class Group : uint8_t { performance, wheels, stance, paint, designs, body, lights, tints, interior, sirens, plate, hidden, more };
constexpr int kGroupCount = 13;
// The seven tiles of the workshop studio, in its order. none: a place no workshop shows
enum class Tile : int8_t { none = -1, paint, wheels, body, lights, interior, performance, extras };
constexpr int kTileCount = 7;
struct GroupText {
    const char *key, *title;
    bool all;   // its parts fit every vehicle; else only what the vehicle's own list offers
    Tile tile;  // where the studio shows them
};
const GroupText& textOf(Group group);
struct PlaceText {
    uint32_t place;
    const char* title;
    Group group;
};
View<PlaceText> knownPlaces();                  // 220, in our order
const PlaceText* aboutPlace(uint32_t place);    // null: a place we do not know
Group groupOf(uint32_t place);                  // more, if we do not know it
Tile tileOf(uint32_t place);                    // extras, if we do not know it
bool fitsAll(uint32_t place);
std::string placeName(uint32_t place);          // our title, the game's words, else the hash

// ---- The live lists ---------------------------------------------------------------------------------------------------
struct Part {
    uint32_t id, place;
    uint32_t offset;  // of its record; use record()
    Group group;
};
struct Preset {  // a version of a vehicle
    uint32_t id;
    uint64_t model;  // the 64-bit key of the model
    std::vector<uint32_t> parts;
};
State state(int* percent = nullptr, std::string* why = nullptr);
void tick(uint64_t ms);      // after goods::tick
unsigned version();          // goes up when the lists are there or were read anew. Names change with goods::version()

View<Part> all();                                        // by number
const Part* find(uint32_t id);
View<Part> inPlace(uint32_t place);                      // in the game's order
std::vector<uint32_t> places();                          // every place that has a part: ours first, in our order
// What this vehicle offers: parts of its own and those it shares with others; kitGoods as carcare::goodsOf() reads it. The first
// question only orders it: it is read in the next ticks, so ask again. Empty: nothing, or not there yet; offerOf().read tells which.
std::vector<uint32_t> fitting(uint32_t kitGoods);
struct Offer {  // the same in numbers, for the log and the tests
    bool read = false;          // the reading is over, for better or worse
    bool known = false;         // the game's list of vehicle goods has this number
    bool whole = false;         // all of it could be read
    std::size_t parts = 0, own = 0, shared = 0, places = 0;  // each once; of its own; of groups, which it shares with others
    std::size_t groups = 0, collections = 0;                 // that were read; a collection is a list of groups
};
Offer offerOf(uint32_t kitGoods);
View<Preset> presets();                                  // by model
std::vector<const Preset*> presetsOf(uint64_t model);
const Preset* preset(uint32_t id);
uint64_t record(uint32_t id);                            // the address of the part's record right now, checked; 0: not there

// The good that stands for the part, the game's words, a name handed in, else the title of its place and a number.
std::string name(uint32_t id);
// The game's texts for parts are in a file it loads in a workshop only. Names out of a file of ours fill that gap; the game's go first.
void useNames(std::vector<std::pair<uint32_t, std::string>> names);

void startAnew();  // for tests, after useMemory()

}  // namespace vinco::carparts
