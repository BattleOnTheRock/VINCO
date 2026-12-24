#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "../sdk/vinco/values.h"

namespace vhdiscovery {

// Output buffer of GET_PED_NEARBY_PEDS / GET_PED_NEARBY_VEHICLES.
//
// NOTHING about this layout is verified against GTA VI build 1794606036 yet
// (discovery audit of 0.3.5, local notes). The original 0.3.4 assumption is kept as the
// default ("H2/S2": two header cells, cell 0 = capacity in, 16-byte Entity
// references from cell 2). An alternative ("H1/S2": GTA V style, one header cell,
// entries from cell 1) can be selected after the in-game layout probe proves it.
// All decoding is bounded by the caller's cell count; nothing here dereferences
// game memory.
constexpr std::size_t kNearbyHeaderCells = 2;

// Value written into cells that the native is not expected to touch, so the
// scanner can tell "the native wrote a zero" from "the native wrote nothing".
// Chosen to be implausible both as a pointer (non-canonical on x64) and as a
// count.
constexpr std::uint64_t kCanary = 0xC0DEC0DEA5A5A5A5ull;

struct NearbyLayout {
    std::size_t headerCells;  // cells before the first entry
    std::size_t strideCells;  // cells per entry (2 = 16-byte Entity)
    const char* name;
};
constexpr NearbyLayout kLayoutH2S2{2, 2, "H2/S2 (0.3.4 default)"};
constexpr NearbyLayout kLayoutH1S2{1, 2, "H1/S2 (GTA V style)"};

inline const NearbyLayout& layoutByIndex(int index) { return index == 1 ? kLayoutH1S2 : kLayoutH2S2; }

// What the native did to the buffer, from a before/after comparison.
struct BufferWriteStats {
    std::size_t changedCells = 0;          // cells that differ from the pre-call image
    std::size_t firstChanged = SIZE_MAX;   // SIZE_MAX = none
    std::size_t lastChanged = SIZE_MAX;
    std::size_t changedBeyondExpected = 0; // changed cells past header + capacity entries
    std::uint64_t header0 = 0, header1 = 0;
    bool header0Changed = false, header1Changed = false;
};

inline BufferWriteStats analyzeWrites(const std::uint64_t* before, const std::uint64_t* after, std::size_t cellCount,
                                      std::size_t expectedEndCell) {
    BufferWriteStats s;
    if (!before || !after || cellCount == 0) return s;
    s.header0 = after[0];
    s.header0Changed = before[0] != after[0];
    if (cellCount > 1) {
        s.header1 = after[1];
        s.header1Changed = before[1] != after[1];
    }
    for (std::size_t i = 0; i < cellCount; ++i) {
        if (before[i] == after[i]) continue;
        ++s.changedCells;
        if (s.firstChanged == SIZE_MAX) s.firstChanged = i;
        s.lastChanged = i;
        if (i >= expectedEndCell) ++s.changedBeyondExpected;
    }
    return s;
}

struct DecodeResult {
    std::vector<Entity> entities;     // unique, non-null, fully written entries
    std::size_t slotsExamined = 0;    // entry slots looked at
    std::size_t nullSlots = 0;        // entry is all zero
    std::size_t unwrittenSlots = 0;   // entry still holds the canary in both cells
    std::size_t partialSlots = 0;     // one cell canary, the other not: stride/offset mismatch
    std::size_t duplicates = 0;       // same reference twice in one buffer
    std::size_t reportedCount = 0;    // count used to bound the walk
    bool countFromHeader = false;     // header 0 was rewritten by the native and used as count
    bool countClamped = false;        // header count larger than capacity (an error)
    bool truncated = false;           // buffer shorter than header + capacity entries
};

// Decodes `capacity` entry slots of `layout` from `cells`. When `headerWasWritten`
// is true, cell 0 is taken as the native's reported count (clamped to capacity and
// flagged when it is larger). Otherwise every slot up to capacity is examined and
// empty/unwritten slots are skipped. Reuses `out.entities` capacity.
inline void decodeNearby(const std::uint64_t* cells, std::size_t cellCount, const NearbyLayout& layout,
                         std::size_t capacity, bool headerWasWritten, DecodeResult& out) {
    out.entities.clear();
    out.slotsExamined = out.nullSlots = out.unwrittenSlots = out.partialSlots = out.duplicates = 0;
    out.reportedCount = 0;
    out.countFromHeader = out.countClamped = out.truncated = false;
    if (!cells || layout.strideCells != 2 || cellCount <= layout.headerCells) {
        out.truncated = cells != nullptr && cellCount <= layout.headerCells;
        return;
    }

    const std::size_t fit = (cellCount - layout.headerCells) / layout.strideCells;
    std::size_t slots = capacity;
    if (fit < slots) {
        slots = fit;
        out.truncated = true;
    }
    if (headerWasWritten && layout.headerCells >= 1) {
        out.countFromHeader = true;
        const std::uint64_t reported = cells[0];
        if (reported > slots) {
            out.countClamped = true;
        } else {
            slots = static_cast<std::size_t>(reported);
        }
    }
    out.reportedCount = slots;

    for (std::size_t index = 0; index < slots; ++index) {
        const std::size_t offset = layout.headerCells + index * layout.strideCells;
        ++out.slotsExamined;
        const std::uint64_t a = cells[offset], b = cells[offset + 1];
        const bool canaryA = a == kCanary, canaryB = b == kCanary;
        if (canaryA && canaryB) { ++out.unwrittenSlots; continue; }
        if (canaryA != canaryB) { ++out.partialSlots; continue; }
        const Entity entity{a, b};
        if (!entity.valid()) { ++out.nullSlots; continue; }
        bool duplicate = false;
        for (const Entity& previous : out.entities) {
            if (previous == entity) { duplicate = true; break; }
        }
        if (duplicate) { ++out.duplicates; continue; }
        out.entities.push_back(entity);
    }
}

// Indirect result (seen in VINCO_Discovery.log, build 1794606036): the native leaves our
// entry slots alone and writes into cell 0 a value that looks like the address of the game's own
// result list (0x...010, 0x...238, 0x...460: +0x228 per call, restarting every frame). The menu
// copies at most kIndirectMaxBytes from that address with VirtualQuery + ReadProcessMemory (no raw
// dereference) and decodes the copy with the variants below. Which variant is right is NOT known:
// the menu picks the one whose references DOES_ENTITY_EXIST confirms, and every reference still
// goes through the normal validation. Nothing here touches game memory.
constexpr std::size_t kIndirectMaxBytes = 0x228;  // distance between two consecutive result lists
constexpr NearbyLayout kLayoutH0S2{0, 2, "H0/S2 (no header)"};
constexpr int kIndirectVariants = 3;

inline const NearbyLayout& indirectLayout(int variant) {
    return variant == 0 ? kLayoutH1S2 : variant == 1 ? kLayoutH2S2 : kLayoutH0S2;
}
inline const char* indirectVariantName(int variant) {
    switch (variant) {
        case 0: return "H1/S2 count@0";
        case 1: return "H2/S2 count@0";
        case 2: return "H0/S2 no count";
        default: return "none";
    }
}

// x64 user-mode address, 8-byte aligned, above the first 64 KB (never mapped on Windows).
inline bool looksLikeUserPointer(std::uint64_t v) {
    return v >= 0x10000ull && v <= 0x00007FFFFFFEFFFFull && (v & 7) == 0;
}

// Only cell 0 changed, and to something that looks like an address (not a count).
inline bool isIndirectResult(const BufferWriteStats& s) {
    return s.header0Changed && s.changedCells == 1 && s.lastChanged == 0 && looksLikeUserPointer(s.header0);
}

// Decodes a copied result list with one variant; all slots that fit the copy are examined.
inline void decodeIndirectVariant(const std::uint64_t* cells, std::size_t cellCount, int variant, DecodeResult& out) {
    const NearbyLayout& layout = indirectLayout(variant);
    const std::size_t capacity = cellCount > layout.headerCells ? (cellCount - layout.headerCells) / 2 : 0;
    decodeNearby(cells, cellCount, layout, capacity, variant < 2, out);
}

// 0.3.4 API, kept for compatibility: H2/S2 layout, cell 0 is the bound.
inline std::vector<Entity> parseNearbyEntityCells(const std::uint64_t* cells, std::size_t cellCount) {
    DecodeResult result;
    const std::size_t capacity = cells && cellCount > kNearbyHeaderCells ? (cellCount - kNearbyHeaderCells) / 2 : 0;
    decodeNearby(cells, cellCount, kLayoutH2S2, capacity, true, result);  // a too-large count clamps, as in 0.3.4
    return result.entities;
}

} // namespace vhdiscovery
