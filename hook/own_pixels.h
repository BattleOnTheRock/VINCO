// VINCO: an area with points of ours, drawn by the game itself out of the hook. A test (question 421), nothing a player can switch on.
// What it is for: mod-planung/16-OBERFLAECHE-NATIV.md, proof 2. How the game does it is told in own_pixels.cpp.
#pragma once
#include <cstdint>

#include "inner.h"

namespace vinco::ownpixels {

constexpr int kRing = 4;               // textures that take turns: the game still reads the last ones while the next one is written
constexpr uint32_t kRestPictures = 60;  // so many pictures and ms after the last one was drawn nobody reads them any more: then they go back
constexpr uint64_t kRestMs = 1000;

struct Opened {  // what the game fills in when a texture is opened for writing
    uint8_t* at = nullptr;
    uint32_t row = 0, slice = 0;
    uint64_t resource = 0;
    uint32_t bytes = 0, unused[5] = {};
    void* texture = nullptr;
    uint32_t part = 0;
    uint8_t way = 2;
    uint8_t end[3] = {};
};
static_assert(sizeof(Opened) == 0x40 && offsetof(Opened, row) == 8 && offsetof(Opened, bytes) == 0x18 && offsetof(Opened, texture) == 0x30 && offsetof(Opened, way) == 0x3C);

struct Game {  // the game's own functions, each at its fixed place
    void (*describe)(void* out, uint8_t format, uint32_t width, uint32_t height, uint32_t sizes, uint8_t samples, uint8_t tiles, uint32_t layers, uint8_t kind) = nullptr;
    void* (*make)(const char* name, const void* description, uint8_t memory, uint32_t use, const void* first, uint32_t flags, uint8_t one, const float* clear, const void* none, void* old) = nullptr;
    bool (*open)(Opened* o) = nullptr;
    void (*close)(Opened* o) = nullptr;
    void (*giveBack)(void** texture) = nullptr;
    void (*add)(void* texture, float x, float y, float width, float height, float degrees, int r, int g, int b, int a, uint32_t film, const float* from, const float* to) = nullptr;
    void (*take)(void* lock) = nullptr;
    void (*give)(void* lock) = nullptr;
    void* lock = nullptr;
};
bool findInGame(Game& out);                        // every address compared with what was read there; false: not on this build, the log says where
inline bool (*find)(Game& out) = findInGame;       // a test puts its own here

}  // namespace vinco::ownpixels
