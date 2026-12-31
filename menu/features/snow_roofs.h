// Low roofs near you: which pieces of ground have one above them, so that a map of ours can leave the ground there bare (snow_cover.h). The map is seen from
// straight above, so such a roof loses its snow as well: only roofs that are mostly seen from below count, up to kLowest.
// Keeps what was found and says what to look at next; whoever owns it asks the game with a ray (menu/snow.inc). Pure: no native, no memory of the game.
#pragma once
#include <cstdint>
#include <vector>
#include "snow_map.h"

namespace vinco::snowroofs {

using snowmap::Spot;

constexpr int kReach = 40;        // metres round you that are looked at, in squares of one metre
constexpr int kKept = 128;        // so many squares each way are remembered
constexpr float kLowest = 6.5f;   // metres of air under a roof that still counts: a covered walk, the roof over the pumps, a bus stop
constexpr float kNeed = 1.5f;     // a map with fewer points than one for so many metres cannot show it

class Roofs {
public:
    Roofs();
    // The squares near you that nobody has looked at, the nearest first; the middle of each. Never more than `most`.
    int next(float x, float y, Spot* out, int most);
    void tell(const Spot& at, float air);        // metres from the ground up to what is above it, below 0: open sky, or the ground was not found
    // 1 in the open, 0 at the rim, -1 under a roof. A single square is no roof: a branch, a sign, a lamp.
    float openAt(float x, float y) const;
    bool covered(int x, int y) const;            // the square itself
    uint32_t count() const { return count_; }    // covered squares found since the last forget(): a new one asks for a new picture
    uint32_t looked() const { return looked_; }
    void forget();
private:
    enum : uint8_t { kNever, kOpen, kCovered };
    struct Square { int32_t x = 0, y = 0; uint8_t is = kNever; };
    const Square& squareOf(int x, int y) const { return squares_[static_cast<std::size_t>((y & (kKept - 1)) * kKept + (x & (kKept - 1)))]; }
    std::vector<Square> squares_;
    struct Step { int8_t x, y; };
    std::vector<Step> order_;                    // the squares round you, nearest first
    std::size_t at_ = 0;
    int32_t middleX_ = 0, middleY_ = 0;
    uint32_t count_ = 0, looked_ = 0;
};

// Is the camera so high over the ground of the roofs that it sees their tops? A little hysteresis: each change costs a picture.
constexpr float kAboveFrom = 11.f, kAboveTo = 8.f;
constexpr bool fromAbove(bool& is, float over) { return is = over > (is ? kAboveTo : kAboveFrom); }

}  // namespace vinco::snowroofs
