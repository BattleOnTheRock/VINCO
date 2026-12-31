// Tracks in the snow: a list of short strokes in the world, not in the picture, so that a new picture round another place has them all again. Each fills up
// again, faster while snow falls. A map says only how much lies on a spot, so a track is bare ground: pressed snow would need other programs on the
// graphics card, and a road under a bridge shares its spot with the bridge. Only arithmetic; shut until a small area is measured (snow_map.h, mayTrack).
#pragma once
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "snow_map.h"

namespace vinco::snowtracks {

constexpr std::size_t kMost = 4000;       // strokes; then the oldest goes, those of others first
constexpr float kCloseSeconds = 900.f;    // until nothing is left of one while no snow falls
constexpr float kOthersClose = 240.f;     // those of the traffic: with 900 every crossing was black after a few minutes (616, 2026-12-27); how worn a road is says snow_wear.h
constexpr float kFallingFaster = 3.f;
constexpr float kLongest = 12.f;          // metres of one stroke on a straight way
constexpr float kFeetNeed = 0.13f;        // metres for each point: a coarser map shows no foot
constexpr int kClosingSteps = 20;         // so often is it painted anew while it closes

struct Track {
    float ax = 0.f, ay = 0.f, bx = 0.f, by = 0.f, half = 0.f, born = 0.f;
    uint32_t id = 0;
    bool own = true, foot = false, fresh = true;  // fresh: longer or newer than what is in the picture
    float way = 0.f, left = 0.f, right = 0.f;     // its first direction, and how far a longer one may turn from it without leaving the way that was really taken
};
class Tracks {
public:
    // One more piece from a to b. When it goes straight on from the stroke `after`, that one becomes longer. The answer is the stroke to go on from.
    uint32_t lay(uint32_t after, float ax, float ay, float bx, float by, float half, bool own = true, bool foot = false);
    void age(float seconds, bool snowing);
    float closed(const Track& t) const;   // 0 as it was laid, 1 nothing left of it
    // Into finished points, rows `top` to before `bottom`; `map` is the first point of the whole picture. Again does no harm.
    void press(const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map) const;
    void pressFresh(const snowmap::Area& area, int points, const snowmap::Measured& m, uint8_t* map);  // only what is new since the last time
    bool freshOwn() const { return freshOwn_; }
    bool freshOther() const { return freshOther_; }
    bool wantsWhole() const { return gone_ || (!all_.empty() && clock_ >= whole_ + kCloseSeconds / static_cast<float>(kClosingSteps)); }  // enough has closed to be seen
    void wholeBegins();                   // from now on press() is called for all of it: only what comes later is new
    std::size_t count() const { return all_.size(); }
    const std::vector<Track>& all() const { return all_; }
    void forget() { *this = {}; }
private:
    std::vector<Track> all_;              // in the order they were begun
    static float lasts(const Track& t) { return t.own ? kCloseSeconds : kOthersClose; }
    float clock_ = 0.f, whole_ = 0.f, cleaned_ = 0.f;
    uint32_t next_ = 1;
    bool freshOwn_ = false, freshOther_ = false, gone_ = false;
    void pressOne(const Track& t, const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map) const;
};

// Did it get there by itself, or was it put there? `metres` in `ms` since the look before, with the higher of its two speeds in metres a second.
constexpr bool moved(float metres, uint64_t ms, float speed) { return metres <= 1.f + 1.5f * speed * static_cast<float>(ms < 500 ? ms : 500) / 1000.f; }

// Where the wheels of a car were: four strokes behind it. heading in radians, 0 north, turning left, as the game has it.
struct Car {
    float x = 0.f, y = 0.f, heading = 0.f, halfWidth = 0.8f, halfLength = 1.4f, halfTyre = 0.11f;
    bool two = false;     // one wheel behind the other
    float speed = 30.f;   // metres a second
    bool own = true;
    bool behind = false;  // only the wheels at the back: those in front run in nearly the same lines
};
struct Piece { float ax = 0.f, ay = 0.f, bx = 0.f, by = 0.f; };  // that a wheel rolled
class Wheels {
public:
    std::vector<Piece> roll(const Car& c, uint64_t now, Tracks& to);  // what the wheels at the back rolled just now, for the wear of the road
    void lift() { there_ = false; }       // in the air, out of the car, somewhere else, under a roof
private:
    snowmap::Spot last_[4]{}, seen_{};
    uint32_t stroke_[4]{};
    uint64_t at_ = 0;
    float speed_ = 0.f;
    bool there_ = false;
};
class Feet {
public:
    void walk(float x, float y, uint64_t now, float speed, Tracks& to, bool own = true);
    void lift() { there_ = false; }
private:
    snowmap::Spot last_{}, seen_{};
    uint64_t at_ = 0;
    float speed_ = 0.f;
    bool there_ = false, left_ = false;
};

// What is over a spot. The map sees the world from straight above: a track in a tunnel or under a bridge would lie on the hill or on the bridge, so there is none.
// The question to the game costs something, so an answer is kept for four metres round, and new ones are asked now and then only.
class Roofs {
public:
    enum Known { open, covered, unknown };
    Known at(float x, float y, float z) const;
    bool mayAsk(uint64_t now) const { return now >= next_; }
    void learn(float x, float y, float z, bool is, uint64_t now);
    void forget() { *this = {}; }
private:
    std::unordered_map<uint64_t, bool> all_;
    uint64_t next_ = 0;
};
constexpr uint64_t kRoofEvery = 120;      // ms between two questions
constexpr float kRoofOver = 2.6f;         // metres from the middle of a car to what counts as a roof: more than half of a lorry

}  // namespace vinco::snowtracks
