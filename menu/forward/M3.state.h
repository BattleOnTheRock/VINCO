// What game_state.inc works out of the game's memory: which part of the display is up, what covers the world, a vehicle's mass, a number the
// game reads from us, a page of memory near the game. Nothing of the menu in here: tests/screentest.cpp gives it made-up memory. All of it may run on any thread.
// The places hold for build 1.0.2.1; the menu asks vhgs::ready() first.
//
// `copy(address, out, bytes) -> bool` has to survive a bad address (vinco::image::copyOut in the menu).
#pragma once
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "../game_parts.h"

namespace vhstate {

// ---- Places: distances from the start of the game's image -------------------------------------------------------------------------------
constexpr uint32_t kUiFrontend = 0x09848C01, kUserPause = 0x0ABBE2E0, kMenuPause = 0x0ABBE2E1, kSysPause = 0x07446278,
                   kExtraPause = 0x07453ED0, kModalMgr = 0x09E24DF8, kLocalPlayer = 0x0AB56E38, kHudMgr = 0x0999ABD8,
                   kHudStdStateVfn = 0x04DF8430;

// ---- A part of the game's own display -------------------------------------------------------------------------------------------------
// 1 it is up, 0 it is not, -1 cannot tell. The manager keeps a list of pairs (hash, part). The game sorts it, but the list is looked through
// whole, piece by piece: with a few hundred entries that is as quick, and it holds while an entry is being put in.
struct PartEntry { uint32_t hash, more; uint64_t part; };
// SEE(entry) -> false ends it. False: there is no list, or it could not be read to its end.
template <class Copy, class See>
bool eachPart(const Copy& copy, uint64_t image, See&& see) {
    struct List { uint64_t entries; uint16_t count, room; uint32_t more; };
    static_assert(sizeof(List) == 16 && sizeof(PartEntry) == 16);
    constexpr uint32_t kMost = 4096, kPiece = 64;
    uint64_t manager = 0;
    List list{};
    if (!copy(image + kHudMgr, &manager, sizeof manager) || !copy(manager + 0x20, &list, sizeof list)) return false;
    if (list.count < 1 || list.count > kMost) return false;
    for (uint32_t from = 0; from < list.count; from += kPiece) {
        PartEntry piece[kPiece];
        const uint32_t n = std::min(kPiece, list.count - from);
        if (!copy(list.entries + from * sizeof(PartEntry), piece, n * sizeof(PartEntry))) return false;
        for (uint32_t i = 0; i < n; ++i) if (!see(piece[i])) return true;
    }
    return true;
}
template <class Copy>
int partState(const Copy& copy, uint64_t image, uint64_t at) {  // of one part: 1, 0 or -1 as above
    struct Part { uint64_t table; uint8_t before[0x2C]; uint32_t bits; uint16_t busy; uint8_t state, after; uint32_t more; };
    static_assert(offsetof(Part, bits) == 0x34 && offsetof(Part, busy) == 0x38 && offsetof(Part, state) == 0x3A);
    Part part{};
    uint64_t how = 0;  // how this kind of part tells its state; others than the usual one keep it elsewhere
    if (!copy(at, &part, sizeof part) || !copy(part.table + 0x28, &how, sizeof how) || how != image + kHudStdStateVfn) return -1;
    const bool active = part.state == 2 && part.busy == 0;
    return active && ((part.bits & 2) || !(part.bits & 1)) ? 1 : 0;
}
template <class Copy>
int partShown(const Copy& copy, uint64_t image, uint32_t hash) {
    int out = -1;
    const bool read = eachPart(copy, image, [&](const PartEntry& e) { return e.hash != hash || (out = partState(copy, image, e.part), false); });
    return read ? out : -1;
}
// All parts that are up now, in the order of the list. False: cannot tell.
template <class Copy>
bool partsShown(const Copy& copy, uint64_t image, std::vector<uint32_t>& out) {
    out.clear();
    return eachPart(copy, image, [&](const PartEntry& e) { return partState(copy, image, e.part) == 1 ? out.push_back(e.hash), true : true; });
}
// ---- What covers the world now ---------------------------------------------------------------------------------------------------------
// The first line that fits wins. The words are compared in esc_logic.h, launch_logic.h, launch_screen.inc and game_bridge.inc.
enum class Sign { byteSet, wordSet, pointerMissing, partUp, boxOpen };
struct Cover { const char* word; Sign sign; uint32_t what; };  // `what`: a place, for partUp a hash
inline constexpr Cover kCovers[] = {
    {"front end", Sign::byteSet, kUiFrontend},
    {"paused", Sign::byteSet, kUserPause},  // the player's pause
    {"pause menu", Sign::byteSet, kMenuPause},
    {"system pause", Sign::byteSet, kSysPause},
    {"no player yet", Sign::pointerMissing, kLocalPlayer},
    {"pause menu", Sign::partUp, kHudPauseMenu},
    {"shop menu", Sign::partUp, kHudShopMenu},
    {"paused", Sign::wordSet, kExtraPause},
    {"message box", Sign::boxOpen, kModalMgr},
};
// Null: nothing, the player plays. A place that cannot be read counts as "no", only a player that cannot be read is none.
// PARTUP(hash) -> bool: who has read the list of parts already answers from it (parts_read.h).
template <class Copy, class PartUp>
const char* coveredBy(const Copy& copy, uint64_t image, PartUp&& partUp) {
    const auto read = [&](uint64_t address, auto& v) { return copy(address, &v, sizeof v); };
    const auto fits = [&](const Cover& c) {
        uint8_t byte = 0;
        uint32_t word = 0;
        uint64_t pointer = 0;
        switch (c.sign) {
            case Sign::byteSet: return read(image + c.what, byte) && byte != 0;
            case Sign::wordSet: return read(image + c.what, word) && word != 0;
            case Sign::pointerMissing: return !read(image + c.what, pointer) || pointer == 0;
            case Sign::partUp: return static_cast<bool>(partUp(c.what));
            case Sign::boxOpen: return read(image + c.what, pointer) && pointer && read(pointer + 0x14, word) && word != 0;
        }
        return false;
    };
    for (const Cover& c : kCovers)
        if (fits(c)) return c.word;
    return nullptr;
}
template <class Copy>
const char* coveredBy(const Copy& copy, uint64_t image) {
    return coveredBy(copy, image, [&](uint32_t hash) { return partShown(copy, image, hash) == 1; });
}

// ---- A vehicle's mass -----------------------------------------------------------------------------------------------------------------
// The address of the mass; the number four floats on is its inverse. Null when anything is not as expected, also after a fault.
// objectOf(vehicle*), hasPart(id) and partOf(id) are functions of the game (its way to the driving part of a vehicle).
template <class Ref, class ObjectOf, class HasPart, class PartOf>
float* massOf(const Ref* vehicle, ObjectOf objectOf, HasPart hasPart, PartOf partOf) {
    __try {
        const uint8_t* const object = objectOf(vehicle);
        if (!object) return nullptr;
        const uint32_t id = *reinterpret_cast<const uint32_t*>(object + 0x9C);
        if (!id || !hasPart(id)) return nullptr;  // 0: no entry, a vehicle that is being removed; the lookup would answer with another one's
        const uint8_t* const part = partOf(id);
        const uint8_t* const body = part ? *reinterpret_cast<const uint8_t* const*>(part + 0x8) : nullptr;
        uint8_t* const physics = body ? *reinterpret_cast<uint8_t* const*>(body + 0x38) : nullptr;
        if (!physics) return nullptr;
        float* const mass = reinterpret_cast<float*>(physics + 0x22C);
        const float m = mass[0], inverse = mass[4];
        return m > 1.f && m < 1000000.f && std::fabs(m * inverse - 1.f) <= 0.01f ? mass : nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

// ---- A number the game reads from us ----------------------------------------------------------------------------------------------------
// A small function of the game that hands out one of its numbers: vmovss xmm0, [rip + distance]; ret. The distance is led to a number of ours
// near the game, and that one is kept at the game's own times a factor.
//
// Once led, the number of ours has to be right for ever. Another program may have put its jump into the function since: then the distance is
// not ours to take back, but the instruction that program keeps for itself, or puts back one day, still reads our number.
// So follow() goes on after giveBack(), with the game's own value.
//
// `copy` as above; `lead(address, from, to) -> bool` changes the four bytes in one step, and only while they are `from`.
class Reader {
public:
    enum class Back { never, done, elsewhere, refused };  // it was not led; the game's own bytes again; somebody else's code now; not to be changed

    // Null: it reads ours now. Else why not.
    template <class Copy, class Lead>
    const char* take(const Copy& copy, const Lead& lead, uint64_t function, float* number) {
        if (leads_) return nullptr;
        uint8_t code[9] = {};
        if (!copy(function, code, sizeof code) || code[0] != 0xC5 || code[1] != 0xFA || code[2] != 0x10 || code[3] != 0x05 || code[8] != 0xC3)
            return "the game's code differs here (the layer may scale density itself, e.g. VODKA's crowd/traffic density)";
        if ((function + 4) % 4 != 0) return "unaligned code, left alone";
        if (!number) return "no memory near the game image";
        int32_t distance = 0;
        std::memcpy(&distance, code + 4, sizeof distance);
        if (number_ && function == function_ && distance == ours_) return leads_ = true, nullptr;  // somebody put our bytes back: the game's own are known
        const int64_t way = static_cast<int64_t>(reinterpret_cast<uint64_t>(number) - (function + 8));
        if (way < INT32_MIN || way > INT32_MAX) return "could not point the getter at the new value";
        function_ = function, theirs_ = distance, ours_ = static_cast<int32_t>(way), number_ = number;
        follow(copy, 1.f);
        if (!lead(function + 4, theirs_, ours_)) return "could not point the getter at the new value";
        leads_ = true;
        return nullptr;
    }
    template <class Copy, class Lead>
    Back giveBack(const Copy& copy, const Lead& lead) {
        if (!leads_) return Back::never;
        follow(copy, 1.f);
        for (int tries = 0; tries < 3; ++tries) {  // somebody may change a byte beside it at this moment
            int32_t now = 0;
            if (!copy(function_ + 4, &now, sizeof now) || now != ours_) return leads_ = false, Back::elsewhere;
            if (lead(function_ + 4, ours_, theirs_)) return leads_ = false, Back::done;
        }
        return Back::refused;  // it still reads ours, which is the game's own value
    }
    // Once a tick, always.
    template <class Copy>
    void follow(const Copy& copy, float factor) const {
        if (!number_) return;
        float game = 1.f;
        if (!copy(function_ + 8 + static_cast<int64_t>(theirs_), &game, sizeof game) || !std::isfinite(game)) game = 1.f;
        *number_ = game * factor;
    }
    bool leads() const { return leads_; }

private:
    uint64_t function_ = 0;
    int32_t theirs_ = 0, ours_ = 0;
    float* number_ = nullptr;
    bool leads_ = false;
};

// ---- Memory near the game -------------------------------------------------------------------------------------------------------------
// One page to read, write and run from which every byte of [start, start + size) is within a signed 32-bit distance, and the other way
// round; null when there is none. Windows is asked region by region, the nearer side first.
inline uint8_t* pageNear(uint64_t start, uint64_t size) {
    constexpr uint64_t kPage = 0x1000, kStep = 0x10000, kFar = 0x7FF00000;  // a little less than 2 GB: room for the instruction itself
    if (size >= kFar) return nullptr;
    const uint64_t end = start + size, lowest = std::max(end > kFar ? end - kFar : 0, kStep), highest = start + kFar - kPage;
    const auto take = [kPage](uint64_t at) { return static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(at), kPage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)); };
    uint64_t below = start, above = end;  // everything between them has been looked at
    for (int asked = 0; asked < 4000; ++asked) {
        const uint64_t down = below >= kPage + kStep ? (below - kPage) & ~(kStep - 1) : 0, up = (above + kStep - 1) & ~(kStep - 1);
        const bool canDown = down >= lowest, canUp = up <= highest;
        if (!canDown && !canUp) break;
        const bool goDown = canDown && (!canUp || start - down <= up - end);
        const uint64_t at = goDown ? down : up;
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<void*>(at), &region, sizeof region)) {  // outside of what a program may use
            if (goDown) below = 0;
            else above = highest + kStep;
            continue;
        }
        if (region.State == MEM_FREE)
            if (uint8_t* const page = take(at)) return page;  // else somebody was quicker, or it is kept from us: go on behind it
        if (goDown) below = region.State == MEM_FREE ? at : std::min(at, reinterpret_cast<uint64_t>(region.AllocationBase));
        else above = region.State == MEM_FREE ? at + kStep : reinterpret_cast<uint64_t>(region.BaseAddress) + region.RegionSize;
    }
    return nullptr;
}

}  // namespace vhstate
