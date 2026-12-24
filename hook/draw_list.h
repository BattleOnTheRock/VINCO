// What one source wants to see on the screen now: an ordered row of items, and the way it reaches the painting thread.
// No Windows in this header and no picture: a list knows pictures by their number only.
//
// A list is three blocks of memory (items, letters, corners) that are filled from the front and emptied by setting three
// lengths to 0. No item owns memory, so filling costs no memory request once the blocks have grown.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace vinco {

enum class Kind : uint8_t { rect, text, picture, shape, name };

// Places are shares of the window, colours 0xRRGGBBAA. What the numbers mean:
//   rect     x, y, width, height
//   text     x, y, size
//   picture  x, y, width, height (0 or less: follows the picture), then the part in the picture's own pixels (width 0: all of it);
//            the opacity is the lowest byte of the colour
//   shape    with a blend: x, y where `colour` stands, x, y where `colour2` stands
//   name     x, y of the middle, size, degrees clockwise; `colour2` is the rim or the plate
struct Item {
    uint64_t check;   // over everything that is painted
    float n[8];
    uint32_t colour, colour2;
    int32_t picture;
    uint32_t at;      // first letter, or first corner
    uint32_t count;   // letters or corners
    uint16_t weight;  // 0: the usual one
    Kind kind;
    uint8_t align;    // text: 0 left, 1 middle, 2 right
    uint8_t family;   // text: 0 Segoe UI, 1 Bahnschrift, 2 Bahnschrift, narrower
    uint8_t flags;    // name: 1 italic, 2 on a plate; shape: 1 with a blend
    uint8_t spare[6];
};
static_assert(sizeof(Item) == 72, "no gaps: lists are compared byte by byte");

class List {
public:
    static constexpr size_t kMostItems = 16384, kMostLetters = 128 * 1024;  // 256 KB of letters

    void clear();
    // Each answers whether something was added. Nonsense adds nothing: alpha 0, a number that is not finite, no text,
    // a shape of the wrong size or far off the window, a part without size.
    bool rect(float x, float y, float w, float h, uint32_t rgba);
    bool text(const char* utf8, float x, float y, float size, uint32_t rgba, int align, int family = 0, int weight = 0);
    bool name(const char* utf8, float x, float y, float size, uint32_t rgba, uint32_t edge, float degrees, int weight, int flags);
    bool shape(const float* xy, int corners, uint32_t rgba);
    bool blend(const float* xy, int corners, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1);
    // Whether the number belongs to a picture is for the caller to ask (Pictures::drawn).
    bool picture(int id, float x, float y, float w, float h, float opacity);
    bool part(int id, float x, float y, float w, float h, int srcX, int srcY, int srcW, int srcH, float opacity);

    const std::vector<Item>& items() const { return items_; }
    const wchar_t* letters(const Item& item) const { return letters_.data() + item.at; }
    const float* corners(const Item& item) const { return corners_.data() + size_t{item.at} * 2; }
    bool empty() const { return items_.empty(); }
    uint64_t check() const { return check_; }  // over all items in their order
    unsigned dropped() const { return dropped_; }  // items that found no room since clear()
    bool operator==(const List& other) const;
    bool operator!=(const List& other) const { return !(*this == other); }

    uint64_t handedAt = 0;  // for the owner's statistics; not compared

private:
    bool add(Item& item);
    bool polygon(const float* xy, int corners, int most, Item& item);
    std::vector<Item> items_;
    std::vector<wchar_t> letters_;
    std::vector<float> corners_;
    uint64_t check_ = 0;
    unsigned dropped_ = 0;
};

// Whether two items of two lists are painted alike (where they stand in their lists does not matter).
bool sameItem(const List& a, const Item& x, const List& b, const Item& y);

// The edge of a rectangle or picture in whole pixels, halves away from zero. A panel edge between two pixels would become a
// half see-through row that shimmers over the moving game.
inline int edgeAt(float share, int pixels) {
    return static_cast<int>(std::clamp(std::round(share * static_cast<float>(pixels)), -1.0e6f, 1.0e6f));
}

// The way of one source's lists to the painting thread. One thread fills, one thread takes; what is swapped under the lock are
// pointers, never contents. The painting thread may read the shown list and the new one at the same time, therefore four lists.
class Source {
public:
    // ---- the filling thread
    List& begin();      // an empty list that only this thread sees
    List& filling() { return *back_; }
    bool hand();        // hands it over; false when it says the same as the last one handed over: nobody has to wake up

    // ---- the painting thread
    bool take();        // true: now() is a newer list than before
    const List& now() const { return *now_; }
    const List& shown() const { return *shown_; }
    void painted();     // now() stands on the screen: from here on it is shown()

private:
    List lists_[4];
    std::mutex lock_;
    List *back_ = &lists_[0], *wait_ = &lists_[1], *now_ = &lists_[2], *shown_ = &lists_[2], *free_ = &lists_[3];
    bool fresh_ = false;  // wait_ holds a list nobody took yet
};

}  // namespace vinco
