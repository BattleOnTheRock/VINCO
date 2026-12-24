// The library of clothes, read out of the running game: every good of the class "clothing" (game/goods.h) that can be worn, with our
// title for its kind, the game's words in the player's language, who it is for, and a colour for its dot. Script thread only.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "game/goods_memory.h"

namespace vhclothes {
using State = vinco::goods::State;

struct Piece {
    uint32_t hash = 0;  // the good; also the key of its picture
    std::string category, base, variant;
    std::string who;     // "Jason", "Lucia", "Both", or "-" where the game names nobody
    std::string swatch;  // "#RRGGBB", or "" without a colour word
    bool operator==(const Piece& o) const { return hash == o.hash && category == o.category && base == o.base && variant == o.variant && who == o.who && swatch == o.swatch; }
};

const char* kindOf(uint32_t type, uint32_t item);  // the title of the category; null: nothing to wear (a body, a phone, nails ...)
std::string colourOf(std::string_view text);       // of the first colour word, a word for a shade right before it counts; "" without one
inline bool isFor(const std::string& who, const char* person) { return who == "-" || who == "Both" || who == person; }

// A name for a piece the game has no words for. The file is opened only when there is such a piece.
struct StandIn {
    uint32_t hash = 0;
    std::string base, variant;
};
void useStandIns(std::vector<StandIn> (*load)());

void want();                              // somebody shows the library: read it. Nothing happens before that
void tick(uint64_t ms);                   // after goods::tick
State state(std::string* why = nullptr);  // why: a sentence for the page while it is off
unsigned version();                       // goes up with each new list: another language, more names
std::size_t count();                      // how many there are in the game's list, also before anybody wants them read; 0: not known yet
const std::vector<Piece>& pieces();       // by category, name, variant
const std::vector<std::string>& categories();  // the largest first

void startAnew();  // for tests
}  // namespace vhclothes
