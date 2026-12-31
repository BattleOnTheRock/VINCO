// The game's own list of places (shops, flats, motels, halls) with what the story says about each, read only. Build 1.0.2.1.
// A place can be shut by the story although its door has no lock. Tested by tests/placestest.cpp.
//   table    image +0x9E25070: u32 groups (a power of two); +0x9E25078: the groups, 0xD10 bytes each: 16 marks (0x80 = empty),
//            then 16 places of 0xD0 bytes
//   place    +0 the number of its name, +8 its description, +0x18 what the story says (1 known, 2 shut, 4 hidden), +0x54 how many points
//   description  +0 the number again (the check that this is the table), +0x30 its points, 0x20 bytes each, x y z first
// Read out of the game's own functions that ask for the bit "shut" and that look for the nearest place. Read(address, &value) -> bool has
// to survive a bad address.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vhplaces {
constexpr uint64_t kTable = 0x9E25070;
constexpr uint32_t kKnown = 1u, kShut = 2u, kHidden = 4u;
struct Place {
    uint32_t id = 0, flags = 0;
    float x = 0.f, y = 0.f, z = 0.f, away = 0.f;
    bool known() const { return (flags & kKnown) != 0; }
    bool shut() const { return (flags & kShut) != 0; }
    bool hidden() const { return (flags & kHidden) != 0; }
};

namespace detail {
struct Head { uint32_t groups, gap; uint64_t first; };
struct Slot { uint32_t id, gap; uint64_t about, type; uint32_t flags; uint8_t more[0x38]; uint32_t points; uint8_t rest[0x78]; };
struct Group { uint8_t mark[16]; Slot slot[16]; };
struct About { uint32_t id; uint8_t more[0x2C]; uint64_t points; };
struct Point { float x, y, z, w; };
struct Front { uint32_t id, gap; uint64_t about, type; uint32_t flags, gap2; };
static_assert(sizeof(Head) == 16 && sizeof(Slot) == 0xD0 && sizeof(Group) == 0xD10 && sizeof(About) == 0x38 && sizeof(Front) == 0x20);
}  // namespace detail

// Where the places are does not change while the game runs, so the whole table is read once (learn); around() then reads only the few
// places that are near.
class Book {
public:
    bool ready() const { return !entries_.empty(); }
    std::size_t size() const { return entries_.size(); }
    bool stale() const { return stale_; }  // the table moved or changed: learn again

    template <class Read>
    bool learn(uint64_t image, Read rd) {  // false: this is not the game's table (another build), and the book is empty
        using namespace detail;
        entries_.clear(), stale_ = false, head_ = {};
        Head head{};
        if (!rd(image + kTable, head) || head.groups < 1 || head.groups > 2048 || (head.groups & (head.groups - 1)) != 0) return false;
        int right = 0, wrong = 0;
        for (uint32_t g = 0; g < head.groups && (right > 0 || wrong <= 64); ++g) {
            Group group{};
            const uint64_t at = head.first + g * uint64_t{sizeof(Group)};
            if (!rd(at, group)) {
                wrong += 16;
                continue;
            }
            for (uint32_t s = 0; s < 16; ++s) {
                if (group.mark[s] & 0x80) continue;
                const Slot& slot = group.slot[s];
                About about{};
                if (slot.id == 0 || !rd(slot.about, about) || about.id != slot.id) {
                    ++wrong;
                    continue;
                }
                ++right;
                for (uint32_t i = 0; i < std::min(slot.points, 4u); ++i) {  // the first point that is one
                    Point p{};
                    if (!rd(about.points + i * 0x20ull, p) || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) || (p.x == 0.f && p.y == 0.f)) continue;
                    entries_.push_back({slot.id, at + 16 + s * uint64_t{sizeof(Slot)}, p.x, p.y, p.z});
                    break;
                }
            }
        }
        if (right == 0 || (wrong > 8 && wrong > right)) return entries_.clear(), false;
        head_ = head;
        return true;
    }

    template <class Read>
    void around(uint64_t image, Read rd, float x, float y, float z, float r, std::vector<Place>* out) {  // the nearest first
        detail::Head head{};
        if (!rd(image + kTable, head) || head.groups != head_.groups || head.first != head_.first) stale_ = true;
        if (stale_) return;
        const std::size_t before = out->size();
        for (const Entry& e : entries_) {
            const float away = std::hypot(e.x - x, e.y - y, e.z - z);
            if (!(away <= r)) continue;
            detail::Front now{};
            if (!rd(e.at, now) || now.id != e.id) {
                stale_ = true;
                continue;
            }
            out->push_back({e.id, now.flags, e.x, e.y, e.z, away});
        }
        std::sort(out->begin() + static_cast<std::ptrdiff_t>(before), out->end(), [](const Place& a, const Place& b) { return a.away < b.away; });
    }

private:
    struct Entry { uint32_t id; uint64_t at; float x, y, z; };
    std::vector<Entry> entries_;
    detail::Head head_{};
    bool stale_ = false;
};
}  // namespace vhplaces
