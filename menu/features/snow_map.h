// The map of the snow: which piece of the world a picture of ours covers, and test patterns for it. Only arithmetic: no memory of the game, no native.
// White is snow, black is none. In between: the game is thought to begin at its number 12 (snow.h, kLast), 0.7 as it comes.
//
// What stands here about the place of the picture was READ in the program and is not measured yet. The cover carries a grid: 32768 by 32768 m round
// x 1384, y 5616, in tiles of 512 m; the game works out of it, for every picture, what the graphics card gets beside the snow's own values
// (0x1454DA140, 0x1425E4610). So the picture should span that square, the first row in the north, x to the east.
// The questions "snowmap" and "snowmapsmall" measure it; the answer goes into kMeasured below, and until then nothing but those questions uses this.
#pragma once
#include <cstdint>
#include <vector>

namespace vinco::snowmap {

struct Area {  // a square of the world, in metres
    float x = 1384.f, y = 5616.f;  // its middle
    int side = 32768;
};
constexpr bool operator==(const Area& a, const Area& b) { return a.x == b.x && a.y == b.y && a.side == b.side; }
constexpr Area kWorld{};
constexpr int kTile = 512;        // of the game's grid
constexpr int kLeastSide = 128;       // a picture under the square of the city; the grid itself takes no less than kLeastGrid
constexpr int kLeastGrid = 256;
bool sensible(const Area& a);     // a side the grid can take: a power of two from kLeastSide to the whole, and a middle on the map

// The four numbers of the grid for an area. The game moves the middle by what is left over when half a side is cut into tiles, so that is taken off first.
struct Grid {
    uint32_t side = 32768;
    float x = 1384.f, y = 5616.f;
};
constexpr bool operator==(const Grid& a, const Grid& b) { return a.side == b.side && a.x == b.x && a.y == b.y; }
Grid gridOf(const Area& a);
Area areaOf(const Grid& g);       // what the game makes of a grid

struct Spot { float x = 0.f, y = 0.f; };
float metresPerPoint(const Area& a, int points);
Spot worldOf(const Area& a, int points, int column, int row);            // the middle of a point
Spot pointOf(const Area& a, int points, float x, float y);               // the other way round, in points: 0.5 is the middle of the first
Area around(float x, float y, int side, int points);                     // an area with its middle there, moved by whole points only: edges do not flicker

// ---- Patterns to be recognised from above -----------------------------------------------------------------------------
enum class Pattern { white, east, quarter, chequer, ramp, west, north, south, hole, columns, rows };
// white    snow everywhere
// east     snow east of the spot
// quarter  snow only where it is both east and north of the spot: shows both edges and which way round the picture lies
// chequer  squares with a side of `size` metres, a corner of four at the spot, snow in the one to the north-east
// west, north, south   snow on that side of the spot
// hole     snow everywhere but in a square with a side of `size` metres, whose south-western corner is the spot
// columns, rows   stripes of `size` POINTS counted from the first column or row, bare ones first: if the game reads one place only, these tell which
// ramp     from black at `size` metres west of the spot to white as far east of it
std::vector<uint32_t> draw(Pattern p, const Area& a, int points, float x, float y, float size = 0.f);
// The way over the square (question 619). Beyond the square of 8192 m that the game keeps for the city the picture is read at one place only, its south-western
// corner, and the square stands far out in the north-east. So the picture seems to lie over the square, not over the grid. Within the square no snow was ever seen,
// not with a white picture either (466), since finer pictures that do not exist belong there. With its two corners swapped the same sums still lead into the
// picture, now turned by half a circle, but nobody is "between" the corners any more. Seen on 2026-12-27 (700, 701): so it is. Every map of ours goes this way.
enum class Frame { grid, square, turned };
constexpr Area kCity{512.f, 0.f, 8192};      // the game's own square
struct Corners { float x0, y0, x1, y1; };
Corners cornersOf(const Area& a, Frame f);  // as they stand in the game: the lower one first, or the other way round
Spot cornerOf(const Area& a, int points, float x, float y);  // where the edge of a pattern really lies: at the nearest edge between two points
float rampAt(float size, float value);  // metres east of the spot (below 0: west) where the ramp has this value, 0 to 1
constexpr uint32_t grey(float v) {
    const uint32_t b = v <= 0.f ? 0u : v >= 1.f ? 255u : static_cast<uint32_t>(v * 255.f + 0.5f);
    return 0xFF000000u | b << 16 | b << 8 | b;
}

// ---- What the questions brought ---------------------------------------------------------------------------------------
// Everything that is to be more than a question asks here first. As long as a value is missing the thing stays shut.
struct Measured {
    bool world = false;       // a picture of ours is drawn, and it covers kWorld the way round described above
    bool small = false;       // a smaller area in the grid moves the picture along (question "snowmapsmall")
    int leastSide = 0;        // the smallest side that was seen working
    int points = 0;           // the largest picture that was seen working without a jolt
    float threshold = 0.f;    // from which value on snow lies
    float whole = 1.f;        // from which value on it is as thick as with white
};
// 2026-12-27, questions 700 and 701, seen from above: quarters, holes and squares of 4 m over 256 m lie to the point, also after the area moved on by 60 m, and a
// picture of 1024 points takes 1.2 ms. On a road the ramp turns white between 0.02 and 0.2, half of it at 0.07 (the edge is set a little lower: a wheel is only as wide as a point, and it should be dark in its middle); on grass and hedges it goes on up to about 0.8.
// 128 m is worked out, not seen: the square is only four numbers, so nothing but the grid stood in the way of it.
inline constexpr Measured kMeasured{true, true, 128, 1024, 0.05f, 1.f};
constexpr bool mayPatch(const Measured& m) { return m.world && m.points >= 256 && m.threshold > 0.f && m.threshold < m.whole; }
constexpr bool mayTrack(const Measured& m) { return mayPatch(m) && m.small && m.leastSide >= kLeastSide && static_cast<float>(m.leastSide) / static_cast<float>(m.points) <= 0.25f; }


// ---- Edges that are finer than the points -----------------------------------------------------------------------------
// The graphics card draws the points into each other, and snow begins where the result reaches the threshold. So a point does not say "bare" or "snow" but how
// far it is to the edge: then the edge runs smoothly between the points, in the right place whatever the threshold is, and nobody sees squares.
// `metres` outside of the edge (below 0: inside, where it is bare), `grain` metres from point to point.
float valueBeside(float metres, float grain, const Measured& m);
constexpr float kThinnest = 0.6f;  // a bare line with less than so many grains on each side of its middle would break into pearls (tried out in tests/snowtest.cpp)
constexpr uint8_t byteOf(float v) { return static_cast<uint8_t>(grey(v) & 0xFF); }
std::vector<uint32_t> greys(const std::vector<uint8_t>& bytes);  // as the game wants its points
// The rim. What lies beyond a small area is its outermost point, drawn on for ever: a track that reached it would run to the horizon. 0 well inside, 1 from a
// little before the rim on: there only what is even may lie.
float rimAt(const Area& a, float x, float y);
constexpr float kRimFrom = 0.85f, kRimTo = 0.97f;  // of half a side

}  // namespace vinco::snowmap
