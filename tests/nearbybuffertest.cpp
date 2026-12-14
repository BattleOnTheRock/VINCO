// Nearby-native buffer decoding (no game needed). Uses CHECK, not assert: the
// suite is built in Release, where assert() compiles to nothing (0.3.4 bug).
#include "../menu/nearby_entity_buffer.h"

#include <array>
#include <iostream>
#include <string>

namespace {
int g_failures = 0;
int g_checks = 0;
#define CHECK(cond)                                                                        \
    do {                                                                                   \
        ++g_checks;                                                                        \
        if (!(cond)) {                                                                     \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond << '\n';     \
            ++g_failures;                                                                  \
        }                                                                                  \
    } while (0)

using namespace vhdiscovery;
constexpr std::size_t kCap = 8;
constexpr std::size_t kCells = 2 + kCap * 2;
using Cells = std::array<std::uint64_t, kCells + 8>;  // + slack past the offered region

Cells zeroBuffer() {
    Cells c{};
    c[0] = kCap;
    return c;
}
Cells canaryBuffer(bool header1Canary) {
    Cells c;
    c.fill(kCanary);
    c[0] = kCap;
    if (!header1Canary) c[1] = 0;
    return c;
}
void put(Cells& c, std::size_t cell, std::uint64_t a, std::uint64_t b) { c[cell] = a; c[cell + 1] = b; }

void legacyParser() {
    Cells cells = zeroBuffer();
    put(cells, 2, 0x1111, 0xAAAA);
    put(cells, 4, 0x2222, 0xBBBB);
    put(cells, 6, 0x1111, 0xAAAA);  // duplicate
    const auto parsed = parseNearbyEntityCells(cells.data(), kCells);
    CHECK(parsed.size() == 2);
    CHECK((parsed[0] == Entity{0x1111, 0xAAAA}));
    CHECK((parsed[1] == Entity{0x2222, 0xBBBB}));
    CHECK(parseNearbyEntityCells(nullptr, kCells).empty());
    CHECK(parseNearbyEntityCells(cells.data(), 3).empty());
    cells[0] = 1;
    const auto limited = parseNearbyEntityCells(cells.data(), kCells);
    CHECK(limited.size() == 1 && limited[0].a == 0x1111);
}

void emptyNativeBuffer() {
    Cells before = zeroBuffer(), after = before;  // native wrote nothing
    const auto stats = analyzeWrites(before.data(), after.data(), kCells, kCells);
    CHECK(stats.changedCells == 0 && !stats.header0Changed && stats.firstChanged == SIZE_MAX);
    DecodeResult r;
    decodeNearby(after.data(), kCells, kLayoutH2S2, kCap, stats.header0Changed, r);
    CHECK(r.entities.empty());
    CHECK(r.nullSlots == kCap && r.slotsExamined == kCap && !r.countFromHeader);
}

void onlyPlayerAndSeveralNpcs() {
    Cells before = zeroBuffer(), after = before;
    put(after, 2, 0xA0, 0x1);  // the player, if the native returns it
    DecodeResult r;
    decodeNearby(after.data(), kCells, kLayoutH2S2, kCap, false, r);
    CHECK(r.entities.size() == 1 && (r.entities[0] == Entity{0xA0, 0x1}));

    put(after, 4, 0xB0, 0x2);
    put(after, 6, 0xC0, 0x3);
    put(after, 8, 0xD0, 0x4);
    decodeNearby(after.data(), kCells, kLayoutH2S2, kCap, false, r);
    CHECK(r.entities.size() == 4 && r.duplicates == 0);
}

void duplicatesAndInvalidRefs() {
    Cells c = zeroBuffer();
    put(c, 2, 0x10, 0x20);
    put(c, 4, 0, 0);          // null reference between entries
    put(c, 6, 0x10, 0x20);    // duplicate
    put(c, 8, 0x30, 0x40);
    DecodeResult r;
    decodeNearby(c.data(), kCells, kLayoutH2S2, kCap, false, r);
    CHECK(r.entities.size() == 2 && r.duplicates == 1 && r.nullSlots == kCap - 3);
}

void headerCounts() {
    Cells before = zeroBuffer(), after = before;
    put(after, 2, 0x10, 0x20);
    put(after, 4, 0x30, 0x40);
    put(after, 6, 0x50, 0x60);  // stale entry beyond the written count
    after[0] = 2;               // native rewrote cell 0 as its count
    const auto stats = analyzeWrites(before.data(), after.data(), kCells, kCells);
    CHECK(stats.header0Changed && stats.header0 == 2);
    DecodeResult r;
    decodeNearby(after.data(), kCells, kLayoutH2S2, kCap, stats.header0Changed, r);
    CHECK(r.countFromHeader && r.reportedCount == 2 && r.entities.size() == 2 && !r.countClamped);

    after[0] = 1000;  // larger than the capacity: clamp and flag, never read past it
    decodeNearby(after.data(), kCells, kLayoutH2S2, kCap, true, r);
    CHECK(r.countClamped && r.reportedCount == kCap && r.entities.size() == 3);

    after[0] = 0;  // native says zero: stale cells must be ignored
    decodeNearby(after.data(), kCells, kLayoutH2S2, kCap, true, r);
    CHECK(r.entities.empty() && r.reportedCount == 0);

    // Header cell 1 differences are reported, not interpreted.
    Cells h1 = before;
    h1[1] = 7;
    const auto s1 = analyzeWrites(before.data(), h1.data(), kCells, kCells);
    CHECK(s1.header1Changed && s1.header1 == 7 && !s1.header0Changed && s1.changedCells == 1);
}

void truncatedBuffers() {
    Cells c = zeroBuffer();
    put(c, 2, 0x10, 0x20);
    put(c, 4, 0x30, 0x40);
    DecodeResult r;
    decodeNearby(c.data(), 5, kLayoutH2S2, kCap, false, r);  // room for one entry only
    CHECK(r.truncated && r.slotsExamined == 1 && r.entities.size() == 1);
    decodeNearby(c.data(), 2, kLayoutH2S2, kCap, false, r);  // header only
    CHECK(r.truncated && r.entities.empty());
    decodeNearby(nullptr, kCells, kLayoutH2S2, kCap, false, r);
    CHECK(r.entities.empty() && !r.truncated);
}

void canaryAndLayouts() {
    // The native writes GTA V style (one header cell): entries at cells 1-2, 3-4.
    Cells before = canaryBuffer(true), after = before;
    put(after, 1, 0x10, 0x20);
    put(after, 3, 0x30, 0x40);
    DecodeResult h1, h2;
    decodeNearby(after.data(), kCells, kLayoutH1S2, kCap, false, h1);
    CHECK(h1.entities.size() == 2 && (h1.entities[0] == Entity{0x10, 0x20}) && (h1.entities[1] == Entity{0x30, 0x40}));
    CHECK(h1.unwrittenSlots == kCap - 2 && h1.partialSlots == 0);
    // Read with the 0.3.4 layout the same buffer yields shifted pairs and a half-written slot.
    decodeNearby(after.data(), kCells, kLayoutH2S2, kCap, false, h2);
    CHECK(h2.entities.size() == 1 && (h2.entities[0] == Entity{0x20, 0x30}));
    CHECK(h2.partialSlots == 1);

    // Unwritten canary slots never become entities.
    Cells untouched = canaryBuffer(false);
    decodeNearby(untouched.data(), kCells, kLayoutH2S2, kCap, false, h2);
    CHECK(h2.entities.empty() && h2.unwrittenSlots == kCap);
}

void writesPastCapacity() {
    Cells before = zeroBuffer(), after = before;
    put(after, 2, 0x10, 0x20);
    after[kCells + 1] = 0xDEAD;  // beyond header + capacity entries
    const auto stats = analyzeWrites(before.data(), after.data(), before.size(), kCells);
    CHECK(stats.changedCells == 3 && stats.changedBeyondExpected == 1 && stats.lastChanged == kCells + 1);
    CHECK(stats.firstChanged == 2);
}

void layoutLookup() {
    CHECK(layoutByIndex(0).headerCells == 2 && layoutByIndex(1).headerCells == 1);
    CHECK(layoutByIndex(7).headerCells == 2);  // unknown index falls back to the 0.3.4 default
}
}  // namespace

