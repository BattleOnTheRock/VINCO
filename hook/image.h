// VINCO: the game in memory.
// gameBase(), gameSize(), gameBuild(), knownBuild() and readMemory() stand in inner.h.
#pragma once
#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace vinco {

constexpr uint32_t kKnownBuild = 1794606036u;           // 1.0.2.1
constexpr uint64_t kSmallestGame = 64ull * 1024 * 1024;  // while the title loads, small images of it may be there already

struct Image {
    uint8_t* base = nullptr;
    uint64_t size = 0;
    uint32_t build = 0;
    char name[128] = "";  // of the module, for the log
    const uint8_t* text = nullptr;  // the section with the code
    uint64_t textSize = 0;
    const RUNTIME_FUNCTION* functions = nullptr;  // the exception directory
    size_t functionCount = 0;
};

// Start thread. Looks every 50 ms for the module the layer has mapped the game into, at most this long. True: it is there and has what the
// hook needs, and gameBase() and the others answer from now on. Everything that matters is in the log.
bool findGame(DWORD atMost = 10 * 60 * 1000);

// The parts of findGame(). None causes a fault, also when a module goes away meanwhile.
bool isGame(HMODULE module);                              // the name of its debug file says so; any size
bool layerNamesItGame(const wchar_t* fileName);           // the names two of the layers give their image
HMODULE pickGame(const HMODULE* modules, size_t count);   // the largest one that is the game, null: none
bool useImage(HMODULE module);                            // false and one log line: it has no code or no list of functions
const Image& gameImage();

}  // namespace vinco
