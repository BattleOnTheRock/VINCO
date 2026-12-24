// The made-up game of sample_goods.h as real memory of this process, for a whole menu that reads it through its hook table:
//     vinco::sample::Game game;  vinco::sample::Image image;  if (image.put(game)) table.gameBase = image.base, table.gameSize = image.size;
// Only the pages with something in them are there; whatever else the menu looks for differs, and stays off as in an unknown game.
// The game's own way to a text works: at its places the first bytes of the menu's table lie, and a call ends in here (support/stand_in.h).
#pragma once
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

#include "sample_goods.h"
#include "support/stand_in.h"

namespace vinco::sample {

class Image {
public:
    static constexpr uint32_t size = 0xB06D000;  // as the game's
    uint8_t* base = nullptr;

    Image() = default;
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;
    ~Image() {
        if (base) vtest::nobodyIn(base, size), VirtualFree(base, 0, MEM_RELEASE);
        if (heap_) VirtualFree(heap_, 0, MEM_RELEASE);
        if (words() == &texts_) words() = nullptr;
    }

    bool put(Game& game) {  // once; false: no memory
        base = static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_RESERVE, PAGE_NOACCESS));
        heap_ = static_cast<uint8_t*>(VirtualAlloc(nullptr, kHeapBytes, MEM_RESERVE, PAGE_NOACCESS));
        if (!base || !heap_) return false;
        game.image = reinterpret_cast<uint64_t>(base), game.heapAt = reinterpret_cast<uint64_t>(heap_);
        game.use();
        for (const auto& [address, bytes] : game.blocks()) {
            uint8_t* const at = reinterpret_cast<uint8_t*>(address);
            const bool inside = (at >= base && at + bytes.size() <= base + size) || (at >= heap_ && at + bytes.size() <= heap_ + kHeapBytes);
            if (bytes.empty()) continue;
            if (!inside || !VirtualAlloc(at, bytes.size(), MEM_COMMIT, PAGE_READWRITE)) return false;
            std::memcpy(at, bytes.data(), bytes.size());
        }
        const uint64_t player = 1;  // there is one: the menu takes the game for a running one, not for its start screen. sample_people.h gives him a body
        if (!data(0xAB56E38, &player, 8)) return false;
        texts_ = game.words, words() = &texts_;
        return putTexts();
    }
    template <class F>
    bool standIn(uint32_t id, F* function) { return vtest::standIn(base, id, function); }  // whom the menu reaches there; the row says where
    bool firstBytes(uint32_t id) { return vtest::putFirstBytes(base, id) != nullptr; }     // for a place that is only looked at
    // Any vehicle leads to one object and its component, by the two functions of the game the menu goes through; GOODS is the number that
    // stands in the component (0: none).
    bool vehicle(uint32_t goods) {
        std::memcpy(object_ + 0x9C, &kNumber, 4), std::memcpy(component_ + 0x2E0, &goods, 4);
        car() = this;
        return standIn(0x0D35050, &objectOf) && standIn(0x4E68150, &componentOf);
    }
    bool data(uint32_t rva, const void* bytes, std::size_t count) {
        if (!VirtualAlloc(base + rva, count, MEM_COMMIT, PAGE_READWRITE)) return false;
        return std::memcpy(base + rva, bytes, count) != nullptr;
    }

private:
    static constexpr std::size_t kHeapBytes = 0x40000000;  // only asked for: the lists of a real game (sample_lists.h) take a tenth of it
    using Words = decltype(Game::words);
    uint8_t* heap_ = nullptr;
    alignas(16) uint8_t object_[0x100] = {}, component_[0x320] = {};
    Words texts_;
    static Words*& words() {
        static Words* w = nullptr;
        return w;
    }
    static const char* textOf(const uint64_t*, uint32_t hash, uint8_t) {
        const Words* const all = words();
        const auto it = all ? all->find(hash) : Words::const_iterator{};
        return all && it != all->end() ? it->second.c_str() : nullptr;
    }
    static constexpr uint32_t kNumber = 0x40007;  // the object's, of the kind that has such a component
    static Image*& car() {
        static Image* i = nullptr;
        return i;
    }
    static uint64_t objectOf(const void*) { return reinterpret_cast<uint64_t>(car()->object_); }
    static uint64_t componentOf(uint32_t number) { return number == kNumber ? reinterpret_cast<uint64_t>(car()->component_) : 0; }
    static void lock(void*) {}  // taking it and giving it back: nobody else is there
    bool putTexts() {
        return VirtualAlloc(base + 0xAB444B8, 64, MEM_COMMIT, PAGE_READWRITE) && standIn(0x0004B40, &lock) && standIn(0x4D9DAB0, &lock) && standIn(0x375D280, &textOf);
    }
};

}  // namespace vinco::sample
