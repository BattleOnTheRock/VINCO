// Stands in the place of sdk/vinco/invoke.h for tests/nativeheadertest.cpp: keeps what a native was asked and answers g_answer.
#pragma once
#include <cstdint>
#include <type_traits>
#include <cstring>
#include <vector>
using Any = uint64_t;
using Hash = uint32_t;
using BOOL = int;
struct Entity { uint64_t a, b; };
struct Vector3 { float x, y, z, w; };
struct Asked { uint64_t id = 0; std::vector<uint64_t> cells; } g_asked;
uint64_t g_answer[2] = {};
namespace vh {
template <class T> void put(std::vector<uint64_t>& to, T v) {
    static_assert(sizeof(T) <= 16);
    uint64_t cells[2] = {};
    std::memcpy(cells, &v, sizeof v);
    to.insert(to.end(), cells, cells + (sizeof v + 7) / 8);
}
template <class R, class... A> R invoke(uint64_t id, A... args) {
    g_asked.id = id;
    g_asked.cells.clear();
    (put(g_asked.cells, args), ...);
    if constexpr (std::is_same_v<R, bool>) return (g_answer[0] & 0xFF) != 0;  // as the real one
    else if constexpr (!std::is_void_v<R>) { R r; std::memcpy(&r, g_answer, sizeof r); return r; }
}
}  // namespace vh