// Cell 0 holds the address of the game's own list (log of build 1794606036).
void indirectResult() {
    CHECK(looksLikeUserPointer(0x0000000284110010ull));
    CHECK(looksLikeUserPointer(0x0000000284110238ull));
    CHECK(!looksLikeUserPointer(48));                       // a count
    CHECK(!looksLikeUserPointer(kCanary));                  // non-canonical
    CHECK(!looksLikeUserPointer(0xFFFF800000001000ull));    // kernel half
    CHECK(!looksLikeUserPointer(0x0000000284110013ull));    // unaligned

    Cells before = zeroBuffer(), after = before;
    after[0] = 0x0000000284110010ull;
    BufferWriteStats s = analyzeWrites(before.data(), after.data(), kCells, kCells);
    CHECK(isIndirectResult(s));
    after[0] = 5;  // a real count is not an address
    CHECK(!isIndirectResult(analyzeWrites(before.data(), after.data(), kCells, kCells)));
    after[0] = 0x0000000284110010ull;
    after[3] = 7;  // entries written too: a direct result
    CHECK(!isIndirectResult(analyzeWrites(before.data(), after.data(), kCells, kCells)));

    // Copied list, three shapes.
    std::array<std::uint64_t, kIndirectMaxBytes / 8> list{};
    CHECK(list.size() == 69);
    list[0] = 2;  // count, entries from cell 1
    list[1] = 0x11; list[2] = 0x12; list[3] = 0x21; list[4] = 0x22; list[5] = 0x31; list[6] = 0x32;
    DecodeResult r;
    decodeIndirectVariant(list.data(), list.size(), 0, r);
    CHECK(r.entities.size() == 2 && r.entities[0] == (Entity{0x11, 0x12}) && r.entities[1] == (Entity{0x21, 0x22}));
    CHECK(r.countFromHeader && !r.countClamped);
    decodeIndirectVariant(list.data(), list.size(), 1, r);  // count, entries from cell 2: misaligned pairs
    CHECK(r.entities.size() == 2 && r.entities[0] == (Entity{0x12, 0x21}));
    decodeIndirectVariant(list.data(), list.size(), 2, r);  // no header: every pair, count cell included
    CHECK(r.entities.size() == 4 && r.entities[0] == (Entity{2, 0x11}) && !r.countFromHeader);
    list[0] = 0x0000000284110000ull;  // "count" is an address: clamped, all 34 slots examined
    decodeIndirectVariant(list.data(), list.size(), 0, r);
    CHECK(r.countClamped && r.slotsExamined == 34);
    decodeIndirectVariant(list.data(), 1, 2, r);  // too short for one entry
    CHECK(r.entities.empty());
    CHECK(std::string(indirectVariantName(-1)) == "none" && &indirectLayout(2) == &kLayoutH0S2);
}

int main() {
    indirectResult();
    legacyParser();
    emptyNativeBuffer();
    onlyPlayerAndSeveralNpcs();
    duplicatesAndInvalidRefs();
    headerCounts();
    truncatedBuffers();
    canaryAndLayouts();
    writesPastCapacity();
    layoutLookup();
    if (g_failures) {
        std::cerr << "nearbybuffertest FAILED: " << g_failures << " of " << g_checks << " checks\n";
        return 1;
    }
    std::cout << "nearbybuffertest PASS (" << g_checks << " checks): empty buffer, player only, several NPCs, "
                 "duplicates, null refs, header counts (written/clamped/zero), header 1, truncation, canary, "
                 "H1/H2 layouts, writes past capacity, indirect list address\n";
    return 0;
}
