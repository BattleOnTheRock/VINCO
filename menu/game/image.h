// The running game as memory: its base, the build it is, code compared before it is used, guarded copies, one word of code changed.
// Knows nothing of the menu; all it needs comes from the hook's table, so a test can put made-up memory in its place.
//
// Rules for everybody who reads or calls the game by address:
//  - A function or a piece of code is reached only through at(): it answers 0 on another build and when its first bytes differ.
//  - A place that holds data is reached through place(), or through reach() where the game's own instruction names it.
//  - Read whole blocks with copyOut, never ask Windows about a region for each read, give every count read from memory an upper limit.
//  - Functions of the game run on the script thread only.
#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include "first_bytes.h"

namespace vinco::image {

// ---- The build --------------------------------------------------------------------------------------------------------
bool known();                             // one of the builds in compat.h, and its image is there
uint64_t base();                          // 0 when not known
uint64_t place(uint32_t rva);             // base + rva; 0 when not known or outside of the image
constexpr bool plausible(uint64_t pointer) { return pointer >= 0x10000 && pointer <= 0x00007FFFFFFEFFFF; }

// ---- Reading ----------------------------------------------------------------------------------------------------------
bool copyOut(uint64_t address, void* out, std::size_t bytes);  // false: a part of it cannot be read; `out` may be half written then
template <class T>
bool read(uint64_t address, T& out) {
    T fresh{};
    if (!copyOut(address, &fresh, sizeof fresh)) return false;
    out = fresh;
    return true;
}
// Runs f and catches a fault of the processor in it. f must not hold objects that need a destructor where the fault can happen.
template <class F>
bool guarded(F&& f, unsigned long* code = nullptr) {
    __try {
        f();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (code) *code = GetExceptionCode();
        return false;
    }
}

// ---- Code -------------------------------------------------------------------------------------------------------------
bool sameCode(uint32_t rva, const Code& want);  // read now; a fault, another build and nothing to compare count as "differs"

// Every routine of the game that the menu calls by its address stands in first_bytes.h, under the address of build 1.0.2.1. Where the menu
// changes code, the bytes it replaces stand beside the change and are compared in the same step (Patch below, and vhstate::Reader).
uint64_t at(uint32_t id);     // the address in this build, compared once a session; 0: not in the table, other build, or it differs
uint64_t atNow(uint32_t id);  // compared anew, for bookings: also shows what somebody put there since

// Instructions that carry the distance to a value: the value's address is read out of the game instead of trusted.
struct Link {
    const char* name;
    uint32_t id;  // the instruction in build 1.0.2.1
    struct Spot { uint32_t rva; uint8_t distanceAt, length; uint32_t target; } build[kColumns];
};
extern const Link kLinks[];
extern const std::size_t kLinkCount;
uint64_t reach(uint32_t id);  // the address of the value, once a session; 0 when the instruction leads elsewhere

// ---- Changing one word of code ----------------------------------------------------------------------------------------
enum class PatchResult {
    done,
    already,  // the new bytes were there: somebody else made the same change. Not ours, never taken back
    notHere,  // not a known build
    differs,  // neither the old nor the new bytes: nothing done
    crosses,  // the bytes do not lie in one aligned block of 16, so they cannot be changed in one step
    locked,   // the page cannot be made writable
    changed   // somebody was quicker between the look and the write: nothing done
};
// Changes the bytes `offset` behind `rva` in one step for all threads. Prefer Patch, which can take it back.
PatchResult patchWord(uint32_t rva, uint32_t offset, const Code& before, const Code& after);
PatchResult patchAt(uint64_t address, const Code& before, const Code& after);  // the same for memory of ours near the game

// One change that can be taken back. It is taken back at the latest when the object goes (the DLL is unloaded).
class Patch {
public:
    Patch() = default;
    Patch(const Patch&) = delete;
    Patch& operator=(const Patch&) = delete;
    ~Patch() { takeBack(); }
    PatchResult put(uint32_t rva, uint32_t offset, const Code& before, const Code& after);
    bool ours() const { return ours_; }
    bool change(const Code& after);  // other bytes in the place of ours, in one step; what takeBack puts back stays the same. False: not ours, or not possible now
    // Tries again for a moment while somebody is in the way. False: the bytes are no longer ours, so they stay as they are - or, when
    // ours() still says yes, they could not be changed: call it again.
    bool takeBack();
private:
    bool ours_ = false;
    uint32_t rva_ = 0, offset_ = 0;
    Code before_, after_;
};

// ---- What the player is doing -----------------------------------------------------------------------------------------
enum class PlayState { unknown, free, mission, activity };
PlayState playState();

void startAnew();  // for tests: forgets what was compared

}  // namespace vinco::image
