// The snow on a road that is driven on: every car takes a little of it away where its wheels roll, so a lane gets thinner, then breaks up, and is bare in the end.
// While snow falls it fills up again. Kept in squares of the world that somebody drove through, not in the picture. Only arithmetic, as snow_tracks.h.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "snow_map.h"

namespace vinco::snowwear {

constexpr float kCell = 0.5f;             // metres from number to number
constexpr int kAcross = 32;               // numbers on each side of a square: 16 m
constexpr float kSquare = kCell * kAcross;
constexpr std::size_t kMost = 600;        // squares, 5 KB each; then the one nobody drove through for the longest time goes
constexpr float kOnePass = 0.03f;         // of all the snow, for the wheels of one car: about thirty until a lane is bare
constexpr float kFillSeconds = 2400.f;    // until a bare lane is white again without new snow; three times as fast while it falls
constexpr float kFallingFaster = 3.f;

// What is left of the snow where `worn` of it is gone (0 to 1), as snow_cover.h counts it: 1 all, 0 the edge, below that bare. It does not go evenly.
float leftAt(float worn, float x, float y);

class Wear {
public:
    void roll(float ax, float ay, float bx, float by, float much = kOnePass);
    void age(float seconds, bool snowing);
    float at(float x, float y) const;     // how much of the snow is gone there
    void press(const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map);  // all of it, into these rows
    // Only squares in which enough has changed, `most` of them. True: something was painted.
    bool pressFresh(const snowmap::Area& area, int points, const snowmap::Measured& m, uint8_t* map, int most);
    bool wantsWhole() const { return filled_ >= 0.05f && !all_.empty(); }  // so much has filled up since the last whole picture
    void wholeBegins() { filled_ = 0.f; }
    std::size_t count() const { return all_.size(); }
    void forget() { *this = {}; }
private:
    struct Square {
        std::array<float, kAcross * kAcross> gone{};
        float filled = 0.f;   // what clock_ said when its numbers were right
        std::array<uint8_t, kAcross * kAcross> painted{};  // what of them is in the picture, 255 for 1
        float fresh = 0.f;    // the most that one of them has grown since
        float used = 0.f;
    };
    std::unordered_map<uint64_t, Square> all_;
    float clock_ = 0.f, filled_ = 0.f;    // counted in snow that has filled up, 1 for all of it
    float node(int64_t i, int64_t j) const;
    Square& square(int64_t i, int64_t j);
    void add(int64_t i, int64_t j, float much);
    void pressOne(uint64_t key, Square& of, const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map) const;
};

}  // namespace vinco::snowwear
