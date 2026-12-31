// VINCO: the longer place lists of the garages (10 spots), and the way back to the game's own. No access to the game: menu.cpp hands in
// the guarded reads and writes of its memory, tests/garagelotstest.cpp a table of its own.
//
// The game keeps {pointer to the list, counts} for each property. A longer list is our memory, and the game points at it while the
// player is away from the garage. It has to be the game's own again before a save is loaded (three crashes, 2026-12-17/18), and
// when the menu goes: the next menu finds a list that is long enough, keeps no record of it, and so cannot put the game's own back.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "garage_items.h"

namespace vhgarage {

struct LotsMemory {
    bool (*read)(uint64_t address, void* out, std::size_t bytes);
    bool (*write)(uint64_t address, const void* data, std::size_t bytes);
    void* (*room)(std::size_t bytes);  // memory that is never given back: scripts of the game may hold the list
};

struct LotsPatch {
    uint64_t header = 0, oldList = 0, newList = 0;
    uint32_t oldCounts = 0, newCounts = 0;
    float x = 0.f, y = 0.f;
    bool active = false;
};

inline bool lotsPointer(uint64_t v) { return v >= 0x10000ull && v <= 0x00007FFFFFFEFFFFull; }  // as vhwallet::plausiblePointer

// Reads the place list whose {pointer, counts} stand at `header`.
inline bool readLots(const LotsMemory& m, uint64_t header, uint64_t& list, uint32_t& counts, std::vector<Lot>& lots) {
    lots.clear();
    if (!m.read(header, &list, 8) || !m.read(header + 8, &counts, 4)) return false;
    const uint32_t n = counts & 0xFFFF;
    if (!n || n > 64 || !lotsPointer(list)) return false;
    lots.resize(n);
    return m.read(list, lots.data(), n * sizeof(Lot));
}

// Puts the longer or the game's own list in place. The count is never larger than the list that is there. A header that holds neither
// of the two lists any more is the game's business (it built the table anew) and is left alone.
inline void useLots(const LotsMemory& m, LotsPatch& p, bool longer) {
    uint64_t now = 0;
    if (p.active == longer || !m.read(p.header, &now, 8) || now != (longer ? p.oldList : p.newList)) return;
    if (longer) {
        if (!m.write(p.header, &p.newList, 8)) return;
        if (!m.write(p.header + 8, &p.newCounts, 4)) {
            m.write(p.header, &p.oldList, 8);
            return;
        }
    } else {
        m.write(p.header + 8, &p.oldCounts, 4);
        m.write(p.header, &p.oldList, 8);
    }
    p.active = longer;
}

// The game's own lists everywhere, and no record left: the switch went off, Labs is locked, the garages are read anew, the menu goes.
inline void restoreLots(const LotsMemory& m, std::vector<LotsPatch>& patches) {
    for (LotsPatch& p : patches) useLots(m, p, false);
    patches.clear();
}

// The game's own lists while a save may be loaded; the records stay, so that the longer ones come back by distance. True: one was in use.
inline bool holdLotsBack(const LotsMemory& m, std::vector<LotsPatch>& patches) {
    bool any = false;
    for (LotsPatch& p : patches) any = any || p.active, useLots(m, p, false);
    return any;
}

// A record for the list at `header` when a garage with `spots` spots needs a longer one. `had`: parking spots of the list that is there;
// `has`: of the one that will be there. False: there is no list to read at that place.
inline bool prepareLots(const LotsMemory& m, uint64_t header, int spots, std::vector<LotsPatch>& patches, int* had, int* has) {
    uint64_t list = 0;
    uint32_t counts = 0;
    std::vector<Lot> lots;
    *had = *has = 0;
    if (!readLots(m, header, list, counts, lots)) return false;
    *had = *has = parkingLots(lots);
    const std::vector<Lot> longer = spots > 0 ? extendLots(lots, spots) : lots;
    if (longer.size() == lots.size()) return true;  // long enough as it is
    const std::size_t bytes = longer.size() * sizeof(Lot);
    void* const memory = m.room(bytes);
    if (!memory) return true;
    memcpy(memory, longer.data(), bytes);
    const uint32_t size = static_cast<uint32_t>(longer.size());
    LotsPatch p;
    p.header = header;
    p.oldList = list;
    p.newList = reinterpret_cast<uintptr_t>(memory);
    p.oldCounts = counts;
    p.newCounts = size | size << 16;
    p.x = longer[lots.size()].x;
    p.y = longer[lots.size()].y;
    patches.push_back(p);
    *has = parkingLots(longer);
    return true;
}

}  // namespace vhgarage
