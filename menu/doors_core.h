// The game's own list of real doors (house doors, gates, garage doors), read only. Build 1.0.2.1. Tested by tests/doorstest.cpp.
//   table    image +0x7C22880: u32 groups (a power of two); +0x7C22888: the groups, 0x110 bytes each: 16 marks (0x80 = empty),
//            then 16 pairs (id, record)
//   record   +0x10 the id again (the check that this is the table), +0x2C the object's handle, +0x34 flags, +0xEA how far open
//   objects  image +0xABBE2E8: items, u32 size of one, u32 how many; +40 one u32 for each, +48 a mask of the bits that say "in use"
// Read(address, &value) -> bool has to survive a bad address. The value may be a number or a whole block (a plain struct).
// Who found the table: CREDITS.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace vhdoors {
constexpr uint64_t kTable = 0x7C22880, kObjects = 0xABBE2E8;
constexpr uint32_t kLocked = 1u, kHasLock = 0x01000000u, kNotThere = 0x1FFFF;
struct Door {
    uint64_t id = 0;
    uint32_t flags = 0;
    bool ours = false;  // a mod changed its lock before: one that we locked looks like one that never opens
    float x = 0.f, y = 0.f, z = 0.f, open = 0.f, away = 0.f;
    bool locked() const { return (flags & kLocked) != 0; }
    bool fixed() const { return !ours && flags == (kHasLock | kLocked); }  // both and nothing else: the game never opens it by itself
    bool lockable() const { return ours || ((flags & kHasLock) != 0 && !fixed()); }
};

inline float half(uint16_t h) {  // a float of 16 bits; infinity and "no number" become 0
    const int size = h >> 10 & 31, rest = h & 1023;
    const float value = size == 31 ? 0.f : size ? std::ldexp(static_cast<float>(1024 + rest), size - 25) : std::ldexp(static_cast<float>(rest), -24);
    return h & 0x8000 ? -value : value;
}

namespace detail {
struct Head { uint32_t groups, gap; uint64_t first; };
struct Group { uint8_t mark[16]; struct { uint64_t id, record; } slot[16]; };
struct Block { uint8_t bytes[0xEC]; };  // the front of a record
struct Pool { uint8_t bytes[52]; };
struct Place { float x, y, z; };
static_assert(sizeof(Head) == 16 && sizeof(Group) == 0x110 && sizeof(Block) == 0xEC && sizeof(Pool) == 52);
template <class T, class B>
T piece(const B& block, std::size_t at) {
    T v;
    std::memcpy(&v, block.bytes + at, sizeof v);
    return v;
}

// From the handle of a door's object to the place where it stands.
template <class Read>
class Objects {
public:
    Objects(const Read& rd, uint64_t image) : rd_(rd) {
        uint64_t at = 0;
        Pool pool{};
        if (!rd(image + kObjects, at) || !rd(at, pool)) return;
        items_ = piece<uint64_t>(pool, 0), size_ = piece<uint32_t>(pool, 8), count_ = piece<uint32_t>(pool, 12);
        words_ = piece<uint64_t>(pool, 40), mask_ = piece<uint32_t>(pool, 48);
        if (size_ < 0x40 || size_ > 0x2000 || count_ > 131072) count_ = 0;
    }
    bool placeOf(uint32_t handle, Place& out) const {
        const uint32_t number = handle & kNotThere;
        uint32_t word = 0;
        uint64_t body = 0;
        return handle != kNotThere && number < count_ && rd_(words_ + number * 4ull, word) && (word & 0x7FE0000u) == (handle & 0xFFFE0000u) &&
               (word & mask_) == mask_ && rd_(items_ + static_cast<uint64_t>(number) * size_ + 0x38, body) && rd_(body + 0x90, out) &&
               std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
    }

private:
    const Read& rd_;
    uint64_t items_ = 0, words_ = 0;
    uint32_t size_ = 0, count_ = 0, mask_ = 0;
};
}  // namespace detail

// The doors that stand in the world within r metres, nearest first, behind what `out` holds already. False: this is not the game's table
// (another build), and nothing is added. The table says so itself: a record repeats the id it is listed under.
template <class Read>
bool around(uint64_t image, Read rd, float x, float y, float z, float r, std::vector<Door>* out) {
    using namespace detail;
    Head head{};
    if (!rd(image + kTable, head) || head.groups < 1 || head.groups > 4096 || (head.groups & (head.groups - 1)) != 0) return false;
    const Objects<Read> objects(rd, image);
    const std::size_t before = out->size();
    int right = 0, wrong = 0;
    for (uint32_t g = 0; g < head.groups && (right > 0 || wrong <= 64); ++g) {  // 64 wrong ones and none right: no need to go on
        Group group{};
        if (!rd(head.first + g * uint64_t{sizeof(Group)}, group)) {
            wrong += 16;
            continue;
        }
        for (int s = 0; s < 16; ++s) {
            if (group.mark[s] & 0x80) continue;
            const auto& slot = group.slot[s];
            Block record{};
            if (!rd(slot.record, record) || piece<uint64_t>(record, 0x10) != slot.id) {
                ++wrong;
                continue;
            }
            ++right;
            Place at{};
            if (!objects.placeOf(piece<uint32_t>(record, 0x2C), at)) continue;
            const float away = std::hypot(at.x - x, at.y - y, at.z - z);
            if (!(away <= r)) continue;
            Door d;
            d.id = slot.id, d.flags = piece<uint32_t>(record, 0x34);
            d.x = at.x, d.y = at.y, d.z = at.z, d.away = away;
            d.open = half(piece<uint16_t>(record, 0xEA));
            out->push_back(d);
        }
    }
    const auto first = out->begin() + static_cast<std::ptrdiff_t>(before);
    if (right == 0 || (wrong > 8 && wrong > right)) return out->erase(first, out->end()), false;
    std::sort(first, out->end(), [](const Door& a, const Door& b) { return a.away < b.away; });
    return true;
}
}  // namespace vhdoors
