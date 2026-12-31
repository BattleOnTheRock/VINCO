// The kinds of the game's own map symbols, read only: a table of names (as hashes) with one bit each. Build 1.0.2.1.
//   image +0x74F8B28: pointer to it; +0x10 u32 groups (a power of two), +0x18 the groups, 0x90 bytes each: 16 marks (0x80 = empty), then 16 of
//   {u32 name, u16 bit, u16 -}; +0x20 the bits as u32 words, +0x28 u16 how many words
// Read out of the function behind _SET_BLIP_CATEGORY_FLAG_BY_KEY, which sets one bit by its name and does nothing for a name it does not know.
// Which name is which kind, and whether a set bit shows or hides, is not known yet: the row of the test version finds out.
// Read(address, &value) -> bool has to survive a bad address. Tested by tests/placestest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace vhblipkinds {
constexpr uint64_t kPointer = 0x74F8B28;
struct Kind { uint32_t name = 0; int bit = 0; bool set = false; };

template <class Read>
std::vector<Kind> kinds(uint64_t image, Read rd) {  // sorted by bit; empty: this is not the table (another build)
    struct Head { uint8_t other[0x10]; uint32_t groups, gap; uint64_t first, bits; uint16_t words, gap2[3]; } head{};
    struct Slot { uint32_t name; uint16_t bit, gap; };
    struct Group { uint8_t mark[16]; Slot slot[16]; } group{};
    static_assert(sizeof(Head) == 0x30 && sizeof(Group) == 0x90);
    uint64_t at = 0;
    std::vector<Kind> out;
    if (!rd(image + kPointer, at) || !at || !rd(at, head) || head.groups < 1 || head.groups > 64 || (head.groups & (head.groups - 1)) || head.words < 1 || head.words > 64) return out;
    for (uint32_t g = 0; g < head.groups; ++g) {
        if (!rd(head.first + g * uint64_t{sizeof(Group)}, group)) return {};
        for (int s = 0; s < 16; ++s) {
            if (group.mark[s] & 0x80) continue;
            const Slot& k = group.slot[s];
            uint32_t word = 0;
            if ((k.name & 0x7F) != group.mark[s] || k.bit >= head.words * 32 || !rd(head.bits + k.bit / 32 * 4ull, word)) return {};
            out.push_back({k.name, k.bit, (word >> (k.bit % 32) & 1u) != 0});
        }
    }
    std::sort(out.begin(), out.end(), [](const Kind& a, const Kind& b) { return a.bit < b.bit; });
    return out;
}
}  // namespace vhblipkinds
