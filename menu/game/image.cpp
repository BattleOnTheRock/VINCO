#include "image.h"
#include <intrin.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include "../../sdk/vinco/calls.h"
#include "../compat.h"

namespace vinco::image {

static_assert(kColumns == sizeof(vhcompat::kBuilds) / sizeof(vhcompat::kBuilds[0]), "a new build in compat.h needs its column in first_bytes.h and in the table below");

constexpr Link kLinks[] = {
    {"frozen", 0x2370F62, {{0x2370F62, 2, 7, 0xAB461D0}}},
    {"forced", 0x2370F9B, {{0x2370F9B, 2, 7, 0xAB461CC}}},
    {"season", 0x2370FA8, {{0x2370FA8, 2, 6, 0xAB46548}}},
    {"seasons", 0x2370FAE, {{0x2370FAE, 3, 7, 0xAB46538}}},
    {"seasonPart", 0x2370FB5, {{0x2370FB5, 2, 6, 0xAB4654C}}},
    {"holdUntil", 0x2371055, {{0x2371055, 2, 10, 0xAB461C8}}},
    {"overridden", 0x2371079, {{0x2371079, 2, 6, 0xAB46418}}},
    {"scripted", 0x2370976, {{0x2370976, 2, 6, 0xAB461E8}}},
    {"timed", 0x2370ECF, {{0x2370ECF, 2, 6, 0xAB461B0}}},
    {"stayAfter", 0x2370EEC, {{0x2370EEC, 3, 7, 0xAB461C5}}},
    {"releasing", 0x2370E28, {{0x2370E28, 2, 7, 0xAB461C6}}},
    {"dayShift", 0x23710A9, {{0x23710A9, 2, 6, 0xAB46140}}},
    {"dayPart", 0x23710C3, {{0x23710C3, 4, 8, 0xAB46144}}},
    {"seasonCount", 0x2370891, {{0x2370891, 4, 8, 0xAB46540}}},
    {"storySlots", 0x00FCE84, {{0x00FCE84, 3, 7, 0x9DF7A28}}},
    {"storyFacts", 0x00FCE93, {{0x00FCE93, 3, 7, 0x9DF7A30}}},
    {"inActivity", 0x3E95DE0, {{0x3E95DE0, 2, 6, 0x9E40E38}}},
    {"inMission", 0x3EB0740, {{0x3EB0740, 2, 6, 0x98F84A8}}},
    {"missionPresets", 0x17F9695, {{0x17F9695, 3, 7, 0x856E340}}},
    {"messageLock", 0x44CD502, {{0x44CD502, 3, 7, 0xAAD44E0}}},
    {"hintTable", 0x23C0425, {{0x23C0425, 3, 7, 0x61C9710}}},
    {"hintSecondTable", 0x23C0433, {{0x23C0433, 3, 7, 0x61C97C8}}},
    {"tipTable", 0x237EA62, {{0x237EA62, 3, 7, 0x61C9A30}}},
    {"snowCover", 0x0F6C919, {{0x0F6C919, 3, 7, 0x92E32C8}}},
    {"snowMap", 0x3A07D10, {{0x3A07D10, 3, 7, 0x9165038}}},
    {"blackPicture", 0x3A07D1C, {{0x3A07D1C, 3, 7, 0xA958670}}},
    {"whitePicture", 0x5BFE728, {{0x5BFE728, 3, 7, 0x9F361D0}}},
    {"greyPicture", 0x5BFE88C, {{0x5BFE88C, 3, 7, 0x87703C8}}},
    {"snowSquare", 0x3A07945, {{0x3A07945, 4, 8, 0x6176240}}},
    {"rainPictureOn", 0x0E4B224, {{0x0E4B224, 2, 6, 0x6ADE5A8}}},
    {"rainPicture", 0x0206ED7, {{0x0206ED7, 3, 7, 0x8FDC520}}},
    {"rainPicturePhase", 0x11A9430, {{0x11A9430, 3, 7, 0x8527BC0}}},
    {"snowShare", 0x0E5F985, {{0x0E5F985, 4, 8, 0x9E6FFD8}}},
    {"snowLit", 0x33A30F6, {{0x33A30F6, 2, 7, 0x9E6FEC1}}},
    {"fallingAmount", 0x0E5F923, {{0x0E5F923, 4, 8, 0x9E6FFD0}}},
    {"fallingLight", 0x022F352, {{0x022F352, 4, 8, 0xAB4A070}}},
    {"fallingNow", 0x0E5FA8E, {{0x0E5FA8E, 3, 7, 0x9E6FE70}}},
    {"fallingPick", 0x0E5F9BC, {{0x0E5F9BC, 2, 6, 0x9E6FFE8}}},
    {"fallingKinds", 0x0E5FBA0, {{0x0E5FBA0, 3, 7, 0x9E6FC60}}},
    {"fallingKindCount", 0x0E5FB90, {{0x0E5FB90, 2, 6, 0x9E6FC5C}}},
    {"airNow", 0x506F4AC, {{0x506F4AC, 4, 8, 0xAB49F00}}},
    {"airForSnow", 0x3A0797A, {{0x3A0797A, 3, 7, 0x916524C}}},
    {"airForSnowSlot", 0x3A0796B, {{0x3A0796B, 3, 7, 0xA210D14}}},
    {"snowShareNow", 0x3A079AB, {{0x3A079AB, 4, 8, 0x91651D0}}},
    {"filterStrength", 0x0498219, {{0x0498219, 4, 8, 0xAB4BB08}}},
};
const std::size_t kLinkCount = sizeof(kLinks) / sizeof(kLinks[0]);

namespace {

enum : uint8_t { kNotAsked, kSame, kDifferent };
std::atomic<uint8_t> g_rows[sizeof(kRows) / sizeof(kRows[0])], g_links[sizeof(kLinks) / sizeof(kLinks[0])];

int column() {  // which build runs, -1: none we know
    if (!vinco::hook || !vinco::hook->gameBase) return -1;
    const vhcompat::Build* const build = vhcompat::find(vinco::hook->gameBuild);
    return build ? static_cast<int>(build - vhcompat::kBuilds) : -1;
}
void tellDifferent(const char* what, const char* name, uint32_t rva) {
    char line[160];
    snprintf(line, sizeof line, "VINCO: game code: %s \"%s\" at 0x%07X is not as expected - what needs it stays off", what, name, rva);
    vinco::hook->log(line);
}
// One guarded copy. No C++ object in this function.
bool rawCopy(const void* from, void* to, std::size_t bytes) {
    __try {
        std::memcpy(to, from, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool rawSwap(long long* block, const long long* next, long long* expected, bool* swapped) {
    __try {
        *swapped = _InterlockedCompareExchange128(block, next[1], next[0], expected) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T>
const T* findRow(const T* rows, std::size_t count, uint32_t id) {
    for (std::size_t i = 0; i < count; ++i)
        if (rows[i].id == id) return &rows[i];
    return nullptr;
}
uint64_t compared(const Row& row, int build) {
    const Row::Spot& spot = row.build[build];
    return sameCode(spot.rva, spot.first) ? place(spot.rva) : 0;
}

}  // namespace

// ---- The build --------------------------------------------------------------------------------------------------------
bool known() { return column() >= 0; }
uint64_t base() { return known() ? reinterpret_cast<uint64_t>(vinco::hook->gameBase) : 0; }
uint64_t place(uint32_t rva) {
    const uint64_t from = base();
    return from && (!vinco::hook->gameSize || rva < vinco::hook->gameSize) ? from + rva : 0;
}

// ---- Reading ----------------------------------------------------------------------------------------------------------
bool copyOut(uint64_t address, void* out, std::size_t bytes) {
    if (!bytes) return true;
    if (!plausible(address) || bytes > 0x40000000 || !plausible(address + bytes - 1)) return false;
    return rawCopy(reinterpret_cast<const void*>(address), out, bytes);
}

// ---- Code -------------------------------------------------------------------------------------------------------------
bool sameCode(uint32_t rva, const Code& want) {
    uint8_t now[sizeof want.byte];
    const uint64_t address = place(rva);
    return want.size && want.size <= sizeof now && address && copyOut(address, now, want.size) && fits(want, now);
}
uint64_t at(uint32_t id) {
    const int build = column();
    const Row* const row = findRow(kRows, kRowCount, id);
    if (build < 0 || !row) return 0;
    std::atomic<uint8_t>& answer = g_rows[row - kRows];
    if (answer == kNotAsked) {
        const bool same = compared(*row, build) != 0;
        answer = same ? kSame : kDifferent;
        if (!same) tellDifferent("function", row->name, row->build[build].rva);
    }
    return answer == kSame ? place(row->build[build].rva) : 0;
}
uint64_t atNow(uint32_t id) {
    const int build = column();
    const Row* const row = findRow(kRows, kRowCount, id);
    return build >= 0 && row ? compared(*row, build) : 0;
}
uint64_t reach(uint32_t id) {
    const int build = column();
    const Link* const link = findRow(kLinks, kLinkCount, id);
    if (build < 0 || !link) return 0;
    const Link::Spot& spot = link->build[build];
    std::atomic<uint8_t>& answer = g_links[link - kLinks];
    if (answer == kNotAsked) {
        int32_t distance = 0;
        const uint64_t carrier = place(spot.rva);
        const bool same = carrier && read(carrier + spot.distanceAt, distance) &&
                          static_cast<int64_t>(spot.rva) + spot.length + distance == static_cast<int64_t>(spot.target);
        answer = same ? kSame : kDifferent;
        if (!same) tellDifferent("the way to", link->name, spot.rva);
    }
    return answer == kSame ? place(spot.target) : 0;
}

// ---- Changing one word of code ----------------------------------------------------------------------------------------
PatchResult patchWord(uint32_t rva, uint32_t offset, const Code& before, const Code& after) {
    const uint64_t address = place(rva + offset);
    return address ? patchAt(address, before, after) : PatchResult::notHere;
}
PatchResult patchAt(uint64_t address, const Code& before, const Code& after) {
    const uint64_t inside = address & 15;
    if (before.open || after.open) return PatchResult::differs;  // who changes code knows all of its bytes
    if (!before.size || before.size != after.size || inside + before.size > 16) return PatchResult::crosses;
    alignas(16) long long seen[2] = {}, next[2] = {};
    if (!copyOut(address - inside, seen, sizeof seen)) return PatchResult::differs;
    uint8_t* const old = reinterpret_cast<uint8_t*>(seen) + inside;
    if (std::memcmp(old, after.byte, after.size) == 0) return PatchResult::already;
    if (std::memcmp(old, before.byte, before.size) != 0) return PatchResult::differs;
    std::memcpy(next, seen, sizeof next);
    std::memcpy(reinterpret_cast<uint8_t*>(next) + inside, after.byte, after.size);
    void* const block = reinterpret_cast<void*>(address - inside);
    DWORD protection = 0, now = 0;
    if (!VirtualProtect(block, 16, PAGE_EXECUTE_READWRITE, &protection)) return PatchResult::locked;
    bool swapped = false;
    const bool written = rawSwap(static_cast<long long*>(block), next, seen, &swapped);
    VirtualProtect(block, 16, protection, &now);
    if (!written) return PatchResult::locked;
    if (!swapped) return PatchResult::changed;
    FlushInstructionCache(GetCurrentProcess(), block, 16);
    return PatchResult::done;
}
PatchResult Patch::put(uint32_t rva, uint32_t offset, const Code& before, const Code& after) {
    if (ours_) return PatchResult::done;
    const PatchResult result = patchWord(rva, offset, before, after);
    if (result == PatchResult::done) ours_ = true, rva_ = rva, offset_ = offset, before_ = before, after_ = after;
    return result;
}
bool Patch::change(const Code& after) {
    if (!ours_) return false;
    const PatchResult result = patchWord(rva_, offset_, after_, after);
    if (result != PatchResult::done && result != PatchResult::already) return false;
    return after_ = after, true;
}
bool Patch::takeBack() {
    for (int tries = 0; ours_ && tries < 50; ++tries) {  // no longer than a third of a second: the DLL may be going
        if (tries >= 30) Sleep(1);
        switch (patchWord(rva_, offset_, after_, before_)) {
        case PatchResult::done:
        case PatchResult::already: ours_ = false; return true;
        case PatchResult::differs: ours_ = false; return false;
        case PatchResult::notHere:
        case PatchResult::crosses: return false;
        case PatchResult::locked:
        case PatchResult::changed: break;  // a byte beside ours changed, or somebody has the page: once more
        }
    }
    return !ours_;
}

// ---- What the player is doing -----------------------------------------------------------------------------------------
PlayState playState() {
    constexpr uint32_t kInMission = 0x3EB0740, kInActivity = 0x3E95DE0;  // the instructions that read the two flags
    uint8_t mission = 0, activity = 0;
    const uint64_t first = reach(kInMission), second = reach(kInActivity);
    if (!first || !second || !read(first, mission) || !read(second, activity)) return PlayState::unknown;
    return mission ? PlayState::mission : activity ? PlayState::activity : PlayState::free;
}

void startAnew() {
    for (auto& a : g_rows) a = kNotAsked;
    for (auto& a : g_links) a = kNotAsked;
}

}  // namespace vinco::image
