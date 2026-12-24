// VINCO: finds the game's natives by their ids and calls them. What the rest of the hook asks stands in inner.h.
#pragma once
#include <windows.h>

#include <cstdint>
#include <vector>

#include "image.h"
#include "inner.h"
#include "native_guard.h"

namespace vinco {

// The tick needs the first three (hook-core 1.5); the last one is the scripts' clock.
constexpr uint64_t kPlayerPedId = 0x6471F11FF69D8A77ull;
constexpr uint64_t kGetFrameCount = 0x030EFF3E882056A7ull;
constexpr uint64_t kGetIdOfThisThread = 0x9410969FAAADA3CBull;
constexpr uint64_t kGetGameTimer = 0x582C0998B0981713ull;

constexpr int kMostCells = 32, kResultCells = 16, kPassedResults = 4;
constexpr int kMostFaults = 3;  // in a row, then a native is not called any more

struct FoundNative {
    uint64_t id;
    NativeHandler handler;
};
struct NativeScan {
    std::vector<FoundNative> natives;  // each id once, by id
    size_t functions = 0;              // in the list of the image
    size_t doubles = 0;                // ids found in more than one function: bound to none
    uint32_t fault = 0;                // the exception that ended the search, 0: none
};

// Start thread, after findGame(): finds the handlers of all natives and fills the table. While one of the three of the tick is missing or the
// code cannot be read to its end, the image may not be complete yet: looks again every `again` ms, `atMost` ms long. After that the three are
// enough. False: the hook must stay off. One log line in each case.
bool startNatives(DWORD atMost = 30 * 1000, DWORD again = 500);

// The parts of it.
NativeScan scanNatives(const Image& image);                 // reads the whole code once
void bindNatives(const FoundNative* natives, size_t count);  // before any other thread asks for a native
bool findGameLock(vhguard::Lock& lock, int& agreed);         // out of the bound handlers

}  // namespace vinco
