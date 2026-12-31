// VINCO: the test card of own_pixels.h, 480 x 270 points of ours: what a picture has to show for one to say whether the colours, the small letters, the
// edge and the see-through part arrive as they were painted. Only numbers in a buffer: no game, no Windows. Tried by tests/ownpixelstest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>

namespace vinco::ownpixels::card {

constexpr int kWidth = 480, kHeight = 270, kPoints = kWidth * kHeight;
constexpr int kEdge = 8, kSquare = 4;                                  // the chequered edge and one square of it
constexpr int kLaneY = 226, kLaneHeight = 24, kBar = 12, kStep = 4;    // where the bar runs, and how far with every picture
constexpr int kLaneX = 20, kLaneWidth = 440;
constexpr int kHalfY = 168, kHalfHeight = 44;                          // the part one can see through

// The first byte is red, then green, blue and how solid it is, as the game's texture wants them.
constexpr uint32_t colour(int r, int g, int b, int a = 255) {
    return static_cast<uint32_t>(r) | static_cast<uint32_t>(g) << 8 | static_cast<uint32_t>(b) << 16 | static_cast<uint32_t>(a) << 24;
}
constexpr uint32_t kGround = colour(24, 28, 36), kLane = colour(40, 46, 58), kMoving = colour(255, 200, 40);
struct Patch { int x; uint32_t is; };
constexpr int kPatchY = 20, kPatchWidth = 80, kPatchHeight = 44;
constexpr Patch kPatches[] = {{20, colour(255, 0, 0)}, {110, colour(0, 255, 0)}, {200, colour(0, 0, 255)}, {290, colour(255, 255, 255)}, {380, colour(224, 172, 140)}};
constexpr int kGreyY = 74, kGreyHeight = 26, kGreys = 16, kGreyWidth = 27;
constexpr uint32_t grey(int i) { return colour(i * 17, i * 17, i * 17); }

inline void fill(uint32_t* to, int x, int y, int w, int h, uint32_t is) {
    const int left = std::max(x, 0), right = std::min(x + w, kWidth), low = std::min(y + h, kHeight);
    for (int row = std::max(y, 0); row < low; ++row)
        for (int at = left; at < right; ++at) to[row * kWidth + at] = is;
}

// Letters of five by seven points, each row in five bits, the left one highest.
struct Letter { char is; uint8_t rows[7]; };
constexpr Letter kLetters[] = {
    {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}}, {'C', {14, 17, 16, 16, 16, 17, 14}}, {'D', {30, 17, 17, 17, 17, 17, 30}},
    {'E', {31, 16, 16, 30, 16, 16, 31}}, {'F', {31, 16, 16, 30, 16, 16, 16}}, {'G', {14, 17, 16, 23, 17, 17, 14}}, {'H', {17, 17, 17, 31, 17, 17, 17}},
    {'I', {14, 4, 4, 4, 4, 4, 14}},      {'K', {17, 18, 20, 24, 20, 18, 17}}, {'L', {16, 16, 16, 16, 16, 16, 31}}, {'M', {17, 27, 21, 21, 17, 17, 17}},
    {'N', {17, 25, 21, 21, 19, 17, 17}}, {'O', {14, 17, 17, 17, 17, 17, 14}},
    {'P', {30, 17, 17, 30, 16, 16, 16}}, {'R', {30, 17, 17, 30, 20, 18, 17}}, {'S', {15, 16, 16, 14, 1, 1, 30}},   {'T', {31, 4, 4, 4, 4, 4, 4}},
    {'U', {17, 17, 17, 17, 17, 17, 14}}, {'V', {17, 17, 17, 17, 17, 10, 4}},  {'W', {17, 17, 17, 21, 21, 27, 17}}, {'X', {17, 17, 10, 4, 10, 17, 17}}, {'Y', {17, 17, 10, 4, 4, 4, 4}},
    {'0', {14, 17, 19, 21, 25, 17, 14}}, {'2', {14, 17, 1, 6, 8, 16, 31}},    {'4', {2, 6, 10, 18, 31, 2, 2}},     {'7', {31, 1, 2, 4, 4, 8, 8}},
    {'8', {14, 17, 17, 14, 17, 17, 14}},
};
inline const Letter* letter(char c) {
    for (const Letter& l : kLetters)
        if (l.is == c) return &l;
    return nullptr;  // a gap
}
inline void text(uint32_t* to, int x, int y, const char* say, uint32_t is, int size = 1) {
    for (; *say; ++say, x += 6 * size)
        if (const Letter* const l = letter(*say))
            for (int row = 0; row < 7; ++row)
                for (int at = 0; at < 5; ++at)
                    if (l->rows[row] >> (4 - at) & 1) fill(to, x + at * size, y + row * size, size, size, is);
}

inline int barAt(uint32_t picture) { return kLaneX + static_cast<int>(picture * static_cast<uint64_t>(kStep) % (kLaneWidth - kBar + 1)); }
inline void bar(uint32_t* to, uint32_t picture) {  // the only thing that changes from picture to picture
    fill(to, kLaneX, kLaneY, kLaneWidth, kLaneHeight, kLane);
    fill(to, barAt(picture), kLaneY, kBar, kLaneHeight, kMoving);
}
inline void paint(uint32_t* to) {  // all of it, with the bar at its beginning
    fill(to, 0, 0, kWidth, kHeight, kGround);
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x)
            if (x < kEdge || y < kEdge || x >= kWidth - kEdge || y >= kHeight - kEdge) to[y * kWidth + x] = (x / kSquare + y / kSquare) & 1 ? colour(0, 0, 0) : colour(255, 255, 255);
    for (const Patch& p : kPatches) fill(to, p.x, kPatchY, kPatchWidth, kPatchHeight, p.is);
    for (int i = 0; i < kGreys; ++i) fill(to, 24 + i * kGreyWidth, kGreyY, kGreyWidth, kGreyHeight, grey(i));
    text(to, 20, 110, "VINCO OWN PIXELS 480 X 270", colour(255, 255, 255), 2);
    text(to, 20, 132, "SMALL WHITE LETTERS", colour(255, 255, 255));
    text(to, 160, 132, "RED", colour(255, 90, 90)), text(to, 190, 132, "GREEN", colour(90, 255, 120)), text(to, 232, 132, "BLUE", colour(110, 170, 255));
    text(to, 20, 146, "GREY ON DARK IS THE HARDEST", colour(128, 136, 150));
    // Half white, half black, nothing at all, and from nothing to solid: straight colours, not multiplied beforehand.
    fill(to, 20, kHalfY, 100, kHalfHeight, colour(255, 255, 255, 128));
    fill(to, 130, kHalfY, 100, kHalfHeight, colour(0, 0, 0, 128));
    fill(to, 240, kHalfY, 60, kHalfHeight, colour(255, 255, 255, 0));
    for (int x = 0; x < 150; ++x) fill(to, 310 + x, kHalfY, 1, kHalfHeight, colour(60, 160, 255, x * 255 / 149));
    bar(to, 0);
}

}  // namespace vinco::ownpixels::card
