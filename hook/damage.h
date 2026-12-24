// What has changed between two states of the screen: only that is painted again. Pure logic, no Windows.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "pictures.h"

namespace vinco {

struct Area { int left = 0, top = 0, right = 0, bottom = 0; };  // whole pixels, right and bottom not included
inline bool operator==(const Area& a, const Area& b) { return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom; }

// Where an item can leave marks: left, top, right, bottom in pixels. The painter knows it for texts. `use` is given for pictures.
struct Boxes {
    virtual bool box(const List& list, const Item& item, const Use* use, float out[4]) = 0;  // false: nobody knows
    virtual ~Boxes() = default;
};

// The box in whole pixels, cut at the window. False when nothing of it is on the window.
bool onWindow(const float box[4], int w, int h, Area& out);

enum class Change { nothing, areas, everything };

class Damage {
public:
    static constexpr size_t kMostAreas = 16;
    static constexpr int kMostItems = 400, kNear = 8;

    // `old` stands on the screen, `now` shall. Lists are compared source by source. After Change::areas, areas() holds 1 to 16
    // of them; none touches another.
    Change find(const Layer* old, size_t oldCount, const Layer* now, size_t nowCount, int w, int h, Boxes& boxes);
    const std::vector<Area>& areas() const { return areas_; }

private:
    struct Slot { uint64_t key; uint32_t old, now; };
    void keysOf(const Layer& layer, std::vector<uint64_t>& keys, std::vector<const Use*>& uses);
    bool layer(const Layer* old, const Layer* now);
    bool mark(const Layer& layer, size_t item, const std::vector<const Use*>& uses);
    void put(Area area);
    void join();
    Slot& slot(uint64_t key);

    std::vector<Area> areas_;
    std::vector<uint64_t> oldKeys_, nowKeys_;
    std::vector<const Use*> oldUses_, nowUses_;
    std::vector<Slot> table_;
    std::vector<char> oldSame_, nowSame_;
    Boxes* boxes_ = nullptr;
    int w_ = 0, h_ = 0, changed_ = 0;
};

}  // namespace vinco
